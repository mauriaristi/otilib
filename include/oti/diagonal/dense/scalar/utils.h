/**
 * @file utils.h
 * @brief Diagonal dense scalar utilities: order/derivative extraction, truncated multiplication,
 *        and reduced-order-model (`rom_eval`) Taylor evaluation.
 */

#ifndef OTI_DIAGONAL_DENSE_SCALAR_UTILS_H
#define OTI_DIAGONAL_DENSE_SCALAR_UTILS_H

/**
 * @name Order extraction and truncated products
 * @{
 */

/** @brief Extracts order-@p p Taylor coefficients into @p out (length `num->nact`, or 1 for `p==0`). */
int doti_get_order_im(const dotinum_t* num, ord_t p, coeff_t* out);

/** @brief Extracts order-@p p partial derivatives (scaled by `p!`) into @p out. */
int doti_get_order_deriv(const dotinum_t* num, ord_t p, coeff_t* out);

/** @brief Extracts order-@p p Taylor coefficients as a diagonal dense scalar. */
int doti_extract_im_to(const dotinum_t* num, ord_t p, dotinum_t* res);

/** @brief Extracts order-@p p partial derivatives (scaled by `p!`) as a diagonal dense scalar. */
int doti_extract_deriv_to(const dotinum_t* num, ord_t p, dotinum_t* res);

/** @brief Copies @p num zeroing all orders strictly above @p max_ord (keeps `trc_order`). */
int doti_truncate_im_to(const dotinum_t* num, ord_t max_ord, dotinum_t* res);

/** @brief Truncated diagonal multiplication keeping only orders up to @p trc_out. */
int doti_trunc_mul_oo_to(const dotinum_t* a, const dotinum_t* b, ord_t trc_out, dotinum_t* res);

/** @} */

/**
 * @name Reduced-order-model (Taylor) evaluation
 * @{
 */

/**
 * @brief Evaluates diagonal dense scalar @p f at one real delta vector (Horner per basis).
 * @param[in]  f      Diagonal dense scalar.
 * @param[in]  bases  1-based global basis labels corresponding to @p deltas (length @p kb).
 * @param[in]  deltas Real perturbations, length @p kb.
 * @param[in]  kb     Number of bases / deltas.
 * @param[out] out    Evaluated real scalar.
 * @return `OTI_OK` or a negative `OTI_ERR_*` code.
 */
int doti_rom_eval_real(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                       bases_t kb, coeff_t* out);

/**
 * @brief Evaluates diagonal dense scalar @p f at @p npts real delta vectors (row-major `npts x kb`).
 * @param[in]  f      Diagonal dense scalar.
 * @param[in]  bases  1-based global basis labels (length @p kb).
 * @param[in]  deltas Real perturbations, row-major `npts x kb`.
 * @param[in]  kb     Number of bases.
 * @param[in]  npts   Number of evaluation points.
 * @param[out] out    Evaluated real outputs, length @p npts.
 * @return `OTI_OK` or a negative `OTI_ERR_*` code.
 */
int doti_rom_eval_real_batch(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                             bases_t kb, uint64_t npts, coeff_t* out);

/**
 * @brief Evaluates diagonal dense scalar @p f at diagonal-dense-OTI delta scalars.
 * @param[in]     f      Diagonal dense scalar.
 * @param[in]     bases  1-based global basis labels (length @p kb).
 * @param[in]     deltas Diagonal dense delta scalars (length @p kb).
 * @param[in]     kb     Number of bases / deltas.
 * @param[in,out] res    Evaluated diagonal dense scalar.
 * @return `OTI_OK` or a negative `OTI_ERR_*` code.
 */
int doti_rom_eval_doti_to(const dotinum_t* f, const bases_t* bases, const dotinum_t* deltas,
                          bases_t kb, dotinum_t* res);

/** @} */

#endif
