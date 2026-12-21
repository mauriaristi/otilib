
// Elementwise functions: each element is gathered, evaluated by the static scalar function and
// scattered (the same values as the static scalar; the 1.x Fortran calls of m1-3 n1-4 are gone).

// ****************************************************************************************************
void {arr_func}_atanh_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_atanh_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_asinh_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_asinh_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_acosh_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_acosh_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_tanh_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_tanh_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_cbrt_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_cbrt_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sqrt_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_sqrt_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_cosh_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_cosh_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sinh_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_sinh_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_asin_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_asin_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_acos_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_acos_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_atan_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_atan_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_tan_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_tan_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_cos_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_cos_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sin_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_sin_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_logb_to({arr_type}* arr, double base, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_logb_to(&x, base, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_log10_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_log10_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_log_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_log_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_exp_to({arr_type}* arr, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_exp_to(&x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_pow_to({arr_type}* arr, double e, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    {arr_func}_dimCheck_OO_elementwise(arr, arr, res);

    for( i = 0; i < oarr_size(arr); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr, i, &x);
        {num_func}_pow_to(&x, e, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

