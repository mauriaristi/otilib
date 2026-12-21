/* Native C tests for Wave 2 dense OTI residual-based Tier-2 solvers (2025_IJNME.pdf)
 * and OTI tensor contractions: oarr_{eigh,geigh,qr,lstsq,svd,tensordot,kron}_to. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <oti/core.h>
#include <oti/dense.h>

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

static double max_abs_oarr(const oarr_t* A){
    uint64_t nb = 1u + (uint64_t)sshelp_ndir_total(oarr_nact(A), oarr_act_order(A));
    uint64_t sz = oarr_size(A);
    double m = 0.0;
    const coeff_t* p = oarr_data(A);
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

static double max_abs_oarr_eye(const oarr_t* A, uint64_t n){
    uint64_t nb = 1u + (uint64_t)sshelp_ndir_total(oarr_nact(A), oarr_act_order(A));
    double m = 0.0;
    const coeff_t* p = oarr_data(A);
    int64_t bs = A->blocks.strides[0];
    int64_t s0 = A->blocks.strides[1];
    int64_t s1 = A->blocks.strides[2];
    for (uint64_t b = 0; b < nb; b++){
        const coeff_t* bp = p + (int64_t)b * bs;
        for (uint64_t i = 0; i < n; i++){
            for (uint64_t j = 0; j < n; j++){
                double target = (b == 0 && i == j) ? 1.0 : 0.0;
                double e = fabs(bp[(int64_t)i * s0 + (int64_t)j * s1] - target);
                if (!isfinite(e)){ return INFINITY; }
                if (e > m){ m = e; }
            }
        }
    }
    return m;
}

static uint64_t g_rng = 123456789ULL;
static double rand_u(void){
    g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    return ((double)(int64_t)(g_rng >> 40) / (double)(1LL << 23)) - 1.0;
}

static void fill_rand_oarr(oarr_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc,
                           int sym, double diag_shift, double pert_scale){
    uint64_t nb = 1u + (uint64_t)sshelp_ndir_total(k, trc);
    oarr_init_empty(A);
    oarr_zeros_to(k, m, n, trc, A);
    coeff_t* p = oarr_data(A);
    int64_t bs = A->blocks.strides[0];
    int64_t s0 = A->blocks.strides[1];
    int64_t s1 = A->blocks.strides[2];
    for (uint64_t b = 0; b <= (uint64_t)(k); b++){
        if (b >= nb){ break; }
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
    oarr_set_act_order(A, (trc >= 1 && k >= 1) ? 1 : 0);
}

static void mul_cols_diag(const oarr_t* V, const oarr_t* w, oarr_t* out){
    /* out = V * diag(w) where V is (m x n) and w is (n,) */
    uint64_t n = oarr_ncols(V);
    bases_t k = oarr_nact(V);
    ord_t trc = oarr_trc_order(V);
    uint64_t nb = 1u + (uint64_t)sshelp_ndir_total(k, trc);
    oarr_t D;
    oarr_init_empty(&D);
    oarr_zeros_to(k, n, n, trc, &D);
    const coeff_t* pw = oarr_data(w);
    coeff_t* pd = oarr_data(&D);
    for (uint64_t b = 0; b < nb; b++){
        const coeff_t* wb = pw + (int64_t)b * w->blocks.strides[0];
        coeff_t* db = pd + (int64_t)b * D.blocks.strides[0];
        for (uint64_t j = 0; j < n; j++){
            db[(int64_t)j * D.blocks.strides[1] + (int64_t)j * D.blocks.strides[2]] =
                wb[(int64_t)j * w->blocks.strides[1]];
        }
    }
    oarr_set_act_order(&D, oarr_act_order(w));
    oarr_init_empty(out);
    oarr_matmul_OO_to(V, &D, out, g_dhl);
    oarr_free(&D);
}

