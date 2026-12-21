#ifndef OTI_DIAGONAL_CSR_H
#define OTI_DIAGONAL_CSR_H

// Diagonal semi-sparse OTI sparse matrices: SoA CSR, triplet (lil) builder, solve (PLAN-diagonal.md
// Phase 3, mirroring include/oti/semisparse/csr/csr.h).
//
// Zero precomputed multiplication tables; zero dhelpl_t. A CSR matrix pairs SciPy-compatible int64
// indices/indptr with an nnz x 1 oarrdss_t values array (order-major layout).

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

lildss_t           lildss_init(uint64_t nrows, uint64_t ncols);
void               lildss_free(lildss_t* lil);
const dssotinum_t* lildss_get(const lildss_t* lil, uint64_t i, uint64_t j);
int                lildss_set(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val);
int                lildss_set_r(lildss_t* lil, uint64_t i, uint64_t j, coeff_t val);
int                lildss_add(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val);
int                lildss_add_block(lildss_t* lil, const uint64_t* rows, uint64_t nr,
                                    const uint64_t* cols, uint64_t nc, const oarrdss_t* blk);
int                lildss_copy_to(const lildss_t* src, lildss_t* dst);
ord_t              lildss_trc_order(const lildss_t* lil);
int                lildss_sorted(const lildss_t* lil, uint64_t* perm, int64_t* indptr);
int                lildss_to_csr(const lildss_t* lil, oarrdss_t* val, int64_t* indices,
                                 int64_t* indptr);


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------          CSR         ------------------------------------------
// -------------------------------------------------------------------------------------------------------

int csrdss_check(const csrdss_t* K);
int csrdss_to_dense(const csrdss_t* K, oarrdss_t* res);
int csrdss_matmul_to(const csrdss_t* K, const oarrdss_t* x, oarrdss_t* res);
int csrdss_solve_init(const csrdss_t* K, const oarrdss_t* b, oarrdss_t* u);
int csrdss_solve_rhs(const csrdss_t* K, oarrdss_t* u, ord_t n);

#endif
