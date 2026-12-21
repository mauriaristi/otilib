#ifndef OTI_DIAGONAL_DENSE_SOA_H
#define OTI_DIAGONAL_DENSE_SOA_H

// Diagonal dense SoA array (oarrd_t): shares 100% of oarrdss_* C kernels with
// meta->kind == OTI_META_DIAG_DENSE (bases == NULL, implicit bases 1..nact).

typedef oarrdss_t    oarrd_t;
typedef oarrdss_lu_t oarrd_lu_t;

oarrd_t oarrd_init(void);
oarrd_t oarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, ord_t trc_order);
int     oarrd_zeros_nd_to(bases_t nact, int32_t ndim, const int64_t* shape, int32_t layout,
                          ord_t trc_order, oarrd_t* res);
oarrd_t oarrd_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order);
int     oarrd_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrd_t* res);
oarrd_t oarrd_eye(uint64_t n, ord_t trc_order);
int     oarrd_reserve(oarrd_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order);
int     oarrd_add_bases(bases_t nact, oarrd_t* arr);

// Scalar <-> SoA bridges (dotinum_t).
int       oarrd_from_doti_to(const dotinum_t* num, oarrd_t* res);
dotinum_t oarrd_get_item(uint64_t i, uint64_t j, const oarrd_t* arr);
int       oarrd_get_item_to(uint64_t i, uint64_t j, const oarrd_t* arr, dotinum_t* res);
int       oarrd_get_elem_to(const oarrd_t* arr, int32_t n, const int64_t* index, dotinum_t* res);
int       oarrd_set_item(const dotinum_t* num, uint64_t i, uint64_t j, oarrd_t* arr);
int       oarrd_index_set_o(oarrd_t* dst, int32_t nidx, const nd_index_t* idx,
                            const dotinum_t* num);

int oarrd_sum_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
int oarrd_sub_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
int oarrd_sub_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res);
int oarrd_mul_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
int oarrd_div_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res);
int oarrd_div_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res);

int oarrd_det_ex_to(const oarrd_t* A, int32_t singular, dotinum_t* res);
int oarrd_det_to(const oarrd_t* A, dotinum_t* res);
int oarrd_dot_product_OO_to(const oarrd_t* A, const oarrd_t* B, dotinum_t* res);
int oarrd_interp1d_o_to(const oarrd_t* xvals, const oarrd_t* yvals, const dotinum_t* x,
                        dotinum_t* res);
int doti_rom_eval_oti_to(const dotinum_t* num, const bases_t* bases, bases_t nb,
                         const oarrd_t* const* deltas, ord_t trc_out, oarrd_t* res);

// Conversions producing OTI_META_DIAG_DENSE oarrd_t (reverse uses oarrdss_to_{oarr,oarrss,arrso}_to).
int     oarrd_from_oarrdss_to(const oarrdss_t* src, oarrd_t* res);
int     oarrd_to_oarrdss_to(const oarrd_t* src, oarrdss_t* res);
int     oarrd_from_oarr_to(const oarr_t* src, oarrd_t* res);
int     oarrd_from_oarrss_to(const oarrss_t* src, oarrd_t* res);
int     oarrd_from_arrso_to(const arrso_t* src, oarrd_t* res);
oarrd_t oarrd_from_arrso(const arrso_t* src);
int     oarrd_from_arrso_pruned(const arrso_t* arr, int32_t lk, bases_t nact, oarrd_t* res);

#endif
