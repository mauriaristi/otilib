

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_atanh(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n4_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_asinh(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n4_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_acosh(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n4_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_tanh(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n4_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_cbrt(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n4_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_sqrt(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_cosh(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_sinh(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_asin(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_acos(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_atan(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_tan(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_cos(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_sin(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_logb(oarrm2n4_t* arr, double base){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_log10(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_log(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_exp(oarrm2n4_t* arr){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n4_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n4_t oarrm2n4_pow(oarrm2n4_t* arr, double e){

    oarrm2n4_t res = oarrm2n4_init();

    res = oarrm2n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n4_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

