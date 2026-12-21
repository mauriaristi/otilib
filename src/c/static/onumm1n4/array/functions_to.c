
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm1n4_atanh_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_atanh_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_asinh_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_asinh_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_acosh_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_acosh_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_tanh_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_tanh_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_cbrt_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_cbrt_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_sqrt_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_sqrt_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_cosh_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_cosh_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_sinh_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_sinh_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_asin_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_asin_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_acos_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_acos_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_atan_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_atan_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_tan_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_tan_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_cos_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_cos_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_sin_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_sin_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_logb_to(oarrm1n4_t* arr, double base, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_logb_to(&x, base, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_log10_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_log10_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_log_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_log_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_exp_to(oarrm1n4_t* arr, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_exp_to(&x, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n4_pow_to(oarrm1n4_t* arr, double e, oarrm1n4_t* res){

    uint64_t i;
    onumm1n4_t x, r;

    oarrm1n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n4_gather(res, i, &r);
        oarrm1n4_gather(arr, i, &x);
        onumm1n4_pow_to(&x, e, &r);
        oarrm1n4_scatter(&r, i, res);

    }

    oarrm1n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

