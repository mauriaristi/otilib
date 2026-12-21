// Diagonal semi-sparse SoA residual-based Tier-2 linear algebra (2025_IJNME.pdf).
// Unity-included from src/c/diagonal.c; static prefix: dgot_.
//
// Zero precomputed multiplication tables; zero dhelpl_t; zero #pragma omp critical.
// Every residual term is strictly diagonal: O(k) independent 1-D slices per order.

static int dgot_alloc(uint64_t n, coeff_t** out){
    *out = NULL;
    if (n == 0){
        return OTI_OK;
    }
    if (n > SIZE_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }
    *out = (coeff_t*)malloc((size_t)n * sizeof(coeff_t));
    return (*out == NULL) ? OTI_ERR_MEMORY : OTI_OK;
}

static inline int dgot_lapack_status(int info){
    if (info == 0){ return OTI_OK; }
    return (info < 0) ? OTI_ERR_ARGUMENT : info;
}

static void dgot_symmetrize_f(coeff_t* A, uint64_t n, int32_t lower){
    uint64_t i, j;
    if (lower){
        for (j = 0; j < n; j++){
            for (i = 0; i < j; i++){
                A[j * n + i] = A[i * n + j];
            }
        }
    } else {
        for (j = 0; j < n; j++){
            for (i = j + 1; i < n; i++){
                A[j * n + i] = A[i * n + j];
            }
        }
    }
}

static inline uint64_t dgot_ord_off(bases_t k, ord_t p){
    return oarrdss_order_offset(k, p);
}

// Accumulates alpha * sum_{s in [max(alo, p-bhi)..min(ahi, p-blo)]} op(A_s) op(B_{p-s}) into Rp
// (k contiguous m x n matrices for order p >= 1), strictly diagonal (zero cross-terms).
static int dgot_mat_order_acc(char transA, char transB,
                              const coeff_t* A, ord_t alo, ord_t ahi,
                              const coeff_t* B, ord_t blo, ord_t bhi,
                              bases_t k, ord_t p,
                              uint64_t m, uint64_t ninner, uint64_t n,
                              double alpha, coeff_t* Rp){
    ord_t slo, shi, s;
    uint64_t sa = m * ninner, sb = ninner * n, sr = m * n;
    int lda = (int)(transA == 'N' ? (m > 0 ? m : 1) : (ninner > 0 ? ninner : 1));
    int ldb = (int)(transB == 'N' ? (ninner > 0 ? ninner : 1) : (n > 0 ? n : 1));
    int ldc = (int)(m > 0 ? m : 1);
    bases_t u;

    if (m == 0 || n == 0 || ninner == 0 || k == 0){
        return OTI_OK;
    }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(ninner) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    slo = (p > bhi) ? (ord_t)(p - bhi) : 0;
    if (alo > slo){ slo = alo; }
    shi = (p > blo) ? (ord_t)(p - blo) : 0;
    if (ahi < shi){ shi = ahi; }
    if (slo > shi){
        return OTI_OK;
    }

    for (s = slo; s <= shi; s++){
        ord_t t = (ord_t)(p - s);
        if (s == 0 && t > 0){
            const coeff_t* Bt = B + dgot_ord_off(k, t) * sb;
            if (transB == 'N' && oti_lapack_fits((uint64_t)k * n)){
                oti_dgemm(transA, 'N', (int)m, (int)((uint64_t)k * n), (int)ninner,
                          alpha, A, lda, Bt, ldb, 1.0, Rp, ldc);
            } else {
                for (u = 0; u < k; u++){
                    oti_dgemm(transA, transB, (int)m, (int)n, (int)ninner,
                              alpha, A, lda, Bt + (uint64_t)u * sb, ldb,
                              1.0, Rp + (uint64_t)u * sr, ldc);
                }
            }
        } else if (s > 0 && t == 0){
            const coeff_t* As = A + dgot_ord_off(k, s) * sa;
            for (u = 0; u < k; u++){
                oti_dgemm(transA, transB, (int)m, (int)n, (int)ninner,
                          alpha, As + (uint64_t)u * sa, lda, B, ldb,
                          1.0, Rp + (uint64_t)u * sr, ldc);
            }
        } else if (s > 0 && t > 0){
            const coeff_t* As = A + dgot_ord_off(k, s) * sa;
            const coeff_t* Bt = B + dgot_ord_off(k, t) * sb;
            for (u = 0; u < k; u++){
                oti_dgemm(transA, transB, (int)m, (int)n, (int)ninner,
                          alpha, As + (uint64_t)u * sa, lda,
                          Bt + (uint64_t)u * sb, ldb,
                          1.0, Rp + (uint64_t)u * sr, ldc);
            }
        }
    }
    return OTI_OK;
}

// Accumulates alpha * sum_{s} A_s * diag(W_{p-s}) into Rp, strictly diagonal.
static void dgot_mul_diag_order_acc(const coeff_t* A, ord_t alo, ord_t ahi,
                                    const coeff_t* W, ord_t wlo, ord_t whi,
                                    bases_t k, ord_t p, uint64_t m, uint64_t n,
                                    double alpha, coeff_t* Rp){
    ord_t slo, shi, s;
    uint64_t sa = m * n, r, c;
    bases_t u;

    if (m == 0 || n == 0 || k == 0){
        return;
    }
    slo = (p > whi) ? (ord_t)(p - whi) : 0;
    if (alo > slo){ slo = alo; }
    shi = (p > wlo) ? (ord_t)(p - wlo) : 0;
    if (ahi < shi){ shi = ahi; }
    if (slo > shi){
        return;
    }

    for (s = slo; s <= shi; s++){
        ord_t t = (ord_t)(p - s);
        for (u = 0; u < k; u++){
            const coeff_t* Au = A + ((s == 0) ? 0u : oarrdss_block_index(k, s, u)) * sa;
            const coeff_t* Wu = W + ((t == 0) ? 0u : oarrdss_block_index(k, t, u)) * n;
            coeff_t* Ru = Rp + (uint64_t)u * sa;
            for (c = 0; c < n; c++){
                double sc = alpha * Wu[c];
                if (sc == 0.0){ continue; }
                for (r = 0; r < m; r++){
                    Ru[c * m + r] += sc * Au[c * m + r];
                }
            }
        }
    }
}

// Expands a canonical F-order oarrdss_t into a target diagonal layout (kind, u_bases, nu, trc).
static int dgot_pack_expand(const oarrdss_t* src, int32_t kind, const bases_t* u_bases,
                            bases_t nu, const int32_t* pos_src, ord_t trc, oarrdss_t* dst){
    dgob_shape_t Sf = dgob_shape_f(src);
    oarrdss_t tmp;
    bases_t ks = oarrdss_nbases(src), u;
    ord_t top = dgoa_clip_act(src, trc), p;
    uint64_t sz;
    size_t need = 0;
    int st;

    oarrdss_init_empty(&tmp);
    oarrdss_init_empty(dst);

    st = dgob_pack(src, &Sf, &tmp);
    if (st != OTI_OK){ return st; }

    st = dgob_result_shape_kind(dst, kind, u_bases, nu, &Sf, trc, &need);
    if (st != OTI_OK){
        oarrdss_free(&tmp);
        return st;
    }

    sz = oarrdss_size(dst);
    if (need > 0){
        memset(oarrdss_data(dst), 0, need * sizeof(coeff_t));
    }
    if (sz > 0){
        coeff_t* dd = oarrdss_data(dst);
        const coeff_t* sd = oarrdss_data(&tmp);
        memcpy(dd, sd, (size_t)sz * sizeof(coeff_t));
        for (u = 0; u < ks; u++){
            int32_t du = (pos_src == NULL) ? (int32_t)u : pos_src[u];
            if (du < 0){ continue; }
            for (p = 1; p <= top; p++){
                memcpy(dd + oarrdss_block_index(nu, p, (bases_t)du) * sz,
                       sd + oarrdss_block_index(ks, p, u) * sz,
                       (size_t)sz * sizeof(coeff_t));
            }
        }
    }
    oarrdss_set_act_order(dst, top);
    oarrdss_free(&tmp);
    return OTI_OK;
}

