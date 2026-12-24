#ifndef OTI_DENSE_SOA_LINALG_H
#define OTI_DENSE_SOA_LINALG_H

// Dense SoA linear algebra (PLAN-dense-update.md, WP3; the semi-sparse algorithm of
// src/c/semisparse/soa/linalg.c).
//
// The real part is factored once (dgetrf). For each order p the order-p blocks of the solution
// solve K_re X_p = B_p - sum_{s=1..p} K_s X_{p-s} (products restricted to order p) with one
// multi-right-hand-side dgetrs over all order-p directions. This follows
// src/c/sparse/array/algebra_lu.c without its packing step.
//
// Every function returns a status and never calls exit(): DN_OK on success; info > 0 when the real
// part is exactly singular (from dgetrf for solve, inv and det of singular='error', the n <= 3 closed
// forms asking it only when their real determinant is exactly 0; Bird's algorithm, singular='exact', is
// division-free and gives the value at every n); or a DN_ERR_* code
// (< 0; DN_ERR_SIZE, DN_ERR_MEMORY and DN_ERR_PIVOT equal OTI_LINALG_ERR_*). Every int passed to an
// oti_d* wrapper goes through oti_lapack_fits(), and work-buffer byte counts are checked for size_t
// overflow before malloc. The global truncation order is never read: no set_trunc_order() needed.
//
// Stacks (Phase 7c, contracts 9.3): oarr_solve_to(), oarr_inv_to(), oarr_det_nd_to() (and
// oarr_matmul_OO_to()) take (..., n, n) operands whose leading axes broadcast (NumPy rules). Every
// matrix of the batch runs the 2-D function, in parallel over whole matrices (oti_parallel_for_blas(),
// BLAS serial inside the workers), so the values are the same at any thread count; the first failing
// matrix in C order of the batch decides the status (its 1-based pivot for info > 0).


/**
 * @name det modes (the singular= switch, PLAN-ndarray.md "det semantics")
 * @{
 */
#define OARR_DET_ERROR 0 ///< Default: an exactly singular real part is info > 0 at every n.
#define OARR_DET_EXACT 1 ///< Bird's division-free algorithm at every n, whatever the real part.
/** @} */


/**
 * @brief Factors a square matrix for oarr_lu_solve().
 *
 * @param[in]  A  Square matrix.
 * @param[out] lu Factorization, overwritten without being freed (pass a new or oarr_lu_free()'d
 *                one). Caller releases it with oarr_lu_free() (also after a failure).
 *
 * @return Status (see file notes).
 */
int oarr_lu_factor(const oarr_t* A, oarr_lu_t* lu);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Releases a factorization from oarr_lu_factor().
 *
 * @param[in,out] lu Factorization; left empty.
 */
