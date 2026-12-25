// Diagonal semi-sparse SoA elementwise algebra, elementary functions (Phase 0b hybrid dispatch),
// matrix products, transpose, and tensor contractions (PLAN-diagonal.md Phase 2).
// Unity-included from src/c/diagonal.c; static prefix: dgoa_.
//
// Zero precomputed multiplication tables; zero dhelpl_t; zero #pragma omp critical.
// All parallel loops run over deterministic fixed chunks (OTI_EXEC_CHUNK_ELEMS).

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     PARALLEL HELPERS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

#define DGOA_TASK_TARGET_NS 12000.0
#define DGOA_STACK_ELEMS     2048u
#define DGOA_STACK_TABLE     4096u
#define DGOA_STACK_TILE_ORD    16u
// Bases of one matmul in parallel (dgoa_mmb_plan). Least dimension; most inner dimension except with
// Accelerate (from 513 OpenBLAS on arm64 rounds differently with 1 and with several threads; its blocks are
// smaller on x86, where it may do so earlier); nanoseconds per dgemm call and per multiply-add; multiply-adds per thread that a threaded dgemm loses to overhead; least bases * order,
// least multiply-adds and speedup of its own threads with Accelerate, whose matrix units are shared by cores.
#define DGOA_MMB_MIN_DIM          16
#define DGOA_MMB_MAX_INNER       512
#define DGOA_MMB_NS_CALL        25.0
#define DGOA_MMB_NS_MAC         0.05
#define DGOA_MMB_BLAS_LOSS     6.0e4
#define DGOA_MMB_ACCEL_BLOCKS      8
#define DGOA_MMB_ACCEL_MACS    9.0e5
#define DGOA_MMB_ACCEL_SPEEDUP   1.9
#define DGOA_INV_LN10       0.4342944819032518276511289 // 1 / ln(10).

static int dgoa_par_elems(uint64_t m, double ns_per_elem, oti_chunk_fn fn, void* arg){
    int64_t nch = oti_exec_nchunks((int64_t)m, OTI_EXEC_CHUNK_ELEMS);
    if (m == 0 || nch <= 0){
        return OTI_OK;
    }
    if (nch >= 2){
        int32_t w = oti_exec_plan(NULL, (int64_t)m, OTI_EXEC_CHUNK_ELEMS, ns_per_elem);
        if (w >= 2){
            oti_ctx run = *oti_ctx_default();
            run.exec.nthreads = w;
            return oti_parallel_for(&run, nch, fn, arg);
        }
    }
    return oti_serial_for(nch, fn, arg);
}

static inline void dgoa_par_for(uint64_t m, double ns_per_elem, oti_chunk_fn fn, void* arg){
    (void)dgoa_par_elems(m, ns_per_elem, fn, arg);
}

static inline void dgoa_chunk_bounds(int64_t chunk, uint64_t m, uint64_t* e0, uint64_t* e1){
    uint64_t c0 = (uint64_t)chunk * (uint64_t)OTI_EXEC_CHUNK_ELEMS;
    uint64_t c1 = c0 + (uint64_t)OTI_EXEC_CHUNK_ELEMS;
    *e0 = (c0 < m) ? c0 : m;
    *e1 = (c1 < m) ? c1 : m;
}

// Deterministic 2-D (basis, elem_chunk) task grid; chunking never depends on thread count.
typedef struct {
    uint64_t m;
    bases_t  nu;
    bases_t  u_chunk;
    int64_t  n_e;
    int64_t  n_u;
    int64_t  ntasks;
    double   ns_per_task;
} dgoa_par_2d_t;

static void dgoa_par_2d_init(uint64_t m, bases_t nu, double ns_per_u_elem, dgoa_par_2d_t* grid){
    uint64_t ce;
    double ns_per_u, raw_uc;
    bases_t uc;

    grid->m = m;
    grid->nu = nu;
    if (m == 0 || nu == 0){
        grid->u_chunk = 1;
        grid->n_e = 0;
        grid->n_u = 0;
        grid->ntasks = 0;
        grid->ns_per_task = 0.0;
        return;
    }
    grid->n_e = oti_exec_nchunks((int64_t)m, OTI_EXEC_CHUNK_ELEMS);
    ce = (m < (uint64_t)OTI_EXEC_CHUNK_ELEMS) ? m : (uint64_t)OTI_EXEC_CHUNK_ELEMS;
    ns_per_u = (double)ce * ns_per_u_elem;
    if (!(ns_per_u > 1.0)){ ns_per_u = 1.0; }
    raw_uc = DGOA_TASK_TARGET_NS / ns_per_u;
    if (raw_uc < 1.0){
        uc = 1;
    } else if (raw_uc >= (double)nu){
        uc = nu;
    } else {
        uc = (bases_t)raw_uc;
        if (uc == 0){ uc = 1; }
    }
    grid->u_chunk = uc;
    grid->n_u = (int64_t)(((uint64_t)nu + (uint64_t)uc - 1u) / (uint64_t)uc);
    grid->ntasks = grid->n_e * grid->n_u;
    grid->ns_per_task = (double)uc * ns_per_u;
}

static int dgoa_par_2d_run(const dgoa_par_2d_t* grid, oti_chunk_fn fn, void* arg){
    if (grid->ntasks <= 0){
        return OTI_OK;
    }
    if (grid->ntasks >= 2){
        int32_t w = oti_exec_plan(NULL, grid->ntasks, 1, grid->ns_per_task);
        if (w >= 2){
            oti_ctx run = *oti_ctx_default();
            run.exec.nthreads = w;
            return oti_parallel_for(&run, grid->ntasks, fn, arg);
        }
    }
    return oti_serial_for(grid->ntasks, fn, arg);
}

static inline void dgoa_grid_bounds(const dgoa_par_2d_t* grid, int64_t chunk,
                                    bases_t* u0, bases_t* u1, uint64_t* e0, uint64_t* e1){
    int64_t ec = chunk / grid->n_u;
    int64_t uc = chunk % grid->n_u;
    uint64_t c0 = (uint64_t)ec * (uint64_t)OTI_EXEC_CHUNK_ELEMS;
    uint64_t c1 = c0 + (uint64_t)OTI_EXEC_CHUNK_ELEMS;
    uint64_t b0 = (uint64_t)uc * (uint64_t)grid->u_chunk;
    uint64_t b1 = b0 + (uint64_t)grid->u_chunk;
    *e0 = (c0 < grid->m) ? c0 : grid->m;
    *e1 = (c1 < grid->m) ? c1 : grid->m;
    *u0 = (bases_t)((b0 < (uint64_t)grid->nu) ? b0 : (uint64_t)grid->nu);
    *u1 = (bases_t)((b1 < (uint64_t)grid->nu) ? b1 : (uint64_t)grid->nu);
}

static inline ord_t dgoa_clip_act(const oarrdss_t* a, ord_t trc){
    ord_t act = oarrdss_act_order(a);
    if (act > oarrdss_trc_order(a)){ act = oarrdss_trc_order(a); }
    return (act > trc) ? trc : act;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BINARY PREPARATION     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

typedef struct {
    const oarrdss_t* a;
    const oarrdss_t* b;
    oarrdss_t        tmp_a;
    oarrdss_t        tmp_b;
    oarrdss_t        local;
    oarrdss_t*       out;
    dgob_shape_t     s;
    dgok_pair_plan_t plan;
    ord_t            trc;
    ord_t            aa;
    ord_t            ab;
    uint64_t         m;
    int              redirect;
} dgoa_bin_ctx_t;

static int dgoa_bin_begin(const oarrdss_t* a, const oarrdss_t* b, oarrdss_t* res,
                          dgoa_bin_ctx_t* ctx){
    const oarrdss_t* ops[2];
    int st;

    oarrdss_init_empty(&ctx->tmp_a);
    oarrdss_init_empty(&ctx->tmp_b);
    oarrdss_init_empty(&ctx->local);
    ctx->a        = a;
    ctx->b        = b;
    ctx->out      = res;
    ctx->redirect = 0;

    if (a == NULL || b == NULL || res == NULL
        || dgob_check_kind(a) != OTI_OK || dgob_check_kind(b) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    ops[0] = a;
    ops[1] = b;
    st = dgob_bcast_shape(2, ops, &ctx->s);
    if (st != OTI_OK){
        return st;
    }

    if (!dgob_canon(a) || !dgob_shape_is(a, &ctx->s)){
        st = dgob_pack(a, &ctx->s, &ctx->tmp_a);
        if (st != OTI_OK){
            return st;
        }
        ctx->a = &ctx->tmp_a;
    }
    if (!dgob_canon(b) || !dgob_shape_is(b, &ctx->s)){
        st = dgob_pack(b, &ctx->s, &ctx->tmp_b);
        if (st != OTI_OK){
            oarrdss_free(&ctx->tmp_a);
            return st;
        }
        ctx->b = &ctx->tmp_b;
    }

    ctx->trc = (oarrdss_trc_order(ctx->a) > oarrdss_trc_order(ctx->b))
               ? oarrdss_trc_order(ctx->a) : oarrdss_trc_order(ctx->b);
    ctx->aa  = dgoa_clip_act(ctx->a, ctx->trc);
    ctx->ab  = dgoa_clip_act(ctx->b, ctx->trc);

    st = dgok_pair_init(ctx->a, ctx->b, &ctx->plan);
    if (st != OTI_OK){
        oarrdss_free(&ctx->tmp_a);
        oarrdss_free(&ctx->tmp_b);
        return st;
    }

    if (!dgob_res_direct(res)
        || (res->blocks.data != NULL
            && (nd_may_share_memory(&res->blocks, &ctx->a->blocks) != ND_SHARE_NONE
                || nd_may_share_memory(&res->blocks, &ctx->b->blocks) != ND_SHARE_NONE))){
        ctx->redirect = 1;
        ctx->out      = &ctx->local;
    }

    {
        const bases_t* ub = ctx->plan.path0 ? oarrdss_bases(ctx->a)
                            : ((ctx->plan.kind == OTI_META_DIAG_DENSE) ? NULL : ctx->plan.u);
        st = dgob_result_shape_kind(ctx->out, ctx->plan.kind, ub, ctx->plan.nu,
                                    &ctx->s, ctx->trc, NULL);
    }
    if (st != OTI_OK){
        dgok_pair_free(&ctx->plan);
        oarrdss_free(&ctx->tmp_a);
        oarrdss_free(&ctx->tmp_b);
        oarrdss_free(&ctx->local);
        return st;
    }
    ctx->m = oarrdss_size(ctx->out);
    return OTI_OK;
}

static int dgoa_bin_finish(dgoa_bin_ctx_t* ctx, oarrdss_t* res, ord_t act, int st){
    if (st == OTI_OK){
        oarrdss_set_act_order(ctx->out, act);
        if (ctx->redirect){
            st = dgob_store(&ctx->local, res);
        }
    } else if (ctx->redirect){
        oarrdss_free(&ctx->local);
    }
    dgok_pair_free(&ctx->plan);
    oarrdss_free(&ctx->tmp_a);
    oarrdss_free(&ctx->tmp_b);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SUM / SUB / MUL / DIV / NEG / ABS     ---------------------------
// -------------------------------------------------------------------------------------------------------

typedef struct {
    const coeff_t*          A;
    const coeff_t*          B;
    const coeff_t*          inv_b0;
    coeff_t*                inv_b0_w;
    coeff_t*                R;
    const dgok_pair_plan_t* plan;
    const dgoa_par_2d_t*    grid;
    bases_t                 ka, kb;
    ord_t                   aa, ab, trc, act;
    uint64_t                m;
    coeff_t                 sa, sb;
} dgoa_ew_arg_t;

static int dgoa_axpby_real_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_ew_arg_t* g = (dgoa_ew_arg_t*)varg;
    uint64_t e0, e1, e;
    (void)worker;
    dgoa_chunk_bounds(chunk, g->m, &e0, &e1);
    for (e = e0; e < e1; e++){
        g->R[e] = g->sa * g->A[e] + g->sb * g->B[e];
    }
    return OTI_OK;
}

static int dgoa_axpby_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_ew_arg_t* g = (dgoa_ew_arg_t*)varg;
    uint64_t e0, e1, e;
    bases_t nu = g->plan->nu, u0, u1, u;
    ord_t p;
    (void)worker;

    dgoa_grid_bounds(g->grid, chunk, &u0, &u1, &e0, &e1);
    for (p = 1; p <= g->act; p++){
        for (u = u0; u < u1; u++){
            int32_t ia = g->plan->path0 ? (int32_t)u : g->plan->ia[u];
            int32_t ib = g->plan->path0 ? (int32_t)u : g->plan->ib[u];
            int has_a = (ia >= 0 && p <= g->aa);
            int has_b = (ib >= 0 && p <= g->ab);
            coeff_t* Rp = g->R + oarrdss_block_index(nu, p, u) * g->m;
            if (has_a && has_b){
                const coeff_t* Ap = g->A + oarrdss_block_index(g->ka, p, (bases_t)ia) * g->m;
                const coeff_t* Bp = g->B + oarrdss_block_index(g->kb, p, (bases_t)ib) * g->m;
                for (e = e0; e < e1; e++){
                    Rp[e] = g->sa * Ap[e] + g->sb * Bp[e];
                }
            } else if (has_a){
                const coeff_t* Ap = g->A + oarrdss_block_index(g->ka, p, (bases_t)ia) * g->m;
                for (e = e0; e < e1; e++){
                    Rp[e] = g->sa * Ap[e];
                }
            } else if (has_b){
                const coeff_t* Bp = g->B + oarrdss_block_index(g->kb, p, (bases_t)ib) * g->m;
                for (e = e0; e < e1; e++){
                    Rp[e] = g->sb * Bp[e];
                }
            } else {
                memset(Rp + e0, 0, (size_t)(e1 - e0) * sizeof(coeff_t));
            }
        }
    }
    if (g->act < g->trc && nu > 0){
        for (p = (ord_t)(g->act + 1u); p <= g->trc; p++){
            uint64_t off = oarrdss_order_offset(nu, p);
            for (u = u0; u < u1; u++){
                memset(g->R + (off + u) * g->m + e0, 0, (size_t)(e1 - e0) * sizeof(coeff_t));
            }
        }
    }
    return OTI_OK;
}

static int dgoa_axpby_OO(coeff_t sa, const oarrdss_t* a, coeff_t sb, const oarrdss_t* b,
                         oarrdss_t* res){
    dgoa_bin_ctx_t ctx;
    dgoa_ew_arg_t arg;
    dgoa_par_2d_t grid;
    ord_t act;
    int st;

    st = dgoa_bin_begin(a, b, res, &ctx);
    if (st != OTI_OK){
        return st;
    }
    act = (ctx.aa > ctx.ab) ? ctx.aa : ctx.ab;
    if (ctx.m > 0){
        arg.A        = oarrdss_data(ctx.a);
        arg.B        = oarrdss_data(ctx.b);
        arg.inv_b0   = NULL;
        arg.inv_b0_w = NULL;
        arg.R        = oarrdss_data(ctx.out);
        arg.plan     = &ctx.plan;
        arg.grid     = &grid;
        arg.ka       = oarrdss_nbases(ctx.a);
        arg.kb       = oarrdss_nbases(ctx.b);
        arg.aa       = ctx.aa;
        arg.ab       = ctx.ab;
        arg.trc      = ctx.trc;
        arg.act      = act;
        arg.m        = ctx.m;
        arg.sa       = sa;
        arg.sb       = sb;
        st = dgoa_par_elems(ctx.m, 0.8, dgoa_axpby_real_chunk, &arg);
        if (st == OTI_OK && ctx.plan.nu > 0 && ctx.trc > 0){
            dgoa_par_2d_init(ctx.m, ctx.plan.nu, 0.5 * (double)act + 0.5, &grid);
            st = dgoa_par_2d_run(&grid, dgoa_axpby_chunk, &arg);
        }
    }
    return dgoa_bin_finish(&ctx, res, act, st);
}

int oarrdss_sum_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res){
    return dgoa_axpby_OO(1.0, arr1, 1.0, arr2, res);
}

