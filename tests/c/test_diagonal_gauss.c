/* Tests for diagonal Gauss-point arrays (feoarrdss_t, include/oti/diagonal/gauss/gauss.h). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <oti/oti.h>
#include <oti/diagonal.h>

static int n_failed = 0;
static uint64_t g_rng = 0xD1A69A0551234567ULL;

static const bases_t SET_A[2] = {1, 2};
static const bases_t SET_B[4] = {1, 2, 3, 4};
static const bases_t SET_C[2] = {1, 3};
static const bases_t SET_D[2] = {2, 4};

static void check(int cond, const char* name){
    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }
}

static coeff_t rng_range(double lo, double hi){
    g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    double u = (double)(g_rng >> 11) / 9007199254740992.0;
    return lo + (hi - lo) * u;
}

static int approx(coeff_t a, coeff_t b, double tol){
    double s = fmax(1.0, fmax(fabs(a), fabs(b)));
    return fabs(a - b) <= tol * s;
}

static int soa_approx(const oarrdss_t* a, const oarrdss_t* b, double tol){
    uint64_t nr = oarrdss_nrows(a), nc = oarrdss_ncols(a), i, j;
    dssotinum_t ea = dssoti_init(), eb = dssoti_init();
    int ok = (oarrdss_nrows(b) == nr && oarrdss_ncols(b) == nc);
    for (i = 0; i < nr && ok; i++){
        for (j = 0; j < nc && ok; j++){
            bases_t u;
            ord_t p, maxo;
            oarrdss_get_item_to(i, j, a, &ea);
            oarrdss_get_item_to(i, j, b, &eb);
            if (!approx(ea.re, eb.re, tol)){ ok = 0; break; }
            maxo = (ea.trc_order > eb.trc_order) ? ea.trc_order : eb.trc_order;
            for (p = 1; p <= maxo && ok; p++){
                for (u = 0; u < ea.nbases && ok; u++){
                    bases_t lbl = ea.p_bases[u];
                    if (!approx(dssoti_get_item_base(lbl, p, &ea),
                                dssoti_get_item_base(lbl, p, &eb), tol)){
                        ok = 0;
                    }
                }
                for (u = 0; u < eb.nbases && ok; u++){
                    bases_t lbl = eb.p_bases[u];
                    if (!approx(dssoti_get_item_base(lbl, p, &ea),
                                dssoti_get_item_base(lbl, p, &eb), tol)){
                        ok = 0;
                    }
                }
            }
        }
    }
    dssoti_free(&ea);
    dssoti_free(&eb);
    return ok;
}

static oarrdss_t make_oarr(const bases_t* bases, bases_t k, uint64_t nr, uint64_t nc, ord_t trc,
                           double diag_shift){
    oarrdss_t a = oarrdss_zeros(bases, k, nr, nc, trc);
    uint64_t sz = oarrdss_size(&a), r, c;
    bases_t u;
    ord_t p;
    coeff_t* d = oarrdss_data(&a);
    for (c = 0; c < nc; c++){
        for (r = 0; r < nr; r++){
            d[r + c * nr] = (r == c ? diag_shift : 0.0) + rng_range(-0.6, 0.6);
        }
    }
    for (p = 1; p <= trc; p++){
        for (u = 0; u < k; u++){
            coeff_t* bp = d + oarrdss_block_index(k, p, u) * sz;
            uint64_t i;
            for (i = 0; i < sz; i++){
                bp[i] = rng_range(-0.15, 0.15);
            }
        }
    }
    oarrdss_set_act_order(&a, (k > 0) ? trc : 0);
    return a;
}

static feoarrdss_t make_fe(const bases_t* bases, bases_t k, uint64_t nr, uint64_t nc,
                           uint64_t nip, ord_t trc, double diag_shift){
    feoarrdss_t fe = feoarrdss_zeros(bases, k, nr, nc, nip, trc);
    uint64_t ip;
    for (ip = 0; ip < nip; ip++){
        oarrdss_t pt = make_oarr(bases, k, nr, nc, trc, diag_shift + (double)ip * 0.1);
        feoarrdss_set_ip(&pt, ip, &fe);
        oarrdss_free(&pt);
    }
    return fe;
}

static int compare_fe_vs_ss(const feoarrdss_t* dg, const feoarrss_t* ss, double tol){
    oarrdss_t proj = oarrdss_init(), ip_dg = oarrdss_init(), ip_ss = oarrdss_init();
    uint64_t ip, nip = feoarrdss_nip(dg);
    int ok = (nip == feoarrss_nip(ss) && feoarrdss_nrows(dg) == feoarrss_nrows(ss)
              && feoarrdss_ncols(dg) == feoarrss_ncols(ss));
    for (ip = 0; ip < nip && ok; ip++){
        oarrss_t spt = oarrss_init();
        feoarrdss_get_ip_to(ip, dg, &ip_dg);
        feoarrss_get_ip_to(ip, ss, &spt);
        oarrdss_from_oarrss_to(&spt, &proj);
        ok = soa_approx(&ip_dg, &proj, tol);
        oarrss_free(&spt);
    }
    oarrdss_free(&proj);
    oarrdss_free(&ip_dg);
    oarrdss_free(&ip_ss);
    return ok;
}

static void test_access_and_guards(void){
    feoarrdss_t fe = make_fe(SET_A, 2, 3, 4, 3, 3, 2.0);
    feoarrdss_t sl = feoarrdss_init(), bc = feoarrdss_init(), bc_out = feoarrdss_init();
    oarrdss_t ip0 = oarrdss_init(), base = make_oarr(SET_A, 2, 2, 3, 2, 1.0);
    oarrdss_t base_c = oarrdss_init();
    dssotinum_t sc = dssoti_e_base(3, 1, 3);
    feoarrdss_t view = feoarrdss_init();

    check(feoarrdss_nrows(&fe) == 3 && feoarrdss_ncols(&fe) == 4 && feoarrdss_nip(&fe) == 3,
          "gauss_shape_accessors");
    check(feoarrdss_get_slice_to(&fe, 2, 2, -1, 3, 2, -2, &sl) == OTI_OK
          && feoarrdss_nrows(&sl) == 2 && feoarrdss_ncols(&sl) == 2, "gauss_get_slice_neg_step");
    check(feoarrdss_set_slice(&sl, 0, 2, 1, 0, 2, 1, &fe) == OTI_OK, "gauss_set_slice");
    check(feoarrdss_set_ijk_o(&sc, 1, 2, 1, &fe) == OTI_OK, "gauss_set_ijk_o");
    check(feoarrdss_set_ijk_r(4.5, 0, 0, 2, &fe) == OTI_OK, "gauss_set_ijk_r");
    check(feoarrdss_get_ip_to(2, &fe, &ip0) == OTI_OK && oarrdss_data(&ip0)[0] == 4.5,
          "gauss_get_ip_sees_set_ijk_r");

    // 1x1 slice broadcast & bcast_to
    check(feoarrdss_get_slice_to(&fe, 0, 1, 1, 0, 1, 1, &bc) == OTI_OK
          && feoarrdss_bcast_to(&bc, 2, 3, &bc_out) == OTI_OK
          && feoarrdss_nrows(&bc_out) == 2 && feoarrdss_ncols(&bc_out) == 3, "gauss_bcast_to");
    check(feoarrdss_set_slice(&bc, 1, 2, 1, 1, 2, 1, &fe) == OTI_OK, "gauss_set_slice_bcast");

    // from_oarrdss_to with C-order input
    oarrdss_reshape_copy_to(&base, 2, (int64_t[]){2, 3}, ND_LAYOUT_C, &base_c);
    check(feoarrdss_from_oarrdss_to(&base_c, 4, &bc_out) == OTI_OK
          && feoarrdss_get_ip_to(3, &bc_out, &ip0) == OTI_OK
          && soa_approx(&ip0, &base, 1e-15), "gauss_from_oarrdss_c_order");

    // set_shape & guards
    check(feoarrdss_set_shape(2, 6, 3, &fe) == OTI_OK && feoarrdss_nrows(&fe) == 2,
          "gauss_set_shape");
    check(feoarrdss_set_shape(2, 5, 3, &fe) == OTI_ERR_SIZE, "gauss_set_shape_bad");
    {
        nd_index_t vidx[3];
        int k_i;
        for (k_i = 0; k_i < 3; k_i++){
            vidx[k_i].kind = ND_IDX_SLICE; vidx[k_i].has = 0;
            vidx[k_i].start = 0; vidx[k_i].stop = 0; vidx[k_i].step = 1; vidx[k_i].arr = NULL;
        }
        check(oarrdss_view_index(&fe.arr, 3, vidx, &view.arr) == OTI_OK, "gauss_view_create");
    }
    check(feoarrdss_set_shape(3, 4, 3, &fe) == OTI_ERR_BUSY, "gauss_set_shape_busy");
    oarrdss_free(&view.arr);
    fe.arr.blocks.flags &= ~ND_WRITEABLE;
    check(feoarrdss_grow(SET_B, 4, 4, &fe) == OTI_ERR_READONLY, "gauss_grow_readonly");
    check(feoarrdss_set_ip(&ip0, 0, &fe) == OTI_ERR_READONLY, "gauss_set_ip_readonly");
    fe.arr.blocks.flags |= ND_WRITEABLE;

    dssoti_free(&sc);
    oarrdss_free(&ip0); oarrdss_free(&base); oarrdss_free(&base_c);
    feoarrdss_free(&fe); feoarrdss_free(&sl); feoarrdss_free(&bc); feoarrdss_free(&bc_out);
}

static void test_products_and_ss_oracle(void){
    static const uint64_t NIPS[3] = {1, 3, 8};
    static const struct { const bases_t* ba; bases_t ka; const bases_t* bb; bases_t kb; const char* tag; } SC[3] = {
        {SET_A, 2, SET_A, 2, "same"},
        {SET_A, 2, SET_B, 4, "leading"},
        {SET_C, 2, SET_D, 2, "interleaved"},
    };
    dhelpl_t dhl;
    int si, ni;

    dhelp_load("", &dhl);
    for (si = 0; si < 3; si++){
        for (ni = 0; ni < 3; ni++){
            uint64_t nip = NIPS[ni], ip;
            feoarrdss_t A = make_fe(SC[si].ba, SC[si].ka, 3, 2, nip, 3, 1.0);
            feoarrdss_t B = make_fe(SC[si].bb, SC[si].kb, 2, 4, nip, 3, 1.0);
            feoarrdss_t C = feoarrdss_init(), At = feoarrdss_init();
            feoarrdss_t W = make_fe(SC[si].bb, SC[si].kb, 1, 1, nip, 3, 0.5);
            oarrdss_t BO = make_oarr(SC[si].bb, SC[si].kb, 2, 4, 3, 1.0);
            oarrdss_t AO = make_oarr(SC[si].ba, SC[si].ka, 4, 3, 3, 1.0);
            oarrdss_t I = oarrdss_init(), Iref = oarrdss_zeros(NULL, 0, 3, 2, 0);
            oarrdss_t ptA = oarrdss_init(), ptB = oarrdss_init(), ptW = oarrdss_init();
            oarrdss_t ptC = oarrdss_init(), prod = oarrdss_init();
            feoarrss_t sA = feoarrss_init(), sB = feoarrss_init(), sC = feoarrss_init();
            char msg[128];

            // Convert pure diagonal feoarrdss -> feoarrss oracle
            feoarrss_zeros_to(SC[si].ba, SC[si].ka, 3, 2, nip, 3, &sA);
            feoarrss_zeros_to(SC[si].bb, SC[si].kb, 2, 4, nip, 3, &sB);
            for (ip = 0; ip < nip; ip++){
                oarrss_t sa_p = oarrss_init(), sb_p = oarrss_init();
                feoarrdss_get_ip_to(ip, &A, &ptA);
                feoarrdss_get_ip_to(ip, &B, &ptB);
                oarrdss_to_oarrss_to(&ptA, &sa_p);
                oarrdss_to_oarrss_to(&ptB, &sb_p);
                feoarrss_set_ip(&sa_p, ip, &sA);
                feoarrss_set_ip(&sb_p, ip, &sB);
                oarrss_free(&sa_p); oarrss_free(&sb_p);
            }

            snprintf(msg, sizeof(msg), "gauss_matmul_FF_vs_ss_%s_nip%llu", SC[si].tag, (unsigned long long)nip);
            check(feoarrdss_matmul_FF_to(&A, &B, &C) == OTI_OK
                  && feoarrss_matmul_FF_to(&sA, &sB, &sC, dhl) == OTI_OK
                  && compare_fe_vs_ss(&C, &sC, 1e-12), msg);

            snprintf(msg, sizeof(msg), "gauss_matmul_FO_%s_nip%llu", SC[si].tag, (unsigned long long)nip);
            check(feoarrdss_matmul_FO_to(&A, &BO, &C) == OTI_OK, msg);
            for (ip = 0; ip < nip; ip++){
                feoarrdss_get_ip_to(ip, &A, &ptA);
                feoarrdss_get_ip_to(ip, &C, &ptC);
                oarrdss_matmul_OO_to(&ptA, &BO, &prod);
                if (!soa_approx(&ptC, &prod, 1e-12)){ check(0, msg); break; }
            }

            snprintf(msg, sizeof(msg), "gauss_matmul_OF_%s_nip%llu", SC[si].tag, (unsigned long long)nip);
            check(feoarrdss_matmul_OF_to(&AO, &A, &C) == OTI_OK, msg);
            for (ip = 0; ip < nip; ip++){
                feoarrdss_get_ip_to(ip, &A, &ptA);
                feoarrdss_get_ip_to(ip, &C, &ptC);
                oarrdss_matmul_OO_to(&AO, &ptA, &prod);
                if (!soa_approx(&ptC, &prod, 1e-12)){ check(0, msg); break; }
            }

            // dot_product_FF / dot_product_FO
            feoarrdss_transpose_to(&A, &At);
            check(feoarrdss_dot_product_FF_to(&A, &A, &C) == OTI_OK
                  && feoarrdss_nrows(&C) == 1 && feoarrdss_ncols(&C) == 1, "gauss_dot_FF");
            check(feoarrdss_dot_product_FO_to(&A, &BO, &C) == OTI_ERR_SIZE, "gauss_dot_FO_bad_size");
            check(feoarrdss_dot_product_FO_to(&At, &AO, &C) == OTI_ERR_SIZE, "gauss_dot_FO_bad_size2");

            // integrate_to
            check(feoarrdss_integrate_to(&A, &W, &I) == OTI_OK, "gauss_integrate");
            {
                dssotinum_t wval = dssoti_init();
                oarrdss_t acc = oarrdss_zeros(NULL, 0, 3, 2, 0), term = oarrdss_init();
                for (ip = 0; ip < nip; ip++){
                    feoarrdss_get_ip_to(ip, &A, &ptA);
                    feoarrdss_get_ip_to(ip, &W, &ptW);
                    oarrdss_get_item_to(0, 0, &ptW, &wval);
                    oarrdss_mul_oO_to(&wval, &ptA, &term);
                    oarrdss_sum_OO_to(&acc, &term, &acc);
                }
                check(soa_approx(&I, &acc, 1e-12), "gauss_integrate_exact");
                dssoti_free(&wval);
                oarrdss_free(&acc);
                oarrdss_free(&term);
            }

            oarrdss_free(&BO); oarrdss_free(&AO); oarrdss_free(&I); oarrdss_free(&Iref);
            oarrdss_free(&ptA); oarrdss_free(&ptB); oarrdss_free(&ptW);
            oarrdss_free(&ptC); oarrdss_free(&prod);
            feoarrss_free(&sA); feoarrss_free(&sB); feoarrss_free(&sC);
            feoarrdss_free(&A); feoarrdss_free(&B); feoarrdss_free(&C);
            feoarrdss_free(&At); feoarrdss_free(&W);
        }
    }
    dhelp_free(&dhl);
}

static void test_det_inv_solve(void){
    uint64_t ns[6] = {0, 1, 2, 3, 4, 5}, ni, nip = 3, ip;
    for (ni = 0; ni < 6; ni++){
        uint64_t n = ns[ni];
        feoarrdss_t K = make_fe(SET_A, 2, n, n, nip, 3, 6.0);
        feoarrdss_t b = make_fe(SET_C, 2, n, 2, nip, 3, 1.0);
        feoarrdss_t d_err = feoarrdss_init(), d_ex = feoarrdss_init();
        feoarrdss_t inv = feoarrdss_init(), x = feoarrdss_init();
        oarrdss_t pK = oarrdss_init(), pb = oarrdss_init(), px = oarrdss_init(), pi = oarrdss_init();
        dssotinum_t pd1 = dssoti_init(), pd2 = dssoti_init(), fe_d = dssoti_init();
        char msg[128];

        snprintf(msg, sizeof(msg), "gauss_det_n%llu", (unsigned long long)n);
        check(feoarrdss_det_to(&K, &d_err) == OTI_OK
              && feoarrdss_det_ex_to(&K, OARR_DET_EXACT, &d_ex) == OTI_OK, msg);
        if (n > 0){
            check(feoarrdss_inv_to(&K, &inv) == OTI_OK
                  && feoarrdss_solve_to(&K, &b, &x) == OTI_OK, msg);
            for (ip = 0; ip < nip; ip++){
                oarrdss_t r_d = oarrdss_init(), r_i = oarrdss_init(), r_x = oarrdss_init();
                feoarrdss_get_ip_to(ip, &K, &pK);
                feoarrdss_get_ip_to(ip, &b, &pb);
                feoarrdss_get_ip_to(ip, &d_err, &r_d);
                feoarrdss_get_ip_to(ip, &inv, &r_i);
                feoarrdss_get_ip_to(ip, &x, &r_x);
                oarrdss_det_ex_to(&pK, OARR_DET_ERROR, &pd1);
                oarrdss_det_ex_to(&pK, OARR_DET_EXACT, &pd2);
                oarrdss_get_item_to(0, 0, &r_d, &fe_d);
                check(approx(fe_d.re, pd1.re, 1e-11) && approx(pd1.re, pd2.re, 1e-11), msg);
                oarrdss_inv_to(&pK, &pi);
                oarrdss_solve_to(&pK, &pb, &px);
                check(soa_approx(&r_i, &pi, 1e-11) && soa_approx(&r_x, &px, 1e-11), msg);
                oarrdss_free(&r_d); oarrdss_free(&r_i); oarrdss_free(&r_x);
            }
        } else {
            check(feoarrdss_det_to(&K, &d_err) == OTI_OK
                  && oarrdss_data(&d_err.arr)[0] == 1.0, "gauss_det_n0_is_1");
            check(feoarrdss_inv_to(&K, &inv) == OTI_OK
                  && feoarrdss_nrows(&inv) == 0 && feoarrdss_ncols(&inv) == 0, "gauss_inv_n0");
        }

        dssoti_free(&pd1); dssoti_free(&pd2); dssoti_free(&fe_d);
        oarrdss_free(&pK); oarrdss_free(&pb); oarrdss_free(&px); oarrdss_free(&pi);
        feoarrdss_free(&K); feoarrdss_free(&b);
        feoarrdss_free(&d_err); feoarrdss_free(&d_ex);
        feoarrdss_free(&inv); feoarrdss_free(&x);
    }

    // Singular matrix check (n = 2 and n = 4)
    {
        feoarrdss_t S2 = feoarrdss_zeros(SET_A, 2, 2, 2, 2, 2);
        feoarrdss_t out = feoarrdss_init();
        feoarrdss_set_ijk_r(1.0, 0, 0, 0, &S2);
        feoarrdss_set_ijk_r(1.0, 0, 1, 0, &S2);
        feoarrdss_set_ijk_r(2.0, 1, 0, 0, &S2);
        feoarrdss_set_ijk_r(2.0, 1, 1, 0, &S2);
        check(feoarrdss_det_ex_to(&S2, OARR_DET_ERROR, &out) > 0, "gauss_det_singular_error");
        check(feoarrdss_det_ex_to(&S2, OARR_DET_EXACT, &out) == OTI_OK, "gauss_det_singular_exact_ok");
        check(feoarrdss_inv_to(&S2, &out) > 0, "gauss_inv_singular_error");
        feoarrdss_free(&S2); feoarrdss_free(&out);
    }
}

int main(void){
    test_access_and_guards();
    test_products_and_ss_oracle();
    test_det_inv_solve();
    printf("test_diagonal_gauss: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;
}
