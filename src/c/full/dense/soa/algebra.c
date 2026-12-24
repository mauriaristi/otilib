// Dense SoA arrays: elementwise algebra, functions, matrix products and transpose
// (include/oti/dense/soa/algebra.h). Template: src/c/semisparse/soa/algebra.c. Uses the statics of
// soa/base.c (dnob_nreals, dnob_result_shape) and soa/kernels.c (dnok_mul_acc, dnok_mul_acc_all,
// dnok_matmul_acc, dnok_matmul_fits), included just before this file.
//
// Operands are never expanded: a smaller-nact or lower-order operand is a prefix of the result
// layout and is read in place at its own block offsets. The result goes straight into `res`; when
// `res` aliases an operand whose layout differs from the result's (or for products, which read their
// operands while accumulating), the result is built in a call-local buffer that then replaces the
// buffer of `res`. Nothing coefficient-sized outlives a call. Unity-included from src/c/dense.c:
// static helpers carry the dnoa_ prefix.



// *******************************************************************************************************
// Overlap check between `res` and `x` (contracts 3.2): ND_SHARE_NONE, ND_SHARE_EXACT, or ND_SHARE_MAYBE.
static inline int dnoa_aliases(const oarr_t* res, const oarr_t* x){

    return dnob_may_alias(res, x) != ND_SHARE_NONE;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when `x` is laid out over exactly (k, trc), so its blocks sit where the result's do.
static inline int dnoa_layout_is(const oarr_t* x, bases_t k, ord_t trc){

    return oarr_nact(x) == k && oarr_trc_order(x) == trc;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline ord_t dnoa_max_ord(ord_t a, ord_t b){

    return (a > b) ? a : b;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline bases_t dnoa_max_bases(bases_t a, bases_t b){

    return (a > b) ? a : b;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// act_order bound of a product: min(a + b, trc).
static inline ord_t dnoa_prod_act(ord_t a, ord_t b, ord_t trc){

    unsigned s = (unsigned)a + b;

    return (s < trc) ? (ord_t)s : trc;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// act_order of a division (as every function): trc, or 0 for a real result.
static inline void dnoa_set_act_function(oarr_t* res){

    oarr_set_act_order(res, (oarr_nact(res) == 0) ? 0 : oarr_trc_order(res));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Destination of a result over (nact, trc) of element shape S: `res` itself, or a call-local array that
// replaces `res` at the end (dnoa_out_end()).
typedef struct {
    coeff_t*    p_r; ///< Where the result is written.
    oarr_t      own; ///< Call-local array (the result, when `res` aliases an operand), else empty.
    int       local; ///< Nonzero when the result is built in `own`.
    size_t        n; ///< Reals of the destination layout (res_k, res_trc).
    bases_t    nact; ///< Result nact.
    ord_t       trc; ///< Result truncation order.
    bases_t   res_k; ///< Actual nact of the buffer being written (>= nact on reserved `res`).
    ord_t   res_trc; ///< Actual trc_order of the buffer being written (>= trc on reserved `res`).
} dnoa_out_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Prepares the destination. With `local` set the result is built in a new array and `res` is not
// touched until dnoa_out_end(); otherwise `res` is shaped via dnob_out_shape_s() (preserving its
// buffer, capacity and reservation when it already fits). On a failure `res` is unchanged and nothing
// is allocated.
static int dnoa_out_begin_s(dnoa_out_t* out, oarr_t* res, int local, bases_t nact, ord_t trc,
                            const dnob_shape_t* S){

    uint64_t size;
    int status;

    // `own` is initialized only on the local path (dnoa_out_end() / dnoa_out_abort() read it only
    // there), and the size pass runs once: in dnob_out_shape_s() on the direct path.
    out->local   = 0;
    out->nact    = nact;
    out->trc     = trc;
    out->res_k   = nact;
    out->res_trc = trc;

    if (local){

        if (dnob_shape_size_s(S, &size) != DN_OK || dnob_nreals(nact, trc, size, &out->n) != DN_OK){
            return DN_ERR_MEMORY;
        }

    }

    if (local && out->n > 0){

        // The call-local result replaces the buffer of `res` at the end: never that of a view, nor one
        // shared with views or exports (contracts 7.2, 7.3).
        if (!dnob_can_replace(res)){
            return OTI_ERR_BUSY;
        }

        oarr_init_empty(&out->own);
        status = dnob_result_shape_s(&out->own, nact, S, trc, NULL);

        if (status != DN_OK){
            return status;
        }

        out->local = 1;
        out->p_r   = oarr_data(&out->own);

        return DN_OK;

    }

    status   = dnob_out_shape_s(res, nact, S, trc, &out->res_k, &out->res_trc, &out->n);
    out->p_r = oarr_data(res);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnoa_out_begin_s() for the element shape of `like` in the given layout.
static int dnoa_out_begin_l(dnoa_out_t* out, oarr_t* res, int local, bases_t nact, ord_t trc,
                            const oarr_t* like, int32_t layout){

    dnob_shape_t S = dnob_shape_f(like);

    S.layout = layout;

    return dnoa_out_begin_s(out, res, local, nact, trc, &S);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnoa_out_begin_s() for the matrix shape nrows x ncols in the given layout.
static int dnoa_out_begin2_l(dnoa_out_t* out, oarr_t* res, int local, bases_t nact, ord_t trc,
                             uint64_t nrows, uint64_t ncols, int32_t layout){

    dnob_shape_t S = dnob_shape2(nrows, ncols);

    S.layout = layout;

    return dnoa_out_begin_s(out, res, local, nact, trc, &S);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Finishes a result: stores a call-local array into `res` (in place via oarr_assign_to() when `res`
// keeps the same shape, compact layout and a fitting reservation; else moved) and sets act_order.
static void dnoa_out_end(dnoa_out_t* out, oarr_t* res, ord_t act){

    ord_t eff = (act < out->trc) ? act : out->trc;

    if (out->local){

        oarr_set_act_order(&out->own, eff);

        if (oarr_owns(res) && dnob_same_shape(&out->own, res)
            && oarr_nact(res) >= out->nact && oarr_trc_order(res) >= out->trc
            && dnob_block_layout_ok(res, dnob_shape_of(&out->own).layout)
            && oarr_assign_to(&out->own, res) == DN_OK){

            oarr_free(&out->own);
            out->local = 0;

            return;

        }

        dnob_move(&out->own, res);
        out->local = 0;

    }

    oarr_set_act_order(res, eff);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Releases the destination after a failure (res keeps whatever valid state it had).
static void dnoa_out_abort(dnoa_out_t* out){

    if (out->local){
        oarr_free(&out->own);
    }

    out->local = 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Zeroes the orders above out->trc of a reserved destination of `m` elements (compact layout).
static void dnoa_zero_above(const dnoa_out_t* out, uint64_t m){

    size_t used = (size_t)(dnob_nblocks(out->res_k, out->trc) * m);

    if (out->n > used){
        memset(out->p_r + used, 0, (out->n - used) * sizeof(coeff_t));
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Number of order-p blocks an operand over (k, trc, act) contributes (orders above act are zero).
static inline ndir_t dnoa_nblk(bases_t k, ord_t trc, ord_t act, ord_t p){

    if (p > trc || p > act){
        return (p == 0) ? 1 : 0;
    }

    return sshelp_ndir_order(k, p);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// R = sa * a + sb * b over the result layout (k, trc), for a run of n elements: each operand is given
// by its array (layout, act) and a pointer to the run's first element in block 0 with its block stride
// (pa / ba, pb / bb, R / br). Per order, the first blocks get both operands, then only the larger one,
// then zeros. Safe when R is the buffer of an operand laid out over (k, trc) (each value only reads the
// same position of that operand).
static void dnoa_axpby_run(coeff_t sa, const oarr_t* a, const coeff_t* pa, int64_t ba, coeff_t sb,
                           const oarr_t* b, const coeff_t* pb, int64_t bb, bases_t k, ord_t trc,
                           coeff_t* R, int64_t br, uint64_t n){

    ord_t p;

    for (p = 0; p <= trc; p++){

        ndir_t Nr = (p == 0) ? 1 : sshelp_ndir_order(k, p);
        ndir_t Na = dnoa_nblk(oarr_nact(a), oarr_trc_order(a), oarr_act_order(a), p);
        ndir_t Nb = dnoa_nblk(oarr_nact(b), oarr_trc_order(b), oarr_act_order(b), p);
        ndir_t Nn = (Na < Nb) ? Na : Nb, Nx = (Na > Nb) ? Na : Nb, i;
        int64_t r0 = (int64_t)oarr_block_index(k, p, 0);
        int64_t a0 = (Na > 0) ? (int64_t)oarr_block_index(oarr_nact(a), p, 0) : 0;
        int64_t b0 = (Nb > 0) ? (int64_t)oarr_block_index(oarr_nact(b), p, 0) : 0;
        uint64_t x;

        for (i = 0; i < Nr; i++){

            coeff_t* Ri = R + (r0 + (int64_t)i) * br;
            const coeff_t* Ai = (i < Na) ? pa + (a0 + (int64_t)i) * ba : NULL;
            const coeff_t* Bi = (i < Nb) ? pb + (b0 + (int64_t)i) * bb : NULL;

            if (i < Nn){

                for (x = 0; x < n; x++){
                    Ri[x] = sa * Ai[x] + sb * Bi[x];
                }

            } else if (i < Nx && i < Na){

                for (x = 0; x < n; x++){
                    Ri[x] = sa * Ai[x];
                }

            } else if (i < Nx){

                for (x = 0; x < n; x++){
                    Ri[x] = sb * Bi[x];
                }

            } else {

                for (x = 0; x < n; x++){
                    Ri[x] = 0.0;
                }

            }

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnoa_axpby_run() over all elements of canonical operands of one shape (the 1.x kernel).
static void dnoa_axpby_kernel(coeff_t sa, const oarr_t* a, coeff_t sb, const oarr_t* b, bases_t k,
                              ord_t trc, coeff_t* R){

    int64_t m = (int64_t)oarr_size(a);

    dnoa_axpby_run(sa, a, oarr_data(a), m, sb, b, oarr_data(b), m, k, trc, R, m, (uint64_t)m);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = sa * a + sb * b (sums and subtractions of same-shape compact arrays sharing `layout`).
static int dnoa_axpby_to(coeff_t sa, const oarr_t* a, coeff_t sb, const oarr_t* b, int32_t layout,
                         oarr_t* res){

    bases_t k = dnoa_max_bases(oarr_nact(a), oarr_nact(b));
    ord_t trc = dnoa_max_ord(oarr_trc_order(a), oarr_trc_order(b));
    dnoa_out_t out;
    int local, status;

    if (!dnob_same_shape(a, b)){
        return DN_ERR_SIZE;
    }

    // In place is safe when every aliased operand already has the destination layout.
    local = (dnoa_aliases(res, a) && (!dnoa_layout_is(a, k, trc) || dnob_may_alias(res, a) != ND_SHARE_EXACT
                                      || !dnoa_layout_is(a, oarr_nact(res), oarr_trc_order(res))))
            || (dnoa_aliases(res, b) && (!dnoa_layout_is(b, k, trc) || dnob_may_alias(res, b) != ND_SHARE_EXACT
                                         || !dnoa_layout_is(b, oarr_nact(res), oarr_trc_order(res))));

    status = dnoa_out_begin_l(&out, res, local, k, trc, a, layout);

    if (status != DN_OK){
        return status;
    }

    if (out.n > 0){
        dnoa_axpby_kernel(sa, a, sb, b, out.res_k, out.res_trc, out.p_r);
    }

    dnoa_out_end(&out, res, dnoa_max_ord(oarr_act_order(a), oarr_act_order(b)));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Checks whether a direct compact fast path applies to `res` for inputs sharing compact layout `L`.
static inline int dnoa_fast_res_ok(const oarr_t* res, const oarr_t* like, int32_t L){

    dnob_shape_t S;

    if (dnob_check_kind(like) != DN_OK || dnob_check_kind(res) != DN_OK){
        return 0;
    }

    if (L == DNOB_LAYOUT_NONE || !dnob_res_direct(res)){
        return 0;
    }

    if (!oarr_owns(res)){
        return 1;
    }

    S = dnob_shape_f(like);

    return !dnob_shape_is(res, &S) || dnob_block_layout_ok(res, L);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------     STRIDED SOA DRIVER (nd_iter)     ---------------------------------
// -------------------------------------------------------------------------------------------------------
// One elementwise driver over nd_iter handles views (arbitrary/negative/zero strides), transposed
// views, mixed C/F layouts, broadcasting, 0-D arrays, opposite-layout destinations and guarded view
// destinations without packing operands. A call-local temporary is allocated only when `res` overlaps
// an operand in a way that contracts 3.4 forbids writing in place.

/// Target byte budget of the tile buffers used by the strided mul / feval callbacks.
#define DNOA_STRIDE_BUDGET ((size_t)65536)

/// Default tile length (elements) of the strided mul / feval callbacks.
#define DNOA_STRIDE_TILE ((int64_t)64)

// *******************************************************************************************************
// Temporary element-only ndarr_t descriptor of `a` (shape S, element strides strides[1..]).
static void dnoa_elem_desc(const oarr_t* a, int wr, ndarr_t* out){

    int32_t d, sdim = oarr_ndim(a);

    nd_init_empty(out);
    out->data  = a->blocks.data;
    out->dtype = OTI_F64;
    out->buf   = a->blocks.buf;
    out->ndim  = sdim;
    out->flags = wr ? (a->blocks.flags & ND_WRITEABLE) : 0;

    for (d = 0; d < sdim; d++){

        out->shape[d]   = a->blocks.shape[1 + d];
        out->strides[d] = a->blocks.strides[1 + d];

    }

    nd_update_flags(out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Prepares the destination of a strided elementwise op over broadcast element shape S and layout
// (k, trc): writes directly into `res` whenever allowed (preserving buffer, capacity, reservation,
// strides and guards), or into a call-local `tmp` when overlap requires a snapshot (contracts 3.4).
static int dnoa_strided_dest(oarr_t* res, int32_t nin, const oarr_t* const* ins, const dnob_shape_t* S,
                             bases_t k, ord_t trc, int is_axpby, oarr_t* tmp, oarr_t** p_dst,
                             int* p_use_tmp, bases_t* p_rk, ord_t* p_rtrc){

    int32_t i;
    int bad_overlap = 0, view, owns, sole;
    ndarr_t elem_r;
    int status;

    *p_use_tmp = 0;
    *p_dst     = res;
    *p_rk      = k;
    *p_rtrc    = trc;
    oarr_init_empty(tmp);

    if (res == NULL || dnob_check_kind(res) != DN_OK){
        return DN_ERR_ARGUMENT;
    }
    for (i = 0; i < nin; i++){
        if (dnob_check_kind(ins[i]) != DN_OK){
            return DN_ERR_ARGUMENT;
        }
    }

    if (!(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    view = dnob_is_view(res);
    owns = oarr_owns(res);
    sole = owns && dnob_can_replace(res);

    for (i = 0; i < nin && !bad_overlap; i++){

        int sh = dnob_may_alias(res, ins[i]);

        if (sh == ND_SHARE_NONE){
            continue;
        }

        if (is_axpby && sh == ND_SHARE_EXACT && (view || owns)
            && dnob_shape_is(res, S) && oarr_nact(res) >= k && oarr_trc_order(res) >= trc
            && dnoa_layout_is(ins[i], oarr_nact(res), oarr_trc_order(res))){
            continue;
        }

        bad_overlap = 1;

    }

    if (view || (owns && !sole)){

        if (!dnob_shape_is(res, S)){
            return DN_ERR_SIZE;
        }

        if (oarr_nact(res) < k || oarr_trc_order(res) < trc){
            return OTI_ERR_BUSY;
        }

        dnoa_elem_desc(res, 1, &elem_r);

        if (nd_internal_overlap(&elem_r)){
            return OTI_ERR_LAYOUT;
        }

        if (bad_overlap){

            status = dnob_result_shape_s(tmp, k, S, trc, NULL);

            if (status != DN_OK){
                return status;
            }

            *p_dst     = tmp;
            *p_use_tmp = 1;
            return DN_OK;

        }

        *p_rk   = oarr_nact(res);
        *p_rtrc = oarr_trc_order(res);
        return DN_OK;

    }

    if (owns && dnob_shape_is(res, S) && oarr_nact(res) >= k && oarr_trc_order(res) >= trc
        && !bad_overlap){

        dnoa_elem_desc(res, 1, &elem_r);

        if (nd_internal_overlap(&elem_r)){
            return OTI_ERR_LAYOUT;
        }

        *p_rk   = oarr_nact(res);
        *p_rtrc = oarr_trc_order(res);
        return DN_OK;

    }

    if (bad_overlap){

        status = dnob_result_shape_s(tmp, k, S, trc, NULL);

        if (status != DN_OK){
            return status;
        }

        *p_dst     = tmp;
        *p_use_tmp = 1;
        return DN_OK;

    }

    return dnob_result_shape_s(res, k, S, trc, NULL);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Finishes a strided elementwise op: assigns or moves `tmp` into `res` when staged, sets act_order.
static int dnoa_strided_end(int status, oarr_t* tmp, int use_tmp, oarr_t* res, ord_t act, ord_t trc){

    ord_t eff = (act < trc) ? act : trc;

    if (status != DN_OK){

        if (use_tmp){
            oarr_free(tmp);
        }

        return status;

    }

    if (use_tmp){

        oarr_set_act_order(tmp, eff);

        if (dnob_is_view(res) || (oarr_owns(res) && (!dnob_can_replace(res)
            || (dnob_same_shape(tmp, res) && oarr_nact(res) >= oarr_nact(tmp)
                && oarr_trc_order(res) >= oarr_trc_order(tmp)
                && dnob_compact_layout(res) != DNOB_LAYOUT_NONE)))){

            status = dnob_same_shape(tmp, res) ? oarr_assign_to(tmp, res) : DN_ERR_SIZE;
            oarr_free(tmp);

            return status;

        }

        dnob_move(tmp, res);
        return DN_OK;

    }

    oarr_set_act_order(res, eff);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Strided linear-combination job: R = sa * A + sb * B (or sa * A + shift, or sn * num + sa * A).
typedef struct {
    const oarr_t* a;
    const oarr_t* b;
    const otinum_t* num;
    coeff_t sa, sb, sn, shift;
    int64_t ba, bb, br;
    bases_t rk;
    ord_t rtrc;
    int kind; ///< 0: sa*a + sb*b, 1: sn*num + sa*a, 2: sa*a + shift.
} dnoa_slinear_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_slinear_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    const dnoa_slinear_t* j = (const dnoa_slinear_t*)arg;
    const coeff_t* pa = (const coeff_t*)ptrs[0];
    int64_t ea = bstrides[0] / (int64_t)sizeof(coeff_t);
    coeff_t* pr;
    int64_t er, eb = 0;
    const coeff_t* pb = NULL;
    ord_t p;

    if (j->kind == 0){

        pb = (const coeff_t*)ptrs[1];
        eb = bstrides[1] / (int64_t)sizeof(coeff_t);
        pr = (coeff_t*)ptrs[2];
        er = bstrides[2] / (int64_t)sizeof(coeff_t);

        if (ea == 1 && eb == 1 && er == 1){

            dnoa_axpby_run(j->sa, j->a, pa, j->ba, j->sb, j->b, pb, j->bb, j->rk, j->rtrc, pr,
                           j->br, (uint64_t)n);
            return OTI_OK;

        }

    } else {

        pr = (coeff_t*)ptrs[1];
        er = bstrides[1] / (int64_t)sizeof(coeff_t);

    }

    for (p = 0; p <= j->rtrc; p++){

        ndir_t Nr = (p == 0) ? 1 : sshelp_ndir_order(j->rk, p);
        ndir_t Na = dnoa_nblk(oarr_nact(j->a), oarr_trc_order(j->a), oarr_act_order(j->a), p);
        ndir_t Nb = (j->kind == 0) ? dnoa_nblk(oarr_nact(j->b), oarr_trc_order(j->b),
                                               oarr_act_order(j->b), p)
                  : (j->kind == 1) ? dnoa_nblk(j->num->nact, j->num->trc_order, j->num->act_order, p)
                                   : 0;
        int64_t r0 = (int64_t)oarr_block_index(j->rk, p, 0);
        int64_t a0 = (Na > 0) ? (int64_t)oarr_block_index(oarr_nact(j->a), p, 0) : 0;
        int64_t b0 = (j->kind == 0 && Nb > 0)
                     ? (int64_t)oarr_block_index(oarr_nact(j->b), p, 0) : 0;
        const coeff_t* cn = (j->kind == 1 && Nb > 0)
                            ? ((p == 0) ? &j->num->re
                                        : j->num->p_im + sshelp_order_offset(j->num->nact, p))
                            : NULL;
        ndir_t i;
        int64_t x;

        for (i = 0; i < Nr; i++){

            coeff_t* Ri = pr + (r0 + (int64_t)i) * j->br;
            const coeff_t* Ai = (i < Na) ? pa + (a0 + (int64_t)i) * j->ba : NULL;

            if (j->kind == 0){

                const coeff_t* Bi = (i < Nb) ? pb + (b0 + (int64_t)i) * j->bb : NULL;

                if (Ai != NULL && Bi != NULL){

                    for (x = 0; x < n; x++){
                        Ri[x * er] = j->sa * Ai[x * ea] + j->sb * Bi[x * eb];
                    }

                } else if (Ai != NULL){

                    for (x = 0; x < n; x++){
                        Ri[x * er] = j->sa * Ai[x * ea];
                    }

                } else if (Bi != NULL){

                    for (x = 0; x < n; x++){
                        Ri[x * er] = j->sb * Bi[x * eb];
                    }

                } else {

                    for (x = 0; x < n; x++){
                        Ri[x * er] = 0.0;
                    }

                }

            } else if (j->kind == 1){

                coeff_t c = (i < Nb) ? j->sn * cn[i] : 0.0;

                if (Ai != NULL){

                    for (x = 0; x < n; x++){
                        Ri[x * er] = c + j->sa * Ai[x * ea];
                    }

                } else {

                    for (x = 0; x < n; x++){
                        Ri[x * er] = c;
                    }

                }

            } else {

                coeff_t c = (p == 0) ? j->shift : 0.0;

                if (Ai != NULL){

                    for (x = 0; x < n; x++){
                        Ri[x * er] = j->sa * Ai[x * ea] + c;
                    }

                } else {

                    for (x = 0; x < n; x++){
                        Ri[x * er] = c;
                    }

                }

            }

        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_strided_axpby(coeff_t sa, const oarr_t* a, coeff_t sb, const oarr_t* b, oarr_t* res){

    const oarr_t* ins[2];
    dnob_shape_t S;
    bases_t k = dnoa_max_bases(oarr_nact(a), oarr_nact(b)), rk;
    ord_t trc = dnoa_max_ord(oarr_trc_order(a), oarr_trc_order(b)), rtrc;
    oarr_t tmp, *dst;
    ndarr_t ops[3];
    const ndarr_t* opp[3];
    int32_t fl[3] = {ND_ITER_IN, ND_ITER_IN, ND_ITER_OUT};
    nd_iter_t it;
    dnoa_slinear_t j;
    int use_tmp, status;

    ins[0] = a;
    ins[1] = b;

    if (dnob_bcast_shape(2, ins, &S) != DN_OK){
        return DN_ERR_SIZE;
    }

    status = dnoa_strided_dest(res, 2, ins, &S, k, trc, 1, &tmp, &dst, &use_tmp, &rk, &rtrc);

    if (status != DN_OK){
        return status;
    }

    if (oarr_size(dst) == 0){
        return dnoa_strided_end(DN_OK, &tmp, use_tmp, res,
                                dnoa_max_ord(oarr_act_order(a), oarr_act_order(b)), trc);
    }

    dnoa_elem_desc(a, 0, &ops[0]);
    dnoa_elem_desc(b, 0, &ops[1]);
    dnoa_elem_desc(dst, 1, &ops[2]);
    opp[0] = &ops[0]; opp[1] = &ops[1]; opp[2] = &ops[2];

    status = nd_iter_init(&it, 3, opp, fl, ND_ITER_ORDER_K);

    if (status == OTI_OK && it.size > 0){

        j.a = a; j.b = b; j.num = NULL;
        j.sa = sa; j.sb = sb; j.sn = 0.0; j.shift = 0.0;
        j.ba = oarr_bstride(a); j.bb = oarr_bstride(b); j.br = oarr_bstride(dst);
        j.rk = rk; j.rtrc = rtrc; j.kind = 0;

        status = nd_iter_run(&it, 0, it.size, dnoa_slinear_cb, &j);

    }

    return dnoa_strided_end(status, &tmp, use_tmp, res,
                            dnoa_max_ord(oarr_act_order(a), oarr_act_order(b)), trc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_strided_axpby_oO(coeff_t sn, const otinum_t* num, coeff_t sa, const oarr_t* a,
                                 oarr_t* res){

    const oarr_t* ins[1];
    dnob_shape_t S = dnob_shape_f(a);
    bases_t k = dnoa_max_bases(num->nact, oarr_nact(a)), rk;
    ord_t trc = dnoa_max_ord(num->trc_order, oarr_trc_order(a)), rtrc;
    oarr_t tmp, *dst;
    ndarr_t ops[2];
    const ndarr_t* opp[2];
    int32_t fl[2] = {ND_ITER_IN, ND_ITER_OUT};
    nd_iter_t it;
    dnoa_slinear_t j;
    int use_tmp, status;

    ins[0] = a;
    status = dnoa_strided_dest(res, 1, ins, &S, k, trc, 1, &tmp, &dst, &use_tmp, &rk, &rtrc);

    if (status != DN_OK){
        return status;
    }

    if (oarr_size(dst) == 0){
        return dnoa_strided_end(DN_OK, &tmp, use_tmp, res,
                                dnoa_max_ord(num->act_order, oarr_act_order(a)), trc);
    }

    dnoa_elem_desc(a, 0, &ops[0]);
    dnoa_elem_desc(dst, 1, &ops[1]);
    opp[0] = &ops[0]; opp[1] = &ops[1];

    status = nd_iter_init(&it, 2, opp, fl, ND_ITER_ORDER_K);

    if (status == OTI_OK && it.size > 0){

        j.a = a; j.b = NULL; j.num = num;
        j.sa = sa; j.sb = 0.0; j.sn = sn; j.shift = 0.0;
        j.ba = oarr_bstride(a); j.bb = 0; j.br = oarr_bstride(dst);
        j.rk = rk; j.rtrc = rtrc; j.kind = 1;

        status = nd_iter_run(&it, 0, it.size, dnoa_slinear_cb, &j);

    }

    return dnoa_strided_end(status, &tmp, use_tmp, res,
                            dnoa_max_ord(num->act_order, oarr_act_order(a)), trc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_strided_affine(coeff_t scale, const oarr_t* a, coeff_t shift, oarr_t* res){

    const oarr_t* ins[1];
    dnob_shape_t S = dnob_shape_f(a);
    bases_t k = oarr_nact(a), rk;
    ord_t trc = oarr_trc_order(a), rtrc;
    oarr_t tmp, *dst;
    ndarr_t ops[2];
    const ndarr_t* opp[2];
    int32_t fl[2] = {ND_ITER_IN, ND_ITER_OUT};
    nd_iter_t it;
    dnoa_slinear_t j;
    int use_tmp, status;

    ins[0] = a;
    status = dnoa_strided_dest(res, 1, ins, &S, k, trc, 1, &tmp, &dst, &use_tmp, &rk, &rtrc);

    if (status != DN_OK){
        return status;
    }

    if (oarr_size(dst) == 0){
        return dnoa_strided_end(DN_OK, &tmp, use_tmp, res, oarr_act_order(a), trc);
    }

    dnoa_elem_desc(a, 0, &ops[0]);
    dnoa_elem_desc(dst, 1, &ops[1]);
    opp[0] = &ops[0]; opp[1] = &ops[1];

    status = nd_iter_init(&it, 2, opp, fl, ND_ITER_ORDER_K);

    if (status == OTI_OK && it.size > 0){

        j.a = a; j.b = NULL; j.num = NULL;
        j.sa = scale; j.sb = 0.0; j.sn = 0.0; j.shift = shift;
        j.ba = oarr_bstride(a); j.bb = 0; j.br = oarr_bstride(dst);
        j.rk = rk; j.rtrc = rtrc; j.kind = 2;

        status = nd_iter_run(&it, 0, it.size, dnoa_slinear_cb, &j);

    }

    return dnoa_strided_end(status, &tmp, use_tmp, res, oarr_act_order(a), trc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Gathers `t` elements of orders 0..top from strided block pointer `src` (block stride sb, elem
// stride es) into contiguous `dst` (block stride t).
static void dnoa_gather_tile(const coeff_t* src, int64_t sb, int64_t es, uint64_t nb, int64_t t,
                             coeff_t* dst){

    uint64_t b;
    int64_t e;

    for (b = 0; b < nb; b++){

        const coeff_t* sbk = src + (int64_t)b * sb;
        coeff_t* dbk = dst + (int64_t)b * t;

        if (es == 1){

            memcpy(dbk, sbk, (size_t)t * sizeof(coeff_t));

        } else {

            for (e = 0; e < t; e++){
                dbk[e] = sbk[e * es];
            }

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Scatters `t` elements of a contiguous (k, trc) tile `src` (block stride t) into strided `dst` over
// (rk, rtrc) (block stride sr, elem stride es), zeroing any extra directions and orders of `dst`.
static void dnoa_scatter_tile(const coeff_t* src, bases_t k, ord_t trc, int64_t t, coeff_t* dst,
                              int64_t sr, int64_t es, bases_t rk, ord_t rtrc){

    ord_t p;
    int64_t e;

    for (p = 0; p <= rtrc; p++){

        ndir_t Nr = (p == 0) ? 1 : sshelp_ndir_order(rk, p);
        ndir_t Ns = (p > trc) ? 0 : ((p == 0) ? 1 : sshelp_ndir_order(k, p));
        int64_t r0 = (int64_t)oarr_block_index(rk, p, 0);
        int64_t s0 = (Ns > 0) ? (int64_t)oarr_block_index(k, p, 0) : 0;
        ndir_t i;

        for (i = 0; i < Ns; i++){

            const coeff_t* sbk = src + (s0 + (int64_t)i) * t;
            coeff_t* dbk = dst + (r0 + (int64_t)i) * sr;

            if (es == 1){

                memcpy(dbk, sbk, (size_t)t * sizeof(coeff_t));

            } else {

                for (e = 0; e < t; e++){
                    dbk[e * es] = sbk[e];
                }

            }

        }

        for (i = Ns; i < Nr; i++){

            coeff_t* dbk = dst + (r0 + (int64_t)i) * sr;

            if (es == 1){

                memset(dbk, 0, (size_t)t * sizeof(coeff_t));

            } else {

                for (e = 0; e < t; e++){
                    dbk[e * es] = 0.0;
                }

            }

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Whole-array nonzero block scan over an nd_iter run (preserves 0 * inf block-skip semantics).
typedef struct {
    int64_t sb;
    uint64_t nb;
    uint8_t* nz;
} dnoa_nzscan_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_nzscan_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    const dnoa_nzscan_t* s = (const dnoa_nzscan_t*)arg;
    const coeff_t* pa = (const coeff_t*)ptrs[0];
    int64_t ea = bstrides[0] / (int64_t)sizeof(coeff_t);
    uint64_t b;
    int64_t e;

    for (b = 0; b < s->nb; b++){

        if (s->nz[b]){
            continue;
        }

        const coeff_t* blk = pa + (int64_t)b * s->sb;

        for (e = 0; e < n; e++){

            if (blk[e * ea] != 0.0){

                s->nz[b] = 1;
                break;

            }

        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Flags the blocks 0..nb-1 of `x` holding any nonzero, in `stack` (DNOK_NZ_STACK flags) or in a new
// table the caller frees; NULL when that cannot be allocated (each tile then tests its own run).
static uint8_t* dnoa_nzscan(const oarr_t* x, uint64_t nb, uint8_t* stack){

    uint8_t* nz = stack;
    int32_t fl[1] = {ND_ITER_IN};
    const ndarr_t* op[1];
    ndarr_t d;
    nd_iter_t it;
    dnoa_nzscan_t sc;

    if (nb <= DNOK_NZ_STACK){
        memset(nz, 0, (size_t)nb);
    } else {
        nz = (uint8_t*)calloc((size_t)nb, 1);
    }

    if (nz == NULL){
        return NULL;
    }

    dnoa_elem_desc(x, 0, &d);
    op[0] = &d;

    if (nd_iter_init(&it, 1, op, fl, ND_ITER_ORDER_K) == OTI_OK && it.size > 0){

        sc.sb = oarr_bstride(x);
        sc.nb = nb;
        sc.nz = nz;
        (void)nd_iter_run(&it, 0, it.size, dnoa_nzscan_cb, &sc);

    }

    return nz;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Strided product or quotient job (mul/div_OO and mul/div_oO): tiled calls to dnok_mul_acc() or
// oti_soa_div() over nd_iter. `nz` flags the nonzero blocks of A (product), or as in oti_soa_div().
typedef struct {
    const coeff_t* scalar_c;
    const uint8_t* nz;
    coeff_t* ta;
    coeff_t* tb;
    coeff_t* tr;
    uint64_t nba, nbb, nbr;
    int64_t ba, bb, br, tile;
    bases_t ka, kb, k, rk;
    ord_t atop, btop, trc, rtrc;
    int a_bcast, div;
    dhelpl_t dhl;
} dnoa_smul_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// One gathered tile of `t` elements: j->tr = A * B or A / B.
static void dnoa_smul_tile(const dnoa_smul_t* j, int64_t t){

    const coeff_t* A = j->a_bcast ? j->scalar_c : j->ta;
    int64_t sa = j->a_bcast ? 1 : t;

    if (j->div){

        oti_basis_map_t ma = {OTI_META_DENSE, j->ka, j->atop, NULL};
        oti_basis_map_t mb = {OTI_META_DENSE, j->kb, j->btop, NULL};

        oti_soa_div(A, sa, &ma, j->a_bcast, j->atop, j->tb, t, &mb, j->btop, j->tr, t, j->k, j->trc, t,
                    j->nz, j->dhl);

        return;

    }

    memset(j->tr, 0, (size_t)j->nbr * (size_t)t * sizeof(coeff_t));
    dnok_mul_acc(A, sa, j->ka, j->a_bcast, 0, j->atop, j->tb, t, j->kb, 0, j->btop, j->tr, t, j->k,
                 j->trc, t, j->nz, j->dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_smul_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    dnoa_smul_t* j = (dnoa_smul_t*)arg;
    int64_t off, t;

    if (j->a_bcast){

        const coeff_t* pb = (const coeff_t*)ptrs[0];
        int64_t eb = bstrides[0] / (int64_t)sizeof(coeff_t);
        coeff_t* pr = (coeff_t*)ptrs[1];
        int64_t er = bstrides[1] / (int64_t)sizeof(coeff_t);

        for (off = 0; off < n; off += j->tile){

            t = (n - off < j->tile) ? (n - off) : j->tile;
            dnoa_gather_tile(pb + off * eb, j->bb, eb, j->nbb, t, j->tb);
            dnoa_smul_tile(j, t);
            dnoa_scatter_tile(j->tr, j->k, j->trc, t, pr + off * er, j->br, er, j->rk, j->rtrc);

        }

    } else {

        const coeff_t* pa = (const coeff_t*)ptrs[0];
        int64_t ea = bstrides[0] / (int64_t)sizeof(coeff_t);
        const coeff_t* pb = (const coeff_t*)ptrs[1];
        int64_t eb = bstrides[1] / (int64_t)sizeof(coeff_t);
        coeff_t* pr = (coeff_t*)ptrs[2];
        int64_t er = bstrides[2] / (int64_t)sizeof(coeff_t);

        for (off = 0; off < n; off += j->tile){

            t = (n - off < j->tile) ? (n - off) : j->tile;
            dnoa_gather_tile(pa + off * ea, j->ba, ea, j->nba, t, j->ta);
            dnoa_gather_tile(pb + off * eb, j->bb, eb, j->nbb, t, j->tb);
            dnoa_smul_tile(j, t);
            dnoa_scatter_tile(j->tr, j->k, j->trc, t, pr + off * er, j->br, er, j->rk, j->rtrc);

        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int64_t dnoa_pick_tile(uint64_t nblocks_total, int64_t nelems){

    int64_t cap = (nblocks_total > 0) ? (int64_t)(DNOA_STRIDE_BUDGET / (nblocks_total * sizeof(coeff_t)))
                                      : DNOA_STRIDE_TILE;
    int64_t t = DNOA_STRIDE_TILE;

    if (cap < 1){
        cap = 1;
    }

    if (t > cap){
        t = cap;
    }

    if (nelems > 0 && t > nelems){
        t = nelems;
    }

    return (t >= 1) ? t : 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = a * b, or a / b when `div` is nonzero, with broadcasting and any strides.
static int dnoa_strided_mul_OO(const oarr_t* a, const oarr_t* b, int div, oarr_t* res, dhelpl_t dhl){

    const oarr_t* ins[2];
    dnob_shape_t S;
    bases_t ka = oarr_nact(a), kb = oarr_nact(b), k = dnoa_max_bases(ka, kb), rk;
    ord_t trc = dnoa_max_ord(oarr_trc_order(a), oarr_trc_order(b)), rtrc;
    ord_t atop = (oarr_act_order(a) < trc) ? oarr_act_order(a) : trc;
    ord_t btop = (oarr_act_order(b) < trc) ? oarr_act_order(b) : trc;
    oarr_t tmp, *dst;
    ndarr_t ops[3];
    const ndarr_t* opp[3];
    int32_t fl[3] = {ND_ITER_IN, ND_ITER_IN, ND_ITER_OUT};
    nd_iter_t it;
    uint8_t nz_stack[DNOK_NZ_STACK], *nz = NULL;
    coeff_t* buf = NULL;
    dnoa_smul_t j;
    uint64_t nba = dnob_nblocks(ka, atop), nbb = dnob_nblocks(kb, btop), nbr = dnob_nblocks(k, trc);
    ord_t act = div ? ((k == 0) ? 0 : trc) : dnoa_prod_act(atop, btop, trc);
    int use_tmp, status;

    ins[0] = a;
    ins[1] = b;

    if (dnob_bcast_shape(2, ins, &S) != DN_OK){
        return DN_ERR_SIZE;
    }

    status = dnoa_strided_dest(res, 2, ins, &S, k, trc, 0, &tmp, &dst, &use_tmp, &rk, &rtrc);

    if (status != DN_OK){
        return status;
    }

    if (oarr_size(dst) == 0){
        return dnoa_strided_end(DN_OK, &tmp, use_tmp, res, act, trc);
    }

    dnoa_elem_desc(a, 0, &ops[0]);
    dnoa_elem_desc(b, 0, &ops[1]);
    dnoa_elem_desc(dst, 1, &ops[2]);
    opp[0] = &ops[0]; opp[1] = &ops[1]; opp[2] = &ops[2];

    status = nd_iter_init(&it, 3, opp, fl, ND_ITER_ORDER_K);

    if (status == OTI_OK && it.size > 0){

        int64_t tile = dnoa_pick_tile(nba + nbb + nbr, it.size);
        size_t total = (size_t)(nba + nbb + nbr) * (size_t)tile;

        nz = (div && btop > 0) ? dnoa_nzscan(b, nbb, nz_stack) : dnoa_nzscan(a, nba, nz_stack);
        buf = (coeff_t*)malloc(total * sizeof(coeff_t) + 1);

        if (buf == NULL){

            status = DN_ERR_MEMORY;

        } else {

            j.scalar_c = NULL; j.nz = nz;
            j.ta = buf; j.tb = buf + (size_t)nba * (size_t)tile;
            j.tr = j.tb + (size_t)nbb * (size_t)tile;
            j.nba = nba; j.nbb = nbb; j.nbr = nbr;
            j.ba = oarr_bstride(a); j.bb = oarr_bstride(b); j.br = oarr_bstride(dst);
            j.tile = tile; j.ka = ka; j.kb = kb; j.k = k; j.rk = rk;
            j.atop = atop; j.btop = btop; j.trc = trc; j.rtrc = rtrc;
            j.a_bcast = 0; j.div = div; j.dhl = dhl;

            status = nd_iter_run(&it, 0, it.size, dnoa_smul_cb, &j);
            free(buf);

        }

        if (nz != nz_stack){
            free(nz);
        }

    }

    return dnoa_strided_end(status, &tmp, use_tmp, res, act, trc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = num * a, or num / a when `div` is nonzero, for any strides.
static int dnoa_strided_mul_oO(const otinum_t* num, const oarr_t* a, int div, oarr_t* res, dhelpl_t dhl){

    const oarr_t* ins[1];
    dnob_shape_t S = dnob_shape_f(a);
    bases_t ka = num->nact, kb = oarr_nact(a), k = dnoa_max_bases(ka, kb), rk;
    ord_t trc = dnoa_max_ord(num->trc_order, oarr_trc_order(a)), rtrc;
    ord_t ntop = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    ord_t btop = (oarr_act_order(a) < trc) ? oarr_act_order(a) : trc;
    ndir_t nimag = sshelp_ndir_total(ka, ntop);
    uint64_t nbb = dnob_nblocks(kb, btop), nbr = dnob_nblocks(k, trc);
    coeff_t *C = NULL, *buf = NULL;
    oarr_t tmp, *dst;
    ndarr_t ops[2];
    const ndarr_t* opp[2];
    int32_t fl[2] = {ND_ITER_IN, ND_ITER_OUT};
    nd_iter_t it;
    dnoa_smul_t j;
    uint8_t nz_stack[DNOK_NZ_STACK], *nz = NULL;
    ord_t act = div ? ((k == 0) ? 0 : trc) : dnoa_prod_act(ntop, btop, trc);
    int use_tmp, status;

    if ((size_t)nimag >= SIZE_MAX / sizeof(coeff_t)){
        return DN_ERR_MEMORY;
    }

    C = (coeff_t*)malloc((1 + (size_t)nimag) * sizeof(coeff_t));

    if (C == NULL){
        return DN_ERR_MEMORY;
    }

    C[0] = num->re;

    if (nimag > 0){
        memcpy(C + 1, num->p_im, (size_t)nimag * sizeof(coeff_t));
    }

    ins[0] = a;
    status = dnoa_strided_dest(res, 1, ins, &S, k, trc, 0, &tmp, &dst, &use_tmp, &rk, &rtrc);

    if (status != DN_OK){

        free(C);
        return status;

    }

    if (oarr_size(dst) == 0){

        free(C);
        return dnoa_strided_end(DN_OK, &tmp, use_tmp, res, act, trc);

    }

    dnoa_elem_desc(a, 0, &ops[0]);
    dnoa_elem_desc(dst, 1, &ops[1]);
    opp[0] = &ops[0]; opp[1] = &ops[1];

    status = nd_iter_init(&it, 2, opp, fl, ND_ITER_ORDER_K);

    if (status == OTI_OK && it.size > 0){

        int64_t tile = dnoa_pick_tile(nbb + nbr, it.size);
        size_t total = (size_t)(nbb + nbr) * (size_t)tile;

        buf = (coeff_t*)malloc(total * sizeof(coeff_t) + 1);

        if (buf == NULL){

            status = DN_ERR_MEMORY;

        } else {

            nz = (div && btop > 0) ? dnoa_nzscan(a, nbb, nz_stack) : NULL;

            j.scalar_c = C; j.nz = nz;
            j.ta = NULL; j.tb = buf; j.tr = buf + (size_t)nbb * (size_t)tile;
            j.nba = 0; j.nbb = nbb; j.nbr = nbr;
            j.ba = 0; j.bb = oarr_bstride(a); j.br = oarr_bstride(dst);
            j.tile = tile; j.ka = ka; j.kb = kb; j.k = k; j.rk = rk;
            j.atop = ntop; j.btop = btop; j.trc = trc; j.rtrc = rtrc;
            j.a_bcast = 1; j.div = div; j.dhl = dhl;

            status = nd_iter_run(&it, 0, it.size, dnoa_smul_cb, &j);
            free(buf);

            if (nz != nz_stack){
                free(nz);
            }

        }

    }

    free(C);

    return dnoa_strided_end(status, &tmp, use_tmp, res, act, trc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = sn * num + sa * arr, the scalar broadcast over the elements (compact array in `layout`).
static int dnoa_axpby_oO_to(coeff_t sn, const otinum_t* num, coeff_t sa, const oarr_t* arr,
                            int32_t layout, oarr_t* res){

    bases_t k = dnoa_max_bases(num->nact, oarr_nact(arr));
    ord_t trc = dnoa_max_ord(num->trc_order, oarr_trc_order(arr)), p;
    uint64_t m = oarr_size(arr);
    dnoa_out_t out;
    int local, status;

    local = dnoa_aliases(res, arr) && (!dnoa_layout_is(arr, k, trc)
                                       || dnob_may_alias(res, arr) != ND_SHARE_EXACT
                                       || !dnoa_layout_is(arr, oarr_nact(res), oarr_trc_order(res)));

    status = dnoa_out_begin_l(&out, res, local, k, trc, arr, layout);

    if (status != DN_OK){
        return status;
    }

    for (p = 0; p <= out.res_trc && out.n > 0; p++){

        ndir_t Nr = (p == 0) ? 1 : sshelp_ndir_order(out.res_k, p);
        ndir_t Na = dnoa_nblk(oarr_nact(arr), oarr_trc_order(arr), oarr_act_order(arr), p);
        ndir_t Nn = dnoa_nblk(num->nact, num->trc_order, num->act_order, p), i;
        coeff_t* Rp = out.p_r + oarr_block_index(out.res_k, p, 0) * m;
        const coeff_t* Ap = (Na > 0) ? oarr_data(arr) + oarr_block_index(oarr_nact(arr), p, 0) * m : NULL;
        const coeff_t* Cn = (p == 0) ? &num->re
                                     : num->p_im + ((Nn > 0) ? sshelp_order_offset(num->nact, p) : 0);

        for (i = 0; i < Nr; i++){

            coeff_t c = (i < Nn) ? sn * Cn[i] : 0.0;
            coeff_t* Ri = Rp + i * m;
            uint64_t e;

            if (i < Na){

                const coeff_t* Ai = Ap + i * m;

                for (e = 0; e < m; e++){
                    Ri[e] = c + sa * Ai[e];
                }

            } else {

                for (e = 0; e < m; e++){
                    Ri[e] = c;
                }

            }

        }

    }

    dnoa_out_end(&out, res, dnoa_max_ord(num->act_order, oarr_act_order(arr)));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = scale * arr + shift (shift added to the real block only), compact array in `layout`,
// preserving a valid reservation on `res`.
static int dnoa_affine_to(coeff_t scale, const oarr_t* arr, coeff_t shift, int32_t layout, oarr_t* res){

    bases_t k = oarr_nact(arr);
    ord_t trc = oarr_trc_order(arr), p;
    uint64_t m = oarr_size(arr);
    dnoa_out_t out;
    int local, status;

    local = dnoa_aliases(res, arr) && (dnob_may_alias(res, arr) != ND_SHARE_EXACT
                                       || !dnoa_layout_is(arr, oarr_nact(res), oarr_trc_order(res)));

    status = dnoa_out_begin_l(&out, res, local, k, trc, arr, layout);

    if (status != DN_OK){
        return status;
    }

    for (p = 0; p <= out.res_trc && out.n > 0; p++){

        ndir_t Nr = (p == 0) ? 1 : sshelp_ndir_order(out.res_k, p);
        ndir_t Na = dnoa_nblk(k, trc, oarr_act_order(arr), p), i;
        coeff_t* Rp = out.p_r + oarr_block_index(out.res_k, p, 0) * m;
        const coeff_t* Ap = (Na > 0) ? oarr_data(arr) + oarr_block_index(k, p, 0) * m : NULL;
        coeff_t s = (p == 0) ? shift : 0.0;

        for (i = 0; i < Nr; i++){

            coeff_t* Ri = Rp + i * m;
            uint64_t e;

            if (i < Na){

                const coeff_t* Ai = Ap + i * m;

                if (scale == 1.0 && s == 0.0){

                    if (Ri != Ai){
                        memcpy(Ri, Ai, (size_t)m * sizeof(coeff_t));
                    }

                } else if (s == 0.0){

                    for (e = 0; e < m; e++){
                        Ri[e] = scale * Ai[e];
                    }

                } else {

                    for (e = 0; e < m; e++){
                        Ri[e] = scale * Ai[e] + s;
                    }

                }

            } else {

                for (e = 0; e < m; e++){
                    Ri[e] = s;
                }

            }

        }

    }

    dnoa_out_end(&out, res, oarr_act_order(arr));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ELEMENTWISE     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarr_sum_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (arr1 == NULL || arr2 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (dnob_same_shape(arr1, arr2)){

        L = dnob_shared_layout(arr1, arr2);

        if (dnoa_fast_res_ok(res, arr1, L)){
            return dnoa_axpby_to(1.0, arr1, 1.0, arr2, L, res);
        }

    }

    return dnoa_strided_axpby(1.0, arr1, 1.0, arr2, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sum_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_axpby_oO_to(1.0, num, 1.0, arr1, L, res);
    }

    return dnoa_strided_axpby_oO(1.0, num, 1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sum_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_affine_to(1.0, arr1, val, L, res);
    }

    return dnoa_strided_affine(1.0, arr1, val, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (arr1 == NULL || arr2 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (dnob_same_shape(arr1, arr2)){

        L = dnob_shared_layout(arr1, arr2);

        if (dnoa_fast_res_ok(res, arr1, L)){
            return dnoa_axpby_to(1.0, arr1, -1.0, arr2, L, res);
        }

    }

    return dnoa_strided_axpby(1.0, arr1, -1.0, arr2, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_axpby_oO_to(1.0, num, -1.0, arr1, L, res);
    }

    return dnoa_strided_axpby_oO(1.0, num, -1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_affine_to(-1.0, arr1, val, L, res);
    }

    return dnoa_strided_affine(-1.0, arr1, val, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_Oo_to(const oarr_t* arr1, const otinum_t* num, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_axpby_oO_to(-1.0, num, 1.0, arr1, L, res);
    }

    return dnoa_strided_axpby_oO(-1.0, num, 1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_Or_to(const oarr_t* arr1, coeff_t val, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_affine_to(1.0, arr1, -val, L, res);
    }

    return dnoa_strided_affine(1.0, arr1, -val, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = arr1 * arr2, or arr1 / arr2 when `div` is nonzero.
static int dnoa_mul_OO(const oarr_t* arr1, const oarr_t* arr2, int div, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    if (arr1 == NULL || arr2 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (dnob_same_shape(arr1, arr2)){

        L = dnob_shared_layout(arr1, arr2);

        if (dnoa_fast_res_ok(res, arr1, L)){

            bases_t k = dnoa_max_bases(oarr_nact(arr1), oarr_nact(arr2));
            ord_t trc = dnoa_max_ord(oarr_trc_order(arr1), oarr_trc_order(arr2));
            ord_t act = div ? ((k == 0) ? 0 : trc)
                            : dnoa_prod_act(oarr_act_order(arr1), oarr_act_order(arr2), trc);
            dnoa_out_t out;
            int status = dnoa_out_begin_l(&out, res,
                                          dnoa_aliases(res, arr1) || dnoa_aliases(res, arr2),
                                          k, trc, arr1, L);

            if (status != DN_OK){
                return status;
            }

            if (out.n > 0 && div){

                dnoa_zero_above(&out, oarr_size(arr1));
                dnok_div_all(oarr_data(arr1), oarr_nact(arr1), 0, oarr_act_order(arr1),
                             oarr_data(arr2), oarr_nact(arr2), oarr_act_order(arr2), out.res_k, trc,
                             oarr_size(arr1), out.p_r, dhl);

            } else if (out.n > 0){

                memset(out.p_r, 0, out.n * sizeof(coeff_t));
                dnok_mul_acc_all(oarr_data(arr1), oarr_nact(arr1), 0, 0, oarr_act_order(arr1),
                                 oarr_data(arr2), oarr_nact(arr2), 0, oarr_act_order(arr2),
                                 out.res_k, trc, oarr_size(arr1), out.p_r, dhl);

            }

            dnoa_out_end(&out, res, act);

            return DN_OK;

        }

    }

    return dnoa_strided_mul_OO(arr1, arr2, div, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_mul_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    return dnoa_mul_OO(arr1, arr2, 0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = num * arr1, or num / arr1 when `div` is nonzero.
static int dnoa_mul_oO(const otinum_t* num, const oarr_t* arr1, int div, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){

        bases_t k = dnoa_max_bases(num->nact, oarr_nact(arr1));
        ord_t trc = dnoa_max_ord(num->trc_order, oarr_trc_order(arr1));
        ord_t ntop = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
        ndir_t nimag = sshelp_ndir_total(num->nact, ntop);
        coeff_t* C;
        dnoa_out_t out;
        int status;

        if ((size_t)nimag >= SIZE_MAX / sizeof(coeff_t)){
            return DN_ERR_MEMORY;
        }

        C = (coeff_t*)malloc((1 + (size_t)nimag) * sizeof(coeff_t));

        if (C == NULL){
            return DN_ERR_MEMORY;
        }

        C[0] = num->re;

        if (nimag > 0){
            memcpy(C + 1, num->p_im, (size_t)nimag * sizeof(coeff_t));
        }

        status = dnoa_out_begin_l(&out, res, dnoa_aliases(res, arr1), k, trc, arr1, L);

        if (status != DN_OK){

            free(C);
            return status;

        }

        if (out.n > 0 && div){

            dnoa_zero_above(&out, oarr_size(arr1));
            dnok_div_all(C, num->nact, 1, ntop, oarr_data(arr1), oarr_nact(arr1), oarr_act_order(arr1),
                         out.res_k, trc, oarr_size(arr1), out.p_r, dhl);

        } else if (out.n > 0){

            memset(out.p_r, 0, out.n * sizeof(coeff_t));
            dnok_mul_acc_all(C, num->nact, 1, 0, ntop, oarr_data(arr1), oarr_nact(arr1), 0,
                             oarr_act_order(arr1), out.res_k, trc, oarr_size(arr1), out.p_r, dhl);

        }

        free(C);
        dnoa_out_end(&out, res, div ? ((k == 0) ? 0 : trc)
                                    : dnoa_prod_act(ntop, oarr_act_order(arr1), trc));

        return DN_OK;

    }

    return dnoa_strided_mul_oO(num, arr1, div, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_mul_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_mul_oO(num, arr1, 0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_mul_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_affine_to(val, arr1, 0.0, L, res);
    }

    return dnoa_strided_affine(val, arr1, 0.0, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Whether num / den cannot use the direct quotient: 1 / den is truncated at the order of `den`, so with
// a numerator of higher truncation order the quotient is num times that truncated inverse.
static inline int dnoa_div_by_inverse(ord_t trc_num, const oarr_t* den){

    return trc_num > oarr_trc_order(den) && oarr_act_order(den) > 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    const oarr_t* ins[2];
    dnob_shape_t S;

    if (arr1 == NULL || arr2 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    ins[0] = arr1;
    ins[1] = arr2;

    if (dnob_bcast_shape(2, ins, &S) != DN_OK){
        return DN_ERR_SIZE;
    }

    if (!(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (dnoa_div_by_inverse(oarr_trc_order(arr1), arr2)){

        oarr_t inv;
        int status;

        oarr_init_empty(&inv);
        status = oarr_div_rO_to(1.0, arr2, &inv, dhl);

        if (status == DN_OK){
            status = oarr_mul_OO_to(arr1, &inv, res, dhl);
        }

        if (status == DN_OK){
            oarr_set_act_order(res, oarr_trc_order(arr1));
        }

        oarr_free(&inv);

        return status;

    }

    return dnoa_mul_OO(arr1, arr2, 1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (!(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (dnoa_div_by_inverse(num->trc_order, arr1)){

        oarr_t inv;
        int status;

        oarr_init_empty(&inv);
        status = oarr_div_rO_to(1.0, arr1, &inv, dhl);

        if (status == DN_OK){
            status = oarr_mul_oO_to(num, &inv, res, dhl);
        }

        if (status == DN_OK){
            oarr_set_act_order(res, num->trc_order);
        }

        oarr_free(&inv);

        return status;

    }

    return dnoa_mul_oO(num, arr1, 1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    otinum_t num = oti_init();

    num.re = val;

    return oarr_div_oO_to(&num, arr1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_Oo_to(const oarr_t* arr1, const otinum_t* num, oarr_t* res, dhelpl_t dhl){

    otinum_t inv = oti_init();
    bases_t k;
    ord_t trc;
    int status;

    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (!(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    status = oti_pow_to(num, -1.0, &inv, dhl);

    if (status == DN_OK){
        status = oarr_mul_oO_to(&inv, arr1, res, dhl);
    }

    if (status == DN_OK){

        k   = dnoa_max_bases(num->nact, oarr_nact(arr1));
        trc = dnoa_max_ord(num->trc_order, oarr_trc_order(arr1));
        oarr_set_act_order(res, (k == 0) ? 0 : trc);

    }

    oti_free(&inv);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_Or_to(const oarr_t* arr1, coeff_t val, oarr_t* res, dhelpl_t dhl){

    if (arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    return oarr_mul_rO_to(1.0 / val, arr1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_neg_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L;

    (void)dhl;

    if (arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){
        return dnoa_affine_to(-1.0, arr1, 0.0, L, res);
    }

    return dnoa_strided_affine(-1.0, arr1, 0.0, res);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FUNCTIONS     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// First two Taylor terms for a run of n elements (oarr_feval_to() with act >= 1, trc >= 1): R gets
// f(re) in block 0 and f'(re) A_b in every imaginary block b. D is f(re) of the run, D + sd f'(re);
// A, R are block 0 of the run with block strides sa, sr.
static void dnoa_feval_head(const coeff_t* D, int64_t sd, const coeff_t* A, int64_t sa, coeff_t* R,
                            int64_t sr, uint64_t nblocks, int64_t n){

    uint64_t b;
    int64_t e;

    for (e = 0; e < n; e++){
        R[e] = D[e];
    }

    for (b = 1; b < nblocks; b++){

        for (e = 0; e < n; e++){
            R[(int64_t)b * sr + e] = D[sd + e] * A[(int64_t)b * sa + e];
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Taylor term i >= 2 for a run of n elements: Q = P * d (d the imaginary part of A; P = d^(i-1), its
// blocks below order i - 1 never read; Q zeroed from the first order-i block), then R += (Di / factor)
// Q from that block on. pnz is the whole-array nonzero flag of every P block (dnok_mul_acc()). Every
// operand is block 0 of the run with its block stride.
static void dnoa_feval_step(const coeff_t* P, int64_t sp, const uint8_t* pnz, const coeff_t* A,
                            int64_t sa, coeff_t* Q, int64_t sq, coeff_t* R, int64_t sr,
                            const coeff_t* Di, coeff_t factor, bases_t k, ord_t trc, ord_t act,
                            ord_t i, int64_t n, dhelpl_t dhl){

    uint64_t b, nblocks = dnob_nblocks(k, trc), b0 = oarr_block_index(k, i, 0);
    ord_t lo = (ord_t)(i - 1);
    ord_t hi = ((unsigned)(i - 1) * act < trc) ? (ord_t)((i - 1) * act) : trc;
    int64_t e;

    // d^i has orders >= i only: its lower blocks are never read.
    for (b = b0; b < nblocks; b++){
        memset(Q + (int64_t)b * sq, 0, (size_t)n * sizeof(coeff_t));
    }

    dnok_mul_acc(P, sp, k, 0, lo, hi, A, sa, k, 1, act, Q, sq, k, trc, n, pnz, dhl);

    for (b = b0; b < nblocks; b++){

        for (e = 0; e < n; e++){
            R[(int64_t)b * sr + e] += (Di[e] / factor) * Q[(int64_t)b * sq + e];
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Arguments of the feval chunks: the head (step == 0) or Taylor term `step` >= 2.
typedef struct {
    const coeff_t* derivs; ///< Per-element derivatives, order i at derivs + i * m.
    const coeff_t*      A; ///< Operand blocks.
    const coeff_t*      P; ///< Running power d^(step-1) (A for step 2).
    const uint8_t*    pnz; ///< Whole-array nonzero flags of the blocks of P.
    coeff_t*            Q; ///< Next running power d^step.
    coeff_t*            R; ///< Result blocks.
    uint64_t            m; ///< Block stride of every operand and number of elements.
    dhelpl_t          dhl; ///< Direction helper.
    coeff_t        factor; ///< step!.
    bases_t             k; ///< nact.
    ord_t             trc; ///< Truncation order.
    ord_t             act; ///< act_order of the operand.
    ord_t            step; ///< 0 for the head, else the Taylor term.
} dnoa_feval_job_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_feval_chunk(void* arg, int64_t chunk, int32_t worker){

    const dnoa_feval_job_t* j = (const dnoa_feval_job_t*)arg;
    uint64_t e0 = (uint64_t)chunk * DNOK_CHUNK_ELEMS, e1 = e0 + DNOK_CHUNK_ELEMS;
    int64_t sm = (int64_t)j->m;

    (void)worker;

    if (e1 > j->m){
        e1 = j->m;
    }

    if (j->step == 0){

        dnoa_feval_head(j->derivs + e0, sm, j->A + e0, sm, j->R + e0, sm, dnob_nblocks(j->k, j->trc),
                        (int64_t)(e1 - e0));

    } else {

        dnoa_feval_step(j->P + e0, sm, j->pnz, j->A + e0, sm, j->Q + e0, sm, j->R + e0, sm,
                        j->derivs + (size_t)j->step * j->m + e0, j->factor, j->k, j->trc, j->act, j->step,
                        (int64_t)(e1 - e0), j->dhl);

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The Taylor series of oarr_feval_to() over all m elements (act >= 1, trc >= 1), in the fixed chunks of
// dnok_for(): the head, then one pass per term i = 2..trc over all chunks, so that the zero test of each
// running-power block covers the whole array (1.x at one thread, for every worker count). W1, W2 hold
// the running powers (W2 from order 3 on). Returns DN_OK or DN_ERR_MEMORY (the flag tables).
static int dnoa_feval_all(const coeff_t* derivs, const coeff_t* A, bases_t k, ord_t trc, ord_t act,
                          uint64_t m, coeff_t* R, coeff_t* W1, coeff_t* W2, dhelpl_t dhl){

    uint64_t nblocks = dnob_nblocks(k, trc);
    uint8_t nz_stack[2 * DNOK_NZ_STACK], *nz, *pnz, *qnz;
    dnoa_feval_job_t j;
    ord_t i;

    nz = (nblocks <= DNOK_NZ_STACK) ? nz_stack : (uint8_t*)malloc(2 * (size_t)nblocks);

    if (nz == NULL){
        return DN_ERR_MEMORY;
    }

    pnz = nz;
    qnz = nz + nblocks;

    j.derivs = derivs;  j.A = A;    j.R = R;      j.m = m;      j.dhl = dhl;
    j.k = k;            j.trc = trc; j.act = act; j.step = 0;   j.factor = 1.0;
    j.P = A;            j.pnz = pnz; j.Q = NULL;

    dnok_for(m, DNOK_NS_PAIR * 2.0 * (double)nblocks, dnoa_feval_chunk, &j);

    // P = d for the term 2: its blocks of orders 1 .. min(act, trc).
    if (trc >= 2){
        dnok_block_nz(A, (int64_t)m, m, 1, dnob_nblocks(k, (act < trc) ? act : trc), pnz);
    }

    for (i = 2; i <= trc; i++){

        ord_t lo = (ord_t)(i - 1);
        ord_t hi = ((unsigned)(i - 1) * act < trc) ? (ord_t)((i - 1) * act) : trc;
        ord_t qhi = ((unsigned)i * act < trc) ? (ord_t)(i * act) : trc;
        uint8_t* t;

        j.step   = i;
        j.factor = j.factor * i;
        j.Q      = (j.P == W1) ? W2 : W1;
        j.pnz    = pnz;

        dnok_for(m, DNOK_NS_PAIR * (dnok_pair_count(k, lo, hi, k, 1, act, trc)
                                    + 2.0 * (double)(nblocks - oarr_block_index(k, i, 0))),
                 dnoa_feval_chunk, &j);

        // The next term reads Q's blocks of orders i .. min(i * act, trc).
        if (i < trc){
            dnok_block_nz(j.Q, (int64_t)m, m, oarr_block_index(k, i, 0), dnob_nblocks(k, qhi), qnz);
        }

        j.P = j.Q;
        t   = pnz;
        pnz = qnz;
        qnz = t;

    }

    if (nz != nz_stack){
        free(nz);
    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_feval_to(const coeff_t* derivs, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L;
    bases_t k;
    ord_t trc, act;
    uint64_t m;
    size_t nw, n;
    coeff_t *W = NULL, *W1, *W2;
    dnoa_out_t out;
    int status;

    if (arr1 == NULL || res == NULL || derivs == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (!dnoa_fast_res_ok(res, arr1, L)){

        // Keep `derivs` paired with arr1's C-order elements regardless of res's layout.
        if (L == ND_LAYOUT_C){

            oarr_t tmp;

            if (!(res->blocks.flags & ND_WRITEABLE)){
                return OTI_ERR_READONLY;
            }

            oarr_init_empty(&tmp);
            status = oarr_feval_to(derivs, arr1, &tmp, dhl);

            if (status == DN_OK){

                if (dnob_is_view(res) || (oarr_owns(res) && (!dnob_can_replace(res)
                    || (dnob_same_shape(&tmp, res) && oarr_nact(res) >= oarr_nact(&tmp)
                        && oarr_trc_order(res) >= oarr_trc_order(&tmp)
                        && dnob_compact_layout(res) != DNOB_LAYOUT_NONE)))){
                    status = dnob_same_shape(&tmp, res) ? oarr_assign_to(&tmp, res) : DN_ERR_SIZE;
                } else {
                    dnob_move(&tmp, res);
                }

            }

            oarr_free(&tmp);

            return status;

        }

        DNOB_IN1(arr1, res, oarr_feval_to(derivs, c_.in[0], c_.res, dhl));

    }

    k   = oarr_nact(arr1);
    trc = oarr_trc_order(arr1);
    act = oarr_act_order(arr1);
    m   = oarr_size(arr1);

    // No imaginary part: f(arr) is real, in the operand's compact layout (preserving reservation).
    if (k == 0 || act == 0 || trc == 0 || m == 0){

        status = dnoa_out_begin_l(&out, res, 0, k, trc, arr1, L);

        if (status != DN_OK){
            return status;
        }

        if (out.n > 0){

            memset(out.p_r, 0, out.n * sizeof(coeff_t));

            if (m > 0){
                memcpy(out.p_r, derivs, (size_t)m * sizeof(coeff_t));
            }

        }

        dnoa_out_end(&out, res, 0);

        return DN_OK;

    }

    if (dnob_nreals(k, trc, m, &n) != DN_OK){
        return DN_ERR_MEMORY;
    }

    // Running powers: one buffer for order 2, two from order 3 (call-local).
    nw = (trc >= 3) ? 2 : ((trc == 2) ? 1 : 0);

    if (nw > 0){

        if (n > SIZE_MAX / sizeof(coeff_t) / nw){
            return DN_ERR_MEMORY;
        }

        W = (coeff_t*)malloc(nw * n * sizeof(coeff_t));

        if (W == NULL){
            return DN_ERR_MEMORY;
        }

    }

    W1 = W;
    W2 = (nw == 2) ? W + n : NULL;

    status = dnoa_out_begin_l(&out, res, dnoa_aliases(res, arr1), k, trc, arr1, L);

    if (status != DN_OK){

        free(W);
        return status;

    }

    status = dnoa_feval_all(derivs, oarr_data(arr1), k, trc, act, m, out.p_r, W1, W2, dhl);
    free(W);

    if (status != DN_OK){

        dnoa_out_abort(&out);
        return status;

    }

    dnob_expand_inplace(out.p_r, k, trc, out.res_k, out.res_trc, m);
    dnoa_out_end(&out, res, trc);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Per-element derivatives derivs[i*m + e] = f^(i)(re_e), i = 0..trc, from a der_r_* function (with
// `fn`) or der_r_pow (`fn` NULL, exponent `ex`). Caller frees *p_derivs.
static int dnoa_derivs(const oarr_t* arr1, void (*fn)(coeff_t, ord_t, coeff_t*), coeff_t ex,
                       coeff_t** p_derivs){

    uint64_t e, m = oarr_size(arr1);
    ord_t trc = oarr_trc_order(arr1), i;
    coeff_t tmp[_MAXORDER_OTI + 1];
    coeff_t* derivs;

    *p_derivs = NULL;

    if (trc > _MAXORDER_OTI){
        return DN_ERR_INDEX;
    }

    if (m > SIZE_MAX / sizeof(coeff_t) / ((size_t)trc + 1)){
        return DN_ERR_MEMORY;
    }

    derivs = (coeff_t*)malloc(((size_t)trc + 1) * m * sizeof(coeff_t) + 1);

    if (derivs == NULL){
        return DN_ERR_MEMORY;
    }

    for (e = 0; e < m; e++){

        if (fn != NULL){
            fn(oarr_data(arr1)[e], trc, tmp);
        } else {
            der_r_pow(oarr_data(arr1)[e], ex, trc, tmp);
        }

        for (i = 0; i <= trc; i++){
            derivs[(size_t)i * m + e] = tmp[i];
        }

    }

    *p_derivs = derivs;

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Strided unary elementary-function job over nd_iter: gathers a contiguous tile, computes derivatives
// and Taylor series via dnoa_feval_all(), and scatters back into `dst` (respecting rk, rtrc).
typedef struct {
    void (*fn)(coeff_t, ord_t, coeff_t*);
    coeff_t ex;
    coeff_t* ta;
    coeff_t* tr;
    coeff_t* w1;
    coeff_t* w2;
    coeff_t* derivs;
    uint64_t nba, nbr;
    int64_t ba, br, tile;
    bases_t k, rk;
    ord_t trc, act, rtrc;
    int real_only;
    dhelpl_t dhl;
} dnoa_sfn_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_sfn_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    dnoa_sfn_t* j = (dnoa_sfn_t*)arg;
    const coeff_t* pa = (const coeff_t*)ptrs[0];
    int64_t ea = bstrides[0] / (int64_t)sizeof(coeff_t);
    coeff_t* pr = (coeff_t*)ptrs[1];
    int64_t er = bstrides[1] / (int64_t)sizeof(coeff_t);
    coeff_t dtmp[_MAXORDER_OTI + 1];
    int64_t off, t, e;
    uint64_t b, nbr_dst;
    ord_t i;

    if (j->real_only){

        nbr_dst = dnob_nblocks(j->rk, j->rtrc);

        for (e = 0; e < n; e++){

            if (j->fn != NULL){
                j->fn(pa[e * ea], 0, dtmp);
            } else {
                der_r_pow(pa[e * ea], j->ex, 0, dtmp);
            }

            pr[e * er] = dtmp[0];

            for (b = 1; b < nbr_dst; b++){
                pr[(int64_t)b * j->br + e * er] = 0.0;
            }

        }

        return OTI_OK;

    }

    for (off = 0; off < n; off += j->tile){

        t = (n - off < j->tile) ? (n - off) : j->tile;
        dnoa_gather_tile(pa + off * ea, j->ba, ea, j->nba, t, j->ta);

        for (e = 0; e < t; e++){

            if (j->fn != NULL){
                j->fn(j->ta[e], j->trc, dtmp);
            } else {
                der_r_pow(j->ta[e], j->ex, j->trc, dtmp);
            }

            for (i = 0; i <= j->trc; i++){
                j->derivs[(size_t)i * (size_t)t + (size_t)e] = dtmp[i];
            }

        }

        dnoa_feval_all(j->derivs, j->ta, j->k, j->trc, j->act, (uint64_t)t, j->tr, j->w1, j->w2,
                       j->dhl);
        dnoa_scatter_tile(j->tr, j->k, j->trc, t, pr + off * er, j->br, er, j->rk, j->rtrc);

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// f(arr1) through the strided nd_iter driver (views, opposite-layout `res`, guarded views).
static int dnoa_strided_function(const oarr_t* arr1, void (*fn)(coeff_t, ord_t, coeff_t*), coeff_t ex,
                                 oarr_t* res, dhelpl_t dhl){

    const oarr_t* ins[1];
    dnob_shape_t S = dnob_shape_f(arr1);
    bases_t k = oarr_nact(arr1), rk;
    ord_t trc = oarr_trc_order(arr1), act = oarr_act_order(arr1), rtrc;
    oarr_t tmp, *dst;
    ndarr_t ops[2];
    const ndarr_t* opp[2];
    int32_t fl[2] = {ND_ITER_IN, ND_ITER_OUT};
    nd_iter_t it;
    dnoa_sfn_t j;
    int use_tmp, real_only = (k == 0 || act == 0 || trc == 0), status;
    uint64_t nba = dnob_nblocks(k, trc), nbr = nba;
    size_t nw;
    coeff_t* buf = NULL;

    if (trc > _MAXORDER_OTI){
        return DN_ERR_INDEX;
    }

    ins[0] = arr1;
    status = dnoa_strided_dest(res, 1, ins, &S, k, trc, 0, &tmp, &dst, &use_tmp, &rk, &rtrc);

    if (status != DN_OK){
        return status;
    }

    if (oarr_size(dst) == 0){
        return dnoa_strided_end(DN_OK, &tmp, use_tmp, res, real_only ? 0 : trc, trc);
    }

    dnoa_elem_desc(arr1, 0, &ops[0]);
    dnoa_elem_desc(dst, 1, &ops[1]);
    opp[0] = &ops[0]; opp[1] = &ops[1];

    status = nd_iter_init(&it, 2, opp, fl, ND_ITER_ORDER_K);

    if (status == OTI_OK && it.size > 0){

        j.fn = fn; j.ex = ex; j.nba = nba; j.nbr = nbr;
        j.ba = oarr_bstride(arr1); j.br = oarr_bstride(dst);
        j.k = k; j.rk = rk; j.trc = trc; j.act = act; j.rtrc = rtrc;
        j.real_only = real_only; j.dhl = dhl;
        j.ta = NULL; j.tr = NULL; j.w1 = NULL; j.w2 = NULL; j.derivs = NULL; j.tile = 1;

        if (!real_only){

            uint64_t ntot;
            int64_t tile;

            nw   = (trc >= 3) ? 2 : ((trc == 2) ? 1 : 0);
            ntot = nba + nbr + nw * nbr + (uint64_t)trc + 1;
            tile = dnoa_pick_tile(ntot, it.size);
            buf  = (coeff_t*)malloc((size_t)ntot * (size_t)tile * sizeof(coeff_t) + 1);

            if (buf == NULL){
                status = DN_ERR_MEMORY;
            } else {

                j.tile   = tile;
                j.ta     = buf;
                j.tr     = j.ta + (size_t)nba * (size_t)tile;
                j.w1     = (nw >= 1) ? j.tr + (size_t)nbr * (size_t)tile : NULL;
                j.w2     = (nw == 2) ? j.w1 + (size_t)nbr * (size_t)tile : NULL;
                j.derivs = j.tr + (1 + nw) * (size_t)nbr * (size_t)tile;

            }

        }

        if (status == OTI_OK){
            status = nd_iter_run(&it, 0, it.size, dnoa_sfn_cb, &j);
        }

        free(buf);

    }

    return dnoa_strided_end(status, &tmp, use_tmp, res, real_only ? 0 : trc, trc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// f(arr1): flat compact path when `arr1` and `res` share compact layout `F` or `C`, else strided driver.
static int dnoa_function_to(const oarr_t* arr1, void (*fn)(coeff_t, ord_t, coeff_t*), coeff_t ex,
                            oarr_t* res, dhelpl_t dhl){

    int32_t L;
    coeff_t* derivs;
    int status;

    if (arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    L = dnob_compact_layout(arr1);

    if (dnoa_fast_res_ok(res, arr1, L)){

        status = dnoa_derivs(arr1, fn, ex, &derivs);

        if (status == DN_OK){
            status = oarr_feval_to(derivs, arr1, res, dhl);
        }

        free(derivs);

        return status;

    }

    return dnoa_strided_function(arr1, fn, ex, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_exp_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_exp, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_log_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_log, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_log10_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_log10, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sqrt_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_sqrt, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_cbrt_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, NULL, 1.0 / 3.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sin_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_sin, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_cos_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_cos, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_tan_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_tan, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_asin_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_asin, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_acos_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_acos, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_atan_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_atan, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sinh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_sinh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_cosh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_cosh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_tanh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_tanh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_asinh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_asinh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_acosh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_acosh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_atanh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_atanh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_erf_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, der_r_erf, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_pow_to(const oarr_t* arr1, coeff_t e, oarr_t* res, dhelpl_t dhl){

    return dnoa_function_to(arr1, NULL, e, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BATCHED MATRIX FUNCTIONS (7c)     -------------------------------
// -------------------------------------------------------------------------------------------------------
// matmul / solve / inv / det over leading (batch) axes (PLAN-ndarray.md Phase 7 7c, contracts 9.1, 9.3):
// the batch axes of the operands broadcast (NumPy rules) and every matrix of the broadcast batch is
// computed by the 2-D function, the same serial code at every worker count, so the values do not depend
// on the number of threads. A matrix of an operand is a temporary strided view of it; one that is not
// canonical (an F-order batch has its batch axes fastest) is gathered into a call-local canonical array
// reused for the chunk's matrices. Each result goes into its slot of the batched result, laid out up
// front over the result layout (nact, trc) that the operands' metas determine, so every matrix's result
// has it. Chunks of whole matrices run through oti_parallel_for_blas() (BLAS kept serial inside the
// workers) when the batch is large enough; the first failing matrix in C order of the batch decides the
// status (the lowest failing chunk stops at its first failure).

/// Most chunks of one batched call (several matrices per chunk amortize the chunk's scratch arrays).
#define DNOA_BATCH_MAX_CHUNKS 64

// *******************************************************************************************************
// The 2-D function of a batched call, on canonical operands x[0 .. nin): an array result into `res` (a
// call-local root reused across the chunk) or, for det, an OTI number into `num`.
typedef int (*dnoa_core_fn)(const oarr_t* const* x, oarr_t* res, otinum_t* num, const void* arg,
                            dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The core (matrix) part of an operand or of the result inside one batch item: ncore axes (0 .. 2) with
// their extents and element strides (a promoted 1-D operand of matmul has an inserted unit axis).
typedef struct {
    int32_t        ncore; ///< Core axes.
    int64_t shape[2];     ///< Core extents.
    int64_t strides[2];   ///< Core element strides.
    int64_t bst[DNOB_MAX_SDIM]; ///< Element stride of each broadcast batch axis (0 when broadcast).
} dnoa_part_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A batched call (dnoa_batch_run()).
typedef struct {
    dnoa_core_fn         fn; ///< 2-D function.
    const void*         arg; ///< Its extra argument.
    dhelpl_t            dhl; ///< Direction helper.
    const oarr_t*      x[2]; ///< Operands.
    dnoa_part_t       xp[2]; ///< Their core parts and batch strides.
    int32_t             nin; ///< Number of operands (1 or 2).
    int32_t            bdim; ///< Rank of the broadcast batch.
    int64_t bshape[DNOB_MAX_SDIM]; ///< Broadcast batch extents.
    int64_t          nbatch; ///< Matrices in the batch (product of bshape).
    int64_t           group; ///< Matrices per chunk.
    oarr_t*             res; ///< Batched result, laid out up front.
    dnoa_part_t          rp; ///< Its core part (extents set by the caller) and batch strides.
    int32_t         rmap[2]; ///< Element axis of the result behind each core axis; -1 for a unit axis.
    int              number; ///< Nonzero when fn gives an OTI number (det: rp.ncore == 0).
    int              atomic; ///< Nonzero to stage into a local result so failure leaves `res` untouched.
    ord_t*              act; ///< act_order reached by each chunk.
} dnoa_batch_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Fills the core part of `x` from its last `ncore` element axes (ncore 0 .. 2), and the batch strides of
// its leading axes aligned to the right of the broadcast batch (bdim, bshape): stride 0 on an axis it
// lacks or has with extent 1. `promote` inserts a unit axis (matmul's 1-D operands): -1 before the
// vector's axis (a row), +1 after it (a column).
static void dnoa_part(const oarr_t* x, int32_t ncore, int promote, int32_t bdim, const int64_t* bshape,
                      dnoa_part_t* part){

    int32_t nd = oarr_ndim(x), xb = nd - ncore, d, e;

    part->ncore = (promote != 0) ? 2 : ncore;

    if (promote < 0){

        part->shape[0]   = 1;
        part->strides[0] = 0;
        part->shape[1]   = oarr_shape(x, nd - 1);
        part->strides[1] = x->blocks.strides[nd];

    } else if (promote > 0){

        part->shape[0]   = oarr_shape(x, nd - 1);
        part->strides[0] = x->blocks.strides[nd];
        part->shape[1]   = 1;
        part->strides[1] = 0;

    } else {

        for (d = 0; d < ncore; d++){

            part->shape[d]   = oarr_shape(x, xb + d);
            part->strides[d] = x->blocks.strides[1 + xb + d];

        }

    }

    for (d = 0; d < bdim; d++){

        e = d - (bdim - xb);

        if (e < 0 || (oarr_shape(x, e) == 1 && bshape[d] != 1)){
            part->bst[d] = 0;
        } else {
            part->bst[d] = x->blocks.strides[1 + e];
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Broadcasts the batch shape of an operand (its first nb element axes) into (bdim, bshape), NumPy
// rules: DN_ERR_SIZE when they do not broadcast.
static int dnoa_batch_bcast(const oarr_t* x, int32_t nb, int32_t* bdim, int64_t* bshape){

    int32_t d, e, n = (nb > *bdim) ? nb : *bdim;
    int64_t tmp[DNOB_MAX_SDIM];

    for (d = 0; d < n; d++){

        int64_t a = (d - (n - *bdim) >= 0) ? bshape[d - (n - *bdim)] : 1;
        int64_t b;

        e = d - (n - nb);
        b = (e >= 0) ? oarr_shape(x, e) : 1;

        if (a != b && a != 1 && b != 1){
            return DN_ERR_SIZE;
        }

        tmp[d] = (a == 1) ? b : a;

    }

    for (d = 0; d < n; d++){
        bshape[d] = tmp[d];
    }

    *bdim = n;

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Temporary descriptor of the core of `x` at element offset `off` (part): blocks (nblocks, *core) with
// the core strides, the meta borrowed (no reference taken; an input only), writable when `wr` is set
// (the result's slots).
static void dnoa_core_view(const oarr_t* x, const dnoa_part_t* part, int64_t off, int wr, oarr_t* v){

    int32_t d;

    v->blocks.data       = (x->blocks.data == NULL) ? NULL : (void*)((coeff_t*)x->blocks.data + off);
    v->blocks.ndim       = 1 + part->ncore;
    v->blocks.dtype      = OTI_F64;
    v->blocks.reserved   = 0;
    v->blocks.buf        = x->blocks.buf;
    v->blocks.flags      = wr ? ND_WRITEABLE : 0;
    v->blocks.shape[0]   = x->blocks.shape[0];
    v->blocks.strides[0] = x->blocks.strides[0];

    for (d = 0; d < part->ncore; d++){

        v->blocks.shape[1 + d]   = part->shape[d];
        v->blocks.strides[1 + d] = part->strides[d];

    }

    nd_update_flags(&v->blocks);
    v->meta  = x->meta;
    v->cap   = 0;
    v->flags = 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Gathers a (non-canonical) core view into the call-local canonical root g (reused: the same layout
// is the steady path of dnob_result_shape_s()).
static int dnoa_gather(const oarr_t* v, oarr_t* g){

    dnob_shape_t S = dnob_shape_f(v);
    ord_t trc = oarr_trc_order(v), act = oarr_act_order(v);
    int status = dnob_result_shape_s(g, oarr_nact(v), &S, trc, NULL);

    if (status != DN_OK){
        return status;
    }

    oarr_set_act_order(g, (act < trc) ? act : trc);

    if (oarr_size(g) == 0){
        return DN_OK;
    }

    status = nd_assign(NULL, &v->blocks, &g->blocks);

    return (status == OTI_OK) ? DN_OK : ((status == OTI_ERR_MEMORY) ? DN_ERR_MEMORY : status);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// One chunk of a batched call: matrices [chunk * group, (chunk + 1) * group) in C order of the batch,
// stopping at the first failure (its status is the chunk's).
static int dnoa_batch_chunk(void* arg, int64_t chunk, int32_t worker){

    const dnoa_batch_t* B = (const dnoa_batch_t*)arg;
    int64_t t, r, t0 = chunk * B->group, t1 = t0 + B->group, idx[DNOB_MAX_SDIM], off, roff;
    oarr_t v[2], g[2], out, dst;
    const oarr_t* in[2];
    otinum_t num = oti_init();
    ord_t act = 0, a;
    int32_t i, d;
    int status = DN_OK;

    (void)worker;

    if (t1 > B->nbatch){
        t1 = B->nbatch;
    }

    oarr_init_empty(&g[0]);
    oarr_init_empty(&g[1]);
    oarr_init_empty(&out);

    for (t = t0; t < t1 && status == DN_OK; t++){

        // The batch index of matrix t (C order: the last batch axis fastest).
        for (r = t, d = B->bdim - 1; d >= 0; d--){

            idx[d] = r % B->bshape[d];
            r     /= B->bshape[d];

        }

        for (i = 0; i < B->nin && status == DN_OK; i++){

            for (off = 0, d = 0; d < B->bdim; d++){
                off += idx[d] * B->xp[i].bst[d];
            }

            dnoa_core_view(B->x[i], &B->xp[i], off, 0, &v[i]);

            if (dnob_canon_full(&v[i])){
                in[i] = &v[i];
            } else {

                status = dnoa_gather(&v[i], &g[i]);
                in[i]  = &g[i];

            }

        }

        if (status == DN_OK){
            status = B->fn(in, &out, &num, B->arg, B->dhl);
        }

        if (status != DN_OK){
            break;
        }

        for (roff = 0, d = 0; d < B->bdim; d++){
            roff += idx[d] * B->rp.bst[d];
        }

        if (B->number){

            dnob_put_num(B->res, roff, &num);
            a = (num.act_order < num.trc_order) ? num.act_order : num.trc_order;

        } else {

            // Every matrix's result has the batched layout (nact, trc): the operands' metas fix it.
            if (oarr_nact(&out) != oarr_nact(B->res) || oarr_trc_order(&out) != oarr_trc_order(B->res)){

                status = DN_ERR_ARGUMENT;
                break;

            }

            dnoa_core_view(B->res, &B->rp, roff, 1, &dst);

            if (oarr_size(&out) > 0){

                status = nd_assign(NULL, &out.blocks, &dst.blocks);
                status = (status == OTI_OK) ? DN_OK
                                            : ((status == OTI_ERR_MEMORY) ? DN_ERR_MEMORY : status);

            }

            a = oarr_act_order(&out);

        }

        act = (a > act) ? a : act;

    }

    B->act[chunk] = act;

    oarr_free(&g[0]);
    oarr_free(&g[1]);
    oarr_free(&out);
    oti_free(&num);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Runs a batched call whose fields (operands, parts, batch, fn) are set: lays out the result (element
// shape rshape of rank rdim over (nact, trc)), runs the chunks (in parallel when the batch is large
// enough, ns_item nanoseconds estimated per matrix) and sets the result's act_order. `res` is direct
// (the entry point redirected a view or shared root); when it shares memory with an operand the result
// is built in a call-local root that then replaces it.
static int dnoa_batch_run(dnoa_batch_t* B, int32_t rdim, const int64_t* rshape, bases_t nact, ord_t trc,
                          double ns_item, oarr_t* res){

    dnob_shape_t S;
    oarr_t local;
    oarr_t* R = res;
    ord_t act_stack[DNOA_BATCH_MAX_CHUNKS], act = 0;
    int64_t nch, c;
    int32_t d, i;
    int status, alias = 0, stage;

    S.sdim   = rdim;
    S.layout = ND_LAYOUT_F;

    for (d = 0; d < rdim; d++){
        S.ext[d] = (uint64_t)rshape[d];
    }

    for (i = 0; i < B->nin; i++){

        alias = alias || res == B->x[i] || dnoa_aliases(res, B->x[i])
                || (res->blocks.buf != NULL && res->blocks.buf == B->x[i]->blocks.buf);

    }

    stage = alias || (B->atomic && oarr_owns(res));

    if (stage){

        oarr_init_empty(&local);
        R = &local;

    }

    status = dnob_result_shape_s(R, nact, &S, trc, NULL);

    if (status != DN_OK){

        if (stage){
            oarr_free(&local);
        }

        return status;

    }

    B->res = R;

    // The result's batch strides (a canonical root: its own element strides) and core strides.
    for (d = 0; d < B->bdim; d++){
        B->rp.bst[d] = (B->bshape[d] == 1) ? 0 : R->blocks.strides[1 + d];
    }

    for (d = 0; d < B->rp.ncore; d++){
        B->rp.strides[d] = (B->rmap[d] < 0) ? 0 : R->blocks.strides[1 + B->rmap[d]];
    }

    nch      = (B->nbatch + DNOA_BATCH_MAX_CHUNKS - 1) / DNOA_BATCH_MAX_CHUNKS;
    B->group = (nch > 0) ? nch : 1;
    nch      = (B->nbatch + B->group - 1) / B->group;
    B->act   = act_stack;

    if (nch >= 2 && !oti_exec_in_parallel()
        && oti_exec_plan(NULL, B->nbatch, B->group, ns_item) >= 2){

        oti_ctx run = *oti_ctx_default();

        run.exec.nthreads = oti_exec_plan(NULL, B->nbatch, B->group, ns_item);
        status = oti_parallel_for_blas(&run, nch, dnoa_batch_chunk, B);

    } else if (nch > 0){

        status = oti_serial_for(nch, dnoa_batch_chunk, B);

    }

    if (status == DN_OK){

        for (c = 0; c < nch; c++){
            act = (B->act[c] > act) ? B->act[c] : act;
        }

        oarr_set_act_order(R, (act < trc) ? act : trc);

        if (stage){

            if (oarr_owns(res) && dnob_same_shape(&local, res) && oarr_nact(res) >= nact
                && oarr_trc_order(res) >= trc && dnob_compact_layout(res) != DNOB_LAYOUT_NONE){
                status = oarr_assign_to(&local, res);
            } else {
                dnob_move(&local, res);
            }

        }

    }

    if (stage){
        oarr_free(&local);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Estimated serial time of one matrix of a batched call (ns): its O(n^3) real work per block pair, for
// oti_exec_plan(); only a threshold, never a result.
static double dnoa_batch_ns(uint64_t n, bases_t k, ord_t trc){

    double nb = (double)dnob_nblocks(k, trc);

    return 500.0 + DNOK_NS_PAIR * (double)n * (double)n * (double)(n + 1) * nb;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnoa_matmul_2d(const oarr_t* arr1, const oarr_t* arr2, int par, oarr_t* res, dhelpl_t dhl);


// *******************************************************************************************************
// The 2-D product of a batched matmul.
static int dnoa_core_matmul(const oarr_t* const* x, oarr_t* res, otinum_t* num, const void* arg,
                            dhelpl_t dhl){

    (void)num;
    (void)arg;

    return dnoa_matmul_2d(x[0], x[1], 0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// numpy.matmul over any ranks >= 1 (1-D promotion, batch broadcasting); the 2-D x 2-D case is
// oarr_matmul_OO_to()'s own path.
static int dnoa_matmul_nd(const oarr_t* a, const oarr_t* b, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(NULL, res, dnoa_matmul_nd(a, b, c_.res, dhl));

    dnoa_batch_t B;
    int32_t na = oarr_ndim(a), nb = oarr_ndim(b), rdim = 0, d;
    int64_t rshape[DNOB_MAX_SDIM + 1], m, ka, kb, n, big;
    bases_t k;
    ord_t trc;
    int status;

    if (na < 1 || nb < 1){
        return DN_ERR_SIZE;
    }

    m  = (na == 1) ? 1 : oarr_shape(a, na - 2);
    ka = oarr_shape(a, na - 1);
    kb = (nb == 1) ? oarr_shape(b, 0) : oarr_shape(b, nb - 2);
    n  = (nb == 1) ? 1 : oarr_shape(b, nb - 1);

    if (ka != kb){
        return DN_ERR_SIZE;
    }

    B.bdim = 0;

    if (dnoa_batch_bcast(a, (na == 1) ? 0 : na - 2, &B.bdim, B.bshape) != DN_OK
        || dnoa_batch_bcast(b, (nb == 1) ? 0 : nb - 2, &B.bdim, B.bshape) != DN_OK){
        return DN_ERR_SIZE;
    }

    for (B.nbatch = 1, d = 0; d < B.bdim; d++){

        rshape[rdim++] = B.bshape[d];
        B.nbatch      *= B.bshape[d];

    }

    if (na > 1){
        rshape[rdim++] = m;
    }

    if (nb > 1){
        rshape[rdim++] = n;
    }

    if (rdim > DNOB_MAX_SDIM){
        return DN_ERR_SIZE;
    }

    B.fn     = dnoa_core_matmul;
    B.arg    = NULL;
    B.dhl    = dhl;
    B.nin    = 2;
    B.x[0]   = a;
    B.x[1]   = b;
    B.number = 0;
    B.atomic = 0;

    dnoa_part(a, (na == 1) ? 1 : 2, (na == 1) ? -1 : 0, B.bdim, B.bshape, &B.xp[0]);
    dnoa_part(b, (nb == 1) ? 1 : 2, (nb == 1) ? 1 : 0, B.bdim, B.bshape, &B.xp[1]);

    // The result's core (m, n) in its slot: a promoted operand's axis is a unit axis of the slot.
    B.rp.ncore    = 2;
    B.rp.shape[0] = m;
    B.rp.shape[1] = n;
    B.rmap[0]     = (na > 1) ? B.bdim : -1;
    B.rmap[1]     = (nb > 1) ? B.bdim + ((na > 1) ? 1 : 0) : -1;

    k      = dnoa_max_bases(oarr_nact(a), oarr_nact(b));
    trc    = dnoa_max_ord(oarr_trc_order(a), oarr_trc_order(b));
    big    = (m > n) ? m : n;
    big    = (ka > big) ? ka : big;
    status = dnoa_batch_run(&B, rdim, rshape, k, trc, dnoa_batch_ns((uint64_t)big, k, trc), res);

    return status;

}
// -------------------------------------------------------------------------------------------------------



// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MATRIX PRODUCTS     ---------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Two matrices (other ranks: dnoa_matmul_nd()). par: the columns may be computed in parallel (a matmul
// of the user; the library's own products stay serial).
static int dnoa_matmul_2d(const oarr_t* arr1, const oarr_t* arr2, int par, oarr_t* res, dhelpl_t dhl){

    int32_t L = DNOB_LAYOUT_NONE, both_c = 0;
    const oarr_t *A, *B;
    bases_t k;
    ord_t trc, q, atop, btop;
    uint64_t nrows, ninner, ncols, r_rows, r_cols;
    ndir_t maxNq = 0;
    size_t nwork;
    coeff_t* work = NULL;
    dnoa_out_t out;
    int status, done = 0;

    // Any ranks but 2 and 2: numpy.matmul's rules over the batch axes (7c).
    if (arr1 != NULL && arr2 != NULL && res != NULL && (!dnob_is_matrix(arr1) || !dnob_is_matrix(arr2))){
        return dnoa_matmul_nd(arr1, arr2, res, dhl);
    }

    if (arr1 != NULL && arr2 != NULL && res != NULL && dnob_is_matrix(arr1) && dnob_is_matrix(arr2)){

        L = dnob_shared_layout(arr1, arr2);

        if (L == ND_LAYOUT_C && dnob_res_direct(res)
            && (!oarr_owns(res) || oarr_ndim(res) != 2
                || oarr_shape(res, 0) != oarr_shape(arr1, 0)
                || oarr_shape(res, 1) != oarr_shape(arr2, 1)
                || dnob_block_layout_ok(res, ND_LAYOUT_C))){
            both_c = 1;
        }

    }

    if (!both_c){
        DNOB_IN2(arr1, arr2, res, dnoa_matmul_2d(c_.in[0], c_.in[1], par, c_.res, dhl));
    }

    if (!dnob_is_matrix(arr1) || !dnob_is_matrix(arr2) || oarr_ncols(arr1) != oarr_nrows(arr2)){
        return DN_ERR_SIZE;
    }

    // Both C-compact: C = A * B in C order is identical bytes to B^T * A^T in F order (no packing).
    if (both_c){

        A      = arr2;
        B      = arr1;
        nrows  = oarr_ncols(arr2);
        ninner = oarr_nrows(arr2);
        ncols  = oarr_nrows(arr1);
        r_rows = oarr_nrows(arr1);
        r_cols = oarr_ncols(arr2);

    } else {

        A      = arr1;
        B      = arr2;
        nrows  = oarr_nrows(arr1);
        ninner = oarr_ncols(arr1);
        ncols  = oarr_ncols(arr2);
        r_rows = nrows;
        r_cols = ncols;

    }

    k    = dnoa_max_bases(oarr_nact(A), oarr_nact(B));
    trc  = dnoa_max_ord(oarr_trc_order(A), oarr_trc_order(B));
    atop = oarr_act_order(A);
    btop = oarr_act_order(B);

    // The kernel's size checks, done before `res` is touched so that an error leaves it unchanged.
    if (nrows > 0 && ncols > 0){

        status = dnok_matmul_fits(oarr_nact(B), 0, btop, nrows, ninner, ncols);

        if (status != DN_OK){
            return status;
        }

    }

    // Scratch of one A_i x [order-q blocks of B] product, q >= 1 (identity products need none).
    for (q = 1; q <= btop && atop > 0; q++){

        ndir_t Nq = sshelp_ndir_order(oarr_nact(B), q);

        if (Nq > maxNq){
            maxNq = Nq;
        }

    }

    if (maxNq > 0 && nrows * ncols > SIZE_MAX / sizeof(coeff_t) / maxNq){
        return DN_ERR_MEMORY;
    }

    nwork = (size_t)(nrows * ncols) * (size_t)maxNq;

    if (nwork > 0){

        work = (coeff_t*)malloc(nwork * sizeof(coeff_t));

        if (work == NULL){
            return DN_ERR_MEMORY;
        }

    }

    status = dnoa_out_begin2_l(&out, res, dnoa_aliases(res, arr1) || dnoa_aliases(res, arr2), k, trc,
                               r_rows, r_cols, both_c ? ND_LAYOUT_C : ND_LAYOUT_F);

    if (status != DN_OK){

        free(work);
        return status;

    }

    if (out.n > 0){

        int64_t sa = (A->blocks.shape[0] <= 1) ? (int64_t)(nrows * ninner) : oarr_bstride(A);
        int64_t sb = (B->blocks.shape[0] <= 1) ? (int64_t)(ninner * ncols) : oarr_bstride(B);

        if (par && oti_soa_matmul_cols_try(nrows, ninner, ncols)){

            oti_basis_map_t ma = {OTI_META_DENSE, oarr_nact(A), atop, NULL};
            oti_basis_map_t mb = {OTI_META_DENSE, oarr_nact(B), btop, NULL};

            status = oti_soa_matmul_cols(oarr_data(A), sa, &ma, atop, oarr_data(B), sb, &mb, btop,
                                         out.res_k, trc, nrows, ninner, ncols, out.p_r, work, dhl, &done);

        }

        if (!done){

            memset(out.p_r, 0, out.n * sizeof(coeff_t));
            status = dnok_matmul_acc(oarr_data(A), sa, oarr_nact(A), 0, atop,
                                     oarr_data(B), sb, oarr_nact(B), 0, btop,
                                     out.res_k, trc, nrows, ninner, ncols, 1.0, out.p_r,
                                     (int64_t)(nrows * ncols), work, dhl);

        }

    }

    free(work);

    if (status != DN_OK){

        dnoa_out_abort(&out);
        return status;

    }

    dnoa_out_end(&out, res, dnoa_prod_act(atop, btop, trc));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_matmul_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    return dnoa_matmul_2d(arr1, arr2, 1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_transpose_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    int32_t L = DNOB_LAYOUT_NONE;
    bases_t k;
    ord_t trc, act;
    uint64_t nrows, ncols, er, ec, size, r, c;
    size_t b, nblocks;
    dnoa_out_t out;
    int status;

    (void)dhl;

    if (arr1 != NULL && res != NULL && dnob_is_matrix(arr1)){

        L = dnob_compact_layout(arr1);

        if (L == ND_LAYOUT_C && dnob_res_direct(res)
            && (!oarr_owns(res) || oarr_ndim(res) != 2
                || oarr_shape(res, 0) != oarr_shape(arr1, 1)
                || oarr_shape(res, 1) != oarr_shape(arr1, 0)
                || dnob_block_layout_ok(res, ND_LAYOUT_C))){
            /* Keep C layout without packing. */
        } else {
            L = DNOB_LAYOUT_NONE;
        }

    }

    if (L == DNOB_LAYOUT_NONE){
        DNOB_IN1(arr1, res, oarr_transpose_to(c_.in[0], c_.res, dhl));
        L = ND_LAYOUT_F;
    }

    k     = oarr_nact(arr1);
    trc   = oarr_trc_order(arr1);
    act   = oarr_act_order(arr1);
    nrows = oarr_nrows(arr1);
    ncols = oarr_ncols(arr1);
    size  = oarr_size(arr1);

    if (!dnob_is_matrix(arr1)){
        return DN_ERR_SIZE;
    }

    status = dnoa_out_begin2_l(&out, res, dnoa_aliases(res, arr1), k, trc, ncols, nrows, L);

    if (status != DN_OK){
        return status;
    }

    nblocks = dnob_nblocks(k, trc);
    er      = (L == ND_LAYOUT_C) ? ncols : nrows;
    ec      = (L == ND_LAYOUT_C) ? nrows : ncols;

    if (size > 0){

        if (out.res_k != k || out.res_trc != trc){
            memset(out.p_r, 0, out.n * sizeof(coeff_t));
        }

        for (b = 0; b < nblocks; b++){

            const coeff_t* src = oarr_data(arr1) + b * size;
            coeff_t* dst = out.p_r + b * size;

            for (c = 0; c < ec; c++){

                for (r = 0; r < er; r++){
                    dst[c + r * ec] = src[r + c * er];
                }

            }

        }

        dnob_expand_inplace(out.p_r, k, trc, out.res_k, out.res_trc, size);

    }

    dnoa_out_end(&out, res, act);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------
