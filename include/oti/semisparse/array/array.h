#ifndef OTI_SEMISPARSE_ARRAY_H
#define OTI_SEMISPARSE_ARRAY_H

// Semi-sparse AoS arrays (arrss_t) on ndarr_t (Phase 8, mirroring include/oti/dense/aos/aos.h):
// every element is an ssotinum_t with its own active set, like arrso_t. Elements are row-major
// (element (i, j) at arrss_data(arr)[j + i*ncols]). Elementwise operations run the scalar kernels
// over the elements in fixed chunks via oti_parallel_for() / oti_serial_for(); linear algebra goes
// through the SoA layout. `_to` variants: @p res may alias any input.

/// Elements of one element struct in reals: the element stride of the descriptor.
#define ARRSS_W ((int64_t)(sizeof(ssotinum_t) / sizeof(coeff_t)))

OTI_ND_STATIC_ASSERT(offsetof(ssotinum_t, re) == 0,
                     "ssotinum_t.re must be the first field (arrss_t)");
OTI_ND_STATIC_ASSERT(sizeof(ssotinum_t) % sizeof(coeff_t) == 0,
                     "sizeof(ssotinum_t) must be a multiple of 8 (arrss_t element stride)");

/**
 * @brief Semi-sparse OTI array, array of structures, on ndarr_t.
 *
 * @p elems is an OTI_F64 descriptor over the `re` fields of the element structs, compact row-major
 * (strides in units of ARRSS_W; 2-D: (ncols * ARRSS_W, ARRSS_W)). Ownership is held via @p elems's
 * nd_buffer_t whose release callback ssoti_free()s every element and frees the store.
 */
typedef struct {
    ndarr_t elems; ///< OTI_F64 of element shape S over `re` fields, row-major (stride ARRSS_W).
} arrss_t;         ///< Semi-sparse AoS OTI array type.

// -------------------------------------------------------------------------------------------------------


/**
 * @name Semi-sparse AoS accessors
 * @{
 */

static inline ssotinum_t* arrss_data(const arrss_t* a){
    return (ssotinum_t*)a->elems.data;
}

static inline ndarr_t* arrss_elems(arrss_t* a){
    return &a->elems;
}

static inline int32_t arrss_ndim(const arrss_t* a){
    return a->elems.ndim;
}

static inline int64_t arrss_shape(const arrss_t* a, int32_t d){
    return a->elems.shape[d];
}

static inline uint64_t arrss_nrows(const arrss_t* a){
    return (a->elems.ndim >= 1) ? (uint64_t)a->elems.shape[0] : 1;
}

static inline uint64_t arrss_ncols(const arrss_t* a){
    uint64_t n = 1;
    int32_t d;
    for (d = 1; d < a->elems.ndim; d++){
        n *= (uint64_t)a->elems.shape[d];
    }
    return n;
}

static inline uint64_t arrss_size(const arrss_t* a){
    return arrss_nrows(a) * arrss_ncols(a);
}

/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Initializes an array in place to an empty 0 x 0 array.
 *
 * @param[out] arr Array to initialize.
 */
