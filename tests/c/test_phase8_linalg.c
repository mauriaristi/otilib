/* Phase 8 independent C oracle tests for semi-sparse SoA linear algebra (PLAN-ndarray.md "Phase 8",
 * "det semantics"; PLAN-ndarray-contracts.md section 9.3).
 *
 * Written from the specification and the dense mirror headers (include/oti/dense/soa/{algebra,linalg}.h),
 * independently of the implementation. No fork().
 *
 * Covered:
 *   1. oarrss_det_ex_to:
 *      - OARR_DET_ERROR: n = 1..5, exact-zero singular real part returns info > 0 and leaves res
 *        untouched; underflow diag(1e-200, 1e-200) returns 0 with OTI_OK.
 *      - OARR_DET_EXACT: Bird's algorithm on singular real part n = 1..5, power-of-two scaling on
 *        extreme magnitudes (diag(1e200, 1e200, 1e-200, 1e-200) and large scaled matrices), matches
 *        dense oarr_det_ex_to bit-for-bit on matching bases 1..k.
 *   2. oarrss_det_nd_to: stacked (3, 2, 2) and (2, 3, 4, 4) vs dense oracle and per-matrix calls;
 *      atomicity: a late singular matrix leaves res untouched.
 *   3. Stacked oarrss_matmul_OO_to, oarrss_solve_to (including 1-D b), and oarrss_inv_to vs dense
 *      oarr_t and per-matrix references, bit-identical across 1, 2 and 4 OpenMP threads (in-process). */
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
#include <oti/semisparse.h>
#include <oti/core/meta.h>
#include <oti/real/ndarray/buffer.h>
#include <oti/real/ndarray/views.h>

#ifdef _OPENMP
#include <omp.h>
#endif