int oarrdss_sub_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res){
    return dgoa_axpby_OO(1.0, arr1, -1.0, arr2, res);
}

static int dgoa_mul_real_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_ew_arg_t* g = (dgoa_ew_arg_t*)varg;
    uint64_t e0, e1, e;
    (void)worker;
    dgoa_chunk_bounds(chunk, g->m, &e0, &e1);
    for (e = e0; e < e1; e++){
        g->R[e] = g->A[e] * g->B[e];
    }
    return OTI_OK;
}

static int dgoa_mul_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_ew_arg_t* g = (dgoa_ew_arg_t*)varg;
    bases_t u0, u1;
    uint64_t e0, e1;
    (void)worker;
    dgoa_grid_bounds(g->grid, chunk, &u0, &u1, &e0, &e1);
    dgok_mul_pair_urange(g->A, g->ka, g->aa, g->B, g->kb, g->ab,
                         g->plan, g->trc, g->act, g->m, u0, u1, e0, e1, g->R);
    return OTI_OK;
}

int oarrdss_mul_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res){
    dgoa_bin_ctx_t ctx;
    dgoa_ew_arg_t arg;
    dgoa_par_2d_t grid;
    ord_t act;
    int st;

    st = dgoa_bin_begin(arr1, arr2, res, &ctx);
    if (st != OTI_OK){
        return st;
    }
    act = (ord_t)(ctx.aa + ctx.ab);
    if (act > ctx.trc){ act = ctx.trc; }
    if (ctx.m > 0){
        arg.A        = oarrdss_data(ctx.a);
        arg.B        = oarrdss_data(ctx.b);
        arg.inv_b0   = NULL;
        arg.inv_b0_w = NULL;
        arg.R        = oarrdss_data(ctx.out);
        arg.plan     = &ctx.plan;
        arg.grid     = &grid;
        arg.ka       = oarrdss_nbases(ctx.a);
        arg.kb       = oarrdss_nbases(ctx.b);
        arg.aa       = ctx.aa;
        arg.ab       = ctx.ab;
        arg.trc      = ctx.trc;
        arg.act      = act;
        arg.m        = ctx.m;
        arg.sa       = 1.0;
        arg.sb       = 1.0;
        st = dgoa_par_elems(ctx.m, 0.8, dgoa_mul_real_chunk, &arg);
        if (st == OTI_OK && ctx.plan.nu > 0 && ctx.trc > 0){
            double cost = dgok_onepass(ctx.trc, ctx.aa, ctx.ab)
                          ? dgok_onepass_ns(ctx.trc)
                          : (0.4 * (double)act * (double)((uint64_t)act + 1u) + 0.5);
            dgoa_par_2d_init(ctx.m, ctx.plan.nu, cost, &grid);
            st = dgoa_par_2d_run(&grid, dgoa_mul_chunk, &arg);
        }
    }
    return dgoa_bin_finish(&ctx, res, act, st);
}

static int dgoa_div_real_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_ew_arg_t* g = (dgoa_ew_arg_t*)varg;
    uint64_t e0, e1, e;
    (void)worker;
    dgoa_chunk_bounds(chunk, g->m, &e0, &e1);
    for (e = e0; e < e1; e++){
        coeff_t iv = 1.0 / g->B[e];
        g->inv_b0_w[e] = iv;
        g->R[e] = g->A[e] * iv;
    }
    return OTI_OK;
}

static int dgoa_div_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_ew_arg_t* g = (dgoa_ew_arg_t*)varg;
    uint64_t e0, e1, t0, t1, n, e;
    bases_t nu = g->plan->nu, u0, u1, u;
    ord_t p, q;
    (void)worker;

    dgoa_grid_bounds(g->grid, chunk, &u0, &u1, &e0, &e1);
    for (u = u0; u < u1; u++){
        int32_t ia = g->plan->path0 ? (int32_t)u : g->plan->ia[u];
        int32_t ib = g->plan->path0 ? (int32_t)u : g->plan->ib[u];
        if (ia >= 0 && ib >= 0 && dgok_onepass(g->trc, g->aa, g->ab)){
            dgk1_div_table[g->trc - DGK1_MIN_ORDER](
                g->R + e0, g->inv_b0 + e0,
                g->A + oarrdss_block_index(g->ka, 1, (bases_t)ia) * g->m + e0,
                (size_t)g->ka * (size_t)g->m,
                g->B + oarrdss_block_index(g->kb, 1, (bases_t)ib) * g->m + e0,
                (size_t)g->kb * (size_t)g->m,
                g->R + oarrdss_block_index(nu, 1, u) * g->m + e0, (size_t)nu * (size_t)g->m,
                (size_t)(e1 - e0));
            continue;
        }
        for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
            const coeff_t* inv_b0 = g->inv_b0 + t0;
            t1 = t0 + DGOK_TILE_ELEMS;
            if (t1 > e1){ t1 = e1; }
            n = t1 - t0;
            if (ib < 0){
                ord_t hi = (g->aa < g->act) ? g->aa : g->act;
                for (p = 1; p <= hi; p++){
                    const coeff_t* Ap = g->A + oarrdss_block_index(g->ka, p, (bases_t)ia) * g->m + t0;
                    coeff_t* Rp       = g->R + oarrdss_block_index(nu, p, u) * g->m + t0;
                    for (e = 0; e < n; e++){
                        Rp[e] = Ap[e] * inv_b0[e];
                    }
                }
                for (p = (ord_t)(hi + 1u); p <= g->trc; p++){
                    memset(g->R + oarrdss_block_index(nu, p, u) * g->m + t0, 0, (size_t)n * sizeof(coeff_t));
                }
            } else {
                for (p = 1; p <= g->act; p++){
                    coeff_t* Rp = g->R + oarrdss_block_index(nu, p, u) * g->m + t0;
                    ord_t qhi = (p < g->ab) ? p : g->ab;
                    if (ia >= 0 && p <= g->aa){
                        const coeff_t* Ap = g->A + oarrdss_block_index(g->ka, p, (bases_t)ia) * g->m + t0;
                        memcpy(Rp, Ap, (size_t)n * sizeof(coeff_t));
                    } else {
                        memset(Rp, 0, (size_t)n * sizeof(coeff_t));
                    }
                    for (q = 1; q <= qhi; q++){
                        const coeff_t* Bq = g->B + oarrdss_block_index(g->kb, q, (bases_t)ib) * g->m + t0;
                        const coeff_t* Rr = g->R + ((p == q) ? 0u : oarrdss_block_index(nu, (ord_t)(p - q), u)) * g->m + t0;
                        for (e = 0; e < n; e++){
                            Rp[e] -= Bq[e] * Rr[e];
                        }
                    }
                    for (e = 0; e < n; e++){
                        Rp[e] *= inv_b0[e];
                    }
                }
                for (p = (ord_t)(g->act + 1u); p <= g->trc; p++){
                    memset(g->R + oarrdss_block_index(nu, p, u) * g->m + t0, 0, (size_t)n * sizeof(coeff_t));
                }
            }
        }
    }
    return OTI_OK;
}

int oarrdss_div_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res){
    dgoa_bin_ctx_t ctx;
    dgoa_ew_arg_t arg;
    dgoa_par_2d_t grid;
    coeff_t inv_stk[DGOA_STACK_ELEMS];
    coeff_t* inv_buf = inv_stk;
    ord_t act;
    int st;

    st = dgoa_bin_begin(arr1, arr2, res, &ctx);
    if (st != OTI_OK){
        return st;
    }
    act = (ctx.ab > 0) ? ctx.trc : ctx.aa;
    if (ctx.m > 0){
        if (ctx.m > DGOA_STACK_ELEMS){
            inv_buf = (coeff_t*)malloc((size_t)ctx.m * sizeof(coeff_t));
            if (inv_buf == NULL){
                return dgoa_bin_finish(&ctx, res, act, OTI_ERR_MEMORY);
            }
        }
        arg.A        = oarrdss_data(ctx.a);
        arg.B        = oarrdss_data(ctx.b);
        arg.inv_b0   = inv_buf;
        arg.inv_b0_w = inv_buf;
        arg.R        = oarrdss_data(ctx.out);
        arg.plan     = &ctx.plan;
        arg.grid     = &grid;
        arg.ka       = oarrdss_nbases(ctx.a);
        arg.kb       = oarrdss_nbases(ctx.b);
        arg.aa       = ctx.aa;
        arg.ab       = ctx.ab;
        arg.trc      = ctx.trc;
        arg.act      = act;
        arg.m        = ctx.m;
        arg.sa       = 1.0;
        arg.sb       = 1.0;
        st = dgoa_par_elems(ctx.m, 3.0, dgoa_div_real_chunk, &arg);
        if (st == OTI_OK && ctx.plan.nu > 0 && ctx.trc > 0){
            double cost = dgok_onepass(ctx.trc, ctx.aa, ctx.ab)
                          ? dgok_onepass_ns(ctx.trc)
                          : (0.5 * (double)act * (double)((uint64_t)act + 1u) + 0.5);
            dgoa_par_2d_init(ctx.m, ctx.plan.nu, cost, &grid);
            st = dgoa_par_2d_run(&grid, dgoa_div_chunk, &arg);
        }
        if (inv_buf != inv_stk){
            free(inv_buf);
        }
    }
    return dgoa_bin_finish(&ctx, res, act, st);
}

// Scalar-array wrappers reuse OO cleanly via 0-D oarrdss_t wrapper (zero extra kernel code).
int oarrdss_sum_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res){
    oarrdss_t sc; int st;
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sum_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrdss_sub_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res){
    oarrdss_t sc; int st;
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sub_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrdss_sub_Oo_to(const oarrdss_t* arr1, const dssotinum_t* num, oarrdss_t* res){
    oarrdss_t sc; int st;
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sub_OO_to(arr1, &sc, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrdss_mul_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res){
    oarrdss_t sc; int st;
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_mul_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrdss_div_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res){
    oarrdss_t sc; int st;
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_div_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrdss_div_Oo_to(const oarrdss_t* arr1, const dssotinum_t* num, oarrdss_t* res){
    oarrdss_t sc; int st;
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_div_OO_to(arr1, &sc, res); }
    oarrdss_free(&sc);
    return st;
}

// Operands of an operation between a real number and an array (res = val op arr1), done in one pass.
typedef struct {
    const coeff_t* A;      ///< Input coefficients; equal to R when the operation runs in place.
    coeff_t*       R;      ///< Output coefficients.
    oarrdss_t*     out;    ///< res, or &local when res cannot be written directly.
    oarrdss_t      local;
    uint64_t       sz;     ///< Coefficients in the real block.
    uint64_t       n;      ///< Leading coefficients the caller computes; the others are already in R.
} dgoa_ro_t;

// Lays out the result as arr1 and copies the coefficients the operation leaves unchanged: all the
// imaginary blocks when real_only is set, otherwise only the blocks above the active order.
static int dgoa_ro_begin(const oarrdss_t* arr1, oarrdss_t* res, int real_only, dgoa_ro_t* w){
    size_t nreals = 0;
    int direct, layout, st;

    if (arr1 == NULL || res == NULL || dgob_check_kind(arr1) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    oarrdss_init_empty(&w->local);
    direct = dgob_res_direct(res);
    layout = (oarrdss_data(arr1) != NULL) ? dgob_compact_layout(arr1) : DGOB_LAYOUT_NONE;

    if (arr1 == res && direct && layout != DGOB_LAYOUT_NONE){
        w->out = res;
        w->A   = oarrdss_data(res);
    } else {
        w->out = (direct && arr1 != res) ? res : &w->local;
        if (layout == DGOB_LAYOUT_NONE
            || (oarrdss_data(w->out) != NULL
                && nd_may_share_memory(&w->out->blocks, &arr1->blocks) != ND_SHARE_NONE)){
            // Strided or overlapping input: gather it first, then work in place.
            st = oarrdss_copy_to(arr1, w->out);
            if (st != OTI_OK){
                oarrdss_free(&w->local);
                return st;
            }
            w->A = oarrdss_data(w->out);
        } else {
            dgob_shape_t s = dgob_shape_of(arr1);
            s.layout = (layout == DGOB_LAYOUT_C) ? ND_LAYOUT_C : ND_LAYOUT_F;
            st = dgob_result_shape_kind(w->out, dgob_kind_of(arr1), oarrdss_bases(arr1),
                                        oarrdss_nbases(arr1), &s, oarrdss_trc_order(arr1), &nreals);
            if (st != OTI_OK){
                oarrdss_free(&w->local);
                return st;
            }
            oarrdss_set_act_order(w->out, oarrdss_act_order(arr1));
            w->A = oarrdss_data(arr1);
        }
    }

    w->R  = oarrdss_data(w->out);
    w->sz = oarrdss_size(w->out);
    w->n  = w->sz;
    if (!real_only){
        w->n *= 1u + (uint64_t)oarrdss_nbases(w->out) * (uint64_t)oarrdss_act_order(w->out);
    }
    if (nreals > w->n){
        memcpy(w->R + w->n, w->A + w->n, (nreals - (size_t)w->n) * sizeof(coeff_t));
    }
    return OTI_OK;
}

static int dgoa_ro_finish(dgoa_ro_t* w, oarrdss_t* res){
    return (w->out == &w->local) ? dgob_store(&w->local, res) : OTI_OK;
}

// R[i] = EXPR(x) with x = A[i], for i in [I0, I1). The in-place loop is separate because the compiler
// only vectorizes the general one when A and R do not overlap.
#define DGOA_RO_LOOP(W, I0, I1, EXPR) do {                                                                \
    const coeff_t* A_ = (W)->A;                                                                           \
    coeff_t* R_ = (W)->R;                                                                                 \
    uint64_t i_, i1_ = (I1);                                                                              \
    if (A_ == R_){                                                                                        \
        for (i_ = (I0); i_ < i1_; i_++){ coeff_t x = R_[i_]; R_[i_] = (EXPR); }                           \
    } else {                                                                                              \
        for (i_ = (I0); i_ < i1_; i_++){ coeff_t x = A_[i_]; R_[i_] = (EXPR); }                           \
    }                                                                                                     \
} while (0)

int oarrdss_sum_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res){
    dgoa_ro_t w;
    int st = dgoa_ro_begin(arr1, res, 1, &w);
    if (st != OTI_OK){
        return st;
    }
    DGOA_RO_LOOP(&w, 0, w.n, x + val);
    return dgoa_ro_finish(&w, res);
}

int oarrdss_sub_Or_to(const oarrdss_t* arr1, coeff_t val, oarrdss_t* res){
    return oarrdss_sum_rO_to(-val, arr1, res);
}

int oarrdss_sub_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res){
    dgoa_ro_t w;
    int st = dgoa_ro_begin(arr1, res, 0, &w);
    if (st != OTI_OK){
        return st;
    }
    DGOA_RO_LOOP(&w, 0, w.sz, val - x);
    DGOA_RO_LOOP(&w, w.sz, w.n, -x);
    return dgoa_ro_finish(&w, res);
}

