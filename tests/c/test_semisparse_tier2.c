/* Native C tests for Wave 2 semi-sparse OTI residual-based Tier-2 solvers (2025_IJNME.pdf)
 * and OTI tensor contractions with high / disjoint base labels (e.g. {10,50} and {50,200}). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <oti/core.h>
#include <oti/semisparse.h>

static int n_passed = 0;
static int n_failed = 0;
static dhelpl_t g_dhl;

static void check(int cond, const char* msg){
    if (cond){
        n_passed++;
    } else {
        fprintf(stderr, "FAILED: %s\n", msg);
        n_failed++;
    }
}

static uint64_t g_rng = 987654321ULL;
static double rand_u(void){
    g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    return ((double)(int64_t)(g_rng >> 40) / (double)(1LL << 23)) - 1.0;
}

static double max_abs_ss(const oarrss_t* A){
    ndir_t nimag = 0;
    sshelp_ndir_total_checked(oarrss_nbases(A), oarrss_act_order(A), &nimag);
    uint64_t nb = 1u + (uint64_t)nimag;
    uint64_t sz = oarrss_size(A);
    double m = 0.0;
    const coeff_t* p = oarrss_data(A);
    int64_t bs = A->blocks.strides[0];
    for (uint64_t b = 0; b < nb; b++){
        const coeff_t* bp = p + (int64_t)b * bs;
        for (uint64_t i = 0; i < sz; i++){
            double a = fabs(bp[i]);
            if (!isfinite(a)){ return INFINITY; }
            if (a > m){ m = a; }
        }
    }
    return m;
}

static double max_abs_ss_eye(const oarrss_t* A, uint64_t n){
    ndir_t nimag = 0;
    sshelp_ndir_total_checked(oarrss_nbases(A), oarrss_act_order(A), &nimag);
    uint64_t nb = 1u + (uint64_t)nimag;
    double m = 0.0;
    const coeff_t* p = oarrss_data(A);
    int64_t bs = A->blocks.strides[0];
    int64_t s0 = A->blocks.strides[1];
    int64_t s1 = A->blocks.strides[2];
    for (uint64_t b = 0; b < nb; b++){
        const coeff_t* bp = p + (int64_t)b * bs;
        for (uint64_t i = 0; i < n; i++){
            for (uint64_t j = 0; j < n; j++){
                double t = (b == 0 && i == j) ? 1.0 : 0.0;
                double e = fabs(bp[(int64_t)i * s0 + (int64_t)j * s1] - t);
                if (!isfinite(e)){ return INFINITY; }
                if (e > m){ m = e; }
            }
        }
    }
    return m;
}

static void fill_rand_ss(oarrss_t* A, uint64_t m, uint64_t n,
                         const bases_t* bases, bases_t k, ord_t trc,
                         int sym, double diag_shift, double pert_scale){
    *A = oarrss_zeros(bases, k, m, n, trc);
    coeff_t* p = oarrss_data(A);
    int64_t bs = A->blocks.strides[0];
    int64_t s0 = A->blocks.strides[1];
    int64_t s1 = A->blocks.strides[2];
    for (uint64_t b = 0; b <= (uint64_t)k; b++){
        coeff_t* bp = p + (int64_t)b * bs;
        double sc = (b == 0) ? 1.0 : pert_scale;
        for (uint64_t i = 0; i < m; i++){
            for (uint64_t j = 0; j < n; j++){
                bp[(int64_t)i * s0 + (int64_t)j * s1] = sc * rand_u();
            }
        }
        if (sym && m == n){
            for (uint64_t i = 0; i < n; i++){
                if (b == 0){ bp[(int64_t)i * s0 + (int64_t)i * s1] += diag_shift + 3.0 * (double)i; }
                for (uint64_t j = i + 1; j < n; j++){
                    double avg = 0.5 * (bp[(int64_t)i * s0 + (int64_t)j * s1]
                                      + bp[(int64_t)j * s0 + (int64_t)i * s1]);
                    bp[(int64_t)i * s0 + (int64_t)j * s1] = avg;
                    bp[(int64_t)j * s0 + (int64_t)i * s1] = avg;
                }
            }
        }
    }
    oarrss_set_act_order(A, (trc >= 1 && k >= 1) ? 1 : 0);
}

static void mul_cols_diag_ss(const oarrss_t* V, const oarrss_t* w, oarrss_t* out){
    uint64_t n = oarrss_ncols(V);
    bases_t k = oarrss_nbases(w);
    ord_t trc = oarrss_trc_order(w);
    ndir_t nimag = 0;
    sshelp_ndir_total_checked(k, trc, &nimag);
    uint64_t nb = 1u + (uint64_t)nimag;
    oarrss_t D = oarrss_zeros(oarrss_bases(w), k, n, n, trc);
    const coeff_t* pw = oarrss_data(w);
    coeff_t* pd = oarrss_data(&D);
    for (uint64_t b = 0; b < nb; b++){
        const coeff_t* wb = pw + (int64_t)b * w->blocks.strides[0];
        coeff_t* db = pd + (int64_t)b * D.blocks.strides[0];
        for (uint64_t j = 0; j < n; j++){
            db[(int64_t)j * D.blocks.strides[1] + (int64_t)j * D.blocks.strides[2]] =
                wb[(int64_t)j * w->blocks.strides[1]];
        }
    }
    oarrss_set_act_order(&D, oarrss_act_order(w));
    oarrss_init_empty(out);
    oarrss_matmul_OO_to(V, &D, out, g_dhl);
    oarrss_free(&D);
}

static void test_ss_geigh_disjoint(void){
    /* K on high bases {10, 50}, M on overlapping bases {50, 200} -> union {10, 50, 200}, order 3 */
    const bases_t bK[2] = {10, 50};
    const bases_t bM[2] = {50, 200};
    const uint64_t n = 4;
    const ord_t trc = 3;
    oarrss_t K, M, w, V, KV, MV, MVw, R, Vt, VtMV;

    fill_rand_ss(&K, n, n, bK, 2, trc, 1, 3.0, 0.15);
    fill_rand_ss(&M, n, n, bM, 2, trc, 1, 8.0, 0.10);
    oarrss_init_empty(&w); oarrss_init_empty(&V); oarrss_init_empty(&KV);
    oarrss_init_empty(&MV); oarrss_init_empty(&MVw); oarrss_init_empty(&R);
    oarrss_init_empty(&Vt); oarrss_init_empty(&VtMV);

    check(oarrss_geigh_to(&K, &M, 1, NULL, 0, 0, -1.0, &w, &V, g_dhl) == OTI_OK &&
          oarrss_nbases(&w) == 3 && oarrss_bases(&w)[0] == 10 &&
          oarrss_bases(&w)[1] == 50 && oarrss_bases(&w)[2] == 200,
          "ss geigh union bases {10,50,200}");

    oarrss_matmul_OO_to(&K, &V, &KV, g_dhl);
    oarrss_matmul_OO_to(&M, &V, &MV, g_dhl);
    mul_cols_diag_ss(&MV, &w, &MVw);
    oarrss_sub_OO_to(&KV, &MVw, &R, g_dhl);
    check(max_abs_ss(&R) < 1e-11, "ss geigh disjoint ||KV-MV diag(w)||<1e-11 (ord 3)");

    oarrss_transpose_to(&V, &Vt, g_dhl);
    oarrss_matmul_OO_to(&Vt, &MV, &VtMV, g_dhl);
    check(max_abs_ss_eye(&VtMV, n) < 1e-12, "ss geigh disjoint ||V^T MV - I||<1e-12 (ord 3)");

    oarrss_free(&VtMV); oarrss_free(&Vt); oarrss_free(&R); oarrss_free(&MVw);
    oarrss_free(&MV); oarrss_free(&KV); oarrss_free(&V); oarrss_free(&w);
    oarrss_free(&M); oarrss_free(&K);
}

