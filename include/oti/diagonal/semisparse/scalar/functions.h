#ifndef OTI_DIAGONAL_SCALAR_FUNCTIONS_H
#define OTI_DIAGONAL_SCALAR_FUNCTIONS_H

// Diagonal semi-sparse scalar elementary functions (table-free, zero dhelpl_t).
// Uses the Phase 0b hybrid dispatch rule:
//   - act_order == 1: 1-D Taylor ODE recurrence + O(k*m) power chain (Method B).
//   - act_order >= 2, 1- & 2-step ODEs: Order-Major direct ODE recurrence (Method A).
//   - act_order >= 2, 3-step ODEs (asin, acos, asinh, acosh): Method B if act==2 || trc<=6, else A.
//   - erf: 1-D Taylor recurrence + feval_taylor (valid up to _MAXORDER_OTI).

/**
 * @brief Evaluates f(num) from Taylor coefficients taylor[p] = f^(p)(num->re) / p! (p = 0..trc).
 */
int         dssoti_feval_taylor_to(const coeff_t* taylor, const dssotinum_t* num, dssotinum_t* res);
dssotinum_t dssoti_feval_taylor(const coeff_t* taylor, const dssotinum_t* num);

/**
 * @brief Evaluates f(num) from raw derivatives derivs[p] = f^(p)(num->re) (p = 0..trc).
 */
int         dssoti_feval_to(const coeff_t* derivs, const dssotinum_t* num, dssotinum_t* res);
dssotinum_t dssoti_feval(const coeff_t* derivs, const dssotinum_t* num);

#define DSSOTI_DECL_UNARY(name)                                                                  \
    int         dssoti_##name##_to(const dssotinum_t* num, dssotinum_t* res);                    \
    dssotinum_t dssoti_##name(const dssotinum_t* num);

DSSOTI_DECL_UNARY(exp)
DSSOTI_DECL_UNARY(log)
DSSOTI_DECL_UNARY(log10)
DSSOTI_DECL_UNARY(sqrt)
DSSOTI_DECL_UNARY(cbrt)
DSSOTI_DECL_UNARY(sin)
DSSOTI_DECL_UNARY(cos)
DSSOTI_DECL_UNARY(tan)
DSSOTI_DECL_UNARY(asin)
DSSOTI_DECL_UNARY(acos)
DSSOTI_DECL_UNARY(atan)
DSSOTI_DECL_UNARY(sinh)
DSSOTI_DECL_UNARY(cosh)
DSSOTI_DECL_UNARY(tanh)
DSSOTI_DECL_UNARY(asinh)
DSSOTI_DECL_UNARY(acosh)
DSSOTI_DECL_UNARY(atanh)
DSSOTI_DECL_UNARY(erf)

#undef DSSOTI_DECL_UNARY

int         dssoti_sincos_to(const dssotinum_t* num, dssotinum_t* s_res, dssotinum_t* c_res);
int         dssoti_sinhcosh_to(const dssotinum_t* num, dssotinum_t* s_res, dssotinum_t* c_res);

int         dssoti_pow_to(const dssotinum_t* num, coeff_t e, dssotinum_t* res);
dssotinum_t dssoti_pow(const dssotinum_t* num, coeff_t e);

int         dssoti_logb_to(const dssotinum_t* num, coeff_t base, dssotinum_t* res);
dssotinum_t dssoti_logb(const dssotinum_t* num, coeff_t base);

#endif