int oarrdss_mul_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res){
    dgoa_ro_t w;
    int st = dgoa_ro_begin(arr1, res, 0, &w);
    if (st != OTI_OK){
        return st;
    }
    DGOA_RO_LOOP(&w, 0, w.n, x * val);
    return dgoa_ro_finish(&w, res);
}

int oarrdss_div_Or_to(const oarrdss_t* arr1, coeff_t val, oarrdss_t* res){
    dgoa_ro_t w;
    int st = dgoa_ro_begin(arr1, res, 0, &w);
    if (st != OTI_OK){
        return st;
    }
    DGOA_RO_LOOP(&w, 0, w.n, x / val);
    return dgoa_ro_finish(&w, res);
}

#undef DGOA_RO_LOOP

int oarrdss_div_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res){
    oarrdss_t sc; int st;
    oarrdss_init_empty(&sc);
    st = oarrdss_zeros_nd_kind_to(dgob_kind_of(arr1), NULL, 0, 0, NULL, ND_LAYOUT_F, 0, &sc);
    if (st == OTI_OK){
        oarrdss_data(&sc)[0] = val;
        st = oarrdss_div_OO_to(&sc, arr1, res);
    }
    oarrdss_free(&sc);
    return st;
}

int oarrdss_neg_to(const oarrdss_t* arr1, oarrdss_t* res){
    return oarrdss_mul_rO_to(-1.0, arr1, res);
}

int oarrdss_abs_to(const oarrdss_t* arr1, oarrdss_t* res){
    oarrdss_t local; oarrdss_t* dst;
    bases_t k, u; ord_t act, p; uint64_t sz, e;
    int st;
    if (arr1 == NULL || res == NULL || dgob_check_kind(arr1) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    oarrdss_init_empty(&local);
    dst = (dgob_res_direct(res) && arr1 != res) ? res : &local;
    st = oarrdss_copy_to(arr1, dst);
    if (st == OTI_OK){
        coeff_t* d = oarrdss_data(dst);
        sz  = oarrdss_size(dst);
        k   = oarrdss_nbases(dst);
        act = oarrdss_act_order(dst);
        for (e = 0; e < sz; e++){
            coeff_t re = d[e];
            if (re < 0.0){
                d[e] = -re;
                for (p = 1; p <= act; p++){
                    uint64_t off = oarrdss_order_offset(k, p);
                    for (u = 0; u < k; u++){
                        d[(off + u) * sz + e] = -d[(off + u) * sz + e];
                    }
                }
            } else if (re == 0.0){
                d[e] = 0.0;
                for (u = 0; u < k; u++){
                    int sgn = 0;
                    for (p = 1; p <= act; p++){
                        coeff_t v = d[oarrdss_block_index(k, p, u) * sz + e];
                        if (v != 0.0){
                            sgn = (v < 0.0) ? -1 : 1;
                            break;
                        }
                    }
                    if (sgn < 0){
                        for (p = 1; p <= act; p++){
                            coeff_t* ptr = &d[oarrdss_block_index(k, p, u) * sz + e];
                            *ptr = -(*ptr);
                        }
                    }
                }
            }
        }
    }
    return (dst == &local) ? (st == OTI_OK ? dgob_store(&local, res) : (oarrdss_free(&local), st)) : st;
}

// -------------------------------------------------------------------------------------------------------
// -------------------------     ELEMENTARY FUNCTIONS (PHASE 0b HYBRID)     ------------------------------
// -------------------------------------------------------------------------------------------------------

enum {
    DGOA_FN_EXP = 0,
    DGOA_FN_LOG,
    DGOA_FN_LOG10,
    DGOA_FN_LOGB,
    DGOA_FN_SQRT,
    DGOA_FN_CBRT,
    DGOA_FN_POW,
    DGOA_FN_SIN,
    DGOA_FN_COS,
    DGOA_FN_TAN,
    DGOA_FN_SINH,
    DGOA_FN_COSH,
    DGOA_FN_TANH,
    DGOA_FN_ATAN,
    DGOA_FN_ATANH,
    DGOA_FN_ASIN,
    DGOA_FN_ACOS,
    DGOA_FN_ASINH,
    DGOA_FN_ACOSH,
    DGOA_FN_ERF
};

typedef struct {
    const coeff_t*       A;
    coeff_t*             R;
    coeff_t*             R2;    ///< Optional second output (for sincos / sinhcosh).
    const coeff_t*       table; ///< Contiguous (trc+1, m) Taylor table for Method B.
    coeff_t*             table_w;
    const coeff_t*       aux0;  ///< Optional real companion array (Method A).
    coeff_t*             aux0_w;
    const dgoa_par_2d_t* grid;
    bases_t              k;
    ord_t                trc;
    ord_t                act;
    uint64_t             m;
    int                  fn;
    coeff_t              param; ///< Exponent for pow / log base scale.
} dgoa_fn_arg_t;

static void dgoa_taylor1d_dispatch(int fn, coeff_t x0, ord_t trc, coeff_t param, coeff_t* c){
    switch (fn){
        case DGOA_FN_EXP:   dgsf_taylor1d_exp(x0, trc, c); break;
        case DGOA_FN_LOG:   dgsf_taylor1d_log(x0, trc, c); break;
        case DGOA_FN_LOG10: {
            ord_t p;
            dgsf_taylor1d_log(x0, trc, c);
            for (p = 0; p <= trc; p++){ c[p] *= 0.4342944819032518276511289; }
            break;
        }
        case DGOA_FN_LOGB: {
            ord_t p;
            dgsf_taylor1d_log(x0, trc, c);
            for (p = 0; p <= trc; p++){ c[p] *= param; }
            break;
        }
        case DGOA_FN_SQRT:  dgsf_taylor1d_sqrt(x0, trc, c); break;
        case DGOA_FN_CBRT:  dgsf_taylor1d_cbrt(x0, trc, c); break;
        case DGOA_FN_POW:   dgsf_taylor1d_pow(x0, param, trc, c); break;
        case DGOA_FN_SIN:   dgsf_taylor1d_sincos(x0, trc, c, NULL); break;
        case DGOA_FN_COS:   dgsf_taylor1d_sincos(x0, trc, NULL, c); break;
        case DGOA_FN_SINH:  dgsf_taylor1d_sinhcosh(x0, trc, c, NULL); break;
        case DGOA_FN_COSH:  dgsf_taylor1d_sinhcosh(x0, trc, NULL, c); break;
        case DGOA_FN_TAN:   dgsf_taylor1d_tan_tanh(x0, trc, 0, c); break;
        case DGOA_FN_TANH:  dgsf_taylor1d_tan_tanh(x0, trc, 1, c); break;
        case DGOA_FN_ATAN:  dgsf_taylor1d_atan_atanh(x0, trc, 0, c); break;
        case DGOA_FN_ATANH: dgsf_taylor1d_atan_atanh(x0, trc, 1, c); break;
        case DGOA_FN_ASIN:  dgsf_taylor1d_inv_sc(x0, trc, 0, c); break;
        case DGOA_FN_ACOS:  dgsf_taylor1d_inv_sc(x0, trc, 1, c); break;
        case DGOA_FN_ASINH: dgsf_taylor1d_inv_sc(x0, trc, 2, c); break;
        case DGOA_FN_ACOSH: dgsf_taylor1d_inv_sc(x0, trc, 3, c); break;
        case DGOA_FN_ERF:   dgsf_taylor1d_erf(x0, trc, c); break;
        default: break;
    }
}

static inline coeff_t dgoa_eval_real(int fn, coeff_t x, coeff_t param){
    switch (fn){
        case DGOA_FN_EXP:   return exp(x);
        case DGOA_FN_LOG:   return log(x);
        case DGOA_FN_LOG10: return log10(x);
        case DGOA_FN_LOGB:  return log(x) * param;
        case DGOA_FN_SQRT:  return sqrt(x);
        case DGOA_FN_CBRT:  return cbrt(x);
        case DGOA_FN_POW:   return pow(x, param);
        case DGOA_FN_SIN:   return sin(x);
        case DGOA_FN_COS:   return cos(x);
        case DGOA_FN_TAN:   return tan(x);
        case DGOA_FN_SINH:  return sinh(x);
        case DGOA_FN_COSH:  return cosh(x);
        case DGOA_FN_TANH:  return tanh(x);
        case DGOA_FN_ATAN:  return atan(x);
        case DGOA_FN_ATANH: return atanh(x);
        case DGOA_FN_ASIN:  return asin(x);
        case DGOA_FN_ACOS:  return acos(x);
        case DGOA_FN_ASINH: return asinh(x);
        case DGOA_FN_ACOSH: return acosh(x);
        case DGOA_FN_ERF:   return erf(x);
        default: return 0.0;
    }
}

// Method B pre-pass: fill contiguous C[(trc+1)*m] once per element and copy real part to R[0..m).
static int dgoa_fill_taylor_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_fn_arg_t* g = (dgoa_fn_arg_t*)varg;
    uint64_t e0, e1, e, m = g->m;
    ord_t trc = g->trc, p;
    coeff_t c[_MAXORDER_OTI + 1];
    coeff_t* C0 = g->table_w;
    coeff_t* C1 = C0 + m;
    (void)worker;

    dgoa_chunk_bounds(chunk, m, &e0, &e1);
    if (trc == 1){
        switch (g->fn){
            case DGOA_FN_EXP:
                for (e = e0; e < e1; e++){
                    coeff_t v = exp(g->A[e]);
                    C0[e] = v; C1[e] = v; g->R[e] = v;
                }
                return OTI_OK;
            case DGOA_FN_SIN:
                for (e = e0; e < e1; e++){
                    coeff_t x = g->A[e], v = sin(x);
                    C0[e] = v; C1[e] = cos(x); g->R[e] = v;
                }
                return OTI_OK;
            case DGOA_FN_COS:
                for (e = e0; e < e1; e++){
                    coeff_t x = g->A[e], v = cos(x);
                    C0[e] = v; C1[e] = -sin(x); g->R[e] = v;
                }
                return OTI_OK;
            case DGOA_FN_LOG:
                for (e = e0; e < e1; e++){
                    coeff_t x = g->A[e], v = log(x);
                    C0[e] = v; C1[e] = 1.0 / x; g->R[e] = v;
                }
                return OTI_OK;
            case DGOA_FN_SQRT:
                for (e = e0; e < e1; e++){
                    coeff_t v = sqrt(g->A[e]);
                    C0[e] = v; C1[e] = 0.5 / v; g->R[e] = v;
                }
                return OTI_OK;
            default:
                break;
        }
    }
    for (e = e0; e < e1; e++){
        dgoa_taylor1d_dispatch(g->fn, g->A[e], trc, g->param, c);
        g->R[e] = c[0];
        for (p = 0; p <= trc; p++){
            C0[(size_t)p * (size_t)m + e] = c[p];
        }
    }
    return OTI_OK;
}

// Method B imaginary pass: tiled element-innermost SIMD composition over (u, e) grid.
static int dgoa_fn_taylor_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_fn_arg_t* g = (dgoa_fn_arg_t*)varg;
    uint64_t e0, e1, t0, t1, n, e, m = g->m;
    bases_t k = g->k, u0, u1, u;
    ord_t trc = g->trc, act = g->act, p, q, i;
    (void)worker;

    dgoa_grid_bounds(g->grid, chunk, &u0, &u1, &e0, &e1);
    if (act == 1){
        coeff_t acc[DGOK_TILE_ELEMS];
        for (u = u0; u < u1; u++){
            uint64_t b1 = oarrdss_block_index(k, 1, u);
            for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
                const coeff_t* A1 = g->A + b1 * m + t0;
                const coeff_t* c1 = g->table + m + t0;
                coeff_t* R1       = g->R + b1 * m + t0;
                t1 = t0 + DGOK_TILE_ELEMS;
                if (t1 > e1){ t1 = e1; }
                n = t1 - t0;
                for (e = 0; e < n; e++){
                    coeff_t a1 = A1[e];
                    acc[e] = a1;
                    R1[e] = c1[e] * a1;
                }
                for (p = 2; p <= trc; p++){
                    const coeff_t* cp = g->table + (size_t)p * (size_t)m + t0;
                    coeff_t* Rp       = g->R + oarrdss_block_index(k, p, u) * m + t0;
                    for (e = 0; e < n; e++){
                        coeff_t ap = acc[e] * A1[e];
                        acc[e] = ap;
                        Rp[e] = cp[e] * ap;
                    }
                }
            }
        }
        return OTI_OK;
    }

    {
        coeff_t pw_stk[DGOA_STACK_TILE_ORD * DGOK_TILE_ELEMS];
        coeff_t nx_stk[DGOA_STACK_TILE_ORD * DGOK_TILE_ELEMS];
        coeff_t* pw = pw_stk;
        coeff_t* nx = nx_stk;
        if (trc > DGOA_STACK_TILE_ORD){
            size_t sz = (size_t)trc * (size_t)DGOK_TILE_ELEMS;
            pw = (coeff_t*)malloc(2u * sz * sizeof(coeff_t));
            if (pw == NULL){
                return OTI_ERR_MEMORY;
            }
            nx = pw + sz;
        }
        for (u = u0; u < u1; u++){
            for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
                const coeff_t* c1 = g->table + m + t0;
                t1 = t0 + DGOK_TILE_ELEMS;
                if (t1 > e1){ t1 = e1; }
                n = t1 - t0;
                for (p = 1; p <= trc; p++){
                    coeff_t* pwp = pw + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                    coeff_t* Rp  = g->R + oarrdss_block_index(k, p, u) * m + t0;
                    if (p <= act){
                        const coeff_t* Ap = g->A + oarrdss_block_index(k, p, u) * m + t0;
                        for (e = 0; e < n; e++){
                            coeff_t v = Ap[e];
                            pwp[e] = v;
                            Rp[e] = c1[e] * v;
                        }
                    } else {
                        memset(pwp, 0, (size_t)n * sizeof(coeff_t));
                        memset(Rp,  0, (size_t)n * sizeof(coeff_t));
                    }
                }
                for (i = 2; i <= trc; i++){
                    const coeff_t* ci = g->table + (size_t)i * (size_t)m + t0;
                    for (p = i; p <= trc; p++){
                        coeff_t* nxp = nx + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                        ord_t qlo = (p > act) ? (ord_t)(p - act) : (ord_t)(i - 1u);
                        if (qlo < (ord_t)(i - 1u)){ qlo = (ord_t)(i - 1u); }
                        if (qlo < p){
                            const coeff_t* pwq = pw + (size_t)(qlo - 1u) * DGOK_TILE_ELEMS;
                            const coeff_t* Ad  = g->A + oarrdss_block_index(k, (ord_t)(p - qlo), u) * m + t0;
                            for (e = 0; e < n; e++){
                                nxp[e] = pwq[e] * Ad[e];
                            }
                            for (q = (ord_t)(qlo + 1u); q < p; q++){
                                pwq = pw + (size_t)(q - 1u) * DGOK_TILE_ELEMS;
                                Ad  = g->A + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0;
                                for (e = 0; e < n; e++){
                                    nxp[e] += pwq[e] * Ad[e];
                                }
                            }
                        } else {
                            memset(nxp, 0, (size_t)n * sizeof(coeff_t));
                        }
                    }
                    for (p = i; p <= trc; p++){
                        coeff_t* pwp = pw + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                        coeff_t* nxp = nx + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                        coeff_t* Rp  = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        for (e = 0; e < n; e++){
                            coeff_t v = nxp[e];
                            pwp[e] = v;
                            Rp[e] += ci[e] * v;
                        }
                    }
                }
            }
        }
        if (pw != pw_stk){
            free(pw);
        }
    }
    return OTI_OK;
}

