
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm10n1_atanh_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_atanh_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_asinh_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_asinh_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_acosh_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_acosh_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_tanh_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_tanh_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_cbrt_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_cbrt_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_sqrt_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_sqrt_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_cosh_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_cosh_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_sinh_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_sinh_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_asin_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_asin_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_acos_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_acos_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_atan_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_atan_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_tan_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_tan_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_cos_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_cos_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_sin_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_sin_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_logb_to(oarrm10n1_t* arr, double base, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_logb_to(&x, base, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_log10_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_log10_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_log_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_log_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_exp_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_exp_to(&x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_pow_to(oarrm10n1_t* arr, double e, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_pow_to(&x, e, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

