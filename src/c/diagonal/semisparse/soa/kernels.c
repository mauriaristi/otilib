// Diagonal semi-sparse SoA low-level kernels (PLAN-diagonal.md Phase 0 + Phase 2).
// Unity-included from src/c/diagonal.c; static prefix: dgok_.
//
// Phase 0 locked-in design:
//   - Order-major layout: idx(k, p, u) = 1 + (p - 1) * k + u.
//   - Tile size: DGOK_TILE_ELEMS = 128.
//   - Large k * trc (>= 256): basis-outer loop to prevent L1/set-conflict thrashing.
//   - Path 0: identical bases / DIAG_DENSE same k (zero merge).
//   - Path 2: stack pair-list (ku <= 256, heap fallback) for non-identical ops & parallel chunks.
//   - Zero precomputed tables; zero #pragma omp critical.

#define DGOK_TILE_ELEMS  128u
#define DGOK_PAIR_STK    256u
#define DGOK_BASIS_OUTER 256u

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BASIS PAIR PLAN (PATH 0 / 2)     --------------------------------
// -------------------------------------------------------------------------------------------------------

typedef struct {
    bases_t  u_stk[DGOK_PAIR_STK];
    int32_t  ia_stk[DGOK_PAIR_STK];
    int32_t  ib_stk[DGOK_PAIR_STK];
    bases_t* u;
    int32_t* ia;
    int32_t* ib;
    bases_t  nu;
    int32_t  kind;     ///< OTI_META_DIAG_BASES or OTI_META_DIAG_DENSE.
    int      path0;    ///< 1 if ka == kb == nu && ia[u] == ib[u] == u (no mapping needed).
    int      heap;     ///< 1 if u/ia/ib were heap-allocated.
} dgok_pair_plan_t;

static int dgok_pair_init(const oarrdss_t* a, const oarrdss_t* b, dgok_pair_plan_t* plan){
    bases_t ka = oarrdss_nbases(a);
    bases_t kb = (b != NULL) ? oarrdss_nbases(b) : 0;
    int da = oarrdss_is_dense(a);
    int db = (b != NULL) ? oarrdss_is_dense(b) : da;
    size_t max_nu = (size_t)ka + (size_t)kb;

    plan->u     = plan->u_stk;
    plan->ia    = plan->ia_stk;
    plan->ib    = plan->ib_stk;
    plan->nu    = 0;
    plan->kind  = (da && db) ? OTI_META_DIAG_DENSE : OTI_META_DIAG_BASES;
    plan->path0 = 0;
    plan->heap  = 0;

    if (b == NULL || dgob_same_bases(a, b)){
        plan->nu    = ka;
        plan->path0 = 1;
        return OTI_OK;
    }

    if (max_nu > DGOK_PAIR_STK){
        plan->u  = (bases_t*)malloc(max_nu * sizeof(bases_t));
        plan->ia = (int32_t*)malloc(max_nu * sizeof(int32_t));
        plan->ib = (int32_t*)malloc(max_nu * sizeof(int32_t));
        if (plan->u == NULL || plan->ia == NULL || plan->ib == NULL){
            free(plan->u);
            free(plan->ia);
            free(plan->ib);
            plan->u  = plan->u_stk;
            plan->ia = plan->ia_stk;
            plan->ib = plan->ib_stk;
            return OTI_ERR_MEMORY;
        }
        plan->heap = 1;
    }

    plan->nu = dgob_union_bases(oarrdss_bases(a), ka, da,
                                oarrdss_bases(b), kb, db,
                                plan->u, plan->ia, plan->ib);
    return OTI_OK;
}

