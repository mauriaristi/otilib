

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_atanh(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n2_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_asinh(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n2_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_acosh(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n2_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_tanh(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n2_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_cbrt(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n2_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_sqrt(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_cosh(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_sinh(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_asin(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_acos(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_atan(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_tan(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_cos(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_sin(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_logb(oarrm3n2_t* arr, double base){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_log10(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_log(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_exp(oarrm3n2_t* arr){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm3n2_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm3n2_t oarrm3n2_pow(oarrm3n2_t* arr, double e){

    oarrm3n2_t res = oarrm3n2_init();

    res = oarrm3n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm3n2_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

