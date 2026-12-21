#ifndef OTI_DIAGONAL_DENSE_SCALAR_FUNCTIONS_H
#define OTI_DIAGONAL_DENSE_SCALAR_FUNCTIONS_H

// Diagonal dense scalar elementary functions (shares Phase 0b hybrid kernels with dssotinum_t).

int       doti_feval_taylor_to(const coeff_t* taylor, const dotinum_t* num, dotinum_t* res);
dotinum_t doti_feval_taylor(const coeff_t* taylor, const dotinum_t* num);

int       doti_feval_to(const coeff_t* derivs, const dotinum_t* num, dotinum_t* res);
dotinum_t doti_feval(const coeff_t* derivs, const dotinum_t* num);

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

int       doti_sincos_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res);
int       doti_sinhcosh_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res);

int       doti_pow_to(const dotinum_t* num, coeff_t e, dotinum_t* res);
dotinum_t doti_pow(const dotinum_t* num, coeff_t e);

int       doti_logb_to(const dotinum_t* num, coeff_t base, dotinum_t* res);
dotinum_t doti_logb(const dotinum_t* num, coeff_t base);

#endif