static int dgot_finish_out(oarrdss_t* local, oarrdss_t* out){
    if (out == NULL){
        oarrdss_free(local);
        return OTI_OK;
    }
    return dgob_store(local, out);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     EIGH (2025_IJNME.pdf)     ---------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgot_eigh_core(const coeff_t* A, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                          int32_t lower, int32_t eigvals_only, double tol,
                          coeff_t* W, coeff_t* V){
    uint64_t nn = n * n, nblocks = 1u + (uint64_t)k * (uint64_t)trc;
    coeff_t *Vbuf = NULL, *A0 = NULL, *work = NULL, *R_eig = NULL, *R_orth = NULL;
    coeff_t *E = NULL, *C = NULL;
    int *iwork = NULL;
    double wq = 0.0;
    int iw_q = 0, lwork = 1, liwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (n == 0){ return OTI_OK; }
    if (!oti_lapack_fits(n)){ return OTI_ERR_SIZE; }
    if (act_A > trc){ act_A = trc; }

    if (eigvals_only && trc > 0 && act_A > 0){
        st = dgot_alloc(nblocks * nn, &Vbuf);
        if (st != OTI_OK){ return st; }
        V = Vbuf;
    } else if (!eigvals_only){
        memset(V, 0, (size_t)(nblocks * nn) * sizeof(coeff_t));
    }
    memset(W, 0, (size_t)(nblocks * n) * sizeof(coeff_t));

    st = dgot_alloc(nn, &A0);
    if (st != OTI_OK){ goto cleanup; }
    memcpy(A0, A, (size_t)nn * sizeof(coeff_t));
    dgot_symmetrize_f(A0, n, lower);

    oti_dsyevd('V', 'L', (int)n, A0, (int)n, W, &wq, -1, &iw_q, -1, &info);
    st = dgot_lapack_status(info);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){ st = OTI_ERR_SIZE; }
    liwork = (iw_q > 1) ? iw_q : 1;
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)lwork, &work); }
    if (st == OTI_OK){
        iwork = (int*)malloc((size_t)liwork * sizeof(int));
        if (iwork == NULL){ st = OTI_ERR_MEMORY; }
    }
    if (st == OTI_OK){
        oti_dsyevd('V', 'L', (int)n, A0, (int)n, W, work, lwork, iwork, liwork, &info);
        st = dgot_lapack_status(info);
    }
    if (st != OTI_OK){ goto cleanup; }

    if (V != NULL){
        memcpy(V, A0, (size_t)nn * sizeof(coeff_t));
    }
    if (act_A == 0 || trc == 0 || k == 0){ goto cleanup; }

    {
        double wmax = 1.0, thresh;
        uint64_t i;
        for (i = 0; i < n; i++){
            double av = fabs(W[i]);
            if (av > wmax){ wmax = av; }
        }
        thresh = (tol < 0.0) ? (1e-12 * wmax) : tol;
        for (i = 0; i + 1 < n; i++){
            if (fabs(W[i + 1] - W[i]) <= thresh){
                st = (int)(i + 1);
                goto cleanup;
            }
        }
    }

    st = dgot_alloc((uint64_t)k * nn, &R_eig);
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * nn, &R_orth); }
    if (st == OTI_OK){ st = dgot_alloc(nn, &E); }
    if (st == OTI_OK){ st = dgot_alloc(nn, &C); }
    if (st != OTI_OK){ goto cleanup; }

    for (p = 1; p <= trc; p++){
        uint64_t off_p = dgot_ord_off(k, p);
        bases_t u;
        memset(R_eig, 0, (size_t)((uint64_t)k * nn) * sizeof(coeff_t));
        memset(R_orth, 0, (size_t)((uint64_t)k * nn) * sizeof(coeff_t));

        st = dgot_mat_order_acc('N', 'N', A, 1, act_A, V, 0, (ord_t)(p - 1),
                                k, p, n, n, n, 1.0, R_eig);
        if (st != OTI_OK){ goto cleanup; }

        if (p >= 2){
            dgot_mul_diag_order_acc(V, 1, (ord_t)(p - 1), W, 1, (ord_t)(p - 1),
                                    k, p, n, n, -1.0, R_eig);
            st = dgot_mat_order_acc('T', 'N', V, 1, (ord_t)(p - 1), V, 1, (ord_t)(p - 1),
                                    k, p, n, n, n, 1.0, R_orth);
            if (st != OTI_OK){ goto cleanup; }
        }

        for (u = 0; u < k; u++){
            const coeff_t* Rd = R_eig + (uint64_t)u * nn;
            const coeff_t* Sd = R_orth + (uint64_t)u * nn;
            coeff_t* Wd = W + (off_p + (uint64_t)u) * n;
            coeff_t* Vd = V + (off_p + (uint64_t)u) * nn;
            uint64_t i, j;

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
            oti_dgemm('N', 'N', (int)n, (int)n, (int)n, 1.0, V, (int)n, C, (int)n, 0.0, Vd, (int)n);
        }
    }

cleanup:
    free(C); free(E); free(R_orth); free(R_eig);
    free(iwork); free(work); free(A0); free(Vbuf);
    return st;
}

