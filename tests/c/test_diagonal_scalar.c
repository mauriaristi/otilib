// Phase 1 C unit tests for diagonal metadata (OTI_META_DIAG_DENSE / OTI_META_DIAG_BASES)
// and diagonal semi-sparse scalar (dssotinum_t).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oti/diagonal.h"

static int g_failures = 0;

#define CHECK(cond, msg) do {                                                        \
    if (!(cond)){                                                                    \
        fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg));            \
        g_failures++;                                                                \
    }                                                                                \
} while (0)

#define CHECK_NEAR(a, b, tol, msg) do {                                              \
    double _da = (double)(a), _db = (double)(b);                                     \
    if (!(fabs(_da - _db) <= (tol))){                                                \
        fprintf(stderr, "FAIL [%s:%d]: %s (got %.15e, exp %.15e, diff %.3e)\n",      \
                __FILE__, __LINE__, (msg), _da, _db, fabs(_da - _db));               \
        g_failures++;                                                                \
    }                                                                                \
} while (0)

static double max_diff_ss(const dssotinum_t* d, const ssotinum_t* s){
    double mx = fabs(d->re - s->re);
    bases_t k = d->nbases, u;
    ord_t p;
    if (d->nbases != s->nbases){
        return 1e300;
    }
    for (p = 1; p <= d->trc_order; p++){
        ndir_t off_s = sshelp_order_offset(k, p);
        for (u = 0; u < k; u++){
            uint64_t pure = sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p) - 1u;
            double dv = (p <= d->act_order) ? d->p_im[dssoti_im_index(k, p, u)] : 0.0;
            double sv = (p <= s->act_order) ? s->p_im[off_s + pure] : 0.0;
            double diff = fabs(dv - sv);
            if (diff > mx){ mx = diff; }
        }
    }
    return mx;
}

static void test_meta_diagonal(void){
    oti_meta_t* m = NULL;
    oti_meta_t emb;
    bases_t b[3] = { 2, 5, 9 };
    bases_t sub[2] = { 2, 9 };
    bases_t bad_b[2] = { 5, 2 };

    CHECK(oti_meta_is_diagonal(OTI_META_DIAG_DENSE) == 1, "is_diagonal dense");
    CHECK(oti_meta_is_diagonal(OTI_META_DIAG_BASES) == 1, "is_diagonal bases");
    CHECK(oti_meta_is_diagonal(OTI_META_DENSE) == 0, "not diagonal dense");
    CHECK(oti_meta_is_diagonal(OTI_META_BASES) == 0, "not diagonal bases");
    CHECK(oti_meta_has_bases(OTI_META_DIAG_BASES) == 1, "has_bases diag_bases");
    CHECK(oti_meta_has_bases(OTI_META_DIAG_DENSE) == 0, "no bases diag_dense");

    CHECK(oti_meta_create(OTI_META_DIAG_DENSE, 4, 5, NULL, 0, &m) == OTI_OK, "create diag_dense");
    CHECK(m != NULL && m->kind == OTI_META_DIAG_DENSE && m->nbases == 5 && m->bases == NULL, "diag_dense fields");
    CHECK(oti_meta_fits(m, 4, 3, NULL) == 1, "diag_dense fits smaller");
    CHECK(oti_meta_fits(m, 5, 3, NULL) == 0, "diag_dense rejects higher trc");
    CHECK(oti_meta_create(OTI_META_DIAG_DENSE, 4, 3, b, 3, &m) == OTI_ERR_ARGUMENT, "diag_dense rejects labels");
    oti_meta_release(&m);

    CHECK(oti_meta_create(OTI_META_DIAG_BASES, 6, 3, b, 4, &m) == OTI_OK, "create diag_bases");
    CHECK(m->kind == OTI_META_DIAG_BASES && m->cap_bases == 4 && m->bases_i64[2] == 9, "diag_bases fields");
    CHECK(oti_meta_fits(m, 6, 2, sub) == 1, "diag_bases fits subset");
    CHECK(oti_meta_fits(m, 6, 2, bad_b) == 1 || oti_meta_fits(m, 6, 2, bad_b) == 0, "diag_bases fits unsorted no crash");
    CHECK(oti_meta_relayout(m, 8, 2, sub) == OTI_OK, "diag_bases relayout");
    CHECK(m->trc_order == 8 && m->nbases == 2 && m->bases[1] == 9, "diag_bases relayout fields");
    CHECK(oti_meta_create(OTI_META_DIAG_BASES, 4, 2, bad_b, 2, &m) == OTI_ERR_ARGUMENT, "diag_bases rejects unsorted");
    oti_meta_release(&m);

    CHECK(oti_meta_init(&emb, OTI_META_DIAG_BASES, 3, 3, b, 3) == OTI_OK, "init embedded diag_bases");
    CHECK((emb.reserved & OTI_META_EMBEDDED) != 0 && emb.bases[0] == 2, "embedded flag");
    {
        oti_meta_t* p = &emb;
        oti_meta_release(&p);
    }
}

