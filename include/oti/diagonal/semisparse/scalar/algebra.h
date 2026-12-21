#ifndef OTI_DIAGONAL_SCALAR_ALGEBRA_H
#define OTI_DIAGONAL_SCALAR_ALGEBRA_H

// Diagonal semi-sparse scalar algebra (table-free, zero dhelpl_t).
// All `_to` functions return oti_status and safely allow @p res to alias either operand.

int         dssoti_sum_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
dssotinum_t dssoti_sum_oo(const dssotinum_t* a, const dssotinum_t* b);
int         dssoti_sum_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
dssotinum_t dssoti_sum_or(const dssotinum_t* a, coeff_t val);

int         dssoti_sub_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
dssotinum_t dssoti_sub_oo(const dssotinum_t* a, const dssotinum_t* b);
int         dssoti_sub_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
dssotinum_t dssoti_sub_or(const dssotinum_t* a, coeff_t val);
int         dssoti_sub_ro_to(coeff_t val, const dssotinum_t* a, dssotinum_t* res);
dssotinum_t dssoti_sub_ro(coeff_t val, const dssotinum_t* a);

int         dssoti_neg_to(const dssotinum_t* a, dssotinum_t* res);
dssotinum_t dssoti_neg(const dssotinum_t* a);

int         dssoti_mul_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
dssotinum_t dssoti_mul_oo(const dssotinum_t* a, const dssotinum_t* b);
int         dssoti_mul_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
dssotinum_t dssoti_mul_or(const dssotinum_t* a, coeff_t val);

int         dssoti_div_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
dssotinum_t dssoti_div_oo(const dssotinum_t* a, const dssotinum_t* b);
int         dssoti_div_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res);
dssotinum_t dssoti_div_or(const dssotinum_t* a, coeff_t val);
int         dssoti_div_ro_to(coeff_t val, const dssotinum_t* a, dssotinum_t* res);
dssotinum_t dssoti_div_ro(coeff_t val, const dssotinum_t* a);

int         dssoti_inv_to(const dssotinum_t* a, dssotinum_t* res);
dssotinum_t dssoti_inv(const dssotinum_t* a);

int         dssoti_abs_to(const dssotinum_t* a, dssotinum_t* res);
dssotinum_t dssoti_abs(const dssotinum_t* a);

int         dssoti_pow_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res);
dssotinum_t dssoti_pow_oo(const dssotinum_t* a, const dssotinum_t* b);

#endif
