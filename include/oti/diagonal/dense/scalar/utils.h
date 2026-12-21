#ifndef OTI_DIAGONAL_DENSE_SCALAR_UTILS_H
#define OTI_DIAGONAL_DENSE_SCALAR_UTILS_H

// Diagonal dense scalar utilities: order/deriv extraction, truncated mul, rom_eval.

int doti_get_order_im(const dotinum_t* num, ord_t p, coeff_t* out);
int doti_get_order_deriv(const dotinum_t* num, ord_t p, coeff_t* out);
int doti_extract_im_to(const dotinum_t* num, ord_t p, dotinum_t* res);
int doti_extract_deriv_to(const dotinum_t* num, ord_t p, dotinum_t* res);
int doti_truncate_im_to(const dotinum_t* num, ord_t max_ord, dotinum_t* res);
int doti_trunc_mul_oo_to(const dotinum_t* a, const dotinum_t* b, ord_t trc_out, dotinum_t* res);

int doti_rom_eval_real(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                       bases_t kb, coeff_t* out);
int doti_rom_eval_real_batch(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                             bases_t kb, uint64_t npts, coeff_t* out);
int doti_rom_eval_doti_to(const dotinum_t* f, const bases_t* bases, const dotinum_t* deltas,
                          bases_t kb, dotinum_t* res);

#endif