int oarrdss_eigh_to(const oarrdss_t* A, int32_t lower, int32_t eigvals_only, double tol,
                    oarrdss_t* w, oarrdss_t* V){
    oarrdss_t Af, Wf, Vf;
    dgob_shape_t Sw, Sv;
    bases_t k;
    ord_t trc, act_A, act_out;
    uint64_t n;
    int st;

    if (A == NULL || w == NULL || dgob_check_kind(A) != OTI_OK || dgob_check_kind(w) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!eigvals_only && (V == NULL || dgob_check_kind(V) != OTI_OK)){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(A) != 2 || oarrdss_nrows(A) != oarrdss_ncols(A)){
        return OTI_ERR_SIZE;
    }

    n     = oarrdss_nrows(A);
    k     = oarrdss_nbases(A);
    trc   = oarrdss_trc_order(A);
    act_A = dgoa_clip_act(A, trc);
    act_out = (act_A > 0) ? trc : 0;

    oarrdss_init_empty(&Af);
    oarrdss_init_empty(&Wf);
    oarrdss_init_empty(&Vf);

    Sw.sdim = 1; Sw.layout = ND_LAYOUT_F; Sw.ext[0] = n;
    Sv = dgob_shape2(n, n, ND_LAYOUT_F);

    st = dgob_pack(A, &Sv, &Af);
    if (st == OTI_OK){
        st = dgob_result_shape_kind(&Wf, dgob_kind_of(A), oarrdss_bases(A), k, &Sw, trc, NULL);
    }
    if (st == OTI_OK && !eigvals_only){
        st = dgob_result_shape_kind(&Vf, dgob_kind_of(A), oarrdss_bases(A), k, &Sv, trc, NULL);
    }
    if (st == OTI_OK){
        st = dgot_eigh_core(oarrdss_data(&Af), n, k, trc, act_A, lower, eigvals_only, tol,
                            oarrdss_data(&Wf), eigvals_only ? NULL : oarrdss_data(&Vf));
    }
    if (st == OTI_OK){
        oarrdss_set_act_order(&Wf, act_out);
        if (!eigvals_only){ oarrdss_set_act_order(&Vf, act_out); }
        st = dgot_finish_out(&Wf, w);
        if (st == OTI_OK && !eigvals_only){
            st = dgot_finish_out(&Vf, V);
        } else {
            oarrdss_free(&Vf);
        }
    } else {
        oarrdss_free(&Wf);
        oarrdss_free(&Vf);
    }
    oarrdss_free(&Af);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     GEIGH (2025_IJNME.pdf Eqs. 10-12)     ---------------------------
// -------------------------------------------------------------------------------------------------------

static int dgot_geigh_core(const coeff_t* K, const coeff_t* M, uint64_t n, bases_t k, ord_t trc,
                           ord_t act_K, ord_t act_M, int32_t lower,
                           const int64_t* subset_idx, int64_t n_subset, int32_t eigvals_only,
                           double tol, coeff_t* W, coeff_t* V){
    uint64_t nn = n * n, nq, nblocks, n1 = n + 1, i, j, q;
    coeff_t *K0 = NULL, *M0 = NULL, *W_all = NULL, *work = NULL;
    coeff_t *Vbuf = NULL, *MV = NULL, *T_lu = NULL, *RHS = NULL;
    coeff_t *MV_part = NULL, *R_gep = NULL, *R_norm = NULL;
    int *iwork = NULL, *ipiv_all = NULL;
    double wq = 0.0;
    int iw_q = 0, lwork = 1, liwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (n == 0){ return OTI_OK; }
    if (subset_idx != NULL){
        if (n_subset < 0 || (uint64_t)n_subset > n){ return OTI_ERR_INDEX; }
        nq = (uint64_t)n_subset;
        if (nq == 0){ return OTI_OK; }
        for (q = 0; q < nq; q++){
            if (subset_idx[q] < 0 || (uint64_t)subset_idx[q] >= n){ return OTI_ERR_INDEX; }
        }
    } else {
        nq = n;
    }
    if (!oti_lapack_fits(n1) || !oti_lapack_fits(k == 0 ? 1u : (uint64_t)k)){
        return OTI_ERR_SIZE;
    }

    if (act_K > trc){ act_K = trc; }
    if (act_M > trc){ act_M = trc; }
    nblocks = 1u + (uint64_t)k * (uint64_t)trc;

    if (eigvals_only && trc > 0 && (act_K > 0 || act_M > 0)){
        st = dgot_alloc(nblocks * n * nq, &Vbuf);
        if (st != OTI_OK){ return st; }
        V = Vbuf;
    } else if (!eigvals_only){
        memset(V, 0, (size_t)(nblocks * n * nq) * sizeof(coeff_t));
    }
    memset(W, 0, (size_t)(nblocks * nq) * sizeof(coeff_t));

    st = dgot_alloc(nn, &K0);
    if (st == OTI_OK){ st = dgot_alloc(nn, &M0); }
    if (st == OTI_OK){ st = dgot_alloc(n, &W_all); }
    if (st != OTI_OK){ goto cleanup; }

    memcpy(K0, K, (size_t)nn * sizeof(coeff_t));
    memcpy(M0, M, (size_t)nn * sizeof(coeff_t));
    dgot_symmetrize_f(K0, n, lower);
    dgot_symmetrize_f(M0, n, lower);

    oti_dpotrf('L', (int)n, M0, (int)n, &info);
    if (info > 0){ st = OTI_ERR_NOTPD; goto cleanup; }
    if (info < 0){ st = OTI_ERR_ARGUMENT; goto cleanup; }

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
    st = dgot_lapack_status(info);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){ st = OTI_ERR_SIZE; }
    liwork = (iw_q > 1) ? iw_q : 1;
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)lwork, &work); }
    if (st == OTI_OK){
        iwork = (int*)malloc((size_t)liwork * sizeof(int));
        if (iwork == NULL){ st = OTI_ERR_MEMORY; }
    }
    if (st == OTI_OK){
        oti_dsyevd('V', 'L', (int)n, K0, (int)n, W_all, work, lwork, iwork, liwork, &info);
        st = dgot_lapack_status(info);
    }
    if (st != OTI_OK){ goto cleanup; }

    oti_dtrsm('L', 'L', 'T', 'N', (int)n, (int)n, 1.0, M0, (int)n, K0, (int)n);

    for (q = 0; q < nq; q++){
        uint64_t idx = (subset_idx != NULL) ? (uint64_t)subset_idx[q] : q;
        W[q] = W_all[idx];
        if (V != NULL){
            memcpy(V + q * n, K0 + idx * n, (size_t)n * sizeof(coeff_t));
        }
    }

    if ((act_K == 0 && act_M == 0) || trc == 0 || k == 0){ goto cleanup; }

    {
        double wmax = 1.0, thresh;
        for (i = 0; i < n; i++){
            double av = fabs(W_all[i]);
            if (av > wmax){ wmax = av; }
        }
        thresh = (tol < 0.0) ? (1e-12 * wmax) : tol;
        for (q = 0; q < nq; q++){
            uint64_t idx = (subset_idx != NULL) ? (uint64_t)subset_idx[q] : q;
            if (idx > 0 && fabs(W_all[idx] - W_all[idx - 1]) <= thresh){
                st = (int)(q + 1); goto cleanup;
            }
            if (idx + 1 < n && fabs(W_all[idx + 1] - W_all[idx]) <= thresh){
                st = (int)(q + 1); goto cleanup;
            }
        }
    }

    memcpy(K0, K, (size_t)nn * sizeof(coeff_t));
    memcpy(M0, M, (size_t)nn * sizeof(coeff_t));
    dgot_symmetrize_f(K0, n, lower);
    dgot_symmetrize_f(M0, n, lower);

    st = dgot_alloc(nq * n1 * n1, &T_lu);
    if (st == OTI_OK){
        ipiv_all = (int*)malloc((size_t)(nq * n1) * sizeof(int));
        if (ipiv_all == NULL){ st = OTI_ERR_MEMORY; }
    }
    if (st == OTI_OK){ st = dgot_alloc(nblocks * n * nq, &MV); }
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * n * nq, &MV_part); }
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * n * nq, &R_gep); }
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * nq, &R_norm); }
    if (st == OTI_OK){ st = dgot_alloc(n1 * (uint64_t)k, &RHS); }
    if (st != OTI_OK){ goto cleanup; }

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
        for (i = 0; i < n; i++){ Tq[n * n1 + i] = -Mphi[i]; }
        Tq[n * n1 + n] = 0.0;
        oti_dgetrf((int)n1, (int)n1, Tq, (int)n1, ipiv_all + q * n1, &info);
        if (info > 0){ st = info; goto cleanup; }
        if (info < 0){ st = OTI_ERR_ARGUMENT; goto cleanup; }
    }

    for (p = 1; p <= trc; p++){
        uint64_t off_p = dgot_ord_off(k, p);
        uint64_t msz = n * nq;
        bases_t u;

        memset(MV_part, 0, (size_t)((uint64_t)k * msz) * sizeof(coeff_t));
        memset(R_gep, 0, (size_t)((uint64_t)k * msz) * sizeof(coeff_t));
        memset(R_norm, 0, (size_t)((uint64_t)k * nq) * sizeof(coeff_t));

        if (act_M > 0){
            st = dgot_mat_order_acc('N', 'N', M, 1, act_M, V, 0, (ord_t)(p - 1),
                                    k, p, n, n, nq, 1.0, MV_part);
            if (st != OTI_OK){ goto cleanup; }
        }
        if (act_K > 0){
            st = dgot_mat_order_acc('N', 'N', K, 1, act_K, V, 0, (ord_t)(p - 1),
                                    k, p, n, n, nq, 1.0, R_gep);
            if (st != OTI_OK){ goto cleanup; }
        }
        for (u = 0; u < k; u++){
            const coeff_t* MPd = MV_part + (uint64_t)u * msz;
            coeff_t* Rgd = R_gep + (uint64_t)u * msz;
            for (q = 0; q < nq; q++){
                double lam = W[q];
                for (i = 0; i < n; i++){ Rgd[q * n + i] -= lam * MPd[q * n + i]; }
            }
        }
        if (p >= 2){
            dgot_mul_diag_order_acc(MV, 1, (ord_t)(p - 1), W, 1, (ord_t)(p - 1),
                                    k, p, n, nq, -1.0, R_gep);
        }

        // R_norm[u][q] = 0.5 * (V_0^T MV_part[u])_{qq} + 0.5 * sum_{s=1..p-1} (V_{s,u}^T MV_{p-s,u})_{qq}
        for (u = 0; u < k; u++){
            const coeff_t* MPd = MV_part + (uint64_t)u * msz;
            coeff_t* Rnd = R_norm + (uint64_t)u * nq;
            for (q = 0; q < nq; q++){
                double dot = 0.0;
                for (i = 0; i < n; i++){ dot += V[q * n + i] * MPd[q * n + i]; }
                Rnd[q] += 0.5 * dot;
            }
            if (p >= 2){
                ord_t s;
                for (s = 1; s < p; s++){
                    const coeff_t* Va = V + oarrdss_block_index(k, s, u) * msz;
                    const coeff_t* MVb = MV + oarrdss_block_index(k, (ord_t)(p - s), u) * msz;
                    for (q = 0; q < nq; q++){
                        double dot = 0.0;
                        for (i = 0; i < n; i++){ dot += Va[q * n + i] * MVb[q * n + i]; }
                        Rnd[q] += 0.5 * dot;
                    }
                }
            }
        }

        for (q = 0; q < nq; q++){
            const coeff_t* Tq = T_lu + q * n1 * n1;
            const int* ipiv = ipiv_all + q * n1;
            for (u = 0; u < k; u++){
                const coeff_t* Rgd = R_gep + (uint64_t)u * msz + q * n;
                coeff_t* col = RHS + (uint64_t)u * n1;
                for (i = 0; i < n; i++){ col[i] = -Rgd[i]; }
                col[n] = -R_norm[(uint64_t)u * nq + q];
            }
            oti_dgetrs('N', (int)n1, (int)k, Tq, (int)n1, ipiv, RHS, (int)n1, &info);
            if (info != 0){
                st = (info < 0) ? OTI_ERR_ARGUMENT : info;
                goto cleanup;
            }
            for (u = 0; u < k; u++){
                const coeff_t* col = RHS + (uint64_t)u * n1;
                memcpy(V + (off_p + (uint64_t)u) * msz + q * n, col, (size_t)n * sizeof(coeff_t));
                W[(off_p + (uint64_t)u) * nq + q] = col[n];
            }
        }

        if (p < trc){
            coeff_t* MVp = MV + off_p * msz;
            memcpy(MVp, MV_part, (size_t)((uint64_t)k * msz) * sizeof(coeff_t));
            for (u = 0; u < k; u++){
                oti_dgemm('N', 'N', (int)n, (int)nq, (int)n, 1.0, M0, (int)n,
                          V + (off_p + (uint64_t)u) * msz, (int)n,
                          1.0, MVp + (uint64_t)u * msz, (int)n);
            }
        }
    }

