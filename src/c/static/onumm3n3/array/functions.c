

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_atanh(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n3_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_asinh(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n3_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_acosh(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n3_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_tanh(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n3_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_cbrt(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n3_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_sqrt(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_cosh(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_sinh(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_asin(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_acos(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_atan(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_tan(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_cos(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_sin(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_logb(oarrm3n3_t* arr, double base){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_log10(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_log(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_exp(oarrm3n3_t* arr){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n3_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n3_t oarrm3n3_pow(oarrm3n3_t* arr, double e){

    oarrm3n3_t res = oarrm3n3_init();

    res = oarrm3n3_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n3_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

