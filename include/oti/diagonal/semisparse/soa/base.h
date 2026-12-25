/**
 * @file base.h
 * @brief Diagonal semi-sparse SoA arrays (`oarrdss_t`): memory, element/block access, truncation,
 *        compaction, closed-form conversions, and n-D views/indexing.
 *
 * Zero precomputed multiplication tables; zero `exit()` calls. Every `_to` entry point returns
 * an `oti_status` code (overflow uses `OTI_ERR_SIZE`).
 */

#ifndef OTI_DIAGONAL_SOA_BASE_H
#define OTI_DIAGONAL_SOA_BASE_H

#include "oti/real/ndarray/views.h"

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Memory and creation
 * @{
 */

/** @brief Returns an empty diagonal SoA array. */
oarrdss_t oarrdss_init(void);

/** @brief Allocates an `nrows x ncols` zero matrix over sorted bases @p bases (length @p k). */
oarrdss_t oarrdss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                        ord_t trc_order);

/** @brief Wraps a 2-D real array (`nrows x ncols`) as an order-@p trc_order diagonal SoA array. */
oarrdss_t oarrdss_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order);

/** @brief Returns an `n x n` real identity matrix as a diagonal SoA array. */
oarrdss_t oarrdss_eye(uint64_t n, ord_t trc_order);

/** @brief Ensures capacity for at least @p cap bases, @p nrows x @p ncols, and @p trc_order. */
int       oarrdss_reserve(oarrdss_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols,
                          ord_t trc_order);
/** @brief Variant of oarrdss_reserve() selecting `OTI_META_DIAG_BASES` or `OTI_META_DIAG_DENSE`. */
int       oarrdss_reserve_kind(oarrdss_t* arr, int32_t kind, bases_t cap, uint64_t nrows,
                               uint64_t ncols, ord_t trc_order);

/** @brief Releases buffers held by @p arr and resets it to empty. */
void      oarrdss_free(oarrdss_t* arr);

/** @brief Returns a deep copy of @p arr. */
oarrdss_t oarrdss_copy(const oarrdss_t* arr);

/** @brief Deep-copies @p arr into @p res (aliasing safe). */
int       oarrdss_copy_to(const oarrdss_t* arr, oarrdss_t* res);

/** @brief Merges sorted bases @p bases (length @p k) into @p arr (zero-filling new slots). */
int       oarrdss_add_bases(const bases_t* bases, bases_t k, oarrdss_t* arr);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Element, block, and diagnostic access
 * @{
 */

/** @brief Returns pointer to order-@p order block for 1-based basis @p base (`NULL` if absent). */
coeff_t*    oarrdss_get_block_base(bases_t base, ord_t order, const oarrdss_t* arr);
/** @brief Returns pointer to order-@p order block for global direction @p idx (`NULL` if mixed/absent). */
coeff_t*    oarrdss_get_block(imdir_t idx, ord_t order, const oarrdss_t* arr);

/** @brief Returns a copy of element `(i, j)` as a `dssotinum_t`. */
dssotinum_t oarrdss_get_item(uint64_t i, uint64_t j, const oarrdss_t* arr);
/** @brief Writes element `(i, j)` into @p res. */
int         oarrdss_get_item_to(uint64_t i, uint64_t j, const oarrdss_t* arr, dssotinum_t* res);

/**
 * @brief Writes scalar @p num into element `(i, j)` of @p arr (rank 0, 1 or 2).
 *
 * Grows @p arr to the bases and truncation order of @p num when needed.
 *
 * @param[in]     num Scalar.
 * @param[in]     i   Row.
 * @param[in]     j   Column.
 * @param[in,out] arr Destination. On error the element keeps its value.
 *
 * @return OTI_OK; OTI_ERR_ARGUMENT; OTI_ERR_INDEX (out of range, or rank above 2);
 *         OTI_ERR_READONLY; OTI_ERR_BUSY (growth through or under a view); OTI_ERR_MEMORY.
 */
int         oarrdss_set_item(const dssotinum_t* num, uint64_t i, uint64_t j, oarrdss_t* arr);
/** @brief Writes real value @p val into element `(i, j)` of @p arr. */
int         oarrdss_set_item_r(coeff_t val, uint64_t i, uint64_t j, oarrdss_t* arr);

/** @brief Fraction of nonzero coefficients across all stored blocks. */
double      oarrdss_density(const oarrdss_t* arr);
/** @brief Total heap bytes allocated for @p arr's blocks and metadata. */
size_t      oarrdss_memory_size(const oarrdss_t* arr);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     TRUNCATION & COMPACTION     -------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Truncation and compaction
 * @{
 */

/** @brief Removes terms of order `>= order` along 1-based basis @p base. */
int oarrdss_truncate_base_to(bases_t base, ord_t order, const oarrdss_t* arr, oarrdss_t* res);
/** @brief Removes terms of order `>= order` along global direction @p idx. */
int oarrdss_truncate_im_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res);
/** @brief Removes all terms of order `>= order` across all bases. */
int oarrdss_truncate_order_to(ord_t order, const oarrdss_t* arr, oarrdss_t* res);
/** @brief Retains only order-@p order coefficients in every entry. */
int oarrdss_get_order_im_to(ord_t order, const oarrdss_t* arr, oarrdss_t* res);
/** @brief Drops all-zero active bases and tightens `act_order`. */
int oarrdss_compact_to(const oarrdss_t* arr, oarrdss_t* res);

/** @} */

// -------------------------------------------------------------------------------------------------------
// --------------------------------     FULL <-> DIAGONAL CONVERSIONS     --------------------------------
// -------------------------------------------------------------------------------------------------------

/** @brief Projects a semi-sparse SoA array onto its pure diagonal terms (zero dhelp lookup). */
int oarrdss_from_oarrss_to(const oarrss_t* src, oarrdss_t* res);

/** @brief Losslessly embeds a diagonal SoA array into a semi-sparse SoA array (zero dhelp lookup). */
int oarrdss_to_oarrss_to(const oarrdss_t* src, oarrss_t* res);

/** @brief Projects a dense SoA array onto its pure diagonal terms (zero dhelp lookup). */
int oarrdss_from_oarr_to(const oarr_t* src, oarrdss_t* res);

/** @brief Losslessly embeds a diagonal SoA array into a dense SoA array (zero dhelp lookup). */
int oarrdss_to_oarr_to(const oarrdss_t* src, oarr_t* res);

/** @brief Projects a sparse array onto its pure diagonal terms (monotone/inverse, zero dhelp). */
int       oarrdss_from_arrso_to(const arrso_t* src, oarrdss_t* res);
oarrdss_t oarrdss_from_arrso(const arrso_t* src);

/**
 * @brief Projects a sparse array onto an F-order oarrdss_t, optionally pruned to @p keep_bases.
 *
 * Logical shape kind @p lk: 0 -> 2-D (nrows, ncols), 1 -> 1-D (nrows,), 2 -> 0-D ().
 */
int oarrdss_from_arrso_pruned(const arrso_t* arr, int32_t lk, const bases_t* keep_bases, bases_t nb,
                              oarrdss_t* res);

/** @brief Losslessly embeds a diagonal SoA array (rank <= 2) into a sparse array (hockey-stick). */
int     oarrdss_to_arrso_to(const oarrdss_t* arr, arrso_t* res, dhelpl_t dhl);
arrso_t oarrdss_to_arrso(const oarrdss_t* arr, dhelpl_t dhl);

// -------------------------------------------------------------------------------------------------------
// -------------------------------------     N-D ARRAYS & VIEWS     --------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_zeros_nd_kind_to(int32_t kind, const bases_t* bases, bases_t k, int32_t ndim,
                             const int64_t* shape, int32_t layout, ord_t trc_order, oarrdss_t* res);

