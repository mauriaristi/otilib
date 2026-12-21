/* Tests of real ndarray Tier-2 linear algebra:
 * nd_qr, nd_lstsq, nd_eigh, nd_geigh, nd_svd, nd_eig. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <oti/real/ndarray.h>

static int n_passed = 0;
static int n_failed = 0;

static void check(int cond, const char* msg){
    if (cond){
        n_passed++;
    } else {
        fprintf(stderr, "FAILED: %s\n", msg);
        n_failed++;
    }
}

static double max_abs_diff(const ndarr_t* a, const ndarr_t* b){
    int64_t n = 1;
    double m = 0.0;
    const double* pa = (const double*)a->data;
    const double* pb = (const double*)b->data;
    for (int32_t i = 0; i < a->ndim; i++){ n *= a->shape[i]; }
    for (int64_t k = 0; k < n; k++){
        double d = fabs(pa[k] - pb[k]);
        if (!isfinite(d)){ return INFINITY; }
        if (d > m){ m = d; }
    }
    return m;
}

static double max_abs_eye_err(const ndarr_t* a, int64_t n){
    double m = 0.0;
    const double* p = (const double*)a->data;
    for (int64_t i = 0; i < n; i++){
        for (int64_t j = 0; j < n; j++){
            double e = fabs(p[i * n + j] - (i == j ? 1.0 : 0.0));
            if (e > m){ m = e; }
        }
    }
    return m;
}

static void fill_mat(ndarr_t* a, int64_t m, int64_t n, int seed){
    double* p = (double*)a->data;
    uint64_t s = (uint64_t)seed * 6364136223846793005ULL + 1442695040888963407ULL;
    for (int64_t k = 0; k < m * n; k++){
        s = s * 6364136223846793005ULL + 1442695040888963407ULL;
        p[k] = ((double)(int64_t)(s >> 40) / (double)(1LL << 23)) - 1.0;
    }
}

static void symmetrize(double* p, int64_t n, double diag_shift){
    for (int64_t i = 0; i < n; i++){
        p[i * n + i] += diag_shift;
        for (int64_t j = i + 1; j < n; j++){
            double avg = 0.5 * (p[i * n + j] + p[j * n + i]);
            p[i * n + j] = avg;
            p[j * n + i] = avg;
        }
    }
}

static void test_qr(void){
    ndarr_t a, q, r, prod, qt, qoq, b, bq, br;
    int64_t sh_t[2] = {6, 4}, sh_w[2] = {4, 6}, sh_b[3] = {3, 5, 3};
    nd_init_empty(&a); nd_init_empty(&q); nd_init_empty(&r);
    nd_init_empty(&prod); nd_init_empty(&qt); nd_init_empty(&qoq);

    /* tall reduced */
    nd_alloc(NULL, OTI_F64, 2, sh_t, ND_LAYOUT_C, 0, &a);
    fill_mat(&a, 6, 4, 1);
    check(nd_qr(NULL, &a, ND_QR_REDUCED, &q, &r) == OTI_OK &&
          q.shape[0] == 6 && q.shape[1] == 4 && r.shape[0] == 4 && r.shape[1] == 4,
          "qr tall reduced shapes");
    check(nd_matmul(NULL, &q, &r, &prod) == OTI_OK && max_abs_diff(&prod, &a) < 1e-12,
          "qr tall reduced Q*R == A");
    nd_view_transpose(&q, 2, (int32_t[]){1, 0}, &qt);
    check(nd_matmul(NULL, &qt, &q, &qoq) == OTI_OK && max_abs_eye_err(&qoq, 4) < 1e-12,
          "qr tall reduced Q^T*Q == I");
    nd_release(&qoq); nd_release(&prod); nd_release(&q); nd_release(&r);

    /* tall complete */
    check(nd_qr(NULL, &a, ND_QR_COMPLETE, &q, &r) == OTI_OK &&
          q.shape[0] == 6 && q.shape[1] == 6 && r.shape[0] == 6 && r.shape[1] == 4,
          "qr tall complete shapes");
    check(nd_matmul(NULL, &q, &r, &prod) == OTI_OK && max_abs_diff(&prod, &a) < 1e-12,
          "qr tall complete Q*R == A");
    nd_view_transpose(&q, 2, (int32_t[]){1, 0}, &qt);
    check(nd_matmul(NULL, &qt, &q, &qoq) == OTI_OK && max_abs_eye_err(&qoq, 6) < 1e-12,
          "qr tall complete Q^T*Q == I");
    nd_release(&qoq); nd_release(&prod); nd_release(&q); nd_release(&r);

    /* R-only */
    check(nd_qr(NULL, &a, ND_QR_R, NULL, &r) == OTI_OK &&
          r.shape[0] == 4 && r.shape[1] == 4, "qr mode R");
    nd_release(&r); nd_release(&a);

    /* wide */
    nd_alloc(NULL, OTI_F64, 2, sh_w, ND_LAYOUT_C, 0, &a);
    fill_mat(&a, 4, 6, 2);
    check(nd_qr(NULL, &a, ND_QR_REDUCED, &q, &r) == OTI_OK &&
          q.shape[0] == 4 && q.shape[1] == 4 && r.shape[0] == 4 && r.shape[1] == 6,
          "qr wide reduced shapes");
    check(nd_matmul(NULL, &q, &r, &prod) == OTI_OK && max_abs_diff(&prod, &a) < 1e-12,
          "qr wide reduced Q*R == A");
    nd_release(&prod); nd_release(&q); nd_release(&r); nd_release(&a);

    /* batched */
    nd_init_empty(&b); nd_init_empty(&bq); nd_init_empty(&br);
    nd_alloc(NULL, OTI_F64, 3, sh_b, ND_LAYOUT_C, 0, &b);
    fill_mat(&b, 3, 15, 3);
    check(nd_qr(NULL, &b, ND_QR_REDUCED, &bq, &br) == OTI_OK &&
          bq.ndim == 3 && bq.shape[0] == 3 && bq.shape[1] == 5 && bq.shape[2] == 3 &&
          br.shape[0] == 3 && br.shape[1] == 3 && br.shape[2] == 3,
          "qr batched shapes");
    check(nd_matmul(NULL, &bq, &br, &prod) == OTI_OK && max_abs_diff(&prod, &b) < 1e-12,
          "qr batched Q*R == A");
    nd_release(&prod); nd_release(&bq); nd_release(&br); nd_release(&b);

    /* empty */
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){3, 0}, ND_LAYOUT_C, 0, &a);
    check(nd_qr(NULL, &a, ND_QR_COMPLETE, &q, &r) == OTI_OK &&
          q.shape[0] == 3 && q.shape[1] == 3 && max_abs_eye_err(&q, 3) == 0.0,
          "qr empty (3,0) complete -> I_3");
    nd_release(&q); nd_release(&r); nd_release(&a);
}

