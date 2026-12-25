/* Phase U independent C oracle tests: thread determinism across 1, 2 and N OpenMP threads for every
 * semi-sparse operation that carries an OpenMP loop (oarrss_* elementwise + feval, arrss_*
 * elementwise + functions + truncation + compact + matmul), both below and above each loop's
 * parallel threshold (PLAN-ndarray.md "Determinism", "Phase U"; build-orch/briefs/U-oracle.md).
 *
 * Expected values at 2 and N threads must be BIT-IDENTICAL (exact uint64_t bit comparison, including
 * signed zeros) to the 1-thread reference run on the same operands. No fork().
 *
 * Field access isolation: the static inline ss_* helpers below are the only places that read
 * oarrss_t struct fields directly, so Milestone 3 only needs to update them if oarrss_t changes.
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

#ifdef _OPENMP
#include <omp.h>
#endif

static int n_failed = 0;
static uint64_t g_rng_state = 0;

/* Local accessors isolating oarrss_t fields (unified oarr_t + OTI_META_BASES). */
static inline bases_t ss_nbases(const oarrss_t* a){ return oarrss_nbases(a); }
static inline const bases_t* ss_bases(const oarrss_t* a){ return oarrss_bases(a); }
static inline ord_t ss_trc(const oarrss_t* a){ return oarrss_trc_order(a); }
static inline void ss_set_act(oarrss_t* a, ord_t act){ oarrss_set_act_order(a, act); }
static inline uint64_t ss_nrows(const oarrss_t* a){ return oarrss_nrows(a); }
static inline uint64_t ss_ncols(const oarrss_t* a){ return oarrss_ncols(a); }
static inline uint64_t ss_size(const oarrss_t* a){ return oarrss_size(a); }
static inline coeff_t* ss_data(const oarrss_t* a){ return oarrss_data(a); }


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

    g_rng_state = (seed != 0) ? seed : 0x7412EAD5C0FFEE01ULL;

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
static int bits_eq(coeff_t a, coeff_t b){

    uint64_t ua, ub;

    memcpy(&ua, &a, sizeof(ua));
    memcpy(&ub, &b, sizeof(ub));

    return ua == ub;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_bits_equal(const oarrss_t* a, const oarrss_t* b, const char* name){

    ndir_t nblocks, blk;
    uint64_t e, sz;
    bases_t i;

    if (ss_nrows(a) != ss_nrows(b) || ss_ncols(a) != ss_ncols(b)
        || ss_nbases(a) != ss_nbases(b) || ss_trc(a) != ss_trc(b)){
        fprintf(stderr, "  oarrss meta mismatch in %s\n", name);
        return 0;
    }

    for (i = 0; i < ss_nbases(a); i++){
        if (ss_bases(a)[i] != ss_bases(b)[i]){
            fprintf(stderr, "  oarrss bases mismatch in %s\n", name);
            return 0;
        }
    }

    nblocks = 1 + sshelp_ndir_total(ss_nbases(a), ss_trc(a));
    sz = ss_size(a);

    for (blk = 0; blk < nblocks; blk++){
        const coeff_t* pa = ss_data(a) + (uint64_t)blk * sz;
        const coeff_t* pb = ss_data(b) + (uint64_t)blk * sz;
        for (e = 0; e < sz; e++){
            if (!bits_eq(pa[e], pb[e])){
                fprintf(stderr, "  oarrss bit mismatch in %s block=%llu e=%llu: %.17g vs %.17g\n",
                        name, (unsigned long long)blk, (unsigned long long)e, pa[e], pb[e]);
                return 0;
            }
        }
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int arrss_bits_equal(const arrss_t* a, const arrss_t* b, const char* name){

    uint64_t e;

    if (arrss_nrows(a) != arrss_nrows(b) || arrss_ncols(a) != arrss_ncols(b)
        || arrss_size(a) != arrss_size(b)){
        fprintf(stderr, "  arrss shape mismatch in %s\n", name);
        return 0;
    }

    for (e = 0; e < arrss_size(a); e++){
        const ssotinum_t* ea = &arrss_data(a)[e];
        const ssotinum_t* eb = &arrss_data(b)[e];
        ndir_t nimag, i;

        if (ea->nbases != eb->nbases || ea->trc_order != eb->trc_order
            || !bits_eq(ea->re, eb->re)){
            fprintf(stderr, "  arrss elem header/real mismatch in %s e=%llu\n",
                    name, (unsigned long long)e);
            return 0;
        }

        for (i = 0; i < ea->nbases; i++){
            if (ea->p_bases[i] != eb->p_bases[i]){
                fprintf(stderr, "  arrss bases mismatch in %s e=%llu\n",
                        name, (unsigned long long)e);
                return 0;
            }
        }

        nimag = sshelp_ndir_total(ea->nbases, ea->trc_order);
        for (i = 0; i < nimag; i++){
            if (!bits_eq(ea->p_im[i], eb->p_im[i])){
                fprintf(stderr, "  arrss bit mismatch in %s e=%llu i=%llu: %.17g vs %.17g\n",
                        name, (unsigned long long)e, (unsigned long long)i,
                        ea->p_im[i], eb->p_im[i]);
                return 0;
            }
        }
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void fill_oarrss(oarrss_t* a, double re_lo, double re_hi, double im_amp){

    ndir_t nblocks = 1 + sshelp_ndir_total(ss_nbases(a), ss_trc(a));
    uint64_t sz = ss_size(a), e;
    ndir_t blk;

    for (e = 0; e < sz; e++){
        ss_data(a)[e] = rng_range(re_lo, re_hi);
    }

    for (blk = 1; blk < nblocks; blk++){
        coeff_t* p = ss_data(a) + (uint64_t)blk * sz;
        for (e = 0; e < sz; e++){
            p[e] = rng_range(-im_amp, im_amp);
        }
    }

    ss_set_act(a, ss_trc(a));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static arrss_t build_arrss(uint64_t nrows, uint64_t ncols, ord_t trc,
                           double re_lo, double re_hi, double im_amp){

    const bases_t b1[2] = {1, 3};
    const bases_t b2[2] = {2, 4};
    const bases_t b3[3] = {1, 2, 5};
    arrss_t a = arrss_zeros(nrows, ncols, trc);
    uint64_t e;

    for (e = 0; e < arrss_size(&a); e++){
        const bases_t* bs = (e % 3 == 0) ? b1 : (e % 3 == 1) ? b2 : b3;
        bases_t k = (e % 3 == 2) ? 3 : 2;
        ssotinum_t elem = ssoti_create_empty(bs, k, trc);
        ndir_t nimag = sshelp_ndir_total(k, trc), i;

        elem.re = rng_range(re_lo, re_hi);
        for (i = 0; i < nimag; i++){
            elem.p_im[i] = rng_range(-im_amp, im_amp);
        }
        elem.act_order = trc;

        ssoti_copy_to(&elem, &arrss_data(&a)[e]);
        ssoti_free(&elem);
    }

    return a;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void set_threads(int t){
#ifdef _OPENMP
    omp_set_num_threads(t);
#else
    (void)t;
#endif
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_oarrss_threads(uint64_t nr, uint64_t nc, const char* tag,
                                const int* tlist, int nt, dhelpl_t dhl){

    const bases_t ba[2] = {1, 3};
    const bases_t bb[2] = {2, 4};
    oarrss_t a, b, ref, got;
    ssotinum_t sc;
    coeff_t* derivs;
    uint64_t sz = nr * nc, e;
    ord_t trc = 2, i;
    int ti, ok;
    char msg[160];

    a = oarrss_zeros(ba, 2, nr, nc, trc);
    b = oarrss_zeros(bb, 2, nr, nc, trc);
    fill_oarrss(&a, 1.3, 2.5, 0.2);
    fill_oarrss(&b, 1.2, 2.4, 0.2);

    sc = ssoti_create_empty(bb, 2, trc);
    sc.re = 1.7;
    sc.p_im[0] = 0.15; sc.p_im[1] = -0.1;
    sc.act_order = 1;

    derivs = (coeff_t*)malloc((size_t)(trc + 1) * sz * sizeof(coeff_t));
    for (i = 0; i <= trc; i++){
        for (e = 0; e < sz; e++){
            derivs[(uint64_t)i * sz + e] = exp(ss_data(&a)[e]);
        }
    }

    ref = oarrss_init();
    got = oarrss_init();

#define CHECK_OARRSS_OP(op_name, stmt)                                            \
    do {                                                                          \
        set_threads(1);                                                           \
        stmt(&ref);                                                               \
        ok = 1;                                                                   \
        for (ti = 0; ti < nt; ti++){                                              \
            set_threads(tlist[ti]);                                               \
            stmt(&got);                                                           \
            snprintf(msg, sizeof(msg), "oarrss[%s] %s t=%d", tag, op_name,        \
                     tlist[ti]);                                                  \
            if (!oarrss_bits_equal(&got, &ref, msg)){ ok = 0; }                   \
        }                                                                         \
        snprintf(msg, sizeof(msg), "oarrss[%s] %s bit-identical", tag, op_name);  \
        check(ok, msg);                                                           \
    } while (0)

#define OP_SUM(out)   oarrss_sum_OO_to(&a, &b, (out), dhl)
#define OP_SUB(out)   oarrss_sub_OO_to(&a, &b, (out), dhl)
#define OP_MUL(out)   oarrss_mul_OO_to(&a, &b, (out), dhl)
#define OP_DIV(out)   oarrss_div_OO_to(&a, &b, (out), dhl)
#define OP_NEG(out)   oarrss_neg_to(&a, (out), dhl)
#define OP_SUMO(out)  oarrss_sum_oO_to(&sc, &a, (out), dhl)
#define OP_MULO(out)  oarrss_mul_oO_to(&sc, &a, (out), dhl)
#define OP_DIVO(out)  oarrss_div_oO_to(&sc, &a, (out), dhl)
#define OP_EXP(out)   oarrss_exp_to(&a, (out), dhl)
#define OP_LOG(out)   oarrss_log_to(&a, (out), dhl)
#define OP_SIN(out)   oarrss_sin_to(&a, (out), dhl)
#define OP_COS(out)   oarrss_cos_to(&a, (out), dhl)
#define OP_SQRT(out)  oarrss_sqrt_to(&a, (out), dhl)
#define OP_POW(out)   oarrss_pow_to(&a, 2.5, (out), dhl)
#define OP_FEVAL(out) oarrss_feval_to(derivs, &a, (out), dhl)

    CHECK_OARRSS_OP("sum_OO",  OP_SUM);
    CHECK_OARRSS_OP("sub_OO",  OP_SUB);
    CHECK_OARRSS_OP("mul_OO",  OP_MUL);
    CHECK_OARRSS_OP("div_OO",  OP_DIV);
    CHECK_OARRSS_OP("neg",     OP_NEG);
    CHECK_OARRSS_OP("sum_oO",  OP_SUMO);
    CHECK_OARRSS_OP("mul_oO",  OP_MULO);
    CHECK_OARRSS_OP("div_oO",  OP_DIVO);
    CHECK_OARRSS_OP("exp",     OP_EXP);
    CHECK_OARRSS_OP("log",     OP_LOG);
    CHECK_OARRSS_OP("sin",     OP_SIN);
    CHECK_OARRSS_OP("cos",     OP_COS);
    CHECK_OARRSS_OP("sqrt",    OP_SQRT);
    CHECK_OARRSS_OP("pow",     OP_POW);
    CHECK_OARRSS_OP("feval",   OP_FEVAL);

#undef OP_SUM
#undef OP_SUB
#undef OP_MUL
#undef OP_DIV
#undef OP_NEG
#undef OP_SUMO
#undef OP_MULO
#undef OP_DIVO
#undef OP_EXP
#undef OP_LOG
#undef OP_SIN
#undef OP_COS
#undef OP_SQRT
#undef OP_POW
#undef OP_FEVAL
#undef CHECK_OARRSS_OP

    /* Adversarial mul_OO: half-zero block with infinities (same bits across threads). */
    for (e = 0; e < sz; e++){
        ss_data(&a)[sz + e] = (e < sz / 2) ? 0.0 : 1.0;
        ss_data(&b)[sz + e] = (e % 3 == 0) ? INFINITY : 2.0;
    }
    set_threads(1);
    oarrss_mul_OO_to(&a, &b, &ref, dhl);
    ok = 1;
    for (ti = 0; ti < nt; ti++){
        set_threads(tlist[ti]);
        oarrss_mul_OO_to(&a, &b, &got, dhl);
        snprintf(msg, sizeof(msg), "oarrss[%s] mul_OO zero/inf t=%d", tag, tlist[ti]);
        if (!oarrss_bits_equal(&got, &ref, msg)){ ok = 0; }
    }
    snprintf(msg, sizeof(msg), "oarrss[%s] mul_OO zero/inf bit-identical", tag);
    check(ok, msg);

    free(derivs);
    ssoti_free(&sc);
    oarrss_free(&a); oarrss_free(&b); oarrss_free(&ref); oarrss_free(&got);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_arrss_threads(uint64_t nr, uint64_t nc, const char* tag,
                               const int* tlist, int nt, dhelpl_t dhl){

    const bases_t bs[2] = {1, 4};
    arrss_t a_pos, b_pos, a_unit, ref, got;
    ssotinum_t sc;
    int ti, ok;
    char msg[160];

    a_pos  = build_arrss(nr, nc, 2, 1.3, 2.4, 0.15);
    b_pos  = build_arrss(nr, nc, 2, 1.2, 2.3, 0.15);
    a_unit = build_arrss(nr, nc, 2, 0.15, 0.65, 0.08);

    sc = ssoti_create_empty(bs, 2, 2);
    sc.re = 1.6;
    sc.p_im[0] = 0.2; sc.p_im[1] = -0.1;
    sc.act_order = 1;

    ref = arrss_init();
    got = arrss_init();

#define CHECK_ARRSS_OP(op_name, stmt)                                             \
    do {                                                                          \
        set_threads(1);                                                           \
        stmt(&ref);                                                               \
        ok = 1;                                                                   \
        for (ti = 0; ti < nt; ti++){                                              \
            set_threads(tlist[ti]);                                               \
            stmt(&got);                                                           \
            snprintf(msg, sizeof(msg), "arrss[%s] %s t=%d", tag, op_name,         \
                     tlist[ti]);                                                  \
            if (!arrss_bits_equal(&got, &ref, msg)){ ok = 0; }                    \
        }                                                                         \
        snprintf(msg, sizeof(msg), "arrss[%s] %s bit-identical", tag, op_name);   \
        check(ok, msg);                                                           \
    } while (0)

#define OP_SUM(o)    arrss_sum_OO_to(&a_pos, &b_pos, (o), dhl)
#define OP_SUM_oO(o) arrss_sum_oO_to(&sc, &a_pos, (o), dhl)
#define OP_SUM_rO(o) arrss_sum_rO_to(2.5, &a_pos, (o), dhl)
#define OP_SUB(o)    arrss_sub_OO_to(&a_pos, &b_pos, (o), dhl)
#define OP_SUB_oO(o) arrss_sub_oO_to(&sc, &a_pos, (o), dhl)
#define OP_SUB_rO(o) arrss_sub_rO_to(2.5, &a_pos, (o), dhl)
#define OP_SUB_Oo(o) arrss_sub_Oo_to(&a_pos, &sc, (o), dhl)
#define OP_SUB_Or(o) arrss_sub_Or_to(&a_pos, 2.5, (o), dhl)
#define OP_MUL(o)    arrss_mul_OO_to(&a_pos, &b_pos, (o), dhl)
#define OP_MUL_oO(o) arrss_mul_oO_to(&sc, &a_pos, (o), dhl)
#define OP_MUL_rO(o) arrss_mul_rO_to(-1.5, &a_pos, (o), dhl)
#define OP_DIV(o)    arrss_div_OO_to(&a_pos, &b_pos, (o), dhl)
#define OP_DIV_oO(o) arrss_div_oO_to(&sc, &a_pos, (o), dhl)
#define OP_DIV_rO(o) arrss_div_rO_to(2.0, &a_pos, (o), dhl)
#define OP_DIV_Oo(o) arrss_div_Oo_to(&a_pos, &sc, (o), dhl)
#define OP_DIV_Or(o) arrss_div_Or_to(&a_pos, 2.0, (o), dhl)
#define OP_NEG(o)    arrss_neg_to(&a_pos, (o), dhl)
#define OP_EXP(o)    arrss_exp_to(&a_pos, (o), dhl)
#define OP_LOG(o)    arrss_log_to(&a_pos, (o), dhl)
#define OP_LOG10(o)  arrss_log10_to(&a_pos, (o), dhl)
#define OP_SQRT(o)   arrss_sqrt_to(&a_pos, (o), dhl)
#define OP_CBRT(o)   arrss_cbrt_to(&a_pos, (o), dhl)
#define OP_SIN(o)    arrss_sin_to(&a_pos, (o), dhl)
#define OP_COS(o)    arrss_cos_to(&a_pos, (o), dhl)
#define OP_TAN(o)    arrss_tan_to(&a_unit, (o), dhl)
#define OP_ASIN(o)   arrss_asin_to(&a_unit, (o), dhl)
#define OP_ACOS(o)   arrss_acos_to(&a_unit, (o), dhl)
#define OP_ATAN(o)   arrss_atan_to(&a_unit, (o), dhl)
#define OP_SINH(o)   arrss_sinh_to(&a_pos, (o), dhl)
#define OP_COSH(o)   arrss_cosh_to(&a_pos, (o), dhl)
#define OP_TANH(o)   arrss_tanh_to(&a_pos, (o), dhl)
#define OP_ASINH(o)  arrss_asinh_to(&a_pos, (o), dhl)
#define OP_ACOSH(o)  arrss_acosh_to(&a_pos, (o), dhl)
#define OP_ATANH(o)  arrss_atanh_to(&a_unit, (o), dhl)
#define OP_ERF(o)    arrss_erf_to(&a_unit, (o), dhl)
#define OP_POW(o)    arrss_pow_to(&a_pos, 2.25, (o), dhl)
#define OP_TRCIM(o)  arrss_truncate_im_to(0, 1, &a_pos, (o), dhl)
#define OP_TRCO(o)   arrss_truncate_order_to(2, &a_pos, (o), dhl)
#define OP_GETO(o)   arrss_get_order_im_to(1, &a_pos, (o), dhl)
#define OP_COMP(o)   arrss_compact_to(&a_pos, (o), dhl)

    CHECK_ARRSS_OP("sum_OO",         OP_SUM);
    CHECK_ARRSS_OP("sum_oO",         OP_SUM_oO);
    CHECK_ARRSS_OP("sum_rO",         OP_SUM_rO);
    CHECK_ARRSS_OP("sub_OO",         OP_SUB);
    CHECK_ARRSS_OP("sub_oO",         OP_SUB_oO);
    CHECK_ARRSS_OP("sub_rO",         OP_SUB_rO);
    CHECK_ARRSS_OP("sub_Oo",         OP_SUB_Oo);
    CHECK_ARRSS_OP("sub_Or",         OP_SUB_Or);
    CHECK_ARRSS_OP("mul_OO",         OP_MUL);
    CHECK_ARRSS_OP("mul_oO",         OP_MUL_oO);
    CHECK_ARRSS_OP("mul_rO",         OP_MUL_rO);
    CHECK_ARRSS_OP("div_OO",         OP_DIV);
    CHECK_ARRSS_OP("div_oO",         OP_DIV_oO);
    CHECK_ARRSS_OP("div_rO",         OP_DIV_rO);
    CHECK_ARRSS_OP("div_Oo",         OP_DIV_Oo);
    CHECK_ARRSS_OP("div_Or",         OP_DIV_Or);
    CHECK_ARRSS_OP("neg",            OP_NEG);
    CHECK_ARRSS_OP("exp",            OP_EXP);
    CHECK_ARRSS_OP("log",            OP_LOG);
    CHECK_ARRSS_OP("log10",          OP_LOG10);
    CHECK_ARRSS_OP("sqrt",           OP_SQRT);
    CHECK_ARRSS_OP("cbrt",           OP_CBRT);
    CHECK_ARRSS_OP("sin",            OP_SIN);
    CHECK_ARRSS_OP("cos",            OP_COS);
    CHECK_ARRSS_OP("tan",            OP_TAN);
    CHECK_ARRSS_OP("asin",           OP_ASIN);
    CHECK_ARRSS_OP("acos",           OP_ACOS);
    CHECK_ARRSS_OP("atan",           OP_ATAN);
    CHECK_ARRSS_OP("sinh",           OP_SINH);
    CHECK_ARRSS_OP("cosh",           OP_COSH);
    CHECK_ARRSS_OP("tanh",           OP_TANH);
    CHECK_ARRSS_OP("asinh",          OP_ASINH);
    CHECK_ARRSS_OP("acosh",          OP_ACOSH);
    CHECK_ARRSS_OP("atanh",          OP_ATANH);
    CHECK_ARRSS_OP("erf",            OP_ERF);
    CHECK_ARRSS_OP("pow",            OP_POW);
    CHECK_ARRSS_OP("truncate_im",    OP_TRCIM);
    CHECK_ARRSS_OP("truncate_order", OP_TRCO);
    CHECK_ARRSS_OP("get_order_im",   OP_GETO);
    CHECK_ARRSS_OP("compact",        OP_COMP);

#undef OP_SUM
#undef OP_SUM_oO
#undef OP_SUM_rO
#undef OP_SUB
#undef OP_SUB_oO
#undef OP_SUB_rO
#undef OP_SUB_Oo
#undef OP_SUB_Or
#undef OP_MUL
#undef OP_MUL_oO
#undef OP_MUL_rO
#undef OP_DIV
#undef OP_DIV_oO
#undef OP_DIV_rO
#undef OP_DIV_Oo
#undef OP_DIV_Or
#undef OP_NEG
#undef OP_EXP
#undef OP_LOG
#undef OP_LOG10
#undef OP_SQRT
#undef OP_CBRT
#undef OP_SIN
#undef OP_COS
#undef OP_TAN
#undef OP_ASIN
#undef OP_ACOS
#undef OP_ATAN
#undef OP_SINH
#undef OP_COSH
#undef OP_TANH
#undef OP_ASINH
#undef OP_ACOSH
#undef OP_ATANH
#undef OP_ERF
#undef OP_POW
#undef OP_TRCIM
#undef OP_TRCO
#undef OP_GETO
#undef OP_COMP
#undef CHECK_ARRSS_OP

    ssoti_free(&sc);
    arrss_free(&a_pos); arrss_free(&b_pos); arrss_free(&a_unit);
    arrss_free(&ref); arrss_free(&got);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_arrss_matmul_threads(uint64_t n, const char* tag,
                                      const int* tlist, int nt, dhelpl_t dhl){

    arrss_t a = build_arrss(n, n, 2, -1.5, 1.5, 0.2);
    arrss_t b = build_arrss(n, n, 2, -1.5, 1.5, 0.2);
    arrss_t ref = arrss_init();
    arrss_t got = arrss_init();
    int ti, ok = 1;
    char msg[160];

    set_threads(1);
    arrss_matmul_OO_to(&a, &b, &ref, dhl);
    for (ti = 0; ti < nt; ti++){
        set_threads(tlist[ti]);
        arrss_matmul_OO_to(&a, &b, &got, dhl);
        snprintf(msg, sizeof(msg), "arrss_matmul[%s] t=%d", tag, tlist[ti]);
        if (!arrss_bits_equal(&got, &ref, msg)){ ok = 0; }
    }
    snprintf(msg, sizeof(msg), "arrss_matmul[%s] bit-identical", tag);
    check(ok, msg);

    arrss_free(&a); arrss_free(&b); arrss_free(&ref); arrss_free(&got);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelpl_t dhl;
    int tlist[2] = {2, 4};
#ifdef _OPENMP
    int saved = omp_get_max_threads();
    int nproc = omp_get_num_procs();
    if (nproc >= 4 && nproc <= 8){
        tlist[1] = nproc;
    } else if (nproc > 8){
        tlist[1] = 8;
    } else {
        tlist[1] = (nproc >= 2) ? nproc : 1;
    }
#endif

    dhelp_load(NULL, &dhl);
    rng_seed(0x13572468ACEF0123ULL);

    /* Below and above oarrss elementwise threshold (4096) */
    test_oarrss_threads(10, 10, "below_4096", tlist, 2, dhl);
    test_oarrss_threads(64, 128, "above_4096", tlist, 2, dhl);

    /* Below and above arrss elementwise threshold (64) */
    test_arrss_threads(4, 4, "below_64", tlist, 2, dhl);
    test_arrss_threads(16, 12, "above_64", tlist, 2, dhl);

    /* Below and above arrss matmul threshold (16) */
    test_arrss_matmul_threads(3, "below_16", tlist, 2, dhl);
    test_arrss_matmul_threads(8, "above_16", tlist, 2, dhl);

#ifdef _OPENMP
    omp_set_num_threads(saved);
#endif
    dhelp_free(&dhl);

    if (n_failed != 0){
        fprintf(stderr, "%d unify threads test(s) failed.\n", n_failed);
        return 1;
    }

    printf("C unify threads tests passed successfully.\n");
    return 0;

}
// -------------------------------------------------------------------------------------------------------