static inline void dgok_pair_free(dgok_pair_plan_t* plan){
    if (plan->heap){
        free(plan->u);
        free(plan->ia);
        free(plan->ib);
        plan->u    = plan->u_stk;
        plan->ia   = plan->ia_stk;
        plan->ib   = plan->ib_stk;
        plan->heap = 0;
    }
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     ELEMENTWISE MUL KERNELS     -------------------------------------
// -------------------------------------------------------------------------------------------------------

void oarrdss_kernel_mul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                            ord_t bhi, bases_t k, ord_t trc, uint64_t m, uint64_t e0, uint64_t e1,
                            coeff_t* R){
    uint64_t t0, t1, e, n;
    ord_t p, q, top_p;
    bases_t u;

    if (e0 >= e1 || m == 0 || alo > ahi || blo > bhi || alo > trc || blo > trc){
        return;
    }
    if (ahi > trc){ ahi = trc; }
    if (bhi > trc){ bhi = trc; }

    // Real x Real term.
    if (alo == 0 && blo == 0){
        const coeff_t* A0 = A;
        const coeff_t* B0 = B;
        coeff_t* R0       = R;
        for (e = e0; e < e1; e++){
            R0[e] += A0[e] * B0[e];
        }
    }

    if (k == 0 || trc == 0){
        return;
    }

    top_p = (ord_t)(ahi + bhi);
    if (top_p > trc){
        top_p = trc;
    }

    // Phase 0: basis-outer loop for large k * trc to avoid L1/set-conflict thrashing.
    if ((uint64_t)k * (uint64_t)trc >= DGOK_BASIS_OUTER){
        for (u = 0; u < k; u++){
            for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
                t1 = t0 + DGOK_TILE_ELEMS;
                if (t1 > e1){ t1 = e1; }
                n = t1 - t0;
                for (p = 1; p <= top_p; p++){
                    ord_t slo = (p > bhi) ? (ord_t)(p - bhi) : 0;
                    ord_t shi = (p > blo) ? (ord_t)(p - blo) : 0;
                    coeff_t* Rp = R + oarrdss_block_index(k, p, u) * m + t0;
                    if (alo > slo){ slo = alo; }
                    if (ahi < shi){ shi = ahi; }
                    for (q = slo; q <= shi; q++){
                        ord_t r = (ord_t)(p - q);
                        const coeff_t* Aq = A + ((q == 0) ? 0u : oarrdss_block_index(k, q, u)) * m + t0;
                        const coeff_t* Br = B + ((r == 0) ? 0u : oarrdss_block_index(k, r, u)) * m + t0;
                        for (e = 0; e < n; e++){
                            Rp[e] += Aq[e] * Br[e];
                        }
                    }
                }
            }
        }
        return;
    }

    // Moderate/small k * trc: tile-outer, order-major inner u SIMD.
    for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
        t1 = t0 + DGOK_TILE_ELEMS;
        if (t1 > e1){ t1 = e1; }
        n = t1 - t0;
        for (p = 1; p <= top_p; p++){
            ord_t slo = (p > bhi) ? (ord_t)(p - bhi) : 0;
            ord_t shi = (p > blo) ? (ord_t)(p - blo) : 0;
            uint64_t off_p = oarrdss_order_offset(k, p);
            if (alo > slo){ slo = alo; }
            if (ahi < shi){ shi = ahi; }
            for (q = slo; q <= shi; q++){
                ord_t r = (ord_t)(p - q);
                if (q == 0){
                    const coeff_t* Aq = A + t0;
                    uint64_t off_r = oarrdss_order_offset(k, r);
                    for (u = 0; u < k; u++){
                        const coeff_t* Br = B + (off_r + u) * m + t0;
                        coeff_t* Rp       = R + (off_p + u) * m + t0;
                        for (e = 0; e < n; e++){
                            Rp[e] += Aq[e] * Br[e];
                        }
                    }
                } else if (r == 0){
                    const coeff_t* Br = B + t0;
                    uint64_t off_q = oarrdss_order_offset(k, q);
                    for (u = 0; u < k; u++){
                        const coeff_t* Aq = A + (off_q + u) * m + t0;
                        coeff_t* Rp       = R + (off_p + u) * m + t0;
                        for (e = 0; e < n; e++){
                            Rp[e] += Aq[e] * Br[e];
                        }
                    }
                } else {
                    uint64_t off_q = oarrdss_order_offset(k, q);
                    uint64_t off_r = oarrdss_order_offset(k, r);
                    for (u = 0; u < k; u++){
                        const coeff_t* Aq = A + (off_q + u) * m + t0;
                        const coeff_t* Br = B + (off_r + u) * m + t0;
                        coeff_t* Rp       = R + (off_p + u) * m + t0;
                        for (e = 0; e < n; e++){
                            Rp[e] += Aq[e] * Br[e];
                        }
                    }
                }
            }
        }
    }
}