static void test_lstsq(void){
    ndarr_t a, b, x, res, s, ax, diff, at, atdiff;
    int64_t rank = 0;
    nd_init_empty(&a); nd_init_empty(&b); nd_init_empty(&x);
    nd_init_empty(&res); nd_init_empty(&s); nd_init_empty(&ax);
    nd_init_empty(&diff); nd_init_empty(&atdiff);

    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){7, 4}, ND_LAYOUT_C, 0, &a);
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){7, 2}, ND_LAYOUT_C, 0, &b);
    fill_mat(&a, 7, 4, 11);
    fill_mat(&b, 7, 2, 12);

    check(nd_lstsq(NULL, &a, &b, -1.0, &x, &res, &rank, &s) == OTI_OK &&
          x.shape[0] == 4 && x.shape[1] == 2 && rank == 4 &&
          res.shape[0] == 2 && s.shape[0] == 4, "lstsq shapes & rank");

    check(nd_matmul(NULL, &a, &x, &ax) == OTI_OK &&
          nd_binary(NULL, ND_OP_SUB, &ax, &b, &diff) == OTI_OK, "lstsq residual");
    nd_view_transpose(&a, 2, (int32_t[]){1, 0}, &at);
    check(nd_matmul(NULL, &at, &diff, &atdiff) == OTI_OK, "lstsq normal eq");
    {
        double m = 0.0;
        const double* p = (const double*)atdiff.data;
        for (int i = 0; i < 8; i++){ if (fabs(p[i]) > m){ m = fabs(p[i]); } }
        check(m < 1e-11, "lstsq A^T (Ax - b) == 0");
    }
    /* verify residual sum of squares */
    {
        int ok = 1;
        const double* pd = (const double*)diff.data;
        const double* pr = (const double*)res.data;
        for (int j = 0; j < 2; j++){
            double ss = 0.0;
            for (int i = 0; i < 7; i++){ ss += pd[i * 2 + j] * pd[i * 2 + j]; }
            if (fabs(ss - pr[j]) > 1e-12){ ok = 0; }
        }
        check(ok, "lstsq residual norms");
    }

    nd_release(&atdiff); nd_release(&diff); nd_release(&ax);
    nd_release(&s); nd_release(&res); nd_release(&x); nd_release(&b); nd_release(&a);
}

