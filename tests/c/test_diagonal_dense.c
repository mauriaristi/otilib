// Phase 5 C unit tests for diagonal dense OTI numbers (dotinum_t, oarrd_t, arrdo_t, 'OTG'
// DGIO_SUB_DENSE I/O, feoarrd_t Gauss, lild_t/csrd_t sparse matrices).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oti/diagonal.h"

static int g_failures = 0;

static inline int32_t oarrdss_kind(const oarrdss_t* a){
    return (a != NULL && a->meta != NULL) ? a->meta->kind : -1;
}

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

static double max_diff_doti_dss(const dotinum_t* d, const dssotinum_t* s){
    double mx = fabs(d->re - s->re);
    bases_t max_b = d->nact;
    ord_t max_p = d->trc_order;
    bases_t b;
    ord_t p;
    if (s->nbases > 0 && s->p_bases[s->nbases - 1u] > max_b){
        max_b = s->p_bases[s->nbases - 1u];
    }
    if (s->trc_order > max_p){
        max_p = s->trc_order;
    }
    for (p = 1; p <= max_p; p++){
        for (b = 1; b <= max_b; b++){
            double dv = doti_get_item_base(b, p, d);
            double sv = dssoti_get_item_base(b, p, s);
            double diff = fabs(dv - sv);
            if (diff > mx){ mx = diff; }
        }
    }
    return mx;
}

static double max_diff_oarrd_dss(const oarrd_t* d, const oarrdss_t* s){
    uint64_t sz = oarrdss_size(d);
    double mx = 0.0;
    bases_t max_b = oarrdss_nbases(d);
    ord_t max_p = oarrdss_trc_order(d);
    uint64_t nr = oarrdss_nrows(d), nc = oarrdss_ncols(d), i, j;
    dotinum_t di = doti_init();
    dssotinum_t si = dssoti_init();
    if (sz != oarrdss_size(s) || nr != oarrdss_nrows(s) || nc != oarrdss_ncols(s)){
        return 1e300;
    }
    if (oarrdss_nbases(s) > 0 && oarrdss_bases(s)[oarrdss_nbases(s) - 1u] > max_b){
        max_b = oarrdss_bases(s)[oarrdss_nbases(s) - 1u];
    }
    if (oarrdss_trc_order(s) > max_p){
        max_p = oarrdss_trc_order(s);
    }
    for (i = 0; i < nr; i++){
        for (j = 0; j < nc; j++){
            double diff;
            oarrd_get_item_to(i, j, d, &di);
            oarrdss_get_item_to(i, j, s, &si);
            diff = max_diff_doti_dss(&di, &si);
            if (diff > mx){ mx = diff; }
        }
    }
    doti_free(&di);
    dssoti_free(&si);
    return mx;
}

static dotinum_t make_doti_sample(bases_t nact, ord_t trc, double re, double scale){
    dotinum_t x = doti_create_empty(nact, trc);
    bases_t b;
    ord_t p;
    x.re = re;
    for (p = 1; p <= trc; p++){
        for (b = 1; b <= nact; b++){
            double val = scale * (0.13 * (double)b - 0.04 * (double)p + 0.02 * (double)(b * p));
            doti_set_item_base(val, b, p, &x);
        }
    }
    return x;
}

static double fact_d(ord_t p){
    double f = 1.0;
    ord_t k;
    for (k = 2; k <= p; k++){ f *= (double)k; }
    return f;
}