void arrss_init_empty(arrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Empty 0 x 0 array.
 *
 * @return Array with no elements. arrss_free() on it is a no-op.
 */
arrss_t arrss_init(void);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Creates an array of real zeros (no active bases).
 *
 * @param[in] nrows     Number of rows.
 * @param[in] ncols     Number of columns.
 * @param[in] trc_order Truncation order of every element.
 *
 * @return Newly allocated array. Caller must free via arrss_free().
 */
arrss_t arrss_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Makes an array an nrows x ncols array of real zeros (no active bases).
 *
 * @param[in]     nrows     Rows.
 * @param[in]     ncols     Columns.
 * @param[in]     trc_order Truncation order.
 * @param[in,out] res       Array.
 *
 * @return OTI_OK, OTI_ERR_READONLY, OTI_ERR_BUSY, OTI_ERR_INDEX or OTI_ERR_MEMORY.
 */
int arrss_zeros_to(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrss_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Gives an array another element shape of the same size (a relabel: nothing moves).
 *
 * @param[in]     ndim  New rank, 0 .. OTI_ND_MAXDIM - 1.
 * @param[in]     shape New extents.
 * @param[in,out] arr   Array.
 *
 * @return OTI_OK, OTI_ERR_SIZE or OTI_ERR_BUSY (shared/exported store).
 */
int arrss_reshape(int32_t ndim, const int64_t* shape, arrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Makes an array of any element shape of real zeros (no active bases).
 *
 * @param[in]     ndim      Rank, 0 .. OTI_ND_MAXDIM - 1.
 * @param[in]     shape     Extents (NULL when ndim == 0).
 * @param[in]     trc_order Truncation order of every element.
 * @param[in,out] res       Array.
 *
 * @return As arrss_zeros_to(); OTI_ERR_SIZE for a bad rank or extent.
 */
int arrss_zeros_nd_to(int32_t ndim, const int64_t* shape, ord_t trc_order, arrss_t* res);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Gives an array a new 2-D shape, keeping the first min(size, new size) elements.
 *
 * Elements are stored row-major: element (i, j) is arrss_data(arr)[j + i*ncols]. A shape change is
 * refused with OTI_ERR_BUSY while the element store is shared or exported.
 *
 * @param[in]     nrows     Number of rows.
 * @param[in]     ncols     Number of columns.
 * @param[in]     trc_order Truncation order of added elements (real zeros).
 * @param[in,out] arr       Array.
 *
 * @return OTI_OK, OTI_ERR_READONLY, OTI_ERR_BUSY, OTI_ERR_INDEX or OTI_ERR_MEMORY.
 */
int arrss_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Releases every element and the array, and resets it to arrss_init().
 *
 * @param[in,out] arr Array.
 */
void arrss_free(arrss_t* arr);
// -------------------------------------------------------------------------------------------------------


/**
 * @name Semi-sparse AoS copy
 * @{
 */

int arrss_copy_to(const arrss_t* arr1, arrss_t* res);
arrss_t arrss_copy(const arrss_t* arr1);

/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Element (i, j), by pointer (NULL when out of range).
 */
const ssotinum_t* arrss_get_item_ptr(uint64_t i, uint64_t j, const arrss_t* arr1);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Sets element (i, j) to a copy of a scalar (OTI_ERR_READONLY / OTI_ERR_INDEX).
 */
int arrss_set_item(const ssotinum_t* num, uint64_t i, uint64_t j, arrss_t* arr1);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Sets element (i, j) to a real value (OTI_ERR_READONLY / OTI_ERR_INDEX).
 */
int arrss_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrss_t* arr1);
// -------------------------------------------------------------------------------------------------------


arrss_t arrss_from_arrso(const arrso_t* arr1, dhelpl_t dhl);
arrso_t arrss_to_arrso(const arrss_t* arr1, dhelpl_t dhl);

int arrss_to_oarrss(const arrss_t* arr1, oarrss_t* res);
int arrss_from_oarrss(const oarrss_t* arr1, arrss_t* res);

int arrss_sum_OO_to(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl);
int arrss_sum_oO_to(const ssotinum_t* num, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_sum_rO_to(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_sub_OO_to(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl);
int arrss_sub_oO_to(const ssotinum_t* num, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_sub_rO_to(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_sub_Oo_to(const arrss_t* arr1, const ssotinum_t* num, arrss_t* res, dhelpl_t dhl);
int arrss_sub_Or_to(const arrss_t* arr1, coeff_t val, arrss_t* res, dhelpl_t dhl);
int arrss_mul_OO_to(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl);
int arrss_mul_oO_to(const ssotinum_t* num, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_mul_rO_to(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_div_OO_to(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl);
int arrss_div_oO_to(const ssotinum_t* num, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_div_rO_to(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_div_Oo_to(const arrss_t* arr1, const ssotinum_t* num, arrss_t* res, dhelpl_t dhl);
int arrss_div_Or_to(const arrss_t* arr1, coeff_t val, arrss_t* res, dhelpl_t dhl);

int arrss_neg_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_exp_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_log_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_log10_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_sqrt_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_cbrt_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_sin_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_cos_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_tan_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_asin_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_acos_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_atan_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_sinh_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_cosh_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_tanh_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_asinh_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_acosh_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_atanh_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_erf_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_pow_to(const arrss_t* arr1, coeff_t ex, arrss_t* res, dhelpl_t dhl);

int arrss_truncate_im_to(imdir_t idx, ord_t order, const arrss_t* arr1, arrss_t* res,
                         dhelpl_t dhl);
int arrss_truncate_order_to(ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_get_order_im_to(ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);
int arrss_compact_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl);

int arrss_matmul_OO_to(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl);
int arrss_transpose_to(const arrss_t* arr1, arrss_t* res);

int arrss_solve_to(const arrss_t* K, const arrss_t* b, arrss_t* x, dhelpl_t dhl);
int arrss_inv_to(const arrss_t* A, arrss_t* res, dhelpl_t dhl);
int arrss_det_to(const arrss_t* A, ssotinum_t* res, dhelpl_t dhl);

#endif
