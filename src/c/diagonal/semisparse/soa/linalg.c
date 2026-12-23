// Diagonal semi-sparse SoA Tier-1 linear algebra: LU, batched dgetrs solve, inv, det, Bird's exact
// det, and stacked batch drivers (PLAN-diagonal.md Phase 2).
// Unity-included from src/c/diagonal.c; static prefix: dgol_.
//
// Zero precomputed multiplication tables; zero dhelpl_t; zero #pragma omp critical.

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     LU FACTORIZATION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_lu_factor(const oarrdss_t* A, oarrdss_lu_t* lu){
    int info = 0, st;
    uint64_t n;

    if (A == NULL || lu == NULL || dgob_check_kind(A) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&lu->A);
    lu->p_ipiv = NULL;

    n = oarrdss_nrows(A);
    if (oarrdss_ndim(A) != 2 || n != oarrdss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    {
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &lu->A);
    }
    if (st != OTI_OK){
        oarrdss_free(&lu->A);
        return (st == OTI_ERR_MEMORY) ? OTI_ERR_MEMORY : st;
    }

    lu->p_ipiv = (int*)malloc((size_t)n * sizeof(int) + 1);
    if (lu->p_ipiv == NULL){
        oarrdss_free(&lu->A);
        return OTI_ERR_MEMORY;
    }

    if (n > 0){
        oti_dgetrf((int)n, (int)n, oarrdss_data(&lu->A), (int)n, lu->p_ipiv, &info);
        if (info < 0){
            oarrdss_lu_free(lu);
            return OTI_ERR_ARGUMENT;
        }
    }
    return info;
}

