/**
 * @file functions.h
 * @brief Diagonal dense scalar elementary functions (shares Phase 0b hybrid kernels with
 *        `dssotinum_t`, zero precomputed tables, zero `dhelpl_t`).
 */

#ifndef OTI_DIAGONAL_DENSE_SCALAR_FUNCTIONS_H
#define OTI_DIAGONAL_DENSE_SCALAR_FUNCTIONS_H

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TAYLOR EVAL     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Custom Taylor-series / derivative evaluation
 * @{
 */

/** @brief Evaluates `f(num)` from Taylor coefficients `taylor[p] = f^(p)(num->re) / p!`. */
int       doti_feval_taylor_to(const coeff_t* taylor, const dotinum_t* num, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_feval_taylor_to(). */
dotinum_t doti_feval_taylor(const coeff_t* taylor, const dotinum_t* num);

/** @brief Evaluates `f(num)` from raw derivatives `derivs[p] = f^(p)(num->re)`. */
int       doti_feval_to(const coeff_t* derivs, const dotinum_t* num, dotinum_t* res);
/** @brief Allocating convenience wrapper around doti_feval_to(). */
dotinum_t doti_feval(const coeff_t* derivs, const dotinum_t* num);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ELEMENTARY     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Unary elementary functions
 * Each `DOTI_DECL_UNARY(name)` expands to `doti_<name>_to(const dotinum_t* num, dotinum_t* res)`
 * (returns `oti_status`, aliasing safe) and `doti_<name>(const dotinum_t* num)`.
 * @{
 */

#define DOTI_DECL_UNARY(name)                                                                    \
    int       doti_##name##_to(const dotinum_t* num, dotinum_t* res);                            \
    dotinum_t doti_##name(const dotinum_t* num);

DOTI_DECL_UNARY(exp)
DOTI_DECL_UNARY(log)
DOTI_DECL_UNARY(log10)
DOTI_DECL_UNARY(sqrt)
DOTI_DECL_UNARY(cbrt)
DOTI_DECL_UNARY(sin)
DOTI_DECL_UNARY(cos)
DOTI_DECL_UNARY(tan)
DOTI_DECL_UNARY(asin)
DOTI_DECL_UNARY(acos)
DOTI_DECL_UNARY(atan)
DOTI_DECL_UNARY(sinh)
DOTI_DECL_UNARY(cosh)
DOTI_DECL_UNARY(tanh)
DOTI_DECL_UNARY(asinh)
DOTI_DECL_UNARY(acosh)
DOTI_DECL_UNARY(atanh)
DOTI_DECL_UNARY(erf)

#undef DOTI_DECL_UNARY

/** @} */

/**
 * @name Paired and parameterized elementary functions
 * @{
 */

/** @brief Computes `sin(num)` and `cos(num)` jointly via a single coupled ODE recurrence. */
int       doti_sincos_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res);
/** @brief Computes `sinh(num)` and `cosh(num)` jointly via a single coupled ODE recurrence. */
int       doti_sinhcosh_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res);

/** @brief Computes `res = num^e` for real exponent @p e. */
int       doti_pow_to(const dotinum_t* num, coeff_t e, dotinum_t* res);
/** @brief Returns `num^e`. */
dotinum_t doti_pow(const dotinum_t* num, coeff_t e);

/** @brief Computes `res = log_base(num)` for real base @p base. */
int       doti_logb_to(const dotinum_t* num, coeff_t base, dotinum_t* res);
/** @brief Returns `log_base(num)`. */
dotinum_t doti_logb(const dotinum_t* num, coeff_t base);

/** @} */

#endif
