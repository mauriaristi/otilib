/**
 * @file csr.h
 * @brief Diagonal dense sparse matrices: LIL triplet builder (`lild_t`) of `dotinum_t` entries and
 *        CSR view (`csrd_t`) backed by `OTI_META_DIAG_DENSE`.
 */

#ifndef OTI_DIAGONAL_DENSE_CSR_H
#define OTI_DIAGONAL_DENSE_CSR_H

/** @brief Hash-table triplet builder of a sparse matrix of diagonal dense scalars. */
typedef struct {
    dotinum_t* p_val;  ///< Entry values, length `nnz` (capacity `cap`).
    uint64_t*  p_row;  ///< Entry row indices, length `nnz`.
    uint64_t*  p_col;  ///< Entry column indices, length `nnz`.
    uint64_t*  p_slot; ///< Open-addressing hash table (`entry index + 1`, 0 = empty), length `nslot`.
    uint64_t   nnz;    ///< Number of stored entries.
    uint64_t   cap;    ///< Allocated capacity of `p_val`, `p_row`, `p_col`.
    uint64_t   nslot;  ///< Hash table length (power of two; 0 before first insertion).
    uint64_t   nrows;  ///< Number of rows.
    uint64_t   ncols;  ///< Number of columns.
} lild_t;

typedef csrdss_t csrd_t; ///< Diagonal dense CSR view (shares `csrdss_t` layout).

/**
 * @name Diagonal dense triplet builder (`lild_t`)
 * @{
 */

/** @brief Initializes an empty `nrows x ncols` triplet builder. */
lild_t           lild_init(uint64_t nrows, uint64_t ncols);
/** @brief Frees all entries and hash-table buffers of @p lil. */
void             lild_free(lild_t* lil);
/** @brief Returns a pointer to entry `(i, j)` or `NULL` if absent. */
const dotinum_t* lild_get(const lild_t* lil, uint64_t i, uint64_t j);
/** @brief Overwrites entry `(i, j)` with @p val. */
int              lild_set(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val);
/** @brief Overwrites entry `(i, j)` with real value @p val. */
int              lild_set_r(lild_t* lil, uint64_t i, uint64_t j, coeff_t val);
/** @brief Accumulates @p val into entry `(i, j)`. */
int              lild_add(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val);
/** @brief Scatters an `nr x nc` diagonal dense block @p blk into `@p rows x @p cols`. */
int              lild_add_block(lild_t* lil, const uint64_t* rows, uint64_t nr,
                                const uint64_t* cols, uint64_t nc, const oarrd_t* blk);
/** @brief Deep-copies @p src into @p dst. */
int              lild_copy_to(const lild_t* src, lild_t* dst);
/** @brief Returns the maximum truncation order across all stored entries. */
ord_t            lild_trc_order(const lild_t* lil);
/** @brief Computes the row-major sorted entry permutation and CSR `indptr`. */
int              lild_sorted(const lild_t* lil, uint64_t* perm, int64_t* indptr);
/** @brief Converts @p lil into a diagonal dense CSR representation (`val`, `indices`, `indptr`). */
int              lild_to_csr(const lild_t* lil, oarrd_t* val, int64_t* indices, int64_t* indptr);

/** @} */

#endif