int oarrdss_zeros_nd_to(const bases_t* bases, bases_t k, int32_t ndim, const int64_t* shape,
                        int32_t layout, ord_t trc_order, oarrdss_t* res);

int oarrdss_from_real_nd_kind_to(const ndarr_t* data, int32_t kind, ord_t trc_order, int32_t layout,
                                 oarrdss_t* res);

int oarrdss_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrdss_t* res);

int oarrdss_from_dssoti_to(const dssotinum_t* num, oarrdss_t* res);

int oarrdss_get_elem_to(const oarrdss_t* arr, int32_t n, const int64_t* index, dssotinum_t* res);

int oarrdss_view_matrix(const oarrdss_t* arr, uint64_t nrows, uint64_t ncols, oarrdss_t* view);

int oarrdss_grow_layout(oarrdss_t* arr, const bases_t* bases, bases_t k, ord_t trc_order);

int oarrdss_assign_to(const oarrdss_t* src, oarrdss_t* dst);

int oarrdss_view_index(const oarrdss_t* src, int32_t nidx, const nd_index_t* idx, oarrdss_t* res);

int oarrdss_view_transpose(const oarrdss_t* src, int32_t naxes, const int32_t* axes,
                           oarrdss_t* res);

int oarrdss_view_reshape(const oarrdss_t* src, int32_t ndim, const int64_t* shape, int32_t layout,
                         oarrdss_t* res);

int oarrdss_reshape_copy_to(const oarrdss_t* src, int32_t ndim, const int64_t* shape,
                            int32_t layout, oarrdss_t* res);

int oarrdss_reshape_root(oarrdss_t* arr, int32_t ndim, const int64_t* shape);

int oarrdss_index_get_to(const oarrdss_t* src, int32_t nidx, const nd_index_t* idx, oarrdss_t* res);

int oarrdss_index_set(oarrdss_t* dst, int32_t nidx, const nd_index_t* idx, const oarrdss_t* src);

/**
 * @brief dst[idx] = num (broadcast to the indexed region; a single element is written in place).
 *
 * @param[in,out] dst  Destination, grown to num's bases and truncation order when needed.
 * @param[in]     nidx Number of items.
 * @param[in]     idx  Items.
 * @param[in]     num  Scalar.
 *
 * @return As oarrdss_set_item(), and as oarrdss_index_set() for a region.
 */
int oarrdss_index_set_o(oarrdss_t* dst, int32_t nidx, const nd_index_t* idx,
                        const dssotinum_t* num);

int oarrdss_index_set_r(oarrdss_t* dst, int32_t nidx, const nd_index_t* idx, coeff_t val);

int  oarrdss_is_shared(const oarrdss_t* arr);

void oarrdss_raise_act(oarrdss_t* arr, ord_t act);

#endif
