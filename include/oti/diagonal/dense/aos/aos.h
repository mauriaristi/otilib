/**
 * @file aos.h
 * @brief Diagonal dense Array-of-Structures (`arrdo_t`): n-D `ndarr_t` container of `dotinum_t`
 *        elements (row-major). Linear algebra delegates to the SoA layout (`oarrd_t`).
 */

#ifndef OTI_DIAGONAL_DENSE_AOS_H
#define OTI_DIAGONAL_DENSE_AOS_H

/** @brief Diagonal dense AoS OTI array backed by an `ndarr_t` of `dotinum_t` elements. */
typedef struct {
    ndarr_t elems; ///< Descriptor over element `re` fields, row-major.
} arrdo_t;

/**
 * @name Accessors and shape queries
 * @{
 */
dotinum_t* arrdo_data(const arrdo_t* a);
ndarr_t*   arrdo_elems(arrdo_t* a);
int32_t    arrdo_ndim(const arrdo_t* a);
int64_t    arrdo_shape(const arrdo_t* a, int32_t d);
uint64_t   arrdo_nrows(const arrdo_t* a);
uint64_t   arrdo_ncols(const arrdo_t* a);
uint64_t   arrdo_size(const arrdo_t* a);
/** @} */

/**
 * @name Memory, copy, and element access
 * @{
 */
void    arrdo_init_empty(arrdo_t* arr);
arrdo_t arrdo_init(void);
arrdo_t arrdo_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order);
int     arrdo_zeros_to(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdo_t* res);
int     arrdo_reshape(int32_t ndim, const int64_t* shape, arrdo_t* arr);
int     arrdo_zeros_nd_to(int32_t ndim, const int64_t* shape, ord_t trc_order, arrdo_t* res);
int     arrdo_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdo_t* arr);
void    arrdo_free(arrdo_t* arr);
int     arrdo_copy_to(const arrdo_t* arr1, arrdo_t* res);
arrdo_t arrdo_copy(const arrdo_t* arr1);

const dotinum_t* arrdo_get_item_ptr(uint64_t i, uint64_t j, const arrdo_t* arr1);
int              arrdo_set_item(const dotinum_t* num, uint64_t i, uint64_t j, arrdo_t* arr1);
int              arrdo_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrdo_t* arr1);
/** @} */

/**
 * @name Layout and sparse conversions
 * @{
 */
arrdo_t arrdo_from_arrso(const arrso_t* arr1);
arrso_t arrdo_to_arrso(const arrdo_t* arr1, dhelpl_t dhl);
int     arrdo_to_oarrd(const arrdo_t* arr1, oarrd_t* res);
int     arrdo_from_oarrd(const oarrd_t* arr1, arrdo_t* res);
/** @} */

/**
 * @name Elementwise arithmetic
 * @{
 */
int arrdo_sum_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res);
int arrdo_sum_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res);
int arrdo_sum_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res);
int arrdo_sub_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res);
int arrdo_sub_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res);
int arrdo_sub_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res);
int arrdo_sub_Oo_to(const arrdo_t* arr1, const dotinum_t* num, arrdo_t* res);
int arrdo_sub_Or_to(const arrdo_t* arr1, coeff_t val, arrdo_t* res);
int arrdo_mul_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res);
int arrdo_mul_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res);
int arrdo_mul_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res);
int arrdo_div_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res);
int arrdo_div_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res);
int arrdo_div_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res);
int arrdo_div_Oo_to(const arrdo_t* arr1, const dotinum_t* num, arrdo_t* res);
int arrdo_div_Or_to(const arrdo_t* arr1, coeff_t val, arrdo_t* res);
int arrdo_neg_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_abs_to(const arrdo_t* arr1, arrdo_t* res);
/** @} */

/**
 * @name Elementwise elementary functions
 * @{
 */
int arrdo_exp_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_log_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_log10_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_sqrt_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_cbrt_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_sin_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_cos_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_tan_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_asin_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_acos_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_atan_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_sinh_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_cosh_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_tanh_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_asinh_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_acosh_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_atanh_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_erf_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_pow_to(const arrdo_t* arr1, coeff_t ex, arrdo_t* res);
int arrdo_logb_to(const arrdo_t* arr1, coeff_t base, arrdo_t* res);
/** @} */

/**
 * @name Truncation, compaction, and linear algebra
 * @{
 */
int arrdo_truncate_base_to(bases_t base, ord_t order, const arrdo_t* arr1, arrdo_t* res);
int arrdo_truncate_im_to(imdir_t idx, ord_t order, const arrdo_t* arr1, arrdo_t* res);
int arrdo_truncate_order_to(ord_t order, const arrdo_t* arr1, arrdo_t* res);
int arrdo_get_order_im_to(ord_t order, const arrdo_t* arr1, arrdo_t* res);
int arrdo_compact_to(const arrdo_t* arr1, arrdo_t* res);

int arrdo_matmul_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res);
int arrdo_transpose_to(const arrdo_t* arr1, arrdo_t* res);
int arrdo_solve_to(const arrdo_t* K, const arrdo_t* b, arrdo_t* x);
int arrdo_inv_to(const arrdo_t* A, arrdo_t* res);
int arrdo_det_to(const arrdo_t* A, dotinum_t* res);
/** @} */

#endif