// Method A pre-pass: evaluate real part (and optional companion series) ONCE per element.
static int dgoa_fn_real_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_fn_arg_t* g = (dgoa_fn_arg_t*)varg;
    uint64_t e0, e1, e;
    (void)worker;
    dgoa_chunk_bounds(chunk, g->m, &e0, &e1);
    switch (g->fn){
        case DGOA_FN_SIN:
            if (g->R2 != NULL){
                for (e = e0; e < e1; e++){
                    coeff_t x = g->A[e];
                    g->R[e] = sin(x); g->R2[e] = cos(x);
                }
            } else {
                for (e = e0; e < e1; e++){
                    coeff_t x = g->A[e];
                    g->R[e] = sin(x); g->aux0_w[e] = cos(x);
                }
            }
            break;
        case DGOA_FN_COS:
            for (e = e0; e < e1; e++){
                coeff_t x = g->A[e];
                g->R[e] = cos(x); g->aux0_w[e] = sin(x);
            }
            break;
        case DGOA_FN_SINH:
            if (g->R2 != NULL){
                for (e = e0; e < e1; e++){
                    coeff_t x = g->A[e];
                    g->R[e] = sinh(x); g->R2[e] = cosh(x);
                }
            } else {
                for (e = e0; e < e1; e++){
                    coeff_t x = g->A[e];
                    g->R[e] = sinh(x); g->aux0_w[e] = cosh(x);
                }
            }
            break;
        case DGOA_FN_COSH:
            for (e = e0; e < e1; e++){
                coeff_t x = g->A[e];
                g->R[e] = cosh(x); g->aux0_w[e] = sinh(x);
            }
            break;
        case DGOA_FN_ASIN:
            for (e = e0; e < e1; e++){
                coeff_t x = g->A[e];
                g->R[e] = asin(x); g->aux0_w[e] = sqrt(1.0 - x * x);
            }
            break;
        case DGOA_FN_ACOS:
            for (e = e0; e < e1; e++){
                coeff_t x = g->A[e];
                g->R[e] = acos(x); g->aux0_w[e] = sqrt(1.0 - x * x);
            }
            break;
        case DGOA_FN_ASINH:
            for (e = e0; e < e1; e++){
                coeff_t x = g->A[e];
                g->R[e] = asinh(x); g->aux0_w[e] = sqrt(1.0 + x * x);
            }
            break;
        case DGOA_FN_ACOSH:
            for (e = e0; e < e1; e++){
                coeff_t x = g->A[e];
                g->R[e] = acosh(x); g->aux0_w[e] = sqrt(x * x - 1.0);
            }
            break;
        default:
            for (e = e0; e < e1; e++){
                g->R[e] = dgoa_eval_real(g->fn, g->A[e], g->param);
            }
            break;
    }
    return OTI_OK;
}

// Cost of the one-pass kernel of a function in ns per (basis, element); 0 if there is none for these
// orders. paired: sine and cosine are both requested.
static double dgoa_onepass_cost(int fn, ord_t trc, ord_t act, int paired){
    if (!dgok_onepass(trc, act, act)){
        return 0.0;
    }
    switch (fn){
        case DGOA_FN_EXP:
        case DGOA_FN_LOG:
        case DGOA_FN_LOG10:
        case DGOA_FN_LOGB:
        case DGOA_FN_SQRT:
            return dgok_onepass_ns(trc);
        case DGOA_FN_SIN:
        case DGOA_FN_SINH:
            if (paired && trc > DGK1_SINCOS_MAX_ORDER){
                return 0.0;
            }
            if (paired){
                // Its 2 trc output blocks compete for cache sets from order 5 on.
                return ((trc < 5) ? 2.0 : 4.0) * dgok_onepass_ns(trc);
            }
            return 1.3 * dgok_onepass_ns(trc);
        case DGOA_FN_COS:
        case DGOA_FN_COSH:
            return 1.3 * dgok_onepass_ns(trc);
        default:
            return 0.0;
    }
}

// One-pass kernels of Method A for bases [u0, u1) and elements [e0, e1). Returns 0, having done nothing,
// if there is none for this function and these orders.
static int dgoa_fn_onepass(const dgoa_fn_arg_t* g, bases_t u0, bases_t u1, uint64_t e0, uint64_t e1){
    size_t sk = (size_t)g->k * (size_t)g->m, n = (size_t)(e1 - e0);
    size_t im = (size_t)oarrdss_block_index(g->k, 1, 0) * (size_t)g->m + (size_t)e0;
    const coeff_t* A0 = g->A + e0;
    const coeff_t* R0 = g->R + e0;
    ord_t i;
    bases_t u;

    if (!(dgoa_onepass_cost(g->fn, g->trc, g->act, g->R2 != NULL) > 0.0)){
        return 0;
    }
    i = (ord_t)(g->trc - DGK1_MIN_ORDER);

    for (u = u0; u < u1; u++){
        size_t off        = im + (size_t)u * (size_t)g->m;
        const coeff_t* Au = g->A + off;
        coeff_t* Ru       = g->R + off;

        switch (g->fn){
            case DGOA_FN_EXP:
                dgk1_exp_table[i](R0, Au, sk, Ru, sk, n);
                break;
            case DGOA_FN_LOG:
                dgk1_log_table[i](A0, Au, sk, Ru, sk, 1.0, n);
                break;
            case DGOA_FN_LOG10:
                dgk1_log_table[i](A0, Au, sk, Ru, sk, DGOA_INV_LN10, n);
                break;
            case DGOA_FN_LOGB:
                dgk1_log_table[i](A0, Au, sk, Ru, sk, g->param, n);
                break;
            case DGOA_FN_SQRT:
                dgk1_sqrt_table[i](R0, Au, sk, Ru, sk, n);
                break;
            case DGOA_FN_SIN:
            case DGOA_FN_SINH: {
                coeff_t sgn = (g->fn == DGOA_FN_SIN) ? -1.0 : 1.0;
                if (g->R2 != NULL){
                    dgk1_sincos_table[i](R0, g->R2 + e0, Au, sk, Ru, g->R2 + off, sk, sgn, n);
                } else {
                    dgk1_sin_table[i](R0, g->aux0 + e0, Au, sk, Ru, sk, sgn, n);
                }
                break;
            }
            case DGOA_FN_COS:
            case DGOA_FN_COSH:
                dgk1_cos_table[i](g->aux0 + e0, R0, Au, sk, Ru, sk,
                                  (g->fn == DGOA_FN_COS) ? -1.0 : 1.0, n);
                break;
            default:
                return 0;
        }
    }
    return 1;
}

