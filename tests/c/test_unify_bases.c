/* Phase U independent C oracle tests: semi-sparse SoA basis unions, remap tables, differing
 * truncation orders, and the documented zero-skip rule (PLAN-ndarray.md "Phase U";
 * build-orch/briefs/U-oracle.md).
 *
 * Expected values come from the frozen sparse C oracle (arrso_t / sotinum_t) on the same global
 * directions and data. Written from the specification, not from the implementation. No fork().
 *
 * Field access isolation: the tiny static inline helpers ss_* below are the only places that read
 * oarrss_t struct fields directly, so Milestone 3 only has to update these helpers when oarrss_t
 * moves onto ndarr_t + oti_meta_t.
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
#include <oti/semisparse.h>

static int n_failed = 0;
static uint64_t g_rng_state = 0;

/* Local accessors isolating oarrss_t fields (unified oarr_t + OTI_META_BASES). */
static inline bases_t ss_nbases(const oarrss_t* a){ return oarrss_nbases(a); }
static inline const bases_t* ss_bases(const oarrss_t* a){ return oarrss_bases(a); }
static inline ord_t ss_trc(const oarrss_t* a){ return oarrss_trc_order(a); }
static inline void ss_set_act(oarrss_t* a, ord_t act){ oarrss_set_act_order(a, act); }
static inline uint64_t ss_nrows(const oarrss_t* a){ return oarrss_nrows(a); }
static inline uint64_t ss_ncols(const oarrss_t* a){ return oarrss_ncols(a); }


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

    g_rng_state = (seed != 0) ? seed : 0xBA5E123456789ABFULL;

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
static int bases_equal_sorted_union(const oarrss_t* res, const bases_t* ba, bases_t na,
                                    const bases_t* bb, bases_t nb){

    bases_t u[64];
    bases_t dummy = 0;
    bases_t ku, i;

    ku = sshelp_union_bases(na > 0 ? ba : &dummy, na, nb > 0 ? bb : &dummy, nb, u, NULL, NULL);

    if (ss_nbases(res) != ku){
        fprintf(stderr, "  union length mismatch: got %u expected %u\n",
                (unsigned)ss_nbases(res), (unsigned)ku);
        return 0;
    }

    for (i = 0; i < ku; i++){
        if (ss_bases(res)[i] != u[i]){
            fprintf(stderr, "  union base[%u] mismatch: got %u expected %u\n",
                    (unsigned)i, (unsigned)ss_bases(res)[i], (unsigned)u[i]);
            return 0;
        }
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Builds a random sotinum_t over `bases` (setting order-1 entries explicitly so oarrss_from_arrso
 * retains the exact requested active set when trc >= 1). */
static sotinum_t build_soti_elem(const bases_t* bases, bases_t k, ord_t trc, double density,
                                 coeff_t re, dhelpl_t dhl){

    sotinum_t num = soti_createEmpty(trc, dhl);
    ord_t p;
    bases_t i;

    soti_set_item(re, 0, 0, &num, dhl);

    if (trc >= 1){
        for (i = 0; i < k; i++){
            double v = (rng_range(0.0, 1.0) < density) ? rng_range(-0.3, 0.3) : 0.0;
            soti_set_item(v, (imdir_t)(bases[i] - 1), 1, &num, dhl);
        }
    }

    for (p = 2; p <= trc; p++){
        bases_t u[8];
        ndir_t ndir = sshelp_ndir_order(k, p);
        ndir_t j;

        if (ndir == 0){
            continue;
        }

        memset(u, 0, sizeof(u));
        for (j = 0; j < ndir; j++){
            if (rng_range(0.0, 1.0) < density){
                bases_t g[8];
                ord_t ii;
                imdir_t gidx;

                for (ii = 0; ii < p; ii++){
                    g[ii] = bases[u[ii]];
                }
                gidx = sshelp_global_rank(g, p);
                soti_set_item(rng_range(-0.25, 0.25), gidx, p, &num, dhl);
            }
            sshelp_next_dir(u, p, k);
        }
    }

    return num;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static arrso_t build_arrso_op(uint64_t nrows, uint64_t ncols, const bases_t* bases, bases_t k,
                              ord_t trc, double density, double re_lo, double re_hi, dhelpl_t dhl){

    arrso_t arr = arrso_zeros_bases(nrows, ncols, 0, trc, dhl);
    uint64_t e;

    for (e = 0; e < arr.size; e++){
        sotinum_t tmp = build_soti_elem(bases, k, trc, density, rng_range(re_lo, re_hi), dhl);
        soti_copy_to(&tmp, &arr.p_data[e], dhl);
        soti_free(&tmp);
    }

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Compares every element and every direction of `res`'s active set against the sparse oracle, AND
 * verifies no nonzero direction of the sparse oracle is missing from `res`. */
static int compare_oarrss_arrso(const oarrss_t* res, arrso_t* oracle, dhelpl_t dhl, double tol,
                                const char* name){

    uint64_t i, j;
    int ok = 1, reported = 0;

    if (ss_nrows(res) != oracle->nrows || ss_ncols(res) != oracle->ncols){
        fprintf(stderr, "  shape mismatch %s: (%llu,%llu) vs (%llu,%llu)\n", name,
                (unsigned long long)ss_nrows(res), (unsigned long long)ss_ncols(res),
                (unsigned long long)oracle->nrows, (unsigned long long)oracle->ncols);
        return 0;
    }

    for (i = 0; i < ss_nrows(res); i++){
        for (j = 0; j < ss_ncols(res); j++){
            ssotinum_t item = oarrss_get_item(i, j, res);
            sotinum_t* oe = &oracle->p_data[j + i * oracle->ncols];
            ord_t p;

            if (!approx_eq(item.re, oe->re, tol)){
                ok = 0;
                if (reported < 4){
                    fprintf(stderr, "  real mismatch %s (%llu,%llu): ss=%.17g sp=%.17g\n",
                            name, (unsigned long long)i, (unsigned long long)j, item.re, oe->re);
                    reported++;
                }
            }

            /* Every direction in res against oracle. */
            for (p = 1; p <= item.trc_order; p++){
                ndir_t ndir = sshelp_ndir_order(item.nbases, p);
                ndir_t li;
                for (li = 0; li < ndir; li++){
                    imdir_t gidx;
                    coeff_t v1, v2;
                    sshelp_local_to_global(li, p, item.p_bases, item.nbases, &gidx);
                    v1 = ssoti_get_item(gidx, p, &item);
                    v2 = soti_get_item(gidx, p, oe, dhl);
                    if (!approx_eq(v1, v2, tol)){
                        ok = 0;
                        if (reported < 4){
                            fprintf(stderr, "  mismatch %s (%llu,%llu) p=%u g=%llu: ss=%.17g sp=%.17g\n",
                                    name, (unsigned long long)i, (unsigned long long)j,
                                    (unsigned)p, (unsigned long long)gidx, v1, v2);
                            reported++;
                        }
                    }
                }
            }

            /* Every nonzero direction in oracle must match res (catches dropped bases/orders). */
            for (p = 1; p <= oe->trc_order; p++){
                ndir_t k;
                if (oe->p_nnz == NULL){
                    break;
                }
                for (k = 0; k < oe->p_nnz[p - 1]; k++){
                    imdir_t gidx = oe->p_idx[p - 1][k];
                    coeff_t v2 = oe->p_im[p - 1][k];
                    coeff_t v1 = ssoti_get_item(gidx, p, &item);
                    if (!approx_eq(v1, v2, tol)){
                        ok = 0;
                        if (reported < 4){
                            fprintf(stderr, "  missing %s (%llu,%llu) p=%u g=%llu: ss=%.17g sp=%.17g\n",
                                    name, (unsigned long long)i, (unsigned long long)j,
                                    (unsigned)p, (unsigned long long)gidx, v1, v2);
                            reported++;
                        }
                    }
                }
            }

            ssoti_free(&item);
        }
    }

    return ok;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int compare_ssoti_soti(const ssotinum_t* ss, sotinum_t* sp, dhelpl_t dhl, double tol,
                              const char* name){

    ord_t p;
    int ok = 1;

    if (!approx_eq(ss->re, sp->re, tol)){
        fprintf(stderr, "  scalar real mismatch %s: ss=%.17g sp=%.17g\n", name, ss->re, sp->re);
        return 0;
    }

    for (p = 1; p <= ss->trc_order; p++){
        ndir_t ndir = sshelp_ndir_order(ss->nbases, p);
        ndir_t li;
        for (li = 0; li < ndir; li++){
            imdir_t gidx;
            sshelp_local_to_global(li, p, ss->p_bases, ss->nbases, &gidx);
            if (!approx_eq(ssoti_get_item(gidx, p, ss), soti_get_item(gidx, p, sp, dhl), tol)){
                fprintf(stderr, "  scalar mismatch %s p=%u g=%llu\n",
                        name, (unsigned)p, (unsigned long long)gidx);
                ok = 0;
            }
        }
    }

    for (p = 1; p <= sp->trc_order; p++){
        ndir_t k;
        if (sp->p_nnz == NULL){
            break;
        }
        for (k = 0; k < sp->p_nnz[p - 1]; k++){
            imdir_t gidx = sp->p_idx[p - 1][k];
            if (!approx_eq(ssoti_get_item(gidx, p, ss), sp->p_im[p - 1][k], tol)){
                fprintf(stderr, "  scalar missing %s p=%u g=%llu\n",
                        name, (unsigned)p, (unsigned long long)gidx);
                ok = 0;
            }
        }
    }

    return ok;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void run_pair_case(const char* label, const bases_t* ba, bases_t na,
                          const bases_t* bb, bases_t nb, ord_t trc_a, ord_t trc_b,
                          int do_linalg, dhelpl_t dhl){

    uint64_t nr = 2, nc = (do_linalg ? 2 : 3);
    ord_t max_trc = (trc_a > trc_b) ? trc_a : trc_b;
    double tol = (max_trc >= 4) ? 1e-10 : 1e-12;
    arrso_t ao, bo, ro, mo, co;
    oarrss_t as, bs, rs;
    sotinum_t so, det_o;
    ssotinum_t ss, det_s;
    int st_ss, st_sp;
    char msg[192];

    ao = build_arrso_op(nr, nc, ba, na, trc_a, 0.75, 1.5, 3.0, dhl);
    bo = build_arrso_op(nr, nc, bb, nb, trc_b, 0.75, 1.5, 3.0, dhl);
    as = oarrss_from_arrso(&ao, dhl);
    bs = oarrss_from_arrso(&bo, dhl);
    ro = arrso_zeros_bases(nr, nc, 0, max_trc, dhl);
    co = arrso_zeros_bases(nc, nr, 0, max_trc, dhl);
    mo = arrso_zeros_bases(nr, nr, 0, max_trc, dhl);
    rs = oarrss_init();

    /* sum_OO */
    arrso_sum_OO_to(&ao, &bo, &ro, dhl);
    oarrss_sum_OO_to(&as, &bs, &rs, dhl);
    snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) sum union", label, trc_a, trc_b);
    check(bases_equal_sorted_union(&rs, ba, na, bb, nb) && ss_trc(&rs) == max_trc, msg);
    snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) sum values", label, trc_a, trc_b);
    check(compare_oarrss_arrso(&rs, &ro, dhl, tol, msg), msg);

    /* sub_OO */
    arrso_sub_OO_to(&ao, &bo, &ro, dhl);
    oarrss_sub_OO_to(&as, &bs, &rs, dhl);
    snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) sub union+values", label, trc_a, trc_b);
    check(bases_equal_sorted_union(&rs, ba, na, bb, nb)
          && ss_trc(&rs) == max_trc
          && compare_oarrss_arrso(&rs, &ro, dhl, tol, msg), msg);

    /* mul_OO */
    arrso_mul_OO_to(&ao, &bo, &ro, dhl);
    oarrss_mul_OO_to(&as, &bs, &rs, dhl);
    snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) mul union+values", label, trc_a, trc_b);
    check(bases_equal_sorted_union(&rs, ba, na, bb, nb)
          && ss_trc(&rs) == max_trc
          && compare_oarrss_arrso(&rs, &ro, dhl, tol, msg), msg);

    /* div_OO */
    arrso_div_OO_to(&ao, &bo, &ro, dhl);
    oarrss_div_OO_to(&as, &bs, &rs, dhl);
    snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) div union+values", label, trc_a, trc_b);
    check(bases_equal_sorted_union(&rs, ba, na, bb, nb)
          && ss_trc(&rs) == max_trc
          && compare_oarrss_arrso(&rs, &ro, dhl, tol, msg), msg);

    /* scalar-array mul_oO / sum_oO */
    so = build_soti_elem(bb, nb, trc_b, 0.75, 1.8, dhl);
    ss = ssoti_from_soti(&so, dhl);
    arrso_mul_oO_to(&so, &ao, &ro, dhl);
    oarrss_mul_oO_to(&ss, &as, &rs, dhl);
    snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) mul_oO union+values", label, trc_a, trc_b);
    check(bases_equal_sorted_union(&rs, ba, na, bb, nb)
          && ss_trc(&rs) == max_trc
          && compare_oarrss_arrso(&rs, &ro, dhl, tol, msg), msg);
    soti_free(&so);
    ssoti_free(&ss);

    /* matmul_OO: A (nr x nc) * B^T (nc x nr) */
    arrso_transpose_to(&bo, &co, dhl);
    {
        oarrss_t bts = oarrss_init();
        oarrss_transpose_to(&bs, &bts, dhl);
        arrso_matmul_OO_to(&ao, &co, &mo, dhl);
        check(oarrss_matmul_OO_to(&as, &bts, &rs, dhl) == 0, "bases: matmul status 0");
        snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) matmul union+values", label, trc_a, trc_b);
        check(bases_equal_sorted_union(&rs, ba, na, bb, nb)
              && ss_trc(&rs) == max_trc
              && compare_oarrss_arrso(&rs, &mo, dhl, tol, msg), msg);
        oarrss_free(&bts);
    }

    /* Linear algebra (solve, det) when square and nonsingular */
    if (do_linalg){
        /* Make diagonal of ao strongly dominant for stable real part */
        uint64_t ii;
        for (ii = 0; ii < nr; ii++){
            ao.p_data[ii + ii * ao.ncols].re = 5.0 + (double)ii;
        }
        oarrss_free(&as);
        as = oarrss_from_arrso(&ao, dhl);

        st_sp = arrso_solve_to(&ao, &bo, &ro, dhl);
        st_ss = oarrss_solve_to(&as, &bs, &rs, dhl);
        snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) solve union+values", label, trc_a, trc_b);
        check(st_sp == 0 && st_ss == 0
              && bases_equal_sorted_union(&rs, ba, na, bb, nb)
              && ss_trc(&rs) == max_trc
              && compare_oarrss_arrso(&rs, &ro, dhl, tol, msg), msg);

        det_o = soti_init();
        det_s = ssoti_init();
        st_sp = arrso_det_to(&ao, &det_o, dhl);
        st_ss = oarrss_det_to(&as, &det_s, dhl);
        snprintf(msg, sizeof(msg), "bases[%s] t=(%u,%u) det values", label, trc_a, trc_b);
        check(st_sp == 0 && st_ss == 0 && compare_ssoti_soti(&det_s, &det_o, dhl, tol, msg), msg);
        soti_free(&det_o);
        ssoti_free(&det_s);
    }

    arrso_free(&ao); arrso_free(&bo); arrso_free(&ro); arrso_free(&mo); arrso_free(&co);
    oarrss_free(&as); oarrss_free(&bs); oarrss_free(&rs);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Test 1: equal, disjoint, nested, and interleaved bases at orders 1-4, plus differing truncation
 * orders and a wide-label remap case. */
