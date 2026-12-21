
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void oarrm3n2_atanh_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_atanh_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_asinh_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_asinh_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_acosh_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_acosh_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_tanh_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_tanh_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_cbrt_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_cbrt_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_sqrt_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_sqrt_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_cosh_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_cosh_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_sinh_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_sinh_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_asin_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_asin_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_acos_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_acos_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_atan_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_atan_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_tan_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_tan_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_cos_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_cos_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_sin_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_sin_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_logb_to(oarrm3n2_t* arr, double base, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_logb_to(&x, base, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_log10_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_log10_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_log_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_log_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_exp_to(oarrm3n2_t* arr, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_exp_to(&x, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm3n2_pow_to(oarrm3n2_t* arr, double e, oarrm3n2_t* res){

    uint64_t i;
    onumm3n2_t x, r;

    oarrm3n2_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm3n2_gather(res, i, &r);
        oarrm3n2_gather(arr, i, &x);
        onumm3n2_pow_to(&x, e, &r);
        oarrm3n2_scatter(&r, i, res);

    }

    oarrm3n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