void oarrdss_lu_free(oarrdss_lu_t* lu){
    if (lu == NULL){
        return;
    }
    oarrdss_free(&lu->A);
    free(lu->p_ipiv);
    lu->p_ipiv = NULL;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BATCHED dgetrs SOLVE     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_lu_solve(const oarrdss_lu_t* lu, const oarrdss_t* b, oarrdss_t* x){
    const oarrdss_t* A;
    oarrdss_t b_pack, local;
    const oarrdss_t* b_use = b;
    dgok_pair_plan_t plan;
    dgob_shape_t S;
    uint64_t n, m, sa, sx, i;
    bases_t ka, kb, nu, u;
    ord_t trc_a, trc_b, trc, act_a, act_b, act, p, s;
    const coeff_t *Au, *Bu;
    coeff_t *X;
    int info = 0, st = OTI_OK;

    if (lu == NULL || x == NULL || dgob_check_kind(&lu->A) != OTI_OK
        || dgob_check_kind(x) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(x)){
        return OTI_ERR_READONLY;
    }
    if (b == NULL || dgob_check_kind(b) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    A = &lu->A;
    n = oarrdss_nrows(A);

    if (oarrdss_ndim(b) == 1){
        m = 1;
        S = dgob_shape_f(b);
    } else if (oarrdss_ndim(b) == 2){
        m = oarrdss_ncols(b);
        S = dgob_shape2(n, m, ND_LAYOUT_F);
    } else {
        return OTI_ERR_SIZE;
    }

    if (oarrdss_ndim(A) != 2 || n != oarrdss_ncols(A)
        || oarrdss_nrows(b) != n || !oti_lapack_fits(n) || !oti_lapack_fits(m)){
        return OTI_ERR_SIZE;
    }
    if (n > 0 && lu->p_ipiv == NULL){
        return OTI_ERR_ARGUMENT;
    }
    for (i = 0; i < n; i++){
        if (lu->p_ipiv[i] < 1 || (uint64_t)lu->p_ipiv[i] > n){
            return OTI_LINALG_ERR_PIVOT;
        }
    }
    for (i = 0; i < n; i++){
        if (oarrdss_data(A)[i + i * n] == 0.0){
            return (int)(i + 1);
        }
    }

    oarrdss_init_empty(&b_pack);
    oarrdss_init_empty(&local);

    if (!dgob_canon(b)){
        dgob_shape_t Sb = dgob_shape_f(b);
        st = dgob_pack(b, &Sb, &b_pack);
        if (st != OTI_OK){
            return st;
        }
        b_use = &b_pack;
    }

    ka    = oarrdss_nbases(A);
    kb    = oarrdss_nbases(b_use);
    trc_a = oarrdss_trc_order(A);
    trc_b = oarrdss_trc_order(b_use);
    trc   = (trc_a > trc_b) ? trc_a : trc_b;
    act_a = dgoa_clip_act(A, trc);
    act_b = dgoa_clip_act(b_use, trc);
    act   = (act_a > 0) ? trc : act_b;

    st = dgok_pair_init(A, b_use, &plan);
    if (st != OTI_OK){
        oarrdss_free(&b_pack);
        return st;
    }
    nu = plan.nu;

    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(A)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&local, plan.kind, ub, nu, &S, trc, NULL);
    }
    if (st != OTI_OK){
        dgok_pair_free(&plan);
        oarrdss_free(&b_pack);
        return st;
    }

    sa = n * n;
    sx = n * m;
    Au = oarrdss_data(A);
    Bu = oarrdss_data(b_use);
    X  = oarrdss_data(&local);

    if (sx > 0){
        memset(X, 0, (size_t)local.blocks.shape[0] * (size_t)sx * sizeof(coeff_t));

        // Order 0: X_0 = LU^{-1} B_0.
        memcpy(X, Bu, (size_t)sx * sizeof(coeff_t));
        oti_dgetrs('N', (int)n, (int)m, Au, (int)n, lu->p_ipiv, X, (int)n, &info);
        if (info != 0){
            st = (info < 0) ? OTI_ERR_ARGUMENT : info;
            goto cleanup;
        }

        // Order-by-order lifting: one batched BLAS-3 dgetrs per order across all nu bases.
        for (p = 1; p <= act && nu > 0; p++){
            coeff_t* Xp_base = X + oarrdss_order_offset(nu, p) * sx;
            for (u = 0; u < nu; u++){
                int32_t ia = plan.path0 ? (int32_t)u : plan.ia[u];
                int32_t ib = plan.path0 ? (int32_t)u : plan.ib[u];
                coeff_t* Xpu = Xp_base + (uint64_t)u * sx;
                if (ib >= 0 && p <= act_b){
                    memcpy(Xpu, Bu + oarrdss_block_index(kb, p, (bases_t)ib) * sx,
                           (size_t)sx * sizeof(coeff_t));
                }
                if (ia >= 0 && act_a > 0){
                    ord_t shi = (p < act_a) ? p : act_a;
                    for (s = 1; s <= shi; s++){
                        const coeff_t* Asu = Au + oarrdss_block_index(ka, s, (bases_t)ia) * sa;
                        const coeff_t* Xr  = (p == s) ? X
                            : (X + oarrdss_block_index(nu, (ord_t)(p - s), u) * sx);
                        oti_dgemm('N', 'N', (int)n, (int)m, (int)n,
                                  -1.0, Asu, (int)n, Xr, (int)n, 1.0, Xpu, (int)n);
                    }
                }
            }

            if (oti_lapack_fits((uint64_t)nu * m)){
                oti_dgetrs('N', (int)n, (int)((uint64_t)nu * m),
                           Au, (int)n, lu->p_ipiv, Xp_base, (int)n, &info);
                if (info != 0){
                    st = (info < 0) ? OTI_ERR_ARGUMENT : info;
                    goto cleanup;
                }
            } else {
                for (u = 0; u < nu; u++){
                    oti_dgetrs('N', (int)n, (int)m, Au, (int)n, lu->p_ipiv,
                               Xp_base + (uint64_t)u * sx, (int)n, &info);
                    if (info != 0){
                        st = (info < 0) ? OTI_ERR_ARGUMENT : info;
                        goto cleanup;
                    }
                }
            }
        }
    }

    oarrdss_set_act_order(&local, act);

cleanup:
    dgok_pair_free(&plan);
    oarrdss_free(&b_pack);
    if (st == OTI_OK){
        st = dgob_store(&local, x);
    } else {
        oarrdss_free(&local);
    }
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SOLVE & INVERSE (2-D & STACKED)     -----------------------------
// -------------------------------------------------------------------------------------------------------

static int dgol_solve_2d(const oarrdss_t* K, const oarrdss_t* b, oarrdss_t* x){
    oarrdss_lu_t lu;
    int st;
    st = oarrdss_lu_factor(K, &lu);
    if (st == OTI_OK){
        st = oarrdss_lu_solve(&lu, b, x);
    }
    oarrdss_lu_free(&lu);
    return st;
}

// sum_i |x[i]| with 8 partial sums (vectorizes without -ffast-math).
static double dgol_asum(const coeff_t* x, uint64_t cnt){
    double r[8] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    uint64_t i = 0;
    int j;
    for (; i + 8 <= cnt; i += 8){
        for (j = 0; j < 8; j++){ r[j] += fabs(x[i + (uint64_t)j]); }
    }
    for (; i < cnt; i++){ r[0] += fabs(x[i]); }
    return ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
}

// max_j sum_i |a_ij| for an n x n matrix with strides rs, cs (in elements); NaN if any entry is NaN.
static double dgol_norm1(const coeff_t* a, int64_t rs, int64_t cs, uint64_t n){
    double mx = 0.0;
    uint64_t i, j;
    for (j = 0; j < n; j++){
        const coeff_t* c = a + (int64_t)j * cs;
        double t = 0.0;
        if (rs == 1){
            t = dgol_asum(c, n);
        } else {
            for (i = 0; i < n; i++){ t += fabs(c[(int64_t)i * rs]); }
        }
        if (t != t){ return t; }
        if (t > mx){ mx = t; }
    }
    return mx;
}

// Largest |X_0| |r| / |X_0 r| for which inv uses the product X_0 r instead of dgetrs. It keeps the
// average error and the average residual A X - I within about 2x of dgetrs; without a limit the
// residual grows with cond(A0) when A_q is A0 with scaled columns (500x at 1e4).
#define DGOL_INV_GROWTH 30.0

// Up to this n (<= 15) dgol_mul uses unrolled loops instead of dgemm. Lower where the compiler's default
// vectors are narrower than the ones BLAS uses.
#if defined(__aarch64__) || defined(_M_ARM64)
#define DGOL_INLINE_N 15
#else
#define DGOL_INLINE_N 8
#endif

// C = A * B (sub == 0) or C -= A * B (sub == 1) with A n x n, B and C n x m. The callers pass a constant
// n so that the compiler unrolls the loops over it.
static inline void dgol_mul_fixed(const int n, int m, int sub, const coeff_t* A, const coeff_t* B,
                                  coeff_t* C){
    int i, j, l;
    for (j = 0; j < m; j++, B += n, C += n){
        double t[DGOL_INLINE_N];
        for (i = 0; i < n; i++){ t[i] = A[i] * B[0]; }
        for (l = 1; l < n; l++){
            for (i = 0; i < n; i++){ t[i] += A[i + l * n] * B[l]; }
        }
        if (sub){
            for (i = 0; i < n; i++){ C[i] -= t[i]; }
        } else {
            for (i = 0; i < n; i++){ C[i] = t[i]; }
        }
    }
}

// Same product for any n: unrolled where the overhead of a BLAS call dominates, else dgemm.
static void dgol_mul(int n, int m, int sub, const coeff_t* A, const coeff_t* B, coeff_t* C){
    switch (n <= DGOL_INLINE_N ? n : 0){
        case 1: dgol_mul_fixed(1, m, sub, A, B, C); break;
        case 2: dgol_mul_fixed(2, m, sub, A, B, C); break;
        case 3: dgol_mul_fixed(3, m, sub, A, B, C); break;
        case 4: dgol_mul_fixed(4, m, sub, A, B, C); break;
        case 5: dgol_mul_fixed(5, m, sub, A, B, C); break;
        case 6: dgol_mul_fixed(6, m, sub, A, B, C); break;
        case 7: dgol_mul_fixed(7, m, sub, A, B, C); break;
        case 8: dgol_mul_fixed(8, m, sub, A, B, C); break;
#if DGOL_INLINE_N > 8
        case 9: dgol_mul_fixed(9, m, sub, A, B, C); break;
        case 10: dgol_mul_fixed(10, m, sub, A, B, C); break;
        case 11: dgol_mul_fixed(11, m, sub, A, B, C); break;
        case 12: dgol_mul_fixed(12, m, sub, A, B, C); break;
        case 13: dgol_mul_fixed(13, m, sub, A, B, C); break;
        case 14: dgol_mul_fixed(14, m, sub, A, B, C); break;
        case 15: dgol_mul_fixed(15, m, sub, A, B, C); break;
#endif
        default:
            oti_dgemm('N', 'N', n, m, n, sub ? -1.0 : 1.0, A, n, B, n, sub ? 1.0 : 0.0, C, n);
    }
}

// x = A0^{-1} x for ncol columns, in as few dgetrs calls as a LAPACK int allows. Returns its info.
static int dgol_lu_cols(const coeff_t* lu, const int* ipiv, uint64_t n, uint64_t ncol, coeff_t* x){
    int info = 0;
    while (ncol > 0 && info == 0){
        int c = oti_lapack_fits(ncol) ? (int)ncol : INT_MAX;
        oti_dgetrs('N', (int)n, c, lu, (int)n, ipiv, x, (int)n, &info);
        x    += (uint64_t)c * n;
        ncol -= (uint64_t)c;
    }
    return info;
}

// Lists in idx which of the m columns of x = X_0 r cancelled: |X_0|_1 |r_j|_1 > DGOL_INV_GROWTH |x_j|_1,
// with nx0 = |X_0|_1. Returns their number.
static uint64_t dgol_inv_cancelled(const coeff_t* r, const coeff_t* x, uint64_t n, uint64_t m,
                                   double nx0, uint64_t* idx){
    uint64_t j, c = 0;
    for (j = 0; j < m; j++){
        // Written so that NaN counts as cancelled.
        if (!(nx0 * dgol_asum(r + j * n, n) <= DGOL_INV_GROWTH * dgol_asum(x + j * n, n))){
            idx[c++] = j;
        }
    }
    return c;
}

// Orders 1..trc of X = A^{-1} from the residual R(X) = A X - I = 0. The tangent dR/dX is A0 for every
// order and basis; each basis has its own residual because the algebra has no cross terms:
//   A0 X_p = -r_p,   r_p = sum_{s=1}^{min(p, act)} A_s X_{p-s}
// f holds the blocks of A with A0 replaced by its LU factors; X holds X_0 = A0^{-1} on entry and
// k * trc blocks for the rest. With the workspace W (k * n * n) the tangent solve is the product
// -X_0 r_p, else (W == NULL) dgetrs.
// X_0 has an error of about eps cond(A0), so the product is as accurate as dgetrs only while
// |X_0| |r_p| stays near |X_p|. nx0 = |X_0|_1 > 0 checks this for each column (idx: room for n
// indices); 0 skips the check. dgetrs solves the columns that fail, and everything that is left once
// most of a group fails. The first group has only 4 columns, to waste little when all of them cancel.
// Returns the info of dgetrs (0 on success).
static int dgol_inv_orders(const coeff_t* f, const int* ipiv, uint64_t n, bases_t k, ord_t act,
                           ord_t trc, coeff_t* X, coeff_t* W, double nx0, uint64_t* idx){
    const int in = (int)n;
    const uint64_t nn = n * n;
    const uint64_t ncol = (uint64_t)k * n;
    const uint64_t step = (nx0 <= 0.0 && oti_lapack_fits(ncol)) ? ncol : n;
    uint64_t j, m;
    bases_t u;
    ord_t p, s;
    int info;

    for (p = 1; p <= trc; p++){
        coeff_t* Xp = X + oarrdss_order_offset(k, p) * nn;
        coeff_t* R  = (W != NULL) ? W : Xp;     // -r_p
        memset(R, 0, (size_t)k * (size_t)nn * sizeof(coeff_t));
        for (u = 0; u < k; u++){
            for (s = 1; s <= p && s <= act; s++){
                const coeff_t* As = f + oarrdss_block_index(k, s, u) * nn;
                const coeff_t* Xr = (p == s) ? X : X + oarrdss_block_index(k, (ord_t)(p - s), u) * nn;
                dgol_mul(in, in, 1, As, Xr, R + (uint64_t)u * nn);
            }
        }
        for (j = 0; j < ncol && W != NULL; j += m){
            m = (nx0 > 0.0 && p == 1 && j == 0 && n > 8) ? 4 : step;
            if (m > ncol - j){ m = ncol - j; }
            dgol_mul(in, (int)m, 0, X, R + j * n, Xp + j * n);
            if (nx0 > 0.0){
                coeff_t *Rj = R + j * n, *Xj = Xp + j * n;
                uint64_t i, bad = dgol_inv_cancelled(Rj, Xj, n, m, nx0, idx);
                if (2u * bad > m){
                    W = NULL;
                    break;
                }
                if (bad > 0){
                    // Solve them together, gathered at the front of this group of R.
                    for (i = 0; i < bad; i++){
                        memmove(Rj + i * n, Rj + idx[i] * n, (size_t)n * sizeof(coeff_t));
                    }
                    info = dgol_lu_cols(f, ipiv, n, bad, Rj);
                    if (info != 0){ return info; }
                    for (i = 0; i < bad; i++){
                        memcpy(Xj + idx[i] * n, Rj + i * n, (size_t)n * sizeof(coeff_t));
                    }
                }
            }
        }
        if (j < ncol){
            if (R != Xp){ memcpy(Xp + j * n, R + j * n, (size_t)((ncol - j) * n) * sizeof(coeff_t)); }
            info = dgol_lu_cols(f, ipiv, n, ncol - j, Xp + j * n);
            if (info != 0){ return info; }
        }
    }
    return 0;
}

static int dgol_inv_2d(const oarrdss_t* A, oarrdss_t* res){
    oarrdss_lu_t lu;
    oarrdss_t local;
    dgob_shape_t S;
    uint64_t n, i;
    bases_t k;
    ord_t trc, act;
    coeff_t* X;
    int info = 0, st;

    oarrdss_init_empty(&local);
    st = oarrdss_lu_factor(A, &lu);
    if (st != OTI_OK){ goto cleanup; }

    n   = oarrdss_nrows(A);
    k   = oarrdss_nbases(A);
    trc = oarrdss_trc_order(A);
    act = (k > 0) ? dgoa_clip_act(A, trc) : 0;
    S   = dgob_shape2(n, n, ND_LAYOUT_F);
    st  = dgob_result_shape_kind(&local, dgob_kind_of(A), oarrdss_bases(A), k, &S, trc, NULL);
    if (st != OTI_OK){ goto cleanup; }

    if (n > 0){
        X = oarrdss_data(&local);
        memset(X, 0, (size_t)local.blocks.shape[0] * (size_t)(n * n) * sizeof(coeff_t));
        for (i = 0; i < n; i++){ X[i + i * n] = 1.0; }
        oti_dgetrs('N', (int)n, (int)n, oarrdss_data(&lu.A), (int)n, lu.p_ipiv, X, (int)n, &info);
        if (info == 0 && act > 0){
            // The cancellation is at most cond_1(A0): no check needed for well-conditioned A0.
            double nx0 = dgol_norm1(X, 1, (int64_t)n, n);
            double na0 = dgol_norm1(oarrdss_data(A), A->blocks.strides[1], A->blocks.strides[2], n);
            coeff_t* W = (coeff_t*)malloc((size_t)k * (size_t)(n * n) * sizeof(coeff_t));
            uint64_t* idx = (uint64_t*)malloc((size_t)n * sizeof(uint64_t));
            // Without memory for the workspace, dgetrs works in place.
            info = dgol_inv_orders(oarrdss_data(&lu.A), lu.p_ipiv, n, k, act, trc, X,
                                   (idx != NULL && nx0 > 0.0) ? W : NULL,
                                   (na0 * nx0 <= DGOL_INV_GROWTH) ? 0.0 : nx0, idx);
            free(idx);
            free(W);
        }
        if (info != 0){
            st = (info < 0) ? OTI_ERR_ARGUMENT : info;
            goto cleanup;
        }
    }
    oarrdss_set_act_order(&local, (oarrdss_act_order(A) > 0) ? trc : 0);

cleanup:
    oarrdss_lu_free(&lu);
    if (st == OTI_OK){ return dgob_store(&local, res); }
    oarrdss_free(&local);
    return st;
}

typedef struct {
    const oarrdss_t* K;
    const oarrdss_t* b;
    oarrdss_t*       x;
    int32_t          bdim;
    int32_t          b_is_vec;
    int32_t          is_inv;
    int64_t          bshape[DGOB_MAX_SDIM];
    int64_t          k_bstr[DGOB_MAX_SDIM];
    int64_t          b_bstr[DGOB_MAX_SDIM];
    int64_t          x_bstr[DGOB_MAX_SDIM];
    uint64_t         n, m;
    int*             statuses;
} dgol_batch_arg_t;

static int dgol_batch_chunk(void* varg, int64_t idx, int32_t worker){
    dgol_batch_arg_t* g = (dgol_batch_arg_t*)varg;
    int64_t rem = idx, koff = 0, boff = 0, xoff = 0;
    int32_t d;
    oarrdss_t vk, vb, tmp;
    int st;
    (void)worker;

    for (d = g->bdim - 1; d >= 0; d--){
        int64_t coord = rem % g->bshape[d];
        rem /= g->bshape[d];
        koff += coord * g->k_bstr[d];
        boff += coord * g->b_bstr[d];
        xoff += coord * g->x_bstr[d];
    }

    oarrdss_init_empty(&vk);
    oarrdss_init_empty(&vb);
    oarrdss_init_empty(&tmp);

    vk.blocks.ndim = 3; vk.blocks.dtype = OTI_F64; vk.blocks.buf = g->K->blocks.buf;
    vk.blocks.data = oarrdss_data(g->K) + koff;
    vk.blocks.shape[0] = g->K->blocks.shape[0]; vk.blocks.strides[0] = g->K->blocks.strides[0];
    vk.blocks.shape[1] = (int64_t)g->n; vk.blocks.strides[1] = g->K->blocks.strides[g->K->blocks.ndim - 2];
    vk.blocks.shape[2] = (int64_t)g->n; vk.blocks.strides[2] = g->K->blocks.strides[g->K->blocks.ndim - 1];
    vk.meta = g->K->meta; vk.cap = g->K->cap; vk.flags = OARR_VIEW;
    nd_update_flags(&vk.blocks);

    if (g->is_inv){
        st = dgol_inv_2d(&vk, &tmp);
    } else {
        vb.blocks.dtype = OTI_F64; vb.blocks.buf = g->b->blocks.buf;
        vb.blocks.data  = oarrdss_data(g->b) + boff;
        vb.blocks.shape[0] = g->b->blocks.shape[0]; vb.blocks.strides[0] = g->b->blocks.strides[0];
        if (g->b_is_vec){
            vb.blocks.ndim = 2;
            vb.blocks.shape[1] = (int64_t)g->n;
            vb.blocks.strides[1] = g->b->blocks.strides[1];
        } else {
            vb.blocks.ndim = 3;
            vb.blocks.shape[1] = (int64_t)g->n; vb.blocks.strides[1] = g->b->blocks.strides[g->b->blocks.ndim - 2];
            vb.blocks.shape[2] = (int64_t)g->m; vb.blocks.strides[2] = g->b->blocks.strides[g->b->blocks.ndim - 1];
        }
        vb.meta = g->b->meta; vb.cap = g->b->cap; vb.flags = OARR_VIEW;
        nd_update_flags(&vb.blocks);
        st = dgol_solve_2d(&vk, &vb, &tmp);
    }

    if (st == OTI_OK){
        uint64_t nb = (uint64_t)g->x->blocks.shape[0];
        uint64_t blk_i, sx = g->n * g->m, r, c;
        int64_t xs1 = g->x->blocks.strides[g->x->blocks.ndim - (g->b_is_vec ? 1 : 2)];
        int64_t xs2 = g->b_is_vec ? 0 : g->x->blocks.strides[g->x->blocks.ndim - 1];
        for (blk_i = 0; blk_i < nb; blk_i++){
            const coeff_t* src_b = oarrdss_data(&tmp) + blk_i * sx;
            coeff_t* dst_b = oarrdss_data(g->x) + xoff + (int64_t)blk_i * g->x->blocks.strides[0];
            for (c = 0; c < g->m; c++){
                for (r = 0; r < g->n; r++){
                    dst_b[(int64_t)r * xs1 + (int64_t)c * xs2] = src_b[r + c * g->n];
                }
            }
        }
    }
    oarrdss_free(&tmp);
    g->statuses[idx] = st;
    return OTI_OK;
}

int oarrdss_solve_to(const oarrdss_t* K, const oarrdss_t* b, oarrdss_t* x){
    int32_t nk, nb, b_is_vec, bdk, bdb, bdim, d;
    int64_t bshape[DGOB_MAX_SDIM], k_bstr[DGOB_MAX_SDIM], b_bstr[DGOB_MAX_SDIM];
    int64_t nbatch = 1, i;
    dgob_shape_t Sx;
    dgok_pair_plan_t plan;
    oarrdss_t local;
    ord_t trc, act_k, act_b, act;
    uint64_t n, m;
    dgol_batch_arg_t arg;
    int st;

    if (K == NULL || b == NULL || x == NULL
        || dgob_check_kind(K) != OTI_OK || dgob_check_kind(b) != OTI_OK
        || dgob_check_kind(x) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(x)){
        return OTI_ERR_READONLY;
    }

    nk = oarrdss_ndim(K);
    nb = oarrdss_ndim(b);
    if (nk < 2 || nb < 1){
        return OTI_ERR_SIZE;
    }
    if (nk == 2 && nb <= 2){
        return dgol_solve_2d(K, b, x);
    }

    n = (uint64_t)K->blocks.shape[nk];
    if ((uint64_t)K->blocks.shape[nk - 1] != n){
        return OTI_ERR_SIZE;
    }
    b_is_vec = (nb == 1);
    m = b_is_vec ? 1u : (uint64_t)b->blocks.shape[nb];
    if ((uint64_t)b->blocks.shape[b_is_vec ? 1 : (nb - 1)] != n){
        return OTI_ERR_SIZE;
    }

    bdk = nk - 2;
    bdb = b_is_vec ? 0 : (nb - 2);
    bdim = (bdk > bdb) ? bdk : bdb;
    for (d = 0; d < bdim; d++){
        int32_t ik = d - (bdim - bdk);
        int32_t ib = d - (bdim - bdb);
        int64_t ek = (ik >= 0) ? K->blocks.shape[1 + ik] : 1;
        int64_t eb = (ib >= 0) ? b->blocks.shape[1 + ib] : 1;
        if (ek == eb){
            bshape[d] = ek;
            k_bstr[d] = (ik >= 0) ? K->blocks.strides[1 + ik] : 0;
            b_bstr[d] = (ib >= 0) ? b->blocks.strides[1 + ib] : 0;
        } else if (ek == 1){
            bshape[d] = eb;
            k_bstr[d] = 0;
            b_bstr[d] = b->blocks.strides[1 + ib];
        } else if (eb == 1){
            bshape[d] = ek;
            k_bstr[d] = K->blocks.strides[1 + ik];
            b_bstr[d] = 0;
        } else {
            return OTI_ERR_SIZE;
        }
        if (bshape[d] == 0){ nbatch = 0; }
        else if (nbatch > 0){ nbatch *= bshape[d]; }
    }

    trc = (oarrdss_trc_order(K) > oarrdss_trc_order(b))
          ? oarrdss_trc_order(K) : oarrdss_trc_order(b);
    act_k = dgoa_clip_act(K, trc);
    act_b = dgoa_clip_act(b, trc);
    act   = (act_k > 0) ? trc : act_b;

    st = dgok_pair_init(K, b, &plan);
    if (st != OTI_OK){ return st; }

    Sx.sdim = bdim + (b_is_vec ? 1 : 2);
    Sx.layout = ND_LAYOUT_F;
    for (d = 0; d < bdim; d++){ Sx.ext[d] = (uint64_t)bshape[d]; }
    Sx.ext[bdim] = n;
    if (!b_is_vec){ Sx.ext[bdim + 1] = m; }

    oarrdss_init_empty(&local);
    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(K)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&local, plan.kind, ub, plan.nu, &Sx, trc, NULL);
    }
    if (st == OTI_OK && nbatch > 0 && n > 0 && m > 0){
        arg.statuses = (int*)calloc((size_t)nbatch, sizeof(int));
        if (arg.statuses == NULL){
            st = OTI_ERR_MEMORY;
        } else {
            arg.K = K; arg.b = b; arg.x = &local;
            arg.bdim = bdim; arg.b_is_vec = b_is_vec; arg.is_inv = 0;
            for (d = 0; d < bdim; d++){
                arg.bshape[d] = bshape[d];
                arg.k_bstr[d] = k_bstr[d];
                arg.b_bstr[d] = b_bstr[d];
                arg.x_bstr[d] = local.blocks.strides[1 + d];
            }
            arg.n = n; arg.m = m;
            oti_parallel_for_blas(NULL, nbatch, dgol_batch_chunk, &arg);
            for (i = 0; i < nbatch; i++){
                if (arg.statuses[i] != OTI_OK){
                    st = arg.statuses[i];
                    break;
                }
            }
            free(arg.statuses);
        }
    }
    oarrdss_set_act_order(&local, act);
    dgok_pair_free(&plan);
    return (st == OTI_OK) ? dgob_store(&local, x) : (oarrdss_free(&local), st);
}

