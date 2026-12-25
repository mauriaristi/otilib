
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm3n4_atanh_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_atanh_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_asinh_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_asinh_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_acosh_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_acosh_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_tanh_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_tanh_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_cbrt_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_cbrt_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_sqrt_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_sqrt_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_cosh_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_cosh_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_sinh_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_sinh_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_asin_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_asin_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_acos_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_acos_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_atan_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_atan_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_tan_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_tan_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_cos_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_cos_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_sin_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_sin_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_logb_to(oarrm3n4_t* arr, double base, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_logb_to(&x, base, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_log10_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_log10_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_log_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_log_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_exp_to(oarrm3n4_t* arr, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_exp_to(&x, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n4_pow_to(oarrm3n4_t* arr, double e, oarrm3n4_t* res){

    uint64_t i;
    onumm3n4_t x, r;

    oarrm3n4_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n4_gather(res, i, &r);
        oarrm3n4_gather(arr, i, &x);
        onumm3n4_pow_to(&x, e, &r);
        oarrm3n4_scatter(&r, i, res);

    }

    oarrm3n4_pin(res);

}
// ----------------------------------------------------------------------------------------------------

