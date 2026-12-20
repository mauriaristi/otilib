

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_atanh(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n4_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_asinh(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n4_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_acosh(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n4_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_tanh(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n4_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_cbrt(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n4_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_sqrt(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_cosh(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_sinh(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_asin(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_acos(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_atan(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_tan(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_cos(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_sin(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_logb(oarrm1n4_t* arr, double base){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_log10(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_log(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_exp(oarrm1n4_t* arr){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n4_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n4_t oarrm1n4_pow(oarrm1n4_t* arr, double e){

    oarrm1n4_t res = oarrm1n4_init();

    res = oarrm1n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n4_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

