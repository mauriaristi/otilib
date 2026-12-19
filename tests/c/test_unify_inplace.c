/* Phase U independent C oracle tests: dense in-place layout, strided views, `_to` reuse and failure
 * preservation (PLAN-ndarray.md "Phase U", "det semantics", "OTI views and metadata";
 * PLAN-ndarray-contracts.md sections 3, 5, 7, S24; build-orch/briefs/U-oracle.md).
 *
 * Expected values come from the same operation run on compact F-order copies of the operands.
 * Written from the specification, not from the implementation. No fork().
 *
 * Allocation counter note: tools/bench/memtrack.c is a macOS-only __DATA,__interpose dylib that
 * tracks live/peak bytes (not call count) and uses C11 <stdatomic.h>; it is not linked here. For the
 * zero-allocation probe on same-layout `_to` calls with a valid `res`, this file uses the built-in
 * nd_test_fail_alloc(1) hook (which catches any nd_* allocation; raw malloc scratch is noted in
 * build-orch/u-notes/oracle.md).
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
#include <oti/dense.h>
#include <oti/core/meta.h>
#include <oti/real/ndarray/buffer.h>
#include <oti/real/ndarray/create.h>
#include <oti/real/ndarray/views.h>

static int n_failed = 0;
static uint64_t g_rng_state = 0;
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
static void rng_seed(uint64_t seed){

    g_rng_state = (seed != 0) ? seed : 0x5A17B3C9D1E2F408ULL;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static uint64_t rng_next(void){

    uint64_t x = g_rng_state;

    x ^= x << 13;
    x ^= x >> 7;
    x ^= x << 17;
    g_rng_state = x;

    return x;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static double rng_range(double lo, double hi){

    double u = (double)(rng_next() >> 11) / (double)(1ULL << 53);

    return lo + (hi - lo) * u;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int approx_eq(coeff_t a, coeff_t b, double tol){

    double diff = fabs(a - b);
    double scale = fmax(1.0, fmax(fabs(a), fabs(b)));

    return diff <= tol * scale;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int bits_eq(coeff_t a, coeff_t b){

    uint64_t ua, ub;

    memcpy(&ua, &a, sizeof(ua));
    memcpy(&ub, &b, sizeof(ub));

    return ua == ub;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Next element index in C order; returns 0 when wrapped past the end. */
