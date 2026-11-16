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
// True when `res` is `x` or shares its buffer, so writing into `res` would overwrite `x`.
static inline int dnoa_aliases(const oarr_t* res, const oarr_t* x){

    return (res == x) || (oarr_data(res) != NULL && oarr_data(res) == oarr_data(x));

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
    size_t        n; ///< Reals of the result layout.
    bases_t    nact; ///< Result nact.
    ord_t       trc; ///< Result truncation order.
} dnoa_out_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Prepares the destination. With `local` set the result is built in a new array and `res` is not
// touched until dnoa_out_end(); otherwise `res` is shaped now (its values become unspecified). On a
// failure `res` is unchanged and nothing is allocated.
static int dnoa_out_begin_s(dnoa_out_t* out, oarr_t* res, int local, bases_t nact, ord_t trc,
                            const dnob_shape_t* S){

    uint64_t size;
    int status;

    // `own` is initialized only on the local path (dnoa_out_end() / dnoa_out_abort() read it only
    // there), and the size pass runs once: in dnob_result_shape_s() on the direct path.
    out->local = 0;
    out->nact  = nact;
    out->trc   = trc;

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

    status = dnob_result_shape_s(res, nact, S, trc, &out->n);
    out->p_r = oarr_data(res);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnoa_out_begin_s() for the element shape of `like` (an elementwise result keeps its operands' shape).
static int dnoa_out_begin(dnoa_out_t* out, oarr_t* res, int local, bases_t nact, ord_t trc,
                          const oarr_t* like){

    dnob_shape_t S = dnob_shape_f(like);

    return dnoa_out_begin_s(out, res, local, nact, trc, &S);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnoa_out_begin_s() for the matrix shape nrows x ncols.
static int dnoa_out_begin2(dnoa_out_t* out, oarr_t* res, int local, bases_t nact, ord_t trc,
                           uint64_t nrows, uint64_t ncols){

    dnob_shape_t S = dnob_shape2(nrows, ncols);

    return dnoa_out_begin_s(out, res, local, nact, trc, &S);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Finishes a result: moves a call-local array into `res` (releasing its old buffer) and sets
// act_order.
static void dnoa_out_end(dnoa_out_t* out, oarr_t* res, ord_t act){

    if (out->local){

        dnob_move(&out->own, res);
        out->local = 0;

    }

    oarr_set_act_order(res, (act < out->trc) ? act : out->trc);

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
// res = sa * a + sb * b (sums and subtractions of arrays).
static int dnoa_axpby_to(coeff_t sa, const oarr_t* a, coeff_t sb, const oarr_t* b, oarr_t* res){

    bases_t k = dnoa_max_bases(oarr_nact(a), oarr_nact(b));
    ord_t trc = dnoa_max_ord(oarr_trc_order(a), oarr_trc_order(b));
    dnoa_out_t out;
    int local, status;

    if (!dnob_same_shape(a, b)){
        return DN_ERR_SIZE;
    }

    // In place is safe when every aliased operand already has the result layout.
    local = (dnoa_aliases(res, a) && !dnoa_layout_is(a, k, trc))
            || (dnoa_aliases(res, b) && !dnoa_layout_is(b, k, trc));

    status = dnoa_out_begin(&out, res, local, k, trc, a);

    if (status != DN_OK){
        return status;
    }

    if (out.n > 0){
        dnoa_axpby_kernel(sa, a, sb, b, k, trc, out.p_r);
    }

    dnoa_out_end(&out, res, dnoa_max_ord(oarr_act_order(a), oarr_act_order(b)));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


/// Shortest run (extent of the first element axis) for which strided views are iterated, not packed.
#define DNOA_RUN_MIN 8

// *******************************************************************************************************
// res = sa * a + sb * b for operands of one shape of which at least one is a strided view, without
// packing them (W1 critic 6, 7c): an element iterator over the outer axes (F order) calls
// dnoa_axpby_run() on each run of the first axis, where both operands have unit stride, with their own
// pointers and block strides; the values are those of the packed path, element by element. Returns 1
// (nothing done, `res` untouched) when the case does not apply: broadcasting, a first axis that is
// strided or shorter than DNOA_RUN_MIN, or a `res` that is not direct or shares memory with an operand.
static int dnoa_axpby_views(coeff_t sa, const oarr_t* a, coeff_t sb, const oarr_t* b, oarr_t* res){

    bases_t k;
    ord_t trc;
    dnob_shape_t S;
    dnoa_out_t out;
    int64_t idx[DNOB_MAX_SDIM], L, nouter, t, r, oa, ob, m;
    int32_t sdim, d;
    int status;

    if (a == NULL || b == NULL || res == NULL || (dnob_canon(a) && dnob_canon(b))
        || !dnob_same_shape(a, b)){
        return 1;
    }

    sdim = oarr_ndim(a);

    if (sdim < 1 || oarr_shape(a, 0) < DNOA_RUN_MIN || a->blocks.strides[1] != 1
        || b->blocks.strides[1] != 1 || !dnob_res_direct(res) || dnoa_aliases(res, a)
        || dnoa_aliases(res, b) || (res->blocks.buf != NULL && (res->blocks.buf == a->blocks.buf
                                                                || res->blocks.buf == b->blocks.buf))){
        return 1;
    }

    k   = dnoa_max_bases(oarr_nact(a), oarr_nact(b));
    trc = dnoa_max_ord(oarr_trc_order(a), oarr_trc_order(b));
    S   = dnob_shape_f(a);

    status = dnoa_out_begin_s(&out, res, 0, k, trc, &S);

    if (status != DN_OK){
        return status;
    }

    L = oarr_shape(a, 0);
    m = (int64_t)oarr_size(res);

    for (nouter = 1, d = 1; d < sdim; d++){
        nouter *= oarr_shape(a, d);
    }

    for (t = 0; t < nouter && out.n > 0; t++){

        // Outer index of run t (F order: axis 1 fastest), and each operand's element offset.
        for (r = t, d = 1; d < sdim; d++){

            idx[d] = r % oarr_shape(a, d);
            r     /= oarr_shape(a, d);

        }

        for (oa = 0, ob = 0, d = 1; d < sdim; d++){

            oa += idx[d] * a->blocks.strides[1 + d];
            ob += idx[d] * b->blocks.strides[1 + d];

        }

        dnoa_axpby_run(sa, a, oarr_data(a) + oa, oarr_bstride(a), sb, b, oarr_data(b) + ob,
                       oarr_bstride(b), k, trc, out.p_r + t * L, m, (uint64_t)L);

    }

    dnoa_out_end(&out, res, dnoa_max_ord(oarr_act_order(a), oarr_act_order(b)));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res = sn * num + sa * arr, the scalar broadcast over the elements.
static int dnoa_axpby_oO_to(coeff_t sn, const otinum_t* num, coeff_t sa, const oarr_t* arr,
                            oarr_t* res){

    bases_t k = dnoa_max_bases(num->nact, oarr_nact(arr));
    ord_t trc = dnoa_max_ord(num->trc_order, oarr_trc_order(arr)), p;
    uint64_t m = oarr_size(arr);
    dnoa_out_t out;
    int status;

    status = dnoa_out_begin(&out, res, dnoa_aliases(res, arr) && !dnoa_layout_is(arr, k, trc), k, trc,
                            arr);

    if (status != DN_OK){
        return status;
    }

    for (p = 0; p <= trc && out.n > 0; p++){

        ndir_t Nr = (p == 0) ? 1 : sshelp_ndir_order(k, p);
        ndir_t Na = dnoa_nblk(oarr_nact(arr), oarr_trc_order(arr), oarr_act_order(arr), p);
        ndir_t Nn = dnoa_nblk(num->nact, num->trc_order, num->act_order, p), i;
        coeff_t* Rp = out.p_r + oarr_block_index(k, p, 0) * m;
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
// res = scale * arr + shift (shift added to the real block only).
static int dnoa_affine_to(coeff_t scale, const oarr_t* arr, coeff_t shift, oarr_t* res){

    size_t n, x;
    int status = oarr_copy_to(arr, res);

    if (status != DN_OK){
        return status;
    }

    n = (size_t)(1 + sshelp_ndir_total(oarr_nact(res), oarr_trc_order(res))) * oarr_size(res);

    if (scale != 1.0){

        for (x = 0; x < n; x++){
            oarr_data(res)[x] *= scale;
        }

    }

    if (shift != 0.0){

        coeff_t* d = oarr_data(res);
        size_t m = (size_t)oarr_size(res);

        for (x = 0; x < m; x++){
            d[x] += shift;
        }

    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ELEMENTWISE     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarr_sum_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    int status;

    if (arr1 == NULL || arr2 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    // The common case first, one flag test: two canonical roots go straight to the entry check. Strided
    // views of one shape are iterated without packing (dnoa_axpby_views(); 1 = not that case).
    if (!(arr1->flags & arr2->flags & OARR_CANON)){

        status = dnoa_axpby_views(1.0, arr1, 1.0, arr2, res);

        if (status <= 0){
            return status;
        }

    }

    DNOB_IN2B(arr1, arr2, res, oarr_sum_OO_to(c_.in[0], c_.in[1], c_.res, dhl));

    (void)dhl;

    return dnoa_axpby_to(1.0, arr1, 1.0, arr2, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sum_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    // A NULL operand or result is DN_ERR_ARGUMENT, before DNOB_IN1() or the scalar is read.
    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    DNOB_IN1(arr1, res, oarr_sum_oO_to(num, c_.in[0], c_.res, dhl));

    (void)dhl;

    return dnoa_axpby_oO_to(1.0, num, 1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sum_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_sum_rO_to(val, c_.in[0], c_.res, dhl));

    (void)dhl;

    return dnoa_affine_to(1.0, arr1, val, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    int status;

    if (arr1 == NULL || arr2 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    // The common case first, one flag test: two canonical roots go straight to the entry check. Strided
    // views of one shape are iterated without packing (dnoa_axpby_views(); 1 = not that case).
    if (!(arr1->flags & arr2->flags & OARR_CANON)){

        status = dnoa_axpby_views(1.0, arr1, -1.0, arr2, res);

        if (status <= 0){
            return status;
        }

    }

    DNOB_IN2B(arr1, arr2, res, oarr_sub_OO_to(c_.in[0], c_.in[1], c_.res, dhl));

    (void)dhl;

    return dnoa_axpby_to(1.0, arr1, -1.0, arr2, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    // A NULL operand or result is DN_ERR_ARGUMENT, before DNOB_IN1() or the scalar is read.
    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    DNOB_IN1(arr1, res, oarr_sub_oO_to(num, c_.in[0], c_.res, dhl));

    (void)dhl;

    return dnoa_axpby_oO_to(1.0, num, -1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_sub_rO_to(val, c_.in[0], c_.res, dhl));

    (void)dhl;

    return dnoa_affine_to(-1.0, arr1, val, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_Oo_to(const oarr_t* arr1, const otinum_t* num, oarr_t* res, dhelpl_t dhl){

    // A NULL operand or result is DN_ERR_ARGUMENT, before DNOB_IN1() or the scalar is read.
    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    DNOB_IN1(arr1, res, oarr_sub_Oo_to(c_.in[0], num, c_.res, dhl));

    (void)dhl;

    return dnoa_axpby_oO_to(-1.0, num, 1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sub_Or_to(const oarr_t* arr1, coeff_t val, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_sub_Or_to(c_.in[0], val, c_.res, dhl));

    (void)dhl;

    return dnoa_affine_to(1.0, arr1, -val, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_mul_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    DNOB_IN2B(arr1, arr2, res, oarr_mul_OO_to(c_.in[0], c_.in[1], c_.res, dhl));

    bases_t k = dnoa_max_bases(oarr_nact(arr1), oarr_nact(arr2));
    ord_t trc = dnoa_max_ord(oarr_trc_order(arr1), oarr_trc_order(arr2));
    dnoa_out_t out;
    int status;

    if (!dnob_same_shape(arr1, arr2)){
        return DN_ERR_SIZE;
    }

    // The product accumulates while it reads the operands: an aliased result is built locally.
    status = dnoa_out_begin(&out, res, dnoa_aliases(res, arr1) || dnoa_aliases(res, arr2), k, trc,
                            arr1);

    if (status != DN_OK){
        return status;
    }

    if (out.n > 0){

        memset(out.p_r, 0, out.n * sizeof(coeff_t));
        dnok_mul_acc_all(oarr_data(arr1), oarr_nact(arr1), 0, 0, oarr_act_order(arr1), oarr_data(arr2),
                         oarr_nact(arr2), 0,
                         oarr_act_order(arr2), k, trc, oarr_size(arr1), out.p_r, dhl);

    }

    dnoa_out_end(&out, res, dnoa_prod_act(oarr_act_order(arr1), oarr_act_order(arr2), trc));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_mul_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    // A NULL operand or result is DN_ERR_ARGUMENT, before DNOB_IN1() or the scalar is read.
    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    DNOB_IN1(arr1, res, oarr_mul_oO_to(num, c_.in[0], c_.res, dhl));

    bases_t k = dnoa_max_bases(num->nact, oarr_nact(arr1));
    ord_t trc = dnoa_max_ord(num->trc_order, oarr_trc_order(arr1));
    ord_t ntop = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    ndir_t nimag = sshelp_ndir_total(num->nact, ntop);
    coeff_t* C;
    dnoa_out_t out;
    int status;

    // The scalar's coefficients with the real part first, the block order of the kernel (call-local).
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

    status = dnoa_out_begin(&out, res, dnoa_aliases(res, arr1), k, trc, arr1);

    if (status != DN_OK){

        free(C);
        return status;

    }

    if (out.n > 0){

        memset(out.p_r, 0, out.n * sizeof(coeff_t));
        dnok_mul_acc_all(C, num->nact, 1, 0, ntop, oarr_data(arr1), oarr_nact(arr1), 0,
                         oarr_act_order(arr1), k,
                         trc, oarr_size(arr1), out.p_r, dhl);

    }

    free(C);
    dnoa_out_end(&out, res, dnoa_prod_act(ntop, oarr_act_order(arr1), trc));

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_mul_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_mul_rO_to(val, c_.in[0], c_.res, dhl));

    (void)dhl;

    return dnoa_affine_to(val, arr1, 0.0, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    DNOB_IN2B(arr1, arr2, res, oarr_div_OO_to(c_.in[0], c_.in[1], c_.res, dhl));

    oarr_t inv;
    oarr_init_empty(&inv);
    int status;

    if (!dnob_same_shape(arr1, arr2)){
        return DN_ERR_SIZE;
    }

    status = oarr_pow_to(arr2, -1.0, &inv, dhl);

    if (status == DN_OK){
        status = oarr_mul_OO_to(arr1, &inv, res, dhl);
    }

    if (status == DN_OK){
        dnoa_set_act_function(res);
    }

    oarr_free(&inv);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_oO_to(const otinum_t* num, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    // A NULL operand or result is DN_ERR_ARGUMENT, before DNOB_IN1() or the scalar is read.
    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    DNOB_IN1(arr1, res, oarr_div_oO_to(num, c_.in[0], c_.res, dhl));

    oarr_t inv;
    oarr_init_empty(&inv);
    int status = oarr_pow_to(arr1, -1.0, &inv, dhl);

    if (status == DN_OK){
        status = oarr_mul_oO_to(num, &inv, res, dhl);
    }

    if (status == DN_OK){
        dnoa_set_act_function(res);
    }

    oarr_free(&inv);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_rO_to(coeff_t val, const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_div_rO_to(val, c_.in[0], c_.res, dhl));

    int status = oarr_pow_to(arr1, -1.0, res, dhl);

    if (status == DN_OK){
        status = oarr_mul_rO_to(val, res, res, dhl);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_Oo_to(const oarr_t* arr1, const otinum_t* num, oarr_t* res, dhelpl_t dhl){

    // A NULL operand or result is DN_ERR_ARGUMENT, before DNOB_IN1() or the scalar is read.
    if (num == NULL || arr1 == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    DNOB_IN1(arr1, res, oarr_div_Oo_to(c_.in[0], num, c_.res, dhl));

    otinum_t inv = oti_init();
    int status = oti_pow_to(num, -1.0, &inv, dhl);

    if (status == DN_OK){
        status = oarr_mul_oO_to(&inv, arr1, res, dhl);
    }

    if (status == DN_OK){
        dnoa_set_act_function(res);
    }

    oti_free(&inv);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_div_Or_to(const oarr_t* arr1, coeff_t val, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_div_Or_to(c_.in[0], val, c_.res, dhl));

    return oarr_mul_rO_to(1.0 / val, arr1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_neg_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_neg_to(c_.in[0], c_.res, dhl));

    (void)dhl;

    return dnoa_affine_to(-1.0, arr1, 0.0, res);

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

    DNOB_IN1(arr1, res, oarr_feval_to(derivs, c_.in[0], c_.res, dhl));

    bases_t k = oarr_nact(arr1);
    ord_t trc = oarr_trc_order(arr1), act = oarr_act_order(arr1);
    uint64_t m = oarr_size(arr1);
    size_t nw, n;
    coeff_t *W = NULL, *W1, *W2;
    dnoa_out_t out;
    int status;

    // No imaginary part: f(arr) is real, in the input's layout.
    if (k == 0 || act == 0 || trc == 0 || m == 0){

        uint64_t e;

        status = oarr_zeros_nd_to(k, oarr_ndim(arr1), arr1->blocks.shape + 1, ND_LAYOUT_F, trc, res);

        for (e = 0; e < m && status == DN_OK; e++){
            oarr_data(res)[e] = derivs[e];
        }

        return status;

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

    status = dnoa_out_begin(&out, res, dnoa_aliases(res, arr1), k, trc, arr1);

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
// f(arr1) through oarr_feval_to() for a der_r_* function (or der_r_pow when fn is NULL).
static int dnoa_function_to(const oarr_t* arr1, void (*fn)(coeff_t, ord_t, coeff_t*), coeff_t ex,
                            oarr_t* res, dhelpl_t dhl){

    coeff_t* derivs;
    int status = dnoa_derivs(arr1, fn, ex, &derivs);

    if (status == DN_OK){
        status = oarr_feval_to(derivs, arr1, res, dhl);
    }

    free(derivs);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_exp_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_exp_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_exp, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_log_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_log_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_log, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_log10_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_log10_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_log10, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sqrt_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_sqrt_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_sqrt, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_cbrt_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_cbrt_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, NULL, 1.0 / 3.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sin_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_sin_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_sin, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_cos_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_cos_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_cos, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_tan_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_tan_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_tan, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_asin_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_asin_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_asin, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_acos_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_acos_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_acos, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_atan_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_atan_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_atan, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_sinh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_sinh_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_sinh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_cosh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_cosh_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_cosh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_tanh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_tanh_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_tanh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_asinh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_asinh_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_asinh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_acosh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_acosh_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_acosh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_atanh_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_atanh_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_atanh, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_erf_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_erf_to(c_.in[0], c_.res, dhl));

    return dnoa_function_to(arr1, der_r_erf, 0.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_pow_to(const oarr_t* arr1, coeff_t e, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_pow_to(c_.in[0], e, c_.res, dhl));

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
    int status, alias = 0;

    S.sdim   = rdim;
    S.layout = ND_LAYOUT_F;

    for (d = 0; d < rdim; d++){
        S.ext[d] = (uint64_t)rshape[d];
    }

    for (i = 0; i < B->nin; i++){

        alias = alias || res == B->x[i] || dnoa_aliases(res, B->x[i])
                || (res->blocks.buf != NULL && res->blocks.buf == B->x[i]->blocks.buf);

    }

    if (alias){

        oarr_init_empty(&local);
        R = &local;

    }

    status = dnob_result_shape_s(R, nact, &S, trc, NULL);

    if (status != DN_OK){

        if (alias){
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

        if (alias){
            dnob_move(&local, res);
        }

    }

    if (alias){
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
// The 2-D product of a batched matmul.
static int dnoa_core_matmul(const oarr_t* const* x, oarr_t* res, otinum_t* num, const void* arg,
                            dhelpl_t dhl){

    (void)num;
    (void)arg;

    return oarr_matmul_OO_to(x[0], x[1], res, dhl);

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
int oarr_matmul_OO_to(const oarr_t* arr1, const oarr_t* arr2, oarr_t* res, dhelpl_t dhl){

    // Any ranks but 2 and 2: numpy.matmul's rules over the batch axes (7c).
    if (arr1 != NULL && arr2 != NULL && res != NULL && (!dnob_is_matrix(arr1) || !dnob_is_matrix(arr2))){
        return dnoa_matmul_nd(arr1, arr2, res, dhl);
    }

    DNOB_IN2(arr1, arr2, res, oarr_matmul_OO_to(c_.in[0], c_.in[1], c_.res, dhl));

    bases_t k = dnoa_max_bases(oarr_nact(arr1), oarr_nact(arr2));
    ord_t trc = dnoa_max_ord(oarr_trc_order(arr1), oarr_trc_order(arr2)), q;
    ord_t atop = oarr_act_order(arr1), btop = oarr_act_order(arr2);
    uint64_t nrows = oarr_nrows(arr1), ninner = oarr_ncols(arr1), ncols = oarr_ncols(arr2);
    ndir_t maxNq = 0;
    size_t nwork;
    coeff_t* work = NULL;
    dnoa_out_t out;
    int status;

    if (!dnob_is_matrix(arr1) || !dnob_is_matrix(arr2) || oarr_ncols(arr1) != oarr_nrows(arr2)){
        return DN_ERR_SIZE;
    }

    // The kernel's size checks, done before `res` is touched so that an error leaves it unchanged.
    if (nrows > 0 && ncols > 0){

        status = dnok_matmul_fits(oarr_nact(arr2), 0, btop, nrows, ninner, ncols);

        if (status != DN_OK){
            return status;
        }

    }

    // Scratch of one A_i x [order-q blocks of B] product, q >= 1 (identity products need none).
    for (q = 1; q <= btop && atop > 0; q++){

        ndir_t Nq = sshelp_ndir_order(oarr_nact(arr2), q);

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

    status = dnoa_out_begin2(&out, res, dnoa_aliases(res, arr1) || dnoa_aliases(res, arr2), k, trc,
                             nrows, ncols);

    if (status != DN_OK){

        free(work);
        return status;

    }

    if (out.n > 0){

        memset(out.p_r, 0, out.n * sizeof(coeff_t));
        status = dnok_matmul_acc(oarr_data(arr1), oarr_bstride(arr1), oarr_nact(arr1), 0, atop,
                                 oarr_data(arr2), oarr_bstride(arr2), oarr_nact(arr2), 0, btop, k, trc,
                                 nrows, ninner, ncols, 1.0, out.p_r, (int64_t)(nrows * ncols), work, dhl);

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
int oarr_transpose_to(const oarr_t* arr1, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(arr1, res, oarr_transpose_to(c_.in[0], c_.res, dhl));

    bases_t k = oarr_nact(arr1);
    ord_t trc = oarr_trc_order(arr1), act = oarr_act_order(arr1);
    uint64_t nrows = oarr_nrows(arr1), ncols = oarr_ncols(arr1), size = oarr_size(arr1), r, c;
    size_t b, nblocks;
    dnoa_out_t out;
    int status;

    (void)dhl;

    if (!dnob_is_matrix(arr1)){
        return DN_ERR_SIZE;
    }

    status = dnoa_out_begin2(&out, res, dnoa_aliases(res, arr1), k, trc, ncols, nrows);

    if (status != DN_OK){
        return status;
    }

    nblocks = (size > 0) ? out.n / size : 0;

    for (b = 0; b < nblocks; b++){

        const coeff_t* src = oarr_data(arr1) + b * size;
        coeff_t* dst = out.p_r + b * size;

        for (c = 0; c < ncols; c++){

            for (r = 0; r < nrows; r++){
                dst[c + r * ncols] = src[r + c * nrows];
            }

        }

    }

    dnoa_out_end(&out, res, act);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------