static void test_scalar_lifecycle_and_access(void){
    dotinum_t z = doti_init();
    dotinum_t r = doti_create_r(2.5, 4);
    dotinum_t e = doti_e_base(3, 1, 4);
    dotinum_t e0 = doti_e(5, 2, 4);
    dotinum_t cp = doti_init();
    dotinum_t eq = doti_init();
    coeff_t buf[5];
    dotinum_t ext = doti_init();
    dotinum_t tr = doti_init();

    CHECK(z.re == 0.0 && z.p_im == NULL && z.nact == 0 && z.trc_order == 0, "doti_init");
    CHECK(r.re == 2.5 && r.nact == 0 && r.trc_order == 4, "doti_create_r");
    CHECK(e.nact == 3 && e.act_order == 1 && e.trc_order == 4, "doti_e_base meta");
    CHECK_NEAR(doti_get_item_base(3, 1, &e), 1.0, 0.0, "doti_e_base val");
    CHECK_NEAR(doti_get_item(2, 1, &e), 1.0, 0.0, "doti_e_base 0-based");
    CHECK_NEAR(doti_get_item_base(2, 1, &e), 0.0, 0.0, "doti_e_base other");
    CHECK_NEAR(doti_get_item_base(3, 2, &e0), 1.0, 0.0, "doti_e 0-based order 2");
    CHECK_NEAR(doti_get_deriv_base(3, 2, &e0), fact_d(2), 1e-15, "doti_get_deriv_base");
    CHECK_NEAR(doti_get_deriv(5, 2, &e0), fact_d(2), 1e-15, "doti_get_deriv");

    CHECK(doti_reserve(&e, 6, 5) == OTI_OK && e.cap_nact >= 6 && e.trc_order == 5, "doti_reserve");
    CHECK(doti_add_bases(5, &e) == OTI_OK && e.nact == 5, "doti_add_bases");
    CHECK(doti_set_item_base(7.0, 5, 4, &e) == OTI_OK && e.act_order == 4, "doti_set_item_base");
    CHECK(doti_set_item(3.0, 2, 2, &e) == OTI_OK, "doti_set_item");
    CHECK_NEAR(doti_get_item_base(2, 2, &e), 3.0, 0.0, "doti_set_item readback");
    CHECK(doti_get_order_im(&e, 4, buf) == OTI_OK, "doti_get_order_im");
    CHECK_NEAR(buf[4], 7.0, 0.0, "order im val");
    CHECK(doti_get_order_deriv(&e, 4, buf) == OTI_OK, "doti_get_order_deriv");
    CHECK_NEAR(buf[4], 7.0 * fact_d(4), 1e-12, "order deriv val");

    CHECK(doti_extract_im_to(&e, 2, &ext) == OTI_OK, "doti_extract_im_to");
    CHECK_NEAR(doti_get_item_base(2, 2, &ext), 3.0, 0.0, "extract_im val");
    CHECK(doti_extract_deriv_to(&e, 2, &ext) == OTI_OK, "doti_extract_deriv_to");
    CHECK_NEAR(doti_get_item_base(2, 2, &ext), 6.0, 1e-14, "extract_deriv val");
    CHECK(doti_truncate_im_to(&e, 2, &tr) == OTI_OK, "doti_truncate_im_to");
    CHECK_NEAR(doti_get_item_base(5, 4, &tr), 0.0, 0.0, "truncate_im dropped high");
    CHECK_NEAR(doti_get_item_base(2, 2, &tr), 3.0, 0.0, "truncate_im kept order 2");

    CHECK(doti_copy_to(&e, &cp) == OTI_OK, "doti_copy_to");
    CHECK(doti_is_equal(&e, &cp, 1e-15) == 1, "doti_is_equal true");
    doti_set_r(9.0, &cp);
    CHECK(doti_is_equal(&e, &cp, 1e-15) == 0, "doti_is_equal false");

    CHECK(doti_set_item_base(0.0, 5, 4, &e) == OTI_OK, "zero high entry");
    CHECK(doti_compact(&e) == OTI_OK, "doti_compact");
    CHECK(e.nact == 3 && e.act_order == 2, "doti_compact trimmed nact & act_order");

    CHECK(doti_copy_to(&e, &eq) == OTI_OK, "copy for truncate_order");
    CHECK(doti_truncate_order(1, &eq) == OTI_OK, "doti_truncate_order");
    CHECK(eq.trc_order == 1 && eq.act_order == 1, "truncate_order updated orders");
    CHECK_NEAR(doti_get_item_base(2, 2, &eq), 0.0, 0.0, "truncate_order dropped order 2");
    CHECK_NEAR(doti_get_item_base(3, 1, &eq), 1.0, 0.0, "truncate_order kept order 1");

    doti_free(&z); doti_free(&r); doti_free(&e); doti_free(&e0);
    doti_free(&cp); doti_free(&eq); doti_free(&ext); doti_free(&tr);
}

