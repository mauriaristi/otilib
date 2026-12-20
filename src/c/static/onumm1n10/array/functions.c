

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_atanh(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n10_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_asinh(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n10_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_acosh(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n10_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_tanh(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n10_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_cbrt(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n10_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_sqrt(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_cosh(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_sinh(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_asin(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_acos(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_atan(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_tan(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_cos(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_sin(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_logb(oarrm1n10_t* arr, double base){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_log10(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_log(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_exp(oarrm1n10_t* arr){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n10_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n10_t oarrm1n10_pow(oarrm1n10_t* arr, double e){

    oarrm1n10_t res = oarrm1n10_init();

    res = oarrm1n10_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n10_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

