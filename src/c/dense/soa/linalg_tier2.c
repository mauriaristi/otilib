// Residual-based OTI Tier-2 linear algebra (2025_IJNME.pdf) and OTI tensor contractions.
// Unity-included from src/c/dense.c; file-static prefix: dnt2_.
// Cross-TU raw-block engines (oti_soa_*) are declared in include/oti/dense/soa/kernels.h and
// shared with src/c/semisparse/soa/linalg_tier2.c.

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// *******************************************************************************************************
// Local block offset of order p (0 for real block; 1 + sshelp_order_offset(k, p) for p >= 1).
static inline uint64_t dnt2_ord_off(bases_t k, ord_t p){

    return (p == 0) ? 0u : (1u + (uint64_t)sshelp_order_offset(k, p));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Number of directions of order p over k bases (1 for p == 0).
static inline ndir_t dnt2_ord_ndir(bases_t k, ord_t p){

    return (p == 0) ? 1 : sshelp_ndir_order(k, p);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Checked int64 multiplication (returns 1 on overflow).
static inline int dnt2_ckd_mul_i64(int64_t a, int64_t b, int64_t* out){

    if (a == 0 || b == 0){
        *out = 0;
        return 0;
    }
    if (a > 0){
        if (b > 0){
            if (a > INT64_MAX / b){ return 1; }
        } else {
            if (b < INT64_MIN / a){ return 1; }
        }
    } else {
        if (b > 0){
            if (a < INT64_MIN / b){ return 1; }
        } else {
            if (a != 0 && b < INT64_MAX / a){ return 1; }
        }
    }
    *out = a * b;
    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Product target index inside order p = s + t (0..Np-1).
static inline ndir_t dnt2_prod_idx(const sshelp_pair_t* pair, bases_t k, ord_t s, ndir_t i,
                                   ord_t t, ndir_t j, dhelpl_t dhl){

    bases_t ui_stk[64], uj_stk[64];
    bases_t *ui, *uj;
    ord_t a = 0, b = 0, pos = 0;
    ndir_t r = 0;
    bases_t v;

    (void)k;
    (void)dhl;

    if (s == 0){
        return j;
    }
    if (t == 0){
        return i;
    }
    if (pair->p_tab != NULL){
        return sshelp_pair_idx(pair, i, j);
    }

    ui = (s <= 64) ? ui_stk : (bases_t*)malloc((size_t)s * sizeof(bases_t));
    uj = (t <= 64) ? uj_stk : (bases_t*)malloc((size_t)t * sizeof(bases_t));
    sshelp_unrank(i, s, ui);
    sshelp_unrank(j, t, uj);

    while (a < s || b < t){
        if (b == t || (a < s && ui[a] <= uj[b])){
            v = ui[a++];
        } else {
            v = uj[b++];
        }
        r += (ndir_t)sshelp_comb((uint64_t)v + pos, (uint64_t)pos + 1);
        pos++;
    }

    if (ui != ui_stk){ free(ui); }
    if (uj != uj_stk){ free(uj); }

    return r;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline int dnt2_is_zero(const coeff_t* p, uint64_t n){

    uint64_t i;

    for (i = 0; i < n; i++){
        if (p[i] != 0.0){
            return 0;
        }
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Accumulates alpha * sum_{s in [max(alo, p-bhi)..min(ahi, p-blo)]} op(A_s) op(B_{p-s}) into Rp
// (order-p slice of R, contiguous Np matrices of m x n in F-order).
// transA / transB are 'N' or 'T'. work must hold m * n reals when s > 0 && t > 0 (or may be NULL
// if p == 0 / only s==0 or t==0 terms contribute).
static int dnt2_mat_order_acc(char transA, char transB,
                              const coeff_t* A, ord_t alo, ord_t ahi,
                              const coeff_t* B, ord_t blo, ord_t bhi,
                              bases_t k, ord_t p,
                              uint64_t m, uint64_t ninner, uint64_t n,
                              double alpha, coeff_t* Rp, coeff_t* work, dhelpl_t dhl){

    ord_t s_lo, s_hi, s;
    uint64_t sa = (m > 0 && ninner > 0) ? m * ninner : 0;
    uint64_t sb = (ninner > 0 && n > 0) ? ninner * n : 0;
    uint64_t sr = (m > 0 && n > 0) ? m * n : 0;
    int lda = (int)(transA == 'N' ? (m > 0 ? m : 1) : (ninner > 0 ? ninner : 1));
    int ldb = (int)(transB == 'N' ? (ninner > 0 ? ninner : 1) : (n > 0 ? n : 1));
    int ldc = (int)(m > 0 ? m : 1);

    if (m == 0 || n == 0 || ninner == 0 || sr == 0){
        return OTI_OK;
    }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(ninner) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    s_lo = (p > bhi) ? (ord_t)(p - bhi) : 0;
    if (alo > s_lo){ s_lo = alo; }
    s_hi = (p > blo) ? (ord_t)(p - blo) : 0;
    if (ahi < s_hi){ s_hi = ahi; }
    if (s_lo > s_hi){
        return OTI_OK;
    }

    for (s = s_lo; s <= s_hi; s++){
        ord_t t = (ord_t)(p - s);
        ndir_t ns = dnt2_ord_ndir(k, s);
        ndir_t nt = dnt2_ord_ndir(k, t);
        uint64_t off_a = dnt2_ord_off(k, s);
        uint64_t off_b = dnt2_ord_off(k, t);
        sshelp_pair_t pair = { NULL, 0, 0 };
        ndir_t i, j;

        if (s > 0 && t > 0){
            pair = sshelp_get_pair(k, s, t, dhl);
        }

        for (i = 0; i < ns; i++){
            const coeff_t* Ai = A + (off_a + (uint64_t)i) * sa;
            if (dnt2_is_zero(Ai, sa)){
                continue;
            }
            for (j = 0; j < nt; j++){
                const coeff_t* Bj = B + (off_b + (uint64_t)j) * sb;
                ndir_t d;
                if (dnt2_is_zero(Bj, sb)){
                    continue;
                }
                d = dnt2_prod_idx(&pair, k, s, i, t, j, dhl);
                (void)work;
                oti_dgemm(transA, transB, (int)m, (int)n, (int)ninner,
                          alpha, Ai, lda, Bj, ldb, 1.0, Rp + (uint64_t)d * sr, ldc);
            }
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Accumulates alpha * sum_{s in [max(alo, p-bhi)..min(ahi, p-blo)]} A_s * diag(w_{p-s}) into Rp
// where A is m x n and w is length n (columns scaled).
static void dnt2_mul_diag_order_acc(const coeff_t* A, ord_t alo, ord_t ahi,
                                    const coeff_t* W, ord_t wlo, ord_t whi,
                                    bases_t k, ord_t p, uint64_t m, uint64_t n,
                                    double alpha, coeff_t* Rp, dhelpl_t dhl){

    ord_t s_lo, s_hi, s;
    uint64_t sa = m * n;

    if (m == 0 || n == 0){
        return;
    }

    s_lo = (p > whi) ? (ord_t)(p - whi) : 0;
    if (alo > s_lo){ s_lo = alo; }
    s_hi = (p > wlo) ? (ord_t)(p - wlo) : 0;
    if (ahi < s_hi){ s_hi = ahi; }
    if (s_lo > s_hi){
        return;
    }

    for (s = s_lo; s <= s_hi; s++){
        ord_t t = (ord_t)(p - s);
        ndir_t ns = dnt2_ord_ndir(k, s);
        ndir_t nt = dnt2_ord_ndir(k, t);
        uint64_t off_a = dnt2_ord_off(k, s);
        uint64_t off_w = dnt2_ord_off(k, t);
        sshelp_pair_t pair = { NULL, 0, 0 };
        ndir_t i, j;

        if (s > 0 && t > 0){
            pair = sshelp_get_pair(k, s, t, dhl);
        }

        for (i = 0; i < ns; i++){
            const coeff_t* Ai = A + (off_a + (uint64_t)i) * sa;
            if (dnt2_is_zero(Ai, sa)){
                continue;
            }
            for (j = 0; j < nt; j++){
                const coeff_t* Wj = W + (off_w + (uint64_t)j) * n;
                coeff_t* Rd;
                uint64_t r, c;
                if (dnt2_is_zero(Wj, n)){
                    continue;
                }
                Rd = Rp + (uint64_t)dnt2_prod_idx(&pair, k, s, i, t, j, dhl) * sa;
                for (c = 0; c < n; c++){
                    double sc = alpha * Wj[c];
                    if (sc == 0.0){
                        continue;
                    }
                    for (r = 0; r < m; r++){
                        Rd[c * m + r] += sc * Ai[c * m + r];
                    }
                }
            }
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Safe checked allocation helper for raw-block scratch buffers.
static int dnt2_alloc(uint64_t nreals, coeff_t** out){

    *out = NULL;

    if (nreals == 0){
        return OTI_OK;
    }
    if (nreals > SIZE_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }
    if (dnsm_budget(nreals) != DN_OK){
        return OTI_ERR_MEMORY;
    }

    *out = (coeff_t*)calloc((size_t)nreals, sizeof(coeff_t));

    return (*out != NULL) ? OTI_OK : OTI_ERR_MEMORY;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void dnt2_symmetrize_f(coeff_t* a, uint64_t n, int32_t lower){

    uint64_t i, j;

    for (j = 0; j < n; j++){
        for (i = j + 1; i < n; i++){
            if (lower){
                a[i * n + j] = a[j * n + i];
            } else {
                a[j * n + i] = a[i * n + j];
            }
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnt2_lapack_status(int info){

    if (info == 0){
        return OTI_OK;
    }
    if (info == INT_MIN){
        return OTI_ERR_BACKEND;
    }
    if (info < 0){
        return OTI_ERR_ARGUMENT;
    }

    return OTI_ERR_CONVERGE;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                           oti_soa_eigh_core (2025_IJNME.pdf)
// *******************************************************************************************************
int oti_soa_eigh_core(const coeff_t* A, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                      int32_t lower, int32_t eigvals_only, double tol,
                      coeff_t* W, coeff_t* V, dhelpl_t dhl){

    uint64_t nn = n * n, nblocks, max_np = 1;
    coeff_t *Vbuf = NULL, *A0 = NULL, *work = NULL, *R_eig = NULL, *R_orth = NULL;
    coeff_t *E = NULL, *C = NULL;
    int *iwork = NULL;
    double wq = 0.0;
    int iw_q = 0, lwork = 1, liwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (n == 0){
        return OTI_OK;
    }
    if (!oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    if (act_A > trc){ act_A = trc; }
    nblocks = 1u + (uint64_t)sshelp_ndir_total(k, trc);

    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p);
        if ((uint64_t)np > max_np){ max_np = (uint64_t)np; }
    }

    /* Use caller's V buffer when provided, else allocate temporary Vbuf for higher orders. */
    if (eigvals_only && trc > 0 && act_A > 0){
        st = dnt2_alloc(nblocks * nn, &Vbuf);
        if (st != OTI_OK){ return st; }
        V = Vbuf;
    } else if (!eigvals_only){
        memset(V, 0, (size_t)(nblocks * nn) * sizeof(coeff_t));
    }
    memset(W, 0, (size_t)(nblocks * n) * sizeof(coeff_t));

    /* Step I: Order-0 real symmetric eigendecomposition. */
    st = dnt2_alloc(nn, &A0);
    if (st != OTI_OK){ goto cleanup; }
    memcpy(A0, A, (size_t)nn * sizeof(coeff_t));
    dnt2_symmetrize_f(A0, n, lower);

    oti_dsyevd('V', 'L', (int)n, A0, (int)n, W, &wq, -1, &iw_q, -1, &info);
    st = dnt2_lapack_status(info);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    liwork = iw_q > 1 ? iw_q : 1;
    if (st == OTI_OK){
        st = dnt2_alloc((uint64_t)lwork, &work);
    }
    if (st == OTI_OK){
        iwork = (int*)malloc((size_t)liwork * sizeof(int));
        if (iwork == NULL){ st = OTI_ERR_MEMORY; }
    }
    if (st == OTI_OK){
        oti_dsyevd('V', 'L', (int)n, A0, (int)n, W, work, lwork, iwork, liwork, &info);
        st = dnt2_lapack_status(info);
    }
    if (st != OTI_OK){ goto cleanup; }

    if (V != NULL){
        memcpy(V, A0, (size_t)nn * sizeof(coeff_t));
    }

    if (act_A == 0 || trc == 0 || k == 0){
        goto cleanup;
    }

    /* Repeated-eigenvalue guard (degenerate subspace deferred). */
    {
        double wmax = 1.0, thresh;
        uint64_t i;
        for (i = 0; i < n; i++){
            double a = fabs(W[i]);
            if (a > wmax){ wmax = a; }
        }
        thresh = (tol < 0.0) ? (1e-12 * wmax) : tol;
        for (i = 0; i + 1 < n; i++){
            if (fabs(W[i + 1] - W[i]) <= thresh){
                st = (int)(i + 1);
                goto cleanup;
            }
        }
    }

    /* Step III: Order-by-order HYPAD residual lifting in the real V_0 eigenbasis. */
    st = dnt2_alloc(max_np * nn, &R_eig);
    if (st == OTI_OK){ st = dnt2_alloc(max_np * nn, &R_orth); }
    if (st == OTI_OK){ st = dnt2_alloc(nn, &E); }
    if (st == OTI_OK){ st = dnt2_alloc(nn, &C); }
    if (st != OTI_OK){ goto cleanup; }

    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p), d;
        uint64_t off_p = dnt2_ord_off(k, p);

        memset(R_eig, 0, (size_t)((uint64_t)np * nn) * sizeof(coeff_t));
        memset(R_orth, 0, (size_t)((uint64_t)np * nn) * sizeof(coeff_t));

        /* R_eig = sum_{s=1..min(p,act_A)} A_s V_{p-s} - sum_{s=1..p-1} V_{p-s} diag(W_s) */
        st = dnt2_mat_order_acc('N', 'N', A, 1, act_A, V, 0, (ord_t)(p - 1),
                                k, p, n, n, n, 1.0, R_eig, NULL, dhl);
        if (st != OTI_OK){ goto cleanup; }

        if (p >= 2){
            dnt2_mul_diag_order_acc(V, 1, (ord_t)(p - 1), W, 1, (ord_t)(p - 1),
                                    k, p, n, n, -1.0, R_eig, dhl);
            /* R_orth = sum_{s=1..p-1} V_s^T V_{p-s} */
            st = dnt2_mat_order_acc('T', 'N', V, 1, (ord_t)(p - 1), V, 1, (ord_t)(p - 1),
                                    k, p, n, n, n, 1.0, R_orth, NULL, dhl);
            if (st != OTI_OK){ goto cleanup; }
        }

        for (d = 0; d < np; d++){
            const coeff_t* Rd = R_eig + (uint64_t)d * nn;
            const coeff_t* Sd = R_orth + (uint64_t)d * nn;
            coeff_t* Wd = W + (off_p + (uint64_t)d) * n;
            coeff_t* Vd = V + (off_p + (uint64_t)d) * nn;
            uint64_t i, j;

            /* E = V_0^T * Rd */
            oti_dgemm('T', 'N', (int)n, (int)n, (int)n, 1.0, V, (int)n, Rd, (int)n, 0.0, E, (int)n);

            for (i = 0; i < n; i++){
                Wd[i] = E[i * n + i];
                C[i * n + i] = -0.5 * Sd[i * n + i];
                for (j = 0; j < n; j++){
                    if (i != j){
                        C[j * n + i] = E[j * n + i] / (W[j] - W[i]);
                    }
                }
            }

            /* Vd = V_0 * C */
            oti_dgemm('N', 'N', (int)n, (int)n, (int)n, 1.0, V, (int)n, C, (int)n, 0.0, Vd, (int)n);
        }
    }

cleanup:
    free(C);
    free(E);
    free(R_orth);
    free(R_eig);
    free(iwork);
    free(work);
    free(A0);
    free(Vbuf);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                    oti_soa_geigh_core (2025_IJNME.pdf Eqs. 10-12)
// *******************************************************************************************************
int oti_soa_geigh_core(const coeff_t* K, const coeff_t* M, uint64_t n, bases_t k, ord_t trc,
                       ord_t act_K, ord_t act_M, int32_t lower,
                       const int64_t* subset_idx, int64_t n_subset, int32_t eigvals_only,
                       double tol, coeff_t* W, coeff_t* V, dhelpl_t dhl){

    uint64_t nn = n * n, nq, np_max = 1, nblocks, n1 = n + 1;
    uint64_t i, j, q;
    coeff_t *K0 = NULL, *M0 = NULL, *W_all = NULL, *work = NULL;
    coeff_t *Vbuf = NULL, *MV = NULL, *T_lu = NULL, *RHS = NULL;
    coeff_t *MV_part = NULL, *R_gep = NULL, *R_norm = NULL, *V0tMV = NULL;
    int *iwork = NULL, *ipiv_all = NULL;
    double wq = 0.0;
    int iw_q = 0, lwork = 1, liwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (n == 0){
        return OTI_OK;
    }
    if (subset_idx != NULL){
        if (n_subset < 0 || (uint64_t)n_subset > n){
            return OTI_ERR_INDEX;
        }
        nq = (uint64_t)n_subset;
        if (nq == 0){
            return OTI_OK;
        }
        for (q = 0; q < nq; q++){
            if (subset_idx[q] < 0 || (uint64_t)subset_idx[q] >= n){
                return OTI_ERR_INDEX;
            }
        }
    } else {
        nq = n;
    }

    if (!oti_lapack_fits(n1)){
        return OTI_ERR_SIZE;
    }

    if (act_K > trc){ act_K = trc; }
    if (act_M > trc){ act_M = trc; }
    nblocks = 1u + (uint64_t)sshelp_ndir_total(k, trc);

    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p);
        if ((uint64_t)np > np_max){ np_max = (uint64_t)np; }
    }
    if (!oti_lapack_fits(np_max)){
        return OTI_ERR_SIZE;
    }

    if (eigvals_only && trc > 0 && (act_K > 0 || act_M > 0)){
        st = dnt2_alloc(nblocks * n * nq, &Vbuf);
        if (st != OTI_OK){ return st; }
        V = Vbuf;
    } else if (!eigvals_only){
        memset(V, 0, (size_t)(nblocks * n * nq) * sizeof(coeff_t));
    }
    memset(W, 0, (size_t)(nblocks * nq) * sizeof(coeff_t));

    /* Step I: Real generalized symmetric eigenproblem via Cholesky of M0. */
    st = dnt2_alloc(nn, &K0);
    if (st == OTI_OK){ st = dnt2_alloc(nn, &M0); }
    if (st == OTI_OK){ st = dnt2_alloc(n, &W_all); }
    if (st != OTI_OK){ goto cleanup; }

    memcpy(K0, K, (size_t)nn * sizeof(coeff_t));
    memcpy(M0, M, (size_t)nn * sizeof(coeff_t));
    dnt2_symmetrize_f(K0, n, lower);
    dnt2_symmetrize_f(M0, n, lower);

    oti_dpotrf('L', (int)n, M0, (int)n, &info);
    if (info > 0){ st = OTI_ERR_NOTPD; goto cleanup; }
    if (info < 0){ st = OTI_ERR_ARGUMENT; goto cleanup; }

    /* Transform K0 -> C = L^{-1} K0 L^{-T} */
    oti_dtrsm('L', 'L', 'N', 'N', (int)n, (int)n, 1.0, M0, (int)n, K0, (int)n);
    oti_dtrsm('R', 'L', 'T', 'N', (int)n, (int)n, 1.0, M0, (int)n, K0, (int)n);
    for (j = 0; j < n; j++){
        for (i = j + 1; i < n; i++){
            double avg = 0.5 * (K0[j * n + i] + K0[i * n + j]);
            K0[j * n + i] = avg;
            K0[i * n + j] = avg;
        }
    }

    oti_dsyevd('V', 'L', (int)n, K0, (int)n, W_all, &wq, -1, &iw_q, -1, &info);
    st = dnt2_lapack_status(info);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    liwork = iw_q > 1 ? iw_q : 1;
    if (st == OTI_OK){ st = dnt2_alloc((uint64_t)lwork, &work); }
    if (st == OTI_OK){
        iwork = (int*)malloc((size_t)liwork * sizeof(int));
        if (iwork == NULL){ st = OTI_ERR_MEMORY; }
    }
    if (st == OTI_OK){
        oti_dsyevd('V', 'L', (int)n, K0, (int)n, W_all, work, lwork, iwork, liwork, &info);
        st = dnt2_lapack_status(info);
    }
    if (st != OTI_OK){ goto cleanup; }

    /* Back-transform V_all = L^{-T} Y */
    oti_dtrsm('L', 'L', 'T', 'N', (int)n, (int)n, 1.0, M0, (int)n, K0, (int)n);

    /* Extract requested modes */
    for (q = 0; q < nq; q++){
        uint64_t idx = (subset_idx != NULL) ? (uint64_t)subset_idx[q] : q;
        W[q] = W_all[idx];
        if (V != NULL){
            memcpy(V + q * n, K0 + idx * n, (size_t)n * sizeof(coeff_t));
        }
    }

    if ((act_K == 0 && act_M == 0) || trc == 0 || k == 0){
        goto cleanup;
    }

    /* Repeated-eigenvalue guard on requested modes against full spectrum. */
    {
        double wmax = 1.0, thresh;
        for (i = 0; i < n; i++){
            double a = fabs(W_all[i]);
            if (a > wmax){ wmax = a; }
        }
        thresh = (tol < 0.0) ? (1e-12 * wmax) : tol;
        for (q = 0; q < nq; q++){
            uint64_t idx = (subset_idx != NULL) ? (uint64_t)subset_idx[q] : q;
            if (idx > 0 && fabs(W_all[idx] - W_all[idx - 1]) <= thresh){
                st = (int)(q + 1);
                goto cleanup;
            }
            if (idx + 1 < n && fabs(W_all[idx + 1] - W_all[idx]) <= thresh){
                st = (int)(q + 1);
                goto cleanup;
            }
        }
    }

    /* Restore symmetrized real K0 and M0 for bordered tangent assembly (Eq. 12). */
    memcpy(K0, K, (size_t)nn * sizeof(coeff_t));
    memcpy(M0, M, (size_t)nn * sizeof(coeff_t));
    dnt2_symmetrize_f(K0, n, lower);
    dnt2_symmetrize_f(M0, n, lower);

    /* Step II: Assemble and LU-factor one (n+1)x(n+1) real tangent T_q per mode q. */
    st = dnt2_alloc(nq * n1 * n1, &T_lu);
    if (st == OTI_OK){
        ipiv_all = (int*)malloc((size_t)(nq * n1) * sizeof(int));
        if (ipiv_all == NULL){ st = OTI_ERR_MEMORY; }
    }
    if (st == OTI_OK){ st = dnt2_alloc(nblocks * n * nq, &MV); }
    if (st == OTI_OK){ st = dnt2_alloc(np_max * n * nq, &MV_part); }
    if (st == OTI_OK){ st = dnt2_alloc(np_max * n * nq, &R_gep); }
    if (st == OTI_OK){ st = dnt2_alloc(np_max * nq, &R_norm); }
    if (st == OTI_OK){ st = dnt2_alloc(n * nq, &V0tMV); }
    if (st == OTI_OK){ st = dnt2_alloc(n1 * np_max, &RHS); }
    if (st != OTI_OK){ goto cleanup; }

    /* MV_0 = M_0 * V_0 */
    oti_dgemm('N', 'N', (int)n, (int)nq, (int)n, 1.0, M0, (int)n, V, (int)n, 0.0, MV, (int)n);

    for (q = 0; q < nq; q++){
        coeff_t* Tq = T_lu + q * n1 * n1;
        const coeff_t* Mphi = MV + q * n;
        double lam = W[q];

        for (j = 0; j < n; j++){
            for (i = 0; i < n; i++){
                Tq[j * n1 + i] = K0[j * n + i] - lam * M0[j * n + i];
            }
            Tq[j * n1 + n] = Mphi[j];
        }
        for (i = 0; i < n; i++){
            Tq[n * n1 + i] = -Mphi[i];
        }
        Tq[n * n1 + n] = 0.0;

        oti_dgetrf((int)n1, (int)n1, Tq, (int)n1, ipiv_all + q * n1, &info);
        if (info > 0){ st = info; goto cleanup; }
        if (info < 0){ st = OTI_ERR_ARGUMENT; goto cleanup; }
    }

    /* Step III: Order-by-order lifting (p = 1..trc). */
    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p), d;
        uint64_t off_p = dnt2_ord_off(k, p);
        uint64_t msz = n * nq;

        memset(MV_part, 0, (size_t)((uint64_t)np * msz) * sizeof(coeff_t));
        memset(R_gep, 0, (size_t)((uint64_t)np * msz) * sizeof(coeff_t));
        memset(R_norm, 0, (size_t)((uint64_t)np * nq) * sizeof(coeff_t));

        /* MV_part = sum_{s=1..min(p, act_M)} M_s * V_{p-s} */
        if (act_M > 0){
            st = dnt2_mat_order_acc('N', 'N', M, 1, act_M, V, 0, (ord_t)(p - 1),
                                    k, p, n, n, nq, 1.0, MV_part, NULL, dhl);
            if (st != OTI_OK){ goto cleanup; }
        }
        /* R_gep = sum_{s=1..min(p, act_K)} K_s * V_{p-s} - MV_part * diag(W_0) - sum_{s=1..p-1} MV_{p-s} * diag(W_s) */
        if (act_K > 0){
            st = dnt2_mat_order_acc('N', 'N', K, 1, act_K, V, 0, (ord_t)(p - 1),
                                    k, p, n, n, nq, 1.0, R_gep, NULL, dhl);
            if (st != OTI_OK){ goto cleanup; }
        }
        for (d = 0; d < np; d++){
            const coeff_t* MPd = MV_part + (uint64_t)d * msz;
            coeff_t* Rgd = R_gep + (uint64_t)d * msz;
            for (q = 0; q < nq; q++){
                double lam = W[q];
                for (i = 0; i < n; i++){
                    Rgd[q * n + i] -= lam * MPd[q * n + i];
                }
            }
        }
        if (p >= 2){
            dnt2_mul_diag_order_acc(MV, 1, (ord_t)(p - 1), W, 1, (ord_t)(p - 1),
                                    k, p, n, nq, -1.0, R_gep, dhl);
        }

        /* R_norm_p[d][q] = 0.5 * (V_0^T MV_part[d])_{qq} + 0.5 * sum_{s=1..p-1} (V_s^T MV_{p-s})_{qq} */
        for (d = 0; d < np; d++){
            const coeff_t* MPd = MV_part + (uint64_t)d * msz;
            coeff_t* Rnd = R_norm + (uint64_t)d * nq;
            for (q = 0; q < nq; q++){
                double dot = 0.0;
                for (i = 0; i < n; i++){
                    dot += V[q * n + i] * MPd[q * n + i];
                }
                Rnd[q] += 0.5 * dot;
            }
        }
        if (p >= 2){
            ord_t s;
            for (s = 1; s <= (ord_t)(p - 1); s++){
                ord_t t = (ord_t)(p - s);
                ndir_t ns = dnt2_ord_ndir(k, s);
                ndir_t nt = dnt2_ord_ndir(k, t);
                uint64_t offs = dnt2_ord_off(k, s);
                uint64_t offt = dnt2_ord_off(k, t);
                sshelp_pair_t pair = sshelp_get_pair(k, s, t, dhl);
                ndir_t a_i, b_j;
                for (a_i = 0; a_i < ns; a_i++){
                    const coeff_t* Va = V + (offs + (uint64_t)a_i) * msz;
                    if (dnt2_is_zero(Va, msz)){ continue; }
                    for (b_j = 0; b_j < nt; b_j++){
                        const coeff_t* MVb = MV + (offt + (uint64_t)b_j) * msz;
                        ndir_t dd;
                        coeff_t* Rnd;
                        if (dnt2_is_zero(MVb, msz)){ continue; }
                        dd = dnt2_prod_idx(&pair, k, s, a_i, t, b_j, dhl);
                        Rnd = R_norm + (uint64_t)dd * nq;
                        for (q = 0; q < nq; q++){
                            double dot = 0.0;
                            for (i = 0; i < n; i++){
                                dot += Va[q * n + i] * MVb[q * n + i];
                            }
                            Rnd[q] += 0.5 * dot;
                        }
                    }
                }
            }
        }

        /* Solve T_q * U = -RHS for each mode q with one multi-RHS dgetrs over all order-p dirs. */
        for (q = 0; q < nq; q++){
            const coeff_t* Tq = T_lu + q * n1 * n1;
            const int* ipiv = ipiv_all + q * n1;

            for (d = 0; d < np; d++){
                const coeff_t* Rgd = R_gep + (uint64_t)d * msz + q * n;
                coeff_t* col = RHS + (uint64_t)d * n1;
                for (i = 0; i < n; i++){
                    col[i] = -Rgd[i];
                }
                col[n] = -R_norm[(uint64_t)d * nq + q];
            }

            oti_dgetrs('N', (int)n1, (int)np, Tq, (int)n1, ipiv, RHS, (int)n1, &info);
            if (info != 0){
                st = (info < 0) ? OTI_ERR_ARGUMENT : info;
                goto cleanup;
            }

            for (d = 0; d < np; d++){
                const coeff_t* col = RHS + (uint64_t)d * n1;
                coeff_t* Vdq = V + (off_p + (uint64_t)d) * msz + q * n;
                memcpy(Vdq, col, (size_t)n * sizeof(coeff_t));
                W[(off_p + (uint64_t)d) * nq + q] = col[n];
            }
        }

        /* Update MV_p = MV_part_p + M_0 * V_p for higher orders. */
        if (p < trc){
            coeff_t* MVp = MV + off_p * msz;
            memcpy(MVp, MV_part, (size_t)((uint64_t)np * msz) * sizeof(coeff_t));
            for (d = 0; d < np; d++){
                const coeff_t* Vd = V + (off_p + (uint64_t)d) * msz;
                coeff_t* MVd = MVp + (uint64_t)d * msz;
                oti_dgemm('N', 'N', (int)n, (int)nq, (int)n, 1.0, M0, (int)n, Vd, (int)n,
                          1.0, MVd, (int)n);
            }
        }
    }

cleanup:
    free(RHS);
    free(V0tMV);
    free(R_norm);
    free(R_gep);
    free(MV_part);
    free(MV);
    free(ipiv_all);
    free(T_lu);
    free(iwork);
    free(work);
    free(W_all);
    free(M0);
    free(K0);
    free(Vbuf);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                           oti_soa_qr_core (reduced QR, m >= n or m < n)
// *******************************************************************************************************
int oti_soa_qr_core(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                    double tol, coeff_t* Q, coeff_t* R, dhelpl_t dhl){

    uint64_t r = (m < n) ? m : n;
    uint64_t sq = m * r, sr = r * n, sa = m * n, rr = r * r;
    uint64_t nblocks, np_max = 1, i, j;
    coeff_t *af = NULL, *tau = NULL, *work = NULL;
    coeff_t *F = NULL, *S = NULL, *QtF = NULL, *W = NULL, *X = NULL, *Fperp = NULL;
    double wq = 0.0;
    int lwork_q = 1, lwork_g = 1, lwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (m == 0 || n == 0){
        return OTI_OK;
    }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    if (act_A > trc){ act_A = trc; }
    nblocks = 1u + (uint64_t)sshelp_ndir_total(k, trc);
    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p);
        if ((uint64_t)np > np_max){ np_max = (uint64_t)np; }
    }

    memset(Q, 0, (size_t)(nblocks * sq) * sizeof(coeff_t));
    memset(R, 0, (size_t)(nblocks * sr) * sizeof(coeff_t));

    /* Step I: Order-0 reduced QR. */
    st = dnt2_alloc(sa + r, &af);
    if (st != OTI_OK){ goto cleanup; }
    tau = af + sa;
    memcpy(af, A, (size_t)sa * sizeof(coeff_t));

    oti_dgeqrf((int)m, (int)n, af, (int)m, tau, &wq, -1, &info);
    st = dnt2_lapack_status(info);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_q) != OTI_OK){ st = OTI_ERR_SIZE; }
    if (st == OTI_OK){
        wq = 0.0;
        oti_dorgqr((int)m, (int)r, (int)r, af, (int)m, tau, &wq, -1, &info);
        st = dnt2_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_g) != OTI_OK){ st = OTI_ERR_SIZE; }
    }
    lwork = lwork_q > lwork_g ? lwork_q : lwork_g;
    if (st == OTI_OK){ st = dnt2_alloc((uint64_t)lwork, &work); }
    if (st != OTI_OK){ goto cleanup; }

    oti_dgeqrf((int)m, (int)n, af, (int)m, tau, work, lwork, &info);
    st = dnt2_lapack_status(info);
    if (st != OTI_OK){ goto cleanup; }

    for (j = 0; j < n; j++){
        for (i = 0; i < r; i++){
            R[j * r + i] = (i <= j) ? af[j * m + i] : 0.0;
        }
    }

    oti_dorgqr((int)m, (int)r, (int)r, af, (int)m, tau, work, lwork, &info);
    st = dnt2_lapack_status(info);
    if (st != OTI_OK){ goto cleanup; }
    memcpy(Q, af, (size_t)sq * sizeof(coeff_t));

    if (act_A == 0 || trc == 0 || k == 0){
        goto cleanup;
    }

    /* Full-rank guard on R0(i,i). */
    {
        double rmax = 1.0, thresh;
        for (i = 0; i < r; i++){
            double a = fabs(R[i * r + i]);
            if (a > rmax){ rmax = a; }
        }
        thresh = (tol < 0.0) ? (1e-12 * rmax) : tol;
        for (i = 0; i < r; i++){
            if (fabs(R[i * r + i]) <= thresh){
                st = (int)(i + 1);
                goto cleanup;
            }
        }
    }

    st = dnt2_alloc(np_max * sa, &F);
    if (st == OTI_OK){ st = dnt2_alloc(np_max * rr, &S); }
    if (st == OTI_OK){ st = dnt2_alloc(sr, &QtF); }
    if (st == OTI_OK){ st = dnt2_alloc(rr, &W); }
    if (st == OTI_OK){ st = dnt2_alloc(rr, &X); }
    if (st == OTI_OK && m > r){ st = dnt2_alloc(sq, &Fperp); }
    if (st != OTI_OK){ goto cleanup; }

    /* Step III: Order-by-order lifting. */
    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p), d;
        uint64_t off_p = dnt2_ord_off(k, p);

        memset(F, 0, (size_t)((uint64_t)np * sa) * sizeof(coeff_t));
        memset(S, 0, (size_t)((uint64_t)np * rr) * sizeof(coeff_t));

        if (p <= act_A){
            uint64_t ao = off_p * sa;
            for (i = 0; i < (uint64_t)np * sa; i++){
                F[i] = -A[ao + i];
            }
        }
        if (p >= 2){
            st = dnt2_mat_order_acc('N', 'N', Q, 1, (ord_t)(p - 1), R, 1, (ord_t)(p - 1),
                                    k, p, m, r, n, 1.0, F, NULL, dhl);
            if (st != OTI_OK){ goto cleanup; }
            st = dnt2_mat_order_acc('T', 'N', Q, 1, (ord_t)(p - 1), Q, 1, (ord_t)(p - 1),
                                    k, p, r, m, r, 1.0, S, NULL, dhl);
            if (st != OTI_OK){ goto cleanup; }
        }

        for (d = 0; d < np; d++){
            const coeff_t* Fd = F + (uint64_t)d * sa;
            const coeff_t* Sd = S + (uint64_t)d * rr;
            coeff_t* Qd = Q + (off_p + (uint64_t)d) * sq;
            coeff_t* Rd = R + (off_p + (uint64_t)d) * sr;

            /* QtF = Q0^T * Fd (r x n) */
            oti_dgemm('T', 'N', (int)r, (int)n, (int)m, 1.0, Q, (int)m, Fd, (int)m, 0.0, QtF, (int)r);

            /* W = -QtF[:, :r] * R0[:, :r]^{-1} */
            for (j = 0; j < r; j++){
                for (i = 0; i < r; i++){
                    W[j * r + i] = -QtF[j * r + i];
                }
            }
            oti_dtrsm('R', 'U', 'N', 'N', (int)r, (int)r, 1.0, R, (int)r, W, (int)r);

            /* X: tril from W, diag = -0.5*diag(S), triu = -S - X^T */
            for (j = 0; j < r; j++){
                X[j * r + j] = -0.5 * Sd[j * r + j];
                for (i = j + 1; i < r; i++){
                    X[j * r + i] = W[j * r + i];
                }
            }
            for (j = 0; j < r; j++){
                for (i = 0; i < j; i++){
                    X[j * r + i] = -Sd[j * r + i] - X[i * r + j];
                }
            }

            /* Rd = -QtF - X * R0 (upper triangle for i <= j, 0 below) */
            for (i = 0; i < sr; i++){
                Rd[i] = -QtF[i];
            }
            oti_dgemm('N', 'N', (int)r, (int)n, (int)r, -1.0, X, (int)r, R, (int)r, 1.0, Rd, (int)r);
            for (j = 0; j < n; j++){
                for (i = j + 1; i < r; i++){
                    Rd[j * r + i] = 0.0;
                }
            }

            /* Qd = Q0 * X + Q_perp (where Q_perp = -(I - Q0 Q0^T) Fd[:, :r] R01^{-1}) */
            oti_dgemm('N', 'N', (int)m, (int)r, (int)r, 1.0, Q, (int)m, X, (int)r, 0.0, Qd, (int)m);
            if (m > r){
                memcpy(Fperp, Fd, (size_t)sq * sizeof(coeff_t));
                oti_dgemm('N', 'N', (int)m, (int)r, (int)r, -1.0, Q, (int)m, QtF, (int)r,
                          1.0, Fperp, (int)m);
                oti_dtrsm('R', 'U', 'N', 'N', (int)m, (int)r, -1.0, R, (int)r, Fperp, (int)m);
                for (i = 0; i < sq; i++){
                    Qd[i] += Fperp[i];
                }
            }
        }
    }

cleanup:
    free(Fperp);
    free(X);
    free(W);
    free(QtF);
    free(S);
    free(F);
    free(work);
    free(af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                      oti_soa_lstsq_core (full-rank KKT residuals)
// *******************************************************************************************************
int oti_soa_lstsq_core(const coeff_t* A, const coeff_t* b, uint64_t m, uint64_t n, uint64_t nrhs,
                       bases_t k, ord_t trc, ord_t act_A, ord_t act_b, double tol,
                       coeff_t* X, dhelpl_t dhl){

    uint64_t nblocks, np_max = 1, i, j;
    coeff_t *Q0 = NULL, *R0 = NULL, *tau = NULL, *work = NULL;
    coeff_t *rho = NULL, *y = NULL, *r1 = NULL, *r2 = NULL, *rhs = NULL;
    double wq = 0.0;
    int lwork_q = 1, lwork_g = 1, lwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (m == 0 || n == 0 || nrhs == 0){
        return OTI_OK;
    }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(n) || !oti_lapack_fits(nrhs)){
        return OTI_ERR_SIZE;
    }

    if (act_A > trc){ act_A = trc; }
    if (act_b > trc){ act_b = trc; }
    nblocks = 1u + (uint64_t)sshelp_ndir_total(k, trc);
    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p);
        if ((uint64_t)np > np_max){ np_max = (uint64_t)np; }
    }
    memset(X, 0, (size_t)(nblocks * n * nrhs) * sizeof(coeff_t));

    if (m >= n){
        /* Overdetermined / square: A0 = Q0 R0, R0 x = Q0^T b, rho = A x - b, A^T rho = 0. */
        uint64_t sq = m * n, sr = n * n, sb = m * nrhs, sx = n * nrhs;
        st = dnt2_alloc(sq, &Q0);
        if (st == OTI_OK){ st = dnt2_alloc(sr, &R0); }
        if (st == OTI_OK){ st = dnt2_alloc(n, &tau); }
        if (st != OTI_OK){ goto cleanup; }
        memcpy(Q0, A, (size_t)sq * sizeof(coeff_t));

        oti_dgeqrf((int)m, (int)n, Q0, (int)m, tau, &wq, -1, &info);
        st = dnt2_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_q) != OTI_OK){ st = OTI_ERR_SIZE; }
        if (st == OTI_OK){
            wq = 0.0;
            oti_dorgqr((int)m, (int)n, (int)n, Q0, (int)m, tau, &wq, -1, &info);
            st = dnt2_lapack_status(info);
            if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_g) != OTI_OK){ st = OTI_ERR_SIZE; }
        }
        lwork = lwork_q > lwork_g ? lwork_q : lwork_g;
        if (st == OTI_OK){ st = dnt2_alloc((uint64_t)lwork, &work); }
        if (st != OTI_OK){ goto cleanup; }

        oti_dgeqrf((int)m, (int)n, Q0, (int)m, tau, work, lwork, &info);
        st = dnt2_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }
        for (j = 0; j < n; j++){
            for (i = 0; i <= j; i++){ R0[j * n + i] = Q0[j * m + i]; }
        }
        {
            double rmax = 1.0, thresh;
            for (i = 0; i < n; i++){
                double a = fabs(R0[i * n + i]);
                if (a > rmax){ rmax = a; }
            }
            thresh = (tol < 0.0) ? (1e-12 * rmax) : tol;
            for (i = 0; i < n; i++){
                if (fabs(R0[i * n + i]) <= thresh){ st = (int)(i + 1); goto cleanup; }
            }
        }
        oti_dorgqr((int)m, (int)n, (int)n, Q0, (int)m, tau, work, lwork, &info);
        st = dnt2_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }

        /* Order-0: X0 = R0^{-1} Q0^T b0 */
        oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, 1.0, Q0, (int)m, b, (int)m, 0.0, X, (int)n);
        oti_dtrsm('L', 'U', 'N', 'N', (int)n, (int)nrhs, 1.0, R0, (int)n, X, (int)n);

        if ((act_A == 0 && act_b == 0) || trc == 0 || k == 0){ goto cleanup; }

        st = dnt2_alloc(nblocks * sb, &rho);
        if (st == OTI_OK){ st = dnt2_alloc(np_max * sb, &r1); }
        if (st == OTI_OK){ st = dnt2_alloc(np_max * sx, &r2); }
        if (st == OTI_OK){ st = dnt2_alloc(sx, &rhs); }
        if (st != OTI_OK){ goto cleanup; }

        /* rho0 = A0 * X0 - b0 */
        for (i = 0; i < sb; i++){ rho[i] = -b[i]; }
        oti_dgemm('N', 'N', (int)m, (int)nrhs, (int)n, 1.0, A, (int)m, X, (int)n, 1.0, rho, (int)m);

        for (p = 1; p <= trc; p++){
            ndir_t np = sshelp_ndir_order(k, p), d;
            uint64_t off_p = dnt2_ord_off(k, p);

            memset(r1, 0, (size_t)((uint64_t)np * sb) * sizeof(coeff_t));
            memset(r2, 0, (size_t)((uint64_t)np * sx) * sizeof(coeff_t));

            if (p <= act_b){
                uint64_t bo = off_p * sb;
                for (i = 0; i < (uint64_t)np * sb; i++){ r1[i] = -b[bo + i]; }
            }
            if (act_A > 0){
                st = dnt2_mat_order_acc('N', 'N', A, 1, act_A, X, 0, (ord_t)(p - 1),
                                        k, p, m, n, nrhs, 1.0, r1, NULL, dhl);
                if (st == OTI_OK){
                    st = dnt2_mat_order_acc('T', 'N', A, 1, act_A, rho, 0, (ord_t)(p - 1),
                                            k, p, n, m, nrhs, 1.0, r2, NULL, dhl);
                }
                if (st != OTI_OK){ goto cleanup; }
            }

            for (d = 0; d < np; d++){
                const coeff_t* r1d = r1 + (uint64_t)d * sb;
                const coeff_t* r2d = r2 + (uint64_t)d * sx;
                coeff_t* Xd = X + (off_p + (uint64_t)d) * sx;
                coeff_t* rhod = rho + (off_p + (uint64_t)d) * sb;

                /* rhs = R0^{-T} * r2d */
                memcpy(rhs, r2d, (size_t)sx * sizeof(coeff_t));
                oti_dtrsm('L', 'U', 'T', 'N', (int)n, (int)nrhs, 1.0, R0, (int)n, rhs, (int)n);
                /* Xd = -Q0^T r1d - rhs */
                for (i = 0; i < sx; i++){ Xd[i] = -rhs[i]; }
                oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, -1.0, Q0, (int)m, r1d, (int)m,
                          1.0, Xd, (int)n);
                oti_dtrsm('L', 'U', 'N', 'N', (int)n, (int)nrhs, 1.0, R0, (int)n, Xd, (int)n);

                /* rhod = A0 * Xd + r1d */
                memcpy(rhod, r1d, (size_t)sb * sizeof(coeff_t));
                oti_dgemm('N', 'N', (int)m, (int)nrhs, (int)n, 1.0, A, (int)m, Xd, (int)n,
                          1.0, rhod, (int)m);
            }
        }
    } else {
        /* Underdetermined minimum-norm (m < n): KKT A x = b, x = A^T y.
         * QR of A0^T (n x m) -> A0 A0^T = R0^T R0. */
        uint64_t sq = n * m, sr = m * m, sb = m * nrhs, sx = n * nrhs;
        st = dnt2_alloc(sq, &Q0);
        if (st == OTI_OK){ st = dnt2_alloc(sr, &R0); }
        if (st == OTI_OK){ st = dnt2_alloc(m, &tau); }
        if (st != OTI_OK){ goto cleanup; }
        for (j = 0; j < m; j++){
            for (i = 0; i < n; i++){ Q0[j * n + i] = A[i * m + j]; }
        }
        oti_dgeqrf((int)n, (int)m, Q0, (int)n, tau, &wq, -1, &info);
        st = dnt2_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_q) != OTI_OK){ st = OTI_ERR_SIZE; }
        if (st == OTI_OK){ st = dnt2_alloc((uint64_t)lwork_q, &work); }
        if (st != OTI_OK){ goto cleanup; }
        oti_dgeqrf((int)n, (int)m, Q0, (int)n, tau, work, lwork_q, &info);
        st = dnt2_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }
        for (j = 0; j < m; j++){
            for (i = 0; i <= j; i++){ R0[j * m + i] = Q0[j * n + i]; }
        }
        {
            double rmax = 1.0, thresh;
            for (i = 0; i < m; i++){
                double a = fabs(R0[i * m + i]);
                if (a > rmax){ rmax = a; }
            }
            thresh = (tol < 0.0) ? (1e-12 * rmax) : tol;
            for (i = 0; i < m; i++){
                if (fabs(R0[i * m + i]) <= thresh){ st = (int)(i + 1); goto cleanup; }
            }
        }

        st = dnt2_alloc(nblocks * sb, &y);
        if (st != OTI_OK){ goto cleanup; }
        memcpy(y, b, (size_t)sb * sizeof(coeff_t));
        oti_dtrsm('L', 'U', 'T', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, y, (int)m);
        oti_dtrsm('L', 'U', 'N', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, y, (int)m);
        oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, 1.0, A, (int)m, y, (int)m, 0.0, X, (int)n);

        if ((act_A == 0 && act_b == 0) || trc == 0 || k == 0){ goto cleanup; }

        st = dnt2_alloc(np_max * sb, &r1);
        if (st == OTI_OK){ st = dnt2_alloc(np_max * sx, &r2); }
        if (st == OTI_OK){ st = dnt2_alloc(sb, &rhs); }
        if (st != OTI_OK){ goto cleanup; }

        for (p = 1; p <= trc; p++){
            ndir_t np = sshelp_ndir_order(k, p), d;
            uint64_t off_p = dnt2_ord_off(k, p);

            memset(r1, 0, (size_t)((uint64_t)np * sb) * sizeof(coeff_t));
            memset(r2, 0, (size_t)((uint64_t)np * sx) * sizeof(coeff_t));

            if (p <= act_b){
                uint64_t bo = off_p * sb;
                for (i = 0; i < (uint64_t)np * sb; i++){ r1[i] = -b[bo + i]; }
            }
            if (act_A > 0){
                st = dnt2_mat_order_acc('N', 'N', A, 1, act_A, X, 0, (ord_t)(p - 1),
                                        k, p, m, n, nrhs, 1.0, r1, NULL, dhl);
                if (st == OTI_OK){
                    st = dnt2_mat_order_acc('T', 'N', A, 1, act_A, y, 0, (ord_t)(p - 1),
                                            k, p, n, m, nrhs, -1.0, r2, NULL, dhl);
                }
                if (st != OTI_OK){ goto cleanup; }
            }

            for (d = 0; d < np; d++){
                const coeff_t* r1d = r1 + (uint64_t)d * sb;
                const coeff_t* r2d = r2 + (uint64_t)d * sx;
                coeff_t* yd = y + (off_p + (uint64_t)d) * sb;
                coeff_t* Xd = X + (off_p + (uint64_t)d) * sx;

                /* R0^T R0 yd = A0 r2d - r1d */
                for (i = 0; i < sb; i++){ yd[i] = -r1d[i]; }
                oti_dgemm('N', 'N', (int)m, (int)nrhs, (int)n, 1.0, A, (int)m, r2d, (int)n,
                          1.0, yd, (int)m);
                oti_dtrsm('L', 'U', 'T', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, yd, (int)m);
                oti_dtrsm('L', 'U', 'N', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, yd, (int)m);

                /* Xd = A0^T yd - r2d */
                for (i = 0; i < sx; i++){ Xd[i] = -r2d[i]; }
                oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, 1.0, A, (int)m, yd, (int)m,
                          1.0, Xd, (int)n);
            }
        }
    }