// Method A imaginary pass: tiled element-innermost unit-stride SIMD ODE recurrences.
static int dgoa_fn_ode_chunk(void* varg, int64_t chunk, int32_t worker){
    dgoa_fn_arg_t* g = (dgoa_fn_arg_t*)varg;
    uint64_t e0, e1, t0, t1, n, e, m = g->m;
    bases_t k = g->k, u0, u1, u;
    ord_t trc = g->trc, act = g->act, p, q;
    coeff_t tmp0[DGOK_TILE_ELEMS];
    coeff_t tmp1[DGOK_TILE_ELEMS];
    coeff_t acc[DGOK_TILE_ELEMS];
    coeff_t W_stk[DGOA_STACK_TILE_ORD * DGOK_TILE_ELEMS];
    coeff_t* W = W_stk;
    int need_W = (g->fn == DGOA_FN_CBRT || g->fn == DGOA_FN_TAN || g->fn == DGOA_FN_TANH
                  || g->fn == DGOA_FN_ATAN || g->fn == DGOA_FN_ATANH
                  || g->fn == DGOA_FN_ASIN || g->fn == DGOA_FN_ACOS
                  || g->fn == DGOA_FN_ASINH || g->fn == DGOA_FN_ACOSH
                  || ((g->fn == DGOA_FN_SIN || g->fn == DGOA_FN_COS
                       || g->fn == DGOA_FN_SINH || g->fn == DGOA_FN_COSH) && g->R2 == NULL));
    (void)worker;

    dgoa_grid_bounds(g->grid, chunk, &u0, &u1, &e0, &e1);
    if (dgoa_fn_onepass(g, u0, u1, e0, e1)){
        return OTI_OK;
    }
    if (need_W && trc > DGOA_STACK_TILE_ORD){
        W = (coeff_t*)malloc((size_t)trc * (size_t)DGOK_TILE_ELEMS * sizeof(coeff_t));
        if (W == NULL){
            return OTI_ERR_MEMORY;
        }
    }

    for (u = u0; u < u1; u++){
        for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
            const coeff_t* A0 = g->A + t0;
            const coeff_t* R0 = g->R + t0;
            t1 = t0 + DGOK_TILE_ELEMS;
            if (t1 > e1){ t1 = e1; }
            n = t1 - t0;

            switch (g->fn){
                case DGOA_FN_EXP:
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t* Rp   = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        ord_t qhi     = (p < act) ? p : act;
                        const coeff_t* A1 = g->A + oarrdss_block_index(k, 1, u) * m + t0;
                        const coeff_t* Rr = (p == 1) ? R0 : (g->R + oarrdss_block_index(k, (ord_t)(p - 1u), u) * m + t0);
                        for (e = 0; e < n; e++){
                            Rp[e] = A1[e] * Rr[e];
                        }
                        for (q = 2; q <= qhi; q++){
                            coeff_t qd = (coeff_t)q;
                            const coeff_t* Aq = g->A + oarrdss_block_index(k, q, u) * m + t0;
                            Rr = (p == q) ? R0 : (g->R + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0);
                            for (e = 0; e < n; e++){
                                Rp[e] += (qd * Aq[e]) * Rr[e];
                            }
                        }
                        if (p > 1){
                            for (e = 0; e < n; e++){
                                Rp[e] *= inv_p;
                            }
                        }
                    }
                    break;

                case DGOA_FN_LOG:
                case DGOA_FN_LOG10:
                case DGOA_FN_LOGB: {
                    coeff_t sc = (g->fn == DGOA_FN_LOG10) ? DGOA_INV_LN10
                                 : ((g->fn == DGOA_FN_LOGB) ? g->param : 1.0);
                    for (e = 0; e < n; e++){
                        tmp0[e] = 1.0 / A0[e];
                    }
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t* Rp   = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        ord_t qlo     = (p > act) ? (ord_t)(p - act) : 1u;
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = qlo; q < p; q++){
                            coeff_t qd = (coeff_t)q;
                            const coeff_t* Rq = g->R + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Ad = g->A + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0;
                            for (e = 0; e < n; e++){
                                acc[e] += (qd * Rq[e]) * Ad[e];
                            }
                        }
                        if (p <= act){
                            const coeff_t* Ap = g->A + oarrdss_block_index(k, p, u) * m + t0;
                            for (e = 0; e < n; e++){
                                Rp[e] = (Ap[e] - acc[e] * inv_p) * tmp0[e];
                            }
                        } else {
                            for (e = 0; e < n; e++){
                                Rp[e] = (-acc[e] * inv_p) * tmp0[e];
                            }
                        }
                    }
                    if (g->fn != DGOA_FN_LOG){
                        for (p = 1; p <= trc; p++){
                            coeff_t* Rp = g->R + oarrdss_block_index(k, p, u) * m + t0;
                            for (e = 0; e < n; e++){
                                Rp[e] *= sc;
                            }
                        }
                    }
                    break;
                }

                case DGOA_FN_SQRT:
                    for (e = 0; e < n; e++){
                        tmp0[e] = 0.5 / R0[e];
                    }
                    for (p = 1; p <= trc; p++){
                        coeff_t* Rp = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = 1; q < p; q++){
                            const coeff_t* Rq = g->R + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Rr = g->R + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0;
                            for (e = 0; e < n; e++){
                                acc[e] += Rq[e] * Rr[e];
                            }
                        }
                        if (p <= act){
                            const coeff_t* Ap = g->A + oarrdss_block_index(k, p, u) * m + t0;
                            for (e = 0; e < n; e++){
                                Rp[e] = (Ap[e] - acc[e]) * tmp0[e];
                            }
                        } else {
                            for (e = 0; e < n; e++){
                                Rp[e] = (-acc[e]) * tmp0[e];
                            }
                        }
                    }
                    break;

                case DGOA_FN_CBRT:
                    // 3 * s * r' = a', s = r^2 (exact factor of 3 from Phase 1 fix).
                    for (e = 0; e < n; e++){
                        coeff_t s0 = R0[e] * R0[e];
                        tmp0[e] = 1.0 / (3.0 * s0);
                        tmp1[e] = 1.0 / s0;
                    }
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t* Rp   = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = 1; q < p; q++){
                            coeff_t qd = (coeff_t)q;
                            const coeff_t* Rq = g->R + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Wd = W + (size_t)(p - q - 1u) * DGOK_TILE_ELEMS;
                            for (e = 0; e < n; e++){
                                acc[e] += (qd * Rq[e]) * Wd[e];
                            }
                        }
                        if (p <= act){
                            const coeff_t* Ap = g->A + oarrdss_block_index(k, p, u) * m + t0;
                            for (e = 0; e < n; e++){
                                Rp[e] = (Ap[e] - 3.0 * acc[e] * inv_p) * tmp0[e];
                            }
                        } else {
                            for (e = 0; e < n; e++){
                                Rp[e] = -(acc[e] * inv_p) * tmp1[e];
                            }
                        }
                        if (p < trc){
                            coeff_t* Wp = W + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                            memset(Wp, 0, (size_t)n * sizeof(coeff_t));
                            for (q = 0; q <= p; q++){
                                const coeff_t* Rq = (q == 0) ? R0 : (g->R + oarrdss_block_index(k, q, u) * m + t0);
                                const coeff_t* Rr = (q == p) ? R0 : (g->R + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0);
                                for (e = 0; e < n; e++){
                                    Wp[e] += Rq[e] * Rr[e];
                                }
                            }
                        }
                    }
                    break;

                case DGOA_FN_POW: {
                    coeff_t alpha = g->param;
                    for (e = 0; e < n; e++){
                        tmp0[e] = 1.0 / A0[e];
                    }
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t pd    = (coeff_t)p;
                        coeff_t* Rp   = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        ord_t qhi     = (p < act) ? p : act;
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = 1; q <= qhi; q++){
                            coeff_t cpq = (alpha + 1.0) * (coeff_t)q - pd;
                            const coeff_t* Aq = g->A + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Rr = (p == q) ? R0 : (g->R + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0);
                            for (e = 0; e < n; e++){
                                acc[e] += (cpq * Aq[e]) * Rr[e];
                            }
                        }
                        for (e = 0; e < n; e++){
                            Rp[e] = (acc[e] * tmp0[e]) * inv_p;
                        }
                    }
                    break;
                }

                case DGOA_FN_SIN:
                case DGOA_FN_COS:
                case DGOA_FN_SINH:
                case DGOA_FN_COSH: {
                    int is_trig  = (g->fn == DGOA_FN_SIN || g->fn == DGOA_FN_COS);
                    int want_sin = (g->fn == DGOA_FN_SIN || g->fn == DGOA_FN_SINH);
                    coeff_t sgn_c = is_trig ? -1.0 : 1.0;
                    const coeff_t* S0 = want_sin ? R0 : (g->aux0 + t0);
                    const coeff_t* C0 = want_sin ? ((g->R2 != NULL) ? (g->R2 + t0) : (g->aux0 + t0)) : R0;
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t* Sp   = want_sin ? (g->R + oarrdss_block_index(k, p, u) * m + t0)
                                                 : (W + (size_t)(p - 1u) * DGOK_TILE_ELEMS);
                        coeff_t* Cp   = want_sin ? ((g->R2 != NULL)
                                                    ? (g->R2 + oarrdss_block_index(k, p, u) * m + t0)
                                                    : (W + (size_t)(p - 1u) * DGOK_TILE_ELEMS))
                                                 : (g->R + oarrdss_block_index(k, p, u) * m + t0);
                        ord_t qhi = (p < act) ? p : act;
                        memset(tmp0, 0, (size_t)n * sizeof(coeff_t));
                        memset(tmp1, 0, (size_t)n * sizeof(coeff_t));
                        for (q = 1; q <= qhi; q++){
                            coeff_t qd = (coeff_t)q;
                            const coeff_t* Aq = g->A + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Sr = (p == q) ? S0
                                                : (want_sin ? (g->R + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0)
                                                            : (W + (size_t)(p - q - 1u) * DGOK_TILE_ELEMS));
                            const coeff_t* Cr = (p == q) ? C0
                                                : (want_sin ? ((g->R2 != NULL)
                                                               ? (g->R2 + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0)
                                                               : (W + (size_t)(p - q - 1u) * DGOK_TILE_ELEMS))
                                                            : (g->R + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0));
                            for (e = 0; e < n; e++){
                                coeff_t qa = qd * Aq[e];
                                tmp0[e] += qa * Cr[e];
                                tmp1[e] += qa * Sr[e];
                            }
                        }
                        for (e = 0; e < n; e++){
                            Sp[e] = tmp0[e] * inv_p;
                            Cp[e] = (sgn_c * tmp1[e]) * inv_p;
                        }
                    }
                    break;
                }

                case DGOA_FN_TAN:
                case DGOA_FN_TANH: {
                    coeff_t sgn = (g->fn == DGOA_FN_TANH) ? -1.0 : 1.0;
                    for (e = 0; e < n; e++){
                        tmp0[e] = 1.0 + sgn * R0[e] * R0[e];
                    }
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t* Rp   = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        ord_t qhi     = (p < act) ? p : act;
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = 1; q <= qhi; q++){
                            coeff_t qd = (coeff_t)q;
                            const coeff_t* Aq = g->A + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Wr = (p == q) ? tmp0 : (W + (size_t)(p - q - 1u) * DGOK_TILE_ELEMS);
                            for (e = 0; e < n; e++){
                                acc[e] += (qd * Aq[e]) * Wr[e];
                            }
                        }
                        for (e = 0; e < n; e++){
                            Rp[e] = acc[e] * inv_p;
                        }
                        if (p < trc){
                            coeff_t* Wp = W + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                            memset(Wp, 0, (size_t)n * sizeof(coeff_t));
                            for (q = 0; q <= p; q++){
                                const coeff_t* Rq = (q == 0) ? R0 : (g->R + oarrdss_block_index(k, q, u) * m + t0);
                                const coeff_t* Rr = (q == p) ? R0 : (g->R + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0);
                                for (e = 0; e < n; e++){
                                    Wp[e] += Rq[e] * Rr[e];
                                }
                            }
                            for (e = 0; e < n; e++){
                                Wp[e] *= sgn;
                            }
                        }
                    }
                    break;
                }

                case DGOA_FN_ATAN:
                case DGOA_FN_ATANH: {
                    coeff_t sgn = (g->fn == DGOA_FN_ATANH) ? -1.0 : 1.0;
                    for (e = 0; e < n; e++){
                        tmp0[e] = 1.0 / (1.0 + sgn * A0[e] * A0[e]);
                    }
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t* Rp   = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = 1; q < p; q++){
                            coeff_t qd = (coeff_t)q;
                            const coeff_t* Rq = g->R + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Wd = W + (size_t)(p - q - 1u) * DGOK_TILE_ELEMS;
                            for (e = 0; e < n; e++){
                                acc[e] += (qd * Rq[e]) * Wd[e];
                            }
                        }
                        if (p <= act){
                            const coeff_t* Ap = g->A + oarrdss_block_index(k, p, u) * m + t0;
                            for (e = 0; e < n; e++){
                                Rp[e] = (Ap[e] - acc[e] * inv_p) * tmp0[e];
                            }
                        } else {
                            for (e = 0; e < n; e++){
                                Rp[e] = (-acc[e] * inv_p) * tmp0[e];
                            }
                        }
                        if (p < trc){
                            coeff_t* Wp = W + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                            ord_t qlo = (p > act) ? (ord_t)(p - act) : 0u;
                            ord_t qhi = (p < act) ? p : act;
                            memset(Wp, 0, (size_t)n * sizeof(coeff_t));
                            for (q = qlo; q <= qhi; q++){
                                const coeff_t* Aq = (q == 0) ? A0 : (g->A + oarrdss_block_index(k, q, u) * m + t0);
                                const coeff_t* Ar = (q == p) ? A0 : (g->A + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0);
                                for (e = 0; e < n; e++){
                                    Wp[e] += Aq[e] * Ar[e];
                                }
                            }
                            for (e = 0; e < n; e++){
                                Wp[e] *= sgn;
                            }
                        }
                    }
                    break;
                }

                case DGOA_FN_ASIN:
                case DGOA_FN_ACOS:
                case DGOA_FN_ASINH:
                case DGOA_FN_ACOSH: {
                    coeff_t sgn_v = (g->fn == DGOA_FN_ASIN || g->fn == DGOA_FN_ACOS) ? -1.0 : 1.0;
                    coeff_t sgn_r = (g->fn == DGOA_FN_ACOS) ? -1.0 : 1.0;
                    coeff_t v_sgn = (g->fn == DGOA_FN_ACOSH) ? 1.0 : sgn_v;
                    const coeff_t* g0 = g->aux0 + t0;
                    for (e = 0; e < n; e++){
                        tmp0[e] = 0.5 / g0[e];
                        tmp1[e] = 1.0 / g0[e];
                    }
                    for (p = 1; p <= trc; p++){
                        coeff_t inv_p = 1.0 / (coeff_t)p;
                        coeff_t* Rp   = g->R + oarrdss_block_index(k, p, u) * m + t0;
                        coeff_t* Wp   = W + (size_t)(p - 1u) * DGOK_TILE_ELEMS;
                        ord_t qlo     = (p > act) ? (ord_t)(p - act) : 0u;
                        ord_t qhi     = (p < act) ? p : act;
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = qlo; q <= qhi; q++){
                            const coeff_t* Aq = (q == 0) ? A0 : (g->A + oarrdss_block_index(k, q, u) * m + t0);
                            const coeff_t* Ar = (q == p) ? A0 : (g->A + oarrdss_block_index(k, (ord_t)(p - q), u) * m + t0);
                            for (e = 0; e < n; e++){
                                acc[e] += Aq[e] * Ar[e];
                            }
                        }
                        for (e = 0; e < n; e++){
                            acc[e] *= v_sgn;
                        }
                        for (q = 1; q < p; q++){
                            const coeff_t* Wq = W + (size_t)(q - 1u) * DGOK_TILE_ELEMS;
                            const coeff_t* Wd = W + (size_t)(p - q - 1u) * DGOK_TILE_ELEMS;
                            for (e = 0; e < n; e++){
                                acc[e] -= Wq[e] * Wd[e];
                            }
                        }
                        for (e = 0; e < n; e++){
                            Wp[e] = acc[e] * tmp0[e];
                        }
                        memset(acc, 0, (size_t)n * sizeof(coeff_t));
                        for (q = 1; q < p; q++){
                            coeff_t qd = (coeff_t)q;
                            const coeff_t* Rq = g->R + oarrdss_block_index(k, q, u) * m + t0;
                            const coeff_t* Wd = W + (size_t)(p - q - 1u) * DGOK_TILE_ELEMS;
                            for (e = 0; e < n; e++){
                                acc[e] += (qd * Rq[e]) * Wd[e];
                            }
                        }
                        if (p <= act){
                            const coeff_t* Ap = g->A + oarrdss_block_index(k, p, u) * m + t0;
                            for (e = 0; e < n; e++){
                                Rp[e] = (sgn_r * Ap[e] - acc[e] * inv_p) * tmp1[e];
                            }
                        } else {
                            for (e = 0; e < n; e++){
                                Rp[e] = (-acc[e] * inv_p) * tmp1[e];
                            }
                        }
                    }
                    break;
                }

                default:
                    break;
            }
        }
    }

    if (W != W_stk){
        free(W);
    }
    return OTI_OK;
}

static int dgoa_run_fn(const oarrdss_t* arr1, int fn, coeff_t param, const coeff_t* table,
                       oarrdss_t* res, oarrdss_t* res2){
    oarrdss_t packed, local1, local2;
    const oarrdss_t* src = arr1;
    oarrdss_t *out1, *out2;
    dgob_shape_t s;
    bases_t k;
    ord_t trc, act;
    uint64_t m;
    int32_t kind;
    int use_taylor, st;
    dgoa_fn_arg_t arg;
    dgoa_par_2d_t grid;

    if (arr1 == NULL || res == NULL
        || dgob_check_kind(arr1) != OTI_OK || dgob_check_kind(res) != OTI_OK
        || (res2 != NULL && dgob_check_kind(res2) != OTI_OK)){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res) || (res2 != NULL && !dgob_res_writeable(res2))){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&packed);
    oarrdss_init_empty(&local1);
    oarrdss_init_empty(&local2);

    if (!dgob_canon(arr1)){
        s = dgob_shape_f(arr1);
        st = dgob_pack(arr1, &s, &packed);
        if (st != OTI_OK){
            return st;
        }
        src = &packed;
    }

    s    = dgob_shape_f(src);
    kind = dgob_kind_of(src);
    k    = oarrdss_nbases(src);
    trc  = oarrdss_trc_order(src);
    act  = dgoa_clip_act(src, trc);

    out1 = (!dgob_res_direct(res)
            || (res->blocks.data != NULL
                && nd_may_share_memory(&res->blocks, &src->blocks) != ND_SHARE_NONE))
           ? &local1 : res;
    out2 = (res2 == NULL) ? NULL
           : ((!dgob_res_direct(res2) || res2 == out1
               || (res2->blocks.data != NULL
                   && nd_may_share_memory(&res2->blocks, &src->blocks) != ND_SHARE_NONE))
              ? &local2 : res2);

    st = dgob_result_shape_kind(out1, kind, oarrdss_bases(src), k, &s, trc, NULL);
    if (st == OTI_OK && out2 != NULL){
        st = dgob_result_shape_kind(out2, kind, oarrdss_bases(src), k, &s, trc, NULL);
    }
    if (st != OTI_OK){
        oarrdss_free(&packed);
        oarrdss_free(&local1);
        oarrdss_free(&local2);
        return st;
    }

    m = oarrdss_size(out1);
    if (m > 0){
        if (k == 0 || trc == 0 || act == 0){
            uint64_t e;
            const coeff_t* sd = oarrdss_data(src);
            coeff_t* d1 = oarrdss_data(out1);
            coeff_t* d2 = (out2 != NULL) ? oarrdss_data(out2) : NULL;
            for (e = 0; e < m; e++){
                if (table != NULL){
                    d1[e] = table[e];
                } else {
                    d1[e] = dgoa_eval_real(fn, sd[e], param);
                    if (d2 != NULL){
                        d2[e] = (fn == DGOA_FN_SIN) ? cos(sd[e]) : cosh(sd[e]);
                    }
                }
            }
            if (k > 0 && trc > 0){
                memset(d1 + m, 0, (size_t)k * (size_t)trc * (size_t)m * sizeof(coeff_t));
                if (d2 != NULL){
                    memset(d2 + m, 0, (size_t)k * (size_t)trc * (size_t)m * sizeof(coeff_t));
                }
            }
            oarrdss_set_act_order(out1, 0);
            if (out2 != NULL){ oarrdss_set_act_order(out2, 0); }
        } else {
            // Hybrid dispatch: Method B for all act==1 (any k >= 1), table/erf, and small 3-step ODEs.
            int is_3step = (fn == DGOA_FN_ASIN || fn == DGOA_FN_ACOS
                            || fn == DGOA_FN_ASINH || fn == DGOA_FN_ACOSH);
            use_taylor = (table != NULL)
                         || (fn == DGOA_FN_ERF)
                         || (res2 == NULL && act == 1)
                         || (res2 == NULL && is_3step && (act == 2 || trc <= 6));

            arg.A       = oarrdss_data(src);
            arg.R       = oarrdss_data(out1);
            arg.R2      = (out2 != NULL) ? oarrdss_data(out2) : NULL;
            arg.table   = table;
            arg.table_w = NULL;
            arg.aux0    = NULL;
            arg.aux0_w  = NULL;
            arg.grid    = &grid;
            arg.k       = k;
            arg.trc     = trc;
            arg.act     = act;
            arg.m       = m;
            arg.fn      = fn;
            arg.param   = param;

            if (use_taylor){
                coeff_t c_stk[DGOA_STACK_TABLE];
                coeff_t* c_buf = NULL;
                if (table == NULL){
                    size_t cnt = (size_t)((uint64_t)trc + 1u) * (size_t)m;
                    if (cnt <= DGOA_STACK_TABLE){
                        c_buf = c_stk;
                    } else {
                        c_buf = (coeff_t*)malloc(cnt * sizeof(coeff_t));
                        if (c_buf == NULL){
                            st = OTI_ERR_MEMORY;
                        }
                    }
                    if (st == OTI_OK){
                        arg.table   = c_buf;
                        arg.table_w = c_buf;
                        st = dgoa_par_elems(m, 8.0 + (double)trc * (double)trc * 0.5,
                                            dgoa_fill_taylor_chunk, &arg);
                    }
                } else {
                    memcpy(arg.R, table, (size_t)m * sizeof(coeff_t));
                }
                if (st == OTI_OK){
                    double cost = (act == 1)
                                  ? (0.8 * (double)trc + 0.5)
                                  : (0.8 * (double)trc * (double)trc * (double)act + 1.0);
                    dgoa_par_2d_init(m, k, cost, &grid);
                    st = dgoa_par_2d_run(&grid, dgoa_fn_taylor_chunk, &arg);
                }
                if (c_buf != NULL && c_buf != c_stk){
                    free(c_buf);
                }
            } else {
                coeff_t aux_stk[DGOA_STACK_ELEMS];
                coeff_t* aux_buf = NULL;
                int need_aux = (is_3step
                                || ((fn == DGOA_FN_SIN || fn == DGOA_FN_COS
                                     || fn == DGOA_FN_SINH || fn == DGOA_FN_COSH) && arg.R2 == NULL));
                if (need_aux){
                    if (m <= DGOA_STACK_ELEMS){
                        aux_buf = aux_stk;
                    } else {
                        aux_buf = (coeff_t*)malloc((size_t)m * sizeof(coeff_t));
                        if (aux_buf == NULL){
                            st = OTI_ERR_MEMORY;
                        }
                    }
                    arg.aux0   = aux_buf;
                    arg.aux0_w = aux_buf;
                }
                if (st == OTI_OK){
                    st = dgoa_par_elems(m, 8.0, dgoa_fn_real_chunk, &arg);
                }
                if (st == OTI_OK){
                    double cost = dgoa_onepass_cost(fn, trc, act, arg.R2 != NULL);
                    if (!(cost > 0.0)){
                        cost = (double)trc * (double)(trc + 1u) * 0.6 + 1.0;
                    }
                    dgoa_par_2d_init(m, k, cost, &grid);
                    st = dgoa_par_2d_run(&grid, dgoa_fn_ode_chunk, &arg);
                }
                if (aux_buf != NULL && aux_buf != aux_stk){
                    free(aux_buf);
                }
            }

            if (st == OTI_OK){
                oarrdss_set_act_order(out1, trc);
                if (out2 != NULL){ oarrdss_set_act_order(out2, trc); }
            }
        }
    } else {
        oarrdss_set_act_order(out1, 0);
        if (out2 != NULL){ oarrdss_set_act_order(out2, 0); }
    }

    oarrdss_free(&packed);
    if (st == OTI_OK){
        if (out1 == &local1){
            st = dgob_store(&local1, res);
        }
        if (out2 == &local2){
            int st2 = dgob_store(&local2, res2);
            if (st == OTI_OK){ st = st2; }
        }
    } else {
        if (out1 == &local1){ oarrdss_free(&local1); }
        if (out2 == &local2){ oarrdss_free(&local2); }
    }
    return st;
}

