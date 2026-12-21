#ifndef OTI_DIAGONAL_DENSE_SCALAR_ALGEBRA_H
#define OTI_DIAGONAL_DENSE_SCALAR_ALGEBRA_H

// Diagonal dense scalar algebra (zero p_bases merge, zero tables). Aliasing safe.

int       doti_sum_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
dotinum_t doti_sum_oo(const dotinum_t* a, const dotinum_t* b);
int       doti_sum_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
dotinum_t doti_sum_or(const dotinum_t* a, coeff_t val);

int       doti_sub_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
dotinum_t doti_sub_oo(const dotinum_t* a, const dotinum_t* b);
int       doti_sub_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
dotinum_t doti_sub_or(const dotinum_t* a, coeff_t val);
int       doti_sub_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res);
dotinum_t doti_sub_ro(coeff_t val, const dotinum_t* a);

int       doti_neg_to(const dotinum_t* a, dotinum_t* res);
dotinum_t doti_neg(const dotinum_t* a);

int       doti_mul_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
dotinum_t doti_mul_oo(const dotinum_t* a, const dotinum_t* b);
int       doti_mul_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
dotinum_t doti_mul_or(const dotinum_t* a, coeff_t val);

int       doti_div_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
dotinum_t doti_div_oo(const dotinum_t* a, const dotinum_t* b);
int       doti_div_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res);
dotinum_t doti_div_or(const dotinum_t* a, coeff_t val);
int       doti_div_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res);
dotinum_t doti_div_ro(coeff_t val, const dotinum_t* a);

int       doti_inv_to(const dotinum_t* a, dotinum_t* res);
dotinum_t doti_inv(const dotinum_t* a);

int       doti_abs_to(const dotinum_t* a, dotinum_t* res);
dotinum_t doti_abs(const dotinum_t* a);

int       doti_pow_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res);
dotinum_t doti_pow_oo(const dotinum_t* a, const dotinum_t* b);

#endif
