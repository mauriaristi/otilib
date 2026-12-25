# Real Gauss scalar (fednum_t) and array (fedarr_t) C declarations.
# Included from include/pyoti/c_otilib.pxd right AFTER real_ndarray.pxi (needs ndarr_t).

cdef extern from "oti/oti.h" nogil:

  # From oti/real/scalar/gauss/structures.h

  ctypedef struct fednum_t:
      ndarr_t nd

  uint64_t fednum_nip(const fednum_t* num)
  coeff_t* fednum_data(const fednum_t* num)
  void     fednum_init_empty(fednum_t* num)


  # From oti/real/array/gauss/structures.h

  ctypedef struct fedarr_t:
      ndarr_t nd

  uint64_t fedarr_nip(const fedarr_t* arr)
  uint64_t fedarr_nrows(const fedarr_t* arr)
  uint64_t fedarr_ncols(const fedarr_t* arr)
  uint64_t fedarr_size(const fedarr_t* arr)
  coeff_t* fedarr_data(const fedarr_t* arr)
  void     fedarr_init_empty(fedarr_t* arr)


  # From oti/real/array/gauss/utils.h

  void fedarr_dimCheck_FF_samesize( fedarr_t* arr1, fedarr_t* arr2, fednum_t* res)
  void fedarr_dimCheck_RF_samesize( const ndarr_t* arr1, fedarr_t* arr2, fednum_t* res)
  void fedarr_dimCheck_FF_elementwise( fedarr_t* arr1,  fedarr_t* arr2, fedarr_t* res)
  void fedarr_dimCheck_RF_elementwise( const ndarr_t* arr1, fedarr_t* arr2, fedarr_t* res)
  void fedarr_dimCheck_fF_elementwise( fednum_t* num1,  fedarr_t* arr2, fedarr_t* res)
  void fedarr_dimCheck_Ff_elementwise( fedarr_t* arr1,  fednum_t* num2, fedarr_t* res)
  void fedarr_dimCheck_FF_matmul( fedarr_t* lhs, fedarr_t* rhs, fedarr_t* res)
  void fedarr_dimCheck_RF_matmul( const ndarr_t* lhs, fedarr_t* rhs, fedarr_t* res)
  void fedarr_dimCheck_FR_matmul( fedarr_t* lhs, const ndarr_t* rhs, fedarr_t* res)
  void fedarr_dimCheck_F_squareness( fedarr_t* arr1, fedarr_t* res)
  void fedarr_dimCheck_F_transpose( fedarr_t* arr1, fedarr_t* res)
  void fedarr_dimCheck_FfR_integrate(fedarr_t* arr, fednum_t* num, const ndarr_t* res)


  # From oti/real/array/gauss/algebra.h

  fedarr_t  fedarr_neg(    fedarr_t * arr                )
  void      fedarr_neg_to( fedarr_t * arr, fedarr_t * res)
  fedarr_t  fedarr_sum_FF(   fedarr_t * lhs, fedarr_t * rhs                )
  void      fedarr_sum_FF_to(fedarr_t * lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_sum_fF(    fednum_t* lhs, fedarr_t * rhs                )
  void      fedarr_sum_fF_to( fednum_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_sum_RF(    const ndarr_t* lhs, fedarr_t * rhs                )
  void      fedarr_sum_RF_to( const ndarr_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_sum_rF(     coeff_t  lhs, fedarr_t * rhs                )
  void      fedarr_sum_rF_to(  coeff_t  lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_sub_FF(    fedarr_t * lhs, fedarr_t * rhs                )
  void      fedarr_sub_FF_to( fedarr_t * lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_sub_fF(    fednum_t* lhs, fedarr_t * rhs                 )
  void      fedarr_sub_fF_to( fednum_t* lhs, fedarr_t * rhs, fedarr_t * res )
  fedarr_t  fedarr_sub_Ff(    fedarr_t * lhs, fednum_t* rhs                 )
  void      fedarr_sub_Ff_to( fedarr_t * lhs, fednum_t* rhs, fedarr_t * res )
  fedarr_t  fedarr_sub_RF(    const ndarr_t* lhs, fedarr_t * rhs                )
  void      fedarr_sub_RF_to( const ndarr_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_sub_FR(    fedarr_t * lhs, const ndarr_t* rhs                )
  void      fedarr_sub_FR_to( fedarr_t * lhs, const ndarr_t* rhs, fedarr_t * res)
  fedarr_t  fedarr_sub_rF(      coeff_t  lhs, fedarr_t * rhs                )
  void      fedarr_sub_rF_to(    coeff_t lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_sub_Fr(    fedarr_t * lhs,   coeff_t  rhs                )
  void      fedarr_sub_Fr_to( fedarr_t * lhs,   coeff_t  rhs, fedarr_t * res)
  fedarr_t  fedarr_mul_FF(   fedarr_t * lhs, fedarr_t * rhs                )
  void      fedarr_mul_FF_to(fedarr_t * lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_mul_fF(    fednum_t* lhs, fedarr_t * rhs                )
  void      fedarr_mul_fF_to( fednum_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_mul_RF(    const ndarr_t* lhs, fedarr_t * rhs                )
  void      fedarr_mul_RF_to( const ndarr_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_mul_rF(     coeff_t  lhs, fedarr_t * rhs                )
  void      fedarr_mul_rF_to(  coeff_t  lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_div_FF(    fedarr_t * lhs, fedarr_t * rhs                )
  void      fedarr_div_FF_to( fedarr_t * lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_div_fF(     fednum_t* lhs, fedarr_t * rhs                )
  void      fedarr_div_fF_to(  fednum_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_div_Ff(    fedarr_t* lhs,  fednum_t* rhs                )
  void      fedarr_div_Ff_to( fedarr_t* lhs,  fednum_t* rhs, fedarr_t * res)
  fedarr_t  fedarr_div_RF(    const ndarr_t* lhs, fedarr_t * rhs                )
  void      fedarr_div_RF_to( const ndarr_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_div_FR(    fedarr_t* lhs, const ndarr_t* rhs                )
  void      fedarr_div_FR_to( fedarr_t* lhs, const ndarr_t* rhs, fedarr_t * res)
  fedarr_t  fedarr_div_rF(      coeff_t  lhs, fedarr_t * rhs                )
  void      fedarr_div_rF_to(    coeff_t lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_div_Fr(    fedarr_t* lhs,   coeff_t  rhs                )
  void      fedarr_div_Fr_to( fedarr_t* lhs,   coeff_t  rhs, fedarr_t * res)
  darr_t    fedarr_integrate(    fedarr_t* arr, fednum_t* w              )
  void      fedarr_integrate_to( fedarr_t* arr, fednum_t* w, ndarr_t* res)
  fednum_t  fedarr_dotproduct_FF(    fedarr_t* lhs, fedarr_t * rhs               )
  void      fedarr_dotproduct_FF_to( fedarr_t* lhs, fedarr_t * rhs, fednum_t* res)
  fednum_t  fedarr_dotproduct_RF(    const ndarr_t* lhs, fedarr_t * rhs               )
  void      fedarr_dotproduct_RF_to( const ndarr_t* lhs, fedarr_t * rhs, fednum_t* res)
  fedarr_t  fedarr_matmul_FF(    fedarr_t* lhs, fedarr_t * rhs                )
  void      fedarr_matmul_FF_to( fedarr_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_matmul_RF(    const ndarr_t* lhs, fedarr_t * rhs                )
  void      fedarr_matmul_RF_to( const ndarr_t* lhs, fedarr_t * rhs, fedarr_t * res)
  fedarr_t  fedarr_matmul_FR(    fedarr_t* lhs, const ndarr_t* rhs                )
  void      fedarr_matmul_FR_to( fedarr_t* lhs, const ndarr_t* rhs, fedarr_t * res)
  fednum_t  fedarr_det(   fedarr_t* arr               )
  void      fedarr_det_to(fedarr_t* arr, fednum_t* res)
  fednum_t  fedarr_norm(     fedarr_t* arr               )
  void      fedarr_norm_to(  fedarr_t* arr, fednum_t* res)
  fednum_t  fedarr_pnorm(    fedarr_t* arr, coeff_t p               )
  void      fedarr_pnorm_to( fedarr_t* arr, coeff_t p, fednum_t* res)
  fedarr_t  fedarr_invert(    fedarr_t* arr                )
  void      fedarr_invert_to( fedarr_t* arr, fedarr_t * res)
  fedarr_t  fedarr_transpose(   fedarr_t* arr                )
  void      fedarr_transpose_to(fedarr_t* arr, fedarr_t * res)


  # From oti/real/array/gauss/functions.h

  fedarr_t  fedarr_erf(    fedarr_t* arr               )
  void      fedarr_erf_to( fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_atanh(    fedarr_t* arr               )
  void      fedarr_atanh_to( fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_asinh(    fedarr_t* arr               )
  void      fedarr_asinh_to( fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_acosh(    fedarr_t* arr               )
  void      fedarr_acosh_to( fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_tanh(     fedarr_t* arr               )
  void      fedarr_tanh_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_sinh(     fedarr_t* arr               )
  void      fedarr_sinh_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_cosh(     fedarr_t* arr               )
  void      fedarr_cosh_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_atan(     fedarr_t* arr               )
  void      fedarr_atan_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_asin(     fedarr_t* arr               )
  void      fedarr_asin_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_acos(     fedarr_t* arr               )
  void      fedarr_acos_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_tan(      fedarr_t* arr               )
  void      fedarr_tan_to(   fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_sin(      fedarr_t* arr               )
  void      fedarr_sin_to(   fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_cos(      fedarr_t* arr               )
  void      fedarr_cos_to(   fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_logb(     fedarr_t* arr, double base               )
  void      fedarr_logb_to(  fedarr_t* arr, double base, fedarr_t* res)
  fedarr_t  fedarr_log10(    fedarr_t* arr               )
  void      fedarr_log10_to( fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_log(      fedarr_t* arr               )
  void      fedarr_log_to(   fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_exp(      fedarr_t* arr               )
  void      fedarr_exp_to(   fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_cbrt(     fedarr_t* arr               )
  void      fedarr_cbrt_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_sqrt(     fedarr_t* arr               )
  void      fedarr_sqrt_to(  fedarr_t* arr, fedarr_t* res)
  fedarr_t  fedarr_pow(      fedarr_t* arr, double e               )
  void      fedarr_pow_to(   fedarr_t* arr, double e, fedarr_t* res)


  # From oti/real/array/gauss/base.h

  fedarr_t fedarr_copy(   fedarr_t* src               )
  void     fedarr_copy_to(fedarr_t* src, fedarr_t* res)
  darr_t   fedarr_get_item_k(  fedarr_t* arr, uint64_t k                         )
  fednum_t fedarr_get_item_ij( fedarr_t* arr, uint64_t i, uint64_t j             )
  coeff_t  fedarr_get_item_ijk(fedarr_t* arr, uint64_t i, uint64_t j, uint64_t k )
  void fedarr_get_item_ij_to(  fedarr_t* arr, uint64_t i, uint64_t j, fednum_t* res)
  void fedarr_get_item_k_to(   fedarr_t* arr, uint64_t k, ndarr_t* res)
  void fedarr_get_item_ijk_to( fedarr_t* arr, uint64_t i, uint64_t j, uint64_t k, coeff_t* res)
  fedarr_t fedarr_get_slice(fedarr_t* arr,
                            int64_t starti, int64_t stopi, int64_t stepi,
                            int64_t startj, int64_t stopj, int64_t stepj )
  void     fedarr_get_slice_to(fedarr_t* arr,
                            int64_t starti, int64_t stopi, int64_t stepi,
                            int64_t startj, int64_t stopj, int64_t stepj,
                            fedarr_t* res)
  void fedarr_set_item_ij_r(   coeff_t  elm, uint64_t i, uint64_t j, fedarr_t* res)
  void fedarr_set_item_ij_f(  fednum_t* elm, uint64_t i, uint64_t j, fedarr_t* res)
  void fedarr_set_item_k_r(    coeff_t  elm, uint64_t k, fedarr_t* res)
  void fedarr_set_item_k_R( const ndarr_t* elm, uint64_t k, fedarr_t* res)
  void fedarr_set_item_ijk_r(   coeff_t  elm, uint64_t i, uint64_t j, uint64_t k, fedarr_t* res)
  void fedarr_set_slice_r( coeff_t val,
                           int64_t starti, int64_t stopi, int64_t stepi,
                           int64_t startj, int64_t stopj, int64_t stepj,
                            fedarr_t* res)
  void fedarr_set_slice_f( fednum_t* val,
                           int64_t starti, int64_t stopi, int64_t stepi,
                           int64_t startj, int64_t stopj, int64_t stepj,
                            fedarr_t* res)
  void fedarr_set_slice_R( const ndarr_t* val,
                           int64_t starti, int64_t stopi, int64_t stepi,
                           int64_t startj, int64_t stopj, int64_t stepj,
                            fedarr_t* res)
  void fedarr_set_slice_F( fedarr_t* val,
                           int64_t starti, int64_t stopi, int64_t stepi,
                           int64_t startj, int64_t stopj, int64_t stepj,
                            fedarr_t* res)
  void fedarr_set_all_r(   coeff_t  num, fedarr_t* arr )
  void fedarr_set_all_f(  fednum_t* num, fedarr_t* arr )
  void fedarr_set_r(    coeff_t src, fedarr_t* res )
  void fedarr_set_f(  fednum_t* src, fedarr_t* res )
  void fedarr_set_R( const ndarr_t* src, fedarr_t* res )
  void fedarr_set_F(  fedarr_t* src, fedarr_t* res )
  fedarr_t fedarr_eye( uint64_t size, uint64_t nip )
  fedarr_t fedarr_zeros( uint64_t nrows, uint64_t ncols, uint64_t nIntPts )
  fedarr_t fedarr_ones( uint64_t nrows, uint64_t ncols, uint64_t nip )
  fedarr_t fedarr_createEmpty( uint64_t nrows, uint64_t ncols, uint64_t nIntPts )
  void fedarr_free(fedarr_t* arr)
  fedarr_t fedarr_init()


  # From oti/real/scalar/gauss/utils.h

  void fednum_dimCheck(fednum_t* num1,fednum_t* num2)


  # From oti/real/scalar/gauss/algebra.h

  fednum_t fednum_neg(   fednum_t* num               )
  void     fednum_neg_to(fednum_t* num, fednum_t* res)
  fednum_t fednum_sum_ff(   fednum_t* lhs, fednum_t* rhs               )
  void     fednum_sum_ff_to(fednum_t* lhs, fednum_t* rhs, fednum_t* res)
  fednum_t fednum_sum_rf(     coeff_t lhs, fednum_t* rhs               )
  void     fednum_sum_rf_to(  coeff_t lhs, fednum_t* rhs, fednum_t* res)
  fednum_t fednum_sub_ff(     fednum_t* lhs,  fednum_t* rhs               )
  void     fednum_sub_ff_to(  fednum_t* lhs,  fednum_t* rhs, fednum_t* res)
  fednum_t fednum_sub_rf(       coeff_t lhs,  fednum_t* rhs               )
  void     fednum_sub_rf_to(    coeff_t lhs,  fednum_t* rhs, fednum_t* res)
  fednum_t fednum_sub_fr(     fednum_t* lhs,    coeff_t rhs               )
  void     fednum_sub_fr_to(  fednum_t* lhs,    coeff_t rhs, fednum_t* res)
  fednum_t fednum_mul_ff(   fednum_t* lhs, fednum_t* rhs               )
  void     fednum_mul_ff_to(fednum_t* lhs, fednum_t* rhs, fednum_t* res)
  fednum_t fednum_mul_rf(     coeff_t lhs, fednum_t* rhs               )
  void     fednum_mul_rf_to(  coeff_t lhs, fednum_t* rhs, fednum_t* res)
  fednum_t fednum_div_ff(     fednum_t* lhs,  fednum_t* rhs               )
  void     fednum_div_ff_to(  fednum_t* lhs,  fednum_t* rhs, fednum_t* res)
  fednum_t fednum_div_rf(       coeff_t lhs,  fednum_t* rhs               )
  void     fednum_div_rf_to(    coeff_t lhs,  fednum_t* rhs, fednum_t* res)
  fednum_t fednum_div_fr(     fednum_t* lhs,    coeff_t rhs               )
  void     fednum_div_fr_to(  fednum_t* lhs,    coeff_t rhs, fednum_t* res)


  # From oti/real/scalar/gauss/functions.h

  fednum_t fednum_erf(    fednum_t* num                )
  void     fednum_erf_to( fednum_t* num, fednum_t* res )
  fednum_t fednum_atanh(    fednum_t* num                )
  void     fednum_atanh_to( fednum_t* num, fednum_t* res )
  fednum_t fednum_asinh(    fednum_t* num                )
  void     fednum_asinh_to( fednum_t* num, fednum_t* res )
  fednum_t fednum_acosh(    fednum_t* num                )
  void     fednum_acosh_to( fednum_t* num, fednum_t* res )
  fednum_t fednum_tanh(     fednum_t* num                )
  void     fednum_tanh_to(  fednum_t* num, fednum_t* res )
  fednum_t fednum_cosh(     fednum_t* num                )
  void     fednum_cosh_to(  fednum_t* num, fednum_t* res )
  fednum_t fednum_sinh(     fednum_t* num                )
  void     fednum_sinh_to(  fednum_t* num, fednum_t* res )
  fednum_t fednum_asin(     fednum_t* num                )
  void     fednum_asin_to(  fednum_t* num, fednum_t* res )
  fednum_t fednum_acos(     fednum_t* num                )
  void     fednum_acos_to(  fednum_t* num, fednum_t* res )
  fednum_t fednum_atan(     fednum_t* num                )
  void     fednum_atan_to(  fednum_t* num, fednum_t* res )
  fednum_t fednum_tan(      fednum_t* num                )
  void     fednum_tan_to(   fednum_t* num, fednum_t* res )
  fednum_t fednum_cos(      fednum_t* num                )
  void     fednum_cos_to(   fednum_t* num, fednum_t* res )
  fednum_t fednum_sin(      fednum_t* num                )
  void     fednum_sin_to(   fednum_t* num, fednum_t* res )
  fednum_t fednum_logb(     fednum_t* num, double base                )
  void     fednum_logb_to(  fednum_t* num, double base, fednum_t* res )
  fednum_t fednum_log10(    fednum_t* num                             )
  void     fednum_log10_to( fednum_t* num, fednum_t* res              )
  fednum_t fednum_log(      fednum_t* num                             )
  void     fednum_log_to(   fednum_t* num, fednum_t* res              )
  fednum_t fednum_exp(      fednum_t* num                             )
  void     fednum_exp_to(   fednum_t* num, fednum_t* res              )
  fednum_t fednum_cbrt(     fednum_t* num                          )
  void     fednum_cbrt_to(  fednum_t* num, fednum_t* res           )
  fednum_t fednum_sqrt(     fednum_t* num                          )
  void     fednum_sqrt_to(  fednum_t* num, fednum_t* res           )
  fednum_t fednum_pow(      fednum_t* num, double e                )
  void     fednum_pow_to(   fednum_t* num, double e, fednum_t* res )
  coeff_t  fednum_integrate(       fednum_t* num, fednum_t* w                 )
  void     fednum_integrate_to(    fednum_t* num, fednum_t* w, coeff_t  * res )
  coeff_t  fednum_integrate_f(     fednum_t* num, fednum_t* w                 )
  void     fednum_integrate_f_to(  fednum_t* num, fednum_t* w, coeff_t  * res )
  coeff_t  fednum_integrate_r(       coeff_t num, fednum_t* w                 )
  void     fednum_integrate_r_to(    coeff_t num, fednum_t* w, coeff_t  * res )


  # From oti/real/scalar/gauss/base.h

  fednum_t fednum_copy(    fednum_t* src               )
  void     fednum_copy_to( fednum_t* src, fednum_t* dst)
  void     fednum_set_r(    coeff_t num, fednum_t* res)
  void     fednum_set_f(  fednum_t* num, fednum_t* res)
  void     fednum_set_item_k_r(   coeff_t  num, uint64_t k, fednum_t* res)
  coeff_t  fednum_get_item_k(   fednum_t* num, uint64_t k              )
  void     fednum_get_item_k_to(fednum_t* num, uint64_t k, coeff_t* res)
  fednum_t fednum_zeros(uint64_t nIntPts)
  fednum_t fednum_createEmpty(uint64_t nIntPts)
  fednum_t fednum_empty_like(fednum_t* arr)
  void     fednum_free(fednum_t* num)
  fednum_t fednum_init()