static void test_eigh(void){
    oarr_t A, w, w2, V, Vt, AV, VW, R, VtV;
    const uint64_t n = 4;
    const bases_t k = 2;
    const ord_t trc = 4;

    fill_rand_oarr(&A, n, n, k, trc, 1, 2.0, 0.15);
    oarr_init_empty(&w); oarr_init_empty(&w2); oarr_init_empty(&V);
    oarr_init_empty(&Vt); oarr_init_empty(&AV); oarr_init_empty(&VW);
    oarr_init_empty(&R); oarr_init_empty(&VtV);

    check(oarr_eigh_to(&A, 1, 0, -1.0, &w, &V, g_dhl) == DN_OK, "dense eigh ord 4 ok");
    oarr_matmul_OO_to(&A, &V, &AV, g_dhl);
    mul_cols_diag(&V, &w, &VW);
    oarr_sub_OO_to(&AV, &VW, &R, g_dhl);
    check(max_abs_oarr(&R) < 1e-12, "dense eigh ||AV - V diag(w)|| < 1e-12 (ord 4)");

    oarr_transpose_to(&V, &Vt, g_dhl);
    oarr_matmul_OO_to(&Vt, &V, &VtV, g_dhl);
    check(max_abs_oarr_eye(&VtV, n) < 1e-12, "dense eigh ||V^T V - I|| < 1e-12 (ord 4)");

    /* eigvals_only matches */
    check(oarr_eigh_to(&A, 1, 1, -1.0, &w2, NULL, g_dhl) == DN_OK, "dense eigh eigvals_only ok");
    oarr_sub_OO_to(&w, &w2, &R, g_dhl);
    check(max_abs_oarr(&R) < 1e-14, "dense eigh eigvals_only matches");

    /* repeated eigenvalues -> positive info > 0 */
    {
        oarr_t D, wd, Vd;
        oarr_init_empty(&D); oarr_init_empty(&wd); oarr_init_empty(&Vd);
        oarr_zeros_to(k, n, n, trc, &D);
        {
            coeff_t* pd = oarr_data(&D);
            for (uint64_t i = 0; i < n; i++){
                pd[(int64_t)i * D.blocks.strides[1] + (int64_t)i * D.blocks.strides[2]] = 1.0;
            }
            pd[D.blocks.strides[0]] = 0.1;
        }
        oarr_set_act_order(&D, 1);
        check(oarr_eigh_to(&D, 1, 0, -1.0, &wd, &Vd, g_dhl) > 0, "dense eigh repeated -> info > 0");
        oarr_free(&Vd); oarr_free(&wd); oarr_free(&D);
    }

    oarr_free(&VtV); oarr_free(&R); oarr_free(&VW); oarr_free(&AV);
    oarr_free(&Vt); oarr_free(&V); oarr_free(&w2); oarr_free(&w); oarr_free(&A);
}

