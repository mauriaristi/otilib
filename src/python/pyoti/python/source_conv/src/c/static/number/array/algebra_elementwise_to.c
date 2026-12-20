
// Elementwise array algebra. Additions, subtractions, negation and real scalings are block loops
// (each block of the result is the same operation on the same blocks of the operands: the per-field
// operation of the static scalar). Products run the generated block kernels (array/kernels.c).
// Divisions gather each element and call the static scalar division.

// 1. Elementwise operations.
// 1.1. Negation.
// ****************************************************************************************************
void {arr_func}_neg_to({arr_type}* arr, {arr_type}* res){{

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check first dimensions.
    {arr_func}_dimCheck_OO_elementwise(arr,arr,res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr) + d * oarr_bstride(arr);
        coeff_t* pr       = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){{
            pr[e] = -pa[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 1.2. Addition.
// ****************************************************************************************************
void {arr_func}_sum_OO_to({arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr2,res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        const coeff_t* pb = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr       = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){{
            pr[e] = pa[e] + pb[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sum_RO_to(darr_t* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check inputs:
    {arr_func}_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr2, i, &x);
        {num_func}_sum_ro_to(arr1->p_data[{arr_func}_darr_at(arr2, arr1, i)], &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sum_oO_to({num_type}* num, {arr_type}* arr1, {arr_type}* res){{

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){{
            pr[e] = v + pa[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sum_rO_to(coeff_t num, {arr_type}* arr1, {arr_type}* res){{

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){{
        pr[e] = num + pa[e];
    }}

    for (d = 1; d < {module_name_upper}_NBLOCKS; d++){{

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        if (pr != pa && n > 0){{
            memcpy(pr, pa, n * sizeof(coeff_t));
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_trunc_sum_OO_to(ord_t order, {arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, y, r;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr1, i, &x);
        {arr_func}_gather(arr2, i, &y);
        {num_func}_trunc_sum_oo_to(order, &x, &y, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 1.3. Subtraction.
// ****************************************************************************************************
void {arr_func}_sub_OO_to( {arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr2, res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        const coeff_t* pb = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr       = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){{
            pr[e] = pa[e] - pb[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sub_OR_to( {arr_type}* arr1, darr_t* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check inputs:
    {arr_func}_dimCheck_RO_elementwise(arr2,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr1, i, &x);
        {num_func}_sub_or_to(&x, arr2->p_data[{arr_func}_darr_at(arr1, arr2, i)], &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sub_RO_to( darr_t* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check inputs:
    {arr_func}_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr2, i, &x);
        {num_func}_sub_ro_to(arr1->p_data[{arr_func}_darr_at(arr2, arr1, i)], &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sub_Oo_to( {arr_type}* arr1, {num_type}* num, {arr_type}* res){{

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){{
            pr[e] = pa[e] - v;
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sub_oO_to( {num_type}* num, {arr_type}* arr1, {arr_type}* res){{

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){{
            pr[e] = v - pa[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sub_Or_to( {arr_type}* arr1, coeff_t num, {arr_type}* res){{

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){{
        pr[e] = pa[e] - num;
    }}

    for (d = 1; d < {module_name_upper}_NBLOCKS; d++){{

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        if (pr != pa && n > 0){{
            memcpy(pr, pa, n * sizeof(coeff_t));
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_sub_rO_to( coeff_t num, {arr_type}* arr1, {arr_type}* res){{

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){{
        pr[e] = num - pa[e];
    }}

    for (d = 1; d < {module_name_upper}_NBLOCKS; d++){{

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){{
            pr[e] = -pa[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_trunc_sub_OO_to(ord_t order, {arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, y, r;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr1, i, &x);
        {arr_func}_gather(arr2, i, &y);
        {num_func}_trunc_sub_oo_to(order, &x, &y, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 1.4. Multiplication.
// ****************************************************************************************************
void {arr_func}_mul_OO_to({arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

    {arr_type} tmp;
    {arr_type}* out = res;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr2,res);

    // The kernel's result must not overlap its operands (restrict): in place goes through a buffer.
    if ({arr_func}_alias(res, arr1) || {arr_func}_alias(res, arr2)){{
        tmp = {arr_func}_empty_like(res);
        out = &tmp;
    }}

    {arr_func}_kernel_mul(oarr_data(arr1), oarr_bstride(arr1), oarr_data(arr2), oarr_bstride(arr2),
                          oarr_data(out), oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){{
        {arr_func}_copy_to(out, res);
        {arr_func}_free(&tmp);
    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_mul_RO_to(darr_t* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t n = oarr_size(arr2), e;
    int64_t d;

    // Check inputs:
    {arr_func}_dimCheck_RO_elementwise(arr1,arr2,res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){{
            pr[e] = arr1->p_data[{arr_func}_darr_at(arr2, arr1, e)] * pa[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_mul_oO_to({num_type}* num, {arr_type}* arr2, {arr_type}* res){{

    {arr_type} tmp;
    {arr_type}* out = res;
    {num_type} a = *num;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr2,arr2,res);

    if ({arr_func}_alias(res, arr2)){{
        tmp = {arr_func}_empty_like(res);
        out = &tmp;
    }}

    {arr_func}_kernel_mul_o((const coeff_t*)&a, oarr_data(arr2), oarr_bstride(arr2), oarr_data(out),
                            oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){{
        {arr_func}_copy_to(out, res);
        {arr_func}_free(&tmp);
    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_mul_rO_to(coeff_t num, {arr_type}* arr2, {arr_type}* res){{

    uint64_t n = oarr_size(arr2), e;
    int64_t d;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr2,arr2,res);

    for (d = 0; d < {module_name_upper}_NBLOCKS; d++){{

        const coeff_t* pa = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){{
            pr[e] = num * pa[e];
        }}

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_gem_OO_to({arr_type}* arr1, {arr_type}* arr2, {arr_type}* arr3, {arr_type}* res){{

    {arr_type} tmp;
    {arr_type}* out = res;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr2,res);
    {arr_func}_dimCheck_OO_elementwise(arr1,arr3,res);

    // res = arr3, then res += arr1 * arr2 (arr3 may be res; arr1 / arr2 may not be the kernel's R).
    if ({arr_func}_alias(res, arr1) || {arr_func}_alias(res, arr2)){{
        tmp = {arr_func}_copy(arr3);
        out = &tmp;
    }} else {{
        {arr_func}_copy_to(arr3, res);
    }}

    {arr_func}_kernel_mul_acc(oarr_data(arr1), oarr_bstride(arr1), oarr_data(arr2),
                              oarr_bstride(arr2), oarr_data(out), oarr_bstride(out),
                              (int64_t)oarr_size(res));

    if (out != res){{
        {arr_func}_copy_to(out, res);
        {arr_func}_free(&tmp);
    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_gem_oO_to({num_type}* arr1, {arr_type}* arr2, {arr_type}* arr3, {arr_type}* res){{

    {arr_type} tmp;
    {arr_type}* out = res;
    {num_type} a = *arr1;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr2,arr3,res);

    if ({arr_func}_alias(res, arr2)){{
        tmp = {arr_func}_copy(arr3);
        out = &tmp;
    }} else {{
        {arr_func}_copy_to(arr3, res);
    }}

    {arr_func}_kernel_mul_acc_o((const coeff_t*)&a, oarr_data(arr2), oarr_bstride(arr2),
                                oarr_data(out), oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){{
        {arr_func}_copy_to(out, res);
        {arr_func}_free(&tmp);
    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// 1.5. Division
// ****************************************************************************************************
void {arr_func}_div_OO_to({arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, y, r;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr1, i, &x);
        {arr_func}_gather(arr2, i, &y);
        {num_func}_div_oo_to(&x, &y, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_div_OR_to({arr_type}* arr1, darr_t* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check inputs:
    {arr_func}_dimCheck_RO_elementwise(arr2,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr1, i, &x);
        {num_func}_div_or_to(&x, arr2->p_data[{arr_func}_darr_at(arr1, arr2, i)], &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_div_RO_to(darr_t* arr1, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check inputs:
    {arr_func}_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr2, i, &x);
        {num_func}_div_ro_to(arr1->p_data[{arr_func}_darr_at(arr2, arr1, i)], &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_div_oO_to({num_type}* num, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r, a = *num;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr2,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr2, i, &x);
        {num_func}_div_oo_to(&a, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_div_Oo_to({arr_type}* arr1, {num_type}* num, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r, a = *num;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr1, i, &x);
        {num_func}_div_oo_to(&x, &a, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_div_rO_to(coeff_t num, {arr_type}* arr2, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr2,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr2, i, &x);
        {num_func}_div_ro_to(num, &x, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_div_Or_to({arr_type}* arr1, coeff_t num, {arr_type}* res){{

    uint64_t i;
    {num_type} x, r;

    // Check inputs:
    {arr_func}_dimCheck_OO_elementwise(arr1,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){{

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        {arr_func}_gather(res, i, &r);
        {arr_func}_gather(arr1, i, &x);
        {num_func}_div_or_to(&x, num, &r);
        {arr_func}_scatter(&r, i, res);

    }}

    {arr_func}_pin(res);

}}
// ----------------------------------------------------------------------------------------------------
