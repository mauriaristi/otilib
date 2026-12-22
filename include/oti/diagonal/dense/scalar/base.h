/**
 * @file base.h
 * @brief Diagonal dense scalar (`dotinum_t`): memory, element access, truncation, compaction,
 *        and full/diagonal conversions.
 *
 * Every `_to` entry point returns an `oti_status` code (zero `exit()` calls). Allocating
 * convenience wrappers return `doti_init()` with `re = NaN` on failure.
 */

#ifndef OTI_DIAGONAL_DENSE_SCALAR_BASE_H
#define OTI_DIAGONAL_DENSE_SCALAR_BASE_H

/**
 * @name Diagonal dense scalar memory management
 * @{
 */

/** @brief Returns a real zero `dotinum_t` with `nact = 0`, `trc_order = 0`, and `p_im = NULL`. */
dotinum_t doti_init(void);
/** @brief Initializes @p res to zero over implicit bases `1..nact` at truncation order @p trc_order. */
int       doti_create_empty_to(bases_t nact, ord_t trc_order, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_create_empty_to(). */
dotinum_t doti_create_empty(bases_t nact, ord_t trc_order);
/** @brief Returns a real scalar with value @p re, `nact = 0`, and truncation order @p trc_order. */
dotinum_t doti_create_r(coeff_t re, ord_t trc_order);

/** @brief Creates pure imaginary unit @f$ e_{\mathrm{base}}^{\mathrm{order}} @f$ over `1..base`. */
int       doti_e_base_to(bases_t base, ord_t order, ord_t trc_order, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_e_base_to(). */
dotinum_t doti_e_base(bases_t base, ord_t order, ord_t trc_order);
/** @brief Creates imaginary unit at global colex `(idx, order)`; rejects mixed terms (`OTI_ERR_INDEX`). */
int       doti_e_to(imdir_t idx, ord_t order, ord_t trc_order, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_e_to(). */
dotinum_t doti_e(imdir_t idx, ord_t order, ord_t trc_order);

/** @brief Ensures @p num has capacity for at least @p cap bases and order @p trc_order. */
int       doti_reserve(dotinum_t* num, bases_t cap, ord_t trc_order);
/** @brief Frees owned buffers of @p num and resets it to doti_init(). */
void      doti_free(dotinum_t* num);
/** @brief Copies @p num into @p res (aliasing safe). */
int       doti_copy_to(const dotinum_t* num, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_copy_to(). */
dotinum_t doti_copy(const dotinum_t* num);

/** @brief Raises @p num's implicit basis count to at least @p nact (zero-filling new slots). */
int       doti_add_bases(bases_t nact, dotinum_t* num);
/** @brief Sets the real coefficient of @p num to @p val without changing imaginary terms. */
void      doti_set_r(coeff_t val, dotinum_t* num);

/** @} */

/**
 * @name Diagonal dense scalar coefficient and derivative access
 * @{
 */

/** @brief Returns the Taylor coefficient of pure direction `(base, order)` (`0.0` if absent). */
coeff_t doti_get_item_base(bases_t base, ord_t order, const dotinum_t* num);
/** @brief Sets the Taylor coefficient of pure direction `(base, order)` (grows `nact` if needed). */
int     doti_set_item_base(coeff_t val, bases_t base, ord_t order, dotinum_t* num);
/** @brief Returns the raw partial derivative (`order!` times Taylor coeff) of `(base, order)`. */
coeff_t doti_get_deriv_base(bases_t base, ord_t order, const dotinum_t* num);

/** @brief Returns the Taylor coefficient of global direction `(idx, order)` (`0.0` if mixed/absent). */
coeff_t doti_get_item(imdir_t idx, ord_t order, const dotinum_t* num);
/** @brief Sets the Taylor coefficient of pure global `(idx, order)`; rejects mixed terms. */
int     doti_set_item(coeff_t val, imdir_t idx, ord_t order, dotinum_t* num);
/** @brief Returns the raw partial derivative of global direction `(idx, order)` (`0.0` if mixed). */
coeff_t doti_get_deriv(imdir_t idx, ord_t order, const dotinum_t* num);

/** @} */

/**
 * @name Truncation, compaction, and comparison
 * @{
 */

/** @brief Zeroes all orders strictly above @p new_trc and updates truncation/active order. */
int doti_truncate_order(ord_t new_trc, dotinum_t* num);
/** @brief Trims trailing all-zero implicit bases and tightens `act_order`. */
int doti_compact(dotinum_t* num);
/** @brief Returns `1` if all coefficients of @p a and @p b agree within @p tol. */
int doti_is_equal(const dotinum_t* a, const dotinum_t* b, coeff_t tol);

/** @} */

/**
 * @name Conversions to and from diagonal semi-sparse and full OTI scalars
 * @{
 */

/** @brief Converts a diagonal semi-sparse scalar into a diagonal dense scalar (`1..max_base`). */
int         doti_from_dssoti_to(const dssotinum_t* src, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_from_dssoti_to(). */
dotinum_t   doti_from_dssoti(const dssotinum_t* src);
/** @brief Converts a diagonal dense scalar into a diagonal semi-sparse scalar. */
int         doti_to_dssoti_to(const dotinum_t* src, dssotinum_t* res);
/** @brief Allocating convenience wrapper around doti_to_dssoti_to(). */
dssotinum_t doti_to_dssoti(const dotinum_t* src);

/** @brief Projects a full dense scalar onto its pure diagonal terms (drops cross-terms). */
int         doti_from_oti_to(const otinum_t* src, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_from_oti_to(). */
dotinum_t   doti_from_oti(const otinum_t* src);
/** @brief Losslessly embeds a diagonal dense scalar into a full dense scalar (zero cross-terms). */
int         doti_to_oti_to(const dotinum_t* src, otinum_t* res);
/** @brief Allocating convenience wrapper around doti_to_oti_to(). */
otinum_t    doti_to_oti(const dotinum_t* src);

/** @brief Projects a full semi-sparse scalar onto its pure diagonal terms (drops cross-terms). */
int         doti_from_ssoti_to(const ssotinum_t* src, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_from_ssoti_to(). */
dotinum_t   doti_from_ssoti(const ssotinum_t* src);
/** @brief Losslessly embeds a diagonal dense scalar into a full semi-sparse scalar. */
int         doti_to_ssoti_to(const dotinum_t* src, ssotinum_t* res);
/** @brief Allocating convenience wrapper around doti_to_ssoti_to(). */
ssotinum_t  doti_to_ssoti(const dotinum_t* src);

/** @brief Projects a full sparse scalar onto its pure diagonal terms (drops cross-terms). */
int         doti_from_soti_to(const sotinum_t* src, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_from_soti_to(). */
dotinum_t   doti_from_soti(const sotinum_t* src);
/** @brief Losslessly embeds a diagonal dense scalar into a full sparse scalar (hockey-stick). */
int         doti_to_soti_to(const dotinum_t* src, sotinum_t* res, dhelpl_t dhl);
/** @brief Allocating convenience wrapper around doti_to_soti_to(). */
sotinum_t   doti_to_soti(const dotinum_t* src, dhelpl_t dhl);

/** @} */

#endif
