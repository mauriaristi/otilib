
// Elementwise array algebra. Additions, subtractions, negation and real scalings are block loops
// (each block of the result is the same operation on the same blocks of the operands: the per-field
// operation of the static scalar). Products run the generated block kernels (array/kernels.c).
// Divisions gather each element and call the static scalar division.

// 1. Elementwise operations.
// 1.1. Negation.
// ****************************************************************************************************
void oarrm10n2_neg_to(oarrm10n2_t* arr, oarrm10n2_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check first dimensions.
    oarrm10n2_dimCheck_OO_elementwise(arr,arr,res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr) + d * oarr_bstride(arr);
        coeff_t* pr       = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = -pa[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.2. Addition.
// ****************************************************************************************************
void oarrm10n2_sum_OO_to(oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr2,res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        const coeff_t* pb = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr       = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = pa[e] + pb[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sum_RO_to(darr_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r;

    // Check inputs:
    oarrm10n2_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr2, i, &x);
        onumm10n2_sum_ro_to(arr1->p_data[oarrm10n2_darr_at(arr2, arr1, i)], &x, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sum_oO_to(onumm10n2_t* num, oarrm10n2_t* arr1, oarrm10n2_t* res){

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){
            pr[e] = v + pa[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sum_rO_to(coeff_t num, oarrm10n2_t* arr1, oarrm10n2_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){
        pr[e] = num + pa[e];
    }

    for (d = 1; d < ONUMM10N2_NBLOCKS; d++){

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        if (pr != pa && n > 0){
            memcpy(pr, pa, n * sizeof(coeff_t));
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_trunc_sum_OO_to(ord_t order, oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, y, r;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr1, i, &x);
        oarrm10n2_gather(arr2, i, &y);
        onumm10n2_trunc_sum_oo_to(order, &x, &y, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.3. Subtraction.
// ****************************************************************************************************
void oarrm10n2_sub_OO_to( oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr2, res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        const coeff_t* pb = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr       = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = pa[e] - pb[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sub_OR_to( oarrm10n2_t* arr1, darr_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r;

    // Check inputs:
    oarrm10n2_dimCheck_RO_elementwise(arr2,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr1, i, &x);
        onumm10n2_sub_or_to(&x, arr2->p_data[oarrm10n2_darr_at(arr1, arr2, i)], &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sub_RO_to( darr_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r;

    // Check inputs:
    oarrm10n2_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr2, i, &x);
        onumm10n2_sub_ro_to(arr1->p_data[oarrm10n2_darr_at(arr2, arr1, i)], &x, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sub_Oo_to( oarrm10n2_t* arr1, onumm10n2_t* num, oarrm10n2_t* res){

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){
            pr[e] = pa[e] - v;
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sub_oO_to( onumm10n2_t* num, oarrm10n2_t* arr1, oarrm10n2_t* res){

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){
            pr[e] = v - pa[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sub_Or_to( oarrm10n2_t* arr1, coeff_t num, oarrm10n2_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){
        pr[e] = pa[e] - num;
    }

    for (d = 1; d < ONUMM10N2_NBLOCKS; d++){

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        if (pr != pa && n > 0){
            memcpy(pr, pa, n * sizeof(coeff_t));
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_sub_rO_to( coeff_t num, oarrm10n2_t* arr1, oarrm10n2_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){
        pr[e] = num - pa[e];
    }

    for (d = 1; d < ONUMM10N2_NBLOCKS; d++){

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = -pa[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_trunc_sub_OO_to(ord_t order, oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, y, r;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr1, i, &x);
        oarrm10n2_gather(arr2, i, &y);
        onumm10n2_trunc_sub_oo_to(order, &x, &y, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.4. Multiplication.
// ****************************************************************************************************
void oarrm10n2_mul_OO_to(oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    oarrm10n2_t tmp;
    oarrm10n2_t* out = res;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr2,res);

    // The kernel's result must not overlap its operands (restrict): in place goes through a buffer.
    if (oarrm10n2_alias(res, arr1) || oarrm10n2_alias(res, arr2)){
        tmp = oarrm10n2_empty_like(res);
        out = &tmp;
    }

    oarrm10n2_kernel_mul(oarr_data(arr1), oarr_bstride(arr1), oarr_data(arr2), oarr_bstride(arr2),
                          oarr_data(out), oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){
        oarrm10n2_copy_to(out, res);
        oarrm10n2_free(&tmp);
    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_mul_RO_to(darr_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t n = oarr_size(arr2), e;
    int64_t d;

    // Check inputs:
    oarrm10n2_dimCheck_RO_elementwise(arr1,arr2,res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = arr1->p_data[oarrm10n2_darr_at(arr2, arr1, e)] * pa[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_mul_oO_to(onumm10n2_t* num, oarrm10n2_t* arr2, oarrm10n2_t* res){

    oarrm10n2_t tmp;
    oarrm10n2_t* out = res;
    onumm10n2_t a = *num;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr2,arr2,res);

    if (oarrm10n2_alias(res, arr2)){
        tmp = oarrm10n2_empty_like(res);
        out = &tmp;
    }

    oarrm10n2_kernel_mul_o((const coeff_t*)&a, oarr_data(arr2), oarr_bstride(arr2), oarr_data(out),
                            oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){
        oarrm10n2_copy_to(out, res);
        oarrm10n2_free(&tmp);
    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_mul_rO_to(coeff_t num, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t n = oarr_size(arr2), e;
    int64_t d;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr2,arr2,res);

    for (d = 0; d < ONUMM10N2_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = num * pa[e];
        }

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_gem_OO_to(oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* arr3, oarrm10n2_t* res){

    oarrm10n2_t tmp;
    oarrm10n2_t* out = res;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr2,res);
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr3,res);

    // res = arr3, then res += arr1 * arr2 (arr3 may be res; arr1 / arr2 may not be the kernel's R).
    if (oarrm10n2_alias(res, arr1) || oarrm10n2_alias(res, arr2)){
        tmp = oarrm10n2_copy(arr3);
        out = &tmp;
    } else {
        oarrm10n2_copy_to(arr3, res);
    }

    oarrm10n2_kernel_mul_acc(oarr_data(arr1), oarr_bstride(arr1), oarr_data(arr2),
                              oarr_bstride(arr2), oarr_data(out), oarr_bstride(out),
                              (int64_t)oarr_size(res));

    if (out != res){
        oarrm10n2_copy_to(out, res);
        oarrm10n2_free(&tmp);
    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_gem_oO_to(onumm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* arr3, oarrm10n2_t* res){

    oarrm10n2_t tmp;
    oarrm10n2_t* out = res;
    onumm10n2_t a = *arr1;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr2,arr3,res);

    if (oarrm10n2_alias(res, arr2)){
        tmp = oarrm10n2_copy(arr3);
        out = &tmp;
    } else {
        oarrm10n2_copy_to(arr3, res);
    }

    oarrm10n2_kernel_mul_acc_o((const coeff_t*)&a, oarr_data(arr2), oarr_bstride(arr2),
                                oarr_data(out), oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){
        oarrm10n2_copy_to(out, res);
        oarrm10n2_free(&tmp);
    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.5. Division
// ****************************************************************************************************
void oarrm10n2_div_OO_to(oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, y, r;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr1, i, &x);
        oarrm10n2_gather(arr2, i, &y);
        onumm10n2_div_oo_to(&x, &y, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_div_OR_to(oarrm10n2_t* arr1, darr_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r;

    // Check inputs:
    oarrm10n2_dimCheck_RO_elementwise(arr2,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr1, i, &x);
        onumm10n2_div_or_to(&x, arr2->p_data[oarrm10n2_darr_at(arr1, arr2, i)], &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_div_RO_to(darr_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r;

    // Check inputs:
    oarrm10n2_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr2, i, &x);
        onumm10n2_div_ro_to(arr1->p_data[oarrm10n2_darr_at(arr2, arr1, i)], &x, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_div_oO_to(onumm10n2_t* num, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r, a = *num;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr2,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr2, i, &x);
        onumm10n2_div_oo_to(&a, &x, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_div_Oo_to(oarrm10n2_t* arr1, onumm10n2_t* num, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r, a = *num;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr1, i, &x);
        onumm10n2_div_oo_to(&x, &a, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_div_rO_to(coeff_t num, oarrm10n2_t* arr2, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr2,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr2, i, &x);
        onumm10n2_div_ro_to(num, &x, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_div_Or_to(oarrm10n2_t* arr1, coeff_t num, oarrm10n2_t* res){

    uint64_t i;
    onumm10n2_t x, r;

    // Check inputs:
    oarrm10n2_dimCheck_OO_elementwise(arr1,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n2_gather(res, i, &r);
        oarrm10n2_gather(arr1, i, &x);
        onumm10n2_div_or_to(&x, num, &r);
        oarrm10n2_scatter(&r, i, res);

    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------