int oarrdss_feval_taylor_to(const coeff_t* taylor, const oarrdss_t* arr1, oarrdss_t* res){
    if (arr1 != NULL && oarrdss_size(arr1) > 0 && taylor == NULL){
        return OTI_ERR_ARGUMENT;
    }
    return dgoa_run_fn(arr1, DGOA_FN_EXP, 0.0, taylor, res, NULL);
}

int oarrdss_feval_to(const coeff_t* derivs, const oarrdss_t* arr1, oarrdss_t* res){
    ord_t trc, p;
    uint64_t sz, e;
    coeff_t *tbuf = NULL, invf = 1.0;
    int st;

    if (arr1 == NULL || res == NULL || dgob_check_kind(arr1) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    sz = oarrdss_size(arr1);
    trc = oarrdss_trc_order(arr1);
    if (sz == 0){
        return dgoa_run_fn(arr1, DGOA_FN_EXP, 0.0, derivs, res, NULL);
    }
    if (derivs == NULL){
        return OTI_ERR_ARGUMENT;
    }
    tbuf = (coeff_t*)malloc((size_t)(trc + 1u) * (size_t)sz * sizeof(coeff_t));
    if (tbuf == NULL){
        return OTI_ERR_MEMORY;
    }
    for (p = 0; p <= trc; p++){
        if (p > 0){ invf /= (coeff_t)p; }
        for (e = 0; e < sz; e++){
            tbuf[(size_t)p * (size_t)sz + e] = derivs[(size_t)p * (size_t)sz + e] * invf;
        }
    }
    st = oarrdss_feval_taylor_to(tbuf, arr1, res);
    free(tbuf);
    return st;
}

#define DGOA_DEF_UNARY(name, code)                                                               \
    int oarrdss_##name##_to(const oarrdss_t* arr1, oarrdss_t* res){                              \
        return dgoa_run_fn(arr1, (code), 0.0, NULL, res, NULL);                                  \
    }

DGOA_DEF_UNARY(exp,   DGOA_FN_EXP)
DGOA_DEF_UNARY(log,   DGOA_FN_LOG)
DGOA_DEF_UNARY(log10, DGOA_FN_LOG10)
DGOA_DEF_UNARY(sqrt,  DGOA_FN_SQRT)
DGOA_DEF_UNARY(cbrt,  DGOA_FN_CBRT)
DGOA_DEF_UNARY(sin,   DGOA_FN_SIN)
DGOA_DEF_UNARY(cos,   DGOA_FN_COS)
DGOA_DEF_UNARY(tan,   DGOA_FN_TAN)
DGOA_DEF_UNARY(asin,  DGOA_FN_ASIN)
DGOA_DEF_UNARY(acos,  DGOA_FN_ACOS)
DGOA_DEF_UNARY(atan,  DGOA_FN_ATAN)
DGOA_DEF_UNARY(sinh,  DGOA_FN_SINH)
DGOA_DEF_UNARY(cosh,  DGOA_FN_COSH)
DGOA_DEF_UNARY(tanh,  DGOA_FN_TANH)
DGOA_DEF_UNARY(asinh, DGOA_FN_ASINH)
DGOA_DEF_UNARY(acosh, DGOA_FN_ACOSH)
DGOA_DEF_UNARY(atanh, DGOA_FN_ATANH)
DGOA_DEF_UNARY(erf,   DGOA_FN_ERF)

#undef DGOA_DEF_UNARY

int oarrdss_sincos_to(const oarrdss_t* arr1, oarrdss_t* s_res, oarrdss_t* c_res){
    return dgoa_run_fn(arr1, DGOA_FN_SIN, 0.0, NULL, s_res, c_res);
}

int oarrdss_sinhcosh_to(const oarrdss_t* arr1, oarrdss_t* s_res, oarrdss_t* c_res){
    return dgoa_run_fn(arr1, DGOA_FN_SINH, 0.0, NULL, s_res, c_res);
}

int oarrdss_logb_to(const oarrdss_t* arr1, coeff_t base, oarrdss_t* res){
    return dgoa_run_fn(arr1, DGOA_FN_LOGB, 1.0 / log(base), NULL, res, NULL);
}

int oarrdss_pow_to(const oarrdss_t* arr1, coeff_t e, oarrdss_t* res){
    int st;
    if (arr1 == NULL || res == NULL
        || dgob_check_kind(arr1) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (e == 0.0){
        oarrdss_t local;
        dgob_shape_t s = dgob_shape_f(arr1);
        uint64_t sz, i;
        oarrdss_init_empty(&local);
        st = dgob_result_shape_kind(&local, dgob_kind_of(arr1), oarrdss_bases(arr1),
                                    oarrdss_nbases(arr1), &s, oarrdss_trc_order(arr1), NULL);
        if (st == OTI_OK){
            sz = oarrdss_size(&local);
            if (sz > 0){
                size_t nb = (size_t)local.blocks.shape[0];
                memset(oarrdss_data(&local), 0, nb * (size_t)sz * sizeof(coeff_t));
                for (i = 0; i < sz; i++){ oarrdss_data(&local)[i] = 1.0; }
            }
            oarrdss_set_act_order(&local, 0);
            st = dgob_store(&local, res);
        }
        return st;
    }
    if (e == 1.0){
        return oarrdss_copy_to(arr1, res);
    }
    if (e == -1.0){
        return oarrdss_div_rO_to(1.0, arr1, res);
    }
    if (e == 2.0){
        return oarrdss_mul_OO_to(arr1, arr1, res);
    }
    // Positive integer exponents: binary exponentiation avoids division by a0 == 0.
    if (e > 0.0 && e == floor(e) && e <= 1024.0){
        unsigned int n = (unsigned int)e;
        oarrdss_t base_a, acc;
        int has_acc = 0;
        oarrdss_init_empty(&base_a);
        oarrdss_init_empty(&acc);
        st = oarrdss_copy_to(arr1, &base_a);
        while (st == OTI_OK && n > 0){
            if (n & 1u){
                if (!has_acc){
                    st = oarrdss_copy_to(&base_a, &acc);
                    has_acc = 1;
                } else {
                    st = oarrdss_mul_OO_to(&acc, &base_a, &acc);
                }
            }
            n >>= 1;
            if (st == OTI_OK && n > 0){
                st = oarrdss_mul_OO_to(&base_a, &base_a, &base_a);
            }
        }
        oarrdss_free(&base_a);
        if (st == OTI_OK){
            st = dgob_store(&acc, res);
        } else {
            oarrdss_free(&acc);
        }
        return st;
    }
    return dgoa_run_fn(arr1, DGOA_FN_POW, e, NULL, res, NULL);
}

// -------------------------------------------------------------------------------------------------------
// -------------------------     MATMUL, TRANSPOSE, TENSORDOT, KRON     ----------------------------------
// -------------------------------------------------------------------------------------------------------

// One 2-D product whose bases run in parallel: chunk c computes bases [c * u_chunk, (c + 1) * u_chunk).
typedef struct {
    const coeff_t *A, *B;
    coeff_t* R;
    const dgok_pair_plan_t* plan;
    bases_t  ka, kb, u_chunk;
    ord_t    aa, ab, trc;
    uint64_t sa, sb, sr;
    int      m, k_in, n;
} dgoa_mmb_arg_t;

// R_{u,p} += A_{ia,s} * B_{ib,t} (order 0 is the shared real block).
static inline void dgoa_mmb_acc(const dgoa_mmb_arg_t* g, bases_t u, int32_t ia, ord_t s, int32_t ib, ord_t t){
    const coeff_t* As = g->A + ((s == 0) ? 0u : oarrdss_block_index(g->ka, s, (bases_t)ia)) * g->sa;
    const coeff_t* Bt = g->B + ((t == 0) ? 0u : oarrdss_block_index(g->kb, t, (bases_t)ib)) * g->sb;
    coeff_t* Rp = g->R + oarrdss_block_index(g->plan->nu, (ord_t)(s + t), u) * g->sr;
    oti_dgemm('N', 'N', g->m, g->n, g->k_in, 1.0, As, g->m, Bt, g->k_in, 1.0, Rp, g->m);
}

// All orders >= 1 of the chunk's bases, zeroed first. The products are added in the order of the serial
// path (A0 * B_t first when the bases are shared, last otherwise), so both paths round alike,
// except for the last digits of dgemm itself on x86.
static int dgoa_mmb_chunk(void* varg, int64_t c, int32_t worker){
    const dgoa_mmb_arg_t* g = (const dgoa_mmb_arg_t*)varg;
    bases_t nu = g->plan->nu, u, u0, u1;
    ord_t p, s, t;
    (void)worker;

    u0 = (bases_t)((uint64_t)c * g->u_chunk);
    u1 = (nu - u0 > g->u_chunk) ? (bases_t)(u0 + g->u_chunk) : nu;
    for (u = u0; u < u1; u++){
        int path0  = g->plan->path0;
        int32_t ia = path0 ? (int32_t)u : g->plan->ia[u];
        int32_t ib = path0 ? (int32_t)u : g->plan->ib[u];

        for (p = 1; p <= g->trc; p++){
            memset(g->R + oarrdss_block_index(nu, p, u) * g->sr, 0, (size_t)g->sr * sizeof(coeff_t));
        }
        if (path0){
            for (t = 1; t <= g->ab; t++){ dgoa_mmb_acc(g, u, ia, 0, ib, t); }
        }
        if (ia >= 0){
            for (s = 1; s <= g->aa; s++){
                ord_t thi = (ord_t)(g->trc - s);
                if (g->ab < thi){ thi = g->ab; }
                if (ib < 0){ thi = 0; }
                for (t = 0; t <= thi; t++){ dgoa_mmb_acc(g, u, ia, s, ib, t); }
            }
        }
        if (!path0 && ib >= 0){
            for (t = 1; t <= g->ab; t++){ dgoa_mmb_acc(g, u, ia, 0, ib, t); }
        }
    }
    return OTI_OK;
}

// Workers and chunks for the bases of one product, or 0 to keep the serial path, where BLAS may use its
// own threads. The limits were measured on an Apple M4 Pro; both paths give the same result
// (on x86 up to the last digits, which depend there on how dgemm splits its work).
// Thin products always stay serial: BLAS computes them by other routines, and the serial path, which
// passes all A0 * B_t to one dgemm, could then round differently.
static int32_t dgoa_mmb_plan(dgoa_mmb_arg_t* g, int64_t* p_nch){
    double macs = (double)g->m * (double)g->k_in * (double)g->n;
    double both = 0.0, total = 0.0, ns, uc, speedup, blas, wmax;
    bases_t nu = g->plan->nu, u;
    int32_t w;
    ord_t s;
    int accel;

    if (nu < 2 || g->trc < 1 || g->m < DGOA_MMB_MIN_DIM || g->k_in < DGOA_MMB_MIN_DIM
        || g->n < DGOA_MMB_MIN_DIM){
        return 0;
    }
    if ((oti_blas_caps() & (OTI_BLAS_CAP_LOCAL_CONTROL | OTI_BLAS_CAP_OMP_NESTED)) == 0){
        return 0;
    }
    accel = (oti_lapack_provider()->vendor == OTI_LAPACK_VENDOR_ACCELERATE);
    if (accel && ((uint64_t)nu * g->trc < DGOA_MMB_ACCEL_BLOCKS || macs < DGOA_MMB_ACCEL_MACS)){
        return 0;
    }
    if (!accel && g->k_in > DGOA_MMB_MAX_INNER){
        return 0;
    }

    // Products of all bases: (s, t) with 1 <= s + t <= trc in a shared basis, aa or ab of them in a
    // basis of one operand. ns is the average cost of a basis.
    for (s = 0; s <= g->aa; s++){
        ord_t thi = (ord_t)(g->trc - s);
        both += (double)((g->ab < thi) ? g->ab : thi) + ((s > 0) ? 1.0 : 0.0);
    }
    if (g->plan->path0){
        total = both * (double)nu;
    } else {
        for (u = 0; u < nu; u++){
            total += (g->plan->ib[u] < 0) ? (double)g->aa : ((g->plan->ia[u] < 0) ? (double)g->ab : both);
        }
    }
    ns = total / (double)nu * (DGOA_MMB_NS_CALL + DGOA_MMB_NS_MAC * macs);
    if (!(ns > 0.0)){ return 0; }

    uc = DGOA_TASK_TARGET_NS / ns;
    g->u_chunk = (uc < 1.0) ? 1 : ((uc >= (double)nu) ? nu : (bases_t)uc);
    *p_nch = oti_exec_nchunks((int64_t)nu, (int64_t)g->u_chunk);
    w = oti_exec_plan(NULL, *p_nch, 1, ns * (double)g->u_chunk);
    if (w < 2){ return 0; }

    // Few bases or very large matrices: the threads of BLAS (as many as ours, if the user did not say
    // otherwise) do as well as one thread per basis, or better. 1.2 is the margin of the estimate.
    wmax    = (double)oti_exec_max_workers(NULL);
    speedup = (double)nu / ((double)oti_exec_nchunks(*p_nch, w) * (double)g->u_chunk);
    if (speedup * both > total){ speedup = total / both; }      // a shared basis is one task.
    blas    = accel ? DGOA_MMB_ACCEL_SPEEDUP : 1.2 * wmax / (1.0 + DGOA_MMB_BLAS_LOSS * wmax * wmax / macs);
    return (speedup > blas) ? w : 0;
}

// par: the bases may run in parallel (a single matmul; the other callers stay serial).
static int dgoa_matmul_2d(const oarrdss_t* A, const oarrdss_t* B, int par, oarrdss_t* res){
    oarrdss_t pa, pb, local;
    const oarrdss_t *ua = A, *ub = B;
    dgok_pair_plan_t plan;
    uint64_t m, k_in, n, sa, sb, sr;
    ord_t trc, aa, ab, act, s, t, p;
    dgob_shape_t S;
    coeff_t *R;
    bases_t u;
    dgoa_mmb_arg_t g;
    int64_t nch = 0;
    int32_t workers = 0;
    int st;

    oarrdss_init_empty(&pa);
    oarrdss_init_empty(&pb);
    oarrdss_init_empty(&local);

    if (!dgob_canon(A)){
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &pa);
        if (st != OTI_OK){ return st; }
        ua = &pa;
    }
    if (!dgob_canon(B)){
        dgob_shape_t Sb = dgob_shape_f(B);
        st = dgob_pack(B, &Sb, &pb);
        if (st != OTI_OK){ oarrdss_free(&pa); return st; }
        ub = &pb;
    }

    m    = oarrdss_nrows(ua);
    k_in = oarrdss_ncols(ua);
    n    = oarrdss_ncols(ub);
    if (k_in != oarrdss_nrows(ub)){
        oarrdss_free(&pa);
        oarrdss_free(&pb);
        return OTI_ERR_SIZE;
    }

    trc = (oarrdss_trc_order(ua) > oarrdss_trc_order(ub))
          ? oarrdss_trc_order(ua) : oarrdss_trc_order(ub);
    aa  = dgoa_clip_act(ua, trc);
    ab  = dgoa_clip_act(ub, trc);
    act = (ord_t)(aa + ab);
    if (act > trc){ act = trc; }

    st = dgok_pair_init(ua, ub, &plan);
    if (st != OTI_OK){
        oarrdss_free(&pa);
        oarrdss_free(&pb);
        return st;
    }

    S = dgob_shape2(m, n, ND_LAYOUT_F);
    {
        const bases_t* ub_ptr = plan.path0 ? oarrdss_bases(ua)
                                : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&local, plan.kind, ub_ptr, plan.nu, &S, trc, NULL);
    }
    if (st != OTI_OK){
        dgok_pair_free(&plan);
        oarrdss_free(&pa);
        oarrdss_free(&pb);
        return st;
    }

    sa = m * k_in;
    sb = k_in * n;
    sr = m * n;
    R  = oarrdss_data(&local);
    if (par && oti_lapack_fits(m) && oti_lapack_fits(k_in) && oti_lapack_fits(n)){
        g.A = oarrdss_data(ua); g.B = oarrdss_data(ub); g.R = R;
        g.plan = &plan;
        g.ka = oarrdss_nbases(ua); g.kb = oarrdss_nbases(ub);
        g.aa = aa; g.ab = ab; g.trc = trc;
        g.sa = sa; g.sb = sb; g.sr = sr;
        g.m = (int)m; g.k_in = (int)k_in; g.n = (int)n;
        workers = dgoa_mmb_plan(&g, &nch);
    }
    if (sr > 0){
        // The chunks zero their own blocks.
        size_t nz = (workers >= 2) ? (size_t)1 : (size_t)local.blocks.shape[0];
        memset(R, 0, nz * (size_t)sr * sizeof(coeff_t));
    }

    if (workers >= 2){
        oti_ctx run = *oti_ctx_default();
        run.exec.nthreads = workers;
        oti_dgemm('N', 'N', g.m, g.n, g.k_in, 1.0, g.A, g.m, g.B, g.k_in, 1.0, R, g.m);
        st = oti_parallel_for_blas(&run, nch, dgoa_mmb_chunk, &g);
    } else if (m > 0 && n > 0 && k_in > 0){
        if (plan.path0){
            st = oarrdss_kernel_matmul_acc(oarrdss_data(ua), 0, aa,
                                           oarrdss_data(ub), 0, ab,
                                           plan.nu, trc, m, k_in, n, 1.0, R);
        } else {
            const coeff_t* Ad = oarrdss_data(ua);
            const coeff_t* Bd = oarrdss_data(ub);
            bases_t ka = oarrdss_nbases(ua), kb = oarrdss_nbases(ub);
            if (!oti_lapack_fits(m) || !oti_lapack_fits(k_in) || !oti_lapack_fits(n)){
                st = OTI_ERR_SIZE;
            } else {
                oti_dgemm('N', 'N', (int)m, (int)n, (int)k_in,
                          1.0, Ad, (int)m, Bd, (int)k_in, 1.0, R, (int)m);
                for (u = 0; u < plan.nu; u++){
                    int32_t ia = plan.ia[u];
                    int32_t ib = plan.ib[u];
                    if (ia >= 0){
                        for (s = 1; s <= aa; s++){
                            const coeff_t* As = Ad + oarrdss_block_index(ka, s, (bases_t)ia) * sa;
                            ord_t thi = (ord_t)(trc - s);
                            if (ab < thi){ thi = ab; }
                            if (ib < 0){ thi = 0; }
                            for (t = 0; t <= thi; t++){
                                p = (ord_t)(s + t);
                                const coeff_t* Bt = (t == 0) ? Bd
                                    : (Bd + oarrdss_block_index(kb, t, (bases_t)ib) * sb);
                                coeff_t* Rp = R + oarrdss_block_index(plan.nu, p, u) * sr;
                                oti_dgemm('N', 'N', (int)m, (int)n, (int)k_in,
                                          1.0, As, (int)m, Bt, (int)k_in, 1.0, Rp, (int)m);
                            }
                        }
                    }
                    if (ib >= 0){
                        for (t = 1; t <= ab; t++){
                            const coeff_t* Bt = Bd + oarrdss_block_index(kb, t, (bases_t)ib) * sb;
                            coeff_t* Rp = R + oarrdss_block_index(plan.nu, t, u) * sr;
                            oti_dgemm('N', 'N', (int)m, (int)n, (int)k_in,
                                      1.0, Ad, (int)m, Bt, (int)k_in, 1.0, Rp, (int)m);
                        }
                    }
                }
            }
        }
    }

    oarrdss_set_act_order(&local, act);
    dgok_pair_free(&plan);
    oarrdss_free(&pa);
    oarrdss_free(&pb);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

