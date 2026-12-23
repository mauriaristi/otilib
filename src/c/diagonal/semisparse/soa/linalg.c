// Diagonal semi-sparse SoA Tier-1 linear algebra: LU, batched dgetrs solve, inv, det, Bird's exact
// det, and stacked batch drivers (PLAN-diagonal.md Phase 2).
// Unity-included from src/c/diagonal.c; static prefix: dgol_.
//
// Zero precomputed multiplication tables; zero dhelpl_t; zero #pragma omp critical.

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     LU FACTORIZATION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_lu_factor(const oarrdss_t* A, oarrdss_lu_t* lu){
    int info = 0, st;
    uint64_t n;

    if (A == NULL || lu == NULL || dgob_check_kind(A) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&lu->A);
    lu->p_ipiv = NULL;

    n = oarrdss_nrows(A);
    if (oarrdss_ndim(A) != 2 || n != oarrdss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    {
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &lu->A);
    }
    if (st != OTI_OK){
        oarrdss_free(&lu->A);
        return (st == OTI_ERR_MEMORY) ? OTI_ERR_MEMORY : st;
    }

    lu->p_ipiv = (int*)malloc((size_t)n * sizeof(int) + 1);
    if (lu->p_ipiv == NULL){
        oarrdss_free(&lu->A);
        return OTI_ERR_MEMORY;
    }

    if (n > 0){
        oti_dgetrf((int)n, (int)n, oarrdss_data(&lu->A), (int)n, lu->p_ipiv, &info);
        if (info < 0){
            oarrdss_lu_free(lu);
            return OTI_ERR_ARGUMENT;
        }
    }
    return info;
}

void oarrdss_lu_free(oarrdss_lu_t* lu){
    if (lu == NULL){
        return;
    }
    oarrdss_free(&lu->A);
    free(lu->p_ipiv);
    lu->p_ipiv = NULL;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BATCHED dgetrs SOLVE     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgol_lu_solve_impl(const oarrdss_lu_t* lu, const oarrdss_t* b, int b_is_eye,
                              oarrdss_t* x){
    const oarrdss_t* A;
    oarrdss_t b_pack, local;
    const oarrdss_t* b_use = b;
    dgok_pair_plan_t plan;
    dgob_shape_t S;
    uint64_t n, m, sa, sx, i;
    bases_t ka, kb, nu, u;
    ord_t trc_a, trc_b, trc, act_a, act_b, act, p, s;
    const coeff_t *Au, *Bu;
    coeff_t *X;
    int info = 0, st = OTI_OK;

    if (lu == NULL || x == NULL || dgob_check_kind(&lu->A) != OTI_OK
        || dgob_check_kind(x) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(x)){
        return OTI_ERR_READONLY;
    }
    if (!b_is_eye && (b == NULL || dgob_check_kind(b) != OTI_OK)){
        return OTI_ERR_ARGUMENT;
    }

    A = &lu->A;
    n = oarrdss_nrows(A);

    if (b_is_eye){
        m = n;
        S = dgob_shape2(n, n, ND_LAYOUT_F);
    } else if (oarrdss_ndim(b) == 1){
        m = 1;
        S = dgob_shape_f(b);
    } else if (oarrdss_ndim(b) == 2){
        m = oarrdss_ncols(b);
        S = dgob_shape2(n, m, ND_LAYOUT_F);
    } else {
        return OTI_ERR_SIZE;
    }

    if (oarrdss_ndim(A) != 2 || n != oarrdss_ncols(A)
        || (!b_is_eye && oarrdss_nrows(b) != n) || !oti_lapack_fits(n) || !oti_lapack_fits(m)){
        return OTI_ERR_SIZE;
    }
    if (n > 0 && lu->p_ipiv == NULL){
        return OTI_ERR_ARGUMENT;
    }
    for (i = 0; i < n; i++){
        if (lu->p_ipiv[i] < 1 || (uint64_t)lu->p_ipiv[i] > n){
            return OTI_LINALG_ERR_PIVOT;
        }
    }
    for (i = 0; i < n; i++){
        if (oarrdss_data(A)[i + i * n] == 0.0){
            return (int)(i + 1);
        }
    }

    oarrdss_init_empty(&b_pack);
    oarrdss_init_empty(&local);

    if (!b_is_eye && !dgob_canon(b)){
        dgob_shape_t Sb = dgob_shape_f(b);
        st = dgob_pack(b, &Sb, &b_pack);
        if (st != OTI_OK){
            return st;
        }
        b_use = &b_pack;
    }

    ka    = oarrdss_nbases(A);
    kb    = b_is_eye ? 0 : oarrdss_nbases(b_use);
    trc_a = oarrdss_trc_order(A);
    trc_b = b_is_eye ? 0 : oarrdss_trc_order(b_use);
    trc   = (trc_a > trc_b) ? trc_a : trc_b;
    act_a = dgoa_clip_act(A, trc);
    act_b = b_is_eye ? 0 : dgoa_clip_act(b_use, trc);
    act   = (act_a > 0) ? trc : act_b;

    st = dgok_pair_init(A, b_is_eye ? NULL : b_use, &plan);
    if (st != OTI_OK){
        oarrdss_free(&b_pack);
        return st;
    }
    nu = plan.nu;

    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(A)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&local, plan.kind, ub, nu, &S, trc, NULL);
    }
    if (st != OTI_OK){
        dgok_pair_free(&plan);
        oarrdss_free(&b_pack);
        return st;
    }

    sa = n * n;
    sx = n * m;
    Au = oarrdss_data(A);
    Bu = b_is_eye ? NULL : oarrdss_data(b_use);
    X  = oarrdss_data(&local);

    if (sx > 0){
        memset(X, 0, (size_t)local.blocks.shape[0] * (size_t)sx * sizeof(coeff_t));

        // Order 0: X_0 = LU^{-1} B_0.
        if (b_is_eye){
            for (i = 0; i < n; i++){
                X[i + i * n] = 1.0;
            }
        } else {
            memcpy(X, Bu, (size_t)sx * sizeof(coeff_t));
        }
        oti_dgetrs('N', (int)n, (int)m, Au, (int)n, lu->p_ipiv, X, (int)n, &info);
        if (info != 0){
            st = (info < 0) ? OTI_ERR_ARGUMENT : info;
            goto cleanup;
        }

        // Order-by-order lifting: one batched BLAS-3 dgetrs per order across all nu bases.
        for (p = 1; p <= act && nu > 0; p++){
            coeff_t* Xp_base = X + oarrdss_order_offset(nu, p) * sx;
            for (u = 0; u < nu; u++){
                int32_t ia = plan.path0 ? (int32_t)u : plan.ia[u];
                int32_t ib = plan.path0 ? (int32_t)u : (b_is_eye ? -1 : plan.ib[u]);
                coeff_t* Xpu = Xp_base + (uint64_t)u * sx;
                if (!b_is_eye && ib >= 0 && p <= act_b){
                    memcpy(Xpu, Bu + oarrdss_block_index(kb, p, (bases_t)ib) * sx,
                           (size_t)sx * sizeof(coeff_t));
                }
                if (ia >= 0 && act_a > 0){
                    ord_t shi = (p < act_a) ? p : act_a;
                    for (s = 1; s <= shi; s++){
                        const coeff_t* Asu = Au + oarrdss_block_index(ka, s, (bases_t)ia) * sa;
                        const coeff_t* Xr  = (p == s) ? X
                            : (X + oarrdss_block_index(nu, (ord_t)(p - s), u) * sx);
                        oti_dgemm('N', 'N', (int)n, (int)m, (int)n,
                                  -1.0, Asu, (int)n, Xr, (int)n, 1.0, Xpu, (int)n);
                    }
                }
            }

            if (oti_lapack_fits((uint64_t)nu * m)){
                oti_dgetrs('N', (int)n, (int)((uint64_t)nu * m),
                           Au, (int)n, lu->p_ipiv, Xp_base, (int)n, &info);
                if (info != 0){
                    st = (info < 0) ? OTI_ERR_ARGUMENT : info;
                    goto cleanup;
                }
            } else {
                for (u = 0; u < nu; u++){
                    oti_dgetrs('N', (int)n, (int)m, Au, (int)n, lu->p_ipiv,
                               Xp_base + (uint64_t)u * sx, (int)n, &info);
                    if (info != 0){
                        st = (info < 0) ? OTI_ERR_ARGUMENT : info;
                        goto cleanup;
                    }
                }
            }
        }
    }

    oarrdss_set_act_order(&local, act);

