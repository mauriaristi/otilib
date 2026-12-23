/**
 * @file soa.h
 * @brief Diagonal dense SoA array (`oarrd_t`) wrappers over the shared `oarrdss_*` kernels with
 *        `meta->kind == OTI_META_DIAG_DENSE` (implicit bases `1..nact`, `bases == NULL`).
 */

#ifndef OTI_DIAGONAL_DENSE_SOA_H
#define OTI_DIAGONAL_DENSE_SOA_H

typedef oarrdss_t    oarrd_t;    ///< Diagonal dense SoA array (shares `oarrdss_t` layout).
typedef oarrdss_lu_t oarrd_lu_t; ///< Diagonal dense SoA LU factorization.

/**
 * @name Memory and creation
 * @{
 */

/** @brief Returns an empty diagonal dense SoA array. */
oarrd_t oarrd_init(void);
/** @brief Allocates an `nrows x ncols` zero array over implicit bases `1..nact`. */
oarrd_t oarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, ord_t trc_order);
/** @brief Allocates an arbitrary n-D zero array over implicit bases `1..nact`. */
int     oarrd_zeros_nd_to(bases_t nact, int32_t ndim, const int64_t* shape, int32_t layout,
                          ord_t trc_order, oarrd_t* res);
/** @brief Wraps a 2-D real array (`nrows x ncols`) as an order-@p trc_order diagonal dense SoA array. */
oarrd_t oarrd_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order);
/** @brief Wraps an n-D real `ndarr_t` as a diagonal dense SoA array. */
int     oarrd_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrd_t* res);
/** @brief Returns an `n x n` real identity matrix as a diagonal dense SoA array. */
oarrd_t oarrd_eye(uint64_t n, ord_t trc_order);
/** @brief Ensures capacity for at least @p cap bases, @p nrows x @p ncols, and @p trc_order. */
int     oarrd_reserve(oarrd_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order);
/** @brief Raises implicit active bases to at least @p nact (zero-filling new slots). */
int     oarrd_add_bases(bases_t nact, oarrd_t* arr);

/** @} */

/**
 * @name Scalar (`dotinum_t`) <-> SoA bridges and elementwise ops
 * @{
 */

/** @brief Converts a `dotinum_t` scalar into a 0-D (1x1) diagonal dense SoA array. */
int       oarrd_from_doti_to(const dotinum_t* num, oarrd_t* res);
/** @brief Returns element `(i, j)` of @p arr as a `dotinum_t` copy. */
dotinum_t oarrd_get_item(uint64_t i, uint64_t j, const oarrd_t* arr);
/** @brief Writes element `(i, j)` of @p arr into @p res. */
int       oarrd_get_item_to(uint64_t i, uint64_t j, const oarrd_t* arr, dotinum_t* res);
/** @brief Reads the n-D element at @p index into @p res. */
int       oarrd_get_elem_to(const oarrd_t* arr, int32_t n, const int64_t* index, dotinum_t* res);
/** @brief Writes @p num into entry `(i, j)` of @p arr, grown as needed (see oarrdss_set_item()). */
int       oarrd_set_item(const dotinum_t* num, uint64_t i, uint64_t j, oarrd_t* arr);
/** @brief Assigns scalar @p num to an indexed view slice of @p dst. */
int       oarrd_index_set_o(oarrd_t* dst, int32_t nidx, const nd_index_t* idx,
                            const dotinum_t* num);

/** @brief Elementwise `res = num + arr1`. */
int oarrd_sum_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
/** @brief Elementwise `res = num - arr1`. */
int oarrd_sub_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
/** @brief Elementwise `res = arr1 - num`. */
int oarrd_sub_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res);
/** @brief Elementwise `res = num * arr1`. */
int oarrd_mul_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
/** @brief Elementwise `res = num / arr1`. */
int oarrd_div_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
/** @brief Elementwise `res = arr1 / num`. */
int oarrd_div_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res);

/** @} */

/**
 * @name Reductions, interpolation, and `rom_eval`
 * @{
 */

/** @brief Determinant with explicit singularity mode (`OARR_DET_ERROR` or `OARR_DET_EXACT`). */
int oarrd_det_ex_to(const oarrd_t* A, int32_t singular, dotinum_t* res);
/** @brief Determinant of square matrix @p A into scalar @p res. */
int oarrd_det_to(const oarrd_t* A, dotinum_t* res);
/** @brief Dot product of @p A and @p B into scalar @p res. */
int oarrd_dot_product_OO_to(const oarrd_t* A, const oarrd_t* B, dotinum_t* res);
/** @brief Piecewise-linear 1-D interpolation at scalar @p x. */
int oarrd_interp1d_o_to(const oarrd_t* xvals, const oarrd_t* yvals, const dotinum_t* x,
                        dotinum_t* res);
/** @brief Evaluates scalar @p num as a TSE at broadcast n-D diagonal dense SoA deltas. */
int doti_rom_eval_oti_to(const dotinum_t* num, const bases_t* bases, bases_t nb,
                         const oarrd_t* const* deltas, ord_t trc_out, oarrd_t* res);

/** @} */

/**
 * @name Conversions to/from diagonal semi-sparse and full OTI arrays
 * Reverse conversions (`oarrd_t -> oarr_t / oarrss_t / arrso_t`) reuse
 * `oarrdss_to_{oarr,oarrss,arrso}_to`.
 * @{
 */

/** @brief Converts a diagonal semi-sparse SoA array into a diagonal dense SoA array. */
int     oarrd_from_oarrdss_to(const oarrdss_t* src, oarrd_t* res);
/** @brief Converts a diagonal dense SoA array into a diagonal semi-sparse SoA array. */
int     oarrd_to_oarrdss_to(const oarrd_t* src, oarrdss_t* res);
/** @brief Projects a full dense SoA array onto its pure diagonal terms. */
int     oarrd_from_oarr_to(const oarr_t* src, oarrd_t* res);
/** @brief Projects a full semi-sparse SoA array onto its pure diagonal terms. */
int     oarrd_from_oarrss_to(const oarrss_t* src, oarrd_t* res);
/** @brief Projects a full sparse array onto its pure diagonal terms. */
int     oarrd_from_arrso_to(const arrso_t* src, oarrd_t* res);
/** @brief Allocating convenience wrapper around oarrd_from_arrso_to(). */
oarrd_t oarrd_from_arrso(const arrso_t* src);
/** @brief Projects a sparse array onto an F-order `oarrd_t` with logical shape kind @p lk and max basis @p nact. */
int     oarrd_from_arrso_pruned(const arrso_t* arr, int32_t lk, bases_t nact, oarrd_t* res);

/** @} */

#endif
