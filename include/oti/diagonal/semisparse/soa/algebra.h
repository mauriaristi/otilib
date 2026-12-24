/**
 * @file algebra.h
 * @brief Diagonal semi-sparse SoA kernels, elementwise arithmetic, elementary functions
 *        (tiled element-innermost SIMD + deterministic 2-D parallelism), matrix products,
 *        transpose, and tensor contractions.
 */

#ifndef OTI_DIAGONAL_SOA_ALGEBRA_H
#define OTI_DIAGONAL_SOA_ALGEBRA_H

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     KERNELS     -----------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Block kernels
 * @{
 */

/**
 * @brief Elementwise diagonal block product accumulated over an order window, for e in [e0, e1).
 */
void oarrdss_kernel_mul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                            ord_t bhi, bases_t k, ord_t trc, uint64_t m, uint64_t e0, uint64_t e1,
                            coeff_t* R);

/**
 * @brief Matrix diagonal block product accumulated over an order window (zero cross-terms).
 *
 * Uses one batched oti_dgemm for s == 0, t > 0 when k * ncols fits LAPACK int.
 */
int oarrdss_kernel_matmul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                              ord_t bhi, bases_t k, ord_t trc, uint64_t nrows, uint64_t ninner,
                              uint64_t ncols, coeff_t alpha, coeff_t* R);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ELEMENTWISE     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Elementwise arithmetic (aliasing safe, 2-D parallelized)
 * @{
 */

/** @brief Elementwise `res = arr1 + arr2`. */
int oarrdss_sum_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res);
/** @brief Elementwise `res = num + arr1`. */
int oarrdss_sum_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Elementwise `res = val + arr1`. */
int oarrdss_sum_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res);

/** @brief Elementwise `res = arr1 - arr2`. */
int oarrdss_sub_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res);
/** @brief Elementwise `res = num - arr1`. */
int oarrdss_sub_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Elementwise `res = val - arr1`. */
int oarrdss_sub_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Elementwise `res = arr1 - num`. */
int oarrdss_sub_Oo_to(const oarrdss_t* arr1, const dssotinum_t* num, oarrdss_t* res);
/** @brief Elementwise `res = arr1 - val`. */
int oarrdss_sub_Or_to(const oarrdss_t* arr1, coeff_t val, oarrdss_t* res);

/** @brief Elementwise `res = arr1 * arr2`. */
int oarrdss_mul_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res);
/** @brief Elementwise `res = num * arr1`. */
int oarrdss_mul_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Elementwise `res = val * arr1`. */
int oarrdss_mul_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res);

/** @brief Elementwise `res = arr1 / arr2`. */
int oarrdss_div_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res);
/** @brief Elementwise `res = num / arr1`. */
int oarrdss_div_oO_to(const dssotinum_t* num, const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Elementwise `res = val / arr1`. */
int oarrdss_div_rO_to(coeff_t val, const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Elementwise `res = arr1 / num`. */
int oarrdss_div_Oo_to(const oarrdss_t* arr1, const dssotinum_t* num, oarrdss_t* res);
/** @brief Elementwise `res = arr1 / val`. */
int oarrdss_div_Or_to(const oarrdss_t* arr1, coeff_t val, oarrdss_t* res);

/** @brief Elementwise `res = -arr1`. */
int oarrdss_neg_to(const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Elementwise `res = |arr1|` (sign taken from real part). */
int oarrdss_abs_to(const oarrdss_t* arr1, oarrdss_t* res);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FUNCTIONS     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Elementwise elementary functions (tiled SIMD, 2-D parallelized)
 * @{
 */

/**
 * @brief Evaluates f(arr1) from per-element Taylor coefficients taylor[p * size + e] = f^(p)(re)/p!.
 */
int oarrdss_feval_taylor_to(const coeff_t* taylor, const oarrdss_t* arr1, oarrdss_t* res);

/**
 * @brief Evaluates f(arr1) from per-element derivatives derivs[p * size + e] = f^(p)(re).
 */
int oarrdss_feval_to(const coeff_t* derivs, const oarrdss_t* arr1, oarrdss_t* res);

int oarrdss_exp_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_log_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_log10_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_logb_to(const oarrdss_t* arr1, coeff_t base, oarrdss_t* res);
int oarrdss_sqrt_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_cbrt_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_sin_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_cos_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_sincos_to(const oarrdss_t* arr1, oarrdss_t* s_res, oarrdss_t* c_res);
int oarrdss_tan_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_asin_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_acos_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_atan_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_sinh_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_cosh_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_sinhcosh_to(const oarrdss_t* arr1, oarrdss_t* s_res, oarrdss_t* c_res);
int oarrdss_tanh_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_asinh_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_acosh_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_atanh_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_erf_to(const oarrdss_t* arr1, oarrdss_t* res);
int oarrdss_pow_to(const oarrdss_t* arr1, coeff_t e, oarrdss_t* res);

/** @} */

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     MATRIX & TENSOR PRODUCTS     ------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @name Matrix and tensor products
 * @{
 */

/**
 * @brief Matrix product `res = arr1 @ arr2` (supports 2-D and stacked n-D).
 *
 * Stacked products run their matrices in parallel. One 2-D product runs its bases in parallel on the
 * threads of the default context (OpenMP: OMP_NUM_THREADS) when an estimate says it is faster than the
 * threads of BLAS (the last digits could differ with OpenBLAS on x86). A program that calls it from
 * several threads of its own (not OpenMP) should set OMP_NUM_THREADS=1, or each call starts its own team.
 */
int oarrdss_matmul_OO_to(const oarrdss_t* arr1, const oarrdss_t* arr2, oarrdss_t* res);
/** @brief Transposed copy of @p arr1 (reverses axes). */
int oarrdss_transpose_to(const oarrdss_t* arr1, oarrdss_t* res);
/** @brief Generalized tensor contraction over @p naxes pairs `(axes_a[i], axes_b[i])`. */
int oarrdss_tensordot_to(const oarrdss_t* A, const oarrdss_t* B, int32_t naxes,
                         const int32_t* axes_a, const int32_t* axes_b, oarrdss_t* res);
/** @brief Kronecker product `res = A ⊗ B`. */
int oarrdss_kron_to(const oarrdss_t* A, const oarrdss_t* B, oarrdss_t* res);

/** @} */

#endif