// Writes imaginary blocks of R = A * B (overwriting R, not accumulating) for u in [u0, u1) and
// e in [e0, e1), using Path 0 or Path 2. Disjoint (u, e) ranges touch strictly disjoint memory.
static void dgok_mul_pair_urange(const coeff_t* A, bases_t ka, ord_t aa,
                                 const coeff_t* B, bases_t kb, ord_t ab,
                                 const dgok_pair_plan_t* plan, ord_t trc, ord_t act,
                                 uint64_t m, bases_t u0, bases_t u1,
                                 uint64_t e0, uint64_t e1, coeff_t* R){
    bases_t nu = plan->nu, u;
    uint64_t t0, t1, e, n;
    ord_t p, q;

    if (e0 >= e1 || m == 0 || nu == 0 || trc == 0 || u0 >= u1){
        return;
    }
    if (u1 > nu){ u1 = nu; }

    for (u = u0; u < u1; u++){
        int32_t ia = plan->path0 ? (int32_t)u : plan->ia[u];
        int32_t ib = plan->path0 ? (int32_t)u : plan->ib[u];

        if (ia >= 0 && ib < 0){
            // O(m) disjoint shortcut: R_{u,p} = A_{ia,p} * B_0.
            ord_t hi = (aa < trc) ? aa : trc;
            for (p = 1; p <= hi; p++){
                const coeff_t* Ap = A + oarrdss_block_index(ka, p, (bases_t)ia) * m;
                coeff_t* Rp       = R + oarrdss_block_index(nu, p, u) * m;
                for (e = e0; e < e1; e++){
                    Rp[e] = Ap[e] * B[e];
                }
            }
            for (p = (ord_t)(hi + 1u); p <= act; p++){
                coeff_t* Rp = R + oarrdss_block_index(nu, p, u) * m;
                memset(Rp + e0, 0, (size_t)(e1 - e0) * sizeof(coeff_t));
            }
        } else if (ib >= 0 && ia < 0){
            // O(m) disjoint shortcut: R_{u,p} = A_0 * B_{ib,p}.
            ord_t hi = (ab < trc) ? ab : trc;
            for (p = 1; p <= hi; p++){
                const coeff_t* Bp = B + oarrdss_block_index(kb, p, (bases_t)ib) * m;
                coeff_t* Rp       = R + oarrdss_block_index(nu, p, u) * m;
                for (e = e0; e < e1; e++){
                    Rp[e] = A[e] * Bp[e];
                }
            }
            for (p = (ord_t)(hi + 1u); p <= act; p++){
                coeff_t* Rp = R + oarrdss_block_index(nu, p, u) * m;
                memset(Rp + e0, 0, (size_t)(e1 - e0) * sizeof(coeff_t));
            }
        } else if (ia >= 0 && ib >= 0){
            // Shared basis: 1-D Cauchy convolution in element tiles.
            for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
                t1 = t0 + DGOK_TILE_ELEMS;
                if (t1 > e1){ t1 = e1; }
                n = t1 - t0;
                for (p = 1; p <= act; p++){
                    coeff_t* Rp = R + oarrdss_block_index(nu, p, u) * m + t0;
                    ord_t qlo = (p > ab) ? (ord_t)(p - ab) : 0;
                    ord_t qhi = (p < aa) ? p : aa;
                    if (qlo > qhi){
                        memset(Rp, 0, (size_t)n * sizeof(coeff_t));
                        continue;
                    }
                    {
                        ord_t r = (ord_t)(p - qlo);
                        const coeff_t* Aq = A + ((qlo == 0) ? 0u : oarrdss_block_index(ka, qlo, (bases_t)ia)) * m + t0;
                        const coeff_t* Br = B + ((r == 0)   ? 0u : oarrdss_block_index(kb, r,   (bases_t)ib)) * m + t0;
                        for (e = 0; e < n; e++){
                            Rp[e] = Aq[e] * Br[e];
                        }
                    }
                    for (q = (ord_t)(qlo + 1u); q <= qhi; q++){
                        ord_t r = (ord_t)(p - q);
                        const coeff_t* Aq = A + ((q == 0) ? 0u : oarrdss_block_index(ka, q, (bases_t)ia)) * m + t0;
                        const coeff_t* Br = B + ((r == 0) ? 0u : oarrdss_block_index(kb, r, (bases_t)ib)) * m + t0;
                        for (e = 0; e < n; e++){
                            Rp[e] += Aq[e] * Br[e];
                        }
                    }
                }
            }
        }
    }

    // Zero orders above act up to trc strictly for u in [u0, u1) and e in [e0, e1).
    if (act < trc){
        for (p = (ord_t)(act + 1u); p <= trc; p++){
            uint64_t off = oarrdss_order_offset(nu, p);
            for (u = u0; u < u1; u++){
                memset(R + (off + u) * m + e0, 0, (size_t)(e1 - e0) * sizeof(coeff_t));
            }
        }
    }
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     MATRIX PRODUCT KERNEL     ---------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_kernel_matmul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                              ord_t bhi, bases_t k, ord_t trc, uint64_t nrows, uint64_t ninner,
                              uint64_t ncols, coeff_t alpha, coeff_t* R){
    uint64_t sa, sb, sr;
    ord_t s, t, p;
    bases_t u;
    int lda, ldb, ldc;

    if (nrows == 0 || ninner == 0 || ncols == 0 || alo > ahi || blo > bhi){
        return OTI_OK;
    }
    if (!oti_lapack_fits(nrows) || !oti_lapack_fits(ninner) || !oti_lapack_fits(ncols)){
        return OTI_ERR_SIZE;
    }
    if (ahi > trc){ ahi = trc; }
    if (bhi > trc){ bhi = trc; }

    sa  = nrows * ninner;
    sb  = ninner * ncols;
    sr  = nrows * ncols;
    lda = (int)nrows;
    ldb = (int)ninner;
    ldc = (int)nrows;

    for (s = alo; s <= ahi; s++){
        ord_t thi = (ord_t)(trc - s);
        if (bhi < thi){ thi = bhi; }
        for (t = blo; t <= thi; t++){
            p = (ord_t)(s + t);
            if (s == 0 && t == 0){
                oti_dgemm('N', 'N', (int)nrows, (int)ncols, (int)ninner,
                          alpha, A, lda, B, ldb, 1.0, R, ldc);
            } else if (s == 0 && t > 0){
                // Batched BLAS-3 dgemm over all k bases at once when k * ncols fits LAPACK int.
                uint64_t kn = (uint64_t)k * ncols;
                const coeff_t* Bt = B + oarrdss_order_offset(k, t) * sb;
                coeff_t* Rp       = R + oarrdss_order_offset(k, p) * sr;
                if (k > 0 && oti_lapack_fits(kn)){
                    oti_dgemm('N', 'N', (int)nrows, (int)kn, (int)ninner,
                              alpha, A, lda, Bt, ldb, 1.0, Rp, ldc);
                } else {
                    for (u = 0; u < k; u++){
                        oti_dgemm('N', 'N', (int)nrows, (int)ncols, (int)ninner,
                                  alpha, A, lda, Bt + (uint64_t)u * sb, ldb,
                                  1.0, Rp + (uint64_t)u * sr, ldc);
                    }
                }
            } else if (s > 0 && t == 0){
                const coeff_t* As = A + oarrdss_order_offset(k, s) * sa;
                coeff_t* Rp       = R + oarrdss_order_offset(k, p) * sr;
                for (u = 0; u < k; u++){
                    oti_dgemm('N', 'N', (int)nrows, (int)ncols, (int)ninner,
                              alpha, As + (uint64_t)u * sa, lda, B, ldb,
                              1.0, Rp + (uint64_t)u * sr, ldc);
                }
            } else {
                const coeff_t* As = A + oarrdss_order_offset(k, s) * sa;
                const coeff_t* Bt = B + oarrdss_order_offset(k, t) * sb;
                coeff_t* Rp       = R + oarrdss_order_offset(k, p) * sr;
                for (u = 0; u < k; u++){
                    oti_dgemm('N', 'N', (int)nrows, (int)ncols, (int)ninner,
                              alpha, As + (uint64_t)u * sa, lda,
                              Bt + (uint64_t)u * sb, ldb,
                              1.0, Rp + (uint64_t)u * sr, ldc);
                }
            }
        }
    }

    return OTI_OK;
}