static void test_scalar_algebra_and_functions(void){
    ord_t trc = 5;
    dotinum_t a = make_doti_sample(4, trc, 1.4, 0.35);
    dotinum_t b = make_doti_sample(6, trc, 2.1, -0.22);
    dssotinum_t sa = doti_to_dssoti(&a);
    dssotinum_t sb = doti_to_dssoti(&b);
    dotinum_t rd = doti_init(), ali = doti_init();
    dssotinum_t rs = dssoti_init();

    // Zero-merge algebra + aliasing.
    doti_sum_oo_to(&a, &b, &rd); dssoti_sum_oo_to(&sa, &sb, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "sum_oo");
    doti_copy_to(&a, &ali); doti_sum_oo_to(&ali, &b, &ali);
    CHECK(doti_is_equal(&ali, &rd, 1e-15), "sum_oo alias");

    doti_sub_oo_to(&a, &b, &rd); dssoti_sub_oo_to(&sa, &sb, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "sub_oo");
    doti_sub_ro_to(3.2, &a, &rd); dssoti_sub_ro_to(3.2, &sa, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "sub_ro");
    doti_sub_or_to(&a, 3.2, &rd); dssoti_sub_or_to(&sa, 3.2, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "sub_or");
    doti_sum_or_to(&a, -0.7, &rd); dssoti_sum_or_to(&sa, -0.7, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "sum_or");
    doti_neg_to(&a, &rd); dssoti_neg_to(&sa, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "neg");

    doti_mul_oo_to(&a, &b, &rd); dssoti_mul_oo_to(&sa, &sb, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-13, "mul_oo");
    doti_copy_to(&a, &ali); doti_mul_oo_to(&ali, &b, &ali);
    CHECK(doti_is_equal(&ali, &rd, 1e-15), "mul_oo alias");
    doti_mul_or_to(&a, 1.7, &rd); dssoti_mul_or_to(&sa, 1.7, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "mul_or");

    doti_trunc_mul_oo_to(&a, &b, 3, &rd); dssoti_trunc_mul_oo_to(&sa, &sb, 3, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-13 && rd.trc_order == 3, "trunc_mul_oo");

    doti_div_oo_to(&a, &b, &rd); dssoti_div_oo_to(&sa, &sb, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-12, "div_oo");
    doti_div_or_to(&a, 2.3, &rd); dssoti_div_or_to(&sa, 2.3, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "div_or");
    doti_div_ro_to(2.3, &a, &rd); dssoti_div_ro_to(2.3, &sa, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-12, "div_ro");
    doti_inv_to(&a, &rd); dssoti_inv_to(&sa, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-12, "inv");
    doti_abs_to(&a, &rd); dssoti_abs_to(&sa, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-14, "abs");
    doti_pow_oo_to(&a, &b, &rd); dssoti_pow_oo_to(&sa, &sb, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-11, "pow_oo");
    doti_pow_to(&a, 2.5, &rd); dssoti_pow_to(&sa, 2.5, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-11, "pow");
    doti_logb_to(&a, 3.0, &rd); dssoti_logb_to(&sa, 3.0, &rs);
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-12, "logb");

    // All 18 elementary functions (pick domains valid for every function).
    {
        dotinum_t x_unit = make_doti_sample(4, trc, 0.35, 0.15);
        dotinum_t x_gt1  = make_doti_sample(4, trc, 1.85, 0.15);
        dssotinum_t s_unit = doti_to_dssoti(&x_unit);
        dssotinum_t s_gt1  = doti_to_dssoti(&x_gt1);
        dotinum_t s2 = doti_init(), c2 = doti_init();
        dssotinum_t ss2 = dssoti_init(), sc2 = dssoti_init();
        coeff_t tay[6] = { 1.0, -0.5, 0.25, -0.1, 0.05, -0.02 };
        coeff_t der[6] = { 1.0, -0.5, 0.5, -0.6, 1.2, -2.4 };

#define CMP_FN(fn, xd, xs) do {                                      \
    doti_##fn##_to((xd), &rd);                                       \
    dssoti_##fn##_to((xs), &rs);                                     \
    CHECK(max_diff_doti_dss(&rd, &rs) < 1e-11, #fn);                 \
} while (0)

        CMP_FN(exp,   &x_unit, &s_unit);
        CMP_FN(log,   &x_gt1,  &s_gt1);
        CMP_FN(log10, &x_gt1,  &s_gt1);
        CMP_FN(sqrt,  &x_gt1,  &s_gt1);
        CMP_FN(cbrt,  &x_gt1,  &s_gt1);
        CMP_FN(sin,   &x_unit, &s_unit);
        CMP_FN(cos,   &x_unit, &s_unit);
        CMP_FN(tan,   &x_unit, &s_unit);
        CMP_FN(asin,  &x_unit, &s_unit);
        CMP_FN(acos,  &x_unit, &s_unit);
        CMP_FN(atan,  &x_unit, &s_unit);
        CMP_FN(sinh,  &x_unit, &s_unit);
        CMP_FN(cosh,  &x_unit, &s_unit);
        CMP_FN(tanh,  &x_unit, &s_unit);
        CMP_FN(asinh, &x_unit, &s_unit);
        CMP_FN(acosh, &x_gt1,  &s_gt1);
        CMP_FN(atanh, &x_unit, &s_unit);
        CMP_FN(erf,   &x_unit, &s_unit);
#undef CMP_FN

        CHECK(doti_sincos_to(&x_unit, &s2, &c2) == OTI_OK, "sincos");
        dssoti_sincos_to(&s_unit, &ss2, &sc2);
        CHECK(max_diff_doti_dss(&s2, &ss2) < 1e-13 && max_diff_doti_dss(&c2, &sc2) < 1e-13, "sincos vals");

        CHECK(doti_sinhcosh_to(&x_unit, &s2, &c2) == OTI_OK, "sinhcosh");
        dssoti_sinhcosh_to(&s_unit, &ss2, &sc2);
        CHECK(max_diff_doti_dss(&s2, &ss2) < 1e-13 && max_diff_doti_dss(&c2, &sc2) < 1e-13, "sinhcosh vals");

        doti_feval_taylor_to(tay, &x_unit, &rd);
        dssoti_feval_taylor_to(tay, &s_unit, &rs);
        CHECK(max_diff_doti_dss(&rd, &rs) < 1e-13, "feval_taylor");

        doti_feval_to(der, &x_unit, &rd);
        dssoti_feval_to(der, &s_unit, &rs);
        CHECK(max_diff_doti_dss(&rd, &rs) < 1e-13, "feval");

        doti_free(&x_unit); doti_free(&x_gt1);
        dssoti_free(&s_unit); dssoti_free(&s_gt1);
        doti_free(&s2); doti_free(&c2);
        dssoti_free(&ss2); dssoti_free(&sc2);
    }

    doti_free(&a); doti_free(&b); doti_free(&rd); doti_free(&ali);
    dssoti_free(&sa); dssoti_free(&sb); dssoti_free(&rs);
}