static void test_basis_patterns(dhelpl_t dhl){

    const bases_t b_eq[3] = {2, 4, 6};
    const bases_t b_dj1[2] = {1, 4};
    const bases_t b_dj2[2] = {2, 6};
    const bases_t b_ns1[2] = {2, 6};
    const bases_t b_ns2[4] = {1, 2, 4, 6};
    const bases_t b_il1[3] = {1, 4, 7};
    const bases_t b_il2[3] = {2, 4, 6};
    const bases_t b_w1[2] = {2, 15};
    const bases_t b_w2[2] = {5, 20};
    ord_t ord;

    for (ord = 1; ord <= 4; ord++){
        run_pair_case("equal",       b_eq,  3, b_eq,  3, ord, ord, 1, dhl);
        run_pair_case("disjoint",    b_dj1, 2, b_dj2, 2, ord, ord, 1, dhl);
        run_pair_case("nested_sub",  b_ns1, 2, b_ns2, 4, ord, ord, 0, dhl);
        run_pair_case("nested_sup",  b_ns2, 4, b_ns1, 2, ord, ord, 0, dhl);
        run_pair_case("interleaved", b_il1, 3, b_il2, 3, ord, ord, 0, dhl);
    }

    /* Differing truncation orders across basis patterns */
    run_pair_case("trc_disjoint_1_3",    b_dj1, 2, b_dj2, 2, 1, 3, 1, dhl);
    run_pair_case("trc_disjoint_4_2",    b_dj1, 2, b_dj2, 2, 4, 2, 0, dhl);
    run_pair_case("trc_interleaved_1_4", b_il1, 3, b_il2, 3, 1, 4, 0, dhl);
    run_pair_case("trc_real_0_3",        NULL,  0, b_dj2, 2, 0, 3, 1, dhl);
    run_pair_case("trc_3_real_0",        b_dj1, 2, NULL,  0, 3, 0, 1, dhl);

    /* Wide global labels (beyond small contiguous tables, exercises local-to-union remap) */
    run_pair_case("wide_labels", b_w1, 2, b_w2, 2, 2, 2, 0, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Test 2: Zero-skip rule (PLAN-ndarray.md "Phase U"): 0 * inf in a skipped block gives 0, not NaN. */
static void test_zero_skip_inf(dhelpl_t dhl){

    bases_t b12[2] = {1, 2};
    bases_t b1[1] = {1};
    bases_t b2[1] = {2};
    oarrss_t a, b, r;
    imdir_t g_e1 = 0, g_e2 = 1, g_e11 = 0, g_e12 = 1, g_e22 = 2;
    coeff_t* blk;

    /* Case A: act_order == 0 on A (order-1 block skipped), B has e1 = INFINITY.
     * Product term A_e1 * B_e1 (order 2, e11) and A_e1 * B_re (e1) are skipped -> 0.0, not NaN. */
    a = oarrss_zeros(b12, 2, 2, 2, 2);
    b = oarrss_zeros(b12, 2, 2, 2, 2);
    r = oarrss_init();

    blk = oarrss_get_block(0, 0, &a);
    blk[0] = 1.0; blk[1] = 2.0; blk[2] = 3.0; blk[3] = 4.0;
    /* Leave a.act_order == 0 (all imaginary blocks are zero). */

    blk = oarrss_get_block(0, 0, &b);
    blk[0] = 1.0; blk[1] = 1.0; blk[2] = 1.0; blk[3] = 1.0;
    blk = oarrss_get_block(g_e1, 1, &b);
    blk[0] = INFINITY; blk[1] = INFINITY; blk[2] = INFINITY; blk[3] = INFINITY;
    ss_set_act(&b, 1);

    oarrss_mul_OO_to(&a, &b, &r, dhl);
    blk = oarrss_get_block(g_e11, 2, &r);
    check(blk != NULL && blk[0] == 0.0 && blk[1] == 0.0 && blk[2] == 0.0 && blk[3] == 0.0,
          "zero-skip: mul act_order=0 * (e1=inf) -> e11 is 0 (not NaN)");
    blk = oarrss_get_block(g_e1, 1, &r);
    check(blk != NULL && isinf(blk[0]) && !isnan(blk[0]),
          "zero-skip: mul act_order=0 * (e1=inf) -> e1 is inf");

    check(oarrss_matmul_OO_to(&a, &b, &r, dhl) == 0, "zero-skip: matmul act_order=0 status");
    blk = oarrss_get_block(g_e11, 2, &r);
    check(blk != NULL && blk[0] == 0.0 && blk[1] == 0.0 && blk[2] == 0.0 && blk[3] == 0.0,
          "zero-skip: matmul act_order=0 * (e1=inf) -> e11 is 0 (not NaN)");

    oarrss_free(&a); oarrss_free(&b); oarrss_free(&r);

    /* Case B: whole direction block e1 is zero in A (act_order=1, e2 nonzero), B has e1=inf. */
    a = oarrss_zeros(b12, 2, 2, 2, 2);
    b = oarrss_zeros(b12, 2, 2, 2, 2);
    r = oarrss_init();

    oarrss_get_block(0, 0, &a)[0] = 1.0;
    oarrss_get_block(g_e2, 1, &a)[0] = 2.0;
    ss_set_act(&a, 1);

    oarrss_get_block(0, 0, &b)[0] = 1.0;
    oarrss_get_block(g_e1, 1, &b)[0] = INFINITY;
    oarrss_get_block(g_e2, 1, &b)[0] = 3.0;
    ss_set_act(&b, 1);

    oarrss_mul_OO_to(&a, &b, &r, dhl);
    check(oarrss_get_block(g_e11, 2, &r)[0] == 0.0,
          "zero-skip: mul zero e1 block * (e1=inf) -> e11 is 0 (not NaN)");
    check(isinf(oarrss_get_block(g_e12, 2, &r)[0]) && !isnan(oarrss_get_block(g_e12, 2, &r)[0]),
          "zero-skip: mul zero e1 block * (e1=inf) -> e12 is inf (not NaN)");
    check(oarrss_get_block(g_e22, 2, &r)[0] == 6.0,
          "zero-skip: mul zero e1 block * (e1=inf) -> e22 is 6");

    check(oarrss_matmul_OO_to(&a, &b, &r, dhl) == 0, "zero-skip: matmul zero e1 block status");
    check(oarrss_get_block(g_e11, 2, &r)[0] == 0.0,
          "zero-skip: matmul zero e1 block * (e1=inf) -> e11 is 0 (not NaN)");

    oarrss_free(&a); oarrss_free(&b); oarrss_free(&r);

    /* Case C: disjoint bases (A over {1}, B over {2} with e2=inf) -> e22 is 0, e12 is inf. */
    a = oarrss_zeros(b1, 1, 2, 2, 2);
    b = oarrss_zeros(b2, 1, 2, 2, 2);
    r = oarrss_init();

    oarrss_get_block(0, 0, &a)[0] = 1.0;
    oarrss_get_block(g_e1, 1, &a)[0] = 2.0;
    ss_set_act(&a, 1);

    oarrss_get_block(0, 0, &b)[0] = 1.0;
    oarrss_get_block(g_e2, 1, &b)[0] = INFINITY;
    ss_set_act(&b, 1);

    oarrss_mul_OO_to(&a, &b, &r, dhl);
    check(bases_equal_sorted_union(&r, b1, 1, b2, 1), "zero-skip: disjoint union {1,2}");
    check(oarrss_get_block(g_e22, 2, &r)[0] == 0.0,
          "zero-skip: disjoint mul absent e2 * (e2=inf) -> e22 is 0 (not NaN)");
    check(isinf(oarrss_get_block(g_e12, 2, &r)[0]) && !isnan(oarrss_get_block(g_e12, 2, &r)[0]),
          "zero-skip: disjoint mul e1 * (e2=inf) -> e12 is inf");

    oarrss_free(&a); oarrss_free(&b); oarrss_free(&r);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelpl_t dhl;

    dhelp_load(NULL, &dhl);
    rng_seed(0x9A8B7C6D5E4F3021ULL);

    test_basis_patterns(dhl);
    test_zero_skip_inf(dhl);

    dhelp_free(&dhl);

    if (n_failed != 0){
        fprintf(stderr, "%d unify bases test(s) failed.\n", n_failed);
        return 1;
    }

    printf("C unify bases tests passed successfully.\n");
    return 0;

}
// -------------------------------------------------------------------------------------------------------