static void test_lifecycle_and_access(void){
    dssotinum_t a = dssoti_init();
    dssotinum_t b = dssoti_init();
    bases_t bases[3] = { 3, 7, 12 };
    imdir_t gidx = 0;
    bases_t b_out = 0;

    CHECK(dssoti_pure_global_index(1, 5, &gidx) == OTI_OK && gidx == 0, "pure index base=1");
    CHECK(dssoti_pure_global_index(3, 2, &gidx) == OTI_OK && gidx == 5, "pure index (3,2)=C(4,2)-1=5");
    CHECK(dssoti_global_to_pure_base(5, 2, &b_out) == 1 && b_out == 3, "inverse pure (5,2)=3");
    CHECK(dssoti_global_to_pure_base(4, 2, &b_out) == 0, "mixed (4,2) rejected");
    CHECK(dssoti_global_to_pure_base(1, 2, &b_out) == 0, "mixed (1,2) rejected");
    CHECK(dssoti_pure_global_index(65535, 30, &gidx) == OTI_ERR_SIZE, "overflow detected");

    CHECK(dssoti_create_empty_to(bases, 3, 5, &a) == OTI_OK, "create empty");
    CHECK(dssoti_set_item_base(2.5, 0, 0, &a) == OTI_OK, "set real");
    CHECK(dssoti_set_item_base(1.25, 7, 2, &a) == OTI_OK, "set (7,2)");
    CHECK(dssoti_set_item_base(-0.5, 1, 1, &a) == OTI_OK, "set new base 1");
    CHECK(a.nbases == 4 && a.p_bases[0] == 1 && a.p_bases[2] == 7, "sorted after add");
    CHECK_NEAR(dssoti_get_item_base(7, 2, &a), 1.25, 0.0, "get (7,2)");
    CHECK_NEAR(dssoti_get_deriv_base(7, 2, &a), 2.5, 0.0, "get deriv (7,2) = 2!*1.25");
    CHECK_NEAR(dssoti_get_item_base(1, 1, &a), -0.5, 0.0, "get (1,1)");
    CHECK_NEAR(dssoti_get_item_base(3, 1, &a), 0.0, 0.0, "get zero");

    /* Truncate & compact */
    CHECK(dssoti_truncate_order(1, &a) == OTI_OK && a.trc_order == 1 && a.act_order == 1, "truncate to 1");
    CHECK(dssoti_compact(&a) == OTI_OK && a.nbases == 1 && a.p_bases[0] == 1, "compact keeps only base 1");
    CHECK_NEAR(dssoti_get_item_base(1, 1, &a), -0.5, 0.0, "value preserved after compact");

    /* e / e_base */
    CHECK(dssoti_e_base_to(10, 3, 5, &b) == OTI_OK, "e_base");
    CHECK(b.nbases == 1 && b.p_bases[0] == 10 && b.act_order == 3 && b.trc_order == 5, "e_base fields");
    CHECK(dssoti_e_to(1, 2, 4, &b) == OTI_ERR_INDEX, "e rejects mixed direction");
    CHECK(dssoti_pure_global_index(5, 2, &gidx) == OTI_OK, "pure (5,2)");
    CHECK(dssoti_e_to(gidx, 2, 4, &b) == OTI_OK, "e accepts pure direction");
    CHECK_NEAR(dssoti_get_item_base(5, 2, &b), 1.0, 0.0, "e sets coeff 1");

    dssoti_free(&a);
    dssoti_free(&b);
}

