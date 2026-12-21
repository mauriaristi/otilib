

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_atanh(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n4_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_asinh(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n4_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_acosh(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n4_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_tanh(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n4_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_cbrt(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n4_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_sqrt(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_cosh(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_sinh(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_asin(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_acos(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_atan(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_tan(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_cos(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_sin(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_logb(oarrm3n4_t* arr, double base){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_log10(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_log(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_exp(oarrm3n4_t* arr){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n4_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n4_t oarrm3n4_pow(oarrm3n4_t* arr, double e){

    oarrm3n4_t res = oarrm3n4_init();

    res = oarrm3n4_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n4_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

