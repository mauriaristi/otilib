/**
 * @file utils.h
 * @brief Diagonal semi-sparse SoA utilities: extraction, truncated products, dot product, unified
 *        `rom_eval`, global layouts, `moving_average`, and `interp1d`. Zero `dhelpl_t`.
 */

#ifndef OTI_DIAGONAL_SOA_UTILS_H
#define OTI_DIAGONAL_SOA_UTILS_H

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     EXTRACTION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_extract_im_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res);
int oarrdss_extract_deriv_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TRUNCATED ALGEBRA     -------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_trunc_matmul_OO_to(ord_t orda, const oarrdss_t* A, ord_t ordb, const oarrdss_t* B,
                               oarrdss_t* res);

int oarrdss_trunc_sub_OO_to(ord_t order, const oarrdss_t* A, const oarrdss_t* B, oarrdss_t* res);

int oarrdss_dot_product_OO_to(const oarrdss_t* A, const oarrdss_t* B, dssotinum_t* res);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ROM EVALUATION     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

/** @brief Evaluates every element at a real perturbation over the array's local bases. */
int oarrdss_rom_eval_to(const oarrdss_t* arr, const coeff_t* deltas, oarrdss_t* res);

/** @brief Evaluates a diagonal scalar at broadcast n-D diagonal SoA deltas into @p res. */
int dssoti_rom_eval_oti_to(const dssotinum_t* num, const bases_t* bases, bases_t nb,
                           const oarrdss_t* const* deltas, ord_t trc_out, oarrdss_t* res);

/** @brief Evaluates an n-D oarrdss_t at one real point into a new retained ndarr_t (Horner). */
int oarrdss_rom_eval_real_1pt_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                                 const coeff_t* deltas, ndarr_t* res);

/** @brief Evaluates an n-D oarrdss_t at broadcast real ndarr_t deltas (BLAS-3 dgemm / Horner). */
int oarrdss_rom_eval_real_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                             const ndarr_t* const* deltas, int32_t mode, ndarr_t* res);

/** @brief Evaluates an n-D oarrdss_t at broadcast diagonal SoA deltas into an oarrdss_t. */
int oarrdss_rom_eval_oti_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                            const oarrdss_t* const* deltas, ord_t trc_out, int32_t mode,
                            oarrdss_t* res);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     GLOBAL LAYOUTS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

int     oarrdss_get_all_ims_to(const oarrdss_t* arr, bases_t nbasis, ord_t order, int derivs,
                               coeff_t* out);
bases_t oarrdss_order_max_base(ord_t p, const oarrdss_t* arr);
int     oarrdss_get_order_im_array_to(ord_t p, const oarrdss_t* arr, ndir_t width, coeff_t* out);
int     oarrdss_add_order_im_array(ord_t p, const coeff_t* in, ndir_t width, oarrdss_t* arr);

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FILTERS & INTERPOLATION     -------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_moving_average_to(const oarrdss_t* arr, uint64_t size, oarrdss_t* res);
int oarrdss_interp1d_o_to(const oarrdss_t* xvals, const oarrdss_t* yvals, const dssotinum_t* x,
                          dssotinum_t* res);
int oarrdss_interp1d_O_to(const oarrdss_t* xvals, const oarrdss_t* yvals, const oarrdss_t* X,
                          oarrdss_t* res);

#endif