static void test_eigh_geigh(void){
    ndarr_t a, b, w, v, av, vt, vtv, bv, vtbv, vw;
    const int64_t n = 5;
    nd_init_empty(&a); nd_init_empty(&b); nd_init_empty(&w); nd_init_empty(&v);
    nd_init_empty(&av); nd_init_empty(&vtv); nd_init_empty(&bv);
    nd_init_empty(&vtbv); nd_init_empty(&vw);

    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){n, n}, ND_LAYOUT_C, 0, &a);
    fill_mat(&a, n, n, 21);
    symmetrize((double*)a.data, n, 3.0);

    check(nd_eigh(NULL, &a, 1, 0, &w, &v) == OTI_OK &&
          w.ndim == 1 && w.shape[0] == n && v.shape[0] == n && v.shape[1] == n,
          "eigh shapes");
    check(nd_matmul(NULL, &a, &v, &av) == OTI_OK &&
          nd_binary(NULL, ND_OP_MUL, &v, &w, &vw) == OTI_OK &&
          max_abs_diff(&av, &vw) < 1e-12, "eigh A*V == V*diag(w)");
    nd_view_transpose(&v, 2, (int32_t[]){1, 0}, &vt);
    check(nd_matmul(NULL, &vt, &v, &vtv) == OTI_OK && max_abs_eye_err(&vtv, n) < 1e-12,
          "eigh V^T*V == I");
    nd_release(&vw); nd_release(&vtv); nd_release(&av); nd_release(&w); nd_release(&v);

    /* eigvals_only */
    check(nd_eigh(NULL, &a, 0, 1, &w, NULL) == OTI_OK && w.shape[0] == n, "eigh eigvals_only");
    nd_release(&w);

    /* geigh with SPD B */
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){n, n}, ND_LAYOUT_C, 0, &b);
    fill_mat(&b, n, n, 22);
    symmetrize((double*)b.data, n, 8.0);
    check(nd_geigh(NULL, &a, &b, 1, 0, &w, &v) == OTI_OK && w.shape[0] == n, "geigh ok");
    check(nd_matmul(NULL, &a, &v, &av) == OTI_OK &&
          nd_matmul(NULL, &b, &v, &bv) == OTI_OK &&
          nd_binary(NULL, ND_OP_MUL, &bv, &w, &vw) == OTI_OK &&
          max_abs_diff(&av, &vw) < 1e-11, "geigh A*V == B*V*diag(w)");
    nd_view_transpose(&v, 2, (int32_t[]){1, 0}, &vt);
    check(nd_matmul(NULL, &vt, &bv, &vtbv) == OTI_OK && max_abs_eye_err(&vtbv, n) < 1e-12,
          "geigh V^T*B*V == I");
    nd_release(&vtbv); nd_release(&vw); nd_release(&bv); nd_release(&av);
    nd_release(&w); nd_release(&v);

    /* non-SPD B -> OTI_ERR_NOTPD */
    symmetrize((double*)b.data, n, -20.0);
    check(nd_geigh(NULL, &a, &b, 1, 0, &w, &v) == OTI_ERR_NOTPD, "geigh non-SPD -> NOTPD");

    nd_release(&b); nd_release(&a);
}

