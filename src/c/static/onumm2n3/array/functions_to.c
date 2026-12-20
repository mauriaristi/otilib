
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm2n3_atanh_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_atanh_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_asinh_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_asinh_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_acosh_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_acosh_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_tanh_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_tanh_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_cbrt_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_cbrt_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_sqrt_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_sqrt_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_cosh_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_cosh_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_sinh_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_sinh_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_asin_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_asin_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_acos_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_acos_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_atan_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_atan_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_tan_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_tan_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_cos_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_cos_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_sin_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_sin_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_logb_to(oarrm2n3_t* arr, double base, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_logb_to(&x, base, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_log10_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_log10_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_log_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_log_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_exp_to(oarrm2n3_t* arr, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_exp_to(&x, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm2n3_pow_to(oarrm2n3_t* arr, double e, oarrm2n3_t* res){

    uint64_t i;
    onumm2n3_t x, r;

    oarrm2n3_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm2n3_gather(res, i, &r);
        oarrm2n3_gather(arr, i, &x);
        onumm2n3_pow_to(&x, e, &r);
        oarrm2n3_scatter(&r, i, res);

    }

    oarrm2n3_pin(res);

}
// ----------------------------------------------------------------------------------------------------

