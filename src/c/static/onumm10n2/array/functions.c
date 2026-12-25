

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_atanh(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n2_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_asinh(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n2_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_acosh(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n2_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_tanh(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n2_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_cbrt(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n2_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_sqrt(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_cosh(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_sinh(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_asin(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_acos(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_atan(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_tan(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_cos(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_sin(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_logb(oarrm10n2_t* arr, double base){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_log10(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_log(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_exp(oarrm10n2_t* arr){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n2_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n2_t oarrm10n2_pow(oarrm10n2_t* arr, double e){

    oarrm10n2_t res = oarrm10n2_init();

    res = oarrm10n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n2_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