static void test_scalar_conversions_and_rom_eval(void){
    dhelpl_t dhl;
    dhelp_load("", &dhl);
    dotinum_t d = make_doti_sample(4, 3, 1.5, 0.4);
    dssotinum_t dss = doti_to_dssoti(&d);
    otinum_t o = doti_to_oti(&d);
    ssotinum_t ss = doti_to_ssoti(&d);
    sotinum_t so = doti_to_soti(&d, dhl);
    dotinum_t back = doti_init();

    CHECK(doti_from_dssoti_to(&dss, &back) == OTI_OK && doti_is_equal(&d, &back, 1e-15), "roundtrip dssoti");
    CHECK(doti_from_oti_to(&o, &back) == OTI_OK && doti_is_equal(&d, &back, 1e-15), "roundtrip oti");
    CHECK(doti_from_ssoti_to(&ss, &back) == OTI_OK && doti_is_equal(&d, &back, 1e-15), "roundtrip ssoti");
    CHECK(doti_from_soti_to(&so, &back) == OTI_OK && doti_is_equal(&d, &back, 1e-15), "roundtrip soti");

    // rom_eval real, batch, scalar doti, and SoA oarrd.
    {
        bases_t rb[2] = { 1, 3 };
        coeff_t deltas[2] = { 0.25, -0.4 };
        coeff_t batch_d[6] = { 0.1, -0.2, 0.3, 0.2, 0.4, -0.1 };
        coeff_t out_d = 0.0, out_s = 0.0;
        coeff_t bout_d[3], bout_s[3];
        dotinum_t dd[2], d_res = doti_init();
        dssotinum_t sd[2], s_res = dssoti_init();
        oarrd_t od0 = oarrd_init(), od1 = oarrd_init(), oa_res = oarrd_init();
        const oarrd_t* p_od[2];
        oarrdss_t os0 = oarrdss_init(), os1 = oarrdss_init(), os_res = oarrdss_init();
        const oarrdss_t* p_os[2];
        int i;

        CHECK(doti_rom_eval_real(&d, rb, deltas, 2, &out_d) == OTI_OK, "rom_eval_real");
        CHECK(dssoti_rom_eval_real(&dss, rb, deltas, 2, &out_s) == OTI_OK, "dss rom_eval_real");
        CHECK_NEAR(out_d, out_s, 1e-14, "rom_eval_real match");

        CHECK(doti_rom_eval_real_batch(&d, rb, batch_d, 2, 3, bout_d) == OTI_OK, "rom_eval_real_batch");
        CHECK(dssoti_rom_eval_real_batch(&dss, rb, batch_d, 2, 3, bout_s) == OTI_OK, "dss rom_eval_real_batch");
        for (i = 0; i < 3; i++){ CHECK_NEAR(bout_d[i], bout_s[i], 1e-14, "rom_eval_real_batch match"); }

        dd[0] = make_doti_sample(2, 3, 0.15, 0.1);
        dd[1] = make_doti_sample(3, 3, -0.25, 0.08);
        sd[0] = doti_to_dssoti(&dd[0]);
        sd[1] = doti_to_dssoti(&dd[1]);
        CHECK(doti_rom_eval_doti_to(&d, rb, dd, 2, &d_res) == OTI_OK, "rom_eval_doti");
        CHECK(dssoti_rom_eval_dssoti_to(&dss, rb, sd, 2, &s_res) == OTI_OK, "dss rom_eval_dssoti");
        CHECK(max_diff_doti_dss(&d_res, &s_res) < 1e-13, "rom_eval_doti match");

        oarrd_from_doti_to(&dd[0], &od0);
        oarrd_from_doti_to(&dd[1], &od1);
        oarrdss_from_dssoti_to(&sd[0], &os0);
        oarrdss_from_dssoti_to(&sd[1], &os1);
        p_od[0] = &od0; p_od[1] = &od1;
        p_os[0] = &os0; p_os[1] = &os1;
        CHECK(doti_rom_eval_oti_to(&d, rb, 2, p_od, 3, &oa_res) == OTI_OK, "doti_rom_eval_oti_to");
        CHECK(oarrdss_kind(&oa_res) == OTI_META_DIAG_DENSE && oarrdss_bases(&oa_res) == NULL,
              "doti_rom_eval_oti_to dense meta");
        {
            oarrd_t dsc = oarrd_init();
            oarrdss_t ssc = oarrdss_init();
            oarrd_from_doti_to(&d, &dsc);
            oarrdss_from_dssoti_to(&dss, &ssc);
            CHECK(oarrdss_rom_eval_oti_to(&ssc, rb, 2, p_os, 3, OTI_ROM_OUTER, &os_res) == OTI_OK,
                  "dssoti oarrdss_rom_eval_oti_to");
            CHECK(max_diff_oarrd_dss(&oa_res, &os_res) < 1e-13, "doti_rom_eval_oti match");
            oarrdss_free(&dsc); oarrdss_free(&ssc);
        }

        doti_free(&dd[0]); doti_free(&dd[1]); doti_free(&d_res);
        dssoti_free(&sd[0]); dssoti_free(&sd[1]); dssoti_free(&s_res);
        oarrdss_free(&od0); oarrdss_free(&od1); oarrdss_free(&oa_res);
        oarrdss_free(&os0); oarrdss_free(&os1); oarrdss_free(&os_res);
    }

    doti_free(&d); doti_free(&back); dssoti_free(&dss);
    oti_free(&o); ssoti_free(&ss); soti_free(&so);
    dhelp_free(&dhl);
}

