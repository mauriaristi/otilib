

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_atanh(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n3_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_asinh(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n3_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_acosh(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n3_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_tanh(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n3_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_cbrt(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n3_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_sqrt(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_cosh(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_sinh(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_asin(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_acos(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_atan(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_tan(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_cos(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_sin(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_logb(oarrm1n3_t* arr, double base){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_log10(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_log(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_exp(oarrm1n3_t* arr){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n3_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n3_t oarrm1n3_pow(oarrm1n3_t* arr, double e){

    oarrm1n3_t res = oarrm1n3_init();

    res = oarrm1n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n3_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