static int next_c_idx(int32_t ndim, const int64_t* shape, int64_t* idx){

    int32_t d;

    for (d = ndim - 1; d >= 0; d--){
        idx[d]++;
        if (idx[d] < shape[d]){
            return 1;
        }
        idx[d] = 0;
    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int64_t total_elems(int32_t ndim, const int64_t* shape){

    int64_t n = 1;
    int32_t d;

    for (d = 0; d < ndim; d++){
        n *= shape[d];
    }

    return n;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Element offset inside one block for any descriptor layout (C, F, strided, reversed, 0-stride). */
static int64_t elem_off(const oarr_t* a, const int64_t* idx){

    int64_t off = 0;
    int32_t d;
    int32_t nd = oarr_ndim(a);

    for (d = 0; d < nd; d++){
        off += idx[d] * a->blocks.strides[1 + d];
    }

    return off;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static coeff_t get_coeff(const oarr_t* a, int64_t b, const int64_t* idx){

    const coeff_t* p = oarr_data(a);

    return p[b * oarr_bstride(a) + elem_off(a, idx)];

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void set_coeff(oarr_t* a, int64_t b, const int64_t* idx, coeff_t v){

    coeff_t* p = oarr_data(a);

    p[b * oarr_bstride(a) + elem_off(a, idx)] = v;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int elem_is_c_compact(const oarr_t* a){

    int32_t nd = oarr_ndim(a);
    int64_t expect = 1;
    int32_t d;

    for (d = nd - 1; d >= 0; d--){
        if (a->blocks.shape[1 + d] > 1 && a->blocks.strides[1 + d] != expect){
            return 0;
        }
        expect *= a->blocks.shape[1 + d];
    }

    return (oarr_size(a) <= 1) || (oarr_bstride(a) == (int64_t)oarr_size(a));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int elem_is_f_compact(const oarr_t* a){

    int32_t nd = oarr_ndim(a);
    int64_t expect = 1;
    int32_t d;

    for (d = 0; d < nd; d++){
        if (a->blocks.shape[1 + d] > 1 && a->blocks.strides[1 + d] != expect){
            return 0;
        }
        expect *= a->blocks.shape[1 + d];
    }

    return (oarr_size(a) <= 1) || (oarr_bstride(a) == (int64_t)oarr_size(a));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Fills every block and element of an array with reproducible values in [re_lo, re_hi] (real) and
 * [-im_amp, im_amp] (imaginary). */
static void fill_random(oarr_t* a, double re_lo, double re_hi, double im_amp){

    int32_t nd = oarr_ndim(a);
    int64_t shape[OTI_ND_MAXDIM];
    int64_t idx[OTI_ND_MAXDIM];
    int64_t nb = a->blocks.shape[0];
    int64_t n = total_elems(nd, &a->blocks.shape[1]);
    int32_t d;
    int64_t b;

    if (n == 0){
        return;
    }

    for (d = 0; d < nd; d++){
        shape[d] = a->blocks.shape[1 + d];
        idx[d] = 0;
    }

    do {
        set_coeff(a, 0, idx, rng_range(re_lo, re_hi));
        for (b = 1; b < nb; b++){
            set_coeff(a, b, idx, rng_range(-im_amp, im_amp));
        }
    } while (nd > 0 && next_c_idx(nd, shape, idx));

    oarr_set_act_order(a, oarr_trc_order(a));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Makes a compact F-order copy of any oarr_t (including strided, reversed, broadcast or 0-d views). */
static int make_f_copy(const oarr_t* src, oarr_t* dst){

    int32_t nd = oarr_ndim(src);
    int64_t shape[OTI_ND_MAXDIM];
    int64_t idx[OTI_ND_MAXDIM];
    int64_t nb = src->blocks.shape[0];
    int64_t b;
    int32_t d;
    int st;

    for (d = 0; d < nd; d++){
        shape[d] = src->blocks.shape[1 + d];
        idx[d] = 0;
    }

    st = oarr_zeros_nd_to(oarr_nact(src), nd, nd > 0 ? shape : NULL, ND_LAYOUT_F,
                          oarr_trc_order(src), dst);
    if (st != DN_OK){
        return st;
    }

    if (total_elems(nd, shape) > 0){
        do {
            for (b = 0; b < nb; b++){
                set_coeff(dst, b, idx, get_coeff(src, b, idx));
            }
        } while (nd > 0 && next_c_idx(nd, shape, idx));
    }

    oarr_set_act_order(dst, oarr_act_order(src));
    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Copies a compact F-order array into a freshly allocated array with the requested element layout. */
static int copy_with_layout(const oarr_t* src_f, int32_t layout, oarr_t* dst){

    int32_t nd = oarr_ndim(src_f);
    int64_t shape[OTI_ND_MAXDIM];
    int64_t idx[OTI_ND_MAXDIM];
    int64_t nb = src_f->blocks.shape[0];
    int64_t b;
    int32_t d;
    int st;

    for (d = 0; d < nd; d++){
        shape[d] = src_f->blocks.shape[1 + d];
        idx[d] = 0;
    }

    st = oarr_zeros_nd_to(oarr_nact(src_f), nd, nd > 0 ? shape : NULL, layout,
                          oarr_trc_order(src_f), dst);
    if (st != DN_OK){
        return st;
    }

    if (total_elems(nd, shape) > 0){
        do {
            for (b = 0; b < nb; b++){
                set_coeff(dst, b, idx, get_coeff(src_f, b, idx));
            }
        } while (nd > 0 && next_c_idx(nd, shape, idx));
    }

    oarr_set_act_order(dst, oarr_act_order(src_f));
    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Compares every block and element of `got` against `ref` (any layouts). */
static int compare_oarr(const oarr_t* got, const oarr_t* ref, double tol, int exact_bits,
                        const char* name){

    int32_t nd = oarr_ndim(ref);
    int64_t shape[OTI_ND_MAXDIM];
    int64_t idx[OTI_ND_MAXDIM];
    int64_t nb = ref->blocks.shape[0];
    int64_t b;
    int32_t d;
    int ok = 1;
    int reported = 0;

    if (oarr_ndim(got) != nd || oarr_nact(got) != oarr_nact(ref)
        || oarr_trc_order(got) != oarr_trc_order(ref) || got->blocks.shape[0] != nb){
        fprintf(stderr, "  meta mismatch in %s: ndim %d/%d nact %u/%u trc %u/%u nb %lld/%lld\n",
                name, oarr_ndim(got), nd, (unsigned)oarr_nact(got), (unsigned)oarr_nact(ref),
                (unsigned)oarr_trc_order(got), (unsigned)oarr_trc_order(ref),
                (long long)got->blocks.shape[0], (long long)nb);
        return 0;
    }

    for (d = 0; d < nd; d++){
        shape[d] = ref->blocks.shape[1 + d];
        idx[d] = 0;
        if (got->blocks.shape[1 + d] != shape[d]){
            fprintf(stderr, "  shape mismatch in %s axis %d: %lld vs %lld\n",
                    name, d, (long long)got->blocks.shape[1 + d], (long long)shape[d]);
            return 0;
        }
    }

    if (total_elems(nd, shape) == 0){
        return 1;
    }

    do {
        for (b = 0; b < nb; b++){
            coeff_t vg = get_coeff(got, b, idx);
            coeff_t vr = get_coeff(ref, b, idx);
            int match = exact_bits ? bits_eq(vg, vr) : approx_eq(vg, vr, tol);
            if (!match){
                ok = 0;
                if (reported < 4){
                    fprintf(stderr, "  value mismatch in %s block=%lld: got=%.17g ref=%.17g\n",
                            name, (long long)b, vg, vr);
                    reported++;
                }
            }
        }
    } while (nd > 0 && next_c_idx(nd, shape, idx));

    return ok;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Fills every element of every block with a distinct, NaN-free canary value. */
static void fill_canary(oarr_t* a, double tag){

    int64_t nb = a->blocks.shape[0];
    int32_t nd = oarr_ndim(a);
    int64_t shape[OTI_ND_MAXDIM];
    int64_t idx[OTI_ND_MAXDIM];
    int64_t b, lin = 0;
    int32_t d;

    for (d = 0; d < nd; d++){
        shape[d] = a->blocks.shape[1 + d];
        idx[d] = 0;
    }

    if (total_elems(nd, shape) == 0){
        return;
    }

    do {
        for (b = 0; b < nb; b++){
            set_coeff(a, b, idx, tag + 10000.0 * (double)b + (double)lin * 0.25);
        }
        lin++;
    } while (nd > 0 && next_c_idx(nd, shape, idx));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int check_canary_outside_box(const oarr_t* backing, double tag,
                                    int64_t i0, int64_t i1, int64_t istep,
                                    int64_t j0, int64_t j1, int64_t jstep){

    int64_t nb = backing->blocks.shape[0];
    int64_t r = backing->blocks.shape[1];
    int64_t c = backing->blocks.shape[2];
    int64_t i, j, b, lin = 0;

    for (i = 0; i < r; i++){
        for (j = 0; j < c; j++){
            int in_i = (i >= i0 && i < i1 && ((i - i0) % istep == 0));
            int in_j = (j >= j0 && j < j1 && ((j - j0) % jstep == 0));
            if (!(in_i && in_j)){
                int64_t idx[2] = {i, j};
                for (b = 0; b < nb; b++){
                    coeff_t expect = tag + 10000.0 * (double)b + (double)lin * 0.25;
                    if (!bits_eq(get_coeff(backing, b, idx), expect)){
                        fprintf(stderr, "  guard corrupted at (%lld,%lld) block=%lld\n",
                                (long long)i, (long long)j, (long long)b);
                        return 0;
                    }
                }
            }
            lin++;
        }
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static otinum_t make_scalar(bases_t nact, ord_t trc){

    otinum_t s = oti_init();
    ndir_t nimag = sshelp_ndir_total(nact, trc);
    ndir_t i;

    oti_create_empty_to(nact, trc, &s);
    s.re = rng_range(1.2, 2.5);
    for (i = 0; i < nimag; i++){
        s.p_im[i] = rng_range(-0.2, 0.2);
    }
    s.act_order = trc;

    return s;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Test 1: C-order, F-order and mixed C/F roots for elementwise ops, functions, products and matmul. */
static void test_layouts_cf_mixed(void){

    int64_t shape[2] = {5, 7};
    int64_t mshape_a[2] = {4, 6};
    int64_t mshape_b[2] = {6, 5};
    oarr_t af, bf, ac, bc, ref, got;
    oarr_t maf, mbf, mac, mbc;
    otinum_t sc, dref, dgot;
    int st;
    int c1, c2;
    const int layouts[2] = {ND_LAYOUT_F, ND_LAYOUT_C};
    const char* lnames[2] = {"F", "C"};
    char msg[160];

    oarr_init_empty(&af); oarr_init_empty(&bf);
    oarr_init_empty(&ac); oarr_init_empty(&bc);
    oarr_init_empty(&ref); oarr_init_empty(&got);
    oarr_init_empty(&maf); oarr_init_empty(&mbf);
    oarr_init_empty(&mac); oarr_init_empty(&mbc);
    dref = oti_init(); dgot = oti_init();

    check(oarr_zeros_nd_to(3, 2, shape, ND_LAYOUT_F, 2, &af) == DN_OK, "cf: alloc af");
    check(oarr_zeros_nd_to(3, 2, shape, ND_LAYOUT_F, 2, &bf) == DN_OK, "cf: alloc bf");
    fill_random(&af, 1.5, 3.0, 0.25);
    fill_random(&bf, 1.2, 2.8, 0.25);
    check(copy_with_layout(&af, ND_LAYOUT_C, &ac) == DN_OK, "cf: copy ac");
    check(copy_with_layout(&bf, ND_LAYOUT_C, &bc) == DN_OK, "cf: copy bc");
    sc = make_scalar(3, 2);

    /* Binary OO ops across F+F, F+C, C+F, C+C */
    for (c1 = 0; c1 < 2; c1++){
        for (c2 = 0; c2 < 2; c2++){
            const oarr_t* a = (c1 == 0) ? &af : &ac;
            const oarr_t* b = (c2 == 0) ? &bf : &bc;
            int same = (c1 == c2);

            oarr_free(&ref); oarr_free(&got);
            st = oarr_sum_OO_to(&af, &bf, &ref, g_dhl);
            check(st == DN_OK && oarr_sum_OO_to(a, b, &got, g_dhl) == DN_OK, "cf: sum_OO status");
            snprintf(msg, sizeof(msg), "cf: sum_OO %s+%s values", lnames[c1], lnames[c2]);
            check(compare_oarr(&got, &ref, 1e-13, 1, msg), msg);
            if (same){
                snprintf(msg, sizeof(msg), "cf: sum_OO %s+%s keeps layout", lnames[c1], lnames[c2]);
                check(c1 == 0 ? elem_is_f_compact(&got) : elem_is_c_compact(&got), msg);
            }

            oarr_free(&ref); oarr_free(&got);
            st = oarr_sub_OO_to(&af, &bf, &ref, g_dhl);
            check(st == DN_OK && oarr_sub_OO_to(a, b, &got, g_dhl) == DN_OK, "cf: sub_OO status");
            snprintf(msg, sizeof(msg), "cf: sub_OO %s-%s values", lnames[c1], lnames[c2]);
            check(compare_oarr(&got, &ref, 1e-13, 1, msg), msg);
            if (same){
                snprintf(msg, sizeof(msg), "cf: sub_OO %s-%s keeps layout", lnames[c1], lnames[c2]);
                check(c1 == 0 ? elem_is_f_compact(&got) : elem_is_c_compact(&got), msg);
            }

            oarr_free(&ref); oarr_free(&got);
            st = oarr_mul_OO_to(&af, &bf, &ref, g_dhl);
            check(st == DN_OK && oarr_mul_OO_to(a, b, &got, g_dhl) == DN_OK, "cf: mul_OO status");
            snprintf(msg, sizeof(msg), "cf: mul_OO %s*%s values", lnames[c1], lnames[c2]);
            check(compare_oarr(&got, &ref, 1e-13, 1, msg), msg);
            if (same){
                snprintf(msg, sizeof(msg), "cf: mul_OO %s*%s keeps layout", lnames[c1], lnames[c2]);
                check(c1 == 0 ? elem_is_f_compact(&got) : elem_is_c_compact(&got), msg);
            }

            oarr_free(&ref); oarr_free(&got);
            st = oarr_div_OO_to(&af, &bf, &ref, g_dhl);
            check(st == DN_OK && oarr_div_OO_to(a, b, &got, g_dhl) == DN_OK, "cf: div_OO status");
            snprintf(msg, sizeof(msg), "cf: div_OO %s/%s values", lnames[c1], lnames[c2]);
            check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);
            if (same){
                snprintf(msg, sizeof(msg), "cf: div_OO %s/%s keeps layout", lnames[c1], lnames[c2]);
                check(c1 == 0 ? elem_is_f_compact(&got) : elem_is_c_compact(&got), msg);
            }
        }
    }

    /* Mixed scalar/real and unary ops on F and C roots */
    for (c1 = 0; c1 < 2; c1++){
        const oarr_t* a = (c1 == 0) ? &af : &ac;
        int want_c = (layouts[c1] == ND_LAYOUT_C);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sum_oO_to(&sc, &af, &ref, g_dhl) == DN_OK
              && oarr_sum_oO_to(&sc, a, &got, g_dhl) == DN_OK, "cf: sum_oO status");
        snprintf(msg, sizeof(msg), "cf: sum_oO %s values+layout", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-13, 1, msg)
              && (want_c ? elem_is_c_compact(&got) : elem_is_f_compact(&got)), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sum_rO_to(2.5, &af, &ref, g_dhl) == DN_OK
              && oarr_sum_rO_to(2.5, a, &got, g_dhl) == DN_OK, "cf: sum_rO status");
        snprintf(msg, sizeof(msg), "cf: sum_rO %s values+layout", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-13, 1, msg)
              && (want_c ? elem_is_c_compact(&got) : elem_is_f_compact(&got)), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sub_oO_to(&sc, &af, &ref, g_dhl) == DN_OK
              && oarr_sub_oO_to(&sc, a, &got, g_dhl) == DN_OK, "cf: sub_oO status");
        check(compare_oarr(&got, &ref, 1e-13, 1, "cf: sub_oO values"), "cf: sub_oO values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sub_Oo_to(&af, &sc, &ref, g_dhl) == DN_OK
              && oarr_sub_Oo_to(a, &sc, &got, g_dhl) == DN_OK, "cf: sub_Oo status");
        check(compare_oarr(&got, &ref, 1e-13, 1, "cf: sub_Oo values"), "cf: sub_Oo values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sub_rO_to(3.0, &af, &ref, g_dhl) == DN_OK
              && oarr_sub_rO_to(3.0, a, &got, g_dhl) == DN_OK, "cf: sub_rO status");
        check(compare_oarr(&got, &ref, 1e-13, 1, "cf: sub_rO values"), "cf: sub_rO values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sub_Or_to(&af, 3.0, &ref, g_dhl) == DN_OK
              && oarr_sub_Or_to(a, 3.0, &got, g_dhl) == DN_OK, "cf: sub_Or status");
        check(compare_oarr(&got, &ref, 1e-13, 1, "cf: sub_Or values"), "cf: sub_Or values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_mul_oO_to(&sc, &af, &ref, g_dhl) == DN_OK
              && oarr_mul_oO_to(&sc, a, &got, g_dhl) == DN_OK, "cf: mul_oO status");
        snprintf(msg, sizeof(msg), "cf: mul_oO %s values+layout", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-13, 1, msg)
              && (want_c ? elem_is_c_compact(&got) : elem_is_f_compact(&got)), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_mul_rO_to(-1.75, &af, &ref, g_dhl) == DN_OK
              && oarr_mul_rO_to(-1.75, a, &got, g_dhl) == DN_OK, "cf: mul_rO status");
        snprintf(msg, sizeof(msg), "cf: mul_rO %s values+layout", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-13, 1, msg)
              && (want_c ? elem_is_c_compact(&got) : elem_is_f_compact(&got)), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_div_oO_to(&sc, &af, &ref, g_dhl) == DN_OK
              && oarr_div_oO_to(&sc, a, &got, g_dhl) == DN_OK, "cf: div_oO status");
        check(compare_oarr(&got, &ref, 1e-12, 0, "cf: div_oO values"), "cf: div_oO values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_div_Oo_to(&af, &sc, &ref, g_dhl) == DN_OK
              && oarr_div_Oo_to(a, &sc, &got, g_dhl) == DN_OK, "cf: div_Oo status");
        check(compare_oarr(&got, &ref, 1e-12, 0, "cf: div_Oo values"), "cf: div_Oo values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_div_rO_to(2.0, &af, &ref, g_dhl) == DN_OK
              && oarr_div_rO_to(2.0, a, &got, g_dhl) == DN_OK, "cf: div_rO status");
        check(compare_oarr(&got, &ref, 1e-12, 0, "cf: div_rO values"), "cf: div_rO values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_div_Or_to(&af, 2.0, &ref, g_dhl) == DN_OK
              && oarr_div_Or_to(a, 2.0, &got, g_dhl) == DN_OK, "cf: div_Or status");
        check(compare_oarr(&got, &ref, 1e-12, 0, "cf: div_Or values"), "cf: div_Or values");

        oarr_free(&ref); oarr_free(&got);
        check(oarr_neg_to(&af, &ref, g_dhl) == DN_OK
              && oarr_neg_to(a, &got, g_dhl) == DN_OK, "cf: neg status");
        snprintf(msg, sizeof(msg), "cf: neg %s values+layout", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-13, 1, msg)
              && (want_c ? elem_is_c_compact(&got) : elem_is_f_compact(&got)), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_exp_to(&af, &ref, g_dhl) == DN_OK
              && oarr_exp_to(a, &got, g_dhl) == DN_OK, "cf: exp status");
        snprintf(msg, sizeof(msg), "cf: exp %s values+layout", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-12, 0, msg)
              && (want_c ? elem_is_c_compact(&got) : elem_is_f_compact(&got)), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_log_to(&af, &ref, g_dhl) == DN_OK
              && oarr_log_to(a, &got, g_dhl) == DN_OK, "cf: log status");
        snprintf(msg, sizeof(msg), "cf: log %s values", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sqrt_to(&af, &ref, g_dhl) == DN_OK
              && oarr_sqrt_to(a, &got, g_dhl) == DN_OK, "cf: sqrt status");
        snprintf(msg, sizeof(msg), "cf: sqrt %s values", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_sin_to(&af, &ref, g_dhl) == DN_OK
              && oarr_sin_to(a, &got, g_dhl) == DN_OK, "cf: sin status");
        snprintf(msg, sizeof(msg), "cf: sin %s values", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_cos_to(&af, &ref, g_dhl) == DN_OK
              && oarr_cos_to(a, &got, g_dhl) == DN_OK, "cf: cos status");
        snprintf(msg, sizeof(msg), "cf: cos %s values", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);

        oarr_free(&ref); oarr_free(&got);
        check(oarr_pow_to(&af, 2.5, &ref, g_dhl) == DN_OK
              && oarr_pow_to(a, 2.5, &got, g_dhl) == DN_OK, "cf: pow status");
        snprintf(msg, sizeof(msg), "cf: pow %s values", lnames[c1]);
        check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);
    }

    /* matmul and trunc_matmul on F/C and mixed operands */
    check(oarr_zeros_nd_to(2, 2, mshape_a, ND_LAYOUT_F, 2, &maf) == DN_OK, "cf: alloc maf");
    check(oarr_zeros_nd_to(2, 2, mshape_b, ND_LAYOUT_F, 2, &mbf) == DN_OK, "cf: alloc mbf");
    fill_random(&maf, -2.0, 2.0, 0.3);
    fill_random(&mbf, -2.0, 2.0, 0.3);
    check(copy_with_layout(&maf, ND_LAYOUT_C, &mac) == DN_OK, "cf: copy mac");
    check(copy_with_layout(&mbf, ND_LAYOUT_C, &mbc) == DN_OK, "cf: copy mbc");

    for (c1 = 0; c1 < 2; c1++){
        for (c2 = 0; c2 < 2; c2++){
            const oarr_t* a = (c1 == 0) ? &maf : &mac;
            const oarr_t* b = (c2 == 0) ? &mbf : &mbc;

            oarr_free(&ref); oarr_free(&got);
            check(oarr_matmul_OO_to(&maf, &mbf, &ref, g_dhl) == DN_OK
                  && oarr_matmul_OO_to(a, b, &got, g_dhl) == DN_OK, "cf: matmul status");
            snprintf(msg, sizeof(msg), "cf: matmul %s@%s values", lnames[c1], lnames[c2]);
            check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);

            oarr_free(&ref); oarr_free(&got);
            check(oarr_trunc_matmul_OO_to(1, &maf, 1, &mbf, &ref, g_dhl) == DN_OK
                  && oarr_trunc_matmul_OO_to(1, a, 1, b, &got, g_dhl) == DN_OK,
                  "cf: trunc_matmul status");
            snprintf(msg, sizeof(msg), "cf: trunc_matmul %s@%s values", lnames[c1], lnames[c2]);
            check(compare_oarr(&got, &ref, 1e-12, 0, msg), msg);
        }
    }

    /* dot_product on C vs F (same-layout pairing: logical order) */
    check(oarr_dot_product_OO_to(&af, &bf, &dref, g_dhl) == DN_OK, "cf: dot_product F");
    check(oarr_dot_product_OO_to(&ac, &bc, &dgot, g_dhl) == DN_OK, "cf: dot_product C");
    {
        int ok = approx_eq(dgot.re, dref.re, 1e-12) && dgot.nact == dref.nact
                 && dgot.trc_order == dref.trc_order;
        ndir_t i, nimag = sshelp_ndir_total(dref.nact, dref.trc_order);
        for (i = 0; ok && i < nimag; i++){
            if (!approx_eq(dgot.p_im[i], dref.p_im[i], 1e-12)){
                ok = 0;
            }
        }
        check(ok, "cf: dot_product C matches F");
    }

    oti_free(&sc); oti_free(&dref); oti_free(&dgot);
    oarr_free(&af); oarr_free(&bf); oarr_free(&ac); oarr_free(&bc);
    oarr_free(&ref); oarr_free(&got);
    oarr_free(&maf); oarr_free(&mbf); oarr_free(&mac); oarr_free(&mbc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Test 2: Strided views (steps, negative steps, transpose, broadcast axis of length 1, 0-d) through
 * the strided driver vs compact F-order copies; guard elements around the destination. */
static void test_strided_views_and_guards(void){

    int64_t bshape[2] = {10, 12};
    int64_t zshape[2] = {1, 4};
    int64_t col_shape[2] = {3, 1};
    int64_t bcast_shape[3] = {4, 3, 4};
    oarr_t back_a, back_b, back_dst;
    oarr_t va, vb, vdst, ta, tb, ref, got;
    oarr_t zrow, zcol, z0, z0_b;
    ndarr_t tmp_nd;
    oarr_t bview;
    nd_index_t idx[2];
    nd_index_t ell;
    int32_t perm[2] = {1, 0};

    oarr_init_empty(&back_a); oarr_init_empty(&back_b); oarr_init_empty(&back_dst);
    oarr_init_empty(&va); oarr_init_empty(&vb); oarr_init_empty(&vdst);
    oarr_init_empty(&ta); oarr_init_empty(&tb);
    oarr_init_empty(&ref); oarr_init_empty(&got);
    oarr_init_empty(&zrow); oarr_init_empty(&zcol);
    oarr_init_empty(&z0); oarr_init_empty(&z0_b);
    oarr_init_empty(&bview);

    check(oarr_zeros_nd_to(2, 2, bshape, ND_LAYOUT_F, 2, &back_a) == DN_OK, "strided: back_a");
    check(oarr_zeros_nd_to(2, 2, bshape, ND_LAYOUT_C, 2, &back_b) == DN_OK, "strided: back_b");
    check(oarr_zeros_nd_to(2, 2, bshape, ND_LAYOUT_F, 2, &back_dst) == DN_OK, "strided: back_dst");
    fill_random(&back_a, 1.5, 3.0, 0.25);
    fill_random(&back_b, 1.2, 2.8, 0.25);

    /* Case A: positive non-unit steps on A (F), negative steps on B (C), guard dst */
    memset(idx, 0, sizeof(idx));
    idx[0].kind = ND_IDX_SLICE; idx[0].has = ND_HAS_START | ND_HAS_STOP | ND_HAS_STEP;
    idx[0].start = 1; idx[0].stop = 9; idx[0].step = 2; /* len 4 */
    idx[1].kind = ND_IDX_SLICE; idx[1].has = ND_HAS_START | ND_HAS_STOP | ND_HAS_STEP;
    idx[1].start = 1; idx[1].stop = 11; idx[1].step = 2; /* len 5 */
    check(oarr_view_index(&back_a, 2, idx, &va) == DN_OK, "strided: view va (step +2)");

    idx[0].start = 8; idx[0].stop = 0; idx[0].step = -2; /* len 4 */
    idx[1].start = 10; idx[1].stop = 0; idx[1].step = -2; /* len 5 */
    check(oarr_view_index(&back_b, 2, idx, &vb) == DN_OK, "strided: view vb (step -2)");

    check(make_f_copy(&va, &ta) == DN_OK, "strided: compact ta");
    check(make_f_copy(&vb, &tb) == DN_OK, "strided: compact tb");

    check(oarr_mul_OO_to(&ta, &tb, &ref, g_dhl) == DN_OK, "strided: ref mul");
    check(oarr_mul_OO_to(&va, &vb, &got, g_dhl) == DN_OK, "strided: view mul");
    check(compare_oarr(&got, &ref, 1e-13, 1, "strided: step +2 / -2 mul matches compact"),
          "strided: step +2 / -2 mul matches compact");

    /* Write into a guarded strided destination (step +2 in both axes, surrounded by canaries) */
    fill_canary(&back_dst, 777.0);
    oarr_set_act_order(&back_dst, 2);
    idx[0].start = 1; idx[0].stop = 9; idx[0].step = 2;
    idx[1].start = 1; idx[1].stop = 11; idx[1].step = 2;
    check(oarr_view_index(&back_dst, 2, idx, &vdst) == DN_OK, "strided: view vdst");
    {
        coeff_t* p0 = oarr_data(&vdst);
        bases_t cap0 = oarr_capacity(&vdst);
        check(oarr_sum_OO_to(&va, &vb, &vdst, g_dhl) == DN_OK, "strided: sum into guarded vdst");
        check(oarr_data(&vdst) == p0 && oarr_capacity(&vdst) == cap0,
              "strided: guarded vdst ptr/cap unchanged");
    }
    check(oarr_sum_OO_to(&ta, &tb, &ref, g_dhl) == DN_OK, "strided: ref sum");
    check(compare_oarr(&vdst, &ref, 1e-13, 1, "strided: guarded vdst values"),
          "strided: guarded vdst values");
    check(check_canary_outside_box(&back_dst, 777.0, 1, 9, 2, 1, 11, 2),
          "strided: guard elements untouched after write");

    /* Case B: transposed views into unary and matmul */
    oarr_free(&va); oarr_free(&vb); oarr_free(&ta); oarr_free(&tb);
    oarr_free(&ref); oarr_free(&got);
    check(oarr_view_transpose(&back_a, 2, perm, &va) == DN_OK, "strided: transpose va");
    check(oarr_view_transpose(&back_b, 2, perm, &vb) == DN_OK, "strided: transpose vb");
    check(make_f_copy(&va, &ta) == DN_OK && make_f_copy(&vb, &tb) == DN_OK, "strided: transpose copies");
    check(oarr_exp_to(&ta, &ref, g_dhl) == DN_OK && oarr_exp_to(&va, &got, g_dhl) == DN_OK,
          "strided: exp on transposed view");
    check(compare_oarr(&got, &ref, 1e-12, 0, "strided: exp(transpose) matches compact"),
          "strided: exp(transpose) matches compact");
    /* matmul on transposed view (12x10) @ (10x12) */
    oarr_free(&vb); oarr_free(&tb); oarr_free(&ref); oarr_free(&got);
    memset(&ell, 0, sizeof(ell));
    ell.kind = ND_IDX_ELLIPSIS;
    check(oarr_view_index(&back_b, 1, &ell, &vb) == DN_OK, "strided: view vb identity");
    check(make_f_copy(&vb, &tb) == DN_OK, "strided: compact tb for matmul");
    check(oarr_matmul_OO_to(&ta, &tb, &ref, g_dhl) == DN_OK
          && oarr_matmul_OO_to(&va, &vb, &got, g_dhl) == DN_OK, "strided: matmul transpose");
    check(compare_oarr(&got, &ref, 1e-12, 0, "strided: matmul(T, B) matches compact"),
          "strided: matmul(T, B) matches compact");

    /* Case C: broadcasting length-1 axes and explicit stride-0 broadcast view */
    check(oarr_zeros_nd_to(2, 2, zshape, ND_LAYOUT_F, 2, &zrow) == DN_OK, "strided: zrow (1,4)");
    check(oarr_zeros_nd_to(2, 2, col_shape, ND_LAYOUT_C, 2, &zcol) == DN_OK, "strided: zcol (3,1)");
    fill_random(&zrow, 1.0, 2.0, 0.2);
    fill_random(&zcol, 1.0, 2.0, 0.2);
    oarr_free(&ref); oarr_free(&got); oarr_free(&ta); oarr_free(&tb);
    check(make_f_copy(&zrow, &ta) == DN_OK && make_f_copy(&zcol, &tb) == DN_OK, "strided: bcast copies");
    check(oarr_mul_OO_to(&ta, &tb, &ref, g_dhl) == DN_OK
          && oarr_mul_OO_to(&zrow, &zcol, &got, g_dhl) == DN_OK, "strided: bcast (1,4)*(3,1)");
    check(compare_oarr(&got, &ref, 1e-13, 1, "strided: bcast (1,4)*(3,1) values"),
          "strided: bcast (1,4)*(3,1) values");

    /* Explicit stride-0 broadcast view via nd_view_broadcast_to on (nblocks, 3, 1) -> (nblocks, 3, 4) */
    nd_init_empty(&tmp_nd);
    bcast_shape[0] = zcol.blocks.shape[0];
    bcast_shape[1] = 3;
    bcast_shape[2] = 4;
    check(nd_view_broadcast_to(&zcol.blocks, 3, bcast_shape, &tmp_nd) == OTI_OK,
          "strided: nd_view_broadcast_to");
    check(nd_view_retain(&tmp_nd, &bview.blocks) == OTI_OK, "strided: retain bcast view");
    bview.meta = oti_meta_retain(zcol.meta);
    bview.cap = 0;
    bview.flags = OARR_VIEW;
    oarr_free(&ta); oarr_free(&ref); oarr_free(&got);
    check(make_f_copy(&bview, &ta) == DN_OK, "strided: compact copy of stride-0 view");
    check(oarr_sum_OO_to(&ta, &ta, &ref, g_dhl) == DN_OK
          && oarr_sum_OO_to(&bview, &bview, &got, g_dhl) == DN_OK, "strided: sum stride-0 view");
    check(compare_oarr(&got, &ref, 1e-13, 1, "strided: stride-0 broadcast view values"),
          "strided: stride-0 broadcast view values");
    oarr_free(&bview);

    /* Case D: 0-d arrays (alone and broadcast with 2-D) */
    check(oarr_zeros_nd_to(2, 0, NULL, ND_LAYOUT_F, 2, &z0) == DN_OK, "strided: z0 (0-d)");
    check(oarr_zeros_nd_to(2, 0, NULL, ND_LAYOUT_F, 2, &z0_b) == DN_OK, "strided: z0_b (0-d)");
    fill_random(&z0, 1.5, 2.5, 0.25);
    fill_random(&z0_b, 1.5, 2.5, 0.25);
    oarr_free(&ref); oarr_free(&got);
    check(oarr_mul_OO_to(&z0, &z0_b, &ref, g_dhl) == DN_OK, "strided: 0-d * 0-d");
    check(oarr_ndim(&ref) == 0, "strided: 0-d * 0-d keeps ndim 0");
    check(oarr_mul_OO_to(&z0, &zrow, &got, g_dhl) == DN_OK, "strided: 0-d * (1,4)");
    check(oarr_ndim(&got) == 2 && oarr_shape(&got, 0) == 1 && oarr_shape(&got, 1) == 4,
          "strided: 0-d * (1,4) shape");

    oarr_free(&back_a); oarr_free(&back_b); oarr_free(&back_dst);
    oarr_free(&va); oarr_free(&vb); oarr_free(&vdst);
    oarr_free(&ta); oarr_free(&tb); oarr_free(&ref); oarr_free(&got);
    oarr_free(&zrow); oarr_free(&zcol); oarr_free(&z0); oarr_free(&z0_b);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Test 3: `_to` reuse, reservation kept, overlap, READONLY/BUSY rules, failing call leaves `res`
 * unchanged (including stacked oarr_det_nd_to with a singular matrix late in the stack). */
static void test_to_inplace_rules(void){

    int64_t shape[2] = {4, 5};
    int64_t bad_shape[2] = {3, 5};
    int64_t stack_shape[3] = {4, 4, 4};
    int64_t batch_shape[1] = {4};
    int64_t s_idx[3];
    oarr_t a, b, res, ref, bad, view, stack, det_res, det_sent;
    ndarr_t exp;
    const coeff_t* p0;
    bases_t cap0;
    ord_t trc0;
    int st;
    int64_t k, i, j;

    oarr_init_empty(&a); oarr_init_empty(&b); oarr_init_empty(&res);
    oarr_init_empty(&ref); oarr_init_empty(&bad); oarr_init_empty(&view);
    oarr_init_empty(&stack); oarr_init_empty(&det_res); oarr_init_empty(&det_sent);
    nd_init_empty(&exp);

    /* Same-layout valid `res`: pointer & capacity unchanged, reservation kept, zero nd_* allocs */
    check(oarr_zeros_nd_to(2, 2, shape, ND_LAYOUT_F, 2, &a) == DN_OK, "to: alloc a");
    check(oarr_zeros_nd_to(2, 2, shape, ND_LAYOUT_F, 2, &b) == DN_OK, "to: alloc b");
    fill_random(&a, 1.5, 3.0, 0.25);
    fill_random(&b, 1.2, 2.5, 0.25);

    check(oarr_zeros_nd_to(4, 2, shape, ND_LAYOUT_F, 3, &res) == DN_OK, "to: reserve res (4, trc 3)");
    p0 = oarr_data(&res);
    cap0 = oarr_capacity(&res);
    trc0 = oarr_trc_order(&res);

    nd_test_fail_alloc(1);
    st = oarr_sum_OO_to(&a, &b, &res, g_dhl);
    nd_test_fail_alloc(0);
    check(st == DN_OK, "to: same-layout sum_OO succeeds with zero nd_* allocs");
    check(oarr_data(&res) == p0, "to: buffer pointer unchanged for valid res");
    check(oarr_capacity(&res) == cap0, "to: capacity unchanged for valid res");
    check(oarr_trc_order(&res) >= trc0 && oarr_nact(&res) >= 4, "to: reservation kept on res");

    /* Exact pointer/cap check for C-order same-layout valid `res` */
    {
        oarr_t ac, bc, rc;
        const coeff_t* pc;
        bases_t capc;
        oarr_init_empty(&ac); oarr_init_empty(&bc); oarr_init_empty(&rc);
        check(copy_with_layout(&a, ND_LAYOUT_C, &ac) == DN_OK
              && copy_with_layout(&b, ND_LAYOUT_C, &bc) == DN_OK
              && oarr_zeros_nd_to(2, 2, shape, ND_LAYOUT_C, 2, &rc) == DN_OK, "to: C-order setup");
        pc = oarr_data(&rc);
        capc = oarr_capacity(&rc);
        nd_test_fail_alloc(1);
        st = oarr_mul_OO_to(&ac, &bc, &rc, g_dhl);
        nd_test_fail_alloc(0);
        check(st == DN_OK, "to: C-order same-layout mul_OO succeeds with zero nd_* allocs");
        check(oarr_data(&rc) == pc && oarr_capacity(&rc) == capc,
              "to: C-order mul_OO buffer ptr and cap unchanged");
        check(oarr_mul_OO_to(&a, &b, &ref, g_dhl) == DN_OK
              && compare_oarr(&rc, &ref, 1e-13, 1, "to: C-order mul_OO values"),
              "to: C-order mul_OO values");
        oarr_free(&ac); oarr_free(&bc); oarr_free(&rc);
    }

    /* Overlap: res aliases operand (sum, mul, matmul, transpose) */
    {
        oarr_t oa, ob, oa_ref, mm_a, mm_b, mm_ref, tr_a, tr_ref;
        int64_t sq[2] = {4, 4};
        nd_index_t s1[2], s2[2];
        oarr_t v1, v2;

        oarr_init_empty(&oa); oarr_init_empty(&ob); oarr_init_empty(&oa_ref);
        oarr_init_empty(&mm_a); oarr_init_empty(&mm_b); oarr_init_empty(&mm_ref);
        oarr_init_empty(&tr_a); oarr_init_empty(&tr_ref);
        oarr_init_empty(&v1); oarr_init_empty(&v2);

        check(oarr_copy_to(&a, &oa) == DN_OK && oarr_copy_to(&b, &ob) == DN_OK, "overlap: copy");
        check(oarr_sum_OO_to(&a, &b, &oa_ref, g_dhl) == DN_OK, "overlap: sum ref");
        check(oarr_sum_OO_to(&oa, &ob, &oa, g_dhl) == DN_OK, "overlap: sum self");
        check(compare_oarr(&oa, &oa_ref, 1e-13, 1, "overlap: sum self values"),
              "overlap: sum self values");

        /* Partial overlap: A[1:, :] = A[:-1, :] + A[1:, :] */
        check(oarr_copy_to(&a, &oa) == DN_OK, "overlap: recopy");
        memset(s1, 0, sizeof(s1)); memset(s2, 0, sizeof(s2));
        s1[0].kind = ND_IDX_SLICE; s1[0].has = ND_HAS_START | ND_HAS_STOP; s1[0].start = 0; s1[0].stop = 3;
        s1[1].kind = ND_IDX_SLICE;
        s2[0].kind = ND_IDX_SLICE; s2[0].has = ND_HAS_START | ND_HAS_STOP; s2[0].start = 1; s2[0].stop = 4;
        s2[1].kind = ND_IDX_SLICE;
        check(oarr_view_index(&oa, 2, s1, &v1) == DN_OK
              && oarr_view_index(&oa, 2, s2, &v2) == DN_OK, "overlap: partial views");
        {
            oarr_t c1, c2;
            oarr_init_empty(&c1); oarr_init_empty(&c2);
            check(make_f_copy(&v1, &c1) == DN_OK && make_f_copy(&v2, &c2) == DN_OK, "overlap: ref copy");
            check(oarr_sum_OO_to(&c1, &c2, &oa_ref, g_dhl) == DN_OK, "overlap: partial ref");
            check(oarr_sum_OO_to(&v1, &v2, &v2, g_dhl) == DN_OK, "overlap: partial write");
            check(compare_oarr(&v2, &oa_ref, 1e-13, 1, "overlap: partial values"),
                  "overlap: partial values");
            oarr_free(&c1); oarr_free(&c2);
        }
        oarr_free(&v1); oarr_free(&v2);

        check(oarr_zeros_nd_to(2, 2, sq, ND_LAYOUT_F, 2, &mm_a) == DN_OK
              && oarr_zeros_nd_to(2, 2, sq, ND_LAYOUT_F, 2, &mm_b) == DN_OK, "overlap: matmul alloc");
        fill_random(&mm_a, -2.0, 2.0, 0.25);
        fill_random(&mm_b, -2.0, 2.0, 0.25);
        check(oarr_matmul_OO_to(&mm_a, &mm_b, &mm_ref, g_dhl) == DN_OK
              && oarr_matmul_OO_to(&mm_a, &mm_b, &mm_a, g_dhl) == DN_OK, "overlap: matmul self");
        check(compare_oarr(&mm_a, &mm_ref, 1e-12, 0, "overlap: matmul self values"),
              "overlap: matmul self values");

        check(oarr_copy_to(&a, &tr_a) == DN_OK
              && oarr_transpose_to(&a, &tr_ref, g_dhl) == DN_OK
              && oarr_transpose_to(&tr_a, &tr_a, g_dhl) == DN_OK, "overlap: transpose self");
        check(compare_oarr(&tr_a, &tr_ref, 1e-13, 1, "overlap: transpose self values"),
              "overlap: transpose self values");

        oarr_free(&oa); oarr_free(&ob); oarr_free(&oa_ref);
        oarr_free(&mm_a); oarr_free(&mm_b); oarr_free(&mm_ref);
        oarr_free(&tr_a); oarr_free(&tr_ref);
    }

    /* Read-only `res` -> OTI_ERR_READONLY, leaves res unchanged */
    {
        oarr_t ro, snap;
        oarr_init_empty(&ro); oarr_init_empty(&snap);
        check(oarr_zeros_nd_to(2, 2, shape, ND_LAYOUT_F, 2, &ro) == DN_OK, "readonly: alloc");
        fill_canary(&ro, 333.0);
        check(make_f_copy(&ro, &snap) == DN_OK, "readonly: snap");
        ro.blocks.flags &= ~ND_WRITEABLE;
        st = oarr_sum_OO_to(&a, &b, &ro, g_dhl);
        check(st == OTI_ERR_READONLY, "readonly: sum_OO returns OTI_ERR_READONLY");
        check(compare_oarr(&ro, &snap, 0.0, 1, "readonly: ro unchanged"), "readonly: ro unchanged");
        ro.blocks.flags |= ND_WRITEABLE;
        oarr_free(&ro); oarr_free(&snap);
    }

    /* Shared root / view `res` needing layout growth -> OTI_ERR_BUSY, leaves res unchanged */
    {
        oarr_t big, small, snap;
        nd_index_t all[2];
        oarr_init_empty(&big); oarr_init_empty(&small); oarr_init_empty(&snap);
        memset(all, 0, sizeof(all));
        all[0].kind = ND_IDX_SLICE; all[1].kind = ND_IDX_SLICE;

        check(oarr_zeros_nd_to(3, 2, shape, ND_LAYOUT_F, 3, &big) == DN_OK, "busy: alloc big");
        check(oarr_zeros_nd_to(1, 2, shape, ND_LAYOUT_F, 1, &small) == DN_OK, "busy: alloc small");
        fill_random(&big, 1.0, 2.0, 0.2);
        fill_canary(&small, 555.0);
        check(make_f_copy(&small, &snap) == DN_OK, "busy: snap");

        check(oarr_view_index(&small, 2, all, &view) == DN_OK, "busy: create live view");
        st = oarr_sum_OO_to(&big, &big, &small, g_dhl);
        check(st == OTI_ERR_BUSY, "busy: sum_OO into shared root returns OTI_ERR_BUSY");
        check(compare_oarr(&small, &snap, 0.0, 1, "busy: shared root unchanged"),
              "busy: shared root unchanged");
        st = oarr_sum_OO_to(&big, &big, &view, g_dhl);
        check(st == OTI_ERR_BUSY, "busy: sum_OO into view returns OTI_ERR_BUSY");
        oarr_free(&view);

        check(nd_export(&small.blocks, 0, &exp) == OTI_OK, "busy: create export");
        st = oarr_sum_OO_to(&big, &big, &small, g_dhl);
        check(st == OTI_ERR_BUSY, "busy: sum_OO into exported root returns OTI_ERR_BUSY");
        nd_release(&exp);

        oarr_free(&big); oarr_free(&small); oarr_free(&snap);
    }

    /* Failing call leaves `res` unchanged: shape mismatch */
    {
        oarr_t snap;
        oarr_init_empty(&snap);
        check(oarr_zeros_nd_to(2, 2, bad_shape, ND_LAYOUT_F, 2, &bad) == DN_OK, "fail: alloc bad");
        fill_canary(&res, 999.0);
        check(make_f_copy(&res, &snap) == DN_OK, "fail: snap res");
        p0 = oarr_data(&res);
        cap0 = oarr_capacity(&res);
        st = oarr_sum_OO_to(&a, &bad, &res, g_dhl);
        check(st != DN_OK, "fail: shape mismatch returns error");
        check(oarr_data(&res) == p0 && oarr_capacity(&res) == cap0
              && compare_oarr(&res, &snap, 0.0, 1, "fail: res unchanged after shape error"),
              "fail: res unchanged after shape error");
        oarr_free(&snap);
    }

    /* Failing call leaves `res` unchanged: stacked oarr_det_nd_to with singular matrix at index 3 */
    check(oarr_zeros_nd_to(2, 3, stack_shape, ND_LAYOUT_F, 2, &stack) == DN_OK, "det stack: alloc");
    for (k = 0; k < 4; k++){
        for (i = 0; i < 4; i++){
            for (j = 0; j < 4; j++){
                s_idx[0] = k; s_idx[1] = i; s_idx[2] = j;
                set_coeff(&stack, 0, s_idx, (i == j) ? 2.0 : 0.1 * (double)(i + j));
            }
        }
        /* Make the last matrix (k == 3) exactly singular by zeroing row 2 of the real part. */
        if (k == 3){
            for (j = 0; j < 4; j++){
                s_idx[0] = 3; s_idx[1] = 2; s_idx[2] = j;
                set_coeff(&stack, 0, s_idx, 0.0);
            }
        }
        /* Put a nonzero imaginary entry on every matrix. */
        s_idx[0] = k; s_idx[1] = 0; s_idx[2] = 0;
        set_coeff(&stack, 1, s_idx, 1.5);
    }
    oarr_set_act_order(&stack, 1);

    check(oarr_zeros_nd_to(2, 1, batch_shape, ND_LAYOUT_F, 2, &det_res) == DN_OK,
          "det stack: alloc sentinel res");
    fill_canary(&det_res, 4242.0);
    oarr_set_act_order(&det_res, 2);
    check(make_f_copy(&det_res, &det_sent) == DN_OK, "det stack: snapshot sentinel");
    p0 = oarr_data(&det_res);
    cap0 = oarr_capacity(&det_res);

    st = oarr_det_nd_to(&stack, OARR_DET_ERROR, &det_res, g_dhl);
    check(st > 0, "det stack: late singular matrix returns info > 0");
    check(oarr_data(&det_res) == p0 && oarr_capacity(&det_res) == cap0,
          "det stack: res pointer and capacity unchanged on failure");
    check(compare_oarr(&det_res, &det_sent, 0.0, 1, "det stack: sentinel values unchanged on failure"),
          "det stack: sentinel values unchanged on failure");

    oarr_free(&a); oarr_free(&b); oarr_free(&res); oarr_free(&ref); oarr_free(&bad);
    oarr_free(&stack); oarr_free(&det_res); oarr_free(&det_sent);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load(NULL, &g_dhl);
    rng_seed(0xD35E1A2B3C4D5E6FULL);

    test_layouts_cf_mixed();
    test_strided_views_and_guards();
    test_to_inplace_rules();

    dhelp_free(&g_dhl);

    if (n_failed != 0){
        fprintf(stderr, "%d unify inplace test(s) failed.\n", n_failed);
        return 1;
    }

    printf("C unify inplace tests passed successfully.\n");
    return 0;

}
// -------------------------------------------------------------------------------------------------------
