#ifndef OTI_SEMISPARSE_SOA_BASE_H
#define OTI_SEMISPARSE_SOA_BASE_H

// Semi-sparse SoA arrays: memory, element and block access, conversions.
//
// Conventions follow include/oti/semisparse/scalar/base.h: allocating functions return an array
// the caller releases with oarrss_free(); `_to` variants write into an existing array, grow it as
// needed and replace its set, shape, truncation order and values; @p res may alias any input.
// Operations between two arrays work over the union of their active sets and the larger
// truncation order (as arrso_t).
//
// Phase 8: the element shape S has any rank 0 .. OTI_ND_MAXDIM - 1. Roots are compact in F (default,
// OARR_CANON) or C order inside each block. Retained views (OARR_VIEW) share both the buffer and the
// oti_meta_t (OTI_META_BASES) of their root, so layout changes fail with OTI_ERR_BUSY while views or
// exports live (contracts 7.2-7.3). Elementwise operations broadcast with NumPy rules; a view or a
// shared root receives results through oarrss_assign_to() (never clips, never lowers act_order).

#include "oti/real/ndarray/views.h"



/**
 * @brief Block number of local direction @p i of order @p p (order 0: the real block).
 *
 * @param[in] k Number of bases.
 * @param[in] p Order.
 * @param[in] i Local direction index within order p (0 for p = 0).
 *
 * @return 0 for p = 0, otherwise 1 + sshelp_order_offset(k, p) + i.
 */
static inline uint64_t oarrss_block_index(bases_t k, ord_t p, ndir_t i){

    return (p == 0) ? 0 : 1 + sshelp_order_offset(k, p) + i;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Empty 0 x 0 array with no bases and truncation order 0.
 *
 * @return Array with NULL buffers (flag = 1). oarrss_free() on it is a no-op.
 */
oarrss_t oarrss_init(void);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Creates a zero array over the given active bases.
 *
 * @param[in] bases     Active global bases, strictly increasing, length @p k. May be NULL if k = 0.
 * @param[in] k         Number of active bases.
 * @param[in] nrows     Number of rows.
 * @param[in] ncols     Number of columns.
 * @param[in] trc_order Truncation order.
 *
 * @return Newly allocated array (act_order = 0). Caller must free via oarrss_free().
 */
oarrss_t oarrss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                      ord_t trc_order);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Creates a real array (no bases) from a column-major buffer.
 *
 * @param[in] data      nrows*ncols reals, column-major. May be NULL for zeros.
 * @param[in] nrows     Number of rows.
 * @param[in] ncols     Number of columns.
 * @param[in] trc_order Truncation order.
 *
 * @return Newly allocated array. Caller must free via oarrss_free().
 */
oarrss_t oarrss_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Creates an identity matrix with no bases.
 *
 * @param[in] n         Number of rows and columns.
 * @param[in] trc_order Truncation order.
 *
 * @return Newly allocated array. Caller must free via oarrss_free().
 */
oarrss_t oarrss_eye(uint64_t n, ord_t trc_order);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Grows the buffers of an array to hold at least @p cap bases at @p trc_order with the
 * given shape.
 *
 * Keeps the values when the size (nrows*ncols) is unchanged; otherwise the contents are
 * undefined and the caller rewrites them. Raises trc_order when needed (new orders are zero when
 * the size is unchanged). Sets nrows, ncols and size.
 *
 * @param[in,out] arr       Array (must own its memory).
 * @param[in]     cap       Required base capacity.
 * @param[in]     nrows     Number of rows.
 * @param[in]     ncols     Number of columns.
 * @param[in]     trc_order Required truncation order.
 */
