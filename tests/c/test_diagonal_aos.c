/* Tests for diagonal semi-sparse AoS arrays (arrdss_t, include/oti/diagonal/array/array.h). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <oti/oti.h>
#include <oti/diagonal.h>

static int n_failed = 0;
static uint64_t g_rng = 0xD1A6A05123456789ULL;

static void check(int cond, const char* name){
    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }
}

static coeff_t rng_val(double lo, double hi){
    g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    double u = (double)(g_rng >> 11) / 9007199254740992.0;
    return lo + (hi - lo) * u;
}

static dssotinum_t make_scalar(const bases_t* bases, bases_t k, ord_t trc, double re){
    dssotinum_t x = dssoti_create_empty(bases, k, trc);
    ord_t p;
    bases_t u;
    x.re = re;
    for (p = 1; p <= trc; p++){
        for (u = 0; u < k; u++){
            x.p_im[dssoti_im_index(k, p, u)] = rng_val(-0.2, 0.2);
        }
    }
    x.act_order = (k > 0) ? trc : 0;
    return x;
}

static int scalar_approx(const dssotinum_t* a, const dssotinum_t* b, double tol){
    bases_t maxb = 0, i;
    ord_t maxo = (a->trc_order > b->trc_order) ? a->trc_order : b->trc_order, p;
    double scale = fmax(1.0, fmax(fabs(a->re), fabs(b->re)));
    if (fabs(a->re - b->re) > tol * scale){
        return 0;
    }
    for (i = 0; i < a->nbases; i++){
        bases_t lbl = a->p_bases ? a->p_bases[i] : (bases_t)(i + 1u);
        if (lbl > maxb){ maxb = lbl; }
    }
    for (i = 0; i < b->nbases; i++){
        bases_t lbl = b->p_bases ? b->p_bases[i] : (bases_t)(i + 1u);
        if (lbl > maxb){ maxb = lbl; }
    }
    for (p = 1; p <= maxo; p++){
        for (i = 0; i < a->nbases; i++){
            bases_t lbl = a->p_bases ? a->p_bases[i] : (bases_t)(i + 1u);
            coeff_t va = dssoti_get_item_base(lbl, p, a);
            coeff_t vb = dssoti_get_item_base(lbl, p, b);
            scale = fmax(1.0, fmax(fabs(va), fabs(vb)));
            if (fabs(va - vb) > tol * scale){
                return 0;
            }
        }
        for (i = 0; i < b->nbases; i++){
            bases_t lbl = b->p_bases ? b->p_bases[i] : (bases_t)(i + 1u);
            coeff_t va = dssoti_get_item_base(lbl, p, a);
            coeff_t vb = dssoti_get_item_base(lbl, p, b);
            scale = fmax(1.0, fmax(fabs(va), fabs(vb)));
            if (fabs(va - vb) > tol * scale){
                return 0;
            }
        }
    }
    (void)maxb;
    return 1;
}

static int aos_vs_soa(const arrdss_t* a, const oarrdss_t* s, double tol){
    uint64_t nr = arrdss_nrows(a), nc = arrdss_ncols(a), i, j;
    dssotinum_t tmp = dssoti_init();
    int ok = 1;

    if (oarrdss_nrows(s) != nr || oarrdss_ncols(s) != nc){
        return 0;
    }
    for (i = 0; i < nr && ok; i++){
        for (j = 0; j < nc && ok; j++){
            if (oarrdss_get_item_to(i, j, s, &tmp) != OTI_OK){
                ok = 0;
                break;
            }
            if (!scalar_approx(arrdss_get_item_ptr(i, j, a), &tmp, tol)){
                ok = 0;
            }
        }
    }
    dssoti_free(&tmp);
    return ok;
}

static void test_lifecycle_and_guards(void){
    static const bases_t B1[2] = {1, 3};
    arrdss_t a = arrdss_init(), b = arrdss_init();
    dssotinum_t x = make_scalar(B1, 2, 3, 2.5);
    int64_t sh3[3] = {2, 3, 2}, bad[2] = {5, 5};
    ndarr_t view;
    int st;

    check(arrdss_nrows(&a) == 0 && arrdss_ncols(&a) == 0 && arrdss_size(&a) == 0, "aos_init_empty");
    check(arrdss_zeros_to(2, 3, 2, &a) == OTI_OK, "aos_zeros_to_2x3");
    check(arrdss_nrows(&a) == 2 && arrdss_ncols(&a) == 3 && arrdss_size(&a) == 6, "aos_shape_2x3");
    check(arrdss_set_item(&x, 1, 2, &a) == OTI_OK, "aos_set_item");
    check(arrdss_set_item_r(7.0, 0, 1, &a) == OTI_OK, "aos_set_item_r");
    check(arrdss_get_item_ptr(2, 0, &a) == NULL, "aos_get_item_ptr_oob");
    check(arrdss_set_item_r(1.0, 0, 3, &a) == OTI_ERR_INDEX, "aos_set_item_oob");
    check(scalar_approx(arrdss_get_item_ptr(1, 2, &a), &x, 0.0), "aos_get_item_roundtrip");
    check(arrdss_get_item_ptr(0, 1, &a)->re == 7.0, "aos_get_item_r");

    // Resize grow & shrink
    check(arrdss_resize(3, 3, 2, &a) == OTI_OK && arrdss_size(&a) == 9, "aos_resize_grow");
    check(arrdss_get_item_ptr(1, 2, &a)->re == 2.5, "aos_resize_grow_keeps_prefix");
    check(arrdss_resize(2, 3, 2, &a) == OTI_OK && arrdss_size(&a) == 6, "aos_resize_shrink");
    check(arrdss_get_item_ptr(1, 2, &a)->re == 2.5, "aos_resize_shrink_keeps_prefix");

    // Copy & reshape
    check(arrdss_copy_to(&a, &b) == OTI_OK, "aos_copy_to");
    check(scalar_approx(arrdss_get_item_ptr(1, 2, &b), &x, 0.0), "aos_copy_matches");
    check(arrdss_reshape(2, bad, &b) == OTI_ERR_SIZE, "aos_reshape_bad_size");
    check(arrdss_zeros_nd_to(3, sh3, 2, &b) == OTI_OK && arrdss_ndim(&b) == 3
          && arrdss_size(&b) == 12, "aos_zeros_nd_3d");

    // Readonly guard
    a.elems.flags &= ~ND_WRITEABLE;
    check(arrdss_set_item_r(1.0, 0, 0, &a) == OTI_ERR_READONLY, "aos_readonly_set");
    check(arrdss_resize(4, 4, 2, &a) == OTI_ERR_READONLY, "aos_readonly_resize");
    a.elems.flags |= ND_WRITEABLE;

    // Shared view BUSY guard
    nd_init_empty(&view);
    st = nd_view_retain(&a.elems, &view);
    check(st == OTI_OK, "aos_shared_view_retain");
    check(arrdss_resize(4, 4, 2, &a) == OTI_ERR_BUSY, "aos_busy_resize");
    check(arrdss_reshape(1, (int64_t[]){6}, &a) == OTI_ERR_BUSY, "aos_busy_reshape");
    nd_release(&view);
    check(arrdss_reshape(1, (int64_t[]){6}, &a) == OTI_OK, "aos_reshape_after_release");

    dssoti_free(&x);
    arrdss_free(&a);
    arrdss_free(&b);
}

static void test_conversions(void){
    static const bases_t S1[2] = {1, 4};
    static const bases_t S2[3] = {2, 4, 6};
    dhelpl_t dhl;
    arrdss_t a = arrdss_zeros(2, 3, 3), b = arrdss_init(), c = arrdss_init();
    oarrdss_t s = oarrdss_init();
    arrso_t sp;
    uint64_t i, j;
    int64_t sh3[3] = {2, 2, 3};

    dhelp_load("", &dhl);
    for (i = 0; i < 2; i++){
        for (j = 0; j < 3; j++){
            dssotinum_t v = ((i + j) % 2 == 0)
                            ? make_scalar(S1, 2, 3, rng_val(1.0, 2.0))
                            : make_scalar(S2, 3, 2, rng_val(1.0, 2.0));
            arrdss_set_item(&v, i, j, &a);
            dssoti_free(&v);
        }
    }

    // 2-D arrdss <-> oarrdss
    check(arrdss_to_oarrdss(&a, &s) == OTI_OK, "aos_to_soa_2d");
    check(oarrdss_nbases(&s) == 4 && oarrdss_trc_order(&s) == 3, "aos_to_soa_union_meta");
    check(aos_vs_soa(&a, &s, 0.0), "aos_to_soa_2d_exact");
    check(arrdss_from_oarrdss(&s, &b) == OTI_OK, "soa_to_aos_2d");
    check(aos_vs_soa(&b, &s, 0.0), "soa_to_aos_2d_exact");

    // 3-D arrdss <-> oarrdss
    check(arrdss_zeros_nd_to(3, sh3, 2, &c) == OTI_OK, "aos_3d_init");
    for (i = 0; i < 12; i++){
        dssotinum_t v = make_scalar(S1, 2, 2, rng_val(0.5, 1.5));
        dssoti_copy_to(&v, &arrdss_data(&c)[i]);
        dssoti_free(&v);
    }
    check(arrdss_to_oarrdss(&c, &s) == OTI_OK && oarrdss_ndim(&s) == 3, "aos_to_soa_3d");
    check(arrdss_from_oarrdss(&s, &b) == OTI_OK && arrdss_ndim(&b) == 3, "soa_to_aos_3d");
    for (i = 0; i < 12; i++){
        if (!scalar_approx(&arrdss_data(&c)[i], &arrdss_data(&b)[i], 0.0)){
            check(0, "aos_3d_roundtrip_exact");
            break;
        }
    }
    if (i == 12){ check(1, "aos_3d_roundtrip_exact"); }

    // arrdss <-> arrso
    sp = arrdss_to_arrso(&a, dhl);
    arrdss_free(&b);
    b = arrdss_from_arrso(&sp);
    for (i = 0; i < 2; i++){
        for (j = 0; j < 3; j++){
            if (!scalar_approx(arrdss_get_item_ptr(i, j, &a),
                               arrdss_get_item_ptr(i, j, &b), 1e-14)){
                check(0, "aos_arrso_roundtrip");
                i = 2;
                break;
            }
        }
    }
    if (i == 2){ check(1, "aos_arrso_roundtrip"); }

    arrso_free(&sp);
    oarrdss_free(&s);
    arrdss_free(&a);
    arrdss_free(&b);
    arrdss_free(&c);
    dhelp_free(&dhl);
}

static void test_elementwise_and_parallel(void){
    static const bases_t SA[2] = {1, 3};
    static const bases_t SB[2] = {2, 3};
    uint64_t nr = 16, nc = 8, e; // 128 elements > DGAA_EW_MIN_PAR (64)
    arrdss_t A = arrdss_zeros(nr, nc, 3), B = arrdss_zeros(nr, nc, 3), R = arrdss_init();
    oarrdss_t sA = oarrdss_init(), sB = oarrdss_init(), sR = oarrdss_init();
    dssotinum_t sc = make_scalar(SB, 2, 3, 1.3);

    for (e = 0; e < nr * nc; e++){
        dssotinum_t va = make_scalar(SA, 2, 3, rng_val(1.5, 2.5));
        dssotinum_t vb = make_scalar(SB, 2, 3, rng_val(0.3, 0.8));
        dssoti_copy_to(&va, &arrdss_data(&A)[e]);
        dssoti_copy_to(&vb, &arrdss_data(&B)[e]);
        dssoti_free(&va);
        dssoti_free(&vb);
    }
    check(arrdss_to_oarrdss(&A, &sA) == OTI_OK && arrdss_to_oarrdss(&B, &sB) == OTI_OK, "ew_prep_soa");

    // Binary ops
    check(arrdss_sum_OO_to(&A, &B, &R) == OTI_OK && oarrdss_sum_OO_to(&sA, &sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sum_OO");
    check(arrdss_sub_OO_to(&A, &B, &R) == OTI_OK && oarrdss_sub_OO_to(&sA, &sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sub_OO");
    check(arrdss_mul_OO_to(&A, &B, &R) == OTI_OK && oarrdss_mul_OO_to(&sA, &sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_mul_OO");
    check(arrdss_div_OO_to(&A, &B, &R) == OTI_OK && oarrdss_div_OO_to(&sA, &sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_div_OO");
    check(arrdss_mul_oO_to(&sc, &A, &R) == OTI_OK && oarrdss_mul_oO_to(&sc, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_mul_oO");
    check(arrdss_sum_rO_to(3.0, &A, &R) == OTI_OK && oarrdss_sum_rO_to(3.0, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sum_rO");
    check(arrdss_sub_rO_to(3.0, &A, &R) == OTI_OK && oarrdss_sub_rO_to(3.0, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sub_rO");
    check(arrdss_sub_Or_to(&A, 3.0, &R) == OTI_OK && oarrdss_sub_Or_to(&sA, 3.0, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sub_Or");
    check(arrdss_div_rO_to(2.0, &A, &R) == OTI_OK && oarrdss_div_rO_to(2.0, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_div_rO");
    check(arrdss_div_Oo_to(&A, &sc, &R) == OTI_OK && oarrdss_div_Oo_to(&sA, &sc, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_div_Oo");
    check(arrdss_div_oO_to(&sc, &A, &R) == OTI_OK && oarrdss_div_oO_to(&sc, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_div_oO");
    check(arrdss_div_Or_to(&A, 2.5, &R) == OTI_OK && oarrdss_div_Or_to(&sA, 2.5, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_div_Or");
    check(arrdss_mul_rO_to(2.5, &A, &R) == OTI_OK && oarrdss_mul_rO_to(2.5, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_mul_rO");
    check(arrdss_sub_oO_to(&sc, &A, &R) == OTI_OK && oarrdss_sub_oO_to(&sc, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sub_oO");
    check(arrdss_sub_Oo_to(&A, &sc, &R) == OTI_OK && oarrdss_sub_Oo_to(&sA, &sc, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sub_Oo");
    check(arrdss_sum_oO_to(&sc, &A, &R) == OTI_OK && oarrdss_sum_oO_to(&sc, &sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_sum_oO");

    // Unary functions
    check(arrdss_neg_to(&A, &R) == OTI_OK && oarrdss_neg_to(&sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_neg");
    check(arrdss_abs_to(&A, &R) == OTI_OK && oarrdss_abs_to(&sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-13), "aos_abs");
    check(arrdss_exp_to(&B, &R) == OTI_OK && oarrdss_exp_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_exp");
    check(arrdss_log_to(&A, &R) == OTI_OK && oarrdss_log_to(&sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_log");
    check(arrdss_log10_to(&A, &R) == OTI_OK && oarrdss_log10_to(&sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_log10");
    check(arrdss_logb_to(&A, 2.0, &R) == OTI_OK && oarrdss_logb_to(&sA, 2.0, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_logb");
    check(arrdss_sqrt_to(&A, &R) == OTI_OK && oarrdss_sqrt_to(&sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_sqrt");
    check(arrdss_cbrt_to(&A, &R) == OTI_OK && oarrdss_cbrt_to(&sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_cbrt");
    check(arrdss_sin_to(&B, &R) == OTI_OK && oarrdss_sin_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_sin");
    check(arrdss_cos_to(&B, &R) == OTI_OK && oarrdss_cos_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_cos");
    check(arrdss_tan_to(&B, &R) == OTI_OK && oarrdss_tan_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_tan");
    check(arrdss_asin_to(&B, &R) == OTI_OK && oarrdss_asin_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-11), "aos_asin");
    check(arrdss_acos_to(&B, &R) == OTI_OK && oarrdss_acos_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-11), "aos_acos");
    check(arrdss_atan_to(&B, &R) == OTI_OK && oarrdss_atan_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_atan");
    check(arrdss_sinh_to(&B, &R) == OTI_OK && oarrdss_sinh_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_sinh");
    check(arrdss_cosh_to(&B, &R) == OTI_OK && oarrdss_cosh_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_cosh");
    check(arrdss_tanh_to(&B, &R) == OTI_OK && oarrdss_tanh_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_tanh");
    check(arrdss_asinh_to(&B, &R) == OTI_OK && oarrdss_asinh_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_asinh");
    check(arrdss_acosh_to(&A, &R) == OTI_OK && oarrdss_acosh_to(&sA, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-11), "aos_acosh");
    check(arrdss_atanh_to(&B, &R) == OTI_OK && oarrdss_atanh_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-11), "aos_atanh");
    check(arrdss_erf_to(&B, &R) == OTI_OK && oarrdss_erf_to(&sB, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_erf");
    check(arrdss_pow_to(&A, 2.5, &R) == OTI_OK && oarrdss_pow_to(&sA, 2.5, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-11), "aos_pow");

    // Aliasing (res == A)
    check(arrdss_mul_OO_to(&A, &B, &A) == OTI_OK && oarrdss_mul_OO_to(&sA, &sB, &sA) == OTI_OK
          && aos_vs_soa(&A, &sA, 1e-12), "aos_mul_alias_in_place");

    // Truncation & compaction
    check(arrdss_truncate_base_to(3, 1, &A, &R) == OTI_OK
          && dssoti_get_item_base(3, 1, arrdss_get_item_ptr(0, 0, &R)) == 0.0, "aos_truncate_base");
    check(arrdss_truncate_im_to(1, 2, &A, &R) == OTI_OK, "aos_truncate_im_mixed_noop");
    check(arrdss_get_order_im_to(2, &A, &R) == OTI_OK
          && arrdss_get_item_ptr(0, 0, &R)->re == 0.0, "aos_get_order_im");
    check(arrdss_truncate_order_to(2, &A, &R) == OTI_OK
          && arrdss_get_item_ptr(0, 0, &R)->trc_order == 2, "aos_truncate_order");
    check(arrdss_compact_to(&R, &R) == OTI_OK, "aos_compact_alias");

    dssoti_free(&sc);
    oarrdss_free(&sA); oarrdss_free(&sB); oarrdss_free(&sR);
    arrdss_free(&A); arrdss_free(&B); arrdss_free(&R);
}

static void test_linalg(void){
    static const bases_t SA[2] = {1, 2};
    static const bases_t SB[2] = {2, 4};
    uint64_t n = 4, i, j;
    arrdss_t K = arrdss_zeros(n, n, 3), b = arrdss_zeros(n, 2, 3), R = arrdss_init(), T = arrdss_init();
    oarrdss_t sK = oarrdss_init(), sb = oarrdss_init(), sR = oarrdss_init();
    dssotinum_t d1 = dssoti_init(), d2 = dssoti_init();

    for (i = 0; i < n; i++){
        for (j = 0; j < n; j++){
            double re = (i == j) ? (8.0 + (double)i) : rng_val(-0.5, 0.5);
            dssotinum_t v = make_scalar((i % 2 == 0) ? SA : SB, 2, 3, re);
            arrdss_set_item(&v, i, j, &K);
            dssoti_free(&v);
        }
        for (j = 0; j < 2; j++){
            dssotinum_t v = make_scalar(SB, 2, 3, rng_val(-1.0, 1.0));
            arrdss_set_item(&v, i, j, &b);
            dssoti_free(&v);
        }
    }

    arrdss_to_oarrdss(&K, &sK);
    arrdss_to_oarrdss(&b, &sb);

    // Transpose (including alias)
    check(arrdss_transpose_to(&b, &T) == OTI_OK && arrdss_nrows(&T) == 2 && arrdss_ncols(&T) == n,
          "aos_transpose_shape");
    check(arrdss_transpose_to(&T, &T) == OTI_OK && arrdss_nrows(&T) == n && arrdss_ncols(&T) == 2,
          "aos_transpose_alias");

    // Matmul (including alias)
    check(arrdss_matmul_OO_to(&K, &b, &R) == OTI_OK && oarrdss_matmul_OO_to(&sK, &sb, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-12), "aos_matmul_OO");
    check(arrdss_matmul_OO_to(&K, &b, &b) == OTI_OK && aos_vs_soa(&b, &sR, 1e-12), "aos_matmul_alias");
    arrdss_from_oarrdss(&sb, &b);

    // Solve, inv, det
    check(arrdss_solve_to(&K, &b, &R) == OTI_OK && oarrdss_solve_to(&sK, &sb, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-11), "aos_solve");
    check(arrdss_inv_to(&K, &R) == OTI_OK && oarrdss_inv_to(&sK, &sR) == OTI_OK
          && aos_vs_soa(&R, &sR, 1e-11), "aos_inv");
    check(arrdss_det_to(&K, &d1) == OTI_OK && oarrdss_det_to(&sK, &d2) == OTI_OK
          && scalar_approx(&d1, &d2, 1e-11), "aos_det");

    dssoti_free(&d1); dssoti_free(&d2);
    oarrdss_free(&sK); oarrdss_free(&sb); oarrdss_free(&sR);
    arrdss_free(&K); arrdss_free(&b); arrdss_free(&R); arrdss_free(&T);
}

int main(void){
    test_lifecycle_and_guards();
    test_conversions();
    test_elementwise_and_parallel();
    test_linalg();
    printf("test_diagonal_aos: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;
}
