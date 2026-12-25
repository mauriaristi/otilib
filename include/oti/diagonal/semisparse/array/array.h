/**
 * @file array.h
 * @brief Diagonal semi-sparse AoS arrays (`arrdss_t`) on `ndarr_t` (row-major `dssotinum_t`
 *        elements; linear algebra delegates to `oarrdss_t`).
 */

#ifndef OTI_DIAGONAL_ARRAY_H
#define OTI_DIAGONAL_ARRAY_H

// Diagonal semi-sparse AoS arrays (arrdss_t) on ndarr_t (PLAN-diagonal.md Phase 3, mirroring
// include/oti/semisparse/array/array.h): every element is a dssotinum_t with its own active set.
// Elements are row-major (element (i, j) at arrdss_data(arr)[j + i*ncols]). Elementwise operations
// run the scalar kernels over the elements in fixed chunks via oti_parallel_for() /
// oti_serial_for(); linear algebra delegates to the SoA layout (oarrdss_t).
// `_to` variants: @p res may alias any input. Zero precomputed tables; zero dhelpl_t (except
// arrdss_to_arrso()).

/// Elements of one element struct in reals: the element stride of the descriptor.
#define ARRDSS_W ((int64_t)(sizeof(dssotinum_t) / sizeof(coeff_t)))

OTI_ND_STATIC_ASSERT(offsetof(dssotinum_t, re) == 0,
                     "dssotinum_t.re must be the first field (arrdss_t)");
OTI_ND_STATIC_ASSERT(sizeof(dssotinum_t) % sizeof(coeff_t) == 0,
                     "sizeof(dssotinum_t) must be a multiple of 8 (arrdss_t element stride)");

/**
 * @brief Diagonal semi-sparse OTI array, array of structures, on ndarr_t.
 *
 * @p elems is an OTI_F64 descriptor over the `re` fields of the element structs, compact row-major
 * (strides in units of ARRDSS_W; 2-D: (ncols * ARRDSS_W, ARRDSS_W)). Ownership is held via @p elems's
 * nd_buffer_t whose release callback dssoti_free()s every element and frees the store.
 */
typedef struct {
    ndarr_t elems; ///< OTI_F64 of element shape S over `re` fields, row-major (stride ARRDSS_W).
} arrdss_t;        ///< Diagonal semi-sparse AoS OTI array type.

// -------------------------------------------------------------------------------------------------------


/**
 * @name Diagonal semi-sparse AoS accessors
 * @{
 */

static inline dssotinum_t* arrdss_data(const arrdss_t* a){
    return (dssotinum_t*)a->elems.data;
}

static inline ndarr_t* arrdss_elems(arrdss_t* a){
    return &a->elems;
}

static inline int32_t arrdss_ndim(const arrdss_t* a){
    return a->elems.ndim;
}

static inline int64_t arrdss_shape(const arrdss_t* a, int32_t d){
    return a->elems.shape[d];
}

static inline uint64_t arrdss_nrows(const arrdss_t* a){
    return (a->elems.ndim >= 1) ? (uint64_t)a->elems.shape[0] : 1;
}

static inline uint64_t arrdss_ncols(const arrdss_t* a){
    uint64_t n = 1;
    int32_t d;
    for (d = 1; d < a->elems.ndim; d++){
        n *= (uint64_t)a->elems.shape[d];
    }
    return n;
}

static inline uint64_t arrdss_size(const arrdss_t* a){
    return arrdss_nrows(a) * arrdss_ncols(a);
}

/** @} */
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Initializes an array in place to an empty 0 x 0 array.
 */
void arrdss_init_empty(arrdss_t* arr);

/**
 * @brief Empty 0 x 0 array. arrdss_free() on it is a no-op.
 */
arrdss_t arrdss_init(void);

/**
 * @brief Creates an array of real zeros (no active bases).
 */
arrdss_t arrdss_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order);

/**
 * @brief Makes an array an nrows x ncols array of real zeros (no active bases).
 */
int arrdss_zeros_to(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdss_t* res);

/**
 * @brief Gives an array another element shape of the same size (a relabel: nothing moves).
 */
int arrdss_reshape(int32_t ndim, const int64_t* shape, arrdss_t* arr);

/**
 * @brief Makes an array of any element shape of real zeros (no active bases).
 */
int arrdss_zeros_nd_to(int32_t ndim, const int64_t* shape, ord_t trc_order, arrdss_t* res);

/**
 * @brief Gives an array a new 2-D shape, keeping the first min(size, new size) elements.
 */
int arrdss_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdss_t* arr);

/**
 * @brief Releases every element and the array, and resets it to arrdss_init().
 */
void arrdss_free(arrdss_t* arr);


/**
 * @name Diagonal semi-sparse AoS copy
 * @{
 */

