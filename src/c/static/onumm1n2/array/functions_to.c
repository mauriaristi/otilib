
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm1n2_atanh_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_atanh_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_asinh_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_asinh_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_acosh_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_acosh_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_tanh_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_tanh_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_cbrt_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_cbrt_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_sqrt_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_sqrt_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_cosh_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_cosh_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_sinh_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_sinh_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_asin_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_asin_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_acos_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_acos_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_atan_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_atan_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_tan_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_tan_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_cos_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_cos_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_sin_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_sin_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_logb_to(oarrm1n2_t* arr, double base, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_logb_to(&x, base, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_log10_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_log10_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_log_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_log_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_exp_to(oarrm1n2_t* arr, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_exp_to(&x, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n2_pow_to(oarrm1n2_t* arr, double e, oarrm1n2_t* res){

    uint64_t i;
    onumm1n2_t x, r;

    oarrm1n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n2_gather(res, i, &r);
        oarrm1n2_gather(arr, i, &x);
        onumm1n2_pow_to(&x, e, &r);
        oarrm1n2_scatter(&r, i, res);

    }

    oarrm1n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

