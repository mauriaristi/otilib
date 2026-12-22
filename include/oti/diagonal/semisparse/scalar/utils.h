/**
 * @file utils.h
 * @brief Diagonal semi-sparse scalar utilities: order/derivative extraction, truncated products,
 *        and reduced-order-model (`rom_eval`) Taylor evaluation.
 */

#ifndef OTI_DIAGONAL_SCALAR_UTILS_H
#define OTI_DIAGONAL_SCALAR_UTILS_H

// Diagonal semi-sparse scalar utilities: order/derivative extraction, truncated products, rom_eval.

/**
 * @brief Extracts order-@p p imaginary coefficients into @p out (length num->nbases, or 1 for p==0).
 */
int dssoti_get_order_im(const dssotinum_t* num, ord_t p, coeff_t* out);

/**
 * @brief Extracts order-@p p partial derivatives (multiplies order p by p!) into @p out.
 */
int dssoti_get_order_deriv(const dssotinum_t* num, ord_t p, coeff_t* out);

/**
 * @brief Extracts order-@p p imaginary coefficients as an order-0-in-other-orders diagonal scalar.
 */
int dssoti_extract_im_to(const dssotinum_t* num, ord_t p, dssotinum_t* res);

/**
 * @brief Extracts order-@p p derivatives as a diagonal scalar (scaled by p!).
 */
int dssoti_extract_deriv_to(const dssotinum_t* num, ord_t p, dssotinum_t* res);

/**
 * @brief Copies @p num zeroing all orders above @p max_ord (keeps trc_order).
 */
int dssoti_truncate_im_to(const dssotinum_t* num, ord_t max_ord, dssotinum_t* res);

/**
 * @brief Truncated diagonal multiplication: keeps only orders up to @p trc_out.
 */
int dssoti_trunc_mul_oo_to(const dssotinum_t* a, const dssotinum_t* b, ord_t trc_out,
                           dssotinum_t* res);

/**
 * @brief Evaluates diagonal scalar @p f as a TSE at real deltas (univariate Horner per basis).
 *
 * @param[in]  f       Diagonal scalar.
 * @param[in]  bases   Sorted global basis labels corresponding to @p deltas (length @p kb).
 * @param[in]  deltas  Real perturbation values, length @p kb.
 * @param[in]  kb      Number of bases in @p bases / @p deltas.
 * @param[out] out     Evaluated real scalar.
 */
int dssoti_rom_eval_real(const dssotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                         bases_t kb, coeff_t* out);

/**
 * @brief Evaluates diagonal scalar @p f at @p npts real delta vectors (row-major npts x kb).
 */
int dssoti_rom_eval_real_batch(const dssotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                               bases_t kb, uint64_t npts, coeff_t* out);

/**
 * @brief Evaluates diagonal scalar @p f at diagonal-OTI delta scalars @p deltas (length @p kb).
 */
int dssoti_rom_eval_dssoti_to(const dssotinum_t* f, const bases_t* bases,
                              const dssotinum_t* deltas, bases_t kb, dssotinum_t* res);

#endif