typedef struct {
    const oarrdss_t* A;
    const oarrdss_t* B;
    oarrdss_t*       R;
    int32_t          bdim;
    int64_t          bshape[DGOB_MAX_SDIM];
    int64_t          a_bstr[DGOB_MAX_SDIM];
    int64_t          b_bstr[DGOB_MAX_SDIM];
    int64_t          r_bstr[DGOB_MAX_SDIM];
    uint64_t         m, k_in, n;
    ord_t            trc, aa, ab, act;
    const dgok_pair_plan_t* plan;
    int*             statuses;
} dgoa_bmm_arg_t;

static int dgoa_bmm_chunk(void* varg, int64_t idx, int32_t worker){
    dgoa_bmm_arg_t* g = (dgoa_bmm_arg_t*)varg;
    int64_t rem = idx, aoff = 0, boff = 0, roff = 0;
    int32_t d;
    oarrdss_t va, vb, tmp;
    int st;
    (void)worker;

    for (d = g->bdim - 1; d >= 0; d--){
        int64_t coord = rem % g->bshape[d];
        rem /= g->bshape[d];
        aoff += coord * g->a_bstr[d];
        boff += coord * g->b_bstr[d];
        roff += coord * g->r_bstr[d];
    }

    oarrdss_init_empty(&va);
    oarrdss_init_empty(&vb);
    oarrdss_init_empty(&tmp);

    va.blocks.ndim = 3; va.blocks.dtype = OTI_F64; va.blocks.buf = g->A->blocks.buf;
    va.blocks.data = oarrdss_data(g->A) + aoff;
    va.blocks.shape[0] = g->A->blocks.shape[0]; va.blocks.strides[0] = g->A->blocks.strides[0];
    va.blocks.shape[1] = (int64_t)g->m;    va.blocks.strides[1] = g->A->blocks.strides[g->A->blocks.ndim - 2];
    va.blocks.shape[2] = (int64_t)g->k_in; va.blocks.strides[2] = g->A->blocks.strides[g->A->blocks.ndim - 1];
    va.meta = g->A->meta; va.cap = g->A->cap; va.flags = OARR_VIEW;
    nd_update_flags(&va.blocks);

    vb.blocks.ndim = 3; vb.blocks.dtype = OTI_F64; vb.blocks.buf = g->B->blocks.buf;
    vb.blocks.data = oarrdss_data(g->B) + boff;
    vb.blocks.shape[0] = g->B->blocks.shape[0]; vb.blocks.strides[0] = g->B->blocks.strides[0];
    vb.blocks.shape[1] = (int64_t)g->k_in; vb.blocks.strides[1] = g->B->blocks.strides[g->B->blocks.ndim - 2];
    vb.blocks.shape[2] = (int64_t)g->n;    vb.blocks.strides[2] = g->B->blocks.strides[g->B->blocks.ndim - 1];
    vb.meta = g->B->meta; vb.cap = g->B->cap; vb.flags = OARR_VIEW;
    nd_update_flags(&vb.blocks);

    st = dgoa_matmul_2d(&va, &vb, 0, &tmp);
    if (st == OTI_OK){
        uint64_t b, nb = (uint64_t)g->R->blocks.shape[0];
        uint64_t sr = g->m * g->n;
        int64_t rs1 = g->R->blocks.strides[g->R->blocks.ndim - 2];
        int64_t rs2 = g->R->blocks.strides[g->R->blocks.ndim - 1];
        for (b = 0; b < nb; b++){
            coeff_t* src_b = oarrdss_data(&tmp) + b * sr;
            coeff_t* dst_b = oarrdss_data(g->R) + roff + (int64_t)b * g->R->blocks.strides[0];
            uint64_t r, c;
            for (c = 0; c < g->n; c++){
                for (r = 0; r < g->m; r++){
                    dst_b[(int64_t)r * rs1 + (int64_t)c * rs2] = src_b[r + c * g->m];
                }
            }
        }
    }
    oarrdss_free(&tmp);
    g->statuses[idx] = st;
    return OTI_OK;
}

