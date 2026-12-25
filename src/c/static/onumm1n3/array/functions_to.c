
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm1n3_atanh_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_atanh_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_asinh_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_asinh_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_acosh_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_acosh_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_tanh_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_tanh_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_cbrt_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_cbrt_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_sqrt_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_sqrt_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_cosh_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_cosh_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_sinh_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_sinh_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_asin_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_asin_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_acos_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_acos_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_atan_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_atan_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_tan_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_tan_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_cos_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_cos_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_sin_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_sin_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_logb_to(oarrm1n3_t* arr, double base, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_logb_to(&x, base, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_log10_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_log10_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_log_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_log_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_exp_to(oarrm1n3_t* arr, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_exp_to(&x, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n3_pow_to(oarrm1n3_t* arr, double e, oarrm1n3_t* res){

    uint64_t i;
    onumm1n3_t x, r;

    oarrm1n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n3_gather(res, i, &r);
        oarrm1n3_gather(arr, i, &x);
        onumm1n3_pow_to(&x, e, &r);
        oarrm1n3_scatter(&r, i, res);

    }

    oarrm1n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

