/**
 * @file csr.h
 * @brief Diagonal semi-sparse OTI sparse matrices: hash-table triplet builder (`lildss_t`),
 *        read-only CSR view (`csrdss_t`), matmul, and order-by-order solve helpers.
 */

#ifndef OTI_DIAGONAL_CSR_H
#define OTI_DIAGONAL_CSR_H

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     STATUS CODES     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

#define CSRDSS_OK            0  ///< Success.
#define CSRDSS_ERR_SIZE    (-1) ///< Incompatible shapes (same value as OTI_LINALG_ERR_SIZE).
#define CSRDSS_ERR_INDEX  (-10) ///< Invalid CSR pattern (indptr not monotone, index out of range).
#define CSRDSS_ERR_SET    (-11) ///< The matrix's active set is not contained in the array's.
#define CSRDSS_ERR_ORDER  (-12) ///< Order out of range (solve right-hand side).


// -------------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES      -------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Triplet builder of a sparse matrix of diagonal OTI numbers (backs lil_matrix).
 */
typedef struct {
    dssotinum_t* p_val; ///< Entry values, length nnz (capacity cap).
    uint64_t*    p_row; ///< Entry rows, length nnz.
    uint64_t*    p_col; ///< Entry columns, length nnz.
    uint64_t*   p_slot; ///< Open-addressing hash table of entry index + 1 (0 = empty), length nslot.
    uint64_t       nnz; ///< Number of stored entries.
    uint64_t       cap; ///< Capacity of p_val, p_row and p_col.
    uint64_t     nslot; ///< Hash table length, power of two (0 before first insertion).
    uint64_t     nrows; ///< Number of rows.
    uint64_t     ncols; ///< Number of columns.
} lildss_t;             ///< Diagonal semi-sparse triplet builder type.

/**
 * @brief Read-only view of a CSR matrix of diagonal OTI numbers.
 */
typedef struct {
    const oarrdss_t*  p_val; ///< Values, nnz x 1, one active set.
    const int64_t* p_indices; ///< Column of each entry, length nnz.
    const int64_t*  p_indptr; ///< Row starts, length nrows + 1.
    uint64_t          nrows; ///< Number of rows.
    uint64_t          ncols; ///< Number of columns.
} csrdss_t;                  ///< Diagonal semi-sparse CSR view type.


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------    TRIPLET BUILDER   ------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Triplet builder (`lildss_t`)
 * @{
 */

/** @brief Initializes an empty `nrows x ncols` triplet builder. */
lildss_t           lildss_init(uint64_t nrows, uint64_t ncols);
/** @brief Frees all stored entries and hash-table buffers of @p lil. */
void               lildss_free(lildss_t* lil);
/** @brief Returns a pointer to entry `(i, j)` or `NULL` if absent. */
const dssotinum_t* lildss_get(const lildss_t* lil, uint64_t i, uint64_t j);
/** @brief Overwrites entry `(i, j)` with @p val. */
int                lildss_set(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val);
/** @brief Overwrites entry `(i, j)` with real value @p val. */
int                lildss_set_r(lildss_t* lil, uint64_t i, uint64_t j, coeff_t val);
/** @brief Accumulates @p val into entry `(i, j)`. */
int                lildss_add(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val);
/** @brief Scatters an `nr x nc` block @p blk into `@p rows x @p cols`. */
int                lildss_add_block(lildss_t* lil, const uint64_t* rows, uint64_t nr,
                                    const uint64_t* cols, uint64_t nc, const oarrdss_t* blk);
/** @brief Deep-copies @p src into @p dst. */
int                lildss_copy_to(const lildss_t* src, lildss_t* dst);
/** @brief Returns the maximum truncation order across all stored entries. */
ord_t              lildss_trc_order(const lildss_t* lil);
/** @brief Computes the row-major entry permutation and CSR `indptr`. */
int                lildss_sorted(const lildss_t* lil, uint64_t* perm, int64_t* indptr);
/** @brief Converts @p lil to CSR representation (`val`, `indices`, `indptr`). */
int                lildss_to_csr(const lildss_t* lil, oarrdss_t* val, int64_t* indices,
                                 int64_t* indptr);

/** @} */


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------          CSR         ------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name CSR view operations (`csrdss_t`)
 * @{
 */

/** @brief Validates monotonicity and index bounds of @p K (`CSRDSS_OK` or `CSRDSS_ERR_INDEX`). */
int csrdss_check(const csrdss_t* K);
/** @brief Converts CSR matrix @p K into a dense `oarrdss_t` array. */
int csrdss_to_dense(const csrdss_t* K, oarrdss_t* res);
/** @brief Computes sparse-dense product `res = K @ x`. */
int csrdss_matmul_to(const csrdss_t* K, const oarrdss_t* x, oarrdss_t* res);
/** @brief Initializes solution array @p u for order-by-order sparse solve of `K u = b`. */
int csrdss_solve_init(const csrdss_t* K, const oarrdss_t* b, oarrdss_t* u);
/** @brief Forms the order-@p n right-hand side residual in @p u for the real sparse solver. */
int csrdss_solve_rhs(const csrdss_t* K, oarrdss_t* u, ord_t n);

/** @} */

#endif
