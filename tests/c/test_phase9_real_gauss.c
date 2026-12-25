/* Phase 9 independent C oracle tests for real Gauss types (fednum_t, fedarr_t) on ndarr_t
 * and C elemd_t lifecycle (PLAN-ndarray.md "Phase 9"; PLAN-ndarray-contracts.md section 11.8).
 *
 * Written from the specification and headers independently of the implementation. No fork().
 *
 * Covered:
 *   1. Layout contracts (11.8):
 *      - fednum_t: fednum_nip(&f), fednum_data(&f), f.nd.ndim == 1, f.nd.shape[0] == nip,
 *        f.nd.dtype == OTI_F64.
 *      - fedarr_t: fedarr_nip(&g), fedarr_nrows(&g), fedarr_ncols(&g), fedarr_size(&g),
 *        fedarr_data(&g), g.nd.ndim == 3, g.nd.shape == {nip, nrows, ncols},
 *        g.nd.flags & ND_F_CONTIG, g.nd.strides == {1, nip, nip * nrows} (points fastest).
 *   2. Full fednum_t API: init, init_empty, zeros, createEmpty, empty_like, copy, copy_to,
 *      set_r, set_f, set_item_k_r, get_item_k, get_item_k_to, neg, sum/sub/mul/div (ff/rf/fr),
 *      math functions (sin, cos, tan, asin, acos, atan, sinh, cosh, tanh, asinh, acosh, atanh,
 *      exp, log, log10, logb, sqrt, cbrt, pow, erf), integrate / integrate_f / integrate_r, free.
 *   3. Full fedarr_t API: init, init_empty, zeros, ones, eye, createEmpty, copy, copy_to,
 *      get_item_ijk / _to, get_item_ij / _to, get_item_k / _to, get_slice / _to,
 *      set_item_ijk_r, set_item_ij_r, set_item_ij_f, set_item_k_r, set_item_k_R,
 *      set_slice_r/f/R/F, set_r/f/R/F, neg, sum/sub/mul/div (FF, fF, Ff, RF, FR, rF, Fr),
 *      dotproduct (FF, RF), matmul (FF, RF, FR), det / det_to (n = 1..5 incl. pivoted 4x4 & 5x5
 *      with exact analytical determinants), invert / invert_to (n = 1..5, A * A^-1 == I at every ip),
 *      transpose / transpose_to, norm, pnorm, integrate / integrate_to, math functions, free.
 *   4. Real-array operands (_RF, _FR, set_R, set_item_k_R, set_slice_R) with C-order, F-order,
 *      transposed, strided, and negative-stride ndarr_t views.
 *   5. Aliasing tests: sum_FF_to(&a, &b, &a), sub_FF_to(&a, &b, &a), mul_FF_to(&a, &b, &a),
 *      matmul_FF_to(&a, &b, &a), transpose_to(&a, &a) (square), invert_to(&a, &a).
 *   6. C elemd_t lifecycle: init, start, allocate, end, re-allocate, free for elLine,
 *      elTriangle, elQuadrangle across multiple integration orders; verify xi.nd and
 *      p_evalBasis[d].nd layouts and weight sums (2.0, 0.5, 4.0).
 */
#if !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <oti/oti.h>
#include <oti/real/ndarray/buffer.h>
#include <oti/real/ndarray/create.h>
#include <oti/real/ndarray/views.h>

