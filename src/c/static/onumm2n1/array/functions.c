

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_atanh(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n1_atanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_asinh(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n1_asinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_acosh(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n1_acosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_tanh(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n1_tanh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_cbrt(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n1_cbrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_sqrt(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_sqrt_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_cosh(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_cosh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_sinh(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_sinh_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_asin(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_asin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_acos(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_acos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_atan(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_atan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_tan(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_tan_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_cos(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_cos_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_sin(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_sin_to(arr, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_logb(oarrm2n1_t* arr, double base){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_log10(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_log10_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_log(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_log_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_exp(oarrm2n1_t* arr){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));
    
    oarrm2n1_exp_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm2n1_t oarrm2n1_pow(oarrm2n1_t* arr, double e){

    oarrm2n1_t res = oarrm2n1_init();

    res = oarrm2n1_zeros(oarr_nrows(arr), oarr_ncols(arr));

    oarrm2n1_pow_to(arr, e, &res);
    
    return res;

}
// ----------------------------------------------------------------------------------------------------