void oarr_lu_free(oarr_lu_t* lu);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Solves A X = B with a factorization from oarr_lu_factor().
 *
 * The solution has nact = max(nact_A, nact_b) and the larger truncation order. A factorization of a
 * singular matrix (oarr_lu_factor() returned info > 0) gives info > 0 again (the first zero pivot,
 * 1-based) and leaves @p x untouched, never NaNs with DN_OK.
 *
 * @param[in]     lu  Factorization of A.
 * @param[in]     b   Right-hand sides, n x m, or one vector of shape (n,) (NumPy 2's rule).
 * @param[in,out] x   Solution of @p b's shape; may alias @p b.
 * @param[in]     dhl Direction helper list.
 *
 * @return Status (see file notes).
 */
int oarr_lu_solve(const oarr_lu_t* lu, const oarr_t* b, oarr_t* x, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Solves K X = B, for one matrix or a stack (NumPy 2's linalg.solve shapes).
 *
 * K is (..., n, n). A 1-D @p b of shape (n,) is one vector for every matrix: x is (..., n). Otherwise
 * @p b is (..., n, m), the batch axes broadcast and x is (bcast(...), n, m).
 *
 * @param[in]     K   Square matrix or stack.
 * @param[in]     b   Right-hand sides.
 * @param[in,out] x   Solution; may alias @p K or @p b.
 * @param[in]     dhl Direction helper list.
 *
 * @return Status (see file notes).
 */
int oarr_solve_to(const oarr_t* K, const oarr_t* b, oarr_t* x, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Inverse of a square matrix or of every matrix of a stack (..., n, n): the values of
 *        oarr_solve_to() with the identity, solved without building one.
 *
 * @param[in]     A   Square matrix or stack.
 * @param[in,out] res Inverse, A's shape; may alias @p A.
 * @param[in]     dhl Direction helper list.
 *
 * @return Status (see file notes).
 */
int oarr_inv_to(const oarr_t* A, oarr_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @name Determinants
 * @{
 */

/**
 * @brief Determinant of a square matrix, with the singular= rule (PLAN-ndarray.md "det semantics").
 *
 * n = 0 gives 1. OARR_DET_ERROR (the default), n <= 3: the division-free closed forms (cofactor
 * expansion along the first row); when their real part is exactly 0, the LU's test decides: an exactly
 * singular real part (an exactly zero pivot of dgetrf) is its info > 0 with @p res untouched (decision
 * 2026-11-14: the default raises at every n), a nonsingular one whose determinant underflowed
 * (diag(1e-200, 1e-200)) returns the value. n >= 4: the real LU, det(A_re) by NumPy's slogdet rule
 * sign * exp(sum log|u_ii|) (so the real part equals numpy.linalg.det), then A = A_re (I + M),
 * M = A_re^-1 (A - A_re), det A = det(A_re) exp(sum_{m=1..trc} (-1)^(m+1) tr(M^m) / m), exact at the
 * truncation order; an exactly singular real part is dgetrf's info > 0. A real part singular only up to
 * rounding is not detected at any n: the result inherits its conditioning. OARR_DET_EXACT at any n:
 * Bird's algorithm, n - 1 OTI matrix products F_{i+1} = mu(F_i) A on the per-order dgemm path,
 * det = (-1)^(n-1) (F_n)_00, whatever the real part, so a singular real part gives the polynomial value
 * (det(diag(e1, 1)) = e1). It is not equilibrated: rows or columns of very different scale can overflow
 * or underflow its products.
 *
 * @param[in]     A        Square matrix (2-D).
 * @param[in]     singular OARR_DET_ERROR or OARR_DET_EXACT.
 * @param[in,out] res      Determinant, over A's nact and truncation order.
 * @param[in]     dhl      Direction helper list.
 *
 * @return Status (see file notes; DN_ERR_ARGUMENT for another @p singular).
 */
int oarr_det_ex_to(const oarr_t* A, int32_t singular, otinum_t* res, dhelpl_t dhl);

/**
 * @brief oarr_det_ex_to() with OARR_DET_ERROR (the default).
 *
 * @param[in]     A   Square matrix.
 * @param[in,out] res Determinant.
 * @param[in]     dhl Direction helper list.
 *
 * @return Status (see file notes).
 */
int oarr_det_to(const oarr_t* A, otinum_t* res, dhelpl_t dhl);

/**
 * @brief Determinants of a stack (..., n, n), rank >= 2: res has the batch shape (...) (0-D for a 2-D
 *        @p A), each element by oarr_det_ex_to().
 *
 * @param[in]     A        Stack of square matrices.
 * @param[in]     singular OARR_DET_ERROR or OARR_DET_EXACT.
 * @param[in,out] res      Determinants, over A's nact and truncation order.
 * @param[in]     dhl      Direction helper list.
 *
 * @return Status (see file notes; the first failing matrix in C order of the batch decides).
 */
int oarr_det_nd_to(const oarr_t* A, int32_t singular, oarr_t* res, dhelpl_t dhl);

/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @name Residual-based Tier-2 linear algebra (2025_IJNME.pdf, src/c/dense/soa/linalg_tier2.c)
 * @{
 */

/**
 * @brief Symmetric eigendecomposition A V = V diag(w), V^T V = I via order-by-order HYPAD residual
 *        lifting in the real eigenbasis. tol < 0 uses 1e-12 * max(1, max|w0|). Repeated eigenvalues
 *        (when act_order > 0) return positive info > 0.
 */
int oarr_eigh_to(const oarr_t* A, int32_t lower, int32_t eigvals_only, double tol,
                 oarr_t* w, oarr_t* V, dhelpl_t dhl);

/**
 * @brief Generalized symmetric eigendecomposition K V = M V diag(w), V^T M V = I (M SPD) using the
 *        bordered (n+1)x(n+1) real tangent (2025_IJNME.pdf Eqs. 10-12). subset_idx == NULL computes
 *        all n modes; otherwise computes the n_subset modes listed in subset_idx (0-based).
 */
int oarr_geigh_to(const oarr_t* K, const oarr_t* M, int32_t lower, const int64_t* subset_idx,
                  int64_t n_subset, int32_t eigvals_only, double tol,
                  oarr_t* w, oarr_t* V, dhelpl_t dhl);

/**
 * @brief Reduced QR factorization A = Q R, Q^T Q = I (handles m >= n and m < n; full rank).
 */
int oarr_qr_to(const oarr_t* A, double tol, oarr_t* Q, oarr_t* R, dhelpl_t dhl);

/**
 * @brief Full-rank least squares (m >= n) or minimum-norm (m < n) solve via KKT residuals.
 *        b may be 1-D (m,) or 2-D (m, nrhs).
 */
int oarr_lstsq_to(const oarr_t* A, const oarr_t* b, double tol, oarr_t* x, dhelpl_t dhl);

/**
 * @brief Reduced SVD A = U diag(s) Vt via decoupled 2x2 residual solves (handles m >= n and m < n;
 *        nonzero distinct singular values). U and Vt may be NULL when compute_uv == 0.
 */
int oarr_svd_to(const oarr_t* A, int32_t compute_uv, double tol,
                oarr_t* U, oarr_t* s, oarr_t* Vt, dhelpl_t dhl);

/** @} */
// -------------------------------------------------------------------------------------------------------

#endif
