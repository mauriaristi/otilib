/* Phase 9 independent C oracle tests for sparse C interop (PLAN-ndarray.md "Phase 9";
 * PLAN-ndarray-contracts.md sections 4.2, 11.4, 11.9).
 *
 * Written from the specification and headers independently of the implementation. No fork().
 *
 * Covered:
 *   1. Static / compile-time and runtime invariants:
 *      - sizeof(sotinum_t) % sizeof(coeff_t) == 0 (% 8 == 0)
 *      - offsetof(sotinum_t, re) == 0
 *      - OTI_LINALG_ERR_SIZE == OTI_ERR_SIZE
 *      - OTI_LINALG_ERR_MEMORY == OTI_ERR_MEMORY
 *      - OTI_LINALG_ERR_PIVOT == OTI_ERR_PIVOT
 *   2. arrso_*_RO / _OR (sum, sub, mul, div, dotproduct, matmul) in both allocating and _to forms
 *      against C-contiguous, F-contiguous, transposed, sliced/strided (step 2, offset),
 *      negative-stride (reversed), 1-D, 0-D, and empty ndarr_t operands.
 *      Verifies real part AND imaginary orders 1 & 2 against scalar sotinum_t oracle.
 *   3. fearrso_*_RF / _FR / set_R (sum, sub, mul, div, dotproduct, matmul, set_R) against the
 *      same ndarr_t layout variants (allocating and _to forms), verifying every integration point
 *      and imaginary orders 1 & 2.
 *   4. arrso_real_view(const arrso_t* arr, ndarr_t* out):
 *      - nd_validate == OTI_OK, read-only (!(flags & ND_WRITEABLE)), dtype OTI_F64, ndim 2,
 *        shape {nrows, ncols}, buf == NULL (temporary).
 *      - Exact elementwise equality with arr.p_data[j + i*ncols].re.
 *      - Live reflection of mutations to arr.p_data[k].re.
 *      - Empty arrays (0 x 3, 0 x 0, 3 x 0): nd_validate OK and v.data == NULL.
 *   5. arrso_get_im and arrso_get_deriv regression checks (order 1 and order 2, incl. factorial).
 */
#if !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <oti/oti.h>
#include <oti/core/status.h>
#include <oti/real/ndarray/buffer.h>
#include <oti/real/ndarray/create.h>
#include <oti/real/ndarray/views.h>

OTI_ND_STATIC_ASSERT(offsetof(sotinum_t, re) == 0,
                     "sotinum_t.re must be the first field (arrso_real_view)");
OTI_ND_STATIC_ASSERT(sizeof(sotinum_t) % sizeof(coeff_t) == 0,
                     "sizeof(sotinum_t) must be a multiple of 8 (arrso_real_view stride)");
OTI_ND_STATIC_ASSERT(OTI_LINALG_ERR_SIZE == OTI_ERR_SIZE,
                     "OTI_LINALG_ERR_SIZE must alias OTI_ERR_SIZE");
OTI_ND_STATIC_ASSERT(OTI_LINALG_ERR_MEMORY == OTI_ERR_MEMORY,
                     "OTI_LINALG_ERR_MEMORY must alias OTI_ERR_MEMORY");
OTI_ND_STATIC_ASSERT(OTI_LINALG_ERR_PIVOT == OTI_ERR_PIVOT,
                     "OTI_LINALG_ERR_PIVOT must alias OTI_ERR_PIVOT");

static int n_failed = 0;
static dhelpl_t g_dhl;


