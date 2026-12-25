

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_atanh(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n20_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_asinh(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n20_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_acosh(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n20_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_tanh(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n20_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_cbrt(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n20_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_sqrt(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_cosh(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_sinh(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_asin(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_acos(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_atan(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_tan(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_cos(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_sin(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_logb(oarrm1n20_t* arr, double base){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_log10(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_log(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_exp(oarrm1n20_t* arr){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm1n20_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm1n20_t oarrm1n20_pow(oarrm1n20_t* arr, double e){

    oarrm1n20_t res = oarrm1n20_init();

    res = oarrm1n20_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm1n20_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