static void test_geigh(void){
    oarr_t K, M, w, V, KV, MV, MVw, R, Vt, VtMV;
    const uint64_t n = 4;
    const bases_t k = 2;
    const ord_t trc = 4;

    fill_rand_oarr(&K, n, n, k, trc, 1, 3.0, 0.15);
    fill_rand_oarr(&M, n, n, k, trc, 1, 8.0, 0.10);
    oarr_init_empty(&w); oarr_init_empty(&V); oarr_init_empty(&KV);
    oarr_init_empty(&MV); oarr_init_empty(&MVw); oarr_init_empty(&R);
    oarr_init_empty(&Vt); oarr_init_empty(&VtMV);

    check(oarr_geigh_to(&K, &M, 1, NULL, 0, 0, -1.0, &w, &V, g_dhl) == DN_OK, "dense geigh full ok");
    oarr_matmul_OO_to(&K, &V, &KV, g_dhl);
    oarr_matmul_OO_to(&M, &V, &MV, g_dhl);
    mul_cols_diag(&MV, &w, &MVw);
    oarr_sub_OO_to(&KV, &MVw, &R, g_dhl);
    check(max_abs_oarr(&R) < 1e-11, "dense geigh ||KV - MV diag(w)|| < 1e-11 (ord 4)");

    oarr_transpose_to(&V, &Vt, g_dhl);
    oarr_matmul_OO_to(&Vt, &MV, &VtMV, g_dhl);
    check(max_abs_oarr_eye(&VtMV, n) < 1e-12, "dense geigh ||V^T MV - I|| < 1e-12 (ord 4)");

    /* subset {0, 2} */
    {
        int64_t sub[2] = {0, 2};
        oarr_t ws, Vs, KVs, MVs, MVws, Rs;
        oarr_init_empty(&ws); oarr_init_empty(&Vs); oarr_init_empty(&KVs);
        oarr_init_empty(&MVs); oarr_init_empty(&MVws); oarr_init_empty(&Rs);
        check(oarr_geigh_to(&K, &M, 1, sub, 2, 0, -1.0, &ws, &Vs, g_dhl) == DN_OK &&
              oarr_nrows(&Vs) == n && oarr_ncols(&Vs) == 2, "dense geigh subset {0,2} ok");
        oarr_matmul_OO_to(&K, &Vs, &KVs, g_dhl);
        oarr_matmul_OO_to(&M, &Vs, &MVs, g_dhl);
        mul_cols_diag(&MVs, &ws, &MVws);
        oarr_sub_OO_to(&KVs, &MVws, &Rs, g_dhl);
        check(max_abs_oarr(&Rs) < 1e-11, "dense geigh subset residual < 1e-11");
        oarr_free(&Rs); oarr_free(&MVws); oarr_free(&MVs); oarr_free(&KVs);
        oarr_free(&Vs); oarr_free(&ws);
    }

    /* non-SPD M -> OTI_ERR_NOTPD */
    {
        oarr_t Mbad, wb, Vb;
        oarr_init_empty(&Mbad); oarr_init_empty(&wb); oarr_init_empty(&Vb);
        oarr_neg_to(&M, &Mbad, g_dhl);
        check(oarr_geigh_to(&K, &Mbad, 1, NULL, 0, 0, -1.0, &wb, &Vb, g_dhl) == OTI_ERR_NOTPD,
              "dense geigh non-SPD -> NOTPD");
        oarr_free(&Vb); oarr_free(&wb); oarr_free(&Mbad);
    }

    oarr_free(&VtMV); oarr_free(&Vt); oarr_free(&R); oarr_free(&MVw);
    oarr_free(&MV); oarr_free(&KV); oarr_free(&V); oarr_free(&w);
    oarr_free(&M); oarr_free(&K);
}