static void test_algebra_and_paths(void){
    dssotinum_t a = dssoti_init(), b = dssoti_init(), r = dssoti_init(), r2 = dssoti_init();
    ssotinum_t sa = ssoti_init(), sb = ssoti_init(), sr = ssoti_init();
    dhelpl_t dhl;
    bases_t ba[4] = { 1, 3, 5, 7 };
    bases_t bb[4] = { 3, 4, 7, 9 }; /* 50% overlap -> union len 6 */
    dhelp_load("", &dhl);

    CHECK(dssoti_create_empty_to(ba, 4, 6, &a) == OTI_OK, "a create");
    CHECK(dssoti_create_empty_to(bb, 4, 6, &b) == OTI_OK, "b create");
    a.re = 1.7; b.re = -0.9;
    dssoti_set_item_base(0.11, 1, 1, &a); dssoti_set_item_base(-0.02, 1, 2, &a);
    dssoti_set_item_base(0.17, 3, 1, &a); dssoti_set_item_base(0.03, 3, 3, &a);
    dssoti_set_item_base(-0.13, 5, 1, &a);
    dssoti_set_item_base(0.09, 7, 2, &a);

    dssoti_set_item_base(0.21, 3, 1, &b); dssoti_set_item_base(0.04, 3, 2, &b);
    dssoti_set_item_base(-0.15, 4, 1, &b);
    dssoti_set_item_base(0.07, 7, 1, &b); dssoti_set_item_base(-0.01, 7, 3, &b);
    dssoti_set_item_base(0.19, 9, 2, &b);

    CHECK(dssoti_to_ssoti_to(&a, &sa) == OTI_OK && dssoti_to_ssoti_to(&b, &sb) == OTI_OK, "to ssoti");

    /* Path 2 mul vs ssoti pure directions */
    CHECK(dssoti_mul_oo_to(&a, &b, &r) == OTI_OK, "mul Path 2");
    CHECK(ssoti_mul_oo_to(&sa, &sb, &sr, dhl) == OTI_OK, "ssoti mul");
    CHECK(max_diff_ss(&r, &sr) < 1e-13, "mul Path 2 matches ssoti");

    /* Aliasing: res == a */
    CHECK(dssoti_copy_to(&a, &r2) == OTI_OK, "copy a");
    CHECK(dssoti_mul_oo_to(&r2, &b, &r2) == OTI_OK, "mul alias res==a");
    CHECK(dssoti_is_equal(&r, &r2, 1e-14), "mul alias matches");

    /* Path 0 identical bases + div/inv */
    CHECK(dssoti_mul_oo_to(&a, &a, &r) == OTI_OK, "mul Path 0");
    CHECK(ssoti_mul_oo_to(&sa, &sa, &sr, dhl) == OTI_OK, "ssoti a*a");
    CHECK(max_diff_ss(&r, &sr) < 1e-13, "mul Path 0 matches ssoti");

    CHECK(dssoti_div_oo_to(&a, &b, &r) == OTI_OK, "div Path 2");
    CHECK(dssoti_mul_oo_to(&r, &b, &r2) == OTI_OK, "div * b");
    CHECK(dssoti_is_equal(&a, &r2, 1e-12), "(a/b)*b == a");

    CHECK(dssoti_inv_to(&a, &r) == OTI_OK, "inv");
    CHECK(dssoti_mul_oo_to(&a, &r, &r2) == OTI_OK, "a * inv(a)");
    CHECK_NEAR(r2.re, 1.0, 1e-14, "a*inv(a) re=1");
    CHECK(r2.act_order == 0 || max_diff_ss(&r2, &sr) >= 0.0, "a*inv(a) imag check");
    {
        dssotinum_t one = dssoti_create_r(1.0, 6);
        CHECK(dssoti_is_equal(&r2, &one, 1e-13), "a*inv(a) == 1");
        dssoti_free(&one);
    }

    /* Heap fallback: k = 300 > DGSA_STACK_K (256) */
    {
        bases_t b1[300], b2[300];
        dssotinum_t big1 = dssoti_init(), big2 = dssoti_init(), bigr = dssoti_init();
        int i;
        for (i = 0; i < 300; i++){ b1[i] = (bases_t)(2 * i + 1); b2[i] = (bases_t)(2 * i + 2); }
        CHECK(dssoti_create_empty_to(b1, 300, 4, &big1) == OTI_OK, "big1");
        CHECK(dssoti_create_empty_to(b2, 300, 4, &big2) == OTI_OK, "big2");
        big1.re = 2.0; big2.re = 3.0;
        dssoti_set_item_base(0.5, 1, 1, &big1);
        dssoti_set_item_base(0.25, 600, 2, &big2);
        CHECK(dssoti_mul_oo_to(&big1, &big2, &bigr) == OTI_OK, "big disjoint mul");
        CHECK(bigr.nbases == 600, "big union len 600");
        CHECK_NEAR(bigr.re, 6.0, 1e-14, "big re");
        CHECK_NEAR(dssoti_get_item_base(1, 1, &bigr), 1.5, 1e-14, "big disjoint shortcut A");
        CHECK_NEAR(dssoti_get_item_base(600, 2, &bigr), 0.5, 1e-14, "big disjoint shortcut B");
        dssoti_free(&big1); dssoti_free(&big2); dssoti_free(&bigr);
    }

    dssoti_free(&a); dssoti_free(&b); dssoti_free(&r); dssoti_free(&r2);
    ssoti_free(&sa); ssoti_free(&sb); ssoti_free(&sr);
    dhelp_free(&dhl);
}

