#ifndef OTI_SEMISPARSE_SOA_LINALG_H
#define OTI_SEMISPARSE_SOA_LINALG_H

// Semi-sparse SoA linear algebra (PLAN-semisparse.md, Section 4.4; Phase 8 7c alignment).
//
// The real part is factored once (dgetrf). For each order p the order-p blocks of the solution
// solve K_re X_p = B_p - sum_{s=1..p} K_s X_{p-s} (products restricted to order p) with one
// multi-right-hand-side dgetrs over all order-p directions. This follows
// src/c/sparse/array/algebra_lu.c without its packing step.
//
// Every function returns a status: OTI_OK (0) on success; info > 0 when the real part is exactly
// singular (leaving @p res / @p x untouched); or a negative OTI_ERR_* / OTI_LINALG_ERR_* code.
//
// Stacks (Phase 8, contracts 9.3): oarrss_solve_to(), oarrss_inv_to(), oarrss_det_nd_to() (and
// oarrss_matmul_OO_to()) take (..., n, n) operands whose leading axes broadcast (NumPy rules). Every
// matrix of the batch runs the 2-D function in parallel over whole matrices (oti_parallel_for_blas(),
// BLAS serial inside workers), so values are bit-identical across thread counts; the first failing
// matrix in C order of the batch decides the status.

/**
 * @name det modes (the singular= switch, PLAN-ndarray.md "det semantics")
 * @{
 */
#ifndef OARR_DET_ERROR
#define OARR_DET_ERROR 0 ///< Default: an exactly singular real part is info > 0 at every n.
#define OARR_DET_EXACT 1 ///< Bird's division-free algorithm at every n, whatever the real part.
#endif
/** @} */


/**
 * @brief Factors a square matrix for oarrss_lu_solve().
 *
 * @param[in]  A  Square matrix (2-D).
 * @param[out] lu Factorization. Caller releases it with oarrss_lu_free() (also after a failure).
 *
 * @return Status (see file notes).
 */
int oarrss_lu_factor(const oarrss_t* A, oarrss_lu_t* lu);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Releases a factorization from oarrss_lu_factor().
 *
 * @param[in,out] lu Factorization; left empty.
 */
void oarrss_lu_free(oarrss_lu_t* lu);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Solves A X = B with a factorization from oarrss_lu_factor().
 *
 * The solution has the union of the active sets of A and B and the larger truncation order. A
 * factorization of a singular matrix gives info > 0 again (the first zero pivot, 1-based) and leaves
 * @p x untouched.
 *
 * @param[in]     lu  Factorization of A.
 * @param[in]     b   Right-hand sides, n x m, or one vector of shape (n,) (NumPy 2's rule).
 * @param[in,out] x   Solution of @p b's shape; may alias @p b.
 * @param[in]     dhl Direction helper list.
 *
 * @return Status (see file notes).
 */
int oarrss_lu_solve(const oarrss_lu_t* lu, const oarrss_t* b, oarrss_t* x, dhelpl_t dhl);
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
int oarrss_solve_to(const oarrss_t* K, const oarrss_t* b, oarrss_t* x, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Inverse of a square matrix or of every matrix of a stack (..., n, n).
 *
 * @param[in]     A   Square matrix or stack.
 * @param[in,out] res Inverse, A's shape; may alias @p A.
 * @param[in]     dhl Direction helper list.
 *
 * @return Status (see file notes).
 */
int oarrss_inv_to(const oarrss_t* A, oarrss_t* res, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @name Determinants
 * @{
 */

/**
 * @brief Determinant of a square matrix (2-D), with the singular= rule.
 *
 * n = 0 gives 1 over A's active bases and truncation order. OARR_DET_ERROR (default): division-free
 * closed forms for n <= 3 (consulting dgetrf only when the real determinant is exactly 0; an exactly
 * singular real part returns info > 0 leaving @p res untouched); for n >= 4, the real LU with NumPy's
 * slogdet rule sign * exp(sum log|u_ii|) and the per-order series det(A_re) exp(sum (-1)^(m+1)
 * tr(M^m) / m). OARR_DET_EXACT: Bird's division-free algorithm over A's active bases with exact
 * power-of-two row scaling (frexp/ldexp) at every n, whatever the real part.
 *
 * @param[in]     A        Square matrix (2-D).
 * @param[in]     singular OARR_DET_ERROR or OARR_DET_EXACT.
 * @param[in,out] res      Determinant, over A's active bases and truncation order.
 * @param[in]     dhl      Direction helper list.
 *
 * @return Status (see file notes; OTI_ERR_ARGUMENT for another @p singular).
 */
int oarrss_det_ex_to(const oarrss_t* A, int32_t singular, ssotinum_t* res, dhelpl_t dhl);

/**
 * @brief oarrss_det_ex_to() with OARR_DET_ERROR (the default).
 *
 * @param[in]     A   Square matrix.
 * @param[in,out] res Determinant.
 * @param[in]     dhl Direction helper list.
 *
 * @return Status (see file notes).
 */
int oarrss_det_to(const oarrss_t* A, ssotinum_t* res, dhelpl_t dhl);

/**
 * @brief Determinants of a stack (..., n, n), rank >= 2: res has the batch shape (...) (0-D for a 2-D
 *        @p A), each element by oarrss_det_ex_to(). Atomic: any failing matrix leaves @p res untouched.
 *
 * @param[in]     A        Stack of square matrices.
 * @param[in]     singular OARR_DET_ERROR or OARR_DET_EXACT.
 * @param[in,out] res      Determinants, over A's active bases and truncation order.
 * @param[in]     dhl      Direction helper list.
 *
 * @return Status (see file notes; the first failing matrix in C order of the batch decides).
 */
int oarrss_det_nd_to(const oarrss_t* A, int32_t singular, oarrss_t* res, dhelpl_t dhl);

/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @name Residual-based Tier-2 linear algebra (2025_IJNME.pdf, src/c/semisparse/soa/linalg_tier2.c)
 * @{
 */

int oarrss_eigh_to(const oarrss_t* A, int32_t lower, int32_t eigvals_only, double tol,
                   oarrss_t* w, oarrss_t* V, dhelpl_t dhl);

int oarrss_geigh_to(const oarrss_t* K, const oarrss_t* M, int32_t lower, const int64_t* subset_idx,
                    int64_t n_subset, int32_t eigvals_only, double tol,
                    oarrss_t* w, oarrss_t* V, dhelpl_t dhl);

int oarrss_qr_to(const oarrss_t* A, double tol, oarrss_t* Q, oarrss_t* R, dhelpl_t dhl);

int oarrss_lstsq_to(const oarrss_t* A, const oarrss_t* b, double tol, oarrss_t* x, dhelpl_t dhl);

int oarrss_svd_to(const oarrss_t* A, int32_t compute_uv, double tol,
                  oarrss_t* U, oarrss_t* s, oarrss_t* Vt, dhelpl_t dhl);

/** @} */
// -------------------------------------------------------------------------------------------------------

#endif