static void test_qr_lstsq_svd(void){
    const bases_t k = 2;
    const ord_t trc = 4;

    /* QR tall (6x4) and wide (4x6) */
    for (int mode = 0; mode < 2; mode++){
        uint64_t m = mode == 0 ? 6 : 4;
        uint64_t n = mode == 0 ? 4 : 6;
        uint64_t r = m < n ? m : n;
        oarr_t A, Q, R, QR, diff, Qt, QtQ;
        fill_rand_oarr(&A, m, n, k, trc, 0, 0.0, 0.12);
        oarr_init_empty(&Q); oarr_init_empty(&R); oarr_init_empty(&QR);
        oarr_init_empty(&diff); oarr_init_empty(&Qt); oarr_init_empty(&QtQ);
        check(oarr_qr_to(&A, -1.0, &Q, &R, g_dhl) == DN_OK, mode == 0 ? "dense qr tall ok" : "dense qr wide ok");
        oarr_matmul_OO_to(&Q, &R, &QR, g_dhl);
        oarr_sub_OO_to(&QR, &A, &diff, g_dhl);
        check(max_abs_oarr(&diff) < 1e-12, mode == 0 ? "dense qr tall ||QR-A||<1e-12" : "dense qr wide ||QR-A||<1e-12");
        oarr_transpose_to(&Q, &Qt, g_dhl);
        oarr_matmul_OO_to(&Qt, &Q, &QtQ, g_dhl);
        check(max_abs_oarr_eye(&QtQ, r) < 1e-12, mode == 0 ? "dense qr tall ||QtQ-I||<1e-12" : "dense qr wide ||QtQ-I||<1e-12");
        oarr_free(&QtQ); oarr_free(&Qt); oarr_free(&diff); oarr_free(&QR);
        oarr_free(&R); oarr_free(&Q); oarr_free(&A);
    }

    /* LSTSQ tall (6x4, nrhs=2) and wide (4x6, nrhs=2) */
    {
        oarr_t A, b, x, Ax, res, At, AtRes;
        fill_rand_oarr(&A, 6, 4, k, trc, 0, 0.0, 0.12);
        fill_rand_oarr(&b, 6, 2, k, trc, 0, 0.0, 0.12);
        oarr_init_empty(&x); oarr_init_empty(&Ax); oarr_init_empty(&res);
        oarr_init_empty(&At); oarr_init_empty(&AtRes);
        check(oarr_lstsq_to(&A, &b, -1.0, &x, g_dhl) == DN_OK, "dense lstsq tall ok");
        oarr_matmul_OO_to(&A, &x, &Ax, g_dhl);
        oarr_sub_OO_to(&Ax, &b, &res, g_dhl);
        oarr_transpose_to(&A, &At, g_dhl);
        oarr_matmul_OO_to(&At, &res, &AtRes, g_dhl);
        check(max_abs_oarr(&AtRes) < 1e-12, "dense lstsq tall ||A^T(Ax-b)||<1e-12");
        oarr_free(&AtRes); oarr_free(&At); oarr_free(&res); oarr_free(&Ax);
        oarr_free(&x); oarr_free(&b); oarr_free(&A);

        fill_rand_oarr(&A, 4, 6, k, trc, 0, 0.0, 0.12);
        fill_rand_oarr(&b, 4, 2, k, trc, 0, 0.0, 0.12);
        oarr_init_empty(&x); oarr_init_empty(&Ax); oarr_init_empty(&res);
        check(oarr_lstsq_to(&A, &b, -1.0, &x, g_dhl) == DN_OK, "dense lstsq wide ok");
        oarr_matmul_OO_to(&A, &x, &Ax, g_dhl);
        oarr_sub_OO_to(&Ax, &b, &res, g_dhl);
        check(max_abs_oarr(&res) < 1e-12, "dense lstsq wide ||Ax-b||<1e-12");
        oarr_free(&res); oarr_free(&Ax); oarr_free(&x); oarr_free(&b); oarr_free(&A);
    }

    /* SVD tall (6x4) and wide (4x6) */
    for (int mode = 0; mode < 2; mode++){
        uint64_t m = mode == 0 ? 6 : 4;
        uint64_t n = mode == 0 ? 4 : 6;
        uint64_t r = m < n ? m : n;
        oarr_t A, U, s, Vt, US, prod, diff, Ut, UtU, V, VVt;
        fill_rand_oarr(&A, m, n, k, trc, 0, 0.0, 0.12);
        oarr_init_empty(&U); oarr_init_empty(&s); oarr_init_empty(&Vt);
        oarr_init_empty(&US); oarr_init_empty(&prod); oarr_init_empty(&diff);
        oarr_init_empty(&Ut); oarr_init_empty(&UtU); oarr_init_empty(&V); oarr_init_empty(&VVt);
        check(oarr_svd_to(&A, 1, -1.0, &U, &s, &Vt, g_dhl) == DN_OK, mode == 0 ? "dense svd tall ok" : "dense svd wide ok");
        mul_cols_diag(&U, &s, &US);
        oarr_matmul_OO_to(&US, &Vt, &prod, g_dhl);
        oarr_sub_OO_to(&prod, &A, &diff, g_dhl);
        check(max_abs_oarr(&diff) < 1e-11, mode == 0 ? "dense svd tall ||USVt-A||<1e-11" : "dense svd wide ||USVt-A||<1e-11");
        oarr_transpose_to(&U, &Ut, g_dhl);
        oarr_matmul_OO_to(&Ut, &U, &UtU, g_dhl);
        check(max_abs_oarr_eye(&UtU, r) < 1e-12, mode == 0 ? "dense svd tall ||UtU-I||<1e-12" : "dense svd wide ||UtU-I||<1e-12");
        oarr_transpose_to(&Vt, &V, g_dhl);
        oarr_matmul_OO_to(&Vt, &V, &VVt, g_dhl);
        check(max_abs_oarr_eye(&VVt, r) < 1e-12, mode == 0 ? "dense svd tall ||VtV-I||<1e-12" : "dense svd wide ||VtV-I||<1e-12");
        oarr_free(&VVt); oarr_free(&V); oarr_free(&UtU); oarr_free(&Ut);
        oarr_free(&diff); oarr_free(&prod); oarr_free(&US);
        oarr_free(&Vt); oarr_free(&s); oarr_free(&U); oarr_free(&A);
    }
}

