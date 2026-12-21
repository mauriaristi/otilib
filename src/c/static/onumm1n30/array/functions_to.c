
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm1n30_atanh_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_atanh_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_asinh_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_asinh_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_acosh_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_acosh_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_tanh_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_tanh_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_cbrt_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_cbrt_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_sqrt_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_sqrt_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_cosh_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_cosh_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_sinh_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_sinh_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_asin_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_asin_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_acos_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_acos_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_atan_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_atan_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_tan_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_tan_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_cos_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_cos_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_sin_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_sin_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_logb_to(oarrm1n30_t* arr, double base, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_logb_to(&x, base, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_log10_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_log10_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_log_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_log_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_exp_to(oarrm1n30_t* arr, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_exp_to(&x, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n30_pow_to(oarrm1n30_t* arr, double e, oarrm1n30_t* res){

    uint64_t i;
    onumm1n30_t x, r;

    oarrm1n30_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n30_gather(res, i, &r);
        oarrm1n30_gather(arr, i, &x);
        onumm1n30_pow_to(&x, e, &r);
        oarrm1n30_scatter(&r, i, res);

    }

    oarrm1n30_pin(res);

}
// ----------------------------------------------------------------------------------------------------