static void test_soa_linalg_and_conversions(void){
    const uint64_t n = 3;
    const bases_t k = 4;
    const ord_t trc = 3;
    oarrd_t A = oarrd_zeros(k, n, n, trc);
    oarrd_t M = oarrd_zeros(k, n, n, trc);
    oarrd_t b = oarrd_zeros(k, n, 1, trc);
    oarrd_t eye = oarrd_eye(n, trc);
    oarrd_t x = oarrd_init(), invA = oarrd_init(), prod = oarrd_init();
    oarrd_t w = oarrd_init(), V = oarrd_init(), Q = oarrd_init(), R = oarrd_init();
    oarrdss_t As = oarrdss_init(), Ms = oarrdss_init(), bs = oarrdss_init();
    oarrdss_t xs = oarrdss_init(), invAs = oarrdss_init();
    oarrdss_t ws = oarrdss_init(), Vs = oarrdss_init();
    dotinum_t det_d = doti_init(), item = doti_init(), dp = doti_init();
    dssotinum_t det_s = dssoti_init();
    uint64_t i, j;

    CHECK(oarrdss_kind(&A) == OTI_META_DIAG_DENSE && oarrdss_bases(&A) == NULL, "oarrd DIAG_DENSE meta");
    CHECK(oarrdss_kind(&eye) == OTI_META_DIAG_DENSE && oarrdss_bases(&eye) == NULL, "oarrd_eye meta");
    CHECK(oarrd_reserve(&A, 6, n, n, trc) == OTI_OK && oarrdss_kind(&A) == OTI_META_DIAG_DENSE,
          "oarrd_reserve keeps DIAG_DENSE");
    CHECK(oarrdss_bases(&A) == NULL, "oarrd_reserve keeps bases NULL");
    CHECK(oarrd_add_bases(5, &A) == OTI_OK && oarrdss_nbases(&A) == 5 && oarrdss_bases(&A) == NULL,
          "oarrd_add_bases keeps DIAG_DENSE");
    CHECK(oarrdss_compact_to(&A, &prod) == OTI_OK && oarrdss_kind(&prod) == OTI_META_DIAG_DENSE,
          "compact_to keeps DIAG_DENSE");
    CHECK(oarrdss_nbases(&prod) == 0, "compact_to trimmed zero bases");

    // Symmetric positive definite A and M.
    for (i = 0; i < n; i++){
        for (j = i; j < n; j++){
            double reA = (i == j) ? (5.0 + (double)i * 2.3) : (0.4 * (double)(i + j));
            double reM = (i == j) ? (2.0 + (double)i * 0.7) : (0.15);
            dotinum_t va = make_doti_sample(k, trc, reA, 0.08 * (double)(i + j + 1));
            dotinum_t vm = make_doti_sample(k, trc, reM, 0.03 * (double)(i + 1));
            oarrd_set_item(&va, i, j, &A);
            oarrd_set_item(&va, j, i, &A);
            oarrd_set_item(&vm, i, j, &M);
            oarrd_set_item(&vm, j, i, &M);
            doti_free(&va); doti_free(&vm);
        }
        item = make_doti_sample(k, trc, 1.0 + (double)i, 0.12);
        oarrd_set_item(&item, i, 0, &b);
        doti_free(&item);
    }

    CHECK(oarrdss_compact_to(&A, &prod) == OTI_OK && oarrdss_nbases(&prod) == k, "compact kept active k");
    CHECK(oarrdss_kind(&prod) == OTI_META_DIAG_DENSE && oarrdss_bases(&prod) == NULL, "compact meta");

    CHECK(oarrd_to_oarrdss_to(&A, &As) == OTI_OK, "to_oarrdss");
    CHECK(oarrd_to_oarrdss_to(&M, &Ms) == OTI_OK, "M to_oarrdss");
    CHECK(oarrd_to_oarrdss_to(&b, &bs) == OTI_OK, "b to_oarrdss");
    CHECK(oarrdss_kind(&As) == OTI_META_DIAG_BASES, "oarrdss kind");

    // Tier 1: solve, inv, det, matmul, dot_product.
    CHECK(oarrdss_solve_to(&A, &b, &x) == OTI_OK && oarrdss_kind(&x) == OTI_META_DIAG_DENSE, "solve");
    CHECK(oarrdss_solve_to(&As, &bs, &xs) == OTI_OK, "dss solve");
    CHECK(max_diff_oarrd_dss(&x, &xs) < 1e-12, "solve match");

    CHECK(oarrdss_inv_to(&A, &invA) == OTI_OK && oarrdss_kind(&invA) == OTI_META_DIAG_DENSE, "inv");
    CHECK(oarrdss_inv_to(&As, &invAs) == OTI_OK, "dss inv");
    CHECK(max_diff_oarrd_dss(&invA, &invAs) < 1e-12, "inv match");

    CHECK(oarrd_det_to(&A, &det_d) == OTI_OK, "det");
    CHECK(oarrdss_det_to(&As, &det_s) == OTI_OK, "dss det");
    CHECK(max_diff_doti_dss(&det_d, &det_s) < 1e-10, "det match");

    CHECK(oarrdss_matmul_OO_to(&A, &invA, &prod) == OTI_OK, "matmul");
    for (i = 0; i < n; i++){
        for (j = 0; j < n; j++){
            dotinum_t eij = oarrd_get_item(i, j, &prod);
            CHECK_NEAR(eij.re, (i == j) ? 1.0 : 0.0, 1e-12, "A * inv(A) real");
            CHECK(eij.act_order == 0 || fabs(doti_get_item_base(1, 1, &eij)) < 1e-12, "A * inv(A) im");
            doti_free(&eij);
        }
    }

    CHECK(oarrd_dot_product_OO_to(&b, &b, &dp) == OTI_OK && dp.re > 0.0, "dot_product");

    // Tier 2: eigh, geigh, qr.
    CHECK(oarrdss_eigh_to(&A, 1, 0, 1e-12, &w, &V) == OTI_OK, "eigh");
    CHECK(oarrdss_kind(&w) == OTI_META_DIAG_DENSE && oarrdss_kind(&V) == OTI_META_DIAG_DENSE, "eigh dense meta");
    CHECK(oarrdss_eigh_to(&As, 1, 0, 1e-12, &ws, &Vs) == OTI_OK, "dss eigh");
    CHECK(max_diff_oarrd_dss(&w, &ws) < 1e-11, "eigh vals match");

    CHECK(oarrdss_geigh_to(&A, &M, 1, NULL, 0, 0, 1e-12, &w, &V) == OTI_OK, "geigh");
    CHECK(oarrdss_geigh_to(&As, &Ms, 1, NULL, 0, 0, 1e-12, &ws, &Vs) == OTI_OK, "dss geigh");
    CHECK(max_diff_oarrd_dss(&w, &ws) < 1e-11, "geigh vals match");

    CHECK(oarrdss_qr_to(&A, 1e-12, &Q, &R) == OTI_OK, "qr");
    CHECK(oarrdss_kind(&Q) == OTI_META_DIAG_DENSE && oarrdss_kind(&R) == OTI_META_DIAG_DENSE, "qr dense meta");
    CHECK(oarrdss_matmul_OO_to(&Q, &R, &prod) == OTI_OK, "Q * R");
    CHECK(max_diff_oarrd_dss(&prod, &As) < 1e-11, "Q * R == A");

    // Cross-algebra conversions: oarrdss, oarr, oarrss, arrso.
    {
        oarr_t oa = oarr_init();
        oarrss_t oss = oarrss_init();
        arrso_t aso = arrso_init();
        oarrd_t back = oarrd_init();
        dhelpl_t dhl;
    dhelp_load("", &dhl);

        CHECK(oarrd_from_oarrdss_to(&As, &back) == OTI_OK && oarrdss_kind(&back) == OTI_META_DIAG_DENSE,
              "from_oarrdss");
        CHECK(max_diff_oarrd_dss(&back, &As) < 1e-15, "from_oarrdss match");

        CHECK(oarrdss_to_oarr_to(&A, &oa) == OTI_OK && oarrd_from_oarr_to(&oa, &back) == OTI_OK, "oarr roundtrip");
        CHECK(oarrdss_kind(&back) == OTI_META_DIAG_DENSE && max_diff_oarrd_dss(&back, &As) < 1e-14,
              "oarr roundtrip match");

        CHECK(oarrdss_to_oarrss_to(&A, &oss) == OTI_OK && oarrd_from_oarrss_to(&oss, &back) == OTI_OK,
              "oarrss roundtrip");
        CHECK(oarrdss_kind(&back) == OTI_META_DIAG_DENSE && max_diff_oarrd_dss(&back, &As) < 1e-14,
              "oarrss roundtrip match");

        CHECK(oarrdss_to_arrso_to(&A, &aso, dhl) == OTI_OK && oarrd_from_arrso_to(&aso, &back) == OTI_OK,
              "arrso roundtrip");
        CHECK(oarrdss_kind(&back) == OTI_META_DIAG_DENSE && max_diff_oarrd_dss(&back, &As) < 1e-14,
              "arrso roundtrip match");

        oarr_free(&oa); oarrss_free(&oss); arrso_free(&aso); oarrdss_free(&back);
        dhelp_free(&dhl);
    }

    oarrdss_free(&A); oarrdss_free(&M); oarrdss_free(&b); oarrdss_free(&eye);
    oarrdss_free(&x); oarrdss_free(&invA); oarrdss_free(&prod);
    oarrdss_free(&w); oarrdss_free(&V); oarrdss_free(&Q); oarrdss_free(&R);
    oarrdss_free(&As); oarrdss_free(&Ms); oarrdss_free(&bs);
    oarrdss_free(&xs); oarrdss_free(&invAs); oarrdss_free(&ws); oarrdss_free(&Vs);
    doti_free(&det_d); doti_free(&dp); dssoti_free(&det_s);
}