static int n_failed = 0;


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

    return nd_get_2d(a, (int64_t)i, (int64_t)j);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void make_nd_variant(int kind, int64_t nrows, int64_t ncols, double seed,
                            ndarr_t* owner, ndarr_t* view){

    int64_t sh[2] = {nrows, ncols};
    int64_t sh_t[2] = {ncols, nrows};
    int64_t sh_big[2] = {nrows * 2 + 2, ncols * 2 + 3};
    nd_index_t idx[2];
    int64_t i, j;
    double* p;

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

    p = nd_f64(view);
    for (i = 0; i < nrows; i++){
        for (j = 0; j < ncols; j++){
            double v = seed + 0.5 * (double)(i * ncols + j + 1);
            if (fabs(v) < 0.25){
                v += 1.5;
            }
            p[i * view->strides[0] + j * view->strides[1]] = v;
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static const char* kind_name(int kind){

    static const char* names[5] = {"C", "F", "transpose", "strided", "negative"};
    return names[kind];

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int check_fednum_layout(const fednum_t* f, uint64_t nip){

    return fednum_nip(f) == nip
           && f->nd.ndim == 1
           && f->nd.shape[0] == (int64_t)nip
           && f->nd.dtype == OTI_F64
           && (nip == 0 || fednum_data(f) != NULL)
           && nd_validate(&f->nd, NULL, NULL, 0) == OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int check_fedarr_layout(const fedarr_t* g, uint64_t nrows, uint64_t ncols, uint64_t nip){

    uint64_t sz = nrows * ncols;

    return fedarr_nip(g) == nip
           && fedarr_nrows(g) == nrows
           && fedarr_ncols(g) == ncols
           && fedarr_size(g) == sz
           && g->nd.ndim == 3
           && g->nd.shape[0] == (int64_t)nip
           && g->nd.shape[1] == (int64_t)nrows
           && g->nd.shape[2] == (int64_t)ncols
           && g->nd.dtype == OTI_F64
           && (g->nd.flags & ND_F_CONTIG) != 0
           && (sz * nip == 0
               || (g->nd.strides[0] == 1
                   && g->nd.strides[1] == (int64_t)nip
                   && g->nd.strides[2] == (int64_t)(nip * nrows)
                   && fedarr_data(g) != NULL))
           && nd_validate(&g->nd, NULL, NULL, 0) == OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// Build a dense, well-conditioned n x n matrix with known EXACT determinant via A = P * L * U.
// Swapping rows 0 and 2 (for n >= 3) forces partial pivoting and flips the determinant sign to -1.
static double fill_known_matrix(fedarr_t* g, uint64_t ip, uint64_t n, double scale){

    double L[5][5], U[5][5], A[5][5];
    uint64_t i, j, k;
    double det = 1.0;

    for (i = 0; i < n; i++){
        for (j = 0; j < n; j++){
            L[i][j] = (i == j) ? 1.0 : ((i > j) ? (0.25 * (double)((i + j) % 3 + 1)) : 0.0);
            if (i == j){
                double d = scale * (double)(i + 1) + 0.5 * (double)(ip + 1);
                U[i][j] = (i % 2 == 1) ? -d : d;
                det *= U[i][j];
            } else if (i < j){
                U[i][j] = 0.3 * (double)((i * 2 + j + ip) % 5 + 1);
            } else {
                U[i][j] = 0.0;
            }
        }
    }
    for (i = 0; i < n; i++){
        for (j = 0; j < n; j++){
            double s = 0.0;
            for (k = 0; k < n; k++){
                s += L[i][k] * U[k][j];
            }
            A[i][j] = s;
        }
    }
    if (n >= 3){
        for (j = 0; j < n; j++){
            double tmp = A[0][j];
            A[0][j] = A[2][j];
            A[2][j] = tmp;
        }
        det = -det;
    }
    for (i = 0; i < n; i++){
        for (j = 0; j < n; j++){
            fedarr_set_item_ijk_r(A[i][j], i, j, ip, g);
        }
    }
    return det;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_layouts_and_accessors(void){

    fednum_t f0, f;
    fedarr_t g0, g;

    f0 = fednum_init();
    fednum_init_empty(&f);
    f = fednum_zeros(5);
    check(check_fednum_layout(&f, 5), "fednum_t layout: ndim=1, shape={5}, dtype=OTI_F64, validated");

    g0 = fedarr_init();
    fedarr_init_empty(&g);
    g = fedarr_zeros(3, 4, 5);
    check(check_fedarr_layout(&g, 3, 4, 5),
          "fedarr_t layout: ndim=3, shape={5,3,4}, F-contig, strides={1,5,15} (points fastest)");

    /* Direct raw buffer layout check: entry (i, j, k) lives at data[k + nip*(i + nrows*j)]. */
    fedarr_set_item_ijk_r(42.5, 2, 3, 4, &g);
    fedarr_set_item_ijk_r(-7.25, 1, 0, 2, &g);
    check(fedarr_data(&g)[4 + 5 * (2 + 3 * 3)] == 42.5
          && fedarr_data(&g)[2 + 5 * (1 + 3 * 0)] == -7.25,
          "fedarr_t raw storage order: data[k + nip*(i + nrows*j)]");

    /* Empty (0x4, 3x0, 0x0) */
    {
        fedarr_t e1 = fedarr_zeros(0, 4, 3);
        fedarr_t e2 = fedarr_zeros(3, 0, 3);
        fedarr_t e3 = fedarr_zeros(0, 0, 2);
        check(check_fedarr_layout(&e1, 0, 4, 3)
              && check_fedarr_layout(&e2, 3, 0, 3)
              && check_fedarr_layout(&e3, 0, 0, 2),
              "fedarr_t layout: empty shapes valid");
        fedarr_free(&e1); fedarr_free(&e2); fedarr_free(&e3);
    }

    (void)f0;
    (void)g0;
    fednum_free(&f);
    fedarr_free(&g);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_fednum_api(void){

    const uint64_t nip = 4;
    const double tol = 1e-12;
    fednum_t a = fednum_zeros(nip);
    fednum_t b = fednum_createEmpty(nip);
    fednum_t c = fednum_empty_like(&a);
    fednum_t w = fednum_zeros(nip);
    fednum_t res, r2;
    uint64_t k;
    int ok;

    for (k = 0; k < nip; k++){
        fednum_set_item_k_r(0.5 + 0.25 * (double)k, k, &a);
        fednum_set_item_k_r(1.5 + 0.1 * (double)k, k, &b);
        fednum_set_item_k_r(0.25 * (double)(k + 1), k, &w);
    }

    /* get_item_k / get_item_k_to */
    ok = 1;
    for (k = 0; k < nip; k++){
        coeff_t v = 0.0;
        fednum_get_item_k_to(&a, k, &v);
        if (fednum_get_item_k(&a, k) != 0.5 + 0.25 * (double)k || v != fednum_get_item_k(&a, k)){
            ok = 0;
        }
    }
    check(ok, "fednum: get_item_k / get_item_k_to");

    /* copy / copy_to / set_r / set_f */
    res = fednum_copy(&a);
    fednum_copy_to(&b, &c);
    ok = 1;
    for (k = 0; k < nip; k++){
        ok = ok && (fednum_get_item_k(&res, k) == fednum_get_item_k(&a, k))
                && (fednum_get_item_k(&c, k) == fednum_get_item_k(&b, k));
    }
    check(ok, "fednum: copy / copy_to");

    fednum_set_r(3.25, &res);
    ok = 1;
    for (k = 0; k < nip; k++){
        ok = ok && (fednum_get_item_k(&res, k) == 3.25);
    }
    fednum_set_f(&a, &res);
    for (k = 0; k < nip; k++){
        ok = ok && (fednum_get_item_k(&res, k) == fednum_get_item_k(&a, k));
    }
    check(ok, "fednum: set_r / set_f");
    fednum_free(&res);

    /* neg, sum/sub/mul/div (ff, rf, fr) */
    res = fednum_neg(&a);
    r2 = fednum_zeros(nip);
    fednum_neg_to(&a, &r2);
    ok = 1;
    for (k = 0; k < nip; k++){
        ok = ok && (fednum_get_item_k(&res, k) == -fednum_get_item_k(&a, k))
                && (fednum_get_item_k(&r2, k) == -fednum_get_item_k(&a, k));
    }
    check(ok, "fednum: neg / neg_to");
    fednum_free(&res); fednum_free(&r2);

    res = fednum_sum_ff(&a, &b);
    ok = 1;
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k),
                             fednum_get_item_k(&a, k) + fednum_get_item_k(&b, k), tol);
    }
    fednum_free(&res);
    res = fednum_sum_rf(2.0, &a);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k), 2.0 + fednum_get_item_k(&a, k), tol);
    }
    fednum_free(&res);
    res = fednum_sub_ff(&a, &b);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k),
                             fednum_get_item_k(&a, k) - fednum_get_item_k(&b, k), tol);
    }
    fednum_free(&res);
    res = fednum_sub_rf(5.0, &a);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k), 5.0 - fednum_get_item_k(&a, k), tol);
    }
    fednum_free(&res);
    res = fednum_sub_fr(&a, 5.0);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k), fednum_get_item_k(&a, k) - 5.0, tol);
    }
    fednum_free(&res);
    res = fednum_mul_ff(&a, &b);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k),
                             fednum_get_item_k(&a, k) * fednum_get_item_k(&b, k), tol);
    }
    fednum_free(&res);
    res = fednum_mul_rf(3.0, &a);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k), 3.0 * fednum_get_item_k(&a, k), tol);
    }
    fednum_free(&res);
    res = fednum_div_ff(&a, &b);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k),
                             fednum_get_item_k(&a, k) / fednum_get_item_k(&b, k), tol);
    }
    fednum_free(&res);
    res = fednum_div_rf(2.0, &b);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k), 2.0 / fednum_get_item_k(&b, k), tol);
    }
    fednum_free(&res);
    res = fednum_div_fr(&a, 4.0);
    for (k = 0; k < nip; k++){
        ok = ok && approx_eq(fednum_get_item_k(&res, k), fednum_get_item_k(&a, k) / 4.0, tol);
    }
    fednum_free(&res);
    check(ok, "fednum: sum/sub/mul/div (ff, rf, fr)");

    /* Math functions */
    {
        fednum_t x = fednum_zeros(nip);
        fednum_t x2 = fednum_zeros(nip);
        fednum_t y;
        ok = 1;
        for (k = 0; k < nip; k++){
            fednum_set_item_k_r(0.2 + 0.15 * (double)k, k, &x);   /* in (0, 1) */
            fednum_set_item_k_r(1.2 + 0.3 * (double)k, k, &x2);   /* > 1 */
        }

        #define CHECK_FNUM_UNARY(fn, ref) do { \
            y = fednum_##fn(&x); \
            for (k = 0; k < nip; k++) \
                ok = ok && approx_eq(fednum_get_item_k(&y, k), ref(fednum_get_item_k(&x, k)), 1e-12); \
            fednum_free(&y); \
        } while (0)

        CHECK_FNUM_UNARY(sin, sin);
        CHECK_FNUM_UNARY(cos, cos);
        CHECK_FNUM_UNARY(tan, tan);
        CHECK_FNUM_UNARY(asin, asin);
        CHECK_FNUM_UNARY(acos, acos);
        CHECK_FNUM_UNARY(atan, atan);
        CHECK_FNUM_UNARY(sinh, sinh);
        CHECK_FNUM_UNARY(cosh, cosh);
        CHECK_FNUM_UNARY(tanh, tanh);
        CHECK_FNUM_UNARY(asinh, asinh);
        CHECK_FNUM_UNARY(atanh, atanh);
        CHECK_FNUM_UNARY(exp, exp);
        CHECK_FNUM_UNARY(log, log);
        CHECK_FNUM_UNARY(log10, log10);
        CHECK_FNUM_UNARY(sqrt, sqrt);
        CHECK_FNUM_UNARY(cbrt, cbrt);
        CHECK_FNUM_UNARY(erf, erf);
        #undef CHECK_FNUM_UNARY

        y = fednum_acosh(&x2);
        for (k = 0; k < nip; k++){
            ok = ok && approx_eq(fednum_get_item_k(&y, k), acosh(fednum_get_item_k(&x2, k)), 1e-12);
        }
        fednum_free(&y);

        y = fednum_pow(&x2, 2.5);
        for (k = 0; k < nip; k++){
            ok = ok && approx_eq(fednum_get_item_k(&y, k), pow(fednum_get_item_k(&x2, k), 2.5), 1e-12);
        }
        fednum_free(&y);

        y = fednum_logb(&x2, 3.0);
        for (k = 0; k < nip; k++){
            ok = ok && approx_eq(fednum_get_item_k(&y, k),
                                 log(fednum_get_item_k(&x2, k)) / log(3.0), 1e-12);
        }
        fednum_free(&y);

        check(ok, "fednum: math functions (trig, hyp, exp/log/logb, sqrt/cbrt/pow, erf)");
        fednum_free(&x);
        fednum_free(&x2);
    }

    /* integrate / integrate_f / integrate_r */
    {
        coeff_t want = 0.0, want_r = 0.0;
        coeff_t got1, got2, got3, got_to = 0.0;
        for (k = 0; k < nip; k++){
            want += fednum_get_item_k(&a, k) * fednum_get_item_k(&w, k);
            want_r += 2.5 * fednum_get_item_k(&w, k);
        }
        got1 = fednum_integrate(&a, &w);
        got2 = fednum_integrate_f(&a, &w);
        got3 = fednum_integrate_r(2.5, &w);
        fednum_integrate_to(&a, &w, &got_to);
        check(approx_eq(got1, want, tol) && approx_eq(got2, want, tol)
              && approx_eq(got_to, want, tol) && approx_eq(got3, want_r, tol),
              "fednum: integrate / integrate_f / integrate_r / integrate_to");
    }

    fednum_free(&a);
    fednum_free(&b);
    fednum_free(&c);
    fednum_free(&w);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_fedarr_core_and_views(void){

    const uint64_t nrows = 3, ncols = 4, nip = 3;
    const double tol = 1e-12;
    fedarr_t a = fedarr_zeros(nrows, ncols, nip);
    fedarr_t b, c, o, id, sl;
    fednum_t f = fednum_zeros(nip);
    uint64_t i, j, k;
    int ok, kind;

    for (k = 0; k < nip; k++){
        fednum_set_item_k_r(10.0 + (double)k, k, &f);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                fedarr_set_item_ijk_r(1.0 + (double)(i * 10 + j) + 0.25 * (double)k,
                                      i, j, k, &a);
            }
        }
    }

    /* ones / eye / createEmpty */
    o = fedarr_ones(2, 3, nip);
    id = fedarr_eye(3, nip);
    c = fedarr_createEmpty(nrows, ncols, nip);
    ok = check_fedarr_layout(&o, 2, 3, nip) && check_fedarr_layout(&id, 3, 3, nip)
         && check_fedarr_layout(&c, nrows, ncols, nip);
    for (k = 0; k < nip && ok; k++){
        for (i = 0; i < 2; i++){
            for (j = 0; j < 3; j++){
                ok = ok && (fedarr_get_item_ijk(&o, i, j, k) == 1.0);
            }
        }
        for (i = 0; i < 3; i++){
            for (j = 0; j < 3; j++){
                ok = ok && (fedarr_get_item_ijk(&id, i, j, k) == ((i == j) ? 1.0 : 0.0));
            }
        }
    }
    check(ok, "fedarr: ones, eye, createEmpty");
    fedarr_free(&o);
    fedarr_free(&id);

    /* copy / copy_to */
    b = fedarr_copy(&a);
    fedarr_copy_to(&a, &c);
    ok = check_fedarr_layout(&b, nrows, ncols, nip);
    for (k = 0; k < nip && ok; k++){
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double v = fedarr_get_item_ijk(&a, i, j, k);
                ok = ok && (fedarr_get_item_ijk(&b, i, j, k) == v)
                        && (fedarr_get_item_ijk(&c, i, j, k) == v);
            }
        }
    }
    check(ok, "fedarr: copy / copy_to");

    /* get_item_ijk / _to, get_item_ij / _to, get_item_k / _to */
    {
        coeff_t vijk = 0.0;
        fednum_t vij = fednum_zeros(nip);
        darr_t dk;
        ndarr_t dk_to;
        int64_t sh_dk[2] = {(int64_t)nrows, (int64_t)ncols};

        nd_init_empty(&dk_to);
        nd_zeros(NULL, 2, sh_dk, ND_LAYOUT_C, &dk_to);

        fedarr_get_item_ijk_to(&a, 1, 2, 2, &vijk);
        fedarr_get_item_ij_to(&a, 1, 2, &vij);
        dk = fedarr_get_item_k(&a, 2);
        fedarr_get_item_k_to(&a, 2, &dk_to);
        ok = (vijk == fedarr_get_item_ijk(&a, 1, 2, 2));
        for (k = 0; k < nip; k++){
            ok = ok && (fednum_get_item_k(&vij, k) == fedarr_get_item_ijk(&a, 1, 2, k));
        }
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double want = fedarr_get_item_ijk(&a, i, j, 2);
                ok = ok && (dk.p_data[j + i * ncols] == want)
                        && (nd_get_2d(&dk_to, (int64_t)i, (int64_t)j) == want);
            }
        }
        check(ok, "fedarr: get_item_ijk / ij / k (and _to)");
        fednum_free(&vij);
        darr_free(&dk);
        nd_release(&dk_to);
    }

    /* set_item_ij_r, set_item_ij_f, set_item_k_r */
    fedarr_set_item_ij_r(-5.0, 0, 1, &b);
    fedarr_set_item_ij_f(&f, 2, 3, &b);
    fedarr_set_item_k_r(77.0, 1, &b);
    ok = 1;
    for (k = 0; k < nip; k++){
        if (k == 1){
            for (i = 0; i < nrows; i++){
                for (j = 0; j < ncols; j++){
                    ok = ok && (fedarr_get_item_ijk(&b, i, j, 1) == 77.0);
                }
            }
        } else {
            ok = ok && (fedarr_get_item_ijk(&b, 0, 1, k) == -5.0)
                    && (fedarr_get_item_ijk(&b, 2, 3, k) == fednum_get_item_k(&f, k));
        }
    }
    check(ok, "fedarr: set_item_ij_r, set_item_ij_f, set_item_k_r");

    /* get_slice / set_slice_r / set_slice_f / set_slice_F */
    sl = fedarr_get_slice(&a, 0, 3, 2, 1, 4, 2); /* 2x2 */
    ok = check_fedarr_layout(&sl, 2, 2, nip);
    for (k = 0; k < nip && ok; k++){
        ok = ok && (fedarr_get_item_ijk(&sl, 0, 0, k) == fedarr_get_item_ijk(&a, 0, 1, k))
                && (fedarr_get_item_ijk(&sl, 0, 1, k) == fedarr_get_item_ijk(&a, 0, 3, k))
                && (fedarr_get_item_ijk(&sl, 1, 0, k) == fedarr_get_item_ijk(&a, 2, 1, k))
                && (fedarr_get_item_ijk(&sl, 1, 1, k) == fedarr_get_item_ijk(&a, 2, 3, k));
    }
    check(ok, "fedarr: get_slice (strided 2x2)");

    fedarr_set_slice_r(-9.0, 0, 2, 1, 0, 2, 1, &sl);
    fedarr_set_slice_f(&f, 0, 1, 1, 0, 2, 1, &sl);
    ok = 1;
    for (k = 0; k < nip; k++){
        ok = ok && (fedarr_get_item_ijk(&sl, 0, 0, k) == fednum_get_item_k(&f, k))
                && (fedarr_get_item_ijk(&sl, 0, 1, k) == fednum_get_item_k(&f, k))
                && (fedarr_get_item_ijk(&sl, 1, 0, k) == -9.0)
                && (fedarr_get_item_ijk(&sl, 1, 1, k) == -9.0);
    }
    fedarr_set_slice_F(&sl, 0, 3, 2, 1, 4, 2, &c);
    for (k = 0; k < nip && ok; k++){
        ok = ok && (fedarr_get_item_ijk(&c, 0, 1, k) == fedarr_get_item_ijk(&sl, 0, 0, k))
                && (fedarr_get_item_ijk(&c, 2, 3, k) == fedarr_get_item_ijk(&sl, 1, 1, k));
    }
    check(ok, "fedarr: set_slice_r, set_slice_f, set_slice_F");

    /* set_r / set_f / set_F */
    fedarr_set_r(4.5, &c);
    ok = 1;
    for (k = 0; k < nip; k++){
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                ok = ok && (fedarr_get_item_ijk(&c, i, j, k) == 4.5);
            }
        }
    }
    fedarr_set_f(&f, &c);
    for (k = 0; k < nip; k++){
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                ok = ok && (fedarr_get_item_ijk(&c, i, j, k) == fednum_get_item_k(&f, k));
            }
        }
    }
    fedarr_set_F(&a, &c);
    for (k = 0; k < nip; k++){
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                ok = ok && (fedarr_get_item_ijk(&c, i, j, k) == fedarr_get_item_ijk(&a, i, j, k));
            }
        }
    }
    check(ok, "fedarr: set_r, set_f, set_F");

    /* set_R, set_item_k_R, set_slice_R across all 5 ndarr_t layout variants */
    for (kind = 0; kind < 5; kind++){
        ndarr_t own, R, own_sl, R_sl;
        fedarr_t dst = fedarr_zeros(nrows, ncols, nip);
        char msg[96];

        make_nd_variant(kind, (int64_t)nrows, (int64_t)ncols, 2.0, &own, &R);
        make_nd_variant(kind, 2, 2, -3.0, &own_sl, &R_sl);

        fedarr_set_R(&R, &dst);
        ok = 1;
        for (k = 0; k < nip && ok; k++){
            for (i = 0; i < nrows; i++){
                for (j = 0; j < ncols; j++){
                    ok = ok && approx_eq(fedarr_get_item_ijk(&dst, i, j, k),
                                         nd_get_2d(&R, (int64_t)i, (int64_t)j), tol);
                }
            }
        }
        fedarr_set_item_k_R(&R, 1, &dst);
        fedarr_set_slice_R(&R_sl, 0, 2, 1, 1, 3, 1, &dst);
        for (k = 0; k < nip && ok; k++){
            ok = ok && approx_eq(fedarr_get_item_ijk(&dst, 0, 1, k), nd_get_2d(&R_sl, 0, 0), tol)
                    && approx_eq(fedarr_get_item_ijk(&dst, 1, 2, k), nd_get_2d(&R_sl, 1, 1), tol);
        }
        snprintf(msg, sizeof(msg), "fedarr: set_R / set_item_k_R / set_slice_R [%s]", kind_name(kind));
        check(ok, msg);

        fedarr_free(&dst);
        nd_release(&own);
        nd_release(&own_sl);
    }

    fedarr_free(&sl);
    fedarr_free(&a);
    fedarr_free(&b);
    fedarr_free(&c);
    fednum_free(&f);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_fedarr_algebra_and_nd_variants(void){

    const uint64_t nrows = 2, ncols = 3, mcols = 2, nip = 3;
    const double tol = 1e-12;
    fedarr_t A = fedarr_zeros(nrows, ncols, nip);
    fedarr_t B = fedarr_zeros(nrows, ncols, nip);
    fedarr_t G = fedarr_zeros(ncols, mcols, nip);
    fednum_t f = fednum_zeros(nip);
    fednum_t w = fednum_zeros(nip);
    uint64_t i, j, k, p;
    int kind, ok;

    for (k = 0; k < nip; k++){
        fednum_set_item_k_r(1.5 + 0.25 * (double)k, k, &f);
        fednum_set_item_k_r(0.2 + 0.3 * (double)k, k, &w);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                fedarr_set_item_ijk_r(1.0 + 0.5 * (double)(i * ncols + j) + 0.2 * (double)k,
                                      i, j, k, &A);
                fedarr_set_item_ijk_r(2.0 + 0.3 * (double)(i * ncols + j) + 0.1 * (double)k,
                                      i, j, k, &B);
            }
        }
        for (i = 0; i < ncols; i++){
            for (j = 0; j < mcols; j++){
                fedarr_set_item_ijk_r(1.2 + 0.4 * (double)(i * mcols + j) + 0.15 * (double)k,
                                      i, j, k, &G);
            }
        }
    }

    /* FF, fF, Ff, rF, Fr, neg */
    {
        fedarr_t r_neg = fedarr_neg(&A);
        fedarr_t r_sum = fedarr_sum_FF(&A, &B);
        fedarr_t r_sub = fedarr_sub_FF(&A, &B);
        fedarr_t r_mul = fedarr_mul_FF(&A, &B);
        fedarr_t r_div = fedarr_div_FF(&A, &B);
        fedarr_t r_sf = fedarr_sum_fF(&f, &A);
        fedarr_t r_subf = fedarr_sub_fF(&f, &A);
        fedarr_t r_subFf = fedarr_sub_Ff(&A, &f);
        fedarr_t r_mulf = fedarr_mul_fF(&f, &A);
        fedarr_t r_divf = fedarr_div_fF(&f, &A);
        fedarr_t r_divFf = fedarr_div_Ff(&A, &f);
        fedarr_t r_sr = fedarr_sum_rF(3.0, &A);
        fedarr_t r_subr = fedarr_sub_rF(3.0, &A);
        fedarr_t r_subFr = fedarr_sub_Fr(&A, 3.0);
        fedarr_t r_mulr = fedarr_mul_rF(3.0, &A);
        fedarr_t r_divr = fedarr_div_rF(3.0, &A);
        fedarr_t r_divFr = fedarr_div_Fr(&A, 3.0);
        fednum_t dp = fedarr_dotproduct_FF(&A, &B);
        fednum_t nrm = fedarr_norm(&A);
        fednum_t pnrm = fedarr_pnorm(&A, 3.0);
        fedarr_t mm = fedarr_matmul_FF(&A, &G);
        fedarr_t tr = fedarr_transpose(&A);
        darr_t ig;
        ndarr_t ig_to;
        int64_t sh_ig[2] = {(int64_t)nrows, (int64_t)ncols};

        nd_init_empty(&ig_to);
        nd_zeros(NULL, 2, sh_ig, ND_LAYOUT_C, &ig_to);

        ok = 1;
        for (k = 0; k < nip && ok; k++){
            double fk = fednum_get_item_k(&f, k);
            double dp_w = 0.0, nrm_w = 0.0, pnrm_w = 0.0;
            for (i = 0; i < nrows; i++){
                for (j = 0; j < ncols; j++){
                    double av = fedarr_get_item_ijk(&A, i, j, k);
                    double bv = fedarr_get_item_ijk(&B, i, j, k);
                    ok = ok && approx_eq(fedarr_get_item_ijk(&r_neg, i, j, k), -av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_sum, i, j, k), av + bv, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_sub, i, j, k), av - bv, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_mul, i, j, k), av * bv, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_div, i, j, k), av / bv, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_sf, i, j, k), fk + av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_subf, i, j, k), fk - av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_subFf, i, j, k), av - fk, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_mulf, i, j, k), fk * av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_divf, i, j, k), fk / av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_divFf, i, j, k), av / fk, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_sr, i, j, k), 3.0 + av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_subr, i, j, k), 3.0 - av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_subFr, i, j, k), av - 3.0, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_mulr, i, j, k), 3.0 * av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_divr, i, j, k), 3.0 / av, tol)
                            && approx_eq(fedarr_get_item_ijk(&r_divFr, i, j, k), av / 3.0, tol)
                            && approx_eq(fedarr_get_item_ijk(&tr, j, i, k), av, tol);
                    dp_w += av * bv;
                    nrm_w += av * av;
                    pnrm_w += pow(fabs(av), 3.0);
                }
            }
            ok = ok && approx_eq(fednum_get_item_k(&dp, k), dp_w, tol)
                    && approx_eq(fednum_get_item_k(&nrm, k), sqrt(nrm_w), tol)
                    && approx_eq(fednum_get_item_k(&pnrm, k), pow(pnrm_w, 1.0 / 3.0), tol);
            for (i = 0; i < nrows; i++){
                for (j = 0; j < mcols; j++){
                    double s = 0.0;
                    for (p = 0; p < ncols; p++){
                        s += fedarr_get_item_ijk(&A, i, p, k) * fedarr_get_item_ijk(&G, p, j, k);
                    }
                    ok = ok && approx_eq(fedarr_get_item_ijk(&mm, i, j, k), s, tol);
                }
            }
        }
        ig = fedarr_integrate(&A, &w);
        fedarr_integrate_to(&A, &w, &ig_to);
        for (i = 0; i < nrows; i++){
            for (j = 0; j < ncols; j++){
                double s = 0.0;
                for (k = 0; k < nip; k++){
                    s += fedarr_get_item_ijk(&A, i, j, k) * fednum_get_item_k(&w, k);
                }
                ok = ok && approx_eq(ig.p_data[j + i * ncols], s, tol)
                        && approx_eq(nd_get_2d(&ig_to, (int64_t)i, (int64_t)j), s, tol);
            }
        }
        check(ok, "fedarr: neg, FF/fF/Ff/rF/Fr arith, dotproduct_FF, norm, pnorm, matmul_FF, transpose, integrate");

        fedarr_free(&r_neg); fedarr_free(&r_sum); fedarr_free(&r_sub); fedarr_free(&r_mul);
        fedarr_free(&r_div); fedarr_free(&r_sf); fedarr_free(&r_subf); fedarr_free(&r_subFf);
        fedarr_free(&r_mulf); fedarr_free(&r_divf); fedarr_free(&r_divFf); fedarr_free(&r_sr);
        fedarr_free(&r_subr); fedarr_free(&r_subFr); fedarr_free(&r_mulr); fedarr_free(&r_divr);
        fedarr_free(&r_divFr); fednum_free(&dp); fednum_free(&nrm); fednum_free(&pnrm);
        fedarr_free(&mm); fedarr_free(&tr); darr_free(&ig); nd_release(&ig_to);
    }

    /* _RF / _FR variants against all 5 ndarr_t layouts */
    for (kind = 0; kind < 5; kind++){
        ndarr_t ownR, R, ownL, L;
        fedarr_t sRF, subRF, subFR, mRF, dRF, dFR, mmRF, mmFR;
        fednum_t dpRF;
        char msg[96];

        make_nd_variant(kind, (int64_t)nrows, (int64_t)ncols, 2.25, &ownR, &R);
        make_nd_variant(kind, (int64_t)ncols, (int64_t)mcols, 1.75, &ownL, &L);

        sRF = fedarr_sum_RF(&R, &A);
        subRF = fedarr_sub_RF(&R, &A);
        subFR = fedarr_sub_FR(&A, &R);
        mRF = fedarr_mul_RF(&R, &A);
        dRF = fedarr_div_RF(&R, &A);
        dFR = fedarr_div_FR(&A, &R);
        dpRF = fedarr_dotproduct_RF(&R, &A);
        mmRF = fedarr_matmul_RF(&R, &G);
        mmFR = fedarr_matmul_FR(&A, &L);

        ok = 1;
        for (k = 0; k < nip && ok; k++){
            double dp_w = 0.0;
            for (i = 0; i < nrows; i++){
                for (j = 0; j < ncols; j++){
                    double rv = nd_get_2d(&R, (int64_t)i, (int64_t)j);
                    double av = fedarr_get_item_ijk(&A, i, j, k);
                    ok = ok && approx_eq(fedarr_get_item_ijk(&sRF, i, j, k), rv + av, tol)
                            && approx_eq(fedarr_get_item_ijk(&subRF, i, j, k), rv - av, tol)
                            && approx_eq(fedarr_get_item_ijk(&subFR, i, j, k), av - rv, tol)
                            && approx_eq(fedarr_get_item_ijk(&mRF, i, j, k), rv * av, tol)
                            && approx_eq(fedarr_get_item_ijk(&dRF, i, j, k), rv / av, tol)
                            && approx_eq(fedarr_get_item_ijk(&dFR, i, j, k), av / rv, tol);
                    dp_w += nd_get_linear(&R, i * ncols + j, ncols) * av;
                }
            }
            ok = ok && approx_eq(fednum_get_item_k(&dpRF, k), dp_w, tol);
            for (i = 0; i < nrows; i++){
                for (j = 0; j < mcols; j++){
                    double s1 = 0.0, s2 = 0.0;
                    for (p = 0; p < ncols; p++){
                        s1 += nd_get_2d(&R, (int64_t)i, (int64_t)p) * fedarr_get_item_ijk(&G, p, j, k);
                        s2 += fedarr_get_item_ijk(&A, i, p, k) * nd_get_2d(&L, (int64_t)p, (int64_t)j);
                    }
                    ok = ok && approx_eq(fedarr_get_item_ijk(&mmRF, i, j, k), s1, tol)
                            && approx_eq(fedarr_get_item_ijk(&mmFR, i, j, k), s2, tol);
                }
            }
        }
        snprintf(msg, sizeof(msg), "fedarr: RF/FR (sum, sub, mul, div, dotproduct, matmul) [%s]",
                 kind_name(kind));
        check(ok, msg);

        fedarr_free(&sRF); fedarr_free(&subRF); fedarr_free(&subFR);
        fedarr_free(&mRF); fedarr_free(&dRF); fedarr_free(&dFR);
        fednum_free(&dpRF); fedarr_free(&mmRF); fedarr_free(&mmFR);
        nd_release(&ownR);
        nd_release(&ownL);
    }

    /* Math functions on fedarr_t */
    {
        fedarr_t X = fedarr_zeros(2, 2, nip);
        fedarr_t Y;
        ok = 1;
        for (k = 0; k < nip; k++){
            for (i = 0; i < 2; i++){
                for (j = 0; j < 2; j++){
                    fedarr_set_item_ijk_r(1.2 + 0.15 * (double)(i * 2 + j) + 0.1 * (double)k,
                                          i, j, k, &X);
                }
            }
        }
        #define CHECK_FARR_UNARY(fn, ref) do { \
            Y = fedarr_##fn(&X); \
            for (k = 0; k < nip; k++) \
                for (i = 0; i < 2; i++) \
                    for (j = 0; j < 2; j++) \
                        ok = ok && approx_eq(fedarr_get_item_ijk(&Y, i, j, k), \
                                             ref(fedarr_get_item_ijk(&X, i, j, k)), 1e-12); \
            fedarr_free(&Y); \
        } while (0)

        CHECK_FARR_UNARY(sin, sin);
        CHECK_FARR_UNARY(cos, cos);
        CHECK_FARR_UNARY(exp, exp);
        CHECK_FARR_UNARY(log, log);
        CHECK_FARR_UNARY(sqrt, sqrt);
        CHECK_FARR_UNARY(tanh, tanh);
        #undef CHECK_FARR_UNARY

        Y = fedarr_pow(&X, 1.5);
        for (k = 0; k < nip; k++){
            for (i = 0; i < 2; i++){
                for (j = 0; j < 2; j++){
                    ok = ok && approx_eq(fedarr_get_item_ijk(&Y, i, j, k),
                                         pow(fedarr_get_item_ijk(&X, i, j, k), 1.5), 1e-12);
                }
            }
        }
        fedarr_free(&Y);
        check(ok, "fedarr: math functions (sin, cos, exp, log, sqrt, tanh, pow)");
        fedarr_free(&X);
    }

    fedarr_free(&A);
    fedarr_free(&B);
    fedarr_free(&G);
    fednum_free(&f);
    fednum_free(&w);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_det_invert_and_aliasing(void){

    const uint64_t nip = 3;
    uint64_t n;
    char msg[128];

    for (n = 1; n <= 5; n++){
        fedarr_t A = fedarr_zeros(n, n, nip);
        fedarr_t Ainv, Ainv_to, prod;
        fednum_t det, det_to;
        double want_det[3];
        uint64_t ip, i, j;
        int ok_det = 1, ok_inv = 1;

        for (ip = 0; ip < nip; ip++){
            want_det[ip] = fill_known_matrix(&A, ip, n, 1.25);
        }

        det = fedarr_det(&A);
        det_to = fednum_zeros(nip);
        fedarr_det_to(&A, &det_to);
        for (ip = 0; ip < nip; ip++){
            ok_det = ok_det && approx_eq(fednum_get_item_k(&det, ip), want_det[ip], 1e-10)
                            && approx_eq(fednum_get_item_k(&det_to, ip), want_det[ip], 1e-10);
        }
        snprintf(msg, sizeof(msg), "fedarr_det / det_to (n=%llu, exact analytical det)",
                 (unsigned long long)n);
        check(ok_det, msg);

        Ainv = fedarr_invert(&A);
        Ainv_to = fedarr_zeros(n, n, nip);
        fedarr_invert_to(&A, &Ainv_to);
        prod = fedarr_matmul_FF(&A, &Ainv);
        for (ip = 0; ip < nip; ip++){
            for (i = 0; i < n; i++){
                for (j = 0; j < n; j++){
                    double want = (i == j) ? 1.0 : 0.0;
                    ok_inv = ok_inv && approx_eq(fedarr_get_item_ijk(&prod, i, j, ip), want, 1e-10)
                                    && approx_eq(fedarr_get_item_ijk(&Ainv_to, i, j, ip),
                                                 fedarr_get_item_ijk(&Ainv, i, j, ip), 1e-10);
                }
            }
        }
        snprintf(msg, sizeof(msg), "fedarr_invert / invert_to (n=%llu, A * A^-1 == I at every ip)",
                 (unsigned long long)n);
        check(ok_inv, msg);

        fednum_free(&det); fednum_free(&det_to);
        fedarr_free(&A); fedarr_free(&Ainv); fedarr_free(&Ainv_to); fedarr_free(&prod);
    }

    /* Aliasing tests: output aliases first input */
    {
        const uint64_t m = 3;
        fedarr_t a = fedarr_zeros(m, m, nip);
        fedarr_t b = fedarr_zeros(m, m, nip);
        fedarr_t ref, tmp;
        uint64_t ip, i, j;
        int ok;

        for (ip = 0; ip < nip; ip++){
            fill_known_matrix(&a, ip, m, 1.5);
            fill_known_matrix(&b, ip, m, 0.75);
        }

        /* sum_FF_to(&a, &b, &a) */
        tmp = fedarr_copy(&a);
        ref = fedarr_sum_FF(&tmp, &b);
        fedarr_sum_FF_to(&tmp, &b, &tmp);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++)
            for (i = 0; i < m; i++)
                for (j = 0; j < m; j++)
                    ok = ok && approx_eq(fedarr_get_item_ijk(&tmp, i, j, ip),
                                         fedarr_get_item_ijk(&ref, i, j, ip), 1e-12);
        check(ok, "aliasing: fedarr_sum_FF_to(&a, &b, &a)");
        fedarr_free(&tmp); fedarr_free(&ref);

        /* sub_FF_to(&a, &b, &a) */
        tmp = fedarr_copy(&a);
        ref = fedarr_sub_FF(&tmp, &b);
        fedarr_sub_FF_to(&tmp, &b, &tmp);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++)
            for (i = 0; i < m; i++)
                for (j = 0; j < m; j++)
                    ok = ok && approx_eq(fedarr_get_item_ijk(&tmp, i, j, ip),
                                         fedarr_get_item_ijk(&ref, i, j, ip), 1e-12);
        check(ok, "aliasing: fedarr_sub_FF_to(&a, &b, &a)");
        fedarr_free(&tmp); fedarr_free(&ref);

        /* mul_FF_to(&a, &b, &a) */
        tmp = fedarr_copy(&a);
        ref = fedarr_mul_FF(&tmp, &b);
        fedarr_mul_FF_to(&tmp, &b, &tmp);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++)
            for (i = 0; i < m; i++)
                for (j = 0; j < m; j++)
                    ok = ok && approx_eq(fedarr_get_item_ijk(&tmp, i, j, ip),
                                         fedarr_get_item_ijk(&ref, i, j, ip), 1e-12);
        check(ok, "aliasing: fedarr_mul_FF_to(&a, &b, &a)");
        fedarr_free(&tmp); fedarr_free(&ref);

        /* matmul_FF_to(&a, &b, &a) */
        tmp = fedarr_copy(&a);
        ref = fedarr_matmul_FF(&tmp, &b);
        fedarr_matmul_FF_to(&tmp, &b, &tmp);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++)
            for (i = 0; i < m; i++)
                for (j = 0; j < m; j++)
                    ok = ok && approx_eq(fedarr_get_item_ijk(&tmp, i, j, ip),
                                         fedarr_get_item_ijk(&ref, i, j, ip), 1e-12);
        check(ok, "aliasing: fedarr_matmul_FF_to(&a, &b, &a)");
        fedarr_free(&tmp); fedarr_free(&ref);

        /* transpose_to(&a, &a) */
        tmp = fedarr_copy(&a);
        ref = fedarr_transpose(&tmp);
        fedarr_transpose_to(&tmp, &tmp);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++)
            for (i = 0; i < m; i++)
                for (j = 0; j < m; j++)
                    ok = ok && approx_eq(fedarr_get_item_ijk(&tmp, i, j, ip),
                                         fedarr_get_item_ijk(&ref, i, j, ip), 1e-12);
        check(ok, "aliasing: fedarr_transpose_to(&a, &a)");
        fedarr_free(&tmp); fedarr_free(&ref);

        /* invert_to(&a, &a) */
        tmp = fedarr_copy(&a);
        ref = fedarr_invert(&tmp);
        fedarr_invert_to(&tmp, &tmp);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++)
            for (i = 0; i < m; i++)
                for (j = 0; j < m; j++)
                    ok = ok && approx_eq(fedarr_get_item_ijk(&tmp, i, j, ip),
                                         fedarr_get_item_ijk(&ref, i, j, ip), 1e-10);
        check(ok, "aliasing: fedarr_invert_to(&a, &a)");
        fedarr_free(&tmp); fedarr_free(&ref);

        fedarr_free(&a);
        fedarr_free(&b);
    }

    /* Non-symmetric matrices with mixed singular/invertible points (n = 1..4) */
    for (n = 1; n <= 4; n++){
        fedarr_t A = fedarr_zeros(n, n, nip);
        fedarr_t Ainv = fedarr_zeros(n, n, nip);
        fedarr_t prod;
        fednum_t det = fednum_zeros(nip);
        double want_det[3] = { 0.0, 0.0, 0.0 };
        uint64_t ip, i, j;
        int ok = 1;

        if (n == 1){
            fedarr_set_item_ijk_r(4.0, 0, 0, 0, &A); want_det[0] = 4.0;
            fedarr_set_item_ijk_r(0.0, 0, 0, 1, &A); want_det[1] = 0.0;
            fedarr_set_item_ijk_r(-2.5, 0, 0, 2, &A); want_det[2] = -2.5;
        } else if (n == 2){
            /* ip=0: [[2, 3], [5, 7]] det = -1 */
            fedarr_set_item_ijk_r(2.0, 0, 0, 0, &A); fedarr_set_item_ijk_r(3.0, 0, 1, 0, &A);
            fedarr_set_item_ijk_r(5.0, 1, 0, 0, &A); fedarr_set_item_ijk_r(7.0, 1, 1, 0, &A);
            want_det[0] = -1.0;
            /* ip=1: singular row */
            fedarr_set_item_ijk_r(1.0, 0, 0, 1, &A); fedarr_set_item_ijk_r(2.0, 0, 1, 1, &A);
            fedarr_set_item_ijk_r(2.0, 1, 0, 1, &A); fedarr_set_item_ijk_r(4.0, 1, 1, 1, &A);
            want_det[1] = 0.0;
            /* ip=2: [[1, -4], [3, 2]] det = 14 */
            fedarr_set_item_ijk_r(1.0, 0, 0, 2, &A); fedarr_set_item_ijk_r(-4.0, 0, 1, 2, &A);
            fedarr_set_item_ijk_r(3.0, 1, 0, 2, &A); fedarr_set_item_ijk_r(2.0, 1, 1, 2, &A);
            want_det[2] = 14.0;
        } else if (n == 3){
            /* ip=0: non-symmetric det = 1*(1*4 - 6*0) - 2*(0*4 - 6*5) + 3*(0*0 - 1*5) = 4 + 60 - 15 = 49 */
            const double m0[3][3] = {{1, 2, 3}, {0, 1, 6}, {5, 0, 4}};
            /* ip=1: row 2 = row 0 + row 1 -> det = 0 */
            const double m1[3][3] = {{1, 2, 3}, {4, 5, 6}, {5, 7, 9}};
            /* ip=2: det = -2*(3*2 - 1*5) - 1*(4*2 - 1*(-1)) + 0 = -2 - 9 = -11 */
            const double m2[3][3] = {{-2, 1, 0}, {4, 3, 1}, {-1, 5, 2}};
            for (i = 0; i < 3; i++){
                for (j = 0; j < 3; j++){
                    fedarr_set_item_ijk_r(m0[i][j], i, j, 0, &A);
                    fedarr_set_item_ijk_r(m1[i][j], i, j, 1, &A);
                    fedarr_set_item_ijk_r(m2[i][j], i, j, 2, &A);
                }
            }
            want_det[0] = 49.0; want_det[1] = 0.0; want_det[2] = -11.0;
        } else {
            /* n=4: non-symmetric matrices at ip=0 (det=-60) and ip=2 (det=24), zero row at ip=1 */
            const double m0[4][4] = {
                {2.0,  1.0,  0.0, 3.0},
                {0.0,  3.0, -1.0, 1.0},
                {0.0,  0.0, -2.0, 4.0},
                {0.0,  0.0,  0.0, 5.0}
            };
            const double m2[4][4] = {
                {1.0,  2.0, -1.0, 0.0},
                {0.0, -2.0,  3.0, 1.0},
                {0.0,  0.0,  4.0, 2.0},
                {0.0,  0.0,  0.0, -3.0}
            };
            fill_known_matrix(&A, 1, n, 1.5);
            for (j = 0; j < n; j++){
                fedarr_set_item_ijk_r(0.0, 2, j, 1, &A);
            }
            for (i = 0; i < 4; i++){
                for (j = 0; j < 4; j++){
                    fedarr_set_item_ijk_r(m0[i][j], i, j, 0, &A);
                    fedarr_set_item_ijk_r(m2[i][j], i, j, 2, &A);
                }
            }
            want_det[0] = -60.0;
            want_det[1] = 0.0;
            want_det[2] = 24.0;
        }

        fedarr_det_to(&A, &det);
        fedarr_invert_to(&A, &Ainv);
        prod = fedarr_matmul_FF(&A, &Ainv);

        for (ip = 0; ip < nip; ip++){
            if (ip == 1){
                ok = ok && (fednum_get_item_k(&det, ip) == 0.0);
                for (i = 0; i < n; i++){
                    for (j = 0; j < n; j++){
                        ok = ok && isnan(fedarr_get_item_ijk(&Ainv, i, j, ip));
                    }
                }
            } else {
                ok = ok && approx_eq(fednum_get_item_k(&det, ip), want_det[ip], 1e-10);
                for (i = 0; i < n; i++){
                    for (j = 0; j < n; j++){
                        double want = (i == j) ? 1.0 : 0.0;
                        ok = ok && approx_eq(fedarr_get_item_ijk(&prod, i, j, ip), want, 1e-10);
                    }
                }
            }
        }
        snprintf(msg, sizeof(msg),
                 "fedarr_det_to / invert_to: mixed singular & non-symmetric (n=%llu)",
                 (unsigned long long)n);
        check(ok, msg);

        fedarr_free(&prod); fednum_free(&det);
        fedarr_free(&Ainv); fedarr_free(&A);
    }

    /* Negative-stride view tests for n=2, 3 (UBSan clean) */
    for (n = 2; n <= 3; n++){
        fedarr_t A = fedarr_zeros(n, n, nip);
        fedarr_t Aneg, Ainv, Ainv_ref, prod;
        fednum_t det, det_ref;
        int64_t sh[3] = { (int64_t)nip, (int64_t)n, (int64_t)n };
        int64_t st[3] = { -A.nd.strides[0], -A.nd.strides[1], -A.nd.strides[2] };
        coeff_t* base_p;
        uint64_t ip, i, j;
        int ok = 1;

        for (ip = 0; ip < nip; ip++){
            fill_known_matrix(&A, ip, n, 1.5);
        }
        /* Point to the last element (nip-1, n-1, n-1) so negative strides traverse in-bounds */
        base_p = fedarr_data(&A) + (int64_t)(nip - 1) * A.nd.strides[0]
                                  + (int64_t)(n - 1) * A.nd.strides[1]
                                  + (int64_t)(n - 1) * A.nd.strides[2];
        fedarr_init_empty(&Aneg);
        ok = ok && (nd_wrap_trusted(base_p, OTI_F64, 3, sh, st, 0, &Aneg.nd) == OTI_OK);

        det = fednum_zeros(nip);
        det_ref = fednum_zeros(nip);
        Ainv = fedarr_zeros(n, n, nip);
        Ainv_ref = fedarr_zeros(n, n, nip);
        fedarr_det_to(&Aneg, &det);
        fedarr_invert_to(&Aneg, &Ainv);
        prod = fedarr_matmul_FF(&Aneg, &Ainv);

        for (ip = 0; ip < nip && ok; ip++){
            ok = ok && isfinite(fednum_get_item_k(&det, ip));
            for (i = 0; i < n; i++){
                for (j = 0; j < n; j++){
                    double want = (i == j) ? 1.0 : 0.0;
                    ok = ok && approx_eq(fedarr_get_item_ijk(&prod, i, j, ip), want, 1e-10);
                }
            }
        }
        /* Also check negative-stride det matches reversed-order row/col-flipped analytical det */
        fedarr_det_to(&A, &det_ref);
        for (ip = 0; ip < nip && ok; ip++){
            /* Reversing both rows and columns flips sign 2*(n-1) times -> same det */
            ok = ok && approx_eq(fednum_get_item_k(&det, ip),
                                 fednum_get_item_k(&det_ref, nip - 1 - ip), 1e-10);
        }
        snprintf(msg, sizeof(msg),
                 "fedarr_det_to / invert_to: negative-stride view (n=%llu)",
                 (unsigned long long)n);
        check(ok, msg);

        fedarr_free(&prod); fedarr_free(&Ainv); fedarr_free(&Ainv_ref);
        fednum_free(&det); fednum_free(&det_ref);
        fedarr_free(&A);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_elemd_lifecycle(void){

    static const struct {
        const char* name;
        int64_t geom;
        uint64_t nbasis;
        uint8_t ndim;
        double expected_wsum;
    } specs[3] = {
        {"elLine", elLine, 2, 1, 2.0},
        {"elTriangle", elTriangle, 3, 2, 0.5},
        {"elQuadrangle", elQuadrangle, 4, 2, 4.0},
    };
    static const uint64_t orders[2] = {1, 2};
    int s, o;

    for (s = 0; s < 3; s++){
        elemd_t el = elemd_init();
        int64_t st;

        st = elemd_start(&el, specs[s].nbasis, specs[s].geom, elkindIso, specs[s].ndim);
        check(st == 0 && elemd_is_started(&el), "elemd_start ok");

        for (o = 0; o < 2; o++){
            uint64_t k;
            double wsum = 0.0;
            char msg[128];
            int ok;

            if (o > 0){
                elemd_end(&el);
            }
            st = elemd_allocate(&el, orders[o]);
            ok = (st == 0 && elemd_is_allocated(&el) && el.nip > 0);
            ok = ok && check_fednum_layout(&el.xi, el.nip)
                    && check_fednum_layout(&el.w, el.nip)
                    && check_fedarr_layout(&el.p_evalBasis[0], 1, specs[s].nbasis, el.nip);
            for (k = 0; k < el.nip; k++){
                double wk = fednum_get_item_k(&el.w, k);
                ok = ok && (wk > 0.0);
                wsum += wk;
            }
            ok = ok && approx_eq(wsum, specs[s].expected_wsum, 1e-10);
            snprintf(msg, sizeof(msg), "elemd[%s, order=%llu%s]: nd layouts and weight sum == %.1f",
                     specs[s].name, (unsigned long long)orders[o],
                     (o > 0 ? ", re-allocated" : ""), specs[s].expected_wsum);
            check(ok, msg);
        }

        elemd_free(&el);
        check(!elemd_is_allocated(&el) && el.p_evalBasis == NULL, "elemd_free clears state");
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_m1_regressions(void){

    const uint64_t nip = 4, n = 3;
    const double tol = 1e-12;
    fedarr_t a, b, ref, aT;
    fednum_t f_src, f_rev, rev_f, dp_alias, pn_alias, dp_ref, pn_ref;
    nd_index_t idx3[3], idx1[1];
    uint64_t ip, i, j, k;
    int ok;

    /* Helper index for reversed slice */
    idx1[0].kind = ND_IDX_SLICE;
    idx1[0].has = ND_HAS_STEP;
    idx1[0].start = 0; idx1[0].stop = 0; idx1[0].step = -1; idx1[0].arr = NULL;

    /* Transposed self-alias: fedarr_neg_to(&a, &aT) */
    a = fedarr_zeros(n, n, nip);
    b = fedarr_zeros(n, n, nip);
    for (ip = 0; ip < nip; ip++){
        fill_known_matrix(&a, ip, n, 1.5);
        fill_known_matrix(&b, ip, n, 0.75);
    }
    ref = fedarr_neg(&a);
    fedarr_init_empty(&aT);
    nd_view_swapaxes(&a.nd, 1, 2, &aT.nd);
    fedarr_neg_to(&a, &aT);
    ok = 1;
    for (ip = 0; ip < nip && ok; ip++)
        for (i = 0; i < n; i++)
            for (j = 0; j < n; j++)
                ok = ok && approx_eq(fedarr_get_item_ijk(&a, j, i, ip),
                                     fedarr_get_item_ijk(&ref, i, j, ip), tol);
    check(ok, "m1: fedarr_neg_to(&a, &aT) transposed self-alias");
    fedarr_free(&ref);

    /* Transposed self-alias: fedarr_sum_FF_to(&a, &b, &aT) */
    for (ip = 0; ip < nip; ip++){
        fill_known_matrix(&a, ip, n, 1.5);
    }
    ref = fedarr_sum_FF(&a, &b);
    fedarr_init_empty(&aT);
    nd_view_swapaxes(&a.nd, 1, 2, &aT.nd);
    fedarr_sum_FF_to(&a, &b, &aT);
    ok = 1;
    for (ip = 0; ip < nip && ok; ip++)
        for (i = 0; i < n; i++)
            for (j = 0; j < n; j++)
                ok = ok && approx_eq(fedarr_get_item_ijk(&a, j, i, ip),
                                     fedarr_get_item_ijk(&ref, i, j, ip), tol);
    check(ok, "m1: fedarr_sum_FF_to(&a, &b, &aT) transposed self-alias");
    fedarr_free(&ref);

    /* Reversed fednum_t alias: fedarr_set_all_f(&rev_f, &a) where rev_f aliases a[:, 0, 0] reversed */
    for (ip = 0; ip < nip; ip++){
        fill_known_matrix(&a, ip, n, 1.25);
    }
    {
        double orig00[4];
        for (ip = 0; ip < nip; ip++){
            orig00[ip] = fedarr_get_item_ijk(&a, 0, 0, ip);
        }
        idx3[0] = idx1[0];
        idx3[1].kind = ND_IDX_INT; idx3[1].has = 0; idx3[1].start = 0; idx3[1].stop = 0; idx3[1].step = 0; idx3[1].arr = NULL;
        idx3[2] = idx3[1];
        fednum_init_empty(&rev_f);
        nd_view_index(&a.nd, 3, idx3, &rev_f.nd);
        fedarr_set_all_f(&rev_f, &a);
        ok = 1;
        for (ip = 0; ip < nip && ok; ip++){
            double want = orig00[nip - 1 - ip];
            for (i = 0; i < n; i++){
                for (j = 0; j < n; j++){
                    ok = ok && approx_eq(fedarr_get_item_ijk(&a, i, j, ip), want, tol);
                }
            }
        }
        check(ok, "m1: fedarr_set_all_f with reversed fednum_t alias into a[:,0,0]");
    }

    /* fedarr_dotproduct_FF_to into a[:, 0, 0] */
    for (ip = 0; ip < nip; ip++){
        fill_known_matrix(&a, ip, n, 1.5);
    }
    dp_ref = fedarr_dotproduct_FF(&a, &b);
    idx3[0].kind = ND_IDX_SLICE; idx3[0].has = 0; idx3[0].start = 0; idx3[0].stop = 0; idx3[0].step = 1; idx3[0].arr = NULL;
    idx3[1].kind = ND_IDX_INT; idx3[1].has = 0; idx3[1].start = 0; idx3[1].stop = 0; idx3[1].step = 0; idx3[1].arr = NULL;
    idx3[2] = idx3[1];
    fednum_init_empty(&dp_alias);
    nd_view_index(&a.nd, 3, idx3, &dp_alias.nd);
    fedarr_dotproduct_FF_to(&a, &b, &dp_alias);
    ok = 1;
    for (ip = 0; ip < nip; ip++){
        ok = ok && approx_eq(fednum_get_item_k(&dp_alias, ip), fednum_get_item_k(&dp_ref, ip), tol);
    }
    check(ok, "m1: fedarr_dotproduct_FF_to aliasing a[:,0,0]");
    fednum_free(&dp_ref);

    /* fedarr_pnorm_to into a[:, 0, 0] */
    for (ip = 0; ip < nip; ip++){
        fill_known_matrix(&a, ip, n, 1.5);
    }
    pn_ref = fedarr_pnorm(&a, 2.0);
    fednum_init_empty(&pn_alias);
    nd_view_index(&a.nd, 3, idx3, &pn_alias.nd);
    fedarr_pnorm_to(&a, 2.0, &pn_alias);
    ok = 1;
    for (ip = 0; ip < nip; ip++){
        ok = ok && approx_eq(fednum_get_item_k(&pn_alias, ip), fednum_get_item_k(&pn_ref, ip), tol);
    }
    check(ok, "m1: fedarr_pnorm_to aliasing a[:,0,0]");
    fednum_free(&pn_ref);

    /* fednum_copy_to reversed self-alias */
    f_src = fednum_zeros(nip);
    for (k = 0; k < nip; k++){
        fednum_set_item_k_r(10.0 + (double)k, k, &f_src);
    }
    fednum_init_empty(&f_rev);
    nd_view_index(&f_src.nd, 1, idx1, &f_rev.nd);
    fednum_copy_to(&f_src, &f_rev);
    ok = 1;
    for (k = 0; k < nip; k++){
        ok = ok && (fednum_get_item_k(&f_src, k) == 10.0 + (double)(nip - 1 - k));
    }
    check(ok, "m1: fednum_copy_to reversed self-alias");
    fednum_free(&f_src);

    /* Read-only enforcement: clearing ND_WRITEABLE prevents fedarr_set_all_r from mutating */
    {
        fedarr_t ro = fedarr_zeros(2, 2, 3);
        fedarr_set_all_r(7.5, &ro);
        ro.nd.flags &= ~ND_WRITEABLE;
        fedarr_set_all_r(99.0, &ro);
        ok = 1;
        for (ip = 0; ip < 3; ip++)
            for (i = 0; i < 2; i++)
                for (j = 0; j < 2; j++)
                    ok = ok && (fedarr_get_item_ijk(&ro, i, j, ip) == 7.5);
        check(ok, "m1: read-only fedarr_set_all_r does not mutate");
        ro.nd.flags |= ND_WRITEABLE;
        fedarr_free(&ro);
    }

    /* Double elemd_allocate without elemd_end releases prior buffers cleanly */
    {
        elemd_t el = elemd_init();
        int64_t st;
        double wsum = 0.0;

        st = elemd_start(&el, 2, elLine, elkindIso, 1);
        ok = (st == 0);
        st = elemd_allocate(&el, 1);
        ok = ok && (st == 0 && elemd_is_allocated(&el));
        st = elemd_allocate(&el, 2);
        ok = ok && (st == 0 && elemd_is_allocated(&el) && el.nip > 0
                    && check_fednum_layout(&el.xi, el.nip)
                    && check_fednum_layout(&el.w, el.nip)
                    && check_fedarr_layout(&el.p_evalBasis[0], 1, 2, el.nip)
                    && nd_buffer_refs(el.xi.nd.buf) == 1
                    && nd_buffer_refs(el.w.nd.buf) == 1
                    && nd_buffer_refs(el.p_evalBasis[0].nd.buf) == 1);
        for (k = 0; k < el.nip; k++){
            wsum += fednum_get_item_k(&el.w, k);
        }
        ok = ok && approx_eq(wsum, 2.0, 1e-10);
        check(ok, "m1: double elemd_allocate without elemd_end releases prior buffers");
        elemd_free(&el);
    }

    fedarr_free(&a);
    fedarr_free(&b);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    test_layouts_and_accessors();
    test_fednum_api();
    test_fedarr_core_and_views();
    test_fedarr_algebra_and_nd_variants();
    test_det_invert_and_aliasing();
    test_elemd_lifecycle();
    test_m1_regressions();

    printf("\nSummary: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
