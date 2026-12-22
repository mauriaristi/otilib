/**
 * @file gauss.h
 * @brief Diagonal dense Gauss-point array (`feoarrd_t`) wrappers over `feoarrdss_t` with
 *        `meta->kind == OTI_META_DIAG_DENSE`.
 */

#ifndef OTI_DIAGONAL_DENSE_GAUSS_H
#define OTI_DIAGONAL_DENSE_GAUSS_H

typedef feoarrdss_t feoarrd_t; ///< Diagonal dense OTI matrix at Gauss integration points.

/**
 * @name Gauss-point creation, mutation, and scalar arithmetic
 * @{
 */

/** @brief Initializes @p res as an `nrows x ncols` zero matrix at @p nip Gauss points over `1..nact`. */
int       feoarrd_zeros_to(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip,
                           ord_t trc_order, feoarrd_t* res);
/** @brief Allocating convenience wrapper around feoarrd_zeros_to(). */
feoarrd_t feoarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip,
                        ord_t trc_order);
/** @brief Raises implicit active bases and truncation order of @p fe. */
int       feoarrd_grow(bases_t nact, ord_t trc_order, feoarrd_t* fe);
/** @brief Sets entry `(i, j)` at integration point @p ip to scalar @p num. */
int       feoarrd_set_ijk_o(const dotinum_t* num, uint64_t i, uint64_t j, uint64_t ip,
                            feoarrd_t* fe);
/** @brief Broadcasts scalar @p num across @p nip Gauss points (`1 x 1` matrix). */
int       feoarrd_from_doti_to(const dotinum_t* num, uint64_t nip, feoarrd_t* res);
/** @brief Elementwise `res = num + a`. */
int       feoarrd_sum_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
/** @brief Elementwise `res = num - a`. */
int       feoarrd_sub_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
/** @brief Elementwise `res = a - num`. */
int       feoarrd_sub_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res);
/** @brief Elementwise `res = num * a`. */
int       feoarrd_mul_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
/** @brief Elementwise `res = num / a`. */
int       feoarrd_div_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
/** @brief Elementwise `res = a / num`. */
int       feoarrd_div_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res);

/** @} */

#endif