cleanup:
    free(rhs);
    free(r2);
    free(r1);
    free(y);
    free(rho);
    free(work);
    free(tau);
    free(R0);
    free(Q0);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//            oti_soa_svd_core (reduced SVD, decoupled 2x2 residual solves)
// *******************************************************************************************************
static int dnt2_svd_tall(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                         int32_t compute_uv, double tol,
                         coeff_t* U, coeff_t* S, coeff_t* Vt, dhelpl_t dhl){

    uint64_t sa = m * n, sn = n * n, nblocks, np_max = 1, i, j;
    coeff_t *Ubuf = NULL, *Vtbuf = NULL, *af = NULL, *work = NULL;
    coeff_t *US = NULL, *US_part = NULL, *F = NULL, *SU = NULL, *SV = NULL;
    coeff_t *FV = NULL, *UtFV = NULL, *X = NULL, *Y = NULL, *Uperp = NULL;
    int *iwork = NULL, lwork = 1, info = 0, st = OTI_OK;
    double wq = 0.0;
    ord_t p;

    if (n == 0 || m == 0){
        return OTI_OK;
    }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }
    if (act_A > trc){ act_A = trc; }
    nblocks = 1u + (uint64_t)sshelp_ndir_total(k, trc);
    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p);
        if ((uint64_t)np > np_max){ np_max = (uint64_t)np; }
    }

    if (!compute_uv && trc > 0 && act_A > 0){
        st = dnt2_alloc(nblocks * sa, &Ubuf);
        if (st == OTI_OK){ st = dnt2_alloc(nblocks * sn, &Vtbuf); }
        if (st != OTI_OK){ goto cleanup; }
        U = Ubuf;
        Vt = Vtbuf;
    } else if (compute_uv){
        memset(U, 0, (size_t)(nblocks * sa) * sizeof(coeff_t));
        memset(Vt, 0, (size_t)(nblocks * sn) * sizeof(coeff_t));
    }
    memset(S, 0, (size_t)(nblocks * n) * sizeof(coeff_t));

    /* Step I: Order-0 thin SVD. */
    st = dnt2_alloc(sa, &af);
    if (st == OTI_OK){
        iwork = (int*)malloc((size_t)(8 * n) * sizeof(int));
        if (iwork == NULL){ st = OTI_ERR_MEMORY; }
    }
    if (st != OTI_OK){ goto cleanup; }
    memcpy(af, A, (size_t)sa * sizeof(coeff_t));

    {
        char jobz = (U != NULL && Vt != NULL) ? 'S' : 'N';
        coeff_t dum = 0.0;
        oti_dgesdd(jobz, (int)m, (int)n, af, (int)m, S,
                   U != NULL ? U : &dum, (int)(U != NULL ? m : 1),
                   Vt != NULL ? Vt : &dum, (int)(Vt != NULL ? n : 1),
                   &wq, -1, iwork, &info);
        st = dnt2_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){ st = OTI_ERR_SIZE; }
        if (st == OTI_OK){ st = dnt2_alloc((uint64_t)lwork, &work); }
        if (st != OTI_OK){ goto cleanup; }
        oti_dgesdd(jobz, (int)m, (int)n, af, (int)m, S,
                   U != NULL ? U : &dum, (int)(U != NULL ? m : 1),
                   Vt != NULL ? Vt : &dum, (int)(Vt != NULL ? n : 1),
                   work, lwork, iwork, &info);
        st = dnt2_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }
    }

    if (act_A == 0 || trc == 0 || k == 0){
        goto cleanup;
    }

    /* Nonzero and distinct singular-value guard. */
    {
        double smax = (S[0] > 1.0) ? S[0] : 1.0;
        double thresh = (tol < 0.0) ? (1e-12 * smax) : tol;
        for (i = 0; i < n; i++){
            if (S[i] <= thresh){ st = (int)(i + 1); goto cleanup; }
            if (i + 1 < n && fabs(S[i] - S[i + 1]) <= thresh){ st = (int)(i + 1); goto cleanup; }
        }
    }

    st = dnt2_alloc(nblocks * sa, &US);
    if (st == OTI_OK){ st = dnt2_alloc(np_max * sa, &US_part); }
    if (st == OTI_OK){ st = dnt2_alloc(np_max * sa, &F); }
    if (st == OTI_OK){ st = dnt2_alloc(np_max * sn, &SU); }
    if (st == OTI_OK){ st = dnt2_alloc(np_max * sn, &SV); }
    if (st == OTI_OK){ st = dnt2_alloc(sa, &FV); }
    if (st == OTI_OK){ st = dnt2_alloc(sn, &UtFV); }
    if (st == OTI_OK){ st = dnt2_alloc(sn, &X); }
    if (st == OTI_OK){ st = dnt2_alloc(sn, &Y); }
    if (st == OTI_OK && m > n){ st = dnt2_alloc(sa, &Uperp); }
    if (st != OTI_OK){ goto cleanup; }

    /* US_0 = U_0 * diag(S_0) */
    for (j = 0; j < n; j++){
        double sj = S[j];
        for (i = 0; i < m; i++){ US[j * m + i] = U[j * m + i] * sj; }
    }

    for (p = 1; p <= trc; p++){
        ndir_t np = sshelp_ndir_order(k, p), d;
        uint64_t off_p = dnt2_ord_off(k, p);

        memset(US_part, 0, (size_t)((uint64_t)np * sa) * sizeof(coeff_t));
        memset(F, 0, (size_t)((uint64_t)np * sa) * sizeof(coeff_t));
        memset(SU, 0, (size_t)((uint64_t)np * sn) * sizeof(coeff_t));
        memset(SV, 0, (size_t)((uint64_t)np * sn) * sizeof(coeff_t));

        if (p <= act_A){
            uint64_t ao = off_p * sa;
            for (i = 0; i < (uint64_t)np * sa; i++){ F[i] = -A[ao + i]; }
        }
        if (p >= 2){
            dnt2_mul_diag_order_acc(U, 1, (ord_t)(p - 1), S, 1, (ord_t)(p - 1),
                                    k, p, m, n, 1.0, US_part, dhl);
            for (d = 0; d < np; d++){
                oti_dgemm('N', 'N', (int)m, (int)n, (int)n, 1.0, US_part + (uint64_t)d * sa, (int)m,
                          Vt, (int)n, 1.0, F + (uint64_t)d * sa, (int)m);
            }
            st = dnt2_mat_order_acc('N', 'N', US, 1, (ord_t)(p - 1), Vt, 1, (ord_t)(p - 1),
                                    k, p, m, n, n, 1.0, F, NULL, dhl);
            if (st == OTI_OK){
                st = dnt2_mat_order_acc('T', 'N', U, 1, (ord_t)(p - 1), U, 1, (ord_t)(p - 1),
                                        k, p, n, m, n, 1.0, SU, NULL, dhl);
            }
            if (st == OTI_OK){
                st = dnt2_mat_order_acc('N', 'T', Vt, 1, (ord_t)(p - 1), Vt, 1, (ord_t)(p - 1),
                                        k, p, n, n, n, 1.0, SV, NULL, dhl);
            }
            if (st != OTI_OK){ goto cleanup; }
        }

        for (d = 0; d < np; d++){
            const coeff_t* Fd = F + (uint64_t)d * sa;
            const coeff_t* SUd = SU + (uint64_t)d * sn;
            const coeff_t* SVd = SV + (uint64_t)d * sn;
            coeff_t* Ud = U + (off_p + (uint64_t)d) * sa;
            coeff_t* Sd = S + (off_p + (uint64_t)d) * n;
            coeff_t* Vtd = Vt + (off_p + (uint64_t)d) * sn;

            /* FV = Fd * Vt0^T (m x n), UtFV = U0^T * FV (n x n), P = -UtFV */
            oti_dgemm('N', 'T', (int)m, (int)n, (int)n, 1.0, Fd, (int)m, Vt, (int)n, 0.0, FV, (int)m);
            oti_dgemm('T', 'N', (int)n, (int)n, (int)m, 1.0, U, (int)m, FV, (int)m, 0.0, UtFV, (int)n);

            for (i = 0; i < n; i++){
                X[i * n + i] = -0.5 * SUd[i * n + i];
                Y[i * n + i] = -0.5 * SVd[i * n + i];
                Sd[i] = -UtFV[i * n + i] - S[i] * (X[i * n + i] + Y[i * n + i]);
            }
            for (i = 0; i < n; i++){
                for (j = i + 1; j < n; j++){
                    double si = S[i], sj = S[j];
                    double pij = -UtFV[j * n + i];
                    double pji = -UtFV[i * n + j];
                    double alpha = pij + si * SVd[j * n + i];
                    double beta  = pji + si * SUd[j * n + i];
                    double denom = sj * sj - si * si;
                    double xij = (sj * alpha + si * beta) / denom;
                    double yij = (si * alpha + sj * beta) / denom;
                    X[j * n + i] = xij;
                    Y[j * n + i] = yij;
                    X[i * n + j] = -SUd[j * n + i] - xij;
                    Y[i * n + j] = -SVd[j * n + i] - yij;
                }
            }

            /* Ud = U0 * X + U_perp */
            oti_dgemm('N', 'N', (int)m, (int)n, (int)n, 1.0, U, (int)m, X, (int)n, 0.0, Ud, (int)m);
            if (m > n){
                memcpy(Uperp, FV, (size_t)sa * sizeof(coeff_t));
                oti_dgemm('N', 'N', (int)m, (int)n, (int)n, -1.0, U, (int)m, UtFV, (int)n,
                          1.0, Uperp, (int)m);
                for (j = 0; j < n; j++){
                    double inv_s = -1.0 / S[j];
                    for (i = 0; i < m; i++){
                        Ud[j * m + i] += inv_s * Uperp[j * m + i];
                    }
                }
            }

            /* Vtd = (V0 * Y)^T = Y^T * Vt0 */
            oti_dgemm('T', 'N', (int)n, (int)n, (int)n, 1.0, Y, (int)n, Vt, (int)n, 0.0, Vtd, (int)n);

            /* Update US_p = US_part + Ud * diag(S0) + U0 * diag(Sd) */
            if (p < trc){
                coeff_t* USd = US + (off_p + (uint64_t)d) * sa;
                const coeff_t* UPd = US_part + (uint64_t)d * sa;
                for (j = 0; j < n; j++){
                    double s0j = S[j], sdj = Sd[j];
                    for (i = 0; i < m; i++){
                        USd[j * m + i] = UPd[j * m + i] + Ud[j * m + i] * s0j + U[j * m + i] * sdj;
                    }
                }
            }
        }
    }