cleanup:
    free(RHS); free(R_norm); free(R_gep); free(MV_part); free(MV);
    free(ipiv_all); free(T_lu); free(iwork); free(work);
    free(W_all); free(M0); free(K0); free(Vbuf);
    return st;
}

int oarrdss_geigh_to(const oarrdss_t* K, const oarrdss_t* M, int32_t lower,
                     const int64_t* subset_idx, int64_t n_subset, int32_t eigvals_only, double tol,
                     oarrdss_t* w, oarrdss_t* V){
    oarrdss_t Kf, Mf, Wf, Vf;
    dgob_shape_t Sw, Sv;
    dgok_pair_plan_t plan;
    ord_t trc, act_K, act_M, act_out;
    uint64_t n, nq;
    int st;

    if (K == NULL || M == NULL || w == NULL
        || dgob_check_kind(K) != OTI_OK || dgob_check_kind(M) != OTI_OK
        || dgob_check_kind(w) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!eigvals_only && (V == NULL || dgob_check_kind(V) != OTI_OK)){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(K) != 2 || oarrdss_ndim(M) != 2
        || oarrdss_nrows(K) != oarrdss_ncols(K)
        || oarrdss_nrows(M) != oarrdss_nrows(K)
        || oarrdss_ncols(M) != oarrdss_nrows(K)){
        return OTI_ERR_SIZE;
    }

    n = oarrdss_nrows(K);
    if (subset_idx != NULL){
        if (n_subset < 0 || (uint64_t)n_subset > n){ return OTI_ERR_INDEX; }
        nq = (uint64_t)n_subset;
    } else {
        nq = n;
    }

    st = dgok_pair_init(K, M, &plan);
    if (st != OTI_OK){ return st; }

    trc = (oarrdss_trc_order(K) > oarrdss_trc_order(M))
          ? oarrdss_trc_order(K) : oarrdss_trc_order(M);
    act_K = dgoa_clip_act(K, trc);
    act_M = dgoa_clip_act(M, trc);
    act_out = (act_K > 0 || act_M > 0) ? trc : 0;

    oarrdss_init_empty(&Kf); oarrdss_init_empty(&Mf);
    oarrdss_init_empty(&Wf); oarrdss_init_empty(&Vf);

    Sw.sdim = 1; Sw.layout = ND_LAYOUT_F; Sw.ext[0] = nq;
    Sv = dgob_shape2(n, nq, ND_LAYOUT_F);

    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(K)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        int32_t pos_k[DGOK_PAIR_STK], pos_m[DGOK_PAIR_STK], *pk = NULL, *pm = NULL;
        if (!plan.path0){
            bases_t kk = oarrdss_nbases(K), km = oarrdss_nbases(M), u;
            pk = (kk <= DGOK_PAIR_STK) ? pos_k : (int32_t*)malloc((size_t)kk * sizeof(int32_t));
            pm = (km <= DGOK_PAIR_STK) ? pos_m : (int32_t*)malloc((size_t)km * sizeof(int32_t));
            for (u = 0; u < plan.nu; u++){
                if (plan.ia[u] >= 0){ pk[plan.ia[u]] = (int32_t)u; }
                if (plan.ib[u] >= 0){ pm[plan.ib[u]] = (int32_t)u; }
            }
        }
        st = dgot_pack_expand(K, plan.kind, ub, plan.nu, pk, trc, &Kf);
        if (st == OTI_OK){ st = dgot_pack_expand(M, plan.kind, ub, plan.nu, pm, trc, &Mf); }
        if (pk != NULL && pk != pos_k){ free(pk); }
        if (pm != NULL && pm != pos_m){ free(pm); }
        if (st == OTI_OK){
            st = dgob_result_shape_kind(&Wf, plan.kind, ub, plan.nu, &Sw, trc, NULL);
        }
        if (st == OTI_OK && !eigvals_only){
            st = dgob_result_shape_kind(&Vf, plan.kind, ub, plan.nu, &Sv, trc, NULL);
        }
    }
    if (st == OTI_OK){
        st = dgot_geigh_core(oarrdss_data(&Kf), oarrdss_data(&Mf), n, plan.nu, trc,
                             act_K, act_M, lower, subset_idx, n_subset, eigvals_only, tol,
                             oarrdss_data(&Wf), eigvals_only ? NULL : oarrdss_data(&Vf));
    }
    if (st == OTI_OK){
        oarrdss_set_act_order(&Wf, act_out);
        if (!eigvals_only){ oarrdss_set_act_order(&Vf, act_out); }
        st = dgot_finish_out(&Wf, w);
        if (st == OTI_OK && !eigvals_only){
            st = dgot_finish_out(&Vf, V);
        } else {
            oarrdss_free(&Vf);
        }
    } else {
        oarrdss_free(&Wf);
        oarrdss_free(&Vf);
    }
    oarrdss_free(&Kf);
    oarrdss_free(&Mf);
    dgok_pair_free(&plan);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     QR (reduced, m >= n or m < n)     -------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgot_qr_core(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                        double tol, coeff_t* Q, coeff_t* R){
    uint64_t r = (m < n) ? m : n;
    uint64_t sq = m * r, sr = r * n, sa = m * n, rr = r * r;
    uint64_t nblocks = 1u + (uint64_t)k * (uint64_t)trc, i, j;
    coeff_t *af = NULL, *tau = NULL, *work = NULL;
    coeff_t *F = NULL, *S = NULL, *QtF = NULL, *W = NULL, *X = NULL, *Fperp = NULL;
    double wq = 0.0;
    int lwork_q = 1, lwork_g = 1, lwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (m == 0 || n == 0){ return OTI_OK; }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(n)){ return OTI_ERR_SIZE; }
    if (act_A > trc){ act_A = trc; }

    memset(Q, 0, (size_t)(nblocks * sq) * sizeof(coeff_t));
    memset(R, 0, (size_t)(nblocks * sr) * sizeof(coeff_t));

    st = dgot_alloc(sa + r, &af);
    if (st != OTI_OK){ goto cleanup; }
    tau = af + sa;
    memcpy(af, A, (size_t)sa * sizeof(coeff_t));

    oti_dgeqrf((int)m, (int)n, af, (int)m, tau, &wq, -1, &info);
    st = dgot_lapack_status(info);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_q) != OTI_OK){ st = OTI_ERR_SIZE; }
    if (st == OTI_OK){
        wq = 0.0;
        oti_dorgqr((int)m, (int)r, (int)r, af, (int)m, tau, &wq, -1, &info);
        st = dgot_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_g) != OTI_OK){ st = OTI_ERR_SIZE; }
    }
    lwork = (lwork_q > lwork_g) ? lwork_q : lwork_g;
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)lwork, &work); }
    if (st != OTI_OK){ goto cleanup; }

    oti_dgeqrf((int)m, (int)n, af, (int)m, tau, work, lwork, &info);
    st = dgot_lapack_status(info);
    if (st != OTI_OK){ goto cleanup; }

    for (j = 0; j < n; j++){
        for (i = 0; i < r; i++){ R[j * r + i] = (i <= j) ? af[j * m + i] : 0.0; }
    }
    oti_dorgqr((int)m, (int)r, (int)r, af, (int)m, tau, work, lwork, &info);
    st = dgot_lapack_status(info);
    if (st != OTI_OK){ goto cleanup; }
    memcpy(Q, af, (size_t)sq * sizeof(coeff_t));

    if (act_A == 0 || trc == 0 || k == 0){ goto cleanup; }

    {
        double rmax = 1.0, thresh;
        for (i = 0; i < r; i++){
            double av = fabs(R[i * r + i]);
            if (av > rmax){ rmax = av; }
        }
        thresh = (tol < 0.0) ? (1e-12 * rmax) : tol;
        for (i = 0; i < r; i++){
            if (fabs(R[i * r + i]) <= thresh){ st = (int)(i + 1); goto cleanup; }
        }
    }

    st = dgot_alloc((uint64_t)k * sa, &F);
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * rr, &S); }
    if (st == OTI_OK){ st = dgot_alloc(sr, &QtF); }
    if (st == OTI_OK){ st = dgot_alloc(rr, &W); }
    if (st == OTI_OK){ st = dgot_alloc(rr, &X); }
    if (st == OTI_OK && m > r){ st = dgot_alloc(sq, &Fperp); }
    if (st != OTI_OK){ goto cleanup; }

    for (p = 1; p <= trc; p++){
        uint64_t off_p = dgot_ord_off(k, p);
        bases_t u;
        memset(F, 0, (size_t)((uint64_t)k * sa) * sizeof(coeff_t));
        memset(S, 0, (size_t)((uint64_t)k * rr) * sizeof(coeff_t));

        if (p <= act_A){
            uint64_t ao = off_p * sa;
            for (i = 0; i < (uint64_t)k * sa; i++){ F[i] = -A[ao + i]; }
        }
        if (p >= 2){
            st = dgot_mat_order_acc('N', 'N', Q, 1, (ord_t)(p - 1), R, 1, (ord_t)(p - 1),
                                    k, p, m, r, n, 1.0, F);
            if (st != OTI_OK){ goto cleanup; }
            st = dgot_mat_order_acc('T', 'N', Q, 1, (ord_t)(p - 1), Q, 1, (ord_t)(p - 1),
                                    k, p, r, m, r, 1.0, S);
            if (st != OTI_OK){ goto cleanup; }
        }

        for (u = 0; u < k; u++){
            const coeff_t* Fd = F + (uint64_t)u * sa;
            const coeff_t* Sd = S + (uint64_t)u * rr;
            coeff_t* Qd = Q + (off_p + (uint64_t)u) * sq;
            coeff_t* Rd = R + (off_p + (uint64_t)u) * sr;

            oti_dgemm('T', 'N', (int)r, (int)n, (int)m, 1.0, Q, (int)m, Fd, (int)m, 0.0, QtF, (int)r);
            for (j = 0; j < r; j++){
                for (i = 0; i < r; i++){ W[j * r + i] = -QtF[j * r + i]; }
            }
            oti_dtrsm('R', 'U', 'N', 'N', (int)r, (int)r, 1.0, R, (int)r, W, (int)r);
            for (j = 0; j < r; j++){
                X[j * r + j] = -0.5 * Sd[j * r + j];
                for (i = j + 1; i < r; i++){ X[j * r + i] = W[j * r + i]; }
            }
            for (j = 0; j < r; j++){
                for (i = 0; i < j; i++){ X[j * r + i] = -Sd[j * r + i] - X[i * r + j]; }
            }
            for (i = 0; i < sr; i++){ Rd[i] = -QtF[i]; }
            oti_dgemm('N', 'N', (int)r, (int)n, (int)r, -1.0, X, (int)r, R, (int)r, 1.0, Rd, (int)r);
            for (j = 0; j < n; j++){
                for (i = j + 1; i < r; i++){ Rd[j * r + i] = 0.0; }
            }
            oti_dgemm('N', 'N', (int)m, (int)r, (int)r, 1.0, Q, (int)m, X, (int)r, 0.0, Qd, (int)m);
            if (m > r){
                memcpy(Fperp, Fd, (size_t)sq * sizeof(coeff_t));
                oti_dgemm('N', 'N', (int)m, (int)r, (int)r, -1.0, Q, (int)m, QtF, (int)r,
                          1.0, Fperp, (int)m);
                oti_dtrsm('R', 'U', 'N', 'N', (int)m, (int)r, -1.0, R, (int)r, Fperp, (int)m);
                for (i = 0; i < sq; i++){ Qd[i] += Fperp[i]; }
            }
        }
    }

