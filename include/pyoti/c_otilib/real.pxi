
cdef extern from "oti/oti.h" nogil:
  # From oti/real/array/structures.h

  ctypedef struct darr_t: # {
      coeff_t*      p_data;
      uint64_t       nrows;
      uint64_t       ncols;
      uint64_t        size;
  # } darr_t;


  # =========================================================================================
  # Note: fednum_t / fedarr_t and fednum_* / fedarr_* live in real_gauss.pxi (after real_ndarray.pxi).

  # From oti/real/derivatives.h

  void der_r_erf(coeff_t x,  ord_t order, coeff_t* derivs);
  void der_r_atan2(coeff_t x, coeff_t y, ord_t order, coeff_t* derivs);
  void der_r_logb(coeff_t x, coeff_t base, ord_t order, coeff_t* derivs);
  void der_r_log10(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_atanh(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_asinh(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_acosh(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_tanh(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_sqrt(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_cosh(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_sinh(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_asin(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_acos(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_atan(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_tan(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_cos(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_sin(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_log(coeff_t x , ord_t order, coeff_t* derivs);
  void der_r_exp(coeff_t x, ord_t order, coeff_t* derivs);
  void der_r_pow(coeff_t x, coeff_t e, ord_t order, coeff_t* derivs);


  # From oti/real/array/utils.h

  int64_t get_slice_size(int64_t start, int64_t stop, int64_t step);
  void darr_set_slice_R( darr_t* arr, int64_t starti, int64_t stopi, int64_t stepi,
                         int64_t startj, int64_t stopj, int64_t stepj, darr_t* res   );
  void darr_set_slice_r( coeff_t val, int64_t starti, int64_t stopi, int64_t stepi,
                          int64_t startj, int64_t stopj, int64_t stepj,darr_t* res   );
  void darr_dimCheck_RR_samesize(darr_t* lhs, darr_t* rhs);
  void darr_dimCheck_RR_elementwise(darr_t* lhs, darr_t* rhs, darr_t* res);
  void darr_dimCheck_RR_matmul( darr_t* lhs, darr_t* rhs, darr_t* res);
  void darr_dimCheck_R_squareness( darr_t* lhs, darr_t* res);
  void darr_dimCheck_R_transpose( darr_t* lhs, darr_t* res);


  # From oti/real/array/algebra.h

  darr_t darr_neg(    darr_t* arr              );
  void   darr_neg_to( darr_t* arr, darr_t* res );
  darr_t darr_abs(    darr_t* arr              );
  void   darr_abs_to( darr_t* arr, darr_t* res );
  darr_t darr_div_RR(    darr_t* lhs, darr_t* rhs              );
  darr_t darr_div_Rr(    darr_t* lhs, coeff_t rhs              );
  darr_t darr_div_rR(    coeff_t lhs, darr_t* rhs              );
  void   darr_div_RR_to( darr_t* lhs, darr_t* rhs, darr_t* res );
  void   darr_div_Rr_to( darr_t* lhs, coeff_t rhs, darr_t* res );
  void   darr_div_rR_to( coeff_t lhs, darr_t* rhs, darr_t* res );
  darr_t darr_mul_RR(    darr_t* lhs, darr_t* rhs              );
  void   darr_mul_RR_to( darr_t* lhs, darr_t* rhs, darr_t* res );
  darr_t darr_mul_rR(    coeff_t lhs, darr_t* rhs              );
  void   darr_mul_rR_to( coeff_t lhs, darr_t* rhs, darr_t* res );
  darr_t darr_mul_Rr(    darr_t* lhs, coeff_t rhs              );
  void   darr_mul_Rr_to( darr_t* lhs, coeff_t rhs, darr_t* res );
  void darr_mul_and_selfsum_RR_to( darr_t* lhs, darr_t* rhs, darr_t* res);
  void darr_mul_and_selfsum_rR_to( coeff_t lhs, darr_t* rhs, darr_t* res);
  void darr_mul_and_selfsum_Rr_to( darr_t* lhs, coeff_t rhs, darr_t* res);
  darr_t darr_sub_RR(    darr_t* lhs, darr_t* rhs             );
  void   darr_sub_RR_to( darr_t* lhs, darr_t* rhs, darr_t* res);
  darr_t darr_sub_Rr(darr_t* lhs, coeff_t rhs);
  darr_t darr_sub_rR(coeff_t lhs, darr_t* rhs);
  void darr_sub_Rr_to(darr_t* lhs, coeff_t rhs, darr_t* res);
  void darr_sub_rR_to(coeff_t lhs, darr_t* rhs, darr_t* res);
  darr_t darr_sum_RR(    darr_t* lhs, darr_t* rhs              );
  void   darr_sum_RR_to( darr_t* lhs, darr_t* rhs, darr_t* res );
  darr_t darr_sum_rR(    coeff_t lhs, darr_t* rhs              );
  void   darr_sum_rR_to( coeff_t lhs, darr_t* rhs, darr_t* res );
  darr_t darr_sum_Rr(    darr_t* lhs, coeff_t rhs              );
  void   darr_sum_Rr_to( darr_t* lhs, coeff_t rhs, darr_t* res );
  coeff_t darr_dotproduct_RR(    darr_t* lhs, darr_t* rh              );
  void    darr_dotproduct_RR_to( darr_t* lhs, darr_t* rh, coeff_t* res);
  void darr_matmul_and_selfsum_RR_to(darr_t* lhs, darr_t* rhs, darr_t* res );
  darr_t darr_matmul(    darr_t* lhs, darr_t* rhs               );
  void   darr_matmul_to( darr_t* lhs, darr_t* rhs, darr_t* res );
  darr_t darr_matmul_RR(    darr_t* lhs, darr_t* rhs               );
  void   darr_matmul_RR_to( darr_t* lhs, darr_t* rhs, darr_t* res );
  darr_t darr_transpose(    darr_t* arr             );
  void   darr_transpose_to( darr_t* arr, darr_t* res);
  darr_t darr_invert(    darr_t* arr             );
  void   darr_invert_to( darr_t* arr, darr_t* res);
  coeff_t darr_det( darr_t* arr );
  coeff_t darr_pnorm( darr_t* arr, coeff_t p );
  coeff_t darr_norm(  darr_t* arr );
  void darr_pnorm_to( darr_t* arr1, coeff_t p, coeff_t* res );
  void darr_norm_to( darr_t* arr1, coeff_t* res );
  void darr_self_neg(  darr_t* res);
  void darr_self_sum_R( darr_t* rhs, darr_t* res );
  void darr_self_sum_r( coeff_t rhs, darr_t* res );
  void darr_self_sub_R(darr_t* rhs, darr_t* res);
  void darr_self_sub_r(coeff_t rhs, darr_t* res);
  void darr_self_mul_R( darr_t* rhs, darr_t* res );
  void darr_self_mul_r( coeff_t rhs, darr_t* res );
  darr_t darr_gem_RR(   darr_t* arr1, darr_t* arr2, darr_t* arr3             );
  darr_t darr_gem_rR(   coeff_t arr1, darr_t* arr2, darr_t* arr3             );
  void   darr_gem_RR_to(darr_t* arr1, darr_t* arr2, darr_t* arr3, darr_t* res);
  void   darr_gem_rR_to(coeff_t arr1, darr_t* arr2, darr_t* arr3, darr_t* res);


  # From oti/real/array/functions.h

  darr_t darr_erf(darr_t* arr);
  void   darr_erf_to(darr_t* arr, darr_t* res);
  darr_t darr_atanh(darr_t* arr);
  void   darr_atanh_to(darr_t* arr, darr_t* res);
  darr_t darr_asinh(darr_t* arr);
  void   darr_asinh_to(darr_t* arr, darr_t* res);
  darr_t darr_acosh(darr_t* arr);
  void   darr_acosh_to(darr_t* arr, darr_t* res);
  darr_t darr_tanh(darr_t* arr);
  void   darr_tanh_to(darr_t* arr, darr_t* res);
  darr_t darr_cbrt(darr_t* arr);
  void darr_cbrt_to(darr_t* arr, darr_t* res);
  darr_t darr_sqrt(darr_t* arr);
  void   darr_sqrt_to(darr_t* arr, darr_t* res);
  darr_t darr_cosh(darr_t* arr);
  void   darr_cosh_to(darr_t* arr, darr_t* res);
  darr_t darr_sinh(darr_t* arr);
  void   darr_sinh_to(darr_t* arr, darr_t* res);
  darr_t darr_asin(darr_t* arr);
  void   darr_asin_to(darr_t* arr, darr_t* res);
  darr_t darr_acos(darr_t* arr);
  void   darr_acos_to(darr_t* arr, darr_t* res);
  darr_t darr_atan(darr_t* arr);
  void   darr_atan_to(darr_t* arr, darr_t* res);
  darr_t darr_tan(darr_t* arr);
  void   darr_tan_to(darr_t* arr, darr_t* res);
  darr_t darr_cos(darr_t* arr);
  void   darr_cos_to(darr_t* arr, darr_t* res);
  darr_t darr_sin(darr_t* arr );
  void   darr_sin_to(darr_t* arr, darr_t* res);
  darr_t darr_logb(darr_t* arr, double base);
  void   darr_logb_to(darr_t* arr, double base, darr_t* res);
  darr_t darr_log10(darr_t* arr);
  void   darr_log10_to(darr_t* arr, darr_t* res);
  darr_t darr_log(darr_t* arr);
  void   darr_log_to(darr_t* arr, darr_t* res);
  darr_t darr_exp(darr_t* arr);
  void   darr_exp_to(darr_t* arr, darr_t* res);
  darr_t darr_pow(darr_t* arr, double e);
  void   darr_pow_to(darr_t* arr, double e, darr_t* res);


  # From oti/real/array/base.h

  void darr_set_all(   coeff_t num, darr_t* arr);
  void darr_set_all_r( coeff_t num, darr_t* arr);
  coeff_t darr_get_item_i(  darr_t* arr, uint64_t i             );
  coeff_t darr_get_item_ij( darr_t* arr, uint64_t i, uint64_t j );
  void darr_get_item_ij_to( darr_t* arr, uint64_t i, uint64_t j, coeff_t* res );
  void darr_get_item_i_to(  darr_t* arr, uint64_t i,             coeff_t* res );
  darr_t darr_get_slice(    darr_t* arr,
                            int64_t starti, int64_t stopi, int64_t stepi,
                            int64_t startj, int64_t stopj, int64_t stepj  );
  void   darr_get_slice_to( darr_t* arr,
                            int64_t starti, int64_t stopi, int64_t stepi,
                            int64_t startj, int64_t stopj, int64_t stepj,
                            darr_t* res);
  void darr_set_item_i(    coeff_t num, uint64_t i,             darr_t* arr );
  void darr_set_item_i_r(  coeff_t num, uint64_t i,             darr_t* arr );
  void darr_set_item_ij(   coeff_t num, uint64_t i, uint64_t j, darr_t* arr );
  void darr_set_item_ij_r( coeff_t num, uint64_t i, uint64_t j, darr_t* arr );
  darr_t darr_copy(    darr_t* arr              );
  void   darr_copy_to( darr_t* src, darr_t* dst );
  uint64_t darr_getSize(darr_t* arr);
  darr_t darr_ones( uint64_t nrows, uint64_t ncols);
  darr_t darr_zeros( uint64_t nrows, uint64_t ncols);
  darr_t darr_eye( uint64_t size);
  void darr_free(darr_t* arr);
  darr_t darr_createEmpty( uint64_t nrows, uint64_t ncols);
  darr_t darr_init();
