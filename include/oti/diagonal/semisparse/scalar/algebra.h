/**
 * @file algebra.h
 * @brief Diagonal semi-sparse scalar arithmetic (table-free, zero `dhelpl_t`).
 *
 * All `_to` functions return `oti_status` and safely allow @p res to alias either operand.
 */

#ifndef OTI_DIAGONAL_SCALAR_ALGEBRA_H
#define OTI_DIAGONAL_SCALAR_ALGEBRA_H

/**
 * @name Addition, subtraction, and negation
 * @{
 */

/** @brief Computes `res = a + b` (`_to` status variant; aliasing safe). */
int         dssoti_sum_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
/** @brief Returns `a + b`. */
dssotinum_t dssoti_sum_oo(const dssotinum_t* a, const dssotinum_t* b);
/** @brief Computes `res = a + val`. */
int         dssoti_sum_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
/** @brief Returns `a + val`. */
dssotinum_t dssoti_sum_or(const dssotinum_t* a, coeff_t val);

/** @brief Computes `res = a - b`. */
int         dssoti_sub_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
/** @brief Returns `a - b`. */
dssotinum_t dssoti_sub_oo(const dssotinum_t* a, const dssotinum_t* b);
/** @brief Computes `res = a - val`. */
int         dssoti_sub_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
/** @brief Returns `a - val`. */
dssotinum_t dssoti_sub_or(const dssotinum_t* a, coeff_t val);
/** @brief Computes `res = val - a`. */
int         dssoti_sub_ro_to(coeff_t val, const dssotinum_t* a, dssotinum_t* res);
/** @brief Returns `val - a`. */
dssotinum_t dssoti_sub_ro(coeff_t val, const dssotinum_t* a);

/** @brief Computes `res = -a`. */
int         dssoti_neg_to(const dssotinum_t* a, dssotinum_t* res);
/** @brief Returns `-a`. */
dssotinum_t dssoti_neg(const dssotinum_t* a);

/** @} */

/**
 * @name Multiplication, division, reciprocal, abs, and scalar power
 * @{
 */

/** @brief Computes `res = a * b` (pure-direction Cauchy product, zero cross-terms). */
int         dssoti_mul_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
/** @brief Returns `a * b`. */
dssotinum_t dssoti_mul_oo(const dssotinum_t* a, const dssotinum_t* b);
/** @brief Computes `res = a * val`. */
int         dssoti_mul_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
/** @brief Returns `a * val`. */
dssotinum_t dssoti_mul_or(const dssotinum_t* a, coeff_t val);

/** @brief Computes `res = a / b`. */
int         dssoti_div_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
/** @brief Returns `a / b`. */
dssotinum_t dssoti_div_oo(const dssotinum_t* a, const dssotinum_t* b);
/** @brief Computes `res = a / val`. */
int         dssoti_div_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
/** @brief Returns `a / val`. */
dssotinum_t dssoti_div_or(const dssotinum_t* a, coeff_t val);
/** @brief Computes `res = val / a`. */
int         dssoti_div_ro_to(coeff_t val, const dssotinum_t* a, dssotinum_t* res);
/** @brief Returns `val / a`. */
dssotinum_t dssoti_div_ro(coeff_t val, const dssotinum_t* a);

/** @brief Computes `res = 1 / a`. */
int         dssoti_inv_to(const dssotinum_t* a, dssotinum_t* res);
/** @brief Returns `1 / a`. */
dssotinum_t dssoti_inv(const dssotinum_t* a);

/** @brief Computes `res = |a|` (sign determined by `a->re`). */
int         dssoti_abs_to(const dssotinum_t* a, dssotinum_t* res);
/** @brief Returns `|a|`. */
dssotinum_t dssoti_abs(const dssotinum_t* a);

/** @brief Computes `res = a^b` (`exp(b * log(a))`). */
int         dssoti_pow_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
/** @brief Returns `a^b`. */
dssotinum_t dssoti_pow_oo(const dssotinum_t* a, const dssotinum_t* b);

/** @} */

#endif