cleanup:
    free(Fperp); free(X); free(W); free(QtF); free(S); free(F);
    free(work); free(af);
    return st;
}

int oarrdss_qr_to(const oarrdss_t* A, double tol, oarrdss_t* Q, oarrdss_t* R){
    oarrdss_t Af, Qf, Rf;
    dgob_shape_t Sa, Sq, Sr;
    uint64_t m, n, r;
    bases_t k;
    ord_t trc, act_A, act_out;
    int st;

    if (A == NULL || Q == NULL || R == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(Q) != OTI_OK
        || dgob_check_kind(R) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(A) != 2){ return OTI_ERR_SIZE; }

    m = oarrdss_nrows(A);
    n = oarrdss_ncols(A);
    r = (m < n) ? m : n;
    k = oarrdss_nbases(A);
    trc = oarrdss_trc_order(A);
    act_A = dgoa_clip_act(A, trc);
    act_out = (act_A > 0) ? trc : 0;

    Sa = dgob_shape2(m, n, ND_LAYOUT_F);
    Sq = dgob_shape2(m, r, ND_LAYOUT_F);
    Sr = dgob_shape2(r, n, ND_LAYOUT_F);

    oarrdss_init_empty(&Af); oarrdss_init_empty(&Qf); oarrdss_init_empty(&Rf);
    st = dgob_pack(A, &Sa, &Af);
    if (st == OTI_OK){ st = dgob_result_shape_kind(&Qf, dgob_kind_of(A), oarrdss_bases(A), k, &Sq, trc, NULL); }
    if (st == OTI_OK){ st = dgob_result_shape_kind(&Rf, dgob_kind_of(A), oarrdss_bases(A), k, &Sr, trc, NULL); }
    if (st == OTI_OK){
        st = dgot_qr_core(oarrdss_data(&Af), m, n, k, trc, act_A, tol,
                          oarrdss_data(&Qf), oarrdss_data(&Rf));
    }
    if (st == OTI_OK){
        oarrdss_set_act_order(&Qf, act_out);
        oarrdss_set_act_order(&Rf, act_out);
        st = dgot_finish_out(&Qf, Q);
        if (st == OTI_OK){ st = dgot_finish_out(&Rf, R); }
        else { oarrdss_free(&Rf); }
    } else {
        oarrdss_free(&Qf); oarrdss_free(&Rf);
    }
    oarrdss_free(&Af);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     LSTSQ (full-rank KKT residuals)     -----------------------------
// -------------------------------------------------------------------------------------------------------

static int dgot_lstsq_core(const coeff_t* A, const coeff_t* b, uint64_t m, uint64_t n, uint64_t nrhs,
                           bases_t k, ord_t trc, ord_t act_A, ord_t act_b, double tol, coeff_t* X){
    uint64_t nblocks = 1u + (uint64_t)k * (uint64_t)trc, i, j;
    coeff_t *Q0 = NULL, *R0 = NULL, *tau = NULL, *work = NULL;
    coeff_t *rho = NULL, *y = NULL, *r1 = NULL, *r2 = NULL, *rhs = NULL;
    double wq = 0.0;
    int lwork_q = 1, lwork_g = 1, lwork = 1, info = 0, st = OTI_OK;
    ord_t p;

    if (m == 0 || n == 0 || nrhs == 0){ return OTI_OK; }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(n) || !oti_lapack_fits(nrhs)){ return OTI_ERR_SIZE; }
    if (act_A > trc){ act_A = trc; }
    if (act_b > trc){ act_b = trc; }
    memset(X, 0, (size_t)(nblocks * n * nrhs) * sizeof(coeff_t));

    if (m >= n){
        uint64_t sq = m * n, sr = n * n, sb = m * nrhs, sx = n * nrhs;
        st = dgot_alloc(sq, &Q0);
        if (st == OTI_OK){ st = dgot_alloc(sr, &R0); }
        if (st == OTI_OK){ st = dgot_alloc(n, &tau); }
        if (st != OTI_OK){ goto cleanup; }
        memcpy(Q0, A, (size_t)sq * sizeof(coeff_t));

        oti_dgeqrf((int)m, (int)n, Q0, (int)m, tau, &wq, -1, &info);
        st = dgot_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_q) != OTI_OK){ st = OTI_ERR_SIZE; }
        if (st == OTI_OK){
            wq = 0.0;
            oti_dorgqr((int)m, (int)n, (int)n, Q0, (int)m, tau, &wq, -1, &info);
            st = dgot_lapack_status(info);
            if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_g) != OTI_OK){ st = OTI_ERR_SIZE; }
        }
        lwork = (lwork_q > lwork_g) ? lwork_q : lwork_g;
        if (st == OTI_OK){ st = dgot_alloc((uint64_t)lwork, &work); }
        if (st != OTI_OK){ goto cleanup; }

        oti_dgeqrf((int)m, (int)n, Q0, (int)m, tau, work, lwork, &info);
        st = dgot_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }
        for (j = 0; j < n; j++){
            for (i = 0; i <= j; i++){ R0[j * n + i] = Q0[j * m + i]; }
        }
        {
            double rmax = 1.0, thresh;
            for (i = 0; i < n; i++){
                double av = fabs(R0[i * n + i]);
                if (av > rmax){ rmax = av; }
            }
            thresh = (tol < 0.0) ? (1e-12 * rmax) : tol;
            for (i = 0; i < n; i++){
                if (fabs(R0[i * n + i]) <= thresh){ st = (int)(i + 1); goto cleanup; }
            }
        }
        oti_dorgqr((int)m, (int)n, (int)n, Q0, (int)m, tau, work, lwork, &info);
        st = dgot_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }

        oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, 1.0, Q0, (int)m, b, (int)m, 0.0, X, (int)n);
        oti_dtrsm('L', 'U', 'N', 'N', (int)n, (int)nrhs, 1.0, R0, (int)n, X, (int)n);

        if ((act_A == 0 && act_b == 0) || trc == 0 || k == 0){ goto cleanup; }

        st = dgot_alloc(nblocks * sb, &rho);
        if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * sb, &r1); }
        if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * sx, &r2); }
        if (st == OTI_OK){ st = dgot_alloc(sx, &rhs); }
        if (st != OTI_OK){ goto cleanup; }

        for (i = 0; i < sb; i++){ rho[i] = -b[i]; }
        oti_dgemm('N', 'N', (int)m, (int)nrhs, (int)n, 1.0, A, (int)m, X, (int)n, 1.0, rho, (int)m);

        for (p = 1; p <= trc; p++){
            uint64_t off_p = dgot_ord_off(k, p);
            bases_t u;
            memset(r1, 0, (size_t)((uint64_t)k * sb) * sizeof(coeff_t));
            memset(r2, 0, (size_t)((uint64_t)k * sx) * sizeof(coeff_t));

            if (p <= act_b){
                uint64_t bo = off_p * sb;
                for (i = 0; i < (uint64_t)k * sb; i++){ r1[i] = -b[bo + i]; }
            }
            if (act_A > 0){
                st = dgot_mat_order_acc('N', 'N', A, 1, act_A, X, 0, (ord_t)(p - 1),
                                        k, p, m, n, nrhs, 1.0, r1);
                if (st == OTI_OK){
                    st = dgot_mat_order_acc('T', 'N', A, 1, act_A, rho, 0, (ord_t)(p - 1),
                                            k, p, n, m, nrhs, 1.0, r2);
                }
                if (st != OTI_OK){ goto cleanup; }
            }
            for (u = 0; u < k; u++){
                const coeff_t* r1d = r1 + (uint64_t)u * sb;
                const coeff_t* r2d = r2 + (uint64_t)u * sx;
                coeff_t* Xd = X + (off_p + (uint64_t)u) * sx;
                coeff_t* rhod = rho + (off_p + (uint64_t)u) * sb;
                memcpy(rhs, r2d, (size_t)sx * sizeof(coeff_t));
                oti_dtrsm('L', 'U', 'T', 'N', (int)n, (int)nrhs, 1.0, R0, (int)n, rhs, (int)n);
                for (i = 0; i < sx; i++){ Xd[i] = -rhs[i]; }
                oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, -1.0, Q0, (int)m, r1d, (int)m,
                          1.0, Xd, (int)n);
                oti_dtrsm('L', 'U', 'N', 'N', (int)n, (int)nrhs, 1.0, R0, (int)n, Xd, (int)n);
                memcpy(rhod, r1d, (size_t)sb * sizeof(coeff_t));
                oti_dgemm('N', 'N', (int)m, (int)nrhs, (int)n, 1.0, A, (int)m, Xd, (int)n,
                          1.0, rhod, (int)m);
            }
        }
    } else {
        uint64_t sq = n * m, sr = m * m, sb = m * nrhs, sx = n * nrhs;
        st = dgot_alloc(sq, &Q0);
        if (st == OTI_OK){ st = dgot_alloc(sr, &R0); }
        if (st == OTI_OK){ st = dgot_alloc(m, &tau); }
        if (st != OTI_OK){ goto cleanup; }
        for (j = 0; j < m; j++){
            for (i = 0; i < n; i++){ Q0[j * n + i] = A[i * m + j]; }
        }
        oti_dgeqrf((int)n, (int)m, Q0, (int)n, tau, &wq, -1, &info);
        st = dgot_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_q) != OTI_OK){ st = OTI_ERR_SIZE; }
        if (st == OTI_OK){ st = dgot_alloc((uint64_t)lwork_q, &work); }
        if (st != OTI_OK){ goto cleanup; }
        oti_dgeqrf((int)n, (int)m, Q0, (int)n, tau, work, lwork_q, &info);
        st = dgot_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }
        for (j = 0; j < m; j++){
            for (i = 0; i <= j; i++){ R0[j * m + i] = Q0[j * n + i]; }
        }
        {
            double rmax = 1.0, thresh;
            for (i = 0; i < m; i++){
                double av = fabs(R0[i * m + i]);
                if (av > rmax){ rmax = av; }
            }
            thresh = (tol < 0.0) ? (1e-12 * rmax) : tol;
            for (i = 0; i < m; i++){
                if (fabs(R0[i * m + i]) <= thresh){ st = (int)(i + 1); goto cleanup; }
            }
        }
        st = dgot_alloc(nblocks * sb, &y);
        if (st != OTI_OK){ goto cleanup; }
        memcpy(y, b, (size_t)sb * sizeof(coeff_t));
        oti_dtrsm('L', 'U', 'T', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, y, (int)m);
        oti_dtrsm('L', 'U', 'N', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, y, (int)m);
        oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, 1.0, A, (int)m, y, (int)m, 0.0, X, (int)n);

        if ((act_A == 0 && act_b == 0) || trc == 0 || k == 0){ goto cleanup; }

        st = dgot_alloc((uint64_t)k * sb, &r1);
        if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * sx, &r2); }
        if (st == OTI_OK){ st = dgot_alloc(sb, &rhs); }
        if (st != OTI_OK){ goto cleanup; }

        for (p = 1; p <= trc; p++){
            uint64_t off_p = dgot_ord_off(k, p);
            bases_t u;
            memset(r1, 0, (size_t)((uint64_t)k * sb) * sizeof(coeff_t));
            memset(r2, 0, (size_t)((uint64_t)k * sx) * sizeof(coeff_t));
            if (p <= act_b){
                uint64_t bo = off_p * sb;
                for (i = 0; i < (uint64_t)k * sb; i++){ r1[i] = -b[bo + i]; }
            }
            if (act_A > 0){
                st = dgot_mat_order_acc('N', 'N', A, 1, act_A, X, 0, (ord_t)(p - 1),
                                        k, p, m, n, nrhs, 1.0, r1);
                if (st == OTI_OK){
                    st = dgot_mat_order_acc('T', 'N', A, 1, act_A, y, 0, (ord_t)(p - 1),
                                            k, p, n, m, nrhs, -1.0, r2);
                }
                if (st != OTI_OK){ goto cleanup; }
            }
            for (u = 0; u < k; u++){
                const coeff_t* r1d = r1 + (uint64_t)u * sb;
                const coeff_t* r2d = r2 + (uint64_t)u * sx;
                coeff_t* yd = y + (off_p + (uint64_t)u) * sb;
                coeff_t* Xd = X + (off_p + (uint64_t)u) * sx;
                for (i = 0; i < sb; i++){ yd[i] = -r1d[i]; }
                oti_dgemm('N', 'N', (int)m, (int)nrhs, (int)n, 1.0, A, (int)m, r2d, (int)n,
                          1.0, yd, (int)m);
                oti_dtrsm('L', 'U', 'T', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, yd, (int)m);
                oti_dtrsm('L', 'U', 'N', 'N', (int)m, (int)nrhs, 1.0, R0, (int)m, yd, (int)m);
                for (i = 0; i < sx; i++){ Xd[i] = -r2d[i]; }
                oti_dgemm('T', 'N', (int)n, (int)nrhs, (int)m, 1.0, A, (int)m, yd, (int)m,
                          1.0, Xd, (int)n);
            }
        }
    }