static void test_contractions(void){
    oarr_t A, B, C, AB, diff;
    const bases_t k = 2;
    const ord_t trc = 3;

    /* tensordot with naxes=1 matches matmul */
    fill_rand_oarr(&A, 3, 4, k, trc, 0, 0.0, 0.3);
    fill_rand_oarr(&B, 4, 2, k, trc, 0, 0.0, 0.3);
    oarr_init_empty(&C); oarr_init_empty(&AB); oarr_init_empty(&diff);
    check(oarr_tensordot_to(&A, &B, 1, NULL, NULL, &C, g_dhl) == DN_OK &&
          oarr_nrows(&C) == 3 && oarr_ncols(&C) == 2, "dense tensordot 2D shape");
    oarr_matmul_OO_to(&A, &B, &AB, g_dhl);
    oarr_sub_OO_to(&C, &AB, &diff, g_dhl);
    check(max_abs_oarr(&diff) < 1e-13, "dense tensordot matches matmul");
    oarr_free(&diff); oarr_free(&AB); oarr_free(&C);

    /* kron (2x2) x (3x2) -> (6x4), verify entry (0,0) and (5,3) */
    oarr_t K1, K2, Kr;
    fill_rand_oarr(&K1, 2, 2, k, trc, 0, 0.0, 0.3);
    fill_rand_oarr(&K2, 3, 2, k, trc, 0, 0.0, 0.3);
    oarr_init_empty(&Kr);
    check(oarr_kron_to(&K1, &K2, &Kr, g_dhl) == DN_OK &&
          oarr_nrows(&Kr) == 6 && oarr_ncols(&Kr) == 4, "dense kron shape");
    {
        /* Verify (5,3) == K1(1,1) * K2(2,1) at order 0 and order 1 */
        const coeff_t* p1 = oarr_data(&K1);
        const coeff_t* p2 = oarr_data(&K2);
        const coeff_t* pr = oarr_data(&Kr);
        int64_t o1 = 1 * K1.blocks.strides[1] + 1 * K1.blocks.strides[2];
        int64_t o2 = 2 * K2.blocks.strides[1] + 1 * K2.blocks.strides[2];
        int64_t or_ = 5 * Kr.blocks.strides[1] + 3 * Kr.blocks.strides[2];
        double a0 = p1[o1], b0 = p2[o2], r0 = pr[or_];
        double a1 = p1[K1.blocks.strides[0] + o1];
        double b1 = p2[K2.blocks.strides[0] + o2];
        double r1 = pr[Kr.blocks.strides[0] + or_];
        check(fabs(r0 - a0 * b0) < 1e-13 && fabs(r1 - (a0 * b1 + a1 * b0)) < 1e-13,
              "dense kron entry (5,3) == K1(1,1)*K2(2,1)");
    }
    oarr_free(&Kr); oarr_free(&K2); oarr_free(&K1);
    oarr_free(&B); oarr_free(&A);
}

int main(void){
    dhelp_load(NULL, &g_dhl);
    test_eigh();
    test_geigh();
    test_qr_lstsq_svd();
    test_contractions();
    dhelp_free(&g_dhl);

    printf("test_dense_tier2: %d passed, %d failed\n", n_passed, n_failed);
    return n_failed == 0 ? 0 : 1;
}