static void test_ss_all_ops(void){
    const bases_t bA[2] = {7, 42};
    const bases_t bB[2] = {42, 99};
    const ord_t trc = 4;
    oarrss_t A, w, V, Q, R, U, s, Vt, b, x, prod, diff, At, AtRes;

    /* eigh */
    fill_rand_ss(&A, 4, 4, bA, 2, trc, 1, 2.0, 0.15);
    oarrss_init_empty(&w); oarrss_init_empty(&V);
    check(oarrss_eigh_to(&A, 1, 0, -1.0, &w, &V, g_dhl) == OTI_OK, "ss eigh ok");
    oarrss_free(&V); oarrss_free(&w); oarrss_free(&A);

    /* qr */
    fill_rand_ss(&A, 6, 4, bA, 2, trc, 0, 0.0, 0.12);
    oarrss_init_empty(&Q); oarrss_init_empty(&R); oarrss_init_empty(&prod); oarrss_init_empty(&diff);
    check(oarrss_qr_to(&A, -1.0, &Q, &R, g_dhl) == OTI_OK, "ss qr ok");
    oarrss_matmul_OO_to(&Q, &R, &prod, g_dhl);
    oarrss_sub_OO_to(&prod, &A, &diff, g_dhl);
    check(max_abs_ss(&diff) < 1e-12, "ss qr ||QR-A||<1e-12");
    oarrss_free(&diff); oarrss_free(&prod); oarrss_free(&R); oarrss_free(&Q);

    /* lstsq with overlapping bases */
    fill_rand_ss(&b, 6, 2, bB, 2, trc, 0, 0.0, 0.12);
    oarrss_init_empty(&x); oarrss_init_empty(&prod); oarrss_init_empty(&diff);
    oarrss_init_empty(&At); oarrss_init_empty(&AtRes);
    check(oarrss_lstsq_to(&A, &b, -1.0, &x, g_dhl) == OTI_OK && oarrss_nbases(&x) == 3,
          "ss lstsq union bases ok");
    oarrss_matmul_OO_to(&A, &x, &prod, g_dhl);
    oarrss_sub_OO_to(&prod, &b, &diff, g_dhl);
    oarrss_transpose_to(&A, &At, g_dhl);
    oarrss_matmul_OO_to(&At, &diff, &AtRes, g_dhl);
    check(max_abs_ss(&AtRes) < 1e-12, "ss lstsq ||A^T(Ax-b)||<1e-12");
    oarrss_free(&AtRes); oarrss_free(&At); oarrss_free(&diff); oarrss_free(&prod);
    oarrss_free(&x); oarrss_free(&b);

    /* svd */
    oarrss_init_empty(&U); oarrss_init_empty(&s); oarrss_init_empty(&Vt);
    oarrss_init_empty(&prod); oarrss_init_empty(&diff);
    check(oarrss_svd_to(&A, 1, -1.0, &U, &s, &Vt, g_dhl) == OTI_OK, "ss svd ok");
    {
        oarrss_t US;
        mul_cols_diag_ss(&U, &s, &US);
        oarrss_matmul_OO_to(&US, &Vt, &prod, g_dhl);
        oarrss_sub_OO_to(&prod, &A, &diff, g_dhl);
        check(max_abs_ss(&diff) < 1e-11, "ss svd ||USVt-A||<1e-11");
        oarrss_free(&US);
    }
    oarrss_free(&diff); oarrss_free(&prod); oarrss_free(&Vt); oarrss_free(&s); oarrss_free(&U);
    oarrss_free(&A);

    /* tensordot and kron with disjoint bases */
    {
        oarrss_t T1, T2, Td, Kr, Mm;
        fill_rand_ss(&T1, 3, 4, bA, 2, 2, 0, 0.0, 0.3);
        fill_rand_ss(&T2, 4, 2, bB, 2, 2, 0, 0.0, 0.3);
        oarrss_init_empty(&Td); oarrss_init_empty(&Mm); oarrss_init_empty(&diff); oarrss_init_empty(&Kr);
        check(oarrss_tensordot_to(&T1, &T2, 1, NULL, NULL, &Td, g_dhl) == OTI_OK &&
              oarrss_nbases(&Td) == 3, "ss tensordot disjoint union ok");
        oarrss_matmul_OO_to(&T1, &T2, &Mm, g_dhl);
        oarrss_sub_OO_to(&Td, &Mm, &diff, g_dhl);
        check(max_abs_ss(&diff) < 1e-13, "ss tensordot matches matmul");
        check(oarrss_kron_to(&T1, &T2, &Kr, g_dhl) == OTI_OK &&
              oarrss_nrows(&Kr) == 12 && oarrss_ncols(&Kr) == 8 && oarrss_nbases(&Kr) == 3,
              "ss kron disjoint union shape ok");
        oarrss_free(&Kr); oarrss_free(&diff); oarrss_free(&Mm); oarrss_free(&Td);
        oarrss_free(&T2); oarrss_free(&T1);
    }
}

int main(void){
    dhelp_load(NULL, &g_dhl);
    test_ss_geigh_disjoint();
    test_ss_all_ops();
    dhelp_free(&g_dhl);

    printf("test_semisparse_tier2: %d passed, %d failed\n", n_passed, n_failed);
    return n_failed == 0 ? 0 : 1;
}
