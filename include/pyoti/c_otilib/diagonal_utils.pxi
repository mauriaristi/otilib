# Diagonal C declarations: order and derivative plumbing, truncated products, rom_eval, interp1d.
# GENERATED from include/oti/diagonal/semisparse/**/*.h (PLAN-diagonal.md) by
# tools/gen_diagonal_pxi.py; re-run it when a diagonal header changes.
# Do not edit by hand.
cdef extern from "oti/diagonal/semisparse.h" nogil:

    # scalar/utils.h
    int dssoti_get_order_im(const dssotinum_t* num, ord_t p, coeff_t* out)
    int dssoti_get_order_deriv(const dssotinum_t* num, ord_t p, coeff_t* out)
    int dssoti_extract_im_to(const dssotinum_t* num, ord_t p, dssotinum_t* res)
    int dssoti_extract_deriv_to(const dssotinum_t* num, ord_t p, dssotinum_t* res)
    int dssoti_truncate_im_to(const dssotinum_t* num, ord_t max_ord, dssotinum_t* res)
    int dssoti_trunc_mul_oo_to(const dssotinum_t* a, const dssotinum_t* b, ord_t trc_out,
                               dssotinum_t* res)
    int dssoti_rom_eval_real(const dssotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                             bases_t kb, coeff_t* out)
    int dssoti_rom_eval_real_batch(const dssotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                                   bases_t kb, uint64_t npts, coeff_t* out)
    int dssoti_rom_eval_dssoti_to(const dssotinum_t* f, const bases_t* bases, const dssotinum_t* deltas,
                                  bases_t kb, dssotinum_t* res)

    # soa/utils.h
    int oarrdss_extract_im_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res)
    int oarrdss_extract_deriv_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res)
    int oarrdss_trunc_matmul_OO_to(ord_t orda, const oarrdss_t* A, ord_t ordb, const oarrdss_t* B,
                                   oarrdss_t* res)
    int oarrdss_trunc_sub_OO_to(ord_t order, const oarrdss_t* A, const oarrdss_t* B, oarrdss_t* res)
    int oarrdss_dot_product_OO_to(const oarrdss_t* A, const oarrdss_t* B, dssotinum_t* res)
    int oarrdss_rom_eval_to(const oarrdss_t* arr, const coeff_t* deltas, oarrdss_t* res)
    int dssoti_rom_eval_oti_to(const dssotinum_t* num, const bases_t* bases, bases_t nb,
                               const oarrdss_t* const* deltas, ord_t trc_out, oarrdss_t* res)
    int oarrdss_rom_eval_real_1pt_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                                     const coeff_t* deltas, ndarr_t* res)
    int oarrdss_rom_eval_real_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                                 const ndarr_t* const* deltas, int32_t mode, ndarr_t* res)
    int oarrdss_rom_eval_oti_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                                const oarrdss_t* const* deltas, ord_t trc_out, int32_t mode,
                                oarrdss_t* res)
    int oarrdss_get_all_ims_to(const oarrdss_t* arr, bases_t nbasis, ord_t order, int derivs,
                               coeff_t* out)
    bases_t oarrdss_order_max_base(ord_t p, const oarrdss_t* arr)
    int oarrdss_get_order_im_array_to(ord_t p, const oarrdss_t* arr, ndir_t width, coeff_t* out)
    int oarrdss_add_order_im_array(ord_t p, const coeff_t* in_, ndir_t width, oarrdss_t* arr)
    int oarrdss_moving_average_to(const oarrdss_t* arr, uint64_t size, oarrdss_t* res)
    int oarrdss_interp1d_o_to(const oarrdss_t* xvals, const oarrdss_t* yvals, const dssotinum_t* x,
                              dssotinum_t* res)
    int oarrdss_interp1d_O_to(const oarrdss_t* xvals, const oarrdss_t* yvals, const oarrdss_t* X,
                              oarrdss_t* res)