cleanup:
    free(Uperp);
    free(Y);
    free(X);
    free(UtFV);
    free(FV);
    free(SV);
    free(SU);
    free(F);
    free(US_part);
    free(US);
    free(work);
    free(iwork);
    free(af);
    free(Vtbuf);
    free(Ubuf);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_soa_svd_core(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                     int32_t compute_uv, double tol,
                     coeff_t* U, coeff_t* S, coeff_t* Vt, dhelpl_t dhl){

    uint64_t nblocks, sa = m * n, b, i, j;
    coeff_t *At = NULL, *Ut = NULL, *Vtt = NULL;
    int st;

    if (m >= n){
        return dnt2_svd_tall(A, m, n, k, trc, act_A, compute_uv, tol, U, S, Vt, dhl);
    }

    /* Wide matrix (m < n): solve thin SVD of A^T = Ut * S * Vtt, then U = Vtt^T, Vt = Ut^T. */
    nblocks = 1u + (uint64_t)sshelp_ndir_total(k, trc);
    st = dnt2_alloc(nblocks * sa, &At);
    if (st == OTI_OK && compute_uv){
        st = dnt2_alloc(nblocks * sa, &Ut);
        if (st == OTI_OK){ st = dnt2_alloc(nblocks * m * m, &Vtt); }
    }
    if (st != OTI_OK){
        free(Vtt); free(Ut); free(At);
        return st;
    }

    for (b = 0; b < nblocks; b++){
        const coeff_t* Ab = A + b * sa;
        coeff_t* Atb = At + b * sa;
        for (j = 0; j < n; j++){
            for (i = 0; i < m; i++){
                Atb[i * n + j] = Ab[j * m + i];
            }
        }
    }

    st = dnt2_svd_tall(At, n, m, k, trc, act_A, compute_uv, tol, Ut, S, Vtt, dhl);
    if (st == OTI_OK && compute_uv){
        for (b = 0; b < nblocks; b++){
            const coeff_t* Utb = Ut + b * sa;
            const coeff_t* Vtb = Vtt + b * m * m;
            coeff_t* Ub = U + b * m * m;
            coeff_t* Vob = Vt + b * sa;
            for (j = 0; j < m; j++){
                for (i = 0; i < m; i++){ Ub[i * m + j] = Vtb[j * m + i]; }
            }
            for (j = 0; j < m; j++){
                for (i = 0; i < n; i++){ Vob[i * m + j] = Utb[j * n + i]; }
            }
        }
    }

    free(Vtt);
    free(Ut);
    free(At);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                           oti_soa_kron_core (shared)
// *******************************************************************************************************
int oti_soa_kron_core(const coeff_t* A, int32_t ndim_a, const int64_t* sh_a, const int64_t* st_a,
                      int64_t blk_a, const oti_basis_map_t* ma, ord_t act_a,
                      const coeff_t* B, int32_t ndim_b, const int64_t* sh_b, const int64_t* st_b,
                      int64_t blk_b, const oti_basis_map_t* mb, ord_t act_b,
                      coeff_t* R, int64_t blk_r, bases_t k, ord_t trc, dhelpl_t dhl){

    int32_t r = (ndim_a > ndim_b) ? ndim_a : ndim_b;
    int32_t off_a = r - ndim_a, off_b = r - ndim_b, d;
    int64_t pa[OTI_ND_MAXDIM], pb[OTI_ND_MAXDIM], pr[OTI_ND_MAXDIM];
    int64_t sa[OTI_ND_MAXDIM], sb[OTI_ND_MAXDIM], sr[OTI_ND_MAXDIM];
    int64_t idx[OTI_ND_MAXDIM], total = 1;
    ord_t p, q;

    if (r > OTI_ND_MAXDIM){
        return OTI_ERR_SHAPE;
    }
    for (d = 0; d < r; d++){
        pa[d] = (d < off_a) ? 1 : sh_a[d - off_a];
        pb[d] = (d < off_b) ? 1 : sh_b[d - off_b];
        sa[d] = (d < off_a) ? 0 : st_a[d - off_a];
        sb[d] = (d < off_b) ? 0 : st_b[d - off_b];
        if (dnt2_ckd_mul_i64(pa[d], pb[d], &pr[d])){
            return OTI_ERR_SIZE;
        }
        if (dnt2_ckd_mul_i64(total, pr[d], &total)){
            return OTI_ERR_SIZE;
        }
    }
    /* Result R is canonical F-order over pr[0..r-1]. */
    if (r > 0){
        sr[0] = 1;
        for (d = 1; d < r; d++){ sr[d] = sr[d - 1] * pr[d - 1]; }
    }

    if (total == 0){
        return OTI_OK;
    }

    {
        uint64_t nblocks = 1u + (uint64_t)sshelp_ndir_total(k, trc);
        memset(R, 0, (size_t)(nblocks * (uint64_t)blk_r) * sizeof(coeff_t));
    }

    if (act_a > trc){ act_a = trc; }
    if (act_b > trc){ act_b = trc; }

    for (p = 0; p <= act_a; p++){
        ndir_t na = dnt2_ord_ndir(ma->nbases, p);
        uint64_t off_pa = dnt2_ord_off(ma->nbases, p);
        for (q = 0; q <= act_b && (ord_t)(p + q) <= trc; q++){
            ndir_t nb = dnt2_ord_ndir(mb->nbases, q);
            uint64_t off_pb = dnt2_ord_off(mb->nbases, q);
            ord_t pq = (ord_t)(p + q);
            uint64_t off_pq = dnt2_ord_off(k, pq);
            sshelp_pair_t pair = { NULL, 0, 0 };
            ndir_t ia, ib;

            if (p > 0 && q > 0 && ma->map == NULL && mb->map == NULL){
                pair = sshelp_get_pair(k, p, q, dhl);
            }

            for (ia = 0; ia < na; ia++){
                const coeff_t* Ap = A + (off_pa + (uint64_t)ia) * (uint64_t)blk_a;
                if (dnt2_is_zero(Ap, (uint64_t)blk_a)){ continue; }
                for (ib = 0; ib < nb; ib++){
                    const coeff_t* Bp = B + (off_pb + (uint64_t)ib) * (uint64_t)blk_b;
                    ndir_t dst_d;
                    coeff_t* Rp;
                    int64_t lin;
                    if (dnt2_is_zero(Bp, (uint64_t)blk_b)){ continue; }

                    if (p == 0 && q == 0){
                        dst_d = 0;
                    } else if (ma->map == NULL && mb->map == NULL){
                        dst_d = (ndir_t)(off_pq + (uint64_t)dnt2_prod_idx(&pair, k, p, ia, q, ib, dhl));
                    } else {
                        ndir_t ua = (ma->map != NULL) ? ma->map[off_pa + ia] : ia;
                        ndir_t ub = (mb->map != NULL) ? mb->map[off_pb + ib] : ib;
                        sshelp_pair_t upair = { NULL, 0, 0 };
                        if (p > 0 && q > 0){ upair = sshelp_get_pair(k, p, q, dhl); }
                        dst_d = (ndir_t)(off_pq + (uint64_t)dnt2_prod_idx(&upair, k, p, ua, q, ub, dhl));
                    }

                    Rp = R + (uint64_t)dst_d * (uint64_t)blk_r;
                    if (r == 0){
                        Rp[0] += Ap[0] * Bp[0];
                        continue;
                    }
                    memset(idx, 0, sizeof(idx));
                    for (lin = 0; lin < total; lin++){
                        int64_t oa = 0, ob = 0, oc = 0;
                        for (d = 0; d < r; d++){
                            oa += (idx[d] / pb[d]) * sa[d];
                            ob += (idx[d] % pb[d]) * sb[d];
                            oc += idx[d] * sr[d];
                        }
                        Rp[oc] += Ap[oa] * Bp[ob];
                        for (d = 0; d < r; d++){
                            idx[d]++;
                            if (idx[d] < pr[d]){ break; }
                            idx[d] = 0;
                        }
                    }
                }
            }
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                            DENSE PUBLIC WRAPPERS (oarr_*_to)
// *******************************************************************************************************
static int dnt2_pack_f(const oarr_t* src, oarr_t* dst, bases_t k, ord_t trc){

    dnob_shape_t Sf = dnob_shape_f(src);
    oarr_t tmp;
    uint64_t src_b = dnob_nblocks(oarr_nact(src), oarr_trc_order(src));
    uint64_t sz = 0, nblocks;
    size_t need = 0;
    int st;

    oarr_init_empty(&tmp);
    oarr_init_empty(dst);

    st = dnob_pack(src, &Sf, &tmp);
    if (st != DN_OK){ return st; }

    st = dnob_shape_size_s(&Sf, &sz);
    if (st == DN_OK){ st = dnob_nreals(k, trc, sz, &need); }
    if (st == DN_OK){ st = dnob_new_owned(dst, need, k, trc); }
    if (st != DN_OK){
        oarr_free(&tmp);
        return st;
    }

    nblocks = dnob_nblocks(k, trc);
    dst->cap = k;
    dnob_set_layout(dst, nblocks, &Sf);

    if (oarr_nact(&tmp) == k && oarr_trc_order(&tmp) == trc){
        if (need > 0){ memcpy(oarr_data(dst), oarr_data(&tmp), need * sizeof(coeff_t)); }
    } else {
        ord_t top = (oarr_act_order(&tmp) < trc) ? oarr_act_order(&tmp) : trc;
        ord_t p;
        bases_t ks = oarr_nact(&tmp);
        if (need > 0){ memset(oarr_data(dst), 0, need * sizeof(coeff_t)); }
        for (p = 0; p <= top; p++){
            ndir_t np = dnt2_ord_ndir(ks, p);
            uint64_t o_s = dnt2_ord_off(ks, p);
            uint64_t o_d = dnt2_ord_off(k, p);
            if (sz > 0 && np > 0){
                /* Dense bases 1..ks are a leading prefix of 1..k (rank is k-independent). */
                memcpy(oarr_data(dst) + o_d * sz,
                       oarr_data(&tmp) + o_s * sz,
                       (size_t)((uint64_t)np * sz) * sizeof(coeff_t));
            }
        }
        (void)src_b;
    }

    oarr_set_act_order(dst, (oarr_act_order(&tmp) < trc) ? oarr_act_order(&tmp) : trc);
    oarr_free(&tmp);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


static int dnt2_finish_out(oarr_t* dst, bases_t k, ord_t trc, ord_t act, const dnob_shape_t* Sf,
                           oarr_t* out){

    dnob_shape_t So = *Sf;
    uint64_t nblocks = dnob_nblocks(k, trc);
    uint64_t sz = 0;
    size_t need = 0;
    int st;

    if (out == NULL){
        return DN_OK;
    }
    dnob_shape_size_s(Sf, &sz);
    st = dnob_nreals(k, trc, sz, &need);
    if (st == DN_OK){
        oarr_t local;
        oarr_init_empty(&local);
        st = dnob_new_owned(&local, need, k, trc);
        if (st == DN_OK){
            local.cap = k;
            dnob_set_layout(&local, nblocks, &So);
            if (need > 0){
                memcpy(oarr_data(&local), oarr_data(dst), need * sizeof(coeff_t));
            }
            oarr_set_act_order(&local, act);
            st = dnob_store(&local, out);
        }
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_eigh_to(const oarr_t* A, int32_t lower, int32_t eigvals_only, double tol,
                 oarr_t* w, oarr_t* V, dhelpl_t dhl){

    oarr_t Af, Wf, Vf;
    dnob_shape_t Sw, Sv;
    bases_t k;
    ord_t trc, act_A;
    uint64_t n, sz_w, sz_v;
    size_t nw = 0, nv = 0;
    int st;

    if (A == NULL || w == NULL || (!eigvals_only && V == NULL)){
        return DN_ERR_ARGUMENT;
    }
    if (lower != 0 && lower != 1){
        return DN_ERR_ARGUMENT;
    }
    if (oarr_ndim(A) != 2 || oarr_nrows(A) != oarr_ncols(A)){
        return DN_ERR_SIZE;
    }

    n = oarr_nrows(A);
    k = oarr_nact(A);
    trc = oarr_trc_order(A);
    act_A = oarr_act_order(A);

    oarr_init_empty(&Af); oarr_init_empty(&Wf); oarr_init_empty(&Vf);
    st = dnt2_pack_f(A, &Af, k, trc);
    if (st != DN_OK){ return st; }

    Sw = dnob_shape_of(A);
    Sw.sdim = 1; Sw.ext[0] = n; Sw.layout = ND_LAYOUT_F;
    Sv = dnob_shape2(n, n); Sv.layout = ND_LAYOUT_F;
    sz_w = n; sz_v = n * n;

    st = dnob_nreals(k, trc, sz_w, &nw);
    if (st == DN_OK){ st = dnob_new_owned(&Wf, nw, k, trc); }
    if (st == DN_OK && !eigvals_only){
        st = dnob_nreals(k, trc, sz_v, &nv);
        if (st == DN_OK){ st = dnob_new_owned(&Vf, nv, k, trc); }
    }
    if (st == DN_OK){
        st = oti_soa_eigh_core(oarr_data(&Af), n, k, trc, act_A, lower, eigvals_only, tol,
                               oarr_data(&Wf), eigvals_only ? NULL : oarr_data(&Vf), dhl);
    }
    if (st == DN_OK){
        ord_t act_out = (act_A > 0) ? trc : 0;
        st = dnt2_finish_out(&Wf, k, trc, act_out, &Sw, w);
        if (st == DN_OK && !eigvals_only){
            st = dnt2_finish_out(&Vf, k, trc, act_out, &Sv, V);
        }
    }

    oarr_free(&Vf); oarr_free(&Wf); oarr_free(&Af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_geigh_to(const oarr_t* K, const oarr_t* M, int32_t lower, const int64_t* subset_idx,
                  int64_t n_subset, int32_t eigvals_only, double tol,
                  oarr_t* w, oarr_t* V, dhelpl_t dhl){

    oarr_t Kf, Mf, Wf, Vf;
    dnob_shape_t Sw, Sv;
    bases_t k;
    ord_t trc, act_K, act_M, act_out;
    uint64_t n, nq;
    size_t nw = 0, nv = 0;
    int st;

    if (K == NULL || M == NULL || w == NULL || (!eigvals_only && V == NULL)){
        return DN_ERR_ARGUMENT;
    }
    if (lower != 0 && lower != 1){
        return DN_ERR_ARGUMENT;
    }
    if (oarr_ndim(K) != 2 || oarr_nrows(K) != oarr_ncols(K)
        || oarr_ndim(M) != 2 || oarr_nrows(M) != oarr_nrows(K)
        || oarr_ncols(M) != oarr_nrows(K)){
        return DN_ERR_SIZE;
    }

    n = oarr_nrows(K);
    nq = (subset_idx != NULL) ? (uint64_t)n_subset : n;
    if (subset_idx != NULL && (n_subset < 0 || nq > n)){
        return OTI_ERR_INDEX;
    }
    k = (oarr_nact(K) > oarr_nact(M)) ? oarr_nact(K) : oarr_nact(M);
    trc = (oarr_trc_order(K) > oarr_trc_order(M)) ? oarr_trc_order(K) : oarr_trc_order(M);
    act_K = oarr_act_order(K);
    act_M = oarr_act_order(M);
    act_out = (act_K > 0 || act_M > 0) ? trc : 0;

    oarr_init_empty(&Kf); oarr_init_empty(&Mf); oarr_init_empty(&Wf); oarr_init_empty(&Vf);
    st = dnt2_pack_f(K, &Kf, k, trc);
    if (st == DN_OK){ st = dnt2_pack_f(M, &Mf, k, trc); }

    Sw = dnob_shape_of(K);
    Sw.sdim = 1; Sw.ext[0] = nq; Sw.layout = ND_LAYOUT_F;
    Sv = dnob_shape2(n, nq); Sv.layout = ND_LAYOUT_F;

    if (st == DN_OK){
        st = dnob_nreals(k, trc, nq, &nw);
        if (st == DN_OK){ st = dnob_new_owned(&Wf, nw, k, trc); }
    }
    if (st == DN_OK && !eigvals_only){
        st = dnob_nreals(k, trc, n * nq, &nv);
        if (st == DN_OK){ st = dnob_new_owned(&Vf, nv, k, trc); }
    }
    if (st == DN_OK){
        st = oti_soa_geigh_core(oarr_data(&Kf), oarr_data(&Mf), n, k, trc, act_K, act_M,
                                lower, subset_idx, n_subset, eigvals_only, tol,
                                oarr_data(&Wf), eigvals_only ? NULL : oarr_data(&Vf), dhl);
    }
    if (st == DN_OK){
        st = dnt2_finish_out(&Wf, k, trc, act_out, &Sw, w);
        if (st == DN_OK && !eigvals_only){
            st = dnt2_finish_out(&Vf, k, trc, act_out, &Sv, V);
        }
    }

    oarr_free(&Vf); oarr_free(&Wf); oarr_free(&Mf); oarr_free(&Kf);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_qr_to(const oarr_t* A, double tol, oarr_t* Q, oarr_t* R, dhelpl_t dhl){

    oarr_t Af, Qf, Rf;
    dnob_shape_t Sq, Sr;
    bases_t k;
    ord_t trc, act_A, act_out;
    uint64_t m, n, r;
    size_t nq = 0, nr = 0;
    int st;

    if (A == NULL || Q == NULL || R == NULL){
        return DN_ERR_ARGUMENT;
    }
    if (oarr_ndim(A) != 2){
        return DN_ERR_SIZE;
    }

    m = oarr_nrows(A); n = oarr_ncols(A); r = (m < n) ? m : n;
    k = oarr_nact(A); trc = oarr_trc_order(A); act_A = oarr_act_order(A);
    act_out = (act_A > 0) ? trc : 0;

    oarr_init_empty(&Af); oarr_init_empty(&Qf); oarr_init_empty(&Rf);
    st = dnt2_pack_f(A, &Af, k, trc);

    Sq = dnob_shape2(m, r); Sq.layout = ND_LAYOUT_F;
    Sr = dnob_shape2(r, n); Sr.layout = ND_LAYOUT_F;

    if (st == DN_OK){
        st = dnob_nreals(k, trc, m * r, &nq);
        if (st == DN_OK){ st = dnob_new_owned(&Qf, nq, k, trc); }
    }
    if (st == DN_OK){
        st = dnob_nreals(k, trc, r * n, &nr);
        if (st == DN_OK){ st = dnob_new_owned(&Rf, nr, k, trc); }
    }
    if (st == DN_OK){
        st = oti_soa_qr_core(oarr_data(&Af), m, n, k, trc, act_A, tol,
                             oarr_data(&Qf), oarr_data(&Rf), dhl);
    }
    if (st == DN_OK){
        st = dnt2_finish_out(&Qf, k, trc, act_out, &Sq, Q);
        if (st == DN_OK){
            st = dnt2_finish_out(&Rf, k, trc, act_out, &Sr, R);
        }
    }

    oarr_free(&Rf); oarr_free(&Qf); oarr_free(&Af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_lstsq_to(const oarr_t* A, const oarr_t* b, double tol, oarr_t* x, dhelpl_t dhl){

    oarr_t Af, bf, Xf;
    dnob_shape_t Sx;
    bases_t k;
    ord_t trc, act_A, act_b, act_out;
    uint64_t m, n, nrhs;
    int b_1d;
    size_t nx = 0;
    int st;

    if (A == NULL || b == NULL || x == NULL){
        return DN_ERR_ARGUMENT;
    }
    if (oarr_ndim(A) != 2 || (oarr_ndim(b) != 1 && oarr_ndim(b) != 2)
        || oarr_nrows(A) != oarr_nrows(b)){
        return DN_ERR_SIZE;
    }

    m = oarr_nrows(A); n = oarr_ncols(A);
    b_1d = (oarr_ndim(b) == 1);
    nrhs = b_1d ? 1 : oarr_ncols(b);
    k = (oarr_nact(A) > oarr_nact(b)) ? oarr_nact(A) : oarr_nact(b);
    trc = (oarr_trc_order(A) > oarr_trc_order(b)) ? oarr_trc_order(A) : oarr_trc_order(b);
    act_A = oarr_act_order(A); act_b = oarr_act_order(b);
    act_out = (act_A > 0 || act_b > 0) ? trc : 0;

    oarr_init_empty(&Af); oarr_init_empty(&bf); oarr_init_empty(&Xf);
    st = dnt2_pack_f(A, &Af, k, trc);
    if (st == DN_OK){ st = dnt2_pack_f(b, &bf, k, trc); }

    Sx = dnob_shape2(n, nrhs); Sx.layout = ND_LAYOUT_F;
    if (b_1d){ Sx.sdim = 1; Sx.ext[0] = n; }

    if (st == DN_OK){
        st = dnob_nreals(k, trc, n * nrhs, &nx);
        if (st == DN_OK){ st = dnob_new_owned(&Xf, nx, k, trc); }
    }
    if (st == DN_OK){
        st = oti_soa_lstsq_core(oarr_data(&Af), oarr_data(&bf), m, n, nrhs, k, trc,
                                act_A, act_b, tol, oarr_data(&Xf), dhl);
    }
    if (st == DN_OK){
        st = dnt2_finish_out(&Xf, k, trc, act_out, &Sx, x);
    }

    oarr_free(&Xf); oarr_free(&bf); oarr_free(&Af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_svd_to(const oarr_t* A, int32_t compute_uv, double tol,
                oarr_t* U, oarr_t* s, oarr_t* Vt, dhelpl_t dhl){

    oarr_t Af, Uf, Sf, Vtf;
    dnob_shape_t Su, Ss, Svt;
    bases_t k;
    ord_t trc, act_A, act_out;
    uint64_t m, n, r;
    size_t nu = 0, ns = 0, nvt = 0;
    int st;

    if (A == NULL || s == NULL || (compute_uv && (U == NULL || Vt == NULL))){
        return DN_ERR_ARGUMENT;
    }
    if (oarr_ndim(A) != 2){
        return DN_ERR_SIZE;
    }

    m = oarr_nrows(A); n = oarr_ncols(A); r = (m < n) ? m : n;
    k = oarr_nact(A); trc = oarr_trc_order(A); act_A = oarr_act_order(A);
    act_out = (act_A > 0) ? trc : 0;

    oarr_init_empty(&Af); oarr_init_empty(&Uf); oarr_init_empty(&Sf); oarr_init_empty(&Vtf);
    st = dnt2_pack_f(A, &Af, k, trc);

    Su = dnob_shape2(m, r); Su.layout = ND_LAYOUT_F;
    Ss = dnob_shape_of(A); Ss.sdim = 1; Ss.ext[0] = r; Ss.layout = ND_LAYOUT_F;
    Svt = dnob_shape2(r, n); Svt.layout = ND_LAYOUT_F;

    if (st == DN_OK){
        st = dnob_nreals(k, trc, r, &ns);
        if (st == DN_OK){ st = dnob_new_owned(&Sf, ns, k, trc); }
    }
    if (st == DN_OK && compute_uv){
        st = dnob_nreals(k, trc, m * r, &nu);
        if (st == DN_OK){ st = dnob_new_owned(&Uf, nu, k, trc); }
        if (st == DN_OK){
            st = dnob_nreals(k, trc, r * n, &nvt);
            if (st == DN_OK){ st = dnob_new_owned(&Vtf, nvt, k, trc); }
        }
    }
    if (st == DN_OK){
        st = oti_soa_svd_core(oarr_data(&Af), m, n, k, trc, act_A, compute_uv, tol,
                              compute_uv ? oarr_data(&Uf) : NULL,
                              oarr_data(&Sf),
                              compute_uv ? oarr_data(&Vtf) : NULL, dhl);
    }
    if (st == DN_OK){
        st = dnt2_finish_out(&Sf, k, trc, act_out, &Ss, s);
        if (st == DN_OK && compute_uv){
            st = dnt2_finish_out(&Uf, k, trc, act_out, &Su, U);
            if (st == DN_OK){ st = dnt2_finish_out(&Vtf, k, trc, act_out, &Svt, Vt); }
        }
    }

    oarr_free(&Vtf); oarr_free(&Sf); oarr_free(&Uf); oarr_free(&Af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_tensordot_to(const oarr_t* A, const oarr_t* B, int32_t naxes, const int32_t* axes_a,
                      const int32_t* axes_b, oarr_t* res, dhelpl_t dhl){

    int32_t nda, ndb, fa = 0, fb = 0, i;
    int32_t ca[OTI_ND_MAXDIM], cb[OTI_ND_MAXDIM], pa[OTI_ND_MAXDIM], pb[OTI_ND_MAXDIM];
    int8_t used_a[OTI_ND_MAXDIM], used_b[OTI_ND_MAXDIM];
    int64_t m = 1, kk = 1, n = 1, out_sh[OTI_ND_MAXDIM];
    int32_t out_nd;
    oarr_t Af, Bf, Rf;
    dnob_shape_t Sa2, Sb2, Sr;
    bases_t k;
    ord_t trc, act_a, act_b, act_out;
    size_t nr = 0;
    int st;

    if (A == NULL || B == NULL || res == NULL || naxes < 0 || naxes > OTI_ND_MAXDIM
        || ((axes_a == NULL) != (axes_b == NULL))){
        return DN_ERR_ARGUMENT;
    }
    nda = oarr_ndim(A); ndb = oarr_ndim(B);
    memset(used_a, 0, sizeof(used_a)); memset(used_b, 0, sizeof(used_b));

    if (axes_a == NULL){
        if (naxes > nda || naxes > ndb){ return OTI_ERR_SHAPE; }
        for (i = 0; i < naxes; i++){ ca[i] = nda - naxes + i; cb[i] = i; }
    } else {
        for (i = 0; i < naxes; i++){
            int32_t ax = axes_a[i] < 0 ? axes_a[i] + nda : axes_a[i];
            int32_t bx = axes_b[i] < 0 ? axes_b[i] + ndb : axes_b[i];
            if (ax < 0 || ax >= nda || bx < 0 || bx >= ndb){ return OTI_ERR_INDEX; }
            if (used_a[ax] || used_b[bx]){ return DN_ERR_ARGUMENT; }
            used_a[ax] = 1; used_b[bx] = 1; ca[i] = ax; cb[i] = bx;
        }
    }
    memset(used_a, 0, sizeof(used_a)); memset(used_b, 0, sizeof(used_b));
    for (i = 0; i < naxes; i++){
        if (oarr_shape(A, ca[i]) != oarr_shape(B, cb[i])){ return OTI_ERR_SHAPE; }
        used_a[ca[i]] = 1; used_b[cb[i]] = 1;
        if (dnt2_ckd_mul_i64(kk, oarr_shape(A, ca[i]), &kk)){ return DN_ERR_SIZE; }
    }
    for (i = 0; i < nda; i++){
        if (!used_a[i]){ pa[fa++] = i; if (dnt2_ckd_mul_i64(m, oarr_shape(A, i), &m)){ return DN_ERR_SIZE; } }
    }
    for (i = 0; i < naxes; i++){ pa[fa + i] = ca[i]; }
    for (i = 0; i < naxes; i++){ pb[i] = cb[i]; }
    for (i = 0; i < ndb; i++){
        if (!used_b[i]){ pb[naxes + fb++] = i; if (dnt2_ckd_mul_i64(n, oarr_shape(B, i), &n)){ return DN_ERR_SIZE; } }
    }
    out_nd = fa + fb;
    if (out_nd > OTI_ND_MAXDIM){ return OTI_ERR_SHAPE; }
    for (i = 0; i < fa; i++){ out_sh[i] = oarr_shape(A, pa[i]); }
    for (i = 0; i < fb; i++){ out_sh[fa + i] = oarr_shape(B, pb[naxes + i]); }

    k = (oarr_nact(A) > oarr_nact(B)) ? oarr_nact(A) : oarr_nact(B);
    trc = (oarr_trc_order(A) > oarr_trc_order(B)) ? oarr_trc_order(A) : oarr_trc_order(B);
    act_a = oarr_act_order(A); act_b = oarr_act_order(B);
    act_out = ((ord_t)(act_a + act_b) < trc) ? (ord_t)(act_a + act_b) : trc;

    oarr_init_empty(&Af); oarr_init_empty(&Bf); oarr_init_empty(&Rf);
    Sa2 = dnob_shape2((uint64_t)m, (uint64_t)kk); Sa2.layout = ND_LAYOUT_F;
    Sb2 = dnob_shape2((uint64_t)kk, (uint64_t)n); Sb2.layout = ND_LAYOUT_F;
    memset(&Sr, 0, sizeof(Sr));
    Sr.sdim = out_nd; Sr.layout = ND_LAYOUT_F;
    for (i = 0; i < out_nd; i++){ Sr.ext[i] = (uint64_t)out_sh[i]; }

    st = dnob_nreals(k, trc, (uint64_t)(m * n), &nr);
    if (st == DN_OK){ st = dnob_new_owned(&Rf, nr, k, trc); }
    if (st != DN_OK){ return st; }
    if (nr > 0){ memset(oarr_data(&Rf), 0, nr * sizeof(coeff_t)); }

    if (m > 0 && n > 0 && kk > 0){
        /* Permute+pack A blocks into F-order (m x kk) and B blocks into F-order (kk x n). */
        uint64_t nblocks = dnob_nblocks(k, trc), b;
        int64_t st_a[OTI_ND_MAXDIM], st_b[OTI_ND_MAXDIM];
        int64_t idx[OTI_ND_MAXDIM], li;
        size_t na = 0, nb = 0;
        bases_t ka = oarr_nact(A), kb = oarr_nact(B);
        coeff_t *work = NULL;

        st = dnob_nreals(k, trc, (uint64_t)(m * kk), &na);
        if (st == DN_OK){ st = dnob_new_owned(&Af, na, k, trc); }
        if (st == DN_OK){ st = dnob_nreals(k, trc, (uint64_t)(kk * n), &nb); }
        if (st == DN_OK){ st = dnob_new_owned(&Bf, nb, k, trc); }
        if (st != OTI_OK){ goto cleanup; }
        if (na > 0){ memset(oarr_data(&Af), 0, na * sizeof(coeff_t)); }
        if (nb > 0){ memset(oarr_data(&Bf), 0, nb * sizeof(coeff_t)); }

        for (i = 0; i < nda; i++){ st_a[i] = A->blocks.strides[1 + i]; }
        for (i = 0; i < ndb; i++){ st_b[i] = B->blocks.strides[1 + i]; }

        for (ord_t p = 0; p <= ((act_a < trc) ? act_a : trc); p++){
            ndir_t np = dnt2_ord_ndir(ka, p), d;
            uint64_t o_s = dnt2_ord_off(ka, p), o_d = dnt2_ord_off(k, p);
            for (d = 0; d < np; d++){
                const coeff_t* src_p = oarr_data(A) + (int64_t)(o_s + (uint64_t)d) * A->blocks.strides[0];
                coeff_t* dst_p = oarr_data(&Af) + (o_d + (uint64_t)d) * (uint64_t)(m * kk);
                memset(idx, 0, sizeof(idx));
                for (li = 0; li < m * kk; li++){
                    int64_t off = 0, r0 = 0, c0 = 0, mult;
                    mult = 1;
                    for (i = fa - 1; i >= 0; i--){ r0 += idx[i] * mult; mult *= oarr_shape(A, pa[i]); }
                    mult = 1;
                    for (i = naxes - 1; i >= 0; i--){ c0 += idx[fa + i] * mult; mult *= oarr_shape(A, pa[fa + i]); }
                    for (i = 0; i < nda; i++){ off += idx[i] * st_a[pa[i]]; }
                    dst_p[c0 * m + r0] = src_p[off];
                    for (i = nda - 1; i >= 0; i--){
                        idx[i]++;
                        if (idx[i] < oarr_shape(A, pa[i])){ break; }
                        idx[i] = 0;
                    }
                }
            }
        }
        for (ord_t p = 0; p <= ((act_b < trc) ? act_b : trc); p++){
            ndir_t np = dnt2_ord_ndir(kb, p), d;
            uint64_t o_s = dnt2_ord_off(kb, p), o_d = dnt2_ord_off(k, p);
            for (d = 0; d < np; d++){
                const coeff_t* src_p = oarr_data(B) + (int64_t)(o_s + (uint64_t)d) * B->blocks.strides[0];
                coeff_t* dst_p = oarr_data(&Bf) + (o_d + (uint64_t)d) * (uint64_t)(kk * n);
                memset(idx, 0, sizeof(idx));
                for (li = 0; li < kk * n; li++){
                    int64_t off = 0, r0 = 0, c0 = 0, mult;
                    mult = 1;
                    for (i = naxes - 1; i >= 0; i--){ r0 += idx[i] * mult; mult *= oarr_shape(B, pb[i]); }
                    mult = 1;
                    for (i = fb - 1; i >= 0; i--){ c0 += idx[naxes + i] * mult; mult *= oarr_shape(B, pb[naxes + i]); }
                    for (i = 0; i < ndb; i++){ off += idx[i] * st_b[pb[i]]; }
                    dst_p[c0 * kk + r0] = src_p[off];
                    for (i = ndb - 1; i >= 0; i--){
                        idx[i]++;
                        if (idx[i] < oarr_shape(B, pb[i])){ break; }
                        idx[i] = 0;
                    }
                }
            }
        }

        /* Multiply using shared oti_soa_matmul_acc() over all union blocks. */
        {
            oti_basis_map_t ma = { OTI_META_DENSE, k, act_a < trc ? act_a : trc, NULL };
            oti_basis_map_t mb = { OTI_META_DENSE, k, act_b < trc ? act_b : trc, NULL };
            ndir_t max_nb = 1;
            for (ord_t q = 0; q <= mb.top; q++){
                ndir_t nq = dnt2_ord_ndir(k, q);
                if (nq > max_nb){ max_nb = nq; }
            }
            st = dnt2_alloc((uint64_t)(m * n) * (uint64_t)max_nb, &work);
            if (st == DN_OK){
                st = oti_soa_matmul_acc(oarr_data(&Af), m * kk, &ma, 0, ma.top,
                                        oarr_data(&Bf), kk * n, &mb, 0, mb.top,
                                        k, trc, (uint64_t)m, (uint64_t)kk, (uint64_t)n,
                                        1.0, oarr_data(&Rf), m * n, work, dhl);
            }
            free(work);
        }
        if (st == DN_OK && out_nd > 0){
            /* Convert F-order (m x n) matrices (where row=free_a C-idx, col=free_b C-idx)
             * into canonical F-order over out_sh[0..out_nd-1]. */
            oarr_t Rc;
            oarr_init_empty(&Rc);
            st = dnob_new_owned(&Rc, nr, k, trc);
            if (st == DN_OK){
                int64_t srf[OTI_ND_MAXDIM];
                srf[0] = 1;
                for (i = 1; i < out_nd; i++){ srf[i] = srf[i - 1] * out_sh[i - 1]; }
                for (b = 0; b < nblocks; b++){
                    const coeff_t* src_b = oarr_data(&Rf) + b * (uint64_t)(m * n);
                    coeff_t* dst_b = oarr_data(&Rc) + b * (uint64_t)(m * n);
                    memset(idx, 0, sizeof(idx));
                    for (li = 0; li < m * n; li++){
                        int64_t r0 = 0, c0 = 0, dst_o = 0, mult;
                        mult = 1;
                        for (i = fa - 1; i >= 0; i--){ r0 += idx[i] * mult; mult *= out_sh[i]; }
                        mult = 1;
                        for (i = fb - 1; i >= 0; i--){ c0 += idx[fa + i] * mult; mult *= out_sh[fa + i]; }
                        for (i = 0; i < out_nd; i++){ dst_o += idx[i] * srf[i]; }
                        dst_b[dst_o] = src_b[c0 * m + r0];
                        for (i = out_nd - 1; i >= 0; i--){
                            idx[i]++;
                            if (idx[i] < out_sh[i]){ break; }
                            idx[i] = 0;
                        }
                    }
                }
                oarr_free(&Rf);
                Rf = Rc;
            }
        }
        (void)Sa2; (void)Sb2;
    }

    if (st == DN_OK){
        st = dnt2_finish_out(&Rf, k, trc, act_out, &Sr, res);
    }

cleanup:
    oarr_free(&Rf);
    oarr_free(&Bf);
    oarr_free(&Af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_kron_to(const oarr_t* A, const oarr_t* B, oarr_t* res, dhelpl_t dhl){

    int32_t nda, ndb, r, i;
    int64_t sh_a[OTI_ND_MAXDIM], st_a[OTI_ND_MAXDIM];
    int64_t sh_b[OTI_ND_MAXDIM], st_b[OTI_ND_MAXDIM];
    dnob_shape_t Sr;
    bases_t k;
    ord_t trc, act_a, act_b, act_out;
    uint64_t blk_r = 1;
    size_t nr = 0;
    oarr_t Rf;
    int st;

    if (A == NULL || B == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }
    nda = oarr_ndim(A); ndb = oarr_ndim(B);
    r = (nda > ndb) ? nda : ndb;
    if (r > OTI_ND_MAXDIM){ return OTI_ERR_SHAPE; }

    memset(&Sr, 0, sizeof(Sr));
    Sr.sdim = r; Sr.layout = ND_LAYOUT_F;
    for (i = 0; i < nda; i++){ sh_a[i] = oarr_shape(A, i); st_a[i] = A->blocks.strides[1 + i]; }
    for (i = 0; i < ndb; i++){ sh_b[i] = oarr_shape(B, i); st_b[i] = B->blocks.strides[1 + i]; }
    for (i = 0; i < r; i++){
        int64_t da = (i < r - nda) ? 1 : sh_a[i - (r - nda)];
        int64_t db = (i < r - ndb) ? 1 : sh_b[i - (r - ndb)];
        int64_t ext_i = 0, blk_next = 0;
        if (dnt2_ckd_mul_i64(da, db, &ext_i)){ return DN_ERR_SIZE; }
        if (dnt2_ckd_mul_i64((int64_t)blk_r, ext_i, &blk_next)){ return DN_ERR_SIZE; }
        Sr.ext[i] = (uint64_t)ext_i;
        blk_r = (uint64_t)blk_next;
    }

    k = (oarr_nact(A) > oarr_nact(B)) ? oarr_nact(A) : oarr_nact(B);
    trc = (oarr_trc_order(A) > oarr_trc_order(B)) ? oarr_trc_order(A) : oarr_trc_order(B);
    act_a = oarr_act_order(A); act_b = oarr_act_order(B);
    act_out = ((ord_t)(act_a + act_b) < trc) ? (ord_t)(act_a + act_b) : trc;

    oarr_init_empty(&Rf);
    st = dnob_nreals(k, trc, blk_r, &nr);
    if (st == DN_OK){ st = dnob_new_owned(&Rf, nr, k, trc); }
    if (st == DN_OK){
        oti_basis_map_t ma = { OTI_META_DENSE, oarr_nact(A), act_a < trc ? act_a : trc, NULL };
        oti_basis_map_t mb = { OTI_META_DENSE, oarr_nact(B), act_b < trc ? act_b : trc, NULL };
        st = oti_soa_kron_core(oarr_data(A), nda, sh_a, st_a, A->blocks.strides[0], &ma, act_a,
                               oarr_data(B), ndb, sh_b, st_b, B->blocks.strides[0], &mb, act_b,
                               oarr_data(&Rf), (int64_t)blk_r, k, trc, dhl);
    }
    if (st == DN_OK){
        st = dnt2_finish_out(&Rf, k, trc, act_out, &Sr, res);
    }

    oarr_free(&Rf);

    return st;

}
// -------------------------------------------------------------------------------------------------------
