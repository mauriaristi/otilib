

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_atanh(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_asinh(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_acosh(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_tanh(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_cbrt(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_sqrt(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_cosh(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_sinh(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_asin(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_acos(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_atan(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_tan(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_cos(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_sin(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_logb(oarrm10n1_t* arr, double base){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_log10(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_log(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_exp(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm10n1_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_pow(oarrm10n1_t* arr, double e){

    oarrm10n1_t res = oarrm10n1_init();

    res = oarrm10n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