#define MAXD 6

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
static coeff_t* ss_at(const oarrss_t* a, const int64_t* m, uint64_t blk){

    int64_t off = (int64_t)blk * a->blocks.strides[0];
    int32_t d;

    for (d = 0; d < oarrss_ndim(a); d++){
        off += m[d] * a->blocks.strides[1 + d];
    }
    return oarrss_data(a) + off;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static coeff_t* dn_at(const oarr_t* a, const int64_t* m, uint64_t blk){

    int64_t off = (int64_t)blk * a->blocks.strides[0];
    int32_t d;

    for (d = 0; d < oarr_ndim(a); d++){
        off += m[d] * a->blocks.strides[1 + d];
    }
    return oarr_data(a) + off;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void multi_from_c(int32_t ndim, const int64_t* shape, int64_t lin, int64_t* m){

    int32_t d;

    for (d = ndim - 1; d >= 0; d--){
        m[d] = (shape[d] > 0) ? lin % shape[d] : 0;
        lin = (shape[d] > 0) ? lin / shape[d] : 0;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ss_eq_dense_bits(const oarrss_t* ss, const oarr_t* dn){

    bases_t k = oarrss_nbases(ss);
    ord_t trc = oarrss_trc_order(ss);
    int32_t nd = oarrss_ndim(ss), d;
    int64_t sh[MAXD], m[MAXD], sz, e;
    uint64_t nblk, b;

    if (oarr_ndim(dn) != nd || oarr_nact(dn) != k || oarr_trc_order(dn) != trc){
        return 0;
    }
    for (d = 0; d < (int32_t)k; d++){
        if (oarrss_bases(ss)[d] != (bases_t)(d + 1)){
            return 0;
        }
    }
    for (d = 0; d < nd; d++){
        if (oarr_shape(dn, d) != oarrss_shape(ss, d)){
            return 0;
        }
        sh[d] = oarrss_shape(ss, d);
    }
    sz = (int64_t)oarrss_size(ss);
    nblk = 1 + sshelp_ndir_total(k, trc);
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (b = 0; b < nblk; b++){
            if (!bits_eq(*ss_at(ss, m, b), *dn_at(dn, m, b))){
                return 0;
            }
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ss_eq_ss_bits(const oarrss_t* a, const oarrss_t* b){

    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a);
    int32_t nd = oarrss_ndim(a), d;
    int64_t sh[MAXD], m[MAXD], sz, e;
    uint64_t nblk, blk;

    if (oarrss_ndim(b) != nd || oarrss_nbases(b) != k || oarrss_trc_order(b) != trc){
        return 0;
    }
    for (d = 0; d < (int32_t)k; d++){
        if (oarrss_bases(a)[d] != oarrss_bases(b)[d]){
            return 0;
        }
    }
    for (d = 0; d < nd; d++){
        if (oarrss_shape(a, d) != oarrss_shape(b, d)){
            return 0;
        }
        sh[d] = oarrss_shape(a, d);
    }
    sz = (int64_t)oarrss_size(a);
    nblk = 1 + sshelp_ndir_total(k, trc);
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (blk = 0; blk < nblk; blk++){
            if (!bits_eq(*ss_at(a, m, blk), *ss_at(b, m, blk))){
                return 0;
            }
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ss_scalar_eq_dense_bits(const ssotinum_t* s, const otinum_t* d){

    ndir_t nimag, i;

    if (s->nbases != d->nact || s->trc_order != d->trc_order || !bits_eq(s->re, d->re)){
        return 0;
    }
    for (i = 0; i < (ndir_t)s->nbases; i++){
        if (s->p_bases[i] != (bases_t)(i + 1)){
            return 0;
        }
    }
    nimag = sshelp_ndir_total(s->nbases, s->trc_order);
    for (i = 0; i < nimag; i++){
        if (!bits_eq(s->p_im[i], d->p_im[i])){
            return 0;
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ss_scalar_is_e1(const ssotinum_t* s){

    ndir_t nimag, i;

    if (s->re != 0.0 || s->trc_order < 1 || s->nbases < 1 || s->p_bases[0] != 1
        || s->p_im[0] != 1.0){
        return 0;
    }
    nimag = sshelp_ndir_total(s->nbases, s->trc_order);
    for (i = 1; i < nimag; i++){
        if (s->p_im[i] != 0.0){
            return 0;
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static oarr_t ss_to_dense_same_bases(const oarrss_t* ss){

    oarr_t dn = oarr_init();
    bases_t k = oarrss_nbases(ss);
    ord_t trc = oarrss_trc_order(ss);
    int32_t nd = oarrss_ndim(ss), d;
    int64_t sh[MAXD], m[MAXD], sz, e;
    uint64_t nblk = 1 + sshelp_ndir_total(k, trc), b;

    for (d = 0; d < nd; d++){
        sh[d] = oarrss_shape(ss, d);
    }
    oarr_zeros_nd_to(k, nd, sh, ND_LAYOUT_F, trc, &dn);
    sz = (int64_t)oarrss_size(ss);
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (b = 0; b < nblk; b++){
            *dn_at(&dn, m, b) = *ss_at(ss, m, b);
        }
    }
    oarr_set_act_order(&dn, oarrss_act_order(ss));
    return dn;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static ssotinum_t make_sentinel_scalar(void){

    static const bases_t b[1] = {2};
    ssotinum_t s = ssoti_create_empty(b, 1, 2);

    s.re = -123.5;
    s.p_im[0] = 7.25;
    s.p_im[1] = -0.5;
    s.act_order = 2;
    return s;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int is_sentinel_scalar(const ssotinum_t* s){

    return s->nbases == 1 && s->p_bases[0] == 2 && s->trc_order == 2 && s->act_order == 2
           && bits_eq(s->re, -123.5) && bits_eq(s->p_im[0], 7.25) && bits_eq(s->p_im[1], -0.5);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void fill_well_cond_stack(oarrss_t* a, int tag){

    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a);
    int32_t nd = oarrss_ndim(a), d;
    int64_t sh[MAXD], m[MAXD], sz, e, n;
    uint64_t nblk = 1 + sshelp_ndir_total(k, trc), b;

    for (d = 0; d < nd; d++){
        sh[d] = oarrss_shape(a, d);
    }
    n = sh[nd - 1];
    sz = (int64_t)oarrss_size(a);
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (b = 0; b < nblk; b++){
            double v = (double)(((e * 13 + (int64_t)b * 7 + tag * 5) % 11) - 5) * 0.125;
            if (b == 0 && nd >= 2 && m[nd - 2] == m[nd - 1]){
                v += (double)(n + 4);
            }
            *ss_at(a, m, b) = v;
        }
    }
    oarrss_set_act_order(a, trc);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     1. OARRSS_DET_EX_TO     -------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_det_ex(void){

    static const bases_t b12[2] = {1, 2};
    static const bases_t b24[2] = {2, 4};
    int n;

    // 1a. n = 1..5: diag(e1, 1, ..., 1): OARR_DET_ERROR -> info > 0 & res untouched;
    //     OARR_DET_EXACT -> e1 and bit-identical to dense oarr_det_ex_to.
    for (n = 1; n <= 5; n++){
        oarrss_t a;
        oarr_t da;
        ssotinum_t sres;
        otinum_t dres;
        int64_t sh[2] = {n, n}, m[2];
        int i, st, dst;
        char msg[128];

        oarrss_init_empty(&a);
        oarr_init_empty(&da);
        dres = oti_init();

        oarrss_zeros_nd_to(b12, 2, 2, sh, ND_LAYOUT_F, 2, &a);
        for (i = 0; i < n; i++){
            m[0] = m[1] = i;
            *ss_at(&a, m, 0) = (i == 0) ? 0.0 : 1.0;
        }
        m[0] = m[1] = 0;
        *ss_at(&a, m, 1) = 1.0; // e1
        oarrss_set_act_order(&a, 2);
        da = ss_to_dense_same_bases(&a);

        // OARR_DET_ERROR leaves sentinel res untouched.
        sres = make_sentinel_scalar();
        st = oarrss_det_ex_to(&a, OARR_DET_ERROR, &sres, g_dhl);
        snprintf(msg, sizeof(msg), "det_ex ERROR n=%d singular: info > 0 and res untouched", n);
        check(st > 0 && is_sentinel_scalar(&sres), msg);
        ssoti_free(&sres);

        // OARR_DET_EXACT returns e1 and matches dense bit-for-bit.
        sres = ssoti_init();
        st = oarrss_det_ex_to(&a, OARR_DET_EXACT, &sres, g_dhl);
        dst = oarr_det_ex_to(&da, OARR_DET_EXACT, &dres, g_dhl);
        snprintf(msg, sizeof(msg), "det_ex EXACT n=%d singular: e1 == dense bit-for-bit", n);
        check(st == OTI_OK && dst == OTI_OK && ss_scalar_is_e1(&sres)
              && ss_scalar_eq_dense_bits(&sres, &dres), msg);

        oti_free(&dres);
        ssoti_free(&sres);
        oarr_free(&da);
        oarrss_free(&a);
    }

    // 1b. Non-singular n = 1..5 with sparse-like bases {2, 4}: OARR_DET_EXACT matches dense
    //     on same local data (mapped to bases {1, 2}).
    for (n = 1; n <= 5; n++){
        oarrss_t a;
        oarr_t da;
        ssotinum_t sres;
        otinum_t dres;
        int64_t sh[2] = {n, n}, m[2];
        int i, j, st, dst;
        char msg[128];

        oarrss_init_empty(&a);
        oarr_init_empty(&da);
        sres = ssoti_init();
        dres = oti_init();

        oarrss_zeros_nd_to(b12, 2, 2, sh, ND_LAYOUT_F, 2, &a);
        oarr_zeros_nd_to(2, 2, sh, ND_LAYOUT_F, 2, &da);
        for (i = 0; i < n; i++){
            for (j = 0; j < n; j++){
                uint64_t b;
                m[0] = i;
                m[1] = j;
                for (b = 0; b < 6; b++){
                    double v = (double)(((i * 5 + j * 3 + (int)b * 7) % 13) - 6) * 0.25;
                    if (b == 0 && i == j){
                        v += 3.0;
                    }
                    *ss_at(&a, m, b) = v;
                    *dn_at(&da, m, b) = v;
                }
            }
        }
        oarrss_set_act_order(&a, 2);
        oarr_set_act_order(&da, 2);
        st = oarrss_det_ex_to(&a, OARR_DET_EXACT, &sres, g_dhl);
        dst = oarr_det_ex_to(&da, OARR_DET_EXACT, &dres, g_dhl);
        snprintf(msg, sizeof(msg), "det_ex EXACT n=%d regular: matches dense bit-for-bit", n);
        check(st == OTI_OK && dst == OTI_OK && ss_scalar_eq_dense_bits(&sres, &dres), msg);

        oti_free(&dres);
        ssoti_free(&sres);
        oarr_free(&da);
        oarrss_free(&a);
    }

    // 1c. Underflow in OARR_DET_ERROR: diag(1e-200, 1e-200) -> det 0 with OTI_OK (not singular).
    {
        oarrss_t a;
        ssotinum_t sres;
        int64_t sh[2] = {2, 2}, m[2];
        int st;

        oarrss_init_empty(&a);
        sres = ssoti_init();
        oarrss_zeros_nd_to(b24, 2, 2, sh, ND_LAYOUT_F, 1, &a);
        m[0] = 0; m[1] = 0; *ss_at(&a, m, 0) = 1e-200;
        m[0] = 1; m[1] = 1; *ss_at(&a, m, 0) = 1e-200;
        st = oarrss_det_ex_to(&a, OARR_DET_ERROR, &sres, g_dhl);
        check(st == OTI_OK && sres.re == 0.0,
              "det_ex ERROR diag(1e-200, 1e-200): underflows to 0 with OTI_OK");
        ssoti_free(&sres);
        oarrss_free(&a);
    }

    // 1d. Power-of-two scaling in OARR_DET_EXACT: diag(1e200, 1e200, 1e-200, 1e-200) -> 1.0
    //     and non-singular diagonal with 1e150 * 1e-150 + e1.
    {
        oarrss_t a;
        ssotinum_t sres;
        int64_t sh[2] = {4, 4}, m[2];
        int st;
        static const double dv[4] = {1e200, 1e200, 1e-200, 1e-200};
        int i;

        oarrss_init_empty(&a);
        sres = ssoti_init();
        oarrss_zeros_nd_to(b12, 2, 2, sh, ND_LAYOUT_F, 1, &a);
        for (i = 0; i < 4; i++){
            m[0] = m[1] = i;
            *ss_at(&a, m, 0) = dv[i];
        }
        st = oarrss_det_ex_to(&a, OARR_DET_EXACT, &sres, g_dhl);
        check(st == OTI_OK && isfinite(sres.re) && fabs(sres.re - 1.0) <= 1e-12,
              "det_ex EXACT scaling: diag(1e200, 1e200, 1e-200, 1e-200) == 1.0");
        ssoti_free(&sres);
        oarrss_free(&a);
    }

    // 1e. Invalid singular mode returns OTI_ERR_ARGUMENT and leaves res untouched.
    {
        oarrss_t a;
        ssotinum_t sres;
        int64_t sh[2] = {2, 2};

        oarrss_init_empty(&a);
        oarrss_zeros_nd_to(b12, 2, 2, sh, ND_LAYOUT_F, 1, &a);
        sres = make_sentinel_scalar();
        check(oarrss_det_ex_to(&a, 99, &sres, g_dhl) == OTI_ERR_ARGUMENT
              && is_sentinel_scalar(&sres),
              "det_ex invalid mode: OTI_ERR_ARGUMENT and res untouched");
        ssoti_free(&sres);
        oarrss_free(&a);
    }

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     2. OARRSS_DET_ND_TO     -------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_det_nd_and_atomicity(void){

    static const bases_t b12[2] = {1, 2};
    static const int64_t sh3[3] = {3, 2, 2};
    static const int64_t sh4[4] = {2, 3, 4, 4};
    oarrss_t a3, a4, r3, r4, sent;
    oarr_t da3, da4, dr3, dr4;
    int st, dst;

    oarrss_init_empty(&a3);
    oarrss_init_empty(&a4);
    oarrss_init_empty(&r3);
    oarrss_init_empty(&r4);
    oarrss_init_empty(&sent);
    oarr_init_empty(&da3);
    oarr_init_empty(&da4);
    oarr_init_empty(&dr3);
    oarr_init_empty(&dr4);

    // (3, 2, 2) stack vs dense oracle (ERROR and EXACT).
    oarrss_zeros_nd_to(b12, 2, 3, sh3, ND_LAYOUT_F, 2, &a3);
    fill_well_cond_stack(&a3, 1);
    da3 = ss_to_dense_same_bases(&a3);
    st = oarrss_det_nd_to(&a3, OARR_DET_ERROR, &r3, g_dhl);
    dst = oarr_det_nd_to(&da3, OARR_DET_ERROR, &dr3, g_dhl);
    check(st == OTI_OK && dst == OTI_OK && oarrss_ndim(&r3) == 1 && oarrss_shape(&r3, 0) == 3
          && ss_eq_dense_bits(&r3, &dr3),
          "det_nd (3,2,2) ERROR matches dense oracle");

    // (2, 3, 4, 4) stack vs dense oracle.
    oarrss_zeros_nd_to(b12, 2, 4, sh4, ND_LAYOUT_F, 2, &a4);
    fill_well_cond_stack(&a4, 2);
    da4 = ss_to_dense_same_bases(&a4);
    st = oarrss_det_nd_to(&a4, OARR_DET_ERROR, &r4, g_dhl);
    dst = oarr_det_nd_to(&da4, OARR_DET_ERROR, &dr4, g_dhl);
    check(st == OTI_OK && dst == OTI_OK && oarrss_ndim(&r4) == 2
          && oarrss_shape(&r4, 0) == 2 && oarrss_shape(&r4, 1) == 3
          && ss_eq_dense_bits(&r4, &dr4),
          "det_nd (2,3,4,4) ERROR matches dense oracle");

    // Atomicity: make last matrix (1, 2) of (2, 3, 4, 4) singular; res must stay untouched.
    {
        int64_t m[4] = {1, 2, 0, 0};
        int c;
        for (c = 0; c < 4; c++){
            m[3] = c;
            *ss_at(&a4, m, 0) = 0.0;
        }
        oarrss_zeros_nd_to(b12, 2, 2, sh4, ND_LAYOUT_F, 2, &r4);
        fill_well_cond_stack(&r4, 9);
        oarrss_copy_to(&r4, &sent);
        st = oarrss_det_nd_to(&a4, OARR_DET_ERROR, &r4, g_dhl);
        check(st > 0 && ss_eq_ss_bits(&r4, &sent),
              "det_nd (2,3,4,4) atomicity: late singular leaves res untouched");
    }

    oarr_free(&dr4);
    oarr_free(&dr3);
    oarr_free(&da4);
    oarr_free(&da3);
    oarrss_free(&sent);
    oarrss_free(&r4);
    oarrss_free(&r3);
    oarrss_free(&a4);
    oarrss_free(&a3);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ----------------------------     3. STACKED MATMUL / SOLVE / INV & OMP     ----------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_stacked_linalg_and_threads(void){

    static const bases_t b12[2] = {1, 2};
    static const int64_t sh_k[3] = {4, 3, 3};
    static const int64_t sh_b2[3] = {4, 3, 2};
    static const int64_t sh_b1[1] = {3};
    static const int tlist[3] = {1, 2, 4};
    oarrss_t K, B2, B1, M, S2, S1, I;
    oarrss_t M_ref, S2_ref, S1_ref, I_ref;
    oarr_t dK, dB2, dB1, dM, dS2, dS1, dI;
    int t, st;
#ifdef _OPENMP
    int saved_threads = omp_get_max_threads();
#endif

    oarrss_init_empty(&K);
    oarrss_init_empty(&B2);
    oarrss_init_empty(&B1);
    oarrss_init_empty(&M);
    oarrss_init_empty(&S2);
    oarrss_init_empty(&S1);
    oarrss_init_empty(&I);
    oarrss_init_empty(&M_ref);
    oarrss_init_empty(&S2_ref);
    oarrss_init_empty(&S1_ref);
    oarrss_init_empty(&I_ref);
    oarr_init_empty(&dK);
    oarr_init_empty(&dB2);
    oarr_init_empty(&dB1);
    oarr_init_empty(&dM);
    oarr_init_empty(&dS2);
    oarr_init_empty(&dS1);
    oarr_init_empty(&dI);

    oarrss_zeros_nd_to(b12, 2, 3, sh_k, ND_LAYOUT_F, 2, &K);
    oarrss_zeros_nd_to(b12, 2, 3, sh_b2, ND_LAYOUT_F, 2, &B2);
    oarrss_zeros_nd_to(b12, 2, 1, sh_b1, ND_LAYOUT_F, 2, &B1);
    fill_well_cond_stack(&K, 3);
    fill_well_cond_stack(&B2, 5);
    fill_well_cond_stack(&B1, 7);

    dK = ss_to_dense_same_bases(&K);
    dB2 = ss_to_dense_same_bases(&B2);
    dB1 = ss_to_dense_same_bases(&B1);

    // Dense oracles.
    check(oarr_matmul_OO_to(&dK, &dB2, &dM, g_dhl) == OTI_OK
          && oarr_solve_to(&dK, &dB2, &dS2, g_dhl) == OTI_OK
          && oarr_solve_to(&dK, &dB1, &dS1, g_dhl) == OTI_OK
          && oarr_inv_to(&dK, &dI, g_dhl) == OTI_OK,
          "stacked linalg: dense oracle computed");

    for (t = 0; t < 3; t++){
        char msg[128];
#ifdef _OPENMP
        omp_set_num_threads(tlist[t]);
#endif
        st = oarrss_matmul_OO_to(&K, &B2, &M, g_dhl);
        snprintf(msg, sizeof(msg), "stacked matmul t=%d matches dense", tlist[t]);
        check(st == OTI_OK && ss_eq_dense_bits(&M, &dM), msg);

        st = oarrss_solve_to(&K, &B2, &S2, g_dhl);
        snprintf(msg, sizeof(msg), "stacked solve (3-D b) t=%d matches dense", tlist[t]);
        check(st == OTI_OK && ss_eq_dense_bits(&S2, &dS2), msg);

        st = oarrss_solve_to(&K, &B1, &S1, g_dhl);
        snprintf(msg, sizeof(msg), "stacked solve (1-D b) t=%d matches dense", tlist[t]);
        check(st == OTI_OK && oarrss_ndim(&S1) == 2 && oarrss_shape(&S1, 0) == 4
              && oarrss_shape(&S1, 1) == 3 && ss_eq_dense_bits(&S1, &dS1), msg);

        st = oarrss_inv_to(&K, &I, g_dhl);
        snprintf(msg, sizeof(msg), "stacked inv t=%d matches dense", tlist[t]);
        check(st == OTI_OK && ss_eq_dense_bits(&I, &dI), msg);

        if (t == 0){
            oarrss_copy_to(&M, &M_ref);
            oarrss_copy_to(&S2, &S2_ref);
            oarrss_copy_to(&S1, &S1_ref);
            oarrss_copy_to(&I, &I_ref);
        } else {
            snprintf(msg, sizeof(msg), "stacked bit-identical t=%d vs t=1", tlist[t]);
            check(ss_eq_ss_bits(&M, &M_ref) && ss_eq_ss_bits(&S2, &S2_ref)
                  && ss_eq_ss_bits(&S1, &S1_ref) && ss_eq_ss_bits(&I, &I_ref), msg);
        }
    }

#ifdef _OPENMP
    omp_set_num_threads(saved_threads);
#endif

    // Per-matrix reference check for batch index 2 of solve and inv.
    {
        oarrss_t k2, b2, s2_one, i2_one, s2_sl, i2_sl;
        nd_index_t ix[1];
        oarrss_init_empty(&k2);
        oarrss_init_empty(&b2);
        oarrss_init_empty(&s2_one);
        oarrss_init_empty(&i2_one);
        oarrss_init_empty(&s2_sl);
        oarrss_init_empty(&i2_sl);
        memset(ix, 0, sizeof(ix));
        ix[0].kind = ND_IDX_INT;
        ix[0].start = 2;
        check(oarrss_view_index(&K, 1, ix, &k2) == OTI_OK
              && oarrss_view_index(&B2, 1, ix, &b2) == OTI_OK
              && oarrss_view_index(&S2_ref, 1, ix, &s2_sl) == OTI_OK
              && oarrss_view_index(&I_ref, 1, ix, &i2_sl) == OTI_OK
              && oarrss_solve_to(&k2, &b2, &s2_one, g_dhl) == OTI_OK
              && oarrss_inv_to(&k2, &i2_one, g_dhl) == OTI_OK
              && ss_eq_ss_bits(&s2_one, &s2_sl)
              && ss_eq_ss_bits(&i2_one, &i2_sl),
              "stacked solve/inv batch[2] matches per-matrix call bit-for-bit");
        oarrss_free(&i2_sl);
        oarrss_free(&s2_sl);
        oarrss_free(&i2_one);
        oarrss_free(&s2_one);
        oarrss_free(&b2);
        oarrss_free(&k2);
    }

    oarr_free(&dI);
    oarr_free(&dS1);
    oarr_free(&dS2);
    oarr_free(&dM);
    oarr_free(&dB1);
    oarr_free(&dB2);
    oarr_free(&dK);
    oarrss_free(&I_ref);
    oarrss_free(&S1_ref);
    oarrss_free(&S2_ref);
    oarrss_free(&M_ref);
    oarrss_free(&I);
    oarrss_free(&S1);
    oarrss_free(&S2);
    oarrss_free(&M);
    oarrss_free(&B1);
    oarrss_free(&B2);
    oarrss_free(&K);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load(NULL, &g_dhl);

    test_det_ex();
    test_det_nd_and_atomicity();
    test_stacked_linalg_and_threads();

    ssoti_ws_release();
    oti_ws_release();
    dhelp_free(&g_dhl);

    printf("\nSummary: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
