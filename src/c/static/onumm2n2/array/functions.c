

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_atanh(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n2_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_asinh(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n2_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_acosh(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n2_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_tanh(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n2_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_cbrt(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n2_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_sqrt(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_cosh(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_sinh(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_asin(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_acos(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_atan(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_tan(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_cos(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_sin(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_logb(oarrm2n2_t* arr, double base){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_log10(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_log(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_exp(oarrm2n2_t* arr){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n2_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n2_t oarrm2n2_pow(oarrm2n2_t* arr, double e){

    oarrm2n2_t res = oarrm2n2_init();

    res = oarrm2n2_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n2_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

