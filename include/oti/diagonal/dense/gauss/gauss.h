#ifndef OTI_DIAGONAL_DENSE_GAUSS_H
#define OTI_DIAGONAL_DENSE_GAUSS_H

// Diagonal dense Gauss-point array: shares feoarrdss_t with OTI_META_DIAG_DENSE.

typedef feoarrdss_t feoarrd_t;

int       feoarrd_zeros_to(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip,
                           ord_t trc_order, feoarrd_t* res);
feoarrd_t feoarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip,
                        ord_t trc_order);
int       feoarrd_grow(bases_t nact, ord_t trc_order, feoarrd_t* fe);
int       feoarrd_set_ijk_o(const dotinum_t* num, uint64_t i, uint64_t j, uint64_t ip,
                            feoarrd_t* fe);
int       feoarrd_from_doti_to(const dotinum_t* num, uint64_t nip, feoarrd_t* res);
int       feoarrd_sum_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
int       feoarrd_sub_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
int       feoarrd_sub_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res);
int       feoarrd_mul_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
int       feoarrd_div_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res);
int       feoarrd_div_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res);

#endif