static void test_aos_io_gauss_csr(void){
    const char* f_sc  = "test_dd_\xc3\xa9_sc.otg";
    const char* f_soa = "test_dd_\xc3\xa9_soa.otg";
    const char* f_aos = "test_dd_\xc3\xa9_aos.otg";
    dgio_info_t info;
    dotinum_t s = make_doti_sample(4, 3, 2.2, 0.3), sr = doti_init();
    arrdo_t ao = arrdo_zeros(2, 2, 3), ao2 = arrdo_init(), aor = arrdo_init();
    oarrd_t soa = oarrd_init(), soar = oarrd_init();
    oarrdss_t soas = oarrdss_init();
    dotinum_t det_a = doti_init(), det_s = doti_init();

    // AoS.
    {
        uint64_t i, j;
        for (i = 0; i < 2; i++){
            for (j = 0; j < 2; j++){
                dotinum_t v = make_doti_sample(3 + (bases_t)i, 3, (i == j) ? 4.0 + (double)i : 0.5, 0.1);
                CHECK(arrdo_set_item(&v, i, j, &ao) == OTI_OK, "arrdo_set_item");
                doti_free(&v);
            }
        }
        CHECK(arrdo_to_oarrd(&ao, &soa) == OTI_OK && oarrdss_kind(&soa) == OTI_META_DIAG_DENSE, "arrdo_to_oarrd");
        CHECK(arrdo_from_oarrd(&soa, &ao2) == OTI_OK, "arrdo_from_oarrd");
        CHECK(arrdo_det_to(&ao, &det_a) == OTI_OK && oarrd_det_to(&soa, &det_s) == OTI_OK, "arrdo_det");
        CHECK(doti_is_equal(&det_a, &det_s, 1e-12), "arrdo det == oarrd det");
        CHECK(arrdo_matmul_OO_to(&ao, &ao, &ao2) == OTI_OK, "arrdo_matmul");
        CHECK(arrdo_inv_to(&ao, &ao2) == OTI_OK, "arrdo_inv");
    }

    // 'OTG' DGIO_SUB_DENSE I/O with UTF-8 filenames (0 label bytes).
    CHECK(doti_save(f_sc, &s) == DGIO_OK, "doti_save");
    CHECK(dgio_peek(f_sc, &info) == DGIO_OK && info.subtype == DGIO_SUB_DENSE && info.type == DGIO_TYPE_SCALAR,
          "dgio_peek scalar DGIO_SUB_DENSE");
    CHECK(info.payload == (uint64_t)(1u + 4u * 3u) * sizeof(double), "scalar 0 label bytes");
    CHECK(doti_read(f_sc, &sr) == DGIO_OK && doti_is_equal(&s, &sr, 0.0), "doti_read roundtrip");

    CHECK(oarrd_save(f_soa, &soa) == DGIO_OK, "oarrd_save");
    CHECK(dgio_peek(f_soa, &info) == DGIO_OK && info.subtype == DGIO_SUB_DENSE && info.type == DGIO_TYPE_SOA,
          "dgio_peek soa DGIO_SUB_DENSE");
    CHECK(oarrd_read(f_soa, &soar) == DGIO_OK && oarrdss_kind(&soar) == OTI_META_DIAG_DENSE,
          "oarrd_read roundtrip");
    CHECK(oarrd_to_oarrdss_to(&soa, &soas) == OTI_OK && max_diff_oarrd_dss(&soar, &soas) < 1e-15,
          "oarrd_read values");

    CHECK(arrdo_save(f_aos, &ao) == DGIO_OK, "arrdo_save");
    CHECK(dgio_peek(f_aos, &info) == DGIO_OK && info.type == DGIO_TYPE_AOS, "dgio_peek aos");
    CHECK(arrdo_read(f_aos, &aor) == DGIO_OK, "arrdo_read roundtrip");
    CHECK(doti_is_equal(arrdo_get_item_ptr(0, 0, &ao), arrdo_get_item_ptr(0, 0, &aor), 0.0), "arrdo_read elem");

    oti_remove(f_sc);
    oti_remove(f_soa);
    oti_remove(f_aos);

    // Gauss (feoarrd_t).
    {
        feoarrd_t J = feoarrd_zeros(3, 2, 2, 4, 2);
        feoarrd_t invJ = feoarrdss_init(), detJ = feoarrdss_init(), w = feoarrd_zeros(0, 1, 1, 4, 2);
        oarrd_t integ = oarrd_init();
        uint64_t ip;
        CHECK(oarrdss_kind(&J.arr) == OTI_META_DIAG_DENSE && oarrdss_bases(&J.arr) == NULL, "feoarrd meta");
        for (ip = 0; ip < 4; ip++){
            dotinum_t d00 = make_doti_sample(3, 2, 2.0 + 0.1 * (double)ip, 0.05);
            dotinum_t d11 = make_doti_sample(3, 2, 3.0 + 0.2 * (double)ip, 0.04);
            dotinum_t d01 = make_doti_sample(2, 2, 0.2, 0.02);
            feoarrd_set_ijk_o(&d00, 0, 0, ip, &J);
            feoarrd_set_ijk_o(&d11, 1, 1, ip, &J);
            feoarrd_set_ijk_o(&d01, 0, 1, ip, &J);
            feoarrdss_set_ijk_r(0.25, 0, 0, ip, &w);
            doti_free(&d00); doti_free(&d11); doti_free(&d01);
        }
        CHECK(feoarrd_grow(4, 3, &J) == OTI_OK && oarrdss_kind(&J.arr) == OTI_META_DIAG_DENSE, "feoarrd_grow");
        CHECK(feoarrdss_det_to(&J, &detJ) == OTI_OK && oarrdss_kind(&detJ.arr) == OTI_META_DIAG_DENSE, "feoarrd det");
        CHECK(feoarrdss_inv_to(&J, &invJ) == OTI_OK && oarrdss_kind(&invJ.arr) == OTI_META_DIAG_DENSE, "feoarrd inv");
        CHECK(feoarrdss_integrate_to(&detJ, &w, &integ) == OTI_OK && oarrdss_kind(&integ) == OTI_META_DIAG_DENSE,
              "feoarrd integrate");
        CHECK(oarrdss_data(&integ)[0] > 5.0, "feoarrd integrate positive");
        feoarrdss_free(&J); feoarrdss_free(&invJ); feoarrdss_free(&detJ); feoarrdss_free(&w);
        oarrdss_free(&integ);
    }

    // Sparse LIL/CSR (lild_t / csrd_t).
    {
        const uint64_t n = 4;
        lild_t lil = lild_init(n, n);
        oarrd_t val = oarrd_init(), rhs = oarrd_zeros(3, n, 1, 2), mv = oarrd_init(), u = oarrd_init();
        int64_t indices[16], indptr[5];
        csrd_t K;
        uint64_t i;
        ord_t p;

        for (i = 0; i < n; i++){
            dotinum_t diag = make_doti_sample(3, 2, 4.0 + (double)i, 0.1);
            CHECK(lild_set(&lil, i, i, &diag) == OTI_OK, "lild_set diag");
            doti_free(&diag);
            if (i + 1 < n){
                dotinum_t off = make_doti_sample(2, 2, -0.5, 0.03);
                CHECK(lild_add(&lil, i, i + 1, &off) == OTI_OK, "lild_add upper");
                CHECK(lild_add(&lil, i + 1, i, &off) == OTI_OK, "lild_add lower");
                doti_free(&off);
            }
            {
                dotinum_t bi = make_doti_sample(3, 2, 1.0 + (double)i, 0.05);
                oarrd_set_item(&bi, i, 0, &rhs);
                doti_free(&bi);
            }
        }
        CHECK(lild_to_csr(&lil, &val, indices, indptr) == OTI_OK, "lild_to_csr");
        CHECK(oarrdss_kind(&val) == OTI_META_DIAG_DENSE && oarrdss_bases(&val) == NULL, "csr val dense meta");
        K.p_val = &val; K.p_indices = indices; K.p_indptr = indptr; K.nrows = n; K.ncols = n;
        CHECK(csrdss_check(&K) == CSRDSS_OK, "csrdss_check");
        {
            oarrd_t Kd = oarrd_init(), u_ref = oarrd_init();
            oarrdss_t rhss = oarrdss_init();
            CHECK(csrdss_to_dense(&K, &Kd) == CSRDSS_OK, "csrdss_to_dense");
            CHECK(oarrdss_solve_to(&Kd, &rhs, &u_ref) == OTI_OK, "dense solve for csr ref");
            CHECK(csrdss_matmul_to(&K, &u_ref, &mv) == CSRDSS_OK, "csrdss_matmul_to");
            oarrd_to_oarrdss_to(&rhs, &rhss);
            CHECK(max_diff_oarrd_dss(&mv, &rhss) < 1e-12, "CSR matmul residual");
            CHECK(csrdss_solve_init(&K, &rhs, &u) == CSRDSS_OK, "csrdss_solve_init");
            for (p = 1; p <= 2; p++){
                CHECK(csrdss_solve_rhs(&K, &u, p) == CSRDSS_OK, "csrdss_solve_rhs");
            }
            oarrdss_free(&Kd); oarrdss_free(&u_ref); oarrdss_free(&rhss);
        }

        lild_free(&lil);
        oarrdss_free(&val); oarrdss_free(&rhs); oarrdss_free(&mv); oarrdss_free(&u);
    }

    doti_free(&s); doti_free(&sr); doti_free(&det_a); doti_free(&det_s);
    arrdo_free(&ao); arrdo_free(&ao2); arrdo_free(&aor);
    oarrdss_free(&soa); oarrdss_free(&soar); oarrdss_free(&soas);
}

int main(void){
    test_scalar_lifecycle_and_access();
    test_scalar_algebra_and_functions();
    test_scalar_conversions_and_rom_eval();
    test_soa_linalg_and_conversions();
    test_aos_io_gauss_csr();

    if (g_failures == 0){
        printf("test_diagonal_dense: PASS\n");
        return 0;
    }
    fprintf(stderr, "test_diagonal_dense: %d failure(s)\n", g_failures);
    return 1;
}
