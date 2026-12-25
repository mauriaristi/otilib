/**
 * @file linalg.h
 * @brief Diagonal semi-sparse SoA linear algebra: Tier-1 batched LAPACK (`dgetrf`/`dgetrs`) and
 *        Tier-2 residual lifting (`eigh`, `geigh`, `qr`, `lstsq`, `svd`). Zero `dhelpl_t`.
 */

#ifndef OTI_DIAGONAL_SOA_LINALG_H
#define OTI_DIAGONAL_SOA_LINALG_H

#ifndef OARR_DET_ERROR
#define OARR_DET_ERROR 0 ///< Exactly singular real part returns info > 0.
#define OARR_DET_EXACT 1 ///< Bird's division-free algorithm at every n.
#endif

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TIER 1     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Tier-1 dense linear algebra (LU, solve, inverse, determinant)
 * @{
 */

/** @brief Computes the real-part LU factorization of @p A and retains derivative blocks in @p lu. */
int  oarrdss_lu_factor(const oarrdss_t* A, oarrdss_lu_t* lu);
/** @brief Frees buffers owned by @p lu. */
void oarrdss_lu_free(oarrdss_lu_t* lu);
/** @brief Solves `A x = b` reusing a precomputed factorization @p lu (batched `dgetrs`). */
int  oarrdss_lu_solve(const oarrdss_lu_t* lu, const oarrdss_t* b, oarrdss_t* x);

/** @brief Solves `K x = b` for 2-D or stacked n-D matrices. */
int  oarrdss_solve_to(const oarrdss_t* K, const oarrdss_t* b, oarrdss_t* x);
/** @brief Computes the matrix inverse `res = A^-1`. */
int  oarrdss_inv_to(const oarrdss_t* A, oarrdss_t* res);

/** @brief Determinant of square matrix @p A with explicit singularity mode (`OARR_DET_*`). */
int  oarrdss_det_ex_to(const oarrdss_t* A, int32_t singular, dssotinum_t* res);
/** @brief Determinant of square matrix @p A into scalar @p res. */
int  oarrdss_det_to(const oarrdss_t* A, dssotinum_t* res);
/** @brief Batched determinant of stacked n-D square matrices. */
int  oarrdss_det_nd_to(const oarrdss_t* A, int32_t singular, oarrdss_t* res);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TIER 2     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Tier-2 dense linear algebra (residual lifting)
 * @{
 */

/** @brief Symmetric eigendecomposition `A V = V diag(w)` (supports simple eigenvalues). */
int oarrdss_eigh_to(const oarrdss_t* A, int32_t lower, int32_t eigvals_only, double tol,
                    oarrdss_t* w, oarrdss_t* V);

/** @brief Generalized symmetric eigendecomposition `K V = M V diag(w)` (optional index subset). */
int oarrdss_geigh_to(const oarrdss_t* K, const oarrdss_t* M, int32_t lower,
                     const int64_t* subset_idx, int64_t n_subset, int32_t eigvals_only, double tol,
                     oarrdss_t* w, oarrdss_t* V);

/** @brief Thin/reduced QR factorization `A = Q R`. */
int oarrdss_qr_to(const oarrdss_t* A, double tol, oarrdss_t* Q, oarrdss_t* R);

/** @brief Linear least-squares solution minimizing `||A x - b||_2`. */
int oarrdss_lstsq_to(const oarrdss_t* A, const oarrdss_t* b, double tol, oarrdss_t* x);

/** @brief Singular value decomposition `A = U diag(s) Vt` (simple singular values). */
int oarrdss_svd_to(const oarrdss_t* A, int32_t compute_uv, double tol,
                   oarrdss_t* U, oarrdss_t* s, oarrdss_t* Vt);

/** @} */

#endif
