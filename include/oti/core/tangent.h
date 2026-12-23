#ifndef OTI_CORE_TANGENT_H
#define OTI_CORE_TANGENT_H

// -------------------------------------------------------------------------------------------------------
// Tangent solves of the matrix inverse, shared by the dense, semi-sparse and diagonal SoA engines.
//
// The inverse X of an OTI matrix A solves A X = I order by order. Every order p > 0 and every direction
// has the same tangent, the real block A0:
//   A0 X_p = R_p,   R_p = -sum_{s=1}^{p} A_s X_{p-s}
// X_0 = A0^{-1} is known by then, and the product X_0 R_p is faster than dgetrs. X_0 has an error of
// about eps cond(A0), so the product is as accurate as dgetrs only while |X_0| |R_p| stays near |X_p|.
// This is checked for each column, and dgetrs solves the columns that fail.
// -------------------------------------------------------------------------------------------------------

#include <stdint.h>

#include "oti/core.h"

#ifdef __cplusplus
extern "C" {
#endif

/// Growth limit of the dense and semi-sparse engines. It keeps the average residual A X - I within 2x of
/// dgetrs (30 reaches 2.2x for matrices up to 8 x 8); without a limit the residual grows with cond(A0)
/// when A_q is A0 with scaled columns.
#define OTI_TANGENT_GROWTH 15.0

/// Largest cond_1(A0) for which the determinants multiply by A0^{-1} (oti_tangent_inverse()).
#define OTI_TANGENT_DET_COND 300.0

/// Columns multiplied at a time by solves in place (at least the matrix size).
#ifndef OTI_TANGENT_COLS
#define OTI_TANGENT_COLS 256
#endif

/**
 * @brief State of the tangent solves of one matrix inverse. Set by oti_tangent_init().
 */
typedef struct {
    uint64_t       n; ///< Matrix size.
    uint64_t    step; ///< Columns multiplied at a time.
    const coeff_t* lu; ///< LU factors of the real block (column-major).
    const int*  ipiv; ///< Pivots of dgetrf.
    const coeff_t* X0; ///< Inverse of the real block (column-major).
    coeff_t*       W; ///< Workspace of `cols` columns, or NULL.
    uint64_t*    idx; ///< Columns to solve again (n indices), or NULL.
    double    growth; ///< Largest nx0 |R_j| / |X_j| accepted from the product.
    double       nx0; ///< 1-norm of X0; 0 when no column needs a check.
    int       use_lu; ///< Solve every column with dgetrs.
    int        begun; ///< The first group of columns is done.
} oti_tangent_t;
// -------------------------------------------------------------------------------------------------------


/**
 * @brief C = A * B, or C -= A * B, with A n x n and B and C n x m, all contiguous and column-major.
 *
 * Unrolled for small n, where the overhead of a BLAS call dominates, else dgemm.
 *
 * @param[in]     n   Size of A (n >= 1).
 * @param[in]     m   Columns of B and C.
 * @param[in]     sub 0: C = A * B; 1: C -= A * B.
 * @param[in]     A   Left factor.
 * @param[in]     B   Right factor.
 * @param[in,out] C   Result. Must not overlap A or B.
 */
void oti_tangent_mul(int n, int m, int sub, const coeff_t* A, const coeff_t* B, coeff_t* C);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief 1-norm (largest column sum of absolute values) of an n x n matrix.
 *
 * @param[in] a  First element.
 * @param[in] rs Row stride in elements.
 * @param[in] cs Column stride in elements.
 * @param[in] n  Matrix size.
 *
 * @return The norm, NaN if any entry is NaN.
 */
double oti_tangent_norm1(const coeff_t* a, int64_t rs, int64_t cs, uint64_t n);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief sum_i x[i] y[i] with 8 partial sums (a fixed summation order).
 *
 * @param[in] x   First vector.
 * @param[in] y   Second vector.
 * @param[in] cnt Number of elements.
 *
 * @return The dot product.
 */
double oti_tangent_dot(const coeff_t* x, const coeff_t* y, uint64_t cnt);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief b = a^T for contiguous n x n matrices.
 *
 * @param[in]  a Matrix.
 * @param[out] b Its transpose. Must not overlap @p a.
 * @param[in]  n Matrix size.
 */
void oti_tangent_transpose(const coeff_t* a, coeff_t* b, uint64_t n);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Inverse of the real block for the determinant, when it can replace dgetrs.
 *
 * The products A0^{-1} A_q are as accurate as dgetrs (within 2x) only for a well-conditioned A0. When
 * A_q cancels against A0^{-1} (A_q = A0 D, D diagonal), the error is 1.6x that of dgetrs at
 * cond_1(A0) = 300, 2-4x at 1e4 and 3-7x at 1e10.
 *
 * @param[in]  A0    Real block (contiguous, column-major).
 * @param[in]  lu    Its LU factors.
 * @param[in]  ipiv  Pivots of dgetrf.
 * @param[in]  n     Matrix size (n >= 1, fits a LAPACK int).
 * @param[out] inv   A0^{-1} (n x n).
 * @param[out] inv_t A0^{-T} (n x n).
 *
 * @return 1 if cond_1(A0) <= OTI_TANGENT_DET_COND; else 0, with the contents of inv and inv_t undefined.
 */
int oti_tangent_inverse(const coeff_t* A0, const coeff_t* lu, const int* ipiv, uint64_t n, coeff_t* inv,
                        coeff_t* inv_t);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Workspace columns for solves in place of up to ncol columns.
 *
 * @param[in] n    Matrix size.
 * @param[in] ncol Most columns of one oti_tangent_solve() call (a multiple of n).
 *
 * @return The number of columns, at least n and at most ncol.
 */
static inline uint64_t oti_tangent_cols(uint64_t n, uint64_t ncol){

    uint64_t c = (n < OTI_TANGENT_COLS) ? OTI_TANGENT_COLS : n;

    return (c < ncol) ? c : ncol;

}
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Prepares the tangent solves of one inverse.
 *
 * Without memory for the workspace, the solves use dgetrs.
 *
 * @param[out] t    State. Allocates its workspace; release it with oti_tangent_free().
 * @param[in]  n    Matrix size (n >= 1, fits a LAPACK int).
 * @param[in]  lu   LU factors of the real block A0. Must outlive @p t.
 * @param[in]  ipiv Pivots of dgetrf. Must outlive @p t.
 * @param[in]  X0   Inverse of A0. Must outlive @p t.
 * @param[in]  na0  1-norm of A0.
 * @param[in]  growth Largest |X_0| |R_j| / |X_0 R_j| for which a column keeps the product.
 * @param[in]  cols Columns of the workspace t->W (at least n).
 */
void oti_tangent_init(oti_tangent_t* t, uint64_t n, const coeff_t* lu, const int* ipiv, const coeff_t* X0,
                      double na0, double growth, uint64_t cols);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Releases the workspace of oti_tangent_init().
 *
 * @param[in,out] t State.
 */
void oti_tangent_free(oti_tangent_t* t);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Solves A0 X = R for all the columns of one order.
 *
 * @param[in,out] t    State of oti_tangent_init().
 * @param[in]     ncol Number of columns.
 * @param[in,out] R    Right-hand sides (n x ncol, column-major): equal to @p X (solved in place), or a
 *                     separate block, whose contents are lost.
 * @param[out]    X    Solution (n x ncol, column-major).
 *
 * @return 0, or the info of dgetrs.
 */
int oti_tangent_solve(oti_tangent_t* t, uint64_t ncol, coeff_t* R, coeff_t* X);
// -------------------------------------------------------------------------------------------------------

#ifdef __cplusplus
}
#endif

#endif
