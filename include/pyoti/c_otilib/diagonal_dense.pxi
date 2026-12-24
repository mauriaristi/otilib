# Diagonal C declarations: diagonal dense scalar dotinum_t and OTI_META_DIAG_DENSE wrappers.
# GENERATED from include/oti/diagonal/dense/**/*.h (PLAN-diagonal.md) by
# tools/gen_diagonal_pxi.py; re-run it when a diagonal header changes.
# Do not edit by hand.
cdef extern from "oti/diagonal/dense.h" nogil:

    # scalar/structures.h
    ctypedef struct dotinum_t:
        coeff_t re
        coeff_t* p_im
        bases_t nact
        bases_t cap_nact
        ord_t act_order
        ord_t trc_order
        flag_t flag

    size_t doti_im_index(bases_t nact, ord_t p, bases_t u)
    int doti_nimag_checked(bases_t nact, ord_t trc, size_t* out)

    # scalar/base.h
    dotinum_t doti_init()
    int doti_create_empty_to(bases_t nact, ord_t trc_order, dotinum_t* res)
    dotinum_t doti_create_empty(bases_t nact, ord_t trc_order)
    dotinum_t doti_create_r(coeff_t re, ord_t trc_order)
    int doti_e_base_to(bases_t base, ord_t order, ord_t trc_order, dotinum_t* res)
    dotinum_t doti_e_base(bases_t base, ord_t order, ord_t trc_order)
    int doti_e_to(imdir_t idx, ord_t order, ord_t trc_order, dotinum_t* res)
    dotinum_t doti_e(imdir_t idx, ord_t order, ord_t trc_order)
    int doti_reserve(dotinum_t* num, bases_t cap, ord_t trc_order)
    void doti_free(dotinum_t* num)
    int doti_copy_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_copy(const dotinum_t* num)
    int doti_add_bases(bases_t nact, dotinum_t* num)
    void doti_set_r(coeff_t val, dotinum_t* num)
    coeff_t doti_get_item_base(bases_t base, ord_t order, const dotinum_t* num)
    int doti_set_item_base(coeff_t val, bases_t base, ord_t order, dotinum_t* num)
    coeff_t doti_get_deriv_base(bases_t base, ord_t order, const dotinum_t* num)
    coeff_t doti_get_item(imdir_t idx, ord_t order, const dotinum_t* num)
    int doti_set_item(coeff_t val, imdir_t idx, ord_t order, dotinum_t* num)
    coeff_t doti_get_deriv(imdir_t idx, ord_t order, const dotinum_t* num)
    int doti_truncate_order(ord_t new_trc, dotinum_t* num)
    int doti_compact(dotinum_t* num)
    int doti_is_equal(const dotinum_t* a, const dotinum_t* b, coeff_t tol)
    int doti_from_dssoti_to(const dssotinum_t* src, dotinum_t* res)
    dotinum_t doti_from_dssoti(const dssotinum_t* src)
    int doti_to_dssoti_to(const dotinum_t* src, dssotinum_t* res)
    dssotinum_t doti_to_dssoti(const dotinum_t* src)
    int doti_from_oti_to(const otinum_t* src, dotinum_t* res)
    dotinum_t doti_from_oti(const otinum_t* src)
    int doti_to_oti_to(const dotinum_t* src, otinum_t* res)
    otinum_t doti_to_oti(const dotinum_t* src)
    int doti_from_ssoti_to(const ssotinum_t* src, dotinum_t* res)
    dotinum_t doti_from_ssoti(const ssotinum_t* src)
    int doti_to_ssoti_to(const dotinum_t* src, ssotinum_t* res)
    ssotinum_t doti_to_ssoti(const dotinum_t* src)
    int doti_from_soti_to(const sotinum_t* src, dotinum_t* res)
    dotinum_t doti_from_soti(const sotinum_t* src)
    int doti_to_soti_to(const dotinum_t* src, sotinum_t* res, dhelpl_t dhl)
    sotinum_t doti_to_soti(const dotinum_t* src, dhelpl_t dhl)

    # scalar/algebra.h
    int doti_sum_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res)
    dotinum_t doti_sum_oo(const dotinum_t* a, const dotinum_t* b)
    int doti_sum_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res)
    dotinum_t doti_sum_or(const dotinum_t* a, coeff_t val)
    int doti_sub_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res)
    dotinum_t doti_sub_oo(const dotinum_t* a, const dotinum_t* b)
    int doti_sub_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res)
    dotinum_t doti_sub_or(const dotinum_t* a, coeff_t val)
    int doti_sub_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res)
    dotinum_t doti_sub_ro(coeff_t val, const dotinum_t* a)
    int doti_neg_to(const dotinum_t* a, dotinum_t* res)
    dotinum_t doti_neg(const dotinum_t* a)
    int doti_mul_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res)
    dotinum_t doti_mul_oo(const dotinum_t* a, const dotinum_t* b)
    int doti_mul_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res)
    dotinum_t doti_mul_or(const dotinum_t* a, coeff_t val)
    int doti_div_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res)
    dotinum_t doti_div_oo(const dotinum_t* a, const dotinum_t* b)
    int doti_div_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res)
    dotinum_t doti_div_or(const dotinum_t* a, coeff_t val)
    int doti_div_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res)
    dotinum_t doti_div_ro(coeff_t val, const dotinum_t* a)
    int doti_inv_to(const dotinum_t* a, dotinum_t* res)
    dotinum_t doti_inv(const dotinum_t* a)
    int doti_abs_to(const dotinum_t* a, dotinum_t* res)
    dotinum_t doti_abs(const dotinum_t* a)
    int doti_pow_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res)
    dotinum_t doti_pow_oo(const dotinum_t* a, const dotinum_t* b)

    # scalar/functions.h
    int doti_feval_taylor_to(const coeff_t* taylor, const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_feval_taylor(const coeff_t* taylor, const dotinum_t* num)
    int doti_feval_to(const coeff_t* derivs, const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_feval(const coeff_t* derivs, const dotinum_t* num)
    int doti_exp_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_exp(const dotinum_t* num)
    int doti_log_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_log(const dotinum_t* num)
    int doti_log10_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_log10(const dotinum_t* num)
    int doti_sqrt_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_sqrt(const dotinum_t* num)
    int doti_cbrt_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_cbrt(const dotinum_t* num)
    int doti_sin_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_sin(const dotinum_t* num)
    int doti_cos_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_cos(const dotinum_t* num)
    int doti_tan_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_tan(const dotinum_t* num)
    int doti_asin_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_asin(const dotinum_t* num)
    int doti_acos_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_acos(const dotinum_t* num)
    int doti_atan_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_atan(const dotinum_t* num)
    int doti_sinh_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_sinh(const dotinum_t* num)
    int doti_cosh_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_cosh(const dotinum_t* num)
    int doti_tanh_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_tanh(const dotinum_t* num)
    int doti_asinh_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_asinh(const dotinum_t* num)
    int doti_acosh_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_acosh(const dotinum_t* num)
    int doti_atanh_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_atanh(const dotinum_t* num)
    int doti_erf_to(const dotinum_t* num, dotinum_t* res)
    dotinum_t doti_erf(const dotinum_t* num)
    int doti_sincos_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res)
    int doti_sinhcosh_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res)
    int doti_pow_to(const dotinum_t* num, coeff_t e, dotinum_t* res)
    dotinum_t doti_pow(const dotinum_t* num, coeff_t e)
    int doti_logb_to(const dotinum_t* num, coeff_t base, dotinum_t* res)
    dotinum_t doti_logb(const dotinum_t* num, coeff_t base)

    # scalar/utils.h
    int doti_get_order_im(const dotinum_t* num, ord_t p, coeff_t* out)
    int doti_get_order_deriv(const dotinum_t* num, ord_t p, coeff_t* out)
    int doti_extract_im_to(const dotinum_t* num, ord_t p, dotinum_t* res)
    int doti_extract_deriv_to(const dotinum_t* num, ord_t p, dotinum_t* res)
    int doti_truncate_im_to(const dotinum_t* num, ord_t max_ord, dotinum_t* res)
    int doti_trunc_mul_oo_to(const dotinum_t* a, const dotinum_t* b, ord_t trc_out, dotinum_t* res)
    int doti_rom_eval_real(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas, bases_t kb,
                           coeff_t* out)
    int doti_rom_eval_real_batch(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                                 bases_t kb, uint64_t npts, coeff_t* out)
    int doti_rom_eval_doti_to(const dotinum_t* f, const bases_t* bases, const dotinum_t* deltas,
                              bases_t kb, dotinum_t* res)

    # soa/soa.h
    ctypedef oarrdss_t oarrd_t

    ctypedef oarrdss_lu_t oarrd_lu_t

    oarrd_t oarrd_init()
    oarrd_t oarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, ord_t trc_order)
    int oarrd_zeros_nd_to(bases_t nact, int32_t ndim, const int64_t* shape, int32_t layout,
                          ord_t trc_order, oarrd_t* res)
    oarrd_t oarrd_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order)
    int oarrd_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrd_t* res)
    oarrd_t oarrd_eye(uint64_t n, ord_t trc_order)
    int oarrd_reserve(oarrd_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order)
    int oarrd_add_bases(bases_t nact, oarrd_t* arr)
    int oarrd_from_doti_to(const dotinum_t* num, oarrd_t* res)
    dotinum_t oarrd_get_item(uint64_t i, uint64_t j, const oarrd_t* arr)
    int oarrd_get_item_to(uint64_t i, uint64_t j, const oarrd_t* arr, dotinum_t* res)
    int oarrd_get_elem_to(const oarrd_t* arr, int32_t n, const int64_t* index, dotinum_t* res)
    int oarrd_set_item(const dotinum_t* num, uint64_t i, uint64_t j, oarrd_t* arr)
    int oarrd_index_set_o(oarrd_t* dst, int32_t nidx, const nd_index_t* idx, const dotinum_t* num)
    int oarrd_sum_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res)
    int oarrd_sub_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res)
    int oarrd_sub_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res)
    int oarrd_mul_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res)
    int oarrd_div_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res)
    int oarrd_div_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res)
    int oarrd_det_ex_to(const oarrd_t* A, int32_t singular, dotinum_t* res)
    int oarrd_det_to(const oarrd_t* A, dotinum_t* res)
    int oarrd_dot_product_OO_to(const oarrd_t* A, const oarrd_t* B, dotinum_t* res)
    int oarrd_interp1d_o_to(const oarrd_t* xvals, const oarrd_t* yvals, const dotinum_t* x,
                            dotinum_t* res)
    int doti_rom_eval_oti_to(const dotinum_t* num, const bases_t* bases, bases_t nb,
                             const oarrd_t* const* deltas, ord_t trc_out, oarrd_t* res)
    int oarrd_from_oarrdss_to(const oarrdss_t* src, oarrd_t* res)
    int oarrd_to_oarrdss_to(const oarrd_t* src, oarrdss_t* res)
    int oarrd_from_oarr_to(const oarr_t* src, oarrd_t* res)
    int oarrd_from_oarrss_to(const oarrss_t* src, oarrd_t* res)
    int oarrd_from_arrso_to(const arrso_t* src, oarrd_t* res)
    oarrd_t oarrd_from_arrso(const arrso_t* src)
    int oarrd_from_arrso_pruned(const arrso_t* arr, int32_t lk, bases_t nact, oarrd_t* res)

    # aos/aos.h
    ctypedef struct arrdo_t:
        ndarr_t elems

    dotinum_t* arrdo_data(const arrdo_t* a)
    ndarr_t* arrdo_elems(arrdo_t* a)
    int32_t arrdo_ndim(const arrdo_t* a)
    int64_t arrdo_shape(const arrdo_t* a, int32_t d)
    uint64_t arrdo_nrows(const arrdo_t* a)
    uint64_t arrdo_ncols(const arrdo_t* a)
    uint64_t arrdo_size(const arrdo_t* a)
    void arrdo_init_empty(arrdo_t* arr)
    arrdo_t arrdo_init()
    arrdo_t arrdo_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order)
    int arrdo_zeros_to(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdo_t* res)
    int arrdo_reshape(int32_t ndim, const int64_t* shape, arrdo_t* arr)
    int arrdo_zeros_nd_to(int32_t ndim, const int64_t* shape, ord_t trc_order, arrdo_t* res)
    int arrdo_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdo_t* arr)
    void arrdo_free(arrdo_t* arr)
    int arrdo_copy_to(const arrdo_t* arr1, arrdo_t* res)
    arrdo_t arrdo_copy(const arrdo_t* arr1)
    const dotinum_t* arrdo_get_item_ptr(uint64_t i, uint64_t j, const arrdo_t* arr1)
    int arrdo_set_item(const dotinum_t* num, uint64_t i, uint64_t j, arrdo_t* arr1)
    int arrdo_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrdo_t* arr1)
    arrdo_t arrdo_from_arrso(const arrso_t* arr1)
    arrso_t arrdo_to_arrso(const arrdo_t* arr1, dhelpl_t dhl)
    int arrdo_to_oarrd(const arrdo_t* arr1, oarrd_t* res)
    int arrdo_from_oarrd(const oarrd_t* arr1, arrdo_t* res)
    int arrdo_sum_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res)
    int arrdo_sum_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_sum_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_sub_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res)
    int arrdo_sub_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_sub_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_sub_Oo_to(const arrdo_t* arr1, const dotinum_t* num, arrdo_t* res)
    int arrdo_sub_Or_to(const arrdo_t* arr1, coeff_t val, arrdo_t* res)
    int arrdo_mul_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res)
    int arrdo_mul_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_mul_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_div_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res)
    int arrdo_div_oO_to(const dotinum_t* num, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_div_rO_to(coeff_t val, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_div_Oo_to(const arrdo_t* arr1, const dotinum_t* num, arrdo_t* res)
    int arrdo_div_Or_to(const arrdo_t* arr1, coeff_t val, arrdo_t* res)
    int arrdo_neg_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_abs_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_exp_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_log_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_log10_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_sqrt_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_cbrt_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_sin_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_cos_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_tan_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_asin_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_acos_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_atan_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_sinh_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_cosh_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_tanh_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_asinh_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_acosh_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_atanh_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_erf_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_pow_to(const arrdo_t* arr1, coeff_t ex, arrdo_t* res)
    int arrdo_logb_to(const arrdo_t* arr1, coeff_t base, arrdo_t* res)
    int arrdo_truncate_base_to(bases_t base, ord_t order, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_truncate_im_to(imdir_t idx, ord_t order, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_truncate_order_to(ord_t order, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_get_order_im_to(ord_t order, const arrdo_t* arr1, arrdo_t* res)
    int arrdo_compact_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_matmul_OO_to(const arrdo_t* arr1, const arrdo_t* arr2, arrdo_t* res)
    int arrdo_transpose_to(const arrdo_t* arr1, arrdo_t* res)
    int arrdo_solve_to(const arrdo_t* K, const arrdo_t* b, arrdo_t* x)
    int arrdo_inv_to(const arrdo_t* A, arrdo_t* res)
    int arrdo_det_to(const arrdo_t* A, dotinum_t* res)

    # io/io.h
    int doti_save(const char* filename, const dotinum_t* num)
    int doti_read(const char* filename, dotinum_t* res)
    int oarrd_save(const char* filename, const oarrd_t* src)
    int oarrd_read(const char* filename, oarrd_t* res)
    int arrdo_save(const char* filename, const arrdo_t* src)
    int arrdo_read(const char* filename, arrdo_t* res)

    # gauss/gauss.h
    ctypedef feoarrdss_t feoarrd_t

    int feoarrd_zeros_to(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip, ord_t trc_order,
                         feoarrd_t* res)
    feoarrd_t feoarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip, ord_t trc_order)
    int feoarrd_grow(bases_t nact, ord_t trc_order, feoarrd_t* fe)
    int feoarrd_set_ijk_o(const dotinum_t* num, uint64_t i, uint64_t j, uint64_t ip, feoarrd_t* fe)
    int feoarrd_from_doti_to(const dotinum_t* num, uint64_t nip, feoarrd_t* res)
    int feoarrd_sum_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res)
    int feoarrd_sub_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res)
    int feoarrd_sub_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res)
    int feoarrd_mul_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res)
    int feoarrd_div_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res)
    int feoarrd_div_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res)

    # csr/csr.h
    ctypedef struct lild_t:
        dotinum_t* p_val
        uint64_t* p_row
        uint64_t* p_col
        uint64_t* p_slot
        uint64_t nnz
        uint64_t cap
        uint64_t nslot
        uint64_t nrows
        uint64_t ncols

    ctypedef csrdss_t csrd_t

    lild_t lild_init(uint64_t nrows, uint64_t ncols)
    void lild_free(lild_t* lil)
    const dotinum_t* lild_get(const lild_t* lil, uint64_t i, uint64_t j)
    int lild_set(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val)
    int lild_set_r(lild_t* lil, uint64_t i, uint64_t j, coeff_t val)
    int lild_add(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val)
    int lild_add_block(lild_t* lil, const uint64_t* rows, uint64_t nr, const uint64_t* cols, uint64_t nc,
                       const oarrd_t* blk)
    int lild_copy_to(const lild_t* src, lild_t* dst)
    ord_t lild_trc_order(const lild_t* lil)
    int lild_sorted(const lild_t* lil, uint64_t* perm, int64_t* indptr)
    int lild_to_csr(const lild_t* lil, oarrd_t* val, int64_t* indices, int64_t* indptr)
