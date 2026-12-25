/**
 * @file algebra.h
 * @brief Diagonal dense scalar arithmetic (zero `p_bases` merge, zero multiplication tables).
 *
 * Every `_to` function returns an `oti_status` code and safely allows @p res to alias either
 * operand. Allocating variants return `doti_init()` with `re = NaN` on failure.
 */

#ifndef OTI_DIAGONAL_DENSE_SCALAR_ALGEBRA_H
#define OTI_DIAGONAL_DENSE_SCALAR_ALGEBRA_H

/**
 * @name Addition, subtraction, and negation
 * @{
 */

/** @brief Computes `res = a + b` (`_to` status variant; aliasing safe). */
int       doti_sum_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
/** @brief Returns `a + b`. */
dotinum_t doti_sum_oo(const dotinum_t* a, const dotinum_t* b);
/** @brief Computes `res = a + val`. */
int       doti_sum_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
/** @brief Returns `a + val`. */
dotinum_t doti_sum_or(const dotinum_t* a, coeff_t val);

/** @brief Computes `res = a - b`. */
int       doti_sub_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
/** @brief Returns `a - b`. */
dotinum_t doti_sub_oo(const dotinum_t* a, const dotinum_t* b);
/** @brief Computes `res = a - val`. */
int       doti_sub_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
/** @brief Returns `a - val`. */
dotinum_t doti_sub_or(const dotinum_t* a, coeff_t val);
/** @brief Computes `res = val - a`. */
int       doti_sub_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res);
/** @brief Returns `val - a`. */
dotinum_t doti_sub_ro(coeff_t val, const dotinum_t* a);

/** @brief Computes `res = -a`. */
int       doti_neg_to(const dotinum_t* a, dotinum_t* res);
/** @brief Returns `-a`. */
dotinum_t doti_neg(const dotinum_t* a);

/** @} */

/**
 * @name Multiplication, division, reciprocal, abs, and scalar power
 * @{
 */

/** @brief Computes `res = a * b` (pure-direction Cauchy product, zero cross-terms). */
int       doti_mul_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
/** @brief Returns `a * b`. */
dotinum_t doti_mul_oo(const dotinum_t* a, const dotinum_t* b);
/** @brief Computes `res = a * val`. */
int       doti_mul_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
/** @brief Returns `a * val`. */
dotinum_t doti_mul_or(const dotinum_t* a, coeff_t val);

/** @brief Computes `res = a / b`. */
int       doti_div_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
/** @brief Returns `a / b`. */
dotinum_t doti_div_oo(const dotinum_t* a, const dotinum_t* b);
/** @brief Computes `res = a / val`. */
int       doti_div_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
/** @brief Returns `a / val`. */
dotinum_t doti_div_or(const dotinum_t* a, coeff_t val);
/** @brief Computes `res = val / a`. */
int       doti_div_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res);
/** @brief Returns `val / a`. */
dotinum_t doti_div_ro(coeff_t val, const dotinum_t* a);

/** @brief Computes `res = 1 / a`. */
int       doti_inv_to(const dotinum_t* a, dotinum_t* res);
/** @brief Returns `1 / a`. */
dotinum_t doti_inv(const dotinum_t* a);

/** @brief Computes `res = |a|` (sign determined by `a->re`). */
int       doti_abs_to(const dotinum_t* a, dotinum_t* res);
/** @brief Returns `|a|`. */
dotinum_t doti_abs(const dotinum_t* a);

/** @brief Computes `res = a^b` (`exp(b * log(a))`). */
int       doti_pow_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
/** @brief Returns `a^b`. */
dotinum_t doti_pow_oo(const dotinum_t* a, const dotinum_t* b);

/** @} */

#endif