int oarrss_reserve(oarrss_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Releases the buffers of an array and resets it to oarrss_init().
 *
 * Does nothing to the buffers of a view (flag = 0).
 *
 * @param[in,out] arr Array.
 */
void oarrss_free(oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @name Semi-sparse SoA copy
 * @{
 */

/**
 * @brief Copies an array.
 *
 * @param[in] arr Array to copy.
 *
 * @return Newly allocated copy. Caller must free via oarrss_free().
 */
oarrss_t oarrss_copy(const oarrss_t* arr);

/**
 * @brief Copies an array into an existing one.
 *
 * @param[in]     arr Array to copy.
 * @param[in,out] res Destination; grown as needed.
 */
int oarrss_copy_to(const oarrss_t* arr, oarrss_t* res);

/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Adds bases to the active set of an array, keeping its values.
 *
 * Blocks move to their new positions (zero-extension when the current set is a leading part of
 * the union, remap otherwise); new directions are zero.
 *
 * @param[in]     bases Global bases to add, strictly increasing, length @p k.
 * @param[in]     k     Number of bases to add.
 * @param[in,out] arr   Array (must own its memory).
 */
int oarrss_add_bases(const bases_t* bases, bases_t k, oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Writes the blocks of an array in the layout of a larger active set.
 *
 * Block version of ssoti_kernel_expand(): the target set contains the array's set and @p pos is
 * the position of each of its bases there. Writes the real block and orders 1..trc.
 *
 * @param[in]  arr  Array.
 * @param[in]  pos  Target position of each base of @p arr, length arr->nbases.
 * @param[in]  ku   Number of bases of the target set.
 * @param[in]  trc  Truncation order of the target layout.
 * @param[out] dst  (1 + sshelp_ndir_total(ku, trc)) * arr->size reals. Must not alias arr->p_data.
 */
int oarrss_kernel_expand(const oarrss_t* arr, const bases_t* pos, bases_t ku, ord_t trc,
                         coeff_t* dst);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Block of a direction given as a global (index, order) pair.
 *
 * @param[in] idx   Global direction index within @p order.
 * @param[in] order Direction order; 0 gives the real block.
 * @param[in] arr   Array.
 *
 * @return Pointer to the nrows x ncols column-major block inside arr->p_data, or NULL when a base
 *         of the direction is not active or order > trc_order. Valid until the array is resized.
 */
coeff_t* oarrss_get_block(imdir_t idx, ord_t order, const oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Element (i, j) as a semi-sparse scalar over the array's active set.
 *
 * @param[in] i   Row.
 * @param[in] j   Column.
 * @param[in] arr Array.
 *
 * @return Newly allocated scalar. Caller must free via ssoti_free().
 */
ssotinum_t oarrss_get_item(uint64_t i, uint64_t j, const oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Element (i, j) into an existing scalar.
 *
 * @param[in]     i   Row.
 * @param[in]     j   Column.
 * @param[in]     arr Array.
 * @param[in,out] res Scalar; grown as needed.
 */
int oarrss_get_item_to(uint64_t i, uint64_t j, const oarrss_t* arr, ssotinum_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Sets element (i, j) from a semi-sparse scalar.
 *
 * Adds the scalar's bases to the array's set when needed (oarrss_add_bases()). Orders of the
 * scalar above the array's truncation order are dropped. Raises act_order when needed.
 *
 * @param[in]     num Scalar.
 * @param[in]     i   Row.
 * @param[in]     j   Column.
 * @param[in,out] arr Array.
 */
int oarrss_set_item(const ssotinum_t* num, uint64_t i, uint64_t j, oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Sets element (i, j) to a real value (all its imaginary coefficients to zero).
 *
 * @param[in]     val Real value.
 * @param[in]     i   Row.
 * @param[in]     j   Column.
 * @param[in,out] arr Array.
 */
int oarrss_set_item_r(coeff_t val, uint64_t i, uint64_t j, oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Density diagnostic: nonzero imaginary coefficients divided by imaginary slots.
 *
 * @param[in] arr Array.
 *
 * @return Value in [0, 1]; 0 when there are no slots.
 */
double oarrss_density(const oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Bytes used by the buffers of an array (its capacity), plus the struct.
 *
 * @param[in] arr Array.
 *
 * @return Size in bytes.
 */
size_t oarrss_memory_size(const oarrss_t* arr);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     CONVERSION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Converts a sparse array to a semi-sparse SoA array.
 *
 * The active set is the union of the bases of every element; the truncation order is the
 * largest element truncation order (real elements often have order 0).
 *
 * @param[in] arr Sparse array.
 * @param[in] dhl Direction helper list.
 *
 * @return Newly allocated array. Caller must free via oarrss_free().
 */
oarrss_t oarrss_from_arrso(const arrso_t* arr, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Converts a semi-sparse SoA array to a sparse array (nonzero coefficients only).
 *
 * @param[in] arr SoA array.
 * @param[in] dhl Direction helper list.
 *
 * @return Newly allocated sparse array. Caller must free via arrso_free().
 */
arrso_t oarrss_to_arrso(const oarrss_t* arr, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @name Semi-sparse SoA truncation
 * Array versions of ssoti_truncate_im(), ssoti_truncate_order() and ssoti_get_order_im(), applied
 * to every element.
 * @{
 */

/**
 * @brief Truncates a direction in every element into an existing array.
 *
 * @param[in]     idx   Global direction index within @p order.
 * @param[in]     order Direction order (>= 1).
 * @param[in]     arr   Array.
 * @param[in,out] res   Result; may alias @p arr.
 */
int oarrss_truncate_im_to(imdir_t idx, ord_t order, const oarrss_t* arr, oarrss_t* res);

/**
 * @brief Removes orders @p order and higher in every element into an existing array.
 *
 * @param[in]     order First order removed.
 * @param[in]     arr   Array.
 * @param[in,out] res   Result; may alias @p arr.
 */
int oarrss_truncate_order_to(ord_t order, const oarrss_t* arr, oarrss_t* res);

/**
 * @brief Keeps only one order in every element into an existing array.
 *
 * @param[in]     order Order to keep.
 * @param[in]     arr   Array.
 * @param[in,out] res   Result; may alias @p arr.
 */
int oarrss_get_order_im_to(ord_t order, const oarrss_t* arr, oarrss_t* res);

/**
 * @brief Removes every active base whose blocks are all zero, into an existing array.
 *
 * @param[in]     arr Array.
 * @param[in,out] res Result; may alias @p arr.
 */
int oarrss_compact_to(const oarrss_t* arr, oarrss_t* res);

/** @} */
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     N-D ARRAYS (8)     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Semi-sparse SoA n-D arrays, views and indexing (Phase 8, contracts 7.2-7.5, 11.2-11.7)
 * Mirrors the dense oarr_* n-D API with OTI_META_BASES and oti_meta_fits(). Keys are nd_index_t items
 * on the element axes S; the block axis is never indexed. Views retain both nd_buffer_t and oti_meta_t
 * (OARR_VIEW set, OARR_CANON always clear).
 * @{
 */

/**
 * @brief Zero array of any element shape S over sorted global bases[0..k-1].
 *
 * @param[in]  bases     Active global bases, strictly increasing, length @p k (NULL when k == 0).
 * @param[in]  k         Number of active bases.
 * @param[in]  ndim      Rank of S, 0 .. OTI_ND_MAXDIM - 1.
 * @param[in]  shape     ndim extents >= 0 (NULL when ndim == 0).
 * @param[in]  layout    ND_LAYOUT_F (canonical) or ND_LAYOUT_C: order of axes inside a block.
 * @param[in]  trc_order Truncation order, <= _MAXORDER_OTI.
 * @param[out] res       Result.
 *
 * @return OTI_OK; OTI_ERR_ARGUMENT; OTI_ERR_SIZE (rank or negative extent); OTI_ERR_INDEX (order);
 *         OTI_ERR_MEMORY; OTI_ERR_BUSY (view or shared root with another layout/shape);
 *         OTI_ERR_READONLY.
 */
int oarrss_zeros_nd_to(const bases_t* bases, bases_t k, int32_t ndim, const int64_t* shape,
                       int32_t layout, ord_t trc_order, oarrss_t* res);

/**
 * @brief Real array (no bases) from a real descriptor of any shape and strides (a copy).
 *
 * @param[in]  data      OTI_F64 descriptor (well formed).
 * @param[in]  trc_order Truncation order.
 * @param[in]  layout    ND_LAYOUT_F or ND_LAYOUT_C.
 * @param[out] res       Result of element shape data->shape.
 *
 * @return As oarrss_zeros_nd_to(); OTI_ERR_DTYPE for another dtype.
 */
int oarrss_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrss_t* res);

/**
 * @brief 0-D array holding one scalar (its active bases and truncation order).
 *
 * @param[in]  num Scalar.
 * @param[out] res Result.
 *
 * @return As oarrss_zeros_nd_to().
 */
int oarrss_from_ssoti_to(const ssotinum_t* num, oarrss_t* res);

/**
 * @brief Copies the element at a full index (one integer per axis; negative counts from the end).
 *
 * @param[in]  arr   Array (any view).
 * @param[in]  n     Number of indices, oarrss_ndim(arr).
 * @param[in]  index Indices.
 * @param[out] res   Scalar over the array's layout (bases, truncation and active orders).
 *
 * @return OTI_OK; OTI_ERR_INDEX (out of range, or n != ndim); OTI_ERR_MEMORY; OTI_ERR_ARGUMENT.
 */
int oarrss_get_elem_to(const oarrss_t* arr, int32_t n, const int64_t* index, ssotinum_t* res);

/**
 * @brief Builds a temporary matrix view of a canonical array as an nrows x ncols matrix of the same
 *        element count (no reference taken on buffer or meta; oarrss_free() only resets it).
 *
 * @param[in]  arr   Array (owning or a view), canonical.
 * @param[in]  nrows Rows of the view.
 * @param[in]  ncols Columns of the view; nrows * ncols must equal oarrss_size(arr).
 * @param[out] view  View; overwritten without being released. May be @p arr only if it is a view.
 *
 * @return OTI_OK; OTI_ERR_SIZE (size mismatch or non-canonical); OTI_ERR_ARGUMENT.
 */
int oarrss_view_matrix(const oarrss_t* arr, uint64_t nrows, uint64_t ncols, oarrss_t* view);

/**
 * @brief Grows the layout of a root to contain bases[0..k-1] and at least trc_order in place,
 *        preserving its n-D shape and zero-extending existing elements (contracts 7.2, 11.6 G4).
 *
 * @param[in,out] arr       Root (or an empty array).
 * @param[in]     bases     Sorted, distinct global bases to ensure (NULL when k == 0).
 * @param[in]     k         Number of bases.
 * @param[in]     trc_order Required truncation order.
 *
 * @return OTI_OK (also when nothing grows); OTI_ERR_READONLY; OTI_ERR_BUSY (view or shared root
 *         when layout would change); OTI_ERR_INDEX; OTI_ERR_ARGUMENT; OTI_ERR_MEMORY.
 */
int oarrss_grow_layout(oarrss_t* arr, const bases_t* bases, bases_t k, ord_t trc_order);

/**
 * @brief dst[...] = src, src broadcast to dst's shape (NumPy assignment rule S1, snapshot rule S2).
 *
 * An unshared root grows to hold the union of bases and max truncation order; a view or shared root
 * must already satisfy oti_meta_fits(), else OTI_ERR_BUSY with nothing changed. Directions src lacks
 * are zeroed in dst's region; act_order is only raised.
 *
 * @param[in]     src Value (any view).
 * @param[in,out] dst Destination (root or view).
 *
 * @return OTI_OK; OTI_ERR_SIZE (broadcast failure); OTI_ERR_BUSY; OTI_ERR_READONLY; OTI_ERR_MEMORY;
 *         OTI_ERR_ARGUMENT.
 */
int oarrss_assign_to(const oarrss_t* src, oarrss_t* dst);

/**
 * @brief Basic indexing as a retained view (OARR_VIEW set, OARR_CANON clear).
 *
 * Retains both nd_buffer_t and oti_meta_t. ND_IDX_ARRAY is rejected with OTI_ERR_ARGUMENT.
 *
 * @param[in]  src  Array (root or view).
 * @param[in]  nidx Number of key items, <= 64.
 * @param[in]  idx  Items.
 * @param[out] res  Retained view; what it held is released.
 *
 * @return OTI_OK; OTI_ERR_INDEX; OTI_ERR_ARGUMENT; OTI_ERR_SHAPE.
 */
int oarrss_view_index(const oarrss_t* src, int32_t nidx, const nd_index_t* idx, oarrss_t* res);

/**
 * @brief Permutes the element axes as a retained view (OARR_VIEW set, OARR_CANON clear).
 *
 * @param[in]  src   Array.
 * @param[in]  naxes oarrss_ndim(src), or 0 with @p axes NULL to reverse the axes.
 * @param[in]  axes  Permutation (negative allowed), or NULL.
 * @param[out] res   Retained view.
 *
 * @return OTI_OK; OTI_ERR_ARGUMENT; OTI_ERR_INDEX.
 */
int oarrss_view_transpose(const oarrss_t* src, int32_t naxes, const int32_t* axes, oarrss_t* res);

/**
 * @brief Reshapes the element axes as a retained view when the strides allow it.
 *
 * @param[in]  src    Array.
 * @param[in]  ndim   New rank.
 * @param[in]  shape  New extents (one -1 allowed).
 * @param[in]  layout Index order, ND_LAYOUT_C or ND_LAYOUT_F.
 * @param[out] res    Retained view.
 *
 * @return OTI_OK; OTI_ERR_LAYOUT (no view exists); OTI_ERR_SIZE; OTI_ERR_ARGUMENT.
 */
int oarrss_view_reshape(const oarrss_t* src, int32_t ndim, const int64_t* shape, int32_t layout,
                        oarrss_t* res);

/**
 * @brief Reshapes into a new root (a copy, compact in the index order @p layout).
 *
 * @param[in]  src    Array.
 * @param[in]  ndim   New rank.
 * @param[in]  shape  New extents (one -1 allowed).
 * @param[in]  layout Index order, ND_LAYOUT_C or ND_LAYOUT_F.
 * @param[out] res    Result.
 *
 * @return As oarrss_view_reshape() without OTI_ERR_LAYOUT; OTI_ERR_MEMORY; OTI_ERR_BUSY;
 *         OTI_ERR_READONLY.
 */
int oarrss_reshape_copy_to(const oarrss_t* src, int32_t ndim, const int64_t* shape, int32_t layout,
                           oarrss_t* res);

/**
 * @brief Reshapes a canonical root in place in F index order (no data moves).
 *
 * An identical shape is a no-op (allowed while shared). A shape change checks OTI_ERR_BUSY (shared
 * or exported root) before OTI_ERR_LAYOUT (not compact F order).
 *
 * @param[in,out] arr   Root.
 * @param[in]     ndim  New rank.
 * @param[in]     shape New extents (one -1 allowed); same element count.
 *
 * @return OTI_OK; OTI_ERR_ARGUMENT (not a root); OTI_ERR_SIZE; OTI_ERR_BUSY; OTI_ERR_LAYOUT.
 */
int oarrss_reshape_root(oarrss_t* arr, int32_t ndim, const int64_t* shape);

/**
 * @brief Indexing with any key, advanced items included (int64 index arrays, uint8 masks), as a new
 *        canonical root (copy).
 *
 * @param[in]  src  Array.
 * @param[in]  nidx Number of items, <= 64.
 * @param[in]  idx  Items.
 * @param[out] res  Result.
 *
 * @return OTI_OK; OTI_ERR_INDEX; OTI_ERR_SHAPE; OTI_ERR_DTYPE; OTI_ERR_SIZE; OTI_ERR_MEMORY;
 *         OTI_ERR_ARGUMENT.
 */
int oarrss_index_get_to(const oarrss_t* src, int32_t nidx, const nd_index_t* idx, oarrss_t* res);

/**
 * @brief dst[idx] = src with any key (basic: oarrss_assign_to() into region; advanced: scatter via
 *        nd_index_set(), last-write-wins for duplicates).
 *
 * @param[in,out] dst  Destination.
 * @param[in]     nidx Number of items.
 * @param[in]     idx  Items.
 * @param[in]     src  Value (broadcast to indexed shape).
 *
 * @return As oarrss_assign_to() and oarrss_index_get_to().
 */
int oarrss_index_set(oarrss_t* dst, int32_t nidx, const nd_index_t* idx, const oarrss_t* src);

/**
 * @brief dst[idx] = num (scalar broadcast to the indexed region; single element written in place).
 *
 * @param[in,out] dst  Destination.
 * @param[in]     nidx Number of items.
 * @param[in]     idx  Items.
 * @param[in]     num  Scalar.
 *
 * @return As oarrss_index_set().
 */
int oarrss_index_set_o(oarrss_t* dst, int32_t nidx, const nd_index_t* idx, const ssotinum_t* num);

/**
 * @brief dst[idx] = val (real: every imaginary direction of the region becomes zero; never grows).
 *
 * @param[in,out] dst  Destination.
 * @param[in]     nidx Number of items.
 * @param[in]     idx  Items.
 * @param[in]     val  Value.
 *
 * @return As oarrss_index_set().
 */
int oarrss_index_set_r(oarrss_t* dst, int32_t nidx, const nd_index_t* idx, coeff_t val);

/**
 * @brief Tells whether an array's layout is pinned (view, or root with live views/exports).
 *
 * @param[in] arr Array (NULL gives 0).
 *
 * @return 1 when pinned, else 0.
 */
int oarrss_is_shared(const oarrss_t* arr);

/**
 * @brief Raises the shared act_order of an array to min(act, trc_order) (never lowers it).
 *
 * @param[in,out] arr Array with a meta (no-op otherwise).
 * @param[in]     act Order.
 */
void oarrss_raise_act(oarrss_t* arr, ord_t act);

/** @} */
// -------------------------------------------------------------------------------------------------------

#endif
