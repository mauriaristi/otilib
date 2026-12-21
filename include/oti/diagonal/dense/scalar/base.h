#ifndef OTI_DIAGONAL_DENSE_SCALAR_BASE_H
#define OTI_DIAGONAL_DENSE_SCALAR_BASE_H

// Diagonal dense scalar: memory, access, truncation, compaction, and conversions.
// Every C entry point returns oti_status (zero exit() calls).

dotinum_t doti_init(void);
int       doti_create_empty_to(bases_t nact, ord_t trc_order, dotinum_t* res);
dotinum_t doti_create_empty(bases_t nact, ord_t trc_order);
dotinum_t doti_create_r(coeff_t re, ord_t trc_order);

int       doti_e_base_to(bases_t base, ord_t order, ord_t trc_order, dotinum_t* res);
dotinum_t doti_e_base(bases_t base, ord_t order, ord_t trc_order);
int       doti_e_to(imdir_t idx, ord_t order, ord_t trc_order, dotinum_t* res);
dotinum_t doti_e(imdir_t idx, ord_t order, ord_t trc_order);

int       doti_reserve(dotinum_t* num, bases_t cap, ord_t trc_order);
void      doti_free(dotinum_t* num);
int       doti_copy_to(const dotinum_t* num, dotinum_t* res);
dotinum_t doti_copy(const dotinum_t* num);

int       doti_add_bases(bases_t nact, dotinum_t* num);
void      doti_set_r(coeff_t val, dotinum_t* num);

coeff_t doti_get_item_base(bases_t base, ord_t order, const dotinum_t* num);
int     doti_set_item_base(coeff_t val, bases_t base, ord_t order, dotinum_t* num);
coeff_t doti_get_deriv_base(bases_t base, ord_t order, const dotinum_t* num);

coeff_t doti_get_item(imdir_t idx, ord_t order, const dotinum_t* num);
int     doti_set_item(coeff_t val, imdir_t idx, ord_t order, dotinum_t* num);
coeff_t doti_get_deriv(imdir_t idx, ord_t order, const dotinum_t* num);

int doti_truncate_order(ord_t new_trc, dotinum_t* num);
int doti_compact(dotinum_t* num);
int doti_is_equal(const dotinum_t* a, const dotinum_t* b, coeff_t tol);

// Conversions: diagonal dense <-> diagonal semisparse / full dense / full semisparse / full sparse.
int         doti_from_dssoti_to(const dssotinum_t* src, dotinum_t* res);
dotinum_t   doti_from_dssoti(const dssotinum_t* src);
int         doti_to_dssoti_to(const dotinum_t* src, dssotinum_t* res);
dssotinum_t doti_to_dssoti(const dotinum_t* src);

int         doti_from_oti_to(const otinum_t* src, dotinum_t* res);
dotinum_t   doti_from_oti(const otinum_t* src);
int         doti_to_oti_to(const dotinum_t* src, otinum_t* res);
otinum_t    doti_to_oti(const dotinum_t* src);

int         doti_from_ssoti_to(const ssotinum_t* src, dotinum_t* res);
dotinum_t   doti_from_ssoti(const ssotinum_t* src);
int         doti_to_ssoti_to(const dotinum_t* src, ssotinum_t* res);
ssotinum_t  doti_to_ssoti(const dotinum_t* src);

int         doti_from_soti_to(const sotinum_t* src, dotinum_t* res);
dotinum_t   doti_from_soti(const sotinum_t* src);
int         doti_to_soti_to(const dotinum_t* src, sotinum_t* res, dhelpl_t dhl);
sotinum_t   doti_to_soti(const dotinum_t* src, dhelpl_t dhl);

#endif