int oarrdss_matmul_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res){
    int32_t na, nb, d;
    oarrdss_t va, vb, local;
    int promote_a = 0, promote_b = 0;
    int st;

    if (arr1 == NULL || arr2 == NULL || res == NULL
        || dgob_check_kind(arr1) != OTI_OK || dgob_check_kind(arr2) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    na = oarrdss_ndim(arr1);
    nb = oarrdss_ndim(arr2);
    if (na < 1 || nb < 1){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&va);
    oarrdss_init_empty(&vb);
    oarrdss_init_empty(&local);

    if (na == 1){
        int64_t sh[2] = { 1, arr1->blocks.shape[1] };
        promote_a = 1;
        st = oarrdss_view_reshape(arr1, 2, sh, ND_LAYOUT_F, &va);
        if (st != OTI_OK){
            st = oarrdss_reshape_copy_to(arr1, 2, sh, ND_LAYOUT_F, &va);
        }
        if (st != OTI_OK){ return st; }
        arr1 = &va;
        na = 2;
    }
    if (nb == 1){
        int64_t sh[2] = { arr2->blocks.shape[1], 1 };
        promote_b = 1;
        st = oarrdss_view_reshape(arr2, 2, sh, ND_LAYOUT_F, &vb);
        if (st != OTI_OK){
            st = oarrdss_reshape_copy_to(arr2, 2, sh, ND_LAYOUT_F, &vb);
        }
        if (st != OTI_OK){ oarrdss_free(&va); return st; }
        arr2 = &vb;
        nb = 2;
    }

    if (na == 2 && nb == 2){
        st = dgoa_matmul_2d(arr1, arr2, 1, &local);
        if (st == OTI_OK && (promote_a || promote_b)){
            int64_t sh[2];
            int32_t rdim = 0;
            if (promote_a && promote_b){
                rdim = 0;
            } else if (promote_a){
                rdim = 1; sh[0] = local.blocks.shape[2];
            } else {
                rdim = 1; sh[0] = local.blocks.shape[1];
            }
            st = oarrdss_reshape_root(&local, rdim, (rdim > 0) ? sh : NULL);
        }
        oarrdss_free(&va);
        oarrdss_free(&vb);
        return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
    }

    // Stacked (..., m, k) @ (..., k, n) with NumPy batch broadcasting.
    {
        int32_t bda = na - 2, bdb = nb - 2;
        int32_t bdim = (bda > bdb) ? bda : bdb;
        int64_t bshape[DGOB_MAX_SDIM];
        int64_t a_bstr[DGOB_MAX_SDIM], b_bstr[DGOB_MAX_SDIM];
        int64_t m = arr1->blocks.shape[1 + bda];
        int64_t k_in = arr1->blocks.shape[2 + bda];
        int64_t kb = arr2->blocks.shape[1 + bdb];
        int64_t n = arr2->blocks.shape[2 + bdb];
        int64_t nbatch = 1, i;
        dgob_shape_t Sr;
        dgok_pair_plan_t plan;
        dgoa_bmm_arg_t arg;
        ord_t trc, aa, ab, act;

        if (k_in != kb){
            oarrdss_free(&va);
            oarrdss_free(&vb);
            return OTI_ERR_SIZE;
        }
        for (d = 0; d < bdim; d++){
            int32_t ia = d - (bdim - bda);
            int32_t ib = d - (bdim - bdb);
            int64_t ea = (ia >= 0) ? arr1->blocks.shape[1 + ia] : 1;
            int64_t eb = (ib >= 0) ? arr2->blocks.shape[1 + ib] : 1;
            if (ea == eb){
                bshape[d] = ea;
                a_bstr[d] = (ia >= 0) ? arr1->blocks.strides[1 + ia] : 0;
                b_bstr[d] = (ib >= 0) ? arr2->blocks.strides[1 + ib] : 0;
            } else if (ea == 1){
                bshape[d] = eb;
                a_bstr[d] = 0;
                b_bstr[d] = arr2->blocks.strides[1 + ib];
            } else if (eb == 1){
                bshape[d] = ea;
                a_bstr[d] = arr1->blocks.strides[1 + ia];
                b_bstr[d] = 0;
            } else {
                oarrdss_free(&va);
                oarrdss_free(&vb);
                return OTI_ERR_SIZE;
            }
            if (bshape[d] == 0){ nbatch = 0; }
            else if (nbatch > 0){ nbatch *= bshape[d]; }
        }

        trc = (oarrdss_trc_order(arr1) > oarrdss_trc_order(arr2))
              ? oarrdss_trc_order(arr1) : oarrdss_trc_order(arr2);
        aa  = dgoa_clip_act(arr1, trc);
        ab  = dgoa_clip_act(arr2, trc);
        act = (ord_t)(aa + ab);
        if (act > trc){ act = trc; }

        st = dgok_pair_init(arr1, arr2, &plan);
        if (st != OTI_OK){
            oarrdss_free(&va);
            oarrdss_free(&vb);
            return st;
        }

        Sr.sdim   = bdim + 2;
        Sr.layout = ND_LAYOUT_F;
        for (d = 0; d < bdim; d++){ Sr.ext[d] = (uint64_t)bshape[d]; }
        Sr.ext[bdim]     = (uint64_t)m;
        Sr.ext[bdim + 1] = (uint64_t)n;

        {
            const bases_t* ub_ptr = plan.path0 ? oarrdss_bases(arr1)
                                    : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
            st = dgob_result_shape_kind(&local, plan.kind, ub_ptr, plan.nu, &Sr, trc, NULL);
        }
        if (st == OTI_OK && nbatch > 0 && m > 0 && n > 0){
            arg.statuses = (int*)calloc((size_t)nbatch, sizeof(int));
            if (arg.statuses == NULL){
                st = OTI_ERR_MEMORY;
            } else {
                arg.A = arr1; arg.B = arr2; arg.R = &local;
                arg.bdim = bdim;
                for (d = 0; d < bdim; d++){
                    arg.bshape[d] = bshape[d];
                    arg.a_bstr[d] = a_bstr[d];
                    arg.b_bstr[d] = b_bstr[d];
                    arg.r_bstr[d] = local.blocks.strides[1 + d];
                }
                arg.m = (uint64_t)m; arg.k_in = (uint64_t)k_in; arg.n = (uint64_t)n;
                arg.trc = trc; arg.aa = aa; arg.ab = ab; arg.act = act;
                arg.plan = &plan;
                oti_parallel_for_blas(NULL, nbatch, dgoa_bmm_chunk, &arg);
                for (i = 0; i < nbatch; i++){
                    if (arg.statuses[i] != OTI_OK){
                        st = arg.statuses[i];
                        break;
                    }
                }
                free(arg.statuses);
            }
        }
        oarrdss_set_act_order(&local, act);
        if (st == OTI_OK && (promote_a || promote_b)){
            int64_t sh[DGOB_MAX_SDIM];
            int32_t rdim = bdim;
            for (d = 0; d < bdim; d++){ sh[d] = bshape[d]; }
            if (promote_a && !promote_b){ sh[rdim++] = n; }
            else if (!promote_a && promote_b){ sh[rdim++] = m; }
            st = oarrdss_reshape_root(&local, rdim, (rdim > 0) ? sh : NULL);
        }
        dgok_pair_free(&plan);
        oarrdss_free(&va);
        oarrdss_free(&vb);
        return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
    }
}

int oarrdss_transpose_to(const oarrdss_t* arr1, oarrdss_t* res){
    oarrdss_t v, local;
    dgob_shape_t s;
    int st;

    if (arr1 == NULL || res == NULL
        || dgob_check_kind(arr1) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    oarrdss_init_empty(&v);
    oarrdss_init_empty(&local);
    st = oarrdss_view_transpose(arr1, 0, NULL, &v);
    if (st == OTI_OK){
        s = dgob_shape_f(&v);
        st = dgob_pack(&v, &s, &local);
        oarrdss_free(&v);
    }
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

int oarrdss_tensordot_to(const oarrdss_t* A, const oarrdss_t* B, int32_t naxes,
                         const int32_t* axes_a, const int32_t* axes_b, oarrdss_t* res){
    int32_t nda, ndb, d, i;
    int32_t perm_a[DGOB_MAX_SDIM], perm_b[DGOB_MAX_SDIM];
    int32_t used_a[DGOB_MAX_SDIM], used_b[DGOB_MAX_SDIM];
    int64_t sh_out[DGOB_MAX_SDIM];
    int32_t n_free_a = 0, n_free_b = 0;
    int64_t M = 1, K = 1, N = 1;
    oarrdss_t va, vb, m1, m2, prod;
    int64_t sh_a2[2], sh_b2[2];
    int st;

    if (A == NULL || B == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(B) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    nda = oarrdss_ndim(A);
    ndb = oarrdss_ndim(B);
    if (naxes < 0 || naxes > nda || naxes > ndb){
        return OTI_ERR_ARGUMENT;
    }
    if (naxes > 0 && (axes_a == NULL || axes_b == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    memset(used_a, 0, sizeof(used_a));
    memset(used_b, 0, sizeof(used_b));

    for (i = 0; i < naxes; i++){
        int32_t aa = axes_a[i];
        int32_t ab = axes_b[i];
        if (aa < 0){ aa += nda; }
        if (ab < 0){ ab += ndb; }
        if (aa < 0 || aa >= nda || ab < 0 || ab >= ndb || used_a[aa] || used_b[ab]){
            return OTI_ERR_ARGUMENT;
        }
        if (A->blocks.shape[1 + aa] != B->blocks.shape[1 + ab]){
            return OTI_ERR_SIZE;
        }
        used_a[aa] = 1;
        used_b[ab] = 1;
        K *= A->blocks.shape[1 + aa];
    }

    for (d = 0; d < nda; d++){
        if (!used_a[d]){
            perm_a[n_free_a] = d;
            sh_out[n_free_a] = A->blocks.shape[1 + d];
            M *= A->blocks.shape[1 + d];
            n_free_a++;
        }
    }
    for (i = 0; i < naxes; i++){
        int32_t aa = axes_a[i];
        if (aa < 0){ aa += nda; }
        perm_a[n_free_a + i] = aa;
    }

    for (i = 0; i < naxes; i++){
        int32_t ab = axes_b[i];
        if (ab < 0){ ab += ndb; }
        perm_b[i] = ab;
    }
    for (d = 0; d < ndb; d++){
        if (!used_b[d]){
            perm_b[naxes + n_free_b] = d;
            sh_out[n_free_a + n_free_b] = B->blocks.shape[1 + d];
            N *= B->blocks.shape[1 + d];
            n_free_b++;
        }
    }
    if (n_free_a + n_free_b > DGOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&va);
    oarrdss_init_empty(&vb);
    oarrdss_init_empty(&m1);
    oarrdss_init_empty(&m2);
    oarrdss_init_empty(&prod);

    st = oarrdss_view_transpose(A, nda, perm_a, &va);
    if (st == OTI_OK){ st = oarrdss_view_transpose(B, ndb, perm_b, &vb); }
    sh_a2[0] = M; sh_a2[1] = K;
    sh_b2[0] = K; sh_b2[1] = N;
    if (st == OTI_OK){ st = oarrdss_reshape_copy_to(&va, 2, sh_a2, ND_LAYOUT_C, &m1); }
    if (st == OTI_OK){ st = oarrdss_reshape_copy_to(&vb, 2, sh_b2, ND_LAYOUT_C, &m2); }
    if (st == OTI_OK){ st = dgoa_matmul_2d(&m1, &m2, 0, &prod); }
    if (st == OTI_OK){
        oarrdss_t out_r;
        oarrdss_init_empty(&out_r);
        st = oarrdss_reshape_copy_to(&prod, n_free_a + n_free_b, sh_out, ND_LAYOUT_F, &out_r);
        if (st == OTI_OK){
            st = dgob_store(&out_r, res);
        } else {
            oarrdss_free(&out_r);
        }
    }
    oarrdss_free(&va);
    oarrdss_free(&vb);
    oarrdss_free(&m1);
    oarrdss_free(&m2);
    oarrdss_free(&prod);
    return st;
}

static void dgoa_kron_block_acc(const coeff_t* A, uint64_t ma, uint64_t na,
                                const coeff_t* B, uint64_t mb, uint64_t nb,
                                coeff_t* R){
    uint64_t mr = ma * mb;
    uint64_t ia, ja, ib, jb;
    for (ja = 0; ja < na; ja++){
        for (jb = 0; jb < nb; jb++){
            coeff_t* col = R + (ja * nb + jb) * mr;
            for (ia = 0; ia < ma; ia++){
                coeff_t av = A[ia + ja * ma];
                coeff_t* dst = col + ia * mb;
                for (ib = 0; ib < mb; ib++){
                    dst[ib] += av * B[ib + jb * mb];
                }
            }
        }
    }
}

int oarrdss_kron_to(const oarrdss_t* A, const oarrdss_t* B, oarrdss_t* res){
    oarrdss_t pa, pb, local;
    const oarrdss_t *ua = A, *ub = B;
    int32_t nda, ndb, ndr, d;
    int64_t sh_r[DGOB_MAX_SDIM];
    dgob_shape_t Sr;
    dgok_pair_plan_t plan;
    ord_t trc, aa, ab, act, s, t;
    uint64_t ma, na, mb, nb, sr;
    int st;

    if (A == NULL || B == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(B) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&pa);
    oarrdss_init_empty(&pb);
    oarrdss_init_empty(&local);

    nda = oarrdss_ndim(A);
    ndb = oarrdss_ndim(B);
    ndr = (nda > ndb) ? nda : ndb;
    if (ndr > DGOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }

    if (!dgob_canon(A)){
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &pa);
        if (st != OTI_OK){ return st; }
        ua = &pa;
    }
    if (!dgob_canon(B)){
        dgob_shape_t Sb = dgob_shape_f(B);
        st = dgob_pack(B, &Sb, &pb);
        if (st != OTI_OK){ oarrdss_free(&pa); return st; }
        ub = &pb;
    }

    Sr.sdim   = ndr;
    Sr.layout = ND_LAYOUT_F;
    for (d = 0; d < ndr; d++){
        int32_t ia = d - (ndr - nda);
        int32_t ib = d - (ndr - ndb);
        int64_t ea = (ia >= 0) ? ua->blocks.shape[1 + ia] : 1;
        int64_t eb = (ib >= 0) ? ub->blocks.shape[1 + ib] : 1;
        sh_r[d]   = ea * eb;
        Sr.ext[d] = (uint64_t)sh_r[d];
    }

    trc = (oarrdss_trc_order(ua) > oarrdss_trc_order(ub))
          ? oarrdss_trc_order(ua) : oarrdss_trc_order(ub);
    aa  = dgoa_clip_act(ua, trc);
    ab  = dgoa_clip_act(ub, trc);
    act = (ord_t)(aa + ab);
    if (act > trc){ act = trc; }

    st = dgok_pair_init(ua, ub, &plan);
    if (st != OTI_OK){
        oarrdss_free(&pa);
        oarrdss_free(&pb);
        return st;
    }

    {
        const bases_t* ub_ptr = plan.path0 ? oarrdss_bases(ua)
                                : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&local, plan.kind, ub_ptr, plan.nu, &Sr, trc, NULL);
    }
    if (st == OTI_OK){
        sr = oarrdss_size(&local);
        if (sr > 0){
            coeff_t* R = oarrdss_data(&local);
            const coeff_t* Ad = oarrdss_data(ua);
            const coeff_t* Bd = oarrdss_data(ub);
            bases_t ka = oarrdss_nbases(ua), kb = oarrdss_nbases(ub), u;
            memset(R, 0, (size_t)local.blocks.shape[0] * (size_t)sr * sizeof(coeff_t));

            if (ndr <= 2){
                ma = (nda == 2) ? (uint64_t)ua->blocks.shape[1] : 1u;
                na = (nda >= 1) ? (uint64_t)ua->blocks.shape[nda] : 1u;
                mb = (ndb == 2) ? (uint64_t)ub->blocks.shape[1] : 1u;
                nb = (ndb >= 1) ? (uint64_t)ub->blocks.shape[ndb] : 1u;
                uint64_t sa = ma * na, sb = mb * nb;
                dgoa_kron_block_acc(Ad, ma, na, Bd, mb, nb, R);
                for (u = 0; u < plan.nu; u++){
                    int32_t ia = plan.path0 ? (int32_t)u : plan.ia[u];
                    int32_t ib = plan.path0 ? (int32_t)u : plan.ib[u];
                    if (ia >= 0){
                        for (s = 1; s <= aa; s++){
                            const coeff_t* As = Ad + oarrdss_block_index(ka, s, (bases_t)ia) * sa;
                            ord_t thi = (ord_t)(trc - s);
                            if (ab < thi){ thi = ab; }
                            if (ib < 0){ thi = 0; }
                            for (t = 0; t <= thi; t++){
                                const coeff_t* Bt = (t == 0) ? Bd
                                    : (Bd + oarrdss_block_index(kb, t, (bases_t)ib) * sb);
                                coeff_t* Rp = R + oarrdss_block_index(plan.nu, (ord_t)(s + t), u) * sr;
                                dgoa_kron_block_acc(As, ma, na, Bt, mb, nb, Rp);
                            }
                        }
                    }
                    if (ib >= 0){
                        for (t = 1; t <= ab; t++){
                            const coeff_t* Bt = Bd + oarrdss_block_index(kb, t, (bases_t)ib) * sb;
                            coeff_t* Rp = R + oarrdss_block_index(plan.nu, t, u) * sr;
                            dgoa_kron_block_acc(Ad, ma, na, Bt, mb, nb, Rp);
                        }
                    }
                }
            } else {
                // General n-D Kronecker: index element by element in F order.
                uint64_t sa = oarrdss_size(ua), sb = oarrdss_size(ub);
                int64_t ca[DGOB_MAX_SDIM], cb[DGOB_MAX_SDIM], cr[DGOB_MAX_SDIM];
                uint64_t idx;
                for (idx = 0; idx < sr; idx++){
                    uint64_t rem = idx, ea_off = 0, eb_off = 0;
                    uint64_t stra = 1, strb = 1;
                    for (d = 0; d < ndr; d++){
                        cr[d] = (int64_t)(rem % Sr.ext[d]);
                        rem /= Sr.ext[d];
                    }
                    for (d = 0; d < ndr; d++){
                        int32_t ia_d = d - (ndr - nda);
                        int32_t ib_d = d - (ndr - ndb);
                        int64_t eb = (ib_d >= 0) ? ub->blocks.shape[1 + ib_d] : 1;
                        ca[d] = cr[d] / eb;
                        cb[d] = cr[d] % eb;
                        if (ia_d >= 0){
                            ea_off += (uint64_t)ca[d] * stra;
                            stra   *= (uint64_t)ua->blocks.shape[1 + ia_d];
                        }
                        if (ib_d >= 0){
                            eb_off += (uint64_t)cb[d] * strb;
                            strb   *= (uint64_t)ub->blocks.shape[1 + ib_d];
                        }
                    }
                    R[idx] += Ad[ea_off] * Bd[eb_off];
                    for (u = 0; u < plan.nu; u++){
                        int32_t ia = plan.path0 ? (int32_t)u : plan.ia[u];
                        int32_t ib = plan.path0 ? (int32_t)u : plan.ib[u];
                        if (ia >= 0){
                            for (s = 1; s <= aa; s++){
                                coeff_t av = Ad[oarrdss_block_index(ka, s, (bases_t)ia) * sa + ea_off];
                                ord_t thi = (ord_t)(trc - s);
                                if (ab < thi){ thi = ab; }
                                if (ib < 0){ thi = 0; }
                                for (t = 0; t <= thi; t++){
                                    coeff_t bv = (t == 0) ? Bd[eb_off]
                                        : Bd[oarrdss_block_index(kb, t, (bases_t)ib) * sb + eb_off];
                                    R[oarrdss_block_index(plan.nu, (ord_t)(s + t), u) * sr + idx] += av * bv;
                                }
                            }
                        }
                        if (ib >= 0){
                            for (t = 1; t <= ab; t++){
                                coeff_t bv = Bd[oarrdss_block_index(kb, t, (bases_t)ib) * sb + eb_off];
                                R[oarrdss_block_index(plan.nu, t, u) * sr + idx] += Ad[ea_off] * bv;
                            }
                        }
                    }
                }
            }
        }
        oarrdss_set_act_order(&local, act);
    }

    dgok_pair_free(&plan);
    oarrdss_free(&pa);
    oarrdss_free(&pb);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}