int oarrdss_inv_to(const oarrdss_t* A, oarrdss_t* res){
    int32_t na, bdim, d;
    int64_t nbatch = 1, i;
    dgob_shape_t S;
    oarrdss_t local;
    dgol_batch_arg_t arg;
    uint64_t n;
    int st;

    if (A == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    na = oarrdss_ndim(A);
    if (na < 2){
        return OTI_ERR_SIZE;
    }
    if (na == 2){
        return dgol_inv_2d(A, res);
    }

    n = (uint64_t)A->blocks.shape[na];
    if ((uint64_t)A->blocks.shape[na - 1] != n){
        return OTI_ERR_SIZE;
    }
    bdim = na - 2;
    S = dgob_shape_f(A);
    for (d = 0; d < bdim; d++){
        if (S.ext[d] == 0){ nbatch = 0; }
        else if (nbatch > 0){ nbatch *= (int64_t)S.ext[d]; }
    }

    oarrdss_init_empty(&local);
    st = dgob_result_shape_kind(&local, dgob_kind_of(A), oarrdss_bases(A), oarrdss_nbases(A),
                                &S, oarrdss_trc_order(A), NULL);
    if (st == OTI_OK && nbatch > 0 && n > 0){
        arg.statuses = (int*)calloc((size_t)nbatch, sizeof(int));
        if (arg.statuses == NULL){
            st = OTI_ERR_MEMORY;
        } else {
            arg.K = A; arg.b = NULL; arg.x = &local;
            arg.bdim = bdim; arg.b_is_vec = 0; arg.is_inv = 1;
            for (d = 0; d < bdim; d++){
                arg.bshape[d] = A->blocks.shape[1 + d];
                arg.k_bstr[d] = A->blocks.strides[1 + d];
                arg.b_bstr[d] = 0;
                arg.x_bstr[d] = local.blocks.strides[1 + d];
            }
            arg.n = n; arg.m = n;
            oti_parallel_for_blas(NULL, nbatch, dgol_batch_chunk, &arg);
            for (i = 0; i < nbatch; i++){
                if (arg.statuses[i] != OTI_OK){
                    st = arg.statuses[i];
                    break;
                }
            }
            free(arg.statuses);
        }
    }
    oarrdss_set_act_order(&local, (oarrdss_act_order(A) > 0) ? oarrdss_trc_order(A) : 0);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     DETERMINANT (ERROR & BIRD EXACT)     ----------------------------
// -------------------------------------------------------------------------------------------------------

static int dgol_small_info(const coeff_t* a, uint64_t n){
    coeff_t lu[9];
    int ipiv[3], info = 0;
    memcpy(lu, a, (size_t)(n * n) * sizeof(coeff_t));
    oti_dgetrf((int)n, (int)n, lu, (int)n, ipiv, &info);
    return info;
}

// Bird's division-free determinant over diagonal OTI scalars (power-of-two scaling per row).
static int dgol_det_bird(const oarrdss_t* A, dssotinum_t* res){
    uint64_t n = oarrdss_nrows(A), i, j, r, c;
    bases_t k = oarrdss_nbases(A);
    ord_t trc = oarrdss_trc_order(A);
    int64_t exp_sum = 0;
    oarrdss_t As, X, mu, tmp;
    int st = OTI_OK;

    oarrdss_init_empty(&As);
    oarrdss_init_empty(&X);
    oarrdss_init_empty(&mu);
    oarrdss_init_empty(&tmp);

    st = oarrdss_copy_to(A, &As);
    if (st != OTI_OK){ return st; }

    // Power-of-two row scaling to prevent overflow/underflow without altering rounding.
    {
        coeff_t* d = oarrdss_data(&As);
        uint64_t sz = n * n, nb = (uint64_t)As.blocks.shape[0], b;
        for (i = 0; i < n; i++){
            double mx = 0.0;
            int e2 = 0;
            for (b = 0; b < nb; b++){
                for (j = 0; j < n; j++){
                    double av = fabs(d[b * sz + i + j * n]);
                    if (av > mx){ mx = av; }
                }
            }
            if (mx > 0.0 && isfinite(mx)){
                (void)frexp(mx, &e2);
                double sc = ldexp(1.0, -e2);
                exp_sum += e2;
                for (b = 0; b < nb; b++){
                    for (j = 0; j < n; j++){
                        d[b * sz + i + j * n] *= sc;
                    }
                }
            }
        }
    }

    // X starts as As; mu is strictly upper-triangular negated prefix sums.
    st = oarrdss_copy_to(&As, &X);
    for (r = 0; r + 1 < n && st == OTI_OK; r++){
        st = dgob_result_shape_kind(&mu, dgob_kind_of(&As), oarrdss_bases(&As), k,
                                    &(dgob_shape_t){2, ND_LAYOUT_F, {n, n}}, trc, NULL);
        if (st != OTI_OK){ break; }
        {
            uint64_t sz = n * n, nb = (uint64_t)mu.blocks.shape[0], b;
            coeff_t* md = oarrdss_data(&mu);
            const coeff_t* xd = oarrdss_data(&X);
            memset(md, 0, (size_t)nb * (size_t)sz * sizeof(coeff_t));
            for (i = 0; i < n; i++){
                for (j = i + 1; j < n; j++){
                    for (b = 0; b < nb; b++){
                        md[b * sz + i + j * n] = xd[b * sz + i + j * n];
                    }
                }
            }
            for (i = 0; i < n; i++){
                coeff_t* s_buf = (coeff_t*)calloc((size_t)nb, sizeof(coeff_t));
                if (s_buf == NULL){ st = OTI_ERR_MEMORY; break; }
                for (c = i + 1; c < n; c++){
                    for (b = 0; b < nb; b++){
                        s_buf[b] += xd[b * sz + c + c * n];
                    }
                }
                for (b = 0; b < nb; b++){
                    md[b * sz + i + i * n] = -s_buf[b];
                }
                free(s_buf);
            }
            if (st != OTI_OK){ break; }
            oarrdss_set_act_order(&mu, oarrdss_act_order(&X));
        }
        st = dgoa_matmul_2d(&mu, &As, 0, &tmp);
        if (st == OTI_OK){
            dgob_move(&tmp, &X);
        }
    }

    if (st == OTI_OK){
        st = oarrdss_get_item_to(0, 0, &X, res);
        if (st == OTI_OK){
            if ((n & 1u) == 0u){
                res->re = -res->re;
                if (res->p_im != NULL && k > 0 && trc > 0){
                    size_t ni = (size_t)k * (size_t)trc;
                    size_t t;
                    for (t = 0; t < ni; t++){ res->p_im[t] = -res->p_im[t]; }
                }
            }
            if (exp_sum != 0){
                // ldexp saturates to inf / 0; beyond +-100000 the result is the same.
                int sh = (exp_sum > 100000) ? 100000 : ((exp_sum < -100000) ? -100000 : (int)exp_sum);
                res->re = ldexp(res->re, sh);
                if (res->p_im != NULL && k > 0 && trc > 0){
                    size_t ni = (size_t)k * (size_t)trc;
                    size_t t;
                    for (t = 0; t < ni; t++){ res->p_im[t] = ldexp(res->p_im[t], sh); }
                }
            }
        }
    }

    oarrdss_free(&tmp);
    oarrdss_free(&mu);
    oarrdss_free(&X);
    oarrdss_free(&As);
    return st;
}

// Zeroed scalar with the bases and truncation order of `a` (dense labels 1..k are written out).
static int dgol_det_result(const oarrdss_t* a, dssotinum_t* res){
    bases_t k = oarrdss_nbases(a), u, stk[128], *heap = NULL;
    const bases_t* pb = oarrdss_bases(a);
    int st;
    if (k > 0 && pb == NULL && oarrdss_is_dense(a)){
        bases_t* buf = stk;
        if (k > 128){
            buf = heap = (bases_t*)malloc((size_t)k * sizeof(bases_t));
            if (buf == NULL){ return OTI_ERR_MEMORY; }
        }
        for (u = 0; u < k; u++){ buf[u] = (bases_t)(u + 1u); }
        pb = buf;
    }
    st = dssoti_create_empty_to(pb, k, oarrdss_trc_order(a), res);
    free(heap);
    return st;
}

// n = 2: a00 * a11 - a01 * a10 for one basis. A0 is the real block; A1 is the order-1 block of the basis
// and `step` the distance between its consecutive orders. Writes orders 1..trc to r[0], r[k], ...
// Term order matches dssoti_mul_oo_to followed by dssoti_sub_oo_to.
static void dgol_det2_basis(const coeff_t* A0, const coeff_t* A1, size_t step, ord_t act, ord_t trc,
                            coeff_t* r, size_t k){
    ord_t p, q;
    for (p = 1; p <= trc; p++){
        double t1 = 0.0, t2 = 0.0;
        ord_t qlo = (p > act) ? (ord_t)(p - act) : 1;
        ord_t qhi = ((ord_t)(p - 1u) < act) ? (ord_t)(p - 1u) : act;
        if (p <= act){
            const coeff_t* Ap = A1 + (size_t)(p - 1u) * step;
            t1 = A0[0] * Ap[3] + A0[3] * Ap[0];
            t2 = A0[2] * Ap[1] + A0[1] * Ap[2];
        }
        for (q = qlo; q <= qhi; q++){
            const coeff_t* Aq = A1 + (size_t)(q - 1u) * step;
            const coeff_t* Ar = A1 + (size_t)(p - q - 1u) * step;
            t1 += Aq[0] * Ar[3];
            t2 += Aq[2] * Ar[1];
        }
        r[(size_t)(p - 1u) * k] = t1 - t2;
    }
}

// Rows whose largest entry is within 2^-200 .. 2^200 are used as they are by dgol_det3_basis.
#define DGOL_DET3_ROW_MAX 1.6069380442589903e+60
#define DGOL_DET3_ROW_MIN 6.2230152778611417e-61

// n = 3: cofactor expansion along the first row for one basis, on the truncated polynomials
// e[i][0..act]. Writes orders 0..trc to r[0..trc]. Rows with extreme entries are first scaled by powers
// of two, as in dgol_det_bird, which does not change the rounding.
static void dgol_det3_basis(const coeff_t* A0, const coeff_t* A1, size_t step, ord_t act, ord_t trc,
                            double* r){
    double e[9][_MAXORDER_OTI + 1], c[3][_MAXORDER_OTI + 1];
    ord_t p, q, top2;
    int i, sh = 0;

    for (i = 0; i < 9; i++){ e[i][0] = A0[i]; }
    for (p = 1; p <= act; p++){
        const coeff_t* Ap = A1 + (size_t)(p - 1u) * step;
        for (i = 0; i < 9; i++){ e[i][p] = Ap[i]; }
    }
    for (i = 0; i < 3; i++){
        double mx = 0.0;
        for (p = 0; p <= act; p++){
            double x = fabs(e[i][p]), y = fabs(e[i + 3][p]), z = fabs(e[i + 6][p]);
            if (x > mx){ mx = x; }
            if (y > mx){ mx = y; }
            if (z > mx){ mx = z; }
        }
        if ((mx > DGOL_DET3_ROW_MAX || mx < DGOL_DET3_ROW_MIN) && mx > 0.0 && isfinite(mx)){
            int e2 = 0;
            (void)frexp(mx, &e2);
            sh += e2;
            for (p = 0; p <= act; p++){
                e[i][p]     = ldexp(e[i][p], -e2);
                e[i + 3][p] = ldexp(e[i + 3][p], -e2);
                e[i + 6][p] = ldexp(e[i + 6][p], -e2);
            }
        }
    }

    // Minors of rows 1 and 2, active up to order 2 * act.
    top2 = ((unsigned)act * 2u < (unsigned)trc) ? (ord_t)(2u * act) : trc;
    for (p = 0; p <= top2; p++){
        double c0 = 0.0, c1 = 0.0, c2 = 0.0;
        ord_t qlo = (p > act) ? (ord_t)(p - act) : 0, qhi = (p < act) ? p : act;
        for (q = qlo; q <= qhi; q++){
            ord_t s = (ord_t)(p - q);
            c0 += e[4][q] * e[8][s] - e[5][q] * e[7][s];
            c1 += e[1][q] * e[8][s] - e[2][q] * e[7][s];
            c2 += e[1][q] * e[5][s] - e[2][q] * e[4][s];
        }
        c[0][p] = c0; c[1][p] = c1; c[2][p] = c2;
    }
    for (p = 0; p <= trc; p++){
        double t = 0.0;
        ord_t qlo = (p > top2) ? (ord_t)(p - top2) : 0, qhi = (p < act) ? p : act;
        for (q = qlo; q <= qhi; q++){
            ord_t s = (ord_t)(p - q);
            t += e[0][q] * c[0][s] - e[3][q] * c[1][s] + e[6][q] * c[2][s];
        }
        r[p] = (sh != 0) ? ldexp(t, sh) : t;
    }
}

// n = 2, 3 with a nonsingular real part, written straight into the result.
static int dgol_det_small(const oarrdss_t* a, dssotinum_t* res){
    const coeff_t* d = oarrdss_data(a);
    uint64_t n = oarrdss_nrows(a), nn = n * n;
    bases_t k = oarrdss_nbases(a), u;
    ord_t trc = oarrdss_trc_order(a), act = dgoa_clip_act(a, trc), p;
    size_t step = (size_t)k * (size_t)nn;
    double re;
    int st;

    if (n == 2){
        re = d[0] * d[3] - d[2] * d[1];
    } else {
        double r0[1];
        dgol_det3_basis(d, NULL, 0, 0, 0, r0);
        re = r0[0];
    }
    st = dgol_det_result(a, res);
    if (st != OTI_OK){ return st; }
    res->re = re;
    if (k > 0 && act > 0){
        for (u = 0; u < k; u++){
            const coeff_t* A1 = d + (size_t)(1u + (uint64_t)u) * (size_t)nn;
            if (n == 2){
                dgol_det2_basis(d, A1, step, act, trc, res->p_im + u, (size_t)k);
            } else {
                double r[_MAXORDER_OTI + 1];
                dgol_det3_basis(d, A1, step, act, trc, r);
                for (p = 1; p <= trc; p++){ res->p_im[dssoti_im_index(k, p, u)] = r[p]; }
            }
        }
        res->act_order = trc;
        dgsm_trim_act_order(res);
    }
    return OTI_OK;
}

// b = a^T for n x n column-major matrices, in strips of 16 rows of b.
static void dgol_transpose(const coeff_t* a, coeff_t* b, uint64_t n){
    uint64_t jb, i, j;
    for (jb = 0; jb < n; jb += 16){
        uint64_t je = (jb + 16 < n) ? jb + 16 : n;
        for (i = 0; i < n; i++){
            for (j = jb; j < je; j++){ b[j + i * n] = a[i + j * n]; }
        }
    }
}

// sum_i x[i] * y[i] with 8 partial sums (fixed summation order; vectorizes without -ffast-math).
static double dgol_dot(const coeff_t* x, const coeff_t* y, uint64_t cnt){
    double r[8] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    uint64_t i = 0;
    int j;
    for (; i + 8 <= cnt; i += 8){
        for (j = 0; j < 8; j++){ r[j] += x[i + (uint64_t)j] * y[i + (uint64_t)j]; }
    }
    for (; i < cnt; i++){ r[0] += x[i] * y[i]; }
    return ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
}

typedef struct {
    uint64_t       n;
    ord_t          act, trc;
    const coeff_t* lu;      // factors of A0
    const int*     ipiv;
    const coeff_t* inv;     // A0^{-1}
    const coeff_t* inv_t;   // A0^{-T}
    coeff_t*       M;       // M_1 .. M_act
    coeff_t*       Mt;      // M_q^T, q = 1 .. min(act, trc - 1)
    coeff_t*       S;       // S_1 .. S_{trc-1}
} dgol_det_ws_t;

// Orders 1..trc of log(det A) for one basis, from (log det A)' = tr(A^{-1} A'). With M_q = A0^{-1} A_q
// and I + S = (I + M)^{-1}:
//   S_p = -M_p - sum_{s=1}^{p-1} M_s S_{p-s}
//   L_p = tr(M_p) + (1/p) sum_{q=1}^{p-1} q tr(S_{p-q} M_q)
// The highest order needs only a trace. M_q comes from a product with A0^{-1} (use_inv) or from dgetrs.
// Returns the info of dgetrs (0 on success).
static int dgol_det_log_basis(const dgol_det_ws_t* w, const coeff_t* A1, size_t step, int use_inv,
                              double* L){
    const int n = (int)w->n;
    const uint64_t nn = w->n * w->n;
    const ord_t act = w->act, trc = w->trc;
    const ord_t qtop = (act < trc) ? act : (ord_t)(trc - 1u);
    ord_t p, q, s;
    uint64_t i;
    int info = 0;

    if (!use_inv){
        int batch = oti_lapack_fits((uint64_t)act * w->n);
        for (q = 1; q <= act; q++){
            memcpy(w->M + (size_t)(q - 1u) * (size_t)nn, A1 + (size_t)(q - 1u) * step,
                   (size_t)nn * sizeof(coeff_t));
        }
        for (q = 1; q <= (batch ? 1 : act); q++){
            oti_dgetrs('N', n, batch ? (int)((uint64_t)act * w->n) : n, w->lu, n, w->ipiv,
                       w->M + (size_t)(q - 1u) * (size_t)nn, n, &info);
            if (info != 0){ return info; }
        }
    }
    for (q = 1; q <= qtop; q++){
        coeff_t* Mq = w->M + (size_t)(q - 1u) * (size_t)nn;
        if (use_inv){
            oti_dgemm('N', 'N', n, n, n, 1.0, w->inv, n, A1 + (size_t)(q - 1u) * step, n, 0.0, Mq, n);
        }
        dgol_transpose(Mq, w->Mt + (size_t)(q - 1u) * (size_t)nn, w->n);
    }
    for (p = 1; p < trc; p++){
        coeff_t* Sp = w->S + (size_t)(p - 1u) * (size_t)nn;
        if (p <= act){
            const coeff_t* Mp = w->M + (size_t)(p - 1u) * (size_t)nn;
            for (i = 0; i < nn; i++){ Sp[i] = -Mp[i]; }
        } else {
            memset(Sp, 0, (size_t)nn * sizeof(coeff_t));
        }
        for (s = 1; s < p && s <= qtop; s++){
            oti_dgemm('N', 'N', n, n, n, -1.0, w->M + (size_t)(s - 1u) * (size_t)nn, n,
                      w->S + (size_t)(p - s - 1u) * (size_t)nn, n, 1.0, Sp, n);
        }
    }
    for (p = 1; p <= trc; p++){
        double t = 0.0, tr = 0.0;
        if (p <= act){
            if (use_inv){
                tr = dgol_dot(w->inv_t, A1 + (size_t)(p - 1u) * step, nn);
            } else {
                const coeff_t* Mp = w->M + (size_t)(p - 1u) * (size_t)nn;
                for (i = 0; i < w->n; i++){ tr += Mp[i + i * w->n]; }
            }
        }
        for (q = 1; q < p && q <= qtop; q++){
            t += (double)q * dgol_dot(w->S + (size_t)(p - q - 1u) * (size_t)nn,
                                      w->Mt + (size_t)(q - 1u) * (size_t)nn, nn);
        }
        L[p] = tr + t / (double)p;
    }
    return 0;
}

// dgol_det_logs multiplies by A0^{-1} only up to this 1-norm condition number and calls dgetrs above it.
// When A_q cancels against A0^{-1} (A_q = A0 D, D diagonal), the product loses more digits than the
// triangular solves: 1.6x the error at 300, 2-4x at 1e4, 3-7x at 1e10.
#define DGOL_DET_INV_COND 300.0

// Computes inv = A0^{-1} and inv_t = A0^{-T} from the LU factors; returns 1 if they are safe to use in
// place of dgetrs (see DGOL_DET_INV_COND).
static int dgol_det_inverse(const coeff_t* A0, const coeff_t* lu, const int* ipiv, uint64_t n,
                            coeff_t* inv, coeff_t* inv_t){
    double umax = 0.0, umin = HUGE_VAL, na, ni, probe = 0.0;
    uint64_t i;
    int info = 0;

    // Two cheap lower bounds skip most ill-conditioned matrices before paying for the inverse:
    // max |u_ii| / min |u_ii| <= cond(U), and |A0^{-T} x|_inf <= |A0^{-1}|_1 for x = (1, -1, 1, ...).
    for (i = 0; i < n; i++){
        double x = fabs(lu[i + i * n]);
        if (x > umax){ umax = x; }
        if (x < umin){ umin = x; }
    }
    if (!(umax <= DGOL_DET_INV_COND * umin)){ return 0; }
    na = dgol_norm1(A0, 1, (int64_t)n, n);

    for (i = 0; i < n; i++){ inv_t[i] = (i & 1u) ? -1.0 : 1.0; }
    oti_dgetrs('T', (int)n, 1, lu, (int)n, ipiv, inv_t, (int)n, &info);
    if (info != 0){ return 0; }
    for (i = 0; i < n; i++){
        double x = fabs(inv_t[i]);
        if (!(x <= probe)){ probe = x; }
    }
    if (!(na * probe <= DGOL_DET_INV_COND)){ return 0; }

    // Solve A0^T X = I rather than A0 X = I: each row of the computed inverse then has a small residual
    // in inv A0 = I, the side that multiplies A_q.
    memset(inv_t, 0, (size_t)(n * n) * sizeof(coeff_t));
    for (i = 0; i < n; i++){ inv_t[i + i * n] = 1.0; }
    oti_dgetrs('T', (int)n, (int)n, lu, (int)n, ipiv, inv_t, (int)n, &info);
    if (info != 0){ return 0; }
    dgol_transpose(inv_t, inv, n);
    ni = dgol_norm1(inv, 1, (int64_t)n, n);
    return na * ni <= DGOL_DET_INV_COND;
}

// Orders 1..trc of log(det A) for all bases, given the LU factors of A0 (n >= 4, k > 0, act > 0).
static int dgol_det_logs(const oarrdss_t* a, const coeff_t* lu, const int* ipiv, dssotinum_t* L){
    const coeff_t* d = oarrdss_data(a);
    uint64_t n = oarrdss_nrows(a), nn = n * n;
    bases_t k = oarrdss_nbases(a), u;
    ord_t trc = oarrdss_trc_order(a), act = dgoa_clip_act(a, trc), p;
    ord_t qtop = (act < trc) ? act : (ord_t)(trc - 1u);
    size_t step = (size_t)k * (size_t)nn;
    size_t nblk = 2u + (size_t)act + (size_t)qtop + (size_t)(trc - 1u);
    double Lp[_MAXORDER_OTI + 1];
    coeff_t *buf, *inv, *inv_t;
    dgol_det_ws_t w;
    int use_inv, st = OTI_OK;

    if ((size_t)nn > SIZE_MAX / sizeof(coeff_t) / nblk){ return OTI_ERR_MEMORY; }
    buf = (coeff_t*)malloc(nblk * (size_t)nn * sizeof(coeff_t));
    if (buf == NULL){ return OTI_ERR_MEMORY; }
    inv   = buf;
    inv_t = buf + (size_t)nn;

    // With few blocks A_q the inverse costs more than the solves it replaces.
    use_inv = ((uint64_t)k * act > 1u) && ((uint64_t)k * act * n >= 16u)
              && dgol_det_inverse(d, lu, ipiv, n, inv, inv_t);

    w.n = n; w.act = act; w.trc = trc; w.lu = lu; w.ipiv = ipiv;
    w.inv = inv; w.inv_t = inv_t;
    w.M  = buf + 2u * (size_t)nn;
    w.Mt = w.M + (size_t)act * (size_t)nn;
    w.S  = w.Mt + (size_t)qtop * (size_t)nn;

    for (u = 0; u < k; u++){
        const coeff_t* A1 = d + (size_t)(1u + (uint64_t)u) * (size_t)nn;
        int info = dgol_det_log_basis(&w, A1, step, use_inv, Lp);
        if (info != 0){ st = (info < 0) ? OTI_ERR_ARGUMENT : info; break; }
        for (p = 1; p <= trc; p++){ L->p_im[dssoti_im_index(k, p, u)] = Lp[p]; }
    }
    L->act_order = trc;
    free(buf);
    return st;
}

int oarrdss_det_ex_to(const oarrdss_t* A, int32_t singular, dssotinum_t* res){
    oarrdss_t pa;
    const oarrdss_t* a = A;
    uint64_t n, i;
    bases_t k;
    ord_t trc, act;
    int st = OTI_OK, info = 0;

    if (A == NULL || res == NULL || dgob_check_kind(A) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT){
        return OTI_ERR_ARGUMENT;
    }
    n = oarrdss_nrows(A);
    if (oarrdss_ndim(A) != 2 || n != oarrdss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&pa);
    if (!dgob_canon(A)){
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &pa);
        if (st != OTI_OK){ return st; }
        a = &pa;
    }

    k   = oarrdss_nbases(a);
    trc = oarrdss_trc_order(a);
    act = dgoa_clip_act(a, trc);

    if (n == 0){
        st = dgol_det_result(a, res);
        if (st == OTI_OK){
            res->re = 1.0;
            res->act_order = 0;
        }
        oarrdss_free(&pa);
        return st;
    }

    if (singular == OARR_DET_EXACT){
        st = dgol_det_bird(a, res);
        oarrdss_free(&pa);
        return st;
    }

    // OARR_DET_ERROR: closed forms for n = 1, 2, 3.
    if (n == 1){
        if (oarrdss_data(a)[0] == 0.0){
            oarrdss_free(&pa);
            return 1;
        }
        st = oarrdss_get_item_to(0, 0, a, res);
        oarrdss_free(&pa);
        return st;
    }
    if (n == 2){
        const coeff_t* d = oarrdss_data(a);
        if (d[0] * d[3] - d[1] * d[2] == 0.0){
            info = dgol_small_info(d, 2);
            if (info > 0){ oarrdss_free(&pa); return info; }
        }
        st = dgol_det_small(a, res);
        oarrdss_free(&pa);
        return st;
    }
    if (n == 3){
        const coeff_t* d = oarrdss_data(a);
        double det0 = d[0] * (d[4] * d[8] - d[5] * d[7])
                    - d[3] * (d[1] * d[8] - d[2] * d[7])
                    + d[6] * (d[1] * d[5] - d[2] * d[4]);
        if (det0 == 0.0){
            info = dgol_small_info(d, 3);
            if (info > 0){ oarrdss_free(&pa); return info; }
        }
        st = dgol_det_small(a, res);
        oarrdss_free(&pa);
        return st;
    }

    // n >= 4: LU + slogdet for det0, then det(A) = det0 * exp(L), L from dgol_det_logs.
    {
        uint64_t nn = n * n;
        coeff_t* lu = (coeff_t*)malloc((size_t)nn * sizeof(coeff_t));
        int* ipiv = (int*)malloc((size_t)n * sizeof(int));
        double logabs = 0.0, sgn = 1.0, det0;
        dssotinum_t L = dssoti_init(), E = dssoti_init();

        if (lu == NULL || ipiv == NULL){
            free(lu); free(ipiv);
            oarrdss_free(&pa);
            return OTI_ERR_MEMORY;
        }
        memcpy(lu, oarrdss_data(a), (size_t)nn * sizeof(coeff_t));
        oti_dgetrf((int)n, (int)n, lu, (int)n, ipiv, &info);
        if (info > 0){
            free(lu); free(ipiv);
            oarrdss_free(&pa);
            return info;
        }
        if (info < 0){
            free(lu); free(ipiv);
            oarrdss_free(&pa);
            return OTI_ERR_ARGUMENT;
        }

        for (i = 0; i < n; i++){
            double uii = lu[i + i * n];
            if (ipiv[i] != (int)(i + 1)){ sgn = -sgn; }
            if (uii < 0.0){ sgn = -sgn; uii = -uii; }
            logabs += log(uii);
        }
        det0 = sgn * exp(logabs);

        st = dgol_det_result(a, &L);
        if (st == OTI_OK && k > 0 && act > 0){
            st = dgol_det_logs(a, lu, ipiv, &L);
        }

        if (st == OTI_OK){
            st = dssoti_exp_to(&L, &E);
            if (st == OTI_OK){
                st = dssoti_mul_or_to(&E, det0, res);
            }
        }
        dssoti_free(&E);
        dssoti_free(&L);
        free(ipiv);
        free(lu);
    }

    oarrdss_free(&pa);
    return st;
}

int oarrdss_det_to(const oarrdss_t* A, dssotinum_t* res){
    return oarrdss_det_ex_to(A, OARR_DET_ERROR, res);
}

typedef struct {
    const oarrdss_t* A;
    oarrdss_t*       res;
    int32_t          bdim;
    int32_t          singular;
    int64_t          bshape[DGOB_MAX_SDIM];
    int64_t          a_bstr[DGOB_MAX_SDIM];
    int64_t          r_bstr[DGOB_MAX_SDIM];
    uint64_t         n;
    int*             statuses;
} dgol_detnd_arg_t;

static int dgol_detnd_chunk(void* varg, int64_t idx, int32_t worker){
    dgol_detnd_arg_t* g = (dgol_detnd_arg_t*)varg;
    int64_t rem = idx, aoff = 0, roff = 0;
    int32_t d;
    oarrdss_t va;
    dssotinum_t val = dssoti_init();
    int st;
    (void)worker;

    for (d = g->bdim - 1; d >= 0; d--){
        int64_t coord = rem % g->bshape[d];
        rem /= g->bshape[d];
        aoff += coord * g->a_bstr[d];
        roff += coord * g->r_bstr[d];
    }

    oarrdss_init_empty(&va);
    va.blocks.ndim = 3; va.blocks.dtype = OTI_F64; va.blocks.buf = g->A->blocks.buf;
    va.blocks.data = oarrdss_data(g->A) + aoff;
    va.blocks.shape[0] = g->A->blocks.shape[0]; va.blocks.strides[0] = g->A->blocks.strides[0];
    va.blocks.shape[1] = (int64_t)g->n; va.blocks.strides[1] = g->A->blocks.strides[g->A->blocks.ndim - 2];
    va.blocks.shape[2] = (int64_t)g->n; va.blocks.strides[2] = g->A->blocks.strides[g->A->blocks.ndim - 1];
    va.meta = g->A->meta; va.cap = g->A->cap; va.flags = OARR_VIEW;
    nd_update_flags(&va.blocks);

    st = oarrdss_det_ex_to(&va, g->singular, &val);
    if (st == OTI_OK){
        st = dgob_put_elem(g->res, roff, &val);
    }
    dssoti_free(&val);
    g->statuses[idx] = st;
    return OTI_OK;
}

int oarrdss_det_nd_to(const oarrdss_t* A, int32_t singular, oarrdss_t* res){
    int32_t na, bdim, d;
    int64_t nbatch = 1, i;
    dgob_shape_t Sr;
    oarrdss_t local;
    dgol_detnd_arg_t arg;
    uint64_t n;
    int st;

    if (A == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    na = oarrdss_ndim(A);
    if (na < 2){
        return OTI_ERR_SIZE;
    }
    n = (uint64_t)A->blocks.shape[na];
    if ((uint64_t)A->blocks.shape[na - 1] != n){
        return OTI_ERR_SIZE;
    }
    bdim = na - 2;
    Sr.sdim = bdim;
    Sr.layout = ND_LAYOUT_F;
    for (d = 0; d < bdim; d++){
        Sr.ext[d] = (uint64_t)A->blocks.shape[1 + d];
        if (Sr.ext[d] == 0){ nbatch = 0; }
        else if (nbatch > 0){ nbatch *= (int64_t)Sr.ext[d]; }
    }

    oarrdss_init_empty(&local);
    st = dgob_result_shape_kind(&local, dgob_kind_of(A), oarrdss_bases(A), oarrdss_nbases(A),
                                &Sr, oarrdss_trc_order(A), NULL);
    if (st == OTI_OK && nbatch > 0){
        memset(oarrdss_data(&local), 0,
               (size_t)local.blocks.shape[0] * (size_t)nbatch * sizeof(coeff_t));
        arg.statuses = (int*)calloc((size_t)nbatch, sizeof(int));
        if (arg.statuses == NULL){
            st = OTI_ERR_MEMORY;
        } else {
            arg.A = A; arg.res = &local; arg.bdim = bdim; arg.singular = singular;
            for (d = 0; d < bdim; d++){
                arg.bshape[d] = A->blocks.shape[1 + d];
                arg.a_bstr[d] = A->blocks.strides[1 + d];
                arg.r_bstr[d] = local.blocks.strides[1 + d];
            }
            arg.n = n;
            oti_parallel_for_blas(NULL, nbatch, dgol_detnd_chunk, &arg);
            for (i = 0; i < nbatch; i++){
                if (arg.statuses[i] != OTI_OK){
                    st = arg.statuses[i];
                    break;
                }
            }
            free(arg.statuses);
        }
    }
    oarrdss_set_act_order(&local, (oarrdss_act_order(A) > 0) ? oarrdss_trc_order(A) : 0);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}