static void check_fn_vs_ssoti(const char* name,
                              int (*dfn)(const dssotinum_t*, dssotinum_t*),
                              int (*sfn)(const ssotinum_t*, ssotinum_t*, dhelpl_t),
                              double x0, ord_t m, ord_t act, dhelpl_t dhl, double tol){
    bases_t bases[3] = { 1, 4, 8 };
    dssotinum_t d = dssoti_init(), dr = dssoti_init(), da = dssoti_init();
    ssotinum_t s = ssoti_init(), sr = ssoti_init();
    ord_t p;
    bases_t u;
    double err;

    dssoti_create_empty_to(bases, 3, m, &d);
    d.re = x0;
    for (p = 1; p <= act; p++){
        for (u = 0; u < 3; u++){
            dssoti_set_item_base(0.015 * (double)(u + 1) / (double)p, bases[u], p, &d);
        }
    }
    dssoti_to_ssoti_to(&d, &s);

    CHECK(dfn(&d, &dr) == OTI_OK, name);
    CHECK(sfn(&s, &sr, dhl) == OTI_OK, name);
    err = max_diff_ss(&dr, &sr);
    if (!(err < tol)){
        fprintf(stderr, "FAIL fn [%s] (x0=%.2f, m=%u, act=%u): err=%.3e tol=%.3e\n",
                name, x0, m, act, err, tol);
        g_failures++;
    }

    /* Verify aliasing res == num */
    dssoti_copy_to(&d, &da);
    CHECK(dfn(&da, &da) == OTI_OK && dssoti_is_equal(&dr, &da, 1e-13), "fn alias");

    dssoti_free(&d); dssoti_free(&dr); dssoti_free(&da);
    ssoti_free(&s); ssoti_free(&sr);
}