cleanup:
    dgok_pair_free(&plan);
    oarrdss_free(&b_pack);
    if (st == OTI_OK){
        st = dgob_store(&local, x);
    } else {
        oarrdss_free(&local);
    }
    return st;
}

int oarrdss_lu_solve(const oarrdss_lu_t* lu, const oarrdss_t* b, oarrdss_t* x){
    return dgol_lu_solve_impl(lu, b, 0, x);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SOLVE & INVERSE (2-D & STACKED)     -----------------------------
// -------------------------------------------------------------------------------------------------------

static int dgol_solve_2d(const oarrdss_t* K, const oarrdss_t* b, oarrdss_t* x){
    oarrdss_lu_t lu;
    int st;
    st = oarrdss_lu_factor(K, &lu);
    if (st == OTI_OK){
        st = dgol_lu_solve_impl(&lu, b, 0, x);
    }
    oarrdss_lu_free(&lu);
    return st;
}

static int dgol_inv_2d(const oarrdss_t* A, oarrdss_t* res){
    oarrdss_lu_t lu;
    int st;
    st = oarrdss_lu_factor(A, &lu);
    if (st == OTI_OK){
        st = dgol_lu_solve_impl(&lu, NULL, 1, res);
    }
    oarrdss_lu_free(&lu);
    return st;
}

typedef struct {
    const oarrdss_t* K;
    const oarrdss_t* b;
    oarrdss_t*       x;
    int32_t          bdim;
    int32_t          b_is_vec;
    int32_t          is_inv;
    int64_t          bshape[DGOB_MAX_SDIM];
    int64_t          k_bstr[DGOB_MAX_SDIM];
    int64_t          b_bstr[DGOB_MAX_SDIM];
    int64_t          x_bstr[DGOB_MAX_SDIM];
    uint64_t         n, m;
    int*             statuses;
} dgol_batch_arg_t;

static int dgol_batch_chunk(void* varg, int64_t idx, int32_t worker){
    dgol_batch_arg_t* g = (dgol_batch_arg_t*)varg;
    int64_t rem = idx, koff = 0, boff = 0, xoff = 0;
    int32_t d;
    oarrdss_t vk, vb, tmp;
    int st;
    (void)worker;

    for (d = g->bdim - 1; d >= 0; d--){
        int64_t coord = rem % g->bshape[d];
        rem /= g->bshape[d];
        koff += coord * g->k_bstr[d];
        boff += coord * g->b_bstr[d];
        xoff += coord * g->x_bstr[d];
    }

    oarrdss_init_empty(&vk);
    oarrdss_init_empty(&vb);
    oarrdss_init_empty(&tmp);

    vk.blocks.ndim = 3; vk.blocks.dtype = OTI_F64; vk.blocks.buf = g->K->blocks.buf;
    vk.blocks.data = oarrdss_data(g->K) + koff;
    vk.blocks.shape[0] = g->K->blocks.shape[0]; vk.blocks.strides[0] = g->K->blocks.strides[0];
    vk.blocks.shape[1] = (int64_t)g->n; vk.blocks.strides[1] = g->K->blocks.strides[g->K->blocks.ndim - 2];
    vk.blocks.shape[2] = (int64_t)g->n; vk.blocks.strides[2] = g->K->blocks.strides[g->K->blocks.ndim - 1];
    vk.meta = g->K->meta; vk.cap = g->K->cap; vk.flags = OARR_VIEW;
    nd_update_flags(&vk.blocks);

    if (g->is_inv){
        st = dgol_inv_2d(&vk, &tmp);
    } else {
        vb.blocks.dtype = OTI_F64; vb.blocks.buf = g->b->blocks.buf;
        vb.blocks.data  = oarrdss_data(g->b) + boff;
        vb.blocks.shape[0] = g->b->blocks.shape[0]; vb.blocks.strides[0] = g->b->blocks.strides[0];
        if (g->b_is_vec){
            vb.blocks.ndim = 2;
            vb.blocks.shape[1] = (int64_t)g->n;
            vb.blocks.strides[1] = g->b->blocks.strides[1];
        } else {
            vb.blocks.ndim = 3;
            vb.blocks.shape[1] = (int64_t)g->n; vb.blocks.strides[1] = g->b->blocks.strides[g->b->blocks.ndim - 2];
            vb.blocks.shape[2] = (int64_t)g->m; vb.blocks.strides[2] = g->b->blocks.strides[g->b->blocks.ndim - 1];
        }
        vb.meta = g->b->meta; vb.cap = g->b->cap; vb.flags = OARR_VIEW;
        nd_update_flags(&vb.blocks);
        st = dgol_solve_2d(&vk, &vb, &tmp);
    }

    if (st == OTI_OK){
        uint64_t nb = (uint64_t)g->x->blocks.shape[0];
        uint64_t blk_i, sx = g->n * g->m, r, c;
        int64_t xs1 = g->x->blocks.strides[g->x->blocks.ndim - (g->b_is_vec ? 1 : 2)];
        int64_t xs2 = g->b_is_vec ? 0 : g->x->blocks.strides[g->x->blocks.ndim - 1];
        for (blk_i = 0; blk_i < nb; blk_i++){
            const coeff_t* src_b = oarrdss_data(&tmp) + blk_i * sx;
            coeff_t* dst_b = oarrdss_data(g->x) + xoff + (int64_t)blk_i * g->x->blocks.strides[0];
            for (c = 0; c < g->m; c++){
                for (r = 0; r < g->n; r++){
                    dst_b[(int64_t)r * xs1 + (int64_t)c * xs2] = src_b[r + c * g->n];
                }
            }
        }
    }
    oarrdss_free(&tmp);
    g->statuses[idx] = st;
    return OTI_OK;
}

int oarrdss_solve_to(const oarrdss_t* K, const oarrdss_t* b, oarrdss_t* x){
    int32_t nk, nb, b_is_vec, bdk, bdb, bdim, d;
    int64_t bshape[DGOB_MAX_SDIM], k_bstr[DGOB_MAX_SDIM], b_bstr[DGOB_MAX_SDIM];
    int64_t nbatch = 1, i;
    dgob_shape_t Sx;
    dgok_pair_plan_t plan;
    oarrdss_t local;
    ord_t trc, act_k, act_b, act;
    uint64_t n, m;
    dgol_batch_arg_t arg;
    int st;

    if (K == NULL || b == NULL || x == NULL
        || dgob_check_kind(K) != OTI_OK || dgob_check_kind(b) != OTI_OK
        || dgob_check_kind(x) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(x)){
        return OTI_ERR_READONLY;
    }

    nk = oarrdss_ndim(K);
    nb = oarrdss_ndim(b);
    if (nk < 2 || nb < 1){
        return OTI_ERR_SIZE;
    }
    if (nk == 2 && nb <= 2){
        return dgol_solve_2d(K, b, x);
    }

    n = (uint64_t)K->blocks.shape[nk];
    if ((uint64_t)K->blocks.shape[nk - 1] != n){
        return OTI_ERR_SIZE;
    }
    b_is_vec = (nb == 1);
    m = b_is_vec ? 1u : (uint64_t)b->blocks.shape[nb];
    if ((uint64_t)b->blocks.shape[b_is_vec ? 1 : (nb - 1)] != n){
        return OTI_ERR_SIZE;
    }

    bdk = nk - 2;
    bdb = b_is_vec ? 0 : (nb - 2);
    bdim = (bdk > bdb) ? bdk : bdb;
    for (d = 0; d < bdim; d++){
        int32_t ik = d - (bdim - bdk);
        int32_t ib = d - (bdim - bdb);
        int64_t ek = (ik >= 0) ? K->blocks.shape[1 + ik] : 1;
        int64_t eb = (ib >= 0) ? b->blocks.shape[1 + ib] : 1;
        if (ek == eb){
            bshape[d] = ek;
            k_bstr[d] = (ik >= 0) ? K->blocks.strides[1 + ik] : 0;
            b_bstr[d] = (ib >= 0) ? b->blocks.strides[1 + ib] : 0;
        } else if (ek == 1){
            bshape[d] = eb;
            k_bstr[d] = 0;
            b_bstr[d] = b->blocks.strides[1 + ib];
        } else if (eb == 1){
            bshape[d] = ek;
            k_bstr[d] = K->blocks.strides[1 + ik];
            b_bstr[d] = 0;
        } else {
            return OTI_ERR_SIZE;
        }
        if (bshape[d] == 0){ nbatch = 0; }
        else if (nbatch > 0){ nbatch *= bshape[d]; }
    }

    trc = (oarrdss_trc_order(K) > oarrdss_trc_order(b))
          ? oarrdss_trc_order(K) : oarrdss_trc_order(b);
    act_k = dgoa_clip_act(K, trc);
    act_b = dgoa_clip_act(b, trc);
    act   = (act_k > 0) ? trc : act_b;

    st = dgok_pair_init(K, b, &plan);
    if (st != OTI_OK){ return st; }

    Sx.sdim = bdim + (b_is_vec ? 1 : 2);
    Sx.layout = ND_LAYOUT_F;
    for (d = 0; d < bdim; d++){ Sx.ext[d] = (uint64_t)bshape[d]; }
    Sx.ext[bdim] = n;
    if (!b_is_vec){ Sx.ext[bdim + 1] = m; }

    oarrdss_init_empty(&local);
    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(K)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&local, plan.kind, ub, plan.nu, &Sx, trc, NULL);
    }
    if (st == OTI_OK && nbatch > 0 && n > 0 && m > 0){
        arg.statuses = (int*)calloc((size_t)nbatch, sizeof(int));
        if (arg.statuses == NULL){
            st = OTI_ERR_MEMORY;
        } else {
            arg.K = K; arg.b = b; arg.x = &local;
            arg.bdim = bdim; arg.b_is_vec = b_is_vec; arg.is_inv = 0;
            for (d = 0; d < bdim; d++){
                arg.bshape[d] = bshape[d];
                arg.k_bstr[d] = k_bstr[d];
                arg.b_bstr[d] = b_bstr[d];
                arg.x_bstr[d] = local.blocks.strides[1 + d];
            }
            arg.n = n; arg.m = m;
            oti_parallel_for_blas(NULL, nbatch, dgol_batch_chunk, &arg);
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
    dgok_pair_free(&plan);
    return (st == OTI_OK) ? dgob_store(&local, x) : (oarrdss_free(&local), st);
}

int oarrdss_inv_to(const oarrdss_t* A, oarrdss_t* res){
    int32_t na, bdim, d;
    int64_t nbatch = 1, i;
    dgob_shape_t S;
    oarrdss_t local;
    dgol_batch_arg_t arg;
    uint64_t n;
    int st;

    if (A == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    na = oarrdss_ndim(A);
    if (na < 2){
        return OTI_ERR_SIZE;
    }
    if (na == 2){
        return dgol_inv_2d(A, res);
    }

    n = (uint64_t)A->blocks.shape[na];
    if ((uint64_t)A->blocks.shape[na - 1] != n){
        return OTI_ERR_SIZE;
    }
    bdim = na - 2;
    S = dgob_shape_f(A);
    for (d = 0; d < bdim; d++){
        if (S.ext[d] == 0){ nbatch = 0; }
        else if (nbatch > 0){ nbatch *= (int64_t)S.ext[d]; }
    }

    oarrdss_init_empty(&local);
    st = dgob_result_shape_kind(&local, dgob_kind_of(A), oarrdss_bases(A), oarrdss_nbases(A),
                                &S, oarrdss_trc_order(A), NULL);
    if (st == OTI_OK && nbatch > 0 && n > 0){
        arg.statuses = (int*)calloc((size_t)nbatch, sizeof(int));
        if (arg.statuses == NULL){
            st = OTI_ERR_MEMORY;
        } else {
            arg.K = A; arg.b = NULL; arg.x = &local;
            arg.bdim = bdim; arg.b_is_vec = 0; arg.is_inv = 1;
            for (d = 0; d < bdim; d++){
                arg.bshape[d] = A->blocks.shape[1 + d];
                arg.k_bstr[d] = A->blocks.strides[1 + d];
                arg.b_bstr[d] = 0;
                arg.x_bstr[d] = local.blocks.strides[1 + d];
            }
            arg.n = n; arg.m = n;
            oti_parallel_for_blas(NULL, nbatch, dgol_batch_chunk, &arg);
            for (i = 0; i < nbatch; i++){
                if (arg.statuses[i] != OTI_OK){
                    st = arg.statuses[i];
                    break;
                }
            }
            free(arg.statuses);
        }
    }
    oarrdss_set_act_order(&local, (oarrdss_act_order(A) > 0) ? oarrdss_trc_order(A) : 0);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     DETERMINANT (ERROR & BIRD EXACT)     ----------------------------
// -------------------------------------------------------------------------------------------------------

static int dgol_small_info(const coeff_t* a, uint64_t n){
    coeff_t lu[9];
    int ipiv[3], info = 0;
    memcpy(lu, a, (size_t)(n * n) * sizeof(coeff_t));
    oti_dgetrf((int)n, (int)n, lu, (int)n, ipiv, &info);
    return info;
}

// Bird's division-free determinant over diagonal OTI scalars (power-of-two scaling per row).
static int dgol_det_bird(const oarrdss_t* A, dssotinum_t* res){
    uint64_t n = oarrdss_nrows(A), i, j, r, c;
    bases_t k = oarrdss_nbases(A);
    ord_t trc = oarrdss_trc_order(A);
    int64_t exp_sum = 0;
    oarrdss_t As, X, mu, tmp;
    int st = OTI_OK;

    oarrdss_init_empty(&As);
    oarrdss_init_empty(&X);
    oarrdss_init_empty(&mu);
    oarrdss_init_empty(&tmp);

    st = oarrdss_copy_to(A, &As);
    if (st != OTI_OK){ return st; }

    // Power-of-two row scaling to prevent overflow/underflow without altering rounding.
    {
        coeff_t* d = oarrdss_data(&As);
        uint64_t sz = n * n, nb = (uint64_t)As.blocks.shape[0], b;
        for (i = 0; i < n; i++){
            double mx = 0.0;
            int e2 = 0;
            for (b = 0; b < nb; b++){
                for (j = 0; j < n; j++){
                    double av = fabs(d[b * sz + i + j * n]);
                    if (av > mx){ mx = av; }
                }
            }
            if (mx > 0.0 && isfinite(mx)){
                (void)frexp(mx, &e2);
                double sc = ldexp(1.0, -e2);
                exp_sum += e2;
                for (b = 0; b < nb; b++){
                    for (j = 0; j < n; j++){
                        d[b * sz + i + j * n] *= sc;
                    }
                }
            }
        }
    }

    // X starts as As; mu is strictly upper-triangular negated prefix sums.
    st = oarrdss_copy_to(&As, &X);
    for (r = 0; r + 1 < n && st == OTI_OK; r++){
        st = dgob_result_shape_kind(&mu, dgob_kind_of(&As), oarrdss_bases(&As), k,
                                    &(dgob_shape_t){2, ND_LAYOUT_F, {n, n}}, trc, NULL);
        if (st != OTI_OK){ break; }
        {
            uint64_t sz = n * n, nb = (uint64_t)mu.blocks.shape[0], b;
            coeff_t* md = oarrdss_data(&mu);
            const coeff_t* xd = oarrdss_data(&X);
            memset(md, 0, (size_t)nb * (size_t)sz * sizeof(coeff_t));
            for (i = 0; i < n; i++){
                for (j = i + 1; j < n; j++){
                    for (b = 0; b < nb; b++){
                        md[b * sz + i + j * n] = xd[b * sz + i + j * n];
                    }
                }
            }
            for (i = 0; i < n; i++){
                coeff_t* s_buf = (coeff_t*)calloc((size_t)nb, sizeof(coeff_t));
                if (s_buf == NULL){ st = OTI_ERR_MEMORY; break; }
                for (c = i + 1; c < n; c++){
                    for (b = 0; b < nb; b++){
                        s_buf[b] += xd[b * sz + c + c * n];
                    }
                }
                for (b = 0; b < nb; b++){
                    md[b * sz + i + i * n] = -s_buf[b];
                }
                free(s_buf);
            }
            if (st != OTI_OK){ break; }
            oarrdss_set_act_order(&mu, oarrdss_act_order(&X));
        }
        st = dgoa_matmul_2d(&mu, &As, &tmp);
        if (st == OTI_OK){
            dgob_move(&tmp, &X);
        }
    }

    if (st == OTI_OK){
        st = oarrdss_get_item_to(0, 0, &X, res);
        if (st == OTI_OK){
            if ((n & 1u) == 0u){
                res->re = -res->re;
                if (res->p_im != NULL && k > 0 && trc > 0){
                    size_t ni = (size_t)k * (size_t)trc;
                    size_t t;
                    for (t = 0; t < ni; t++){ res->p_im[t] = -res->p_im[t]; }
                }
            }
            if (exp_sum != 0){
                int sh = (exp_sum > 1020) ? 1020 : ((exp_sum < -1020) ? -1020 : (int)exp_sum);
                double sc = ldexp(1.0, sh);
                res->re *= sc;
                if (res->p_im != NULL && k > 0 && trc > 0){
                    size_t ni = (size_t)k * (size_t)trc;
                    size_t t;
                    for (t = 0; t < ni; t++){ res->p_im[t] *= sc; }
                }
            }
        }
    }

    oarrdss_free(&tmp);
    oarrdss_free(&mu);
    oarrdss_free(&X);
    oarrdss_free(&As);
    return st;
}

int oarrdss_det_ex_to(const oarrdss_t* A, int32_t singular, dssotinum_t* res){
    oarrdss_t pa;
    const oarrdss_t* a = A;
    uint64_t n, i, j;
    bases_t k, u;
    ord_t trc, act, p, q;
    int st = OTI_OK, info = 0;

    if (A == NULL || res == NULL || dgob_check_kind(A) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT){
        return OTI_ERR_ARGUMENT;
    }
    n = oarrdss_nrows(A);
    if (oarrdss_ndim(A) != 2 || n != oarrdss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&pa);
    if (!dgob_canon(A)){
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &pa);
        if (st != OTI_OK){ return st; }
        a = &pa;
    }

    k   = oarrdss_nbases(a);
    trc = oarrdss_trc_order(a);
    act = dgoa_clip_act(a, trc);

    if (n == 0){
        bases_t stk[128], *heap = NULL;
        const bases_t* pb = oarrdss_bases(a);
        if (k > 0 && pb == NULL && oarrdss_is_dense(a)){
            bases_t bu, *buf = stk;
            if (k > 128){
                buf = (bases_t*)malloc((size_t)k * sizeof(bases_t));
                if (buf == NULL){ oarrdss_free(&pa); return OTI_ERR_MEMORY; }
                heap = buf;
            }
            for (bu = 0; bu < k; bu++){ buf[bu] = (bases_t)(bu + 1u); }
            pb = buf;
        }
        st = dssoti_create_empty_to(pb, k, trc, res);
        free(heap);
        if (st == OTI_OK){
            res->re = 1.0;
            res->act_order = 0;
        }
        oarrdss_free(&pa);
        return st;
    }

    if (singular == OARR_DET_EXACT){
        st = dgol_det_bird(a, res);
        oarrdss_free(&pa);
        return st;
    }

    // OARR_DET_ERROR: closed forms for n = 1, 2, 3.
    if (n == 1){
        if (oarrdss_data(a)[0] == 0.0){
            oarrdss_free(&pa);
            return 1;
        }
        st = oarrdss_get_item_to(0, 0, a, res);
        oarrdss_free(&pa);
        return st;
    }
    if (n == 2){
        const coeff_t* d = oarrdss_data(a);
        if (d[0] * d[3] - d[1] * d[2] == 0.0){
            info = dgol_small_info(d, 2);
            if (info > 0){ oarrdss_free(&pa); return info; }
        }
        dssotinum_t a00 = dssoti_init(), a01 = dssoti_init(), a10 = dssoti_init(), a11 = dssoti_init();
        dssotinum_t t1 = dssoti_init(), t2 = dssoti_init();
        st = oarrdss_get_item_to(0, 0, a, &a00);
        if (st == OTI_OK){ st = oarrdss_get_item_to(0, 1, a, &a01); }
        if (st == OTI_OK){ st = oarrdss_get_item_to(1, 0, a, &a10); }
        if (st == OTI_OK){ st = oarrdss_get_item_to(1, 1, a, &a11); }
        if (st == OTI_OK){ st = dssoti_mul_oo_to(&a00, &a11, &t1); }
        if (st == OTI_OK){ st = dssoti_mul_oo_to(&a01, &a10, &t2); }
        if (st == OTI_OK){ st = dssoti_sub_oo_to(&t1, &t2, res); }
        dssoti_free(&a00); dssoti_free(&a01); dssoti_free(&a10); dssoti_free(&a11);
        dssoti_free(&t1);  dssoti_free(&t2);
        oarrdss_free(&pa);
        return st;
    }
    if (n == 3){
        const coeff_t* d = oarrdss_data(a);
        double det0 = d[0] * (d[4] * d[8] - d[5] * d[7])
                    - d[3] * (d[1] * d[8] - d[2] * d[7])
                    + d[6] * (d[1] * d[5] - d[2] * d[4]);
        if (det0 == 0.0){
            info = dgol_small_info(d, 3);
            if (info > 0){ oarrdss_free(&pa); return info; }
        }
        st = dgol_det_bird(a, res);
        oarrdss_free(&pa);
        return st;
    }

    // n >= 4: LU + slogdet for det0, then det(A) = det0 * exp(sum_{j=1}^trc (-1)^(j-1)/j * tr(M^j)).
    {
        uint64_t nn = n * n;
        coeff_t* lu = (coeff_t*)malloc((size_t)nn * sizeof(coeff_t));
        int* ipiv = (int*)malloc((size_t)n * sizeof(int));
        double logabs = 0.0, sgn = 1.0, det0;
        dssotinum_t L = dssoti_init(), E = dssoti_init();

        if (lu == NULL || ipiv == NULL){
            free(lu); free(ipiv);
            oarrdss_free(&pa);
            return OTI_ERR_MEMORY;
        }
        memcpy(lu, oarrdss_data(a), (size_t)nn * sizeof(coeff_t));
        oti_dgetrf((int)n, (int)n, lu, (int)n, ipiv, &info);
        if (info > 0){
            free(lu); free(ipiv);
            oarrdss_free(&pa);
            return info;
        }
        if (info < 0){
            free(lu); free(ipiv);
            oarrdss_free(&pa);
            return OTI_ERR_ARGUMENT;
        }

        for (i = 0; i < n; i++){
            double uii = lu[i + i * n];
            if (ipiv[i] != (int)(i + 1)){ sgn = -sgn; }
            if (uii < 0.0){ sgn = -sgn; uii = -uii; }
            logabs += log(uii);
        }
        det0 = sgn * exp(logabs);

        {
            bases_t stk[128], *heap = NULL;
            const bases_t* pb = oarrdss_bases(a);
            if (k > 0 && pb == NULL && oarrdss_is_dense(a)){
                bases_t bu, *buf = stk;
                if (k > 128){
                    buf = (bases_t*)malloc((size_t)k * sizeof(bases_t));
                    if (buf == NULL){
                        free(ipiv); free(lu); oarrdss_free(&pa);
                        return OTI_ERR_MEMORY;
                    }
                    heap = buf;
                }
                for (bu = 0; bu < k; bu++){ buf[bu] = (bases_t)(bu + 1u); }
                pb = buf;
            }
            st = dssoti_create_empty_to(pb, k, trc, &L);
            free(heap);
        }
        if (st == OTI_OK && k > 0 && act > 0){
            coeff_t* M  = (coeff_t*)malloc((size_t)act * (size_t)nn * sizeof(coeff_t));
            coeff_t* P  = (coeff_t*)malloc((size_t)trc * (size_t)nn * sizeof(coeff_t));
            coeff_t* P2 = (coeff_t*)malloc((size_t)trc * (size_t)nn * sizeof(coeff_t));
            if (M == NULL || P == NULL || P2 == NULL){
                st = OTI_ERR_MEMORY;
            } else {
                for (u = 0; u < k && st == OTI_OK; u++){
                    // M_q = A0^{-1} A_{u, q} for q = 1..act.
                    for (q = 1; q <= act; q++){
                        memcpy(M + (size_t)(q - 1u) * (size_t)nn,
                               oarrdss_data(a) + oarrdss_block_index(k, q, u) * nn,
                               (size_t)nn * sizeof(coeff_t));
                    }
                    if (oti_lapack_fits((uint64_t)act * n)){
                        oti_dgetrs('N', (int)n, (int)((uint64_t)act * n), lu, (int)n, ipiv, M, (int)n, &info);
                    } else {
                        for (q = 1; q <= act; q++){
                            oti_dgetrs('N', (int)n, (int)n, lu, (int)n, ipiv,
                                       M + (size_t)(q - 1u) * (size_t)nn, (int)n, &info);
                            if (info != 0){ break; }
                        }
                    }
                    if (info != 0){ st = (info < 0) ? OTI_ERR_ARGUMENT : info; break; }

                    // P^(1) = M (orders 1..act; orders act+1..trc are 0).
                    memset(P, 0, (size_t)trc * (size_t)nn * sizeof(coeff_t));
                    memcpy(P, M, (size_t)act * (size_t)nn * sizeof(coeff_t));

                    for (j = 1; j <= trc; j++){
                        double c_j = ((j & 1u) ? 1.0 : -1.0) / (double)j;
                        // Accumulate c_j * tr(P^(j)_p) into L_{u, p} for p = j..trc.
                        for (p = (ord_t)j; p <= trc; p++){
                            double tr = 0.0;
                            const coeff_t* Pp = P + (size_t)(p - 1u) * (size_t)nn;
                            for (i = 0; i < n; i++){ tr += Pp[i + i * n]; }
                            L.p_im[dssoti_im_index(k, p, u)] += c_j * tr;
                        }
                        if (j == trc){ break; }
                        // P^(j+1) = P^(j) * M, truncated to order trc.
                        memset(P2, 0, (size_t)trc * (size_t)nn * sizeof(coeff_t));
                        for (p = (ord_t)j; p <= trc; p++){
                            ord_t qhi = (ord_t)(trc - p);
                            if (act < qhi){ qhi = act; }
                            for (q = 1; q <= qhi; q++){
                                oti_dgemm('N', 'N', (int)n, (int)n, (int)n, 1.0,
                                          P + (size_t)(p - 1u) * (size_t)nn, (int)n,
                                          M + (size_t)(q - 1u) * (size_t)nn, (int)n,
                                          1.0, P2 + (size_t)(p + q - 1u) * (size_t)nn, (int)n);
                            }
                        }
                        { coeff_t* sw = P; P = P2; P2 = sw; }
                    }
                }
                L.act_order = trc;
            }
            free(P2); free(P); free(M);
        }

        if (st == OTI_OK){
            st = dssoti_exp_to(&L, &E);
            if (st == OTI_OK){
                st = dssoti_mul_or_to(&E, det0, res);
            }
        }
        dssoti_free(&E);
        dssoti_free(&L);
        free(ipiv);
        free(lu);
    }

    oarrdss_free(&pa);
    return st;
}

int oarrdss_det_to(const oarrdss_t* A, dssotinum_t* res){
    return oarrdss_det_ex_to(A, OARR_DET_ERROR, res);
}

typedef struct {
    const oarrdss_t* A;
    oarrdss_t*       res;
    int32_t          bdim;
    int32_t          singular;
    int64_t          bshape[DGOB_MAX_SDIM];
    int64_t          a_bstr[DGOB_MAX_SDIM];
    int64_t          r_bstr[DGOB_MAX_SDIM];
    uint64_t         n;
    int*             statuses;
} dgol_detnd_arg_t;

static int dgol_detnd_chunk(void* varg, int64_t idx, int32_t worker){
    dgol_detnd_arg_t* g = (dgol_detnd_arg_t*)varg;
    int64_t rem = idx, aoff = 0, roff = 0;
    int32_t d;
    oarrdss_t va;
    dssotinum_t val = dssoti_init();
    int st;
    (void)worker;

    for (d = g->bdim - 1; d >= 0; d--){
        int64_t coord = rem % g->bshape[d];
        rem /= g->bshape[d];
        aoff += coord * g->a_bstr[d];
        roff += coord * g->r_bstr[d];
    }

    oarrdss_init_empty(&va);
    va.blocks.ndim = 3; va.blocks.dtype = OTI_F64; va.blocks.buf = g->A->blocks.buf;
    va.blocks.data = oarrdss_data(g->A) + aoff;
    va.blocks.shape[0] = g->A->blocks.shape[0]; va.blocks.strides[0] = g->A->blocks.strides[0];
    va.blocks.shape[1] = (int64_t)g->n; va.blocks.strides[1] = g->A->blocks.strides[g->A->blocks.ndim - 2];
    va.blocks.shape[2] = (int64_t)g->n; va.blocks.strides[2] = g->A->blocks.strides[g->A->blocks.ndim - 1];
    va.meta = g->A->meta; va.cap = g->A->cap; va.flags = OARR_VIEW;
    nd_update_flags(&va.blocks);

    st = oarrdss_det_ex_to(&va, g->singular, &val);
    if (st == OTI_OK){
        st = dgob_put_elem(g->res, roff, &val);
    }
    dssoti_free(&val);
    g->statuses[idx] = st;
    return OTI_OK;
}

int oarrdss_det_nd_to(const oarrdss_t* A, int32_t singular, oarrdss_t* res){
    int32_t na, bdim, d;
    int64_t nbatch = 1, i;
    dgob_shape_t Sr;
    oarrdss_t local;
    dgol_detnd_arg_t arg;
    uint64_t n;
    int st;

    if (A == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    na = oarrdss_ndim(A);
    if (na < 2){
        return OTI_ERR_SIZE;
    }
    n = (uint64_t)A->blocks.shape[na];
    if ((uint64_t)A->blocks.shape[na - 1] != n){
        return OTI_ERR_SIZE;
    }
    bdim = na - 2;
    Sr.sdim = bdim;
    Sr.layout = ND_LAYOUT_F;
    for (d = 0; d < bdim; d++){
        Sr.ext[d] = (uint64_t)A->blocks.shape[1 + d];
        if (Sr.ext[d] == 0){ nbatch = 0; }
        else if (nbatch > 0){ nbatch *= (int64_t)Sr.ext[d]; }
    }

    oarrdss_init_empty(&local);
    st = dgob_result_shape_kind(&local, dgob_kind_of(A), oarrdss_bases(A), oarrdss_nbases(A),
                                &Sr, oarrdss_trc_order(A), NULL);
    if (st == OTI_OK && nbatch > 0){
        memset(oarrdss_data(&local), 0,
               (size_t)local.blocks.shape[0] * (size_t)nbatch * sizeof(coeff_t));
        arg.statuses = (int*)calloc((size_t)nbatch, sizeof(int));
        if (arg.statuses == NULL){
            st = OTI_ERR_MEMORY;
        } else {
            arg.A = A; arg.res = &local; arg.bdim = bdim; arg.singular = singular;
            for (d = 0; d < bdim; d++){
                arg.bshape[d] = A->blocks.shape[1 + d];
                arg.a_bstr[d] = A->blocks.strides[1 + d];
                arg.r_bstr[d] = local.blocks.strides[1 + d];
            }
            arg.n = n;
            oti_parallel_for_blas(NULL, nbatch, dgol_detnd_chunk, &arg);
            for (i = 0; i < nbatch; i++){
                if (arg.statuses[i] != OTI_OK){
                    st = arg.statuses[i];
                    break;
                }
            }
            free(arg.statuses);
        }
    }
    oarrdss_set_act_order(&local, (oarrdss_act_order(A) > 0) ? oarrdss_trc_order(A) : 0);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}