static void test_svd_eig(void){
    ndarr_t a, u, s, vt, us, prod, wr, wi, vr;
    nd_init_empty(&a); nd_init_empty(&u); nd_init_empty(&s); nd_init_empty(&vt);
    nd_init_empty(&us); nd_init_empty(&prod);
    nd_init_empty(&wr); nd_init_empty(&wi); nd_init_empty(&vr);

    /* SVD tall thin */
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){6, 4}, ND_LAYOUT_C, 0, &a);
    fill_mat(&a, 6, 4, 31);
    check(nd_svd(NULL, &a, 0, 1, &u, &s, &vt) == OTI_OK &&
          u.shape[0] == 6 && u.shape[1] == 4 && s.shape[0] == 4 &&
          vt.shape[0] == 4 && vt.shape[1] == 4, "svd thin shapes");
    check(nd_binary(NULL, ND_OP_MUL, &u, &s, &us) == OTI_OK &&
          nd_matmul(NULL, &us, &vt, &prod) == OTI_OK &&
          max_abs_diff(&prod, &a) < 1e-12, "svd thin U*diag(s)*Vt == A");
    nd_release(&prod); nd_release(&us); nd_release(&u); nd_release(&s); nd_release(&vt);

    /* SVD singular values only */
    check(nd_svd(NULL, &a, 0, 0, NULL, &s, NULL) == OTI_OK && s.shape[0] == 4, "svd values only");
    nd_release(&s); nd_release(&a);

    /* nd_eig on rotation matrix [[0, -1], [1, 0]] -> +/- i */
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){2, 2}, ND_LAYOUT_C, 0, &a);
    {
        double* p = (double*)a.data;
        p[0] = 0.0; p[1] = -1.0; p[2] = 1.0; p[3] = 0.0;
    }
    check(nd_eig(NULL, &a, 1, &wr, &wi, &vr) == OTI_OK &&
          fabs(((const double*)wr.data)[0]) < 1e-13 &&
          fabs(((const double*)wr.data)[1]) < 1e-13 &&
          fabs(fabs(((const double*)wi.data)[0]) - 1.0) < 1e-13 &&
          fabs(((const double*)wi.data)[0] + ((const double*)wi.data)[1]) < 1e-13,
          "eig rotation eigenvalues +/- i");
    nd_release(&vr); nd_release(&wi); nd_release(&wr); nd_release(&a);

    /* batched eigvals_only eigh */
    {
        ndarr_t ba, bw, bv;
        nd_init_empty(&ba); nd_init_empty(&bw); nd_init_empty(&bv);
        nd_alloc(NULL, OTI_F64, 3, (int64_t[]){3, 4, 4}, ND_LAYOUT_C, 0, &ba);
        fill_mat(&ba, 3, 16, 41);
        for (int b = 0; b < 3; b++){
            symmetrize((double*)ba.data + b * 16, 4, 2.0 + (double)b);
        }
        check(nd_eigh(NULL, &ba, 1, 0, &bw, &bv) == OTI_OK &&
              bw.ndim == 2 && bw.shape[0] == 3 && bw.shape[1] == 4 &&
              bv.ndim == 3 && bv.shape[0] == 3 && bv.shape[1] == 4 && bv.shape[2] == 4,
              "eigh batched shapes");
        nd_release(&bv); nd_release(&bw); nd_release(&ba);
    }
}

int main(void){
    test_qr();
    test_lstsq();
    test_eigh_geigh();
    test_svd_eig();

    printf("test_real_ndarray_linalg_tier2: %d passed, %d failed\n", n_passed, n_failed);
    return n_failed == 0 ? 0 : 1;
}