int arrdss_copy_to(const arrdss_t* arr1, arrdss_t* res);
arrdss_t arrdss_copy(const arrdss_t* arr1);

/** @} */


/**
 * @brief Element (i, j), by pointer (NULL when out of range).
 */
const dssotinum_t* arrdss_get_item_ptr(uint64_t i, uint64_t j, const arrdss_t* arr1);

/**
 * @brief Sets element (i, j) to a copy of a scalar (OTI_ERR_READONLY / OTI_ERR_INDEX).
 */
int arrdss_set_item(const dssotinum_t* num, uint64_t i, uint64_t j, arrdss_t* arr1);

/**
 * @brief Sets element (i, j) to a real value (OTI_ERR_READONLY / OTI_ERR_INDEX).
 */
int arrdss_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrdss_t* arr1);


/**
 * @name Layout and sparse conversions
 * @{
 */
arrdss_t arrdss_from_arrso(const arrso_t* arr1);
arrso_t  arrdss_to_arrso(const arrdss_t* arr1, dhelpl_t dhl);

int arrdss_to_oarrdss(const arrdss_t* arr1, oarrdss_t* res);
int arrdss_from_oarrdss(const oarrdss_t* arr1, arrdss_t* res);
/** @} */

/**
 * @name Elementwise arithmetic and elementary functions
 * @{
 */
int arrdss_sum_OO_to(const arrdss_t* arr1, const arrdss_t* arr2, arrdss_t* res);
int arrdss_sum_oO_to(const dssotinum_t* num, const arrdss_t* arr1, arrdss_t* res);
int arrdss_sum_rO_to(coeff_t val, const arrdss_t* arr1, arrdss_t* res);
int arrdss_sub_OO_to(const arrdss_t* arr1, const arrdss_t* arr2, arrdss_t* res);
int arrdss_sub_oO_to(const dssotinum_t* num, const arrdss_t* arr1, arrdss_t* res);
int arrdss_sub_rO_to(coeff_t val, const arrdss_t* arr1, arrdss_t* res);
int arrdss_sub_Oo_to(const arrdss_t* arr1, const dssotinum_t* num, arrdss_t* res);
int arrdss_sub_Or_to(const arrdss_t* arr1, coeff_t val, arrdss_t* res);
int arrdss_mul_OO_to(const arrdss_t* arr1, const arrdss_t* arr2, arrdss_t* res);
int arrdss_mul_oO_to(const dssotinum_t* num, const arrdss_t* arr1, arrdss_t* res);
int arrdss_mul_rO_to(coeff_t val, const arrdss_t* arr1, arrdss_t* res);
int arrdss_div_OO_to(const arrdss_t* arr1, const arrdss_t* arr2, arrdss_t* res);
int arrdss_div_oO_to(const dssotinum_t* num, const arrdss_t* arr1, arrdss_t* res);
int arrdss_div_rO_to(coeff_t val, const arrdss_t* arr1, arrdss_t* res);
int arrdss_div_Oo_to(const arrdss_t* arr1, const dssotinum_t* num, arrdss_t* res);
int arrdss_div_Or_to(const arrdss_t* arr1, coeff_t val, arrdss_t* res);

int arrdss_neg_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_abs_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_exp_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_log_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_log10_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_sqrt_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_cbrt_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_sin_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_cos_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_tan_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_asin_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_acos_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_atan_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_sinh_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_cosh_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_tanh_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_asinh_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_acosh_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_atanh_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_erf_to(const arrdss_t* arr1, arrdss_t* res);
int arrdss_pow_to(const arrdss_t* arr1, coeff_t ex, arrdss_t* res);
int arrdss_logb_to(const arrdss_t* arr1, coeff_t base, arrdss_t* res);
/** @} */

/**
 * @name Truncation, compaction, and linear algebra
 * @{
 */
int arrdss_truncate_base_to(bases_t base, ord_t order, const arrdss_t* arr1, arrdss_t* res);
int arrdss_truncate_im_to(imdir_t idx, ord_t order, const arrdss_t* arr1, arrdss_t* res);
int arrdss_truncate_order_to(ord_t order, const arrdss_t* arr1, arrdss_t* res);
int arrdss_get_order_im_to(ord_t order, const arrdss_t* arr1, arrdss_t* res);
int arrdss_compact_to(const arrdss_t* arr1, arrdss_t* res);

int arrdss_matmul_OO_to(const arrdss_t* arr1, const arrdss_t* arr2, arrdss_t* res);
int arrdss_transpose_to(const arrdss_t* arr1, arrdss_t* res);

int arrdss_solve_to(const arrdss_t* K, const arrdss_t* b, arrdss_t* x);
int arrdss_inv_to(const arrdss_t* A, arrdss_t* res);
int arrdss_det_to(const arrdss_t* A, dssotinum_t* res);
/** @} */

#endif