// *******************************************************************************************************
static void check(int cond, const char* name){

    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int bits_eq(double a, double b){

    uint64_t ua, ub;

    memcpy(&ua, &a, sizeof(ua));
    memcpy(&ub, &b, sizeof(ub));
    return ua == ub;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int approx_eq(double a, double b, double tol){

    if (isnan(a) && isnan(b)){
        return 1;
    }
    if (isinf(a) || isinf(b)){
        return a == b;
    }
    return fabs(a - b) <= tol * fmax(1.0, fmax(fabs(a), fabs(b)));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static double nd_get_2d(const ndarr_t* a, int64_t i, int64_t j){

    const double* p = nd_f64(a);

    if (a->ndim == 0){
        return p[0];
    }
    if (a->ndim == 1){
        return p[i * a->strides[0]];
    }
    return p[i * a->strides[0] + j * a->strides[1]];

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static double nd_get_linear(const ndarr_t* a, uint64_t idx, uint64_t ncols){

    uint64_t i = (ncols > 0) ? idx / ncols : 0;
    uint64_t j = (ncols > 0) ? idx % ncols : 0;

    if (a->ndim == 0){
        return nd_f64(a)[0];
    }
    if (a->ndim == 1){
        return nd_f64(a)[idx * (uint64_t)a->strides[0]];
    }
    return nd_get_2d(a, (int64_t)i, (int64_t)j);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int soti_approx_eq(const sotinum_t* a, const sotinum_t* b, double tol){

    ord_t ord;
    bases_t nb = 2;

    if (!approx_eq(a->re, b->re, tol)){
        return 0;
    }
    for (ord = 1; ord <= 2; ord++){
        ndir_t nd = dhelp_ndirOrder(nb, ord);
        ndir_t idx;
        for (idx = 0; idx < nd; idx++){
            coeff_t va = soti_get_item(idx, ord, (sotinum_t*)a, g_dhl);
            coeff_t vb = soti_get_item(idx, ord, (sotinum_t*)b, g_dhl);
            if (!approx_eq(va, vb, tol)){
                return 0;
            }
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int arrso_approx_eq(const arrso_t* a, const arrso_t* b, double tol){

    uint64_t k;

    if (a->nrows != b->nrows || a->ncols != b->ncols || a->size != b->size){
        return 0;
    }
    for (k = 0; k < a->size; k++){
        if (!soti_approx_eq(&a->p_data[k], &b->p_data[k], tol)){
            return 0;
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int arrso_is_real_zero_im(const arrso_t* a, const ndarr_t* r, double tol){

    uint64_t i, j;
    ord_t ord;

    for (i = 0; i < a->nrows; i++){
        for (j = 0; j < a->ncols; j++){
            const sotinum_t* s = &a->p_data[j + i * a->ncols];
            if (!approx_eq(s->re, nd_get_2d(r, (int64_t)i, (int64_t)j), tol)){
                return 0;
            }
            for (ord = 1; ord <= 2; ord++){
                ndir_t nd = dhelp_ndirOrder(2, ord);
                ndir_t idx;
                for (idx = 0; idx < nd; idx++){
                    if (soti_get_item(idx, ord, (sotinum_t*)s, g_dhl) != 0.0){
                        return 0;
                    }
                }
            }
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static arrso_t make_sparse_mat(uint64_t nrows, uint64_t ncols, ord_t order, double seed){

    arrso_t a = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
    uint64_t i, j;

    for (i = 0; i < nrows; i++){
        for (j = 0; j < ncols; j++){
            double base = seed + 0.5 * (double)(i * ncols + j + 1);
            sotinum_t s = soti_createReal(base, order, g_dhl);
            if (order >= 1){
                soti_set_item(0.25 * (double)(i + 1) + 0.1 * seed, 0, 1, &s, g_dhl); /* e1 */
                soti_set_item(-0.125 * (double)(j + 2), 1, 1, &s, g_dhl);            /* e2 */
            }
            if (order >= 2){
                soti_set_item(0.05 * (double)(i + j + 1), 0, 2, &s, g_dhl);          /* e1^2 */
                soti_set_item(-0.075 * (double)(i + 1), 1, 2, &s, g_dhl);            /* e1*e2 */
                soti_set_item(0.03 * (double)(j + 1), 2, 2, &s, g_dhl);              /* e2^2 */
            }
            arrso_set_item_ij_o(&s, i, j, &a, g_dhl);
            soti_free(&s);
        }
    }
    return a;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void fill_nd_logical(ndarr_t* a, double seed){

    int64_t i, j;
    double* p = nd_f64(a);

    if (a->ndim == 0){
        p[0] = seed + 1.25;
        return;
    }
    if (a->ndim == 1){
        for (i = 0; i < a->shape[0]; i++){
            p[i * a->strides[0]] = seed + 0.75 * (double)(i + 1) + 0.25;
        }
        return;
    }
    for (i = 0; i < a->shape[0]; i++){
        for (j = 0; j < a->shape[1]; j++){
            /* Non-zero values so divisions are always well-conditioned. */
            double v = seed + 0.5 * (double)(i * a->shape[1] + j + 1);
            if (fabs(v) < 0.25){
                v += 1.5;
            }
            p[i * a->strides[0] + j * a->strides[1]] = v;
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// Build a logical (nrows, ncols) ndarr_t with the requested layout variant.
//   kind 0: C-contiguous
//   kind 1: F-contiguous
//   kind 2: transposed view of (ncols, nrows) C-contiguous
//   kind 3: strided slice (step 2, offset 1) of a larger C-contiguous buffer
//   kind 4: negative-stride (reversed on both axes)
// `owner` keeps the backing buffer alive while `view` is a temporary (or retained) descriptor.
static void make_nd_variant(int kind, int64_t nrows, int64_t ncols, double seed,
                            ndarr_t* owner, ndarr_t* view){

    int64_t sh[2] = {nrows, ncols};
    int64_t sh_t[2] = {ncols, nrows};
    int64_t sh_big[2] = {nrows * 2 + 2, ncols * 2 + 3};
    nd_index_t idx[2];

    nd_init_empty(owner);
    nd_init_empty(view);

    if (kind == 0){
        nd_empty(NULL, 2, sh, ND_LAYOUT_C, owner);
        nd_view_index(owner, 0, NULL, view);
    } else if (kind == 1){
        nd_empty(NULL, 2, sh, ND_LAYOUT_F, owner);
        nd_view_index(owner, 0, NULL, view);
    } else if (kind == 2){
        nd_empty(NULL, 2, sh_t, ND_LAYOUT_C, owner);
        nd_view_transpose(owner, 0, NULL, view);
    } else if (kind == 3){
        nd_zeros(NULL, 2, sh_big, ND_LAYOUT_C, owner);
        idx[0].kind = ND_IDX_SLICE;
        idx[0].has = ND_HAS_START | ND_HAS_STOP | ND_HAS_STEP;
        idx[0].start = 1;
        idx[0].stop = 1 + nrows * 2;
        idx[0].step = 2;
        idx[0].arr = NULL;
        idx[1].kind = ND_IDX_SLICE;
        idx[1].has = ND_HAS_START | ND_HAS_STOP | ND_HAS_STEP;
        idx[1].start = 2;
        idx[1].stop = 2 + ncols * 2;
        idx[1].step = 2;
        idx[1].arr = NULL;
        nd_view_index(owner, 2, idx, view);
    } else {
        nd_empty(NULL, 2, sh, ND_LAYOUT_C, owner);
        idx[0].kind = ND_IDX_SLICE;
        idx[0].has = ND_HAS_STEP;
        idx[0].start = 0;
        idx[0].stop = 0;
        idx[0].step = -1;
        idx[0].arr = NULL;
        idx[1] = idx[0];
        nd_view_index(owner, 2, idx, view);
    }
    fill_nd_logical(view, seed);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static const char* kind_name(int kind){

    static const char* names[5] = {"C", "F", "transpose", "strided", "negative"};
    return names[kind];

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_static_and_status_invariants(void){

    check(sizeof(sotinum_t) % sizeof(coeff_t) == 0,
          "invariants: sizeof(sotinum_t) % sizeof(coeff_t) == 0");
    check(sizeof(sotinum_t) % 8 == 0,
          "invariants: sizeof(sotinum_t) % 8 == 0");
    check(offsetof(sotinum_t, re) == 0,
          "invariants: offsetof(sotinum_t, re) == 0");
    check(OTI_LINALG_ERR_SIZE == OTI_ERR_SIZE,
          "invariants: OTI_LINALG_ERR_SIZE == OTI_ERR_SIZE");
    check(OTI_LINALG_ERR_MEMORY == OTI_ERR_MEMORY,
          "invariants: OTI_LINALG_ERR_MEMORY == OTI_ERR_MEMORY");
    check(OTI_LINALG_ERR_PIVOT == OTI_ERR_PIVOT,
          "invariants: OTI_LINALG_ERR_PIVOT == OTI_ERR_PIVOT");

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_arrso_ro_or_layouts(void){

    const uint64_t nrows = 2, ncols = 3, inner = 3, mcols = 2;
    const ord_t order = 2;
    const double tol = 1e-12;
    arrso_t A = make_sparse_mat(nrows, ncols, order, 1.25);
    arrso_t B = make_sparse_mat(inner, mcols, order, 2.0);
    int kind;
    char msg[128];

    for (kind = 0; kind < 5; kind++){
        ndarr_t ownR, R, ownL, L;
        arrso_t ref, res, res_to;
        sotinum_t dp_ref, dp_res, dp_to;
        uint64_t i, j, k;

        make_nd_variant(kind, (int64_t)nrows, (int64_t)ncols, 3.0, &ownR, &R);
        make_nd_variant(kind, (int64_t)ncols, (int64_t)mcols, 1.75, &ownL, &L);

        /* sum_RO / sum_RO_to */
        ref = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double rv = nd_get_2d(&R, (int64_t)i, (int64_t)j);
                sotinum_t s = soti_sum_ro(rv, &A.p_data[j + i * ncols], g_dhl);
                arrso_set_item_ij_o(&s, i, j, &ref, g_dhl);
                soti_free(&s);
            }
        }
        res = arrso_sum_RO(&R, &A, g_dhl);
        res_to = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        arrso_sum_RO_to(&R, &A, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_sum_RO[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        /* sub_RO / sub_OR */
        ref = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double rv = nd_get_2d(&R, (int64_t)i, (int64_t)j);
                sotinum_t s = soti_sub_ro(rv, &A.p_data[j + i * ncols], g_dhl);
                arrso_set_item_ij_o(&s, i, j, &ref, g_dhl);
                soti_free(&s);
            }
        }
        res = arrso_sub_RO(&R, &A, g_dhl);
        res_to = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        arrso_sub_RO_to(&R, &A, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_sub_RO[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        ref = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double rv = nd_get_2d(&R, (int64_t)i, (int64_t)j);
                sotinum_t s = soti_sub_or(&A.p_data[j + i * ncols], rv, g_dhl);
                arrso_set_item_ij_o(&s, i, j, &ref, g_dhl);
                soti_free(&s);
            }
        }
        res = arrso_sub_OR(&A, &R, g_dhl);
        res_to = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        arrso_sub_OR_to(&A, &R, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_sub_OR[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        /* mul_RO */
        ref = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double rv = nd_get_2d(&R, (int64_t)i, (int64_t)j);
                sotinum_t s = soti_mul_ro(rv, &A.p_data[j + i * ncols], g_dhl);
                arrso_set_item_ij_o(&s, i, j, &ref, g_dhl);
                soti_free(&s);
            }
        }
        res = arrso_mul_RO(&R, &A, g_dhl);
        res_to = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        arrso_mul_RO_to(&R, &A, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_mul_RO[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        /* div_RO / div_OR */
        ref = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double rv = nd_get_2d(&R, (int64_t)i, (int64_t)j);
                sotinum_t s = soti_div_ro(rv, &A.p_data[j + i * ncols], g_dhl);
                arrso_set_item_ij_o(&s, i, j, &ref, g_dhl);
                soti_free(&s);
            }
        }
        res = arrso_div_RO(&R, &A, g_dhl);
        res_to = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        arrso_div_RO_to(&R, &A, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_div_RO[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        ref = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double rv = nd_get_2d(&R, (int64_t)i, (int64_t)j);
                sotinum_t s = soti_div_or(&A.p_data[j + i * ncols], rv, g_dhl);
                arrso_set_item_ij_o(&s, i, j, &ref, g_dhl);
                soti_free(&s);
            }
        }
        res = arrso_div_OR(&A, &R, g_dhl);
        res_to = arrso_zeros_bases(nrows, ncols, 2, order, g_dhl);
        arrso_div_OR_to(&A, &R, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_div_OR[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        /* dotproduct_RO / _to */
        dp_ref = soti_createReal(0.0, order, g_dhl);
        for (k = 0; k < A.size; k++){
            double rv = nd_get_linear(&R, k, ncols);
            sotinum_t prod = soti_mul_ro(rv, &A.p_data[k], g_dhl);
            sotinum_t next = soti_sum_oo(&dp_ref, &prod, g_dhl);
            soti_free(&prod);
            soti_free(&dp_ref);
            dp_ref = next;
        }
        dp_res = arrso_dotproduct_RO(&R, &A, g_dhl);
        dp_to = soti_createReal(0.0, order, g_dhl);
        arrso_dotproduct_RO_to(&R, &A, &dp_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_dotproduct_RO[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(soti_approx_eq(&dp_res, &dp_ref, tol) && soti_approx_eq(&dp_to, &dp_ref, tol), msg);
        soti_free(&dp_ref); soti_free(&dp_res); soti_free(&dp_to);

        /* matmul_OR: A (2x3) @ L (3x2) -> (2x2) */
        ref = arrso_zeros_bases(nrows, mcols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < mcols; j++){
                sotinum_t acc = soti_createReal(0.0, order, g_dhl);
                for (k = 0; k < ncols; k++){
                    double rv = nd_get_2d(&L, (int64_t)k, (int64_t)j);
                    sotinum_t prod = soti_mul_ro(rv, &A.p_data[k + i * ncols], g_dhl);
                    sotinum_t next = soti_sum_oo(&acc, &prod, g_dhl);
                    soti_free(&prod);
                    soti_free(&acc);
                    acc = next;
                }
                arrso_set_item_ij_o(&acc, i, j, &ref, g_dhl);
                soti_free(&acc);
            }
        }
        res = arrso_matmul_OR(&A, &L, g_dhl);
        res_to = arrso_zeros_bases(nrows, mcols, 2, order, g_dhl);
        arrso_matmul_OR_to(&A, &L, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_matmul_OR[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        /* matmul_RO: R (2x3) @ B (3x2) -> (2x2) */
        ref = arrso_zeros_bases(nrows, mcols, 2, order, g_dhl);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < mcols; j++){
                sotinum_t acc = soti_createReal(0.0, order, g_dhl);
                for (k = 0; k < ncols; k++){
                    double rv = nd_get_2d(&R, (int64_t)i, (int64_t)k);
                    sotinum_t prod = soti_mul_ro(rv, &B.p_data[j + k * mcols], g_dhl);
                    sotinum_t next = soti_sum_oo(&acc, &prod, g_dhl);
                    soti_free(&prod);
                    soti_free(&acc);
                    acc = next;
                }
                arrso_set_item_ij_o(&acc, i, j, &ref, g_dhl);
                soti_free(&acc);
            }
        }
        res = arrso_matmul_RO(&R, &B, g_dhl);
        res_to = arrso_zeros_bases(nrows, mcols, 2, order, g_dhl);
        arrso_matmul_RO_to(&R, &B, &res_to, g_dhl);
        snprintf(msg, sizeof(msg), "arrso_matmul_RO[%s] matches scalar oracle (orders 0..2)", kind_name(kind));
        check(arrso_approx_eq(&res, &ref, tol) && arrso_approx_eq(&res_to, &ref, tol), msg);
        arrso_free(&ref); arrso_free(&res); arrso_free(&res_to);

        nd_release(&ownR);
        nd_release(&ownL);
    }

    /* 1-D (4,) compatible with 4x1 arrso */
    {
        int64_t sh1[1] = {4};
        ndarr_t v1;
        arrso_t col = make_sparse_mat(4, 1, 2, 1.0);
        arrso_t res, ref;
        uint64_t i;

        nd_init_empty(&v1);
        nd_empty(NULL, 1, sh1, ND_LAYOUT_C, &v1);
        fill_nd_logical(&v1, 2.0);
        ref = arrso_zeros_bases(4, 1, 2, 2, g_dhl);
        for (i = 0; i < 4; i++){
            sotinum_t s = soti_sum_ro(nd_f64(&v1)[i], &col.p_data[i], g_dhl);
            arrso_set_item_ij_o(&s, i, 0, &ref, g_dhl);
            soti_free(&s);
        }
        res = arrso_sum_RO(&v1, &col, g_dhl);
        check(arrso_approx_eq(&res, &ref, tol), "arrso_sum_RO: 1-D (4,) with 4x1 arrso");
        arrso_free(&res); arrso_free(&ref); arrso_free(&col);
        nd_release(&v1);
    }

    /* 0-D () compatible with 1x1 arrso */
    {
        ndarr_t s0;
        arrso_t a11 = make_sparse_mat(1, 1, 2, 2.5);
        arrso_t res, ref;
        sotinum_t expected;

        nd_init_empty(&s0);
        nd_full(NULL, 0, NULL, 3.0, ND_LAYOUT_C, &s0);
        ref = arrso_zeros_bases(1, 1, 2, 2, g_dhl);
        expected = soti_mul_ro(3.0, &a11.p_data[0], g_dhl);
        arrso_set_item_ij_o(&expected, 0, 0, &ref, g_dhl);
        res = arrso_mul_RO(&s0, &a11, g_dhl);
        check(arrso_approx_eq(&res, &ref, tol), "arrso_mul_RO: 0-D () with 1x1 arrso");
        soti_free(&expected);
        arrso_free(&res); arrso_free(&ref); arrso_free(&a11);
        nd_release(&s0);
    }

    /* Empty ndarr_t (0x3 and 3x0) */
    {
        int64_t sh03[2] = {0, 3};
        int64_t sh30[2] = {3, 0};
        ndarr_t e03, e30;
        arrso_t a03 = arrso_zeros_bases(0, 3, 2, 1, g_dhl);
        arrso_t a30 = arrso_zeros_bases(3, 0, 2, 1, g_dhl);
        arrso_t res03, res30;

        nd_init_empty(&e03);
        nd_init_empty(&e30);
        nd_zeros(NULL, 2, sh03, ND_LAYOUT_C, &e03);
        nd_zeros(NULL, 2, sh30, ND_LAYOUT_C, &e30);
        res03 = arrso_sum_RO(&e03, &a03, g_dhl);
        res30 = arrso_sub_OR(&a30, &e30, g_dhl);
        check(res03.nrows == 0 && res03.ncols == 3 && res03.size == 0,
              "arrso_sum_RO: empty 0x3");
        check(res30.nrows == 3 && res30.ncols == 0 && res30.size == 0,
              "arrso_sub_OR: empty 3x0");
        arrso_free(&res03); arrso_free(&res30);
        arrso_free(&a03); arrso_free(&a30);
        nd_release(&e03); nd_release(&e30);
    }

    arrso_free(&A);
    arrso_free(&B);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_fearrso_rf_fr_layouts(void){

    const uint64_t nrows = 2, ncols = 3, mcols = 2, nip = 3;
    const ord_t order = 2;
    const double tol = 1e-12;
    fearrso_t F = fearrso_zeros_bases(nrows, ncols, nip, 2, order, g_dhl);
    fearrso_t G = fearrso_zeros_bases(ncols, mcols, nip, 2, order, g_dhl);
    uint64_t ip;
    int kind;
    char msg[128];

    for (ip = 0; ip < nip; ip++){
        arrso_t p = make_sparse_mat(nrows, ncols, order, 1.0 + 0.5 * (double)ip);
        arrso_t q = make_sparse_mat(ncols, mcols, order, 2.0 + 0.25 * (double)ip);
        arrso_copy_to(&p, &F.p_data[ip], g_dhl);
        arrso_copy_to(&q, &G.p_data[ip], g_dhl);
        arrso_free(&p);
        arrso_free(&q);
    }

    for (kind = 0; kind < 5; kind++){
        ndarr_t ownR, R, ownL, L;
        fearrso_t res, res_to, dst;
        fesoti_t dp_res, dp_to;
        int ok;

        make_nd_variant(kind, (int64_t)nrows, (int64_t)ncols, 2.5, &ownR, &R);
        make_nd_variant(kind, (int64_t)ncols, (int64_t)mcols, 1.5, &ownL, &L);

        /* set_R */
        dst = fearrso_zeros_bases(nrows, ncols, nip, 2, order, g_dhl);
        fearrso_set_R(&R, &dst, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t slice = fearrso_get_item_k(&dst, ip, g_dhl);
            ok = arrso_is_real_zero_im(&slice, &R, tol);
            arrso_free(&slice);
        }
        snprintf(msg, sizeof(msg), "fearrso_set_R[%s] copies values and zeroes imag parts", kind_name(kind));
        check(ok, msg);
        fearrso_free(&dst);

        /* sum_RF */
        res = fearrso_sum_RF(&R, &F, g_dhl);
        res_to = fearrso_zeros_bases(nrows, ncols, nip, 2, order, g_dhl);
        fearrso_sum_RF_to(&R, &F, &res_to, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t fk = fearrso_get_item_k(&F, ip, g_dhl);
            arrso_t ref = arrso_sum_RO(&R, &fk, g_dhl);
            arrso_t rk = fearrso_get_item_k(&res, ip, g_dhl);
            arrso_t rkt = fearrso_get_item_k(&res_to, ip, g_dhl);
            ok = arrso_approx_eq(&rk, &ref, tol) && arrso_approx_eq(&rkt, &ref, tol);
            arrso_free(&fk); arrso_free(&ref); arrso_free(&rk); arrso_free(&rkt);
        }
        snprintf(msg, sizeof(msg), "fearrso_sum_RF[%s] matches per-point arrso_sum_RO", kind_name(kind));
        check(ok, msg);
        fearrso_free(&res); fearrso_free(&res_to);

        /* sub_RF / sub_FR */
        res = fearrso_sub_RF(&R, &F, g_dhl);
        res_to = fearrso_sub_FR(&F, &R, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t fk = fearrso_get_item_k(&F, ip, g_dhl);
            arrso_t ref_rf = arrso_sub_RO(&R, &fk, g_dhl);
            arrso_t ref_fr = arrso_sub_OR(&fk, &R, g_dhl);
            arrso_t rk = fearrso_get_item_k(&res, ip, g_dhl);
            arrso_t rkt = fearrso_get_item_k(&res_to, ip, g_dhl);
            ok = arrso_approx_eq(&rk, &ref_rf, tol) && arrso_approx_eq(&rkt, &ref_fr, tol);
            arrso_free(&fk); arrso_free(&ref_rf); arrso_free(&ref_fr);
            arrso_free(&rk); arrso_free(&rkt);
        }
        snprintf(msg, sizeof(msg), "fearrso_sub_RF/FR[%s] match per-point oracle", kind_name(kind));
        check(ok, msg);
        fearrso_free(&res); fearrso_free(&res_to);

        /* mul_RF */
        res = fearrso_mul_RF(&R, &F, g_dhl);
        res_to = fearrso_zeros_bases(nrows, ncols, nip, 2, order, g_dhl);
        fearrso_mul_RF_to(&R, &F, &res_to, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t fk = fearrso_get_item_k(&F, ip, g_dhl);
            arrso_t ref = arrso_mul_RO(&R, &fk, g_dhl);
            arrso_t rk = fearrso_get_item_k(&res, ip, g_dhl);
            arrso_t rkt = fearrso_get_item_k(&res_to, ip, g_dhl);
            ok = arrso_approx_eq(&rk, &ref, tol) && arrso_approx_eq(&rkt, &ref, tol);
            arrso_free(&fk); arrso_free(&ref); arrso_free(&rk); arrso_free(&rkt);
        }
        snprintf(msg, sizeof(msg), "fearrso_mul_RF[%s] matches per-point oracle", kind_name(kind));
        check(ok, msg);
        fearrso_free(&res); fearrso_free(&res_to);

        /* div_RF / div_FR */
        res = fearrso_div_RF(&R, &F, g_dhl);
        res_to = fearrso_div_FR(&F, &R, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t fk = fearrso_get_item_k(&F, ip, g_dhl);
            arrso_t ref_rf = arrso_div_RO(&R, &fk, g_dhl);
            arrso_t ref_fr = arrso_div_OR(&fk, &R, g_dhl);
            arrso_t rk = fearrso_get_item_k(&res, ip, g_dhl);
            arrso_t rkt = fearrso_get_item_k(&res_to, ip, g_dhl);
            ok = arrso_approx_eq(&rk, &ref_rf, tol) && arrso_approx_eq(&rkt, &ref_fr, tol);
            arrso_free(&fk); arrso_free(&ref_rf); arrso_free(&ref_fr);
            arrso_free(&rk); arrso_free(&rkt);
        }
        snprintf(msg, sizeof(msg), "fearrso_div_RF/FR[%s] match per-point oracle", kind_name(kind));
        check(ok, msg);
        fearrso_free(&res); fearrso_free(&res_to);

        /* dotproduct_RF */
        dp_res = fearrso_dotproduct_RF(&R, &F, g_dhl);
        dp_to = fesoti_zeros_bases(nip, 2, order, g_dhl);
        fearrso_dotproduct_RF_to(&R, &F, &dp_to, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t fk = fearrso_get_item_k(&F, ip, g_dhl);
            sotinum_t ref = arrso_dotproduct_RO(&R, &fk, g_dhl);
            sotinum_t pk = fesoti_get_item_k(&dp_res, ip, g_dhl);
            sotinum_t pkt = fesoti_get_item_k(&dp_to, ip, g_dhl);
            ok = soti_approx_eq(&pk, &ref, tol) && soti_approx_eq(&pkt, &ref, tol);
            arrso_free(&fk); soti_free(&ref); soti_free(&pk); soti_free(&pkt);
        }
        snprintf(msg, sizeof(msg), "fearrso_dotproduct_RF[%s] matches per-point oracle", kind_name(kind));
        check(ok, msg);
        fesoti_free(&dp_res); fesoti_free(&dp_to);

        /* matmul_RF: R (2x3) @ G (3x2, nip=3) */
        res = fearrso_matmul_RF(&R, &G, g_dhl);
        res_to = fearrso_zeros_bases(nrows, mcols, nip, 2, order, g_dhl);
        fearrso_matmul_RF_to(&R, &G, &res_to, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t gk = fearrso_get_item_k(&G, ip, g_dhl);
            arrso_t ref = arrso_matmul_RO(&R, &gk, g_dhl);
            arrso_t rk = fearrso_get_item_k(&res, ip, g_dhl);
            arrso_t rkt = fearrso_get_item_k(&res_to, ip, g_dhl);
            ok = arrso_approx_eq(&rk, &ref, tol) && arrso_approx_eq(&rkt, &ref, tol);
            arrso_free(&gk); arrso_free(&ref); arrso_free(&rk); arrso_free(&rkt);
        }
        snprintf(msg, sizeof(msg), "fearrso_matmul_RF[%s] matches per-point oracle", kind_name(kind));
        check(ok, msg);
        fearrso_free(&res); fearrso_free(&res_to);

        /* matmul_FR: F (2x3, nip=3) @ L (3x2) */
        res = fearrso_matmul_FR(&F, &L, g_dhl);
        res_to = fearrso_zeros_bases(nrows, mcols, nip, 2, order, g_dhl);
        fearrso_matmul_FR_to(&F, &L, &res_to, g_dhl);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t fk = fearrso_get_item_k(&F, ip, g_dhl);
            arrso_t ref = arrso_matmul_OR(&fk, &L, g_dhl);
            arrso_t rk = fearrso_get_item_k(&res, ip, g_dhl);
            arrso_t rkt = fearrso_get_item_k(&res_to, ip, g_dhl);
            ok = arrso_approx_eq(&rk, &ref, tol) && arrso_approx_eq(&rkt, &ref, tol);
            arrso_free(&fk); arrso_free(&ref); arrso_free(&rk); arrso_free(&rkt);
        }
        snprintf(msg, sizeof(msg), "fearrso_matmul_FR[%s] matches per-point oracle", kind_name(kind));
        check(ok, msg);
        fearrso_free(&res); fearrso_free(&res_to);

        nd_release(&ownR);
        nd_release(&ownL);
    }

    fearrso_free(&F);
    fearrso_free(&G);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_arrso_real_view(void){

    arrso_t a = make_sparse_mat(3, 4, 2, -2.0);
    ndarr_t v;
    int st, ok;
    uint64_t i, j;

    nd_init_empty(&v);
    st = arrso_real_view(&a, &v);
    check(st == OTI_OK, "arrso_real_view: returns OTI_OK");
    check(nd_validate(&v, NULL, NULL, 0) == OTI_OK, "arrso_real_view: nd_validate == OTI_OK");
    check(!(v.flags & ND_WRITEABLE), "arrso_real_view: read-only (!(flags & ND_WRITEABLE))");
    check(v.dtype == OTI_F64 && v.ndim == 2 && v.shape[0] == 3 && v.shape[1] == 4
          && v.buf == NULL,
          "arrso_real_view: dtype F64, ndim 2, shape {3,4}, buf == NULL (temporary)");

    ok = 1;
    for (i = 0; i < 3 && ok; i++){
        for (j = 0; j < 4 && ok; j++){
            double got = nd_get_2d(&v, (int64_t)i, (int64_t)j);
            double want = a.p_data[j + i * 4].re;
            ok = bits_eq(got, want);
        }
    }
    check(ok, "arrso_real_view: exact bit-for-bit equality with p_data[j + i*ncols].re");

    /* Live reflection: mutating arr.p_data[k].re is immediately visible through v. */
    a.p_data[0].re = 123.5;
    a.p_data[7].re = -456.25;
    a.p_data[11].re = 789.125;
    check(bits_eq(nd_get_2d(&v, 0, 0), 123.5)
          && bits_eq(nd_get_2d(&v, 1, 3), -456.25)
          && bits_eq(nd_get_2d(&v, 2, 3), 789.125),
          "arrso_real_view: live reflection of mutations to p_data[k].re");

    /* Empty arrays: 0x3, 0x0, 3x0 */
    {
        static const uint64_t empty_shapes[3][2] = {{0, 3}, {0, 0}, {3, 0}};
        int s;
        for (s = 0; s < 3; s++){
            arrso_t e = arrso_zeros_bases(empty_shapes[s][0], empty_shapes[s][1], 2, 1, g_dhl);
            ndarr_t ev;
            char msg[96];

            nd_init_empty(&ev);
            st = arrso_real_view(&e, &ev);
            snprintf(msg, sizeof(msg), "arrso_real_view: empty %llux%llu valid, data == NULL",
                     (unsigned long long)empty_shapes[s][0],
                     (unsigned long long)empty_shapes[s][1]);
            check(st == OTI_OK && nd_validate(&ev, NULL, NULL, 0) == OTI_OK
                  && ev.ndim == 2
                  && ev.shape[0] == (int64_t)empty_shapes[s][0]
                  && ev.shape[1] == (int64_t)empty_shapes[s][1]
                  && ev.data == NULL && !(ev.flags & ND_WRITEABLE) && ev.buf == NULL,
                  msg);
            arrso_free(&e);
        }
    }

    arrso_free(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_arrso_get_im_and_deriv(void){

    arrso_t a = make_sparse_mat(2, 3, 2, 1.0);
    darr_t im1 = arrso_get_im(0, 1, &a, g_dhl);       /* e1 */
    darr_t dv1 = arrso_get_deriv(0, 1, &a, g_dhl);    /* d/de1 == 1! * im1 */
    darr_t im2 = arrso_get_im(0, 2, &a, g_dhl);       /* e1^2 */
    darr_t dv2 = arrso_get_deriv(0, 2, &a, g_dhl);    /* d^2/de1^2 == 2! * im2 */
    darr_t im12 = arrso_get_im(1, 2, &a, g_dhl);      /* e1*e2 */
    darr_t dv12 = arrso_get_deriv(1, 2, &a, g_dhl);   /* d^2/(de1 de2) == 1!1! * im12 */
    uint64_t i, j;
    int ok_im = 1, ok_dv = 1;

    for (i = 0; i < 2; i++){
        for (j = 0; j < 3; j++){
            uint64_t k = j + i * 3;
            sotinum_t* s = &a.p_data[k];
            double e1 = soti_get_item(0, 1, s, g_dhl);
            double e11 = soti_get_item(0, 2, s, g_dhl);
            double e12 = soti_get_item(1, 2, s, g_dhl);
            if (!bits_eq(im1.p_data[k], e1) || !bits_eq(im2.p_data[k], e11)
                || !bits_eq(im12.p_data[k], e12)){
                ok_im = 0;
            }
            if (!approx_eq(dv1.p_data[k], e1, 1e-15)
                || !approx_eq(dv2.p_data[k], 2.0 * e11, 1e-15)
                || !approx_eq(dv12.p_data[k], e12, 1e-15)){
                ok_dv = 0;
            }
        }
    }
    check(ok_im && im1.nrows == 2 && im1.ncols == 3, "arrso_get_im: order 1 & 2 exact");
    check(ok_dv && dv2.nrows == 2 && dv2.ncols == 3, "arrso_get_deriv: order 1 & 2 incl. 2! factor");

    darr_free(&im1); darr_free(&dv1);
    darr_free(&im2); darr_free(&dv2);
    darr_free(&im12); darr_free(&dv12);
    arrso_free(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_m1_regressions(void){

    const double tol = 1e-12;
    const uint64_t n = 3;
    int ok;
    uint64_t i, j, ip;

    /* arrso_sum_RO_to with transposed arrso_real_view self-alias: (A.real.T, A, out=A) */
    {
        arrso_t A = make_sparse_mat(n, n, 2, 1.5);
        arrso_t A_copy = arrso_copy(&A, g_dhl);
        ndarr_t v, vT;

        nd_init_empty(&v);
        nd_init_empty(&vT);
        arrso_real_view(&A, &v);
        nd_view_transpose(&v, 0, NULL, &vT);
        arrso_sum_RO_to(&vT, &A, &A, g_dhl);

        ok = 1;
        for (i = 0; i < n && ok; i++){
            for (j = 0; j < n && ok; j++){
                double want_re = A_copy.p_data[j + i * n].re + A_copy.p_data[i + j * n].re;
                sotinum_t want = soti_sum_ro(A_copy.p_data[i + j * n].re,
                                             &A_copy.p_data[j + i * n], g_dhl);
                ok = approx_eq(A.p_data[j + i * n].re, want_re, tol)
                     && soti_approx_eq(&A.p_data[j + i * n], &want, tol);
                soti_free(&want);
            }
        }
        check(ok, "m1: arrso_sum_RO_to(A.real.T, A, out=A) transposed self-alias");
        arrso_free(&A_copy);
        arrso_free(&A);
    }

    /* fearrso_set_R with transposed self-alias (res.p_data[0] real view transposed) */
    {
        const uint64_t nip = 3;
        fearrso_t F = fearrso_zeros_bases(2, 2, nip, 2, 2, g_dhl);
        arrso_t p0, orig0;
        ndarr_t v, vT;

        for (ip = 0; ip < nip; ip++){
            arrso_t m = make_sparse_mat(2, 2, 2, 1.0 + 0.5 * (double)ip);
            arrso_copy_to(&m, &F.p_data[ip], g_dhl);
            arrso_free(&m);
        }
        p0 = F.p_data[0];
        orig0 = arrso_copy(&p0, g_dhl);
        nd_init_empty(&v);
        nd_init_empty(&vT);
        arrso_real_view(&F.p_data[0], &v);
        nd_view_transpose(&v, 0, NULL, &vT);
        fearrso_set_R(&vT, &F, g_dhl);

        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            arrso_t fk = fearrso_get_item_k(&F, ip, g_dhl);
            for (i = 0; i < 2 && ok; i++){
                for (j = 0; j < 2 && ok; j++){
                    double want_re = orig0.p_data[i + j * 2].re;
                    ok = approx_eq(fk.p_data[j + i * 2].re, want_re, tol);
                }
            }
            arrso_free(&fk);
        }
        check(ok, "m1: fearrso_set_R with transposed self-alias of res.p_data[0]");
        arrso_free(&orig0);
        fearrso_free(&F);
    }

    /* fearrso_set_R with NULL res must not crash */
    {
        int64_t sh[2] = {2, 2};
        ndarr_t R;

        nd_init_empty(&R);
        nd_ones(NULL, 2, sh, ND_LAYOUT_C, &R);
        fearrso_set_R(&R, NULL, g_dhl);
        nd_release(&R);
        check(1, "m1: fearrso_set_R(&R, NULL, g_dhl) does not crash");
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load(NULL, &g_dhl);

    test_static_and_status_invariants();
    test_arrso_ro_or_layouts();
    test_fearrso_rf_fr_layouts();
    test_arrso_real_view();
    test_arrso_get_im_and_deriv();
    test_m1_regressions();

    dhelp_free(&g_dhl);

    printf("\nSummary: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