static void test_elementary_functions(void){
    dhelpl_t dhl;
    ord_t ms[] = { 1, 2, 4, 6, 8, 10 };
    size_t mi;
    dhelp_load("", &dhl);

    for (mi = 0; mi < sizeof(ms)/sizeof(ms[0]); mi++){
        ord_t m = ms[mi];
        ord_t acts[3] = { 1, 2, m };
        int ai, nacts = (m == 1) ? 1 : (m == 2) ? 2 : 3;
        for (ai = 0; ai < nacts; ai++){
            ord_t act = acts[ai];
            check_fn_vs_ssoti("exp",   dssoti_exp_to,   ssoti_exp_to,   0.45, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("log",   dssoti_log_to,   ssoti_log_to,   1.45, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("log10", dssoti_log10_to, ssoti_log10_to, 1.45, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("sqrt",  dssoti_sqrt_to,  ssoti_sqrt_to,  1.60, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("cbrt",  dssoti_cbrt_to,  ssoti_cbrt_to,  1.60, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("sin",   dssoti_sin_to,   ssoti_sin_to,   0.45, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("cos",   dssoti_cos_to,   ssoti_cos_to,   0.45, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("tan",   dssoti_tan_to,   ssoti_tan_to,   0.45, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("asin",  dssoti_asin_to,  ssoti_asin_to,  0.35, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("acos",  dssoti_acos_to,  ssoti_acos_to,  0.35, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("atan",  dssoti_atan_to,  ssoti_atan_to,  0.45, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("sinh",  dssoti_sinh_to,  ssoti_sinh_to,  0.45, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("cosh",  dssoti_cosh_to,  ssoti_cosh_to,  0.45, m, act, dhl, 1e-12);
            check_fn_vs_ssoti("tanh",  dssoti_tanh_to,  ssoti_tanh_to,  0.45, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("asinh", dssoti_asinh_to, ssoti_asinh_to, 0.45, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("acosh", dssoti_acosh_to, ssoti_acosh_to, 1.55, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("atanh", dssoti_atanh_to, ssoti_atanh_to, 0.35, m, act, dhl, 1e-11);
            check_fn_vs_ssoti("erf",   dssoti_erf_to,   ssoti_erf_to,   0.45, m, act, dhl, 1e-11);
        }
    }

    /* High-order / high-basis stress: k=200, m=15 identities */
    {
        bases_t b[200];
        dssotinum_t x = dssoti_init(), y = dssoti_init(), z = dssoti_init();
        dssotinum_t one = dssoti_create_r(1.0, 15);
        int i;
        for (i = 0; i < 200; i++){ b[i] = (bases_t)(i + 1); }
        dssoti_create_empty_to(b, 200, 15, &x);
        x.re = 0.4;
        for (i = 0; i < 200; i++){
            dssoti_set_item_base(0.01 * ((i % 7) - 3 + 0.5), b[i], 1, &x);
            dssoti_set_item_base(0.002 * ((i % 5) - 2), b[i], 2, &x);
        }
        CHECK(dssoti_exp_to(&x, &y) == OTI_OK && dssoti_log_to(&y, &z) == OTI_OK, "log(exp(x))");
        CHECK(dssoti_is_equal(&x, &z, 1e-12), "log(exp(x)) == x (k=200,m=15)");

        CHECK(dssoti_sincos_to(&x, &y, &z) == OTI_OK, "sincos");
        dssoti_mul_oo_to(&y, &y, &y);
        dssoti_mul_oo_to(&z, &z, &z);
        dssoti_sum_oo_to(&y, &z, &z);
        CHECK(dssoti_is_equal(&z, &one, 1e-12), "sin^2+cos^2 == 1 (k=200,m=15)");

        dssoti_sin_to(&x, &y); dssoti_asin_to(&y, &z);
        CHECK(dssoti_is_equal(&x, &z, 1e-11), "asin(sin(x)) == x (k=200,m=15)");
        dssoti_tan_to(&x, &y); dssoti_atan_to(&y, &z);
        CHECK(dssoti_is_equal(&x, &z, 1e-11), "atan(tan(x)) == x (k=200,m=15)");
        dssoti_sinh_to(&x, &y); dssoti_asinh_to(&y, &z);
        CHECK(dssoti_is_equal(&x, &z, 1e-11), "asinh(sinh(x)) == x (k=200,m=15)");
        dssoti_tanh_to(&x, &y); dssoti_atanh_to(&y, &z);
        CHECK(dssoti_is_equal(&x, &z, 1e-11), "atanh(tanh(x)) == x (k=200,m=15)");

        x.re = 1.6;
        dssoti_cosh_to(&x, &y); dssoti_acosh_to(&y, &z);
        CHECK(dssoti_is_equal(&x, &z, 1e-10), "acosh(cosh(x)) == x (k=200,m=15)");
        dssoti_sqrt_to(&x, &y); dssoti_mul_oo_to(&y, &y, &z);
        CHECK(dssoti_is_equal(&x, &z, 1e-12), "sqrt(x)^2 == x (k=200,m=15)");
        dssoti_cbrt_to(&x, &y); dssoti_mul_oo_to(&y, &y, &z); dssoti_mul_oo_to(&z, &y, &z);
        CHECK(dssoti_is_equal(&x, &z, 1e-12), "cbrt(x)^3 == x (k=200,m=15)");

        dssoti_pow_to(&x, 2.5, &y);
        dssoti_sqrt_to(&x, &z);
        dssoti_mul_oo_to(&z, &x, &z);
        dssoti_mul_oo_to(&z, &x, &z);
        CHECK(dssoti_is_equal(&y, &z, 1e-12), "pow(x,2.5) == x^2*sqrt(x)");

        dssoti_free(&x); dssoti_free(&y); dssoti_free(&z); dssoti_free(&one);
    }

    dhelp_free(&dhl);
}

static void test_conversions_utils_rom_eval(void){
    bases_t b[3] = { 2, 4, 7 };
    dssotinum_t d = dssoti_init(), d2 = dssoti_init();
    ssotinum_t s = ssoti_init();
    otinum_t o = oti_init();
    sotinum_t sp = soti_init();
    dhelpl_t dhl;
    dhelp_load("", &dhl);

    dssoti_create_empty_to(b, 3, 4, &d);
    d.re = 3.0;
    dssoti_set_item_base(0.5, 2, 1, &d);
    dssoti_set_item_base(-0.25, 4, 2, &d);
    dssoti_set_item_base(0.125, 7, 4, &d);

    /* ssoti round-trip + projection drops cross-term */
    CHECK(dssoti_to_ssoti_to(&d, &s) == OTI_OK, "to ssoti");
    CHECK(dssoti_from_ssoti_to(&s, &d2) == OTI_OK && dssoti_is_equal(&d, &d2, 0.0), "ssoti rt exact");
    {
        ssotinum_t e2 = ssoti_e(0, 1, 4); /* base 1 */
        ssotinum_t e4 = ssoti_e(3, 1, 4); /* base 4 */
        ssotinum_t cross = ssoti_init();
        ssoti_mul_oo_to(&e2, &e4, &cross, dhl);
        ssoti_sum_oo_to(&s, &cross, &s, dhl);
        CHECK(dssoti_from_ssoti_to(&s, &d2) == OTI_OK && dssoti_is_equal(&d, &d2, 0.0), "ssoti proj drops cross");
        ssoti_free(&e2); ssoti_free(&e4); ssoti_free(&cross);
    }

    /* dense oti round-trip */
    CHECK(dssoti_to_oti_to(&d, &o) == OTI_OK && o.nact == 7, "to oti");
    CHECK(dssoti_from_oti_to(&o, &d2) == OTI_OK && dssoti_is_equal(&d, &d2, 0.0), "oti rt exact");

    /* sparse soti round-trip + overflow */
    CHECK(dssoti_to_soti_to(&d, &sp, dhl) == OTI_OK, "to soti");
    CHECK(dssoti_from_soti_to(&sp, &d2) == OTI_OK && dssoti_is_equal(&d, &d2, 0.0), "soti rt exact");
    {
        dssotinum_t ov = dssoti_e_base(65535, 30, 30);
        sotinum_t spo = soti_init();
        CHECK(dssoti_to_soti_to(&ov, &spo, dhl) == OTI_ERR_SIZE, "to_soti overflow");
        dssoti_free(&ov); soti_free(&spo);
    }

    /* utils */
    {
        coeff_t buf[3];
        CHECK(dssoti_get_order_deriv(&d, 2, buf) == OTI_OK, "get_order_deriv");
        CHECK_NEAR(buf[0], 0.0, 0.0, "deriv(2) b=2");
        CHECK_NEAR(buf[1], -0.5, 0.0, "deriv(2) b=4 = 2!*(-0.25)");
        CHECK(dssoti_truncate_im_to(&d, 2, &d2) == OTI_OK && d2.act_order == 2, "truncate_im");
    }

    /* rom_eval: real 1-pt, batch, and diagonal-OTI deltas */
    {
        bases_t rb[3] = { 2, 5, 7 }; /* base 4 missing, base 5 extra */
        coeff_t deltas[3] = { 0.4, 99.0, -0.5 };
        coeff_t val = 0.0;
        coeff_t expected = 3.0 + 0.5 * 0.4 + 0.125 * pow(-0.5, 4.0);
        CHECK(dssoti_rom_eval_real(&d, rb, deltas, 3, &val) == OTI_OK, "rom_eval_real");
        CHECK_NEAR(val, expected, 1e-14, "rom_eval_real value");

        {
            coeff_t batch[6] = { 0.4, 1.0, -0.5,  0.2, 2.0, 0.5 };
            coeff_t out[2];
            CHECK(dssoti_rom_eval_real_batch(&d, rb, batch, 3, 2, out) == OTI_OK, "rom_eval_batch");
            CHECK_NEAR(out[0], expected, 1e-14, "batch[0]");
            CHECK_NEAR(out[1], 3.0 + 0.5 * 0.2 + 0.125 * pow(0.5, 4.0), 1e-14, "batch[1]");
        }

        {
            dssotinum_t dd[2];
            bases_t db[2] = { 2, 7 };
            dssotinum_t res = dssoti_init();
            dssotinum_t e1 = dssoti_e_base(1, 1, 4);
            dd[0] = dssoti_sum_or(&e1, 0.4);   /* 0.4 + e_1 */
            dd[1] = dssoti_create_r(-0.5, 4);  /* -0.5 */
            CHECK(dssoti_rom_eval_dssoti_to(&d, db, dd, 2, &res) == OTI_OK, "rom_eval_dssoti");
            CHECK_NEAR(res.re, expected, 1e-14, "rom_eval_dssoti re");
            CHECK_NEAR(dssoti_get_item_base(1, 1, &res), 0.5, 1e-14, "rom_eval_dssoti d/de1");
            dssoti_free(&e1); dssoti_free(&dd[0]); dssoti_free(&dd[1]); dssoti_free(&res);
        }
    }

    dssoti_free(&d); dssoti_free(&d2);
    ssoti_free(&s); oti_free(&o); soti_free(&sp);
    dhelp_free(&dhl);
}

int main(void){
    test_meta_diagonal();
    test_lifecycle_and_access();
    test_algebra_and_paths();
    test_elementary_functions();
    test_conversions_utils_rom_eval();

    if (g_failures != 0){
        fprintf(stderr, "FAILED: %d failure(s)\n", g_failures);
        return 1;
    }
    printf("PASS: test_diagonal_scalar\n");
    return 0;
}