cleanup:
    free(rhs); free(r2); free(r1); free(y); free(rho);
    free(work); free(tau); free(R0); free(Q0);
    return st;
}

int oarrdss_lstsq_to(const oarrdss_t* A, const oarrdss_t* b, double tol, oarrdss_t* x){
    oarrdss_t Af, bf, Xf;
    dgob_shape_t Sx;
    dgok_pair_plan_t plan;
    ord_t trc, act_A, act_b, act_out;
    uint64_t m, n, nrhs;
    int b_is_vec, st;

    if (A == NULL || b == NULL || x == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(b) != OTI_OK
        || dgob_check_kind(x) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(A) != 2 || oarrdss_ndim(b) < 1 || oarrdss_ndim(b) > 2){
        return OTI_ERR_SIZE;
    }
    m = oarrdss_nrows(A);
    n = oarrdss_ncols(A);
    b_is_vec = (oarrdss_ndim(b) == 1);
    nrhs = b_is_vec ? 1u : oarrdss_ncols(b);
    if (oarrdss_nrows(b) != m){
        return OTI_ERR_SIZE;
    }

    st = dgok_pair_init(A, b, &plan);
    if (st != OTI_OK){ return st; }

    trc = (oarrdss_trc_order(A) > oarrdss_trc_order(b))
          ? oarrdss_trc_order(A) : oarrdss_trc_order(b);
    act_A = dgoa_clip_act(A, trc);
    act_b = dgoa_clip_act(b, trc);
    act_out = (act_A > 0 || act_b > 0) ? trc : 0;

    Sx.sdim = b_is_vec ? 1 : 2;
    Sx.layout = ND_LAYOUT_F;
    Sx.ext[0] = n;
    if (!b_is_vec){ Sx.ext[1] = nrhs; }

    oarrdss_init_empty(&Af); oarrdss_init_empty(&bf); oarrdss_init_empty(&Xf);
    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(A)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        int32_t pos_a[DGOK_PAIR_STK], pos_b[DGOK_PAIR_STK], *pa = NULL, *pb = NULL;
        if (!plan.path0){
            bases_t ka = oarrdss_nbases(A), kb = oarrdss_nbases(b), u;
            pa = (ka <= DGOK_PAIR_STK) ? pos_a : (int32_t*)malloc((size_t)ka * sizeof(int32_t));
            pb = (kb <= DGOK_PAIR_STK) ? pos_b : (int32_t*)malloc((size_t)kb * sizeof(int32_t));
            for (u = 0; u < plan.nu; u++){
                if (plan.ia[u] >= 0){ pa[plan.ia[u]] = (int32_t)u; }
                if (plan.ib[u] >= 0){ pb[plan.ib[u]] = (int32_t)u; }
            }
        }
        st = dgot_pack_expand(A, plan.kind, ub, plan.nu, pa, trc, &Af);
        if (st == OTI_OK){ st = dgot_pack_expand(b, plan.kind, ub, plan.nu, pb, trc, &bf); }
        if (pa != NULL && pa != pos_a){ free(pa); }
        if (pb != NULL && pb != pos_b){ free(pb); }
        if (st == OTI_OK){ st = dgob_result_shape_kind(&Xf, plan.kind, ub, plan.nu, &Sx, trc, NULL); }
    }
    if (st == OTI_OK){
        st = dgot_lstsq_core(oarrdss_data(&Af), oarrdss_data(&bf), m, n, nrhs, plan.nu,
                             trc, act_A, act_b, tol, oarrdss_data(&Xf));
    }
    if (st == OTI_OK){
        oarrdss_set_act_order(&Xf, act_out);
        st = dgot_finish_out(&Xf, x);
    } else {
        oarrdss_free(&Xf);
    }
    oarrdss_free(&Af);
    oarrdss_free(&bf);
    dgok_pair_free(&plan);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SVD (reduced, decoupled 2x2)     --------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgot_svd_tall(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                         int32_t compute_uv, double tol, coeff_t* U, coeff_t* S, coeff_t* Vt){
    uint64_t sa = m * n, sn = n * n, nblocks = 1u + (uint64_t)k * (uint64_t)trc, i, j;
    coeff_t *Ubuf = NULL, *Vtbuf = NULL, *af = NULL, *work = NULL;
    coeff_t *US = NULL, *US_part = NULL, *F = NULL, *SU = NULL, *SV = NULL;
    coeff_t *FV = NULL, *UtFV = NULL, *X = NULL, *Y = NULL, *Uperp = NULL;
    int *iwork = NULL, lwork = 1, info = 0, st = OTI_OK;
    double wq = 0.0;
    ord_t p;

    if (n == 0 || m == 0){ return OTI_OK; }
    if (!oti_lapack_fits(m) || !oti_lapack_fits(n)){ return OTI_ERR_SIZE; }
    if (act_A > trc){ act_A = trc; }

    if (!compute_uv && trc > 0 && act_A > 0){
        st = dgot_alloc(nblocks * sa, &Ubuf);
        if (st == OTI_OK){ st = dgot_alloc(nblocks * sn, &Vtbuf); }
        if (st != OTI_OK){ goto cleanup; }
        U = Ubuf; Vt = Vtbuf;
    } else if (compute_uv){
        memset(U, 0, (size_t)(nblocks * sa) * sizeof(coeff_t));
        memset(Vt, 0, (size_t)(nblocks * sn) * sizeof(coeff_t));
    }
    memset(S, 0, (size_t)(nblocks * n) * sizeof(coeff_t));

    st = dgot_alloc(sa, &af);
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
        st = dgot_lapack_status(info);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){ st = OTI_ERR_SIZE; }
        if (st == OTI_OK){ st = dgot_alloc((uint64_t)lwork, &work); }
        if (st != OTI_OK){ goto cleanup; }
        oti_dgesdd(jobz, (int)m, (int)n, af, (int)m, S,
                   U != NULL ? U : &dum, (int)(U != NULL ? m : 1),
                   Vt != NULL ? Vt : &dum, (int)(Vt != NULL ? n : 1),
                   work, lwork, iwork, &info);
        st = dgot_lapack_status(info);
        if (st != OTI_OK){ goto cleanup; }
    }

    if (act_A == 0 || trc == 0 || k == 0){ goto cleanup; }

    {
        double smax = (S[0] > 1.0) ? S[0] : 1.0;
        double thresh = (tol < 0.0) ? (1e-12 * smax) : tol;
        for (i = 0; i < n; i++){
            if (S[i] <= thresh){ st = (int)(i + 1); goto cleanup; }
            if (i + 1 < n && fabs(S[i] - S[i + 1]) <= thresh){ st = (int)(i + 1); goto cleanup; }
        }
    }

    st = dgot_alloc(nblocks * sa, &US);
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * sa, &US_part); }
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * sa, &F); }
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * sn, &SU); }
    if (st == OTI_OK){ st = dgot_alloc((uint64_t)k * sn, &SV); }
    if (st == OTI_OK){ st = dgot_alloc(sa, &FV); }
    if (st == OTI_OK){ st = dgot_alloc(sn, &UtFV); }
    if (st == OTI_OK){ st = dgot_alloc(sn, &X); }
    if (st == OTI_OK){ st = dgot_alloc(sn, &Y); }
    if (st == OTI_OK && m > n){ st = dgot_alloc(sa, &Uperp); }
    if (st != OTI_OK){ goto cleanup; }

    for (j = 0; j < n; j++){
        double sj = S[j];
        for (i = 0; i < m; i++){ US[j * m + i] = U[j * m + i] * sj; }
    }

    for (p = 1; p <= trc; p++){
        uint64_t off_p = dgot_ord_off(k, p);
        bases_t u;
        memset(US_part, 0, (size_t)((uint64_t)k * sa) * sizeof(coeff_t));
        memset(F, 0, (size_t)((uint64_t)k * sa) * sizeof(coeff_t));
        memset(SU, 0, (size_t)((uint64_t)k * sn) * sizeof(coeff_t));
        memset(SV, 0, (size_t)((uint64_t)k * sn) * sizeof(coeff_t));

        if (p <= act_A){
            uint64_t ao = off_p * sa;
            for (i = 0; i < (uint64_t)k * sa; i++){ F[i] = -A[ao + i]; }
        }
        if (p >= 2){
            dgot_mul_diag_order_acc(U, 1, (ord_t)(p - 1), S, 1, (ord_t)(p - 1),
                                    k, p, m, n, 1.0, US_part);
            for (u = 0; u < k; u++){
                oti_dgemm('N', 'N', (int)m, (int)n, (int)n, 1.0,
                          US_part + (uint64_t)u * sa, (int)m,
                          Vt, (int)n, 1.0, F + (uint64_t)u * sa, (int)m);
            }
            st = dgot_mat_order_acc('N', 'N', US, 1, (ord_t)(p - 1), Vt, 1, (ord_t)(p - 1),
                                    k, p, m, n, n, 1.0, F);
            if (st == OTI_OK){
                st = dgot_mat_order_acc('T', 'N', U, 1, (ord_t)(p - 1), U, 1, (ord_t)(p - 1),
                                        k, p, n, m, n, 1.0, SU);
            }
            if (st == OTI_OK){
                st = dgot_mat_order_acc('N', 'T', Vt, 1, (ord_t)(p - 1), Vt, 1, (ord_t)(p - 1),
                                        k, p, n, n, n, 1.0, SV);
            }
            if (st != OTI_OK){ goto cleanup; }
        }

        for (u = 0; u < k; u++){
            const coeff_t* Fd = F + (uint64_t)u * sa;
            const coeff_t* SUd = SU + (uint64_t)u * sn;
            const coeff_t* SVd = SV + (uint64_t)u * sn;
            coeff_t* Ud = U + (off_p + (uint64_t)u) * sa;
            coeff_t* Sd = S + (off_p + (uint64_t)u) * n;
            coeff_t* Vtd = Vt + (off_p + (uint64_t)u) * sn;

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

            oti_dgemm('N', 'N', (int)m, (int)n, (int)n, 1.0, U, (int)m, X, (int)n, 0.0, Ud, (int)m);
            if (m > n){
                memcpy(Uperp, FV, (size_t)sa * sizeof(coeff_t));
                oti_dgemm('N', 'N', (int)m, (int)n, (int)n, -1.0, U, (int)m, UtFV, (int)n,
                          1.0, Uperp, (int)m);
                for (j = 0; j < n; j++){
                    double inv_s = -1.0 / S[j];
                    for (i = 0; i < m; i++){ Ud[j * m + i] += inv_s * Uperp[j * m + i]; }
                }
            }
            oti_dgemm('T', 'N', (int)n, (int)n, (int)n, 1.0, Y, (int)n, Vt, (int)n, 0.0, Vtd, (int)n);
            if (p < trc){
                coeff_t* USd = US + (off_p + (uint64_t)u) * sa;
                const coeff_t* UPd = US_part + (uint64_t)u * sa;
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
    free(Uperp); free(Y); free(X); free(UtFV); free(FV);
    free(SV); free(SU); free(F); free(US_part); free(US);
    free(work); free(iwork); free(af); free(Vtbuf); free(Ubuf);
    return st;
}

static int dgot_svd_core(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                         int32_t compute_uv, double tol, coeff_t* U, coeff_t* S, coeff_t* Vt){
    uint64_t nblocks = 1u + (uint64_t)k * (uint64_t)trc, sa = m * n, b, i, j;
    coeff_t *At = NULL, *Ut = NULL, *Vtt = NULL;
    int st;

    if (m >= n){
        return dgot_svd_tall(A, m, n, k, trc, act_A, compute_uv, tol, U, S, Vt);
    }

    st = dgot_alloc(nblocks * sa, &At);
    if (st == OTI_OK && compute_uv){
        st = dgot_alloc(nblocks * sa, &Ut);
        if (st == OTI_OK){ st = dgot_alloc(nblocks * m * m, &Vtt); }
    }
    if (st != OTI_OK){
        free(Vtt); free(Ut); free(At);
        return st;
    }

    for (b = 0; b < nblocks; b++){
        const coeff_t* Ab = A + b * sa;
        coeff_t* Atb = At + b * sa;
        for (j = 0; j < n; j++){
            for (i = 0; i < m; i++){ Atb[i * n + j] = Ab[j * m + i]; }
        }
    }

    st = dgot_svd_tall(At, n, m, k, trc, act_A, compute_uv, tol, Ut, S, Vtt);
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

    free(Vtt); free(Ut); free(At);
    return st;
}

int oarrdss_svd_to(const oarrdss_t* A, int32_t compute_uv, double tol,
                   oarrdss_t* U, oarrdss_t* s, oarrdss_t* Vt){
    oarrdss_t Af, Uf, sf, Vtf;
    dgob_shape_t Sa, Su, Ss, Svt;
    uint64_t m, n, r;
    bases_t k;
    ord_t trc, act_A, act_out;
    int st;

    if (A == NULL || s == NULL || dgob_check_kind(A) != OTI_OK || dgob_check_kind(s) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (compute_uv && (U == NULL || Vt == NULL
                       || dgob_check_kind(U) != OTI_OK || dgob_check_kind(Vt) != OTI_OK)){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(A) != 2){ return OTI_ERR_SIZE; }

    m = oarrdss_nrows(A);
    n = oarrdss_ncols(A);
    r = (m < n) ? m : n;
    k = oarrdss_nbases(A);
    trc = oarrdss_trc_order(A);
    act_A = dgoa_clip_act(A, trc);
    act_out = (act_A > 0) ? trc : 0;

    Sa  = dgob_shape2(m, n, ND_LAYOUT_F);
    Su  = dgob_shape2(m, r, ND_LAYOUT_F);
    Ss.sdim = 1; Ss.layout = ND_LAYOUT_F; Ss.ext[0] = r;
    Svt = dgob_shape2(r, n, ND_LAYOUT_F);

    oarrdss_init_empty(&Af); oarrdss_init_empty(&Uf);
    oarrdss_init_empty(&sf); oarrdss_init_empty(&Vtf);

    st = dgob_pack(A, &Sa, &Af);
    if (st == OTI_OK){ st = dgob_result_shape_kind(&sf, dgob_kind_of(A), oarrdss_bases(A), k, &Ss, trc, NULL); }
    if (st == OTI_OK && compute_uv){
        st = dgob_result_shape_kind(&Uf, dgob_kind_of(A), oarrdss_bases(A), k, &Su, trc, NULL);
        if (st == OTI_OK){
            st = dgob_result_shape_kind(&Vtf, dgob_kind_of(A), oarrdss_bases(A), k, &Svt, trc, NULL);
        }
    }
    if (st == OTI_OK){
        st = dgot_svd_core(oarrdss_data(&Af), m, n, k, trc, act_A, compute_uv, tol,
                           compute_uv ? oarrdss_data(&Uf) : NULL,
                           oarrdss_data(&sf),
                           compute_uv ? oarrdss_data(&Vtf) : NULL);
    }
    if (st == OTI_OK){
        oarrdss_set_act_order(&sf, act_out);
        if (compute_uv){
            oarrdss_set_act_order(&Uf, act_out);
            oarrdss_set_act_order(&Vtf, act_out);
        }
        st = dgot_finish_out(&sf, s);
        if (st == OTI_OK && compute_uv){
            st = dgot_finish_out(&Uf, U);
            if (st == OTI_OK){ st = dgot_finish_out(&Vtf, Vt); }
            else { oarrdss_free(&Vtf); }
        } else {
            oarrdss_free(&Uf); oarrdss_free(&Vtf);
        }
    } else {
        oarrdss_free(&sf); oarrdss_free(&Uf); oarrdss_free(&Vtf);
    }
    oarrdss_free(&Af);
    return st;
}
