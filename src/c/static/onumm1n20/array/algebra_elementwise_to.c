
// Elementwise array algebra. Additions, subtractions, negation and real scalings are block loops
// (each block of the result is the same operation on the same blocks of the operands: the per-field
// operation of the static scalar). Products run the generated block kernels (array/kernels.c).
// Divisions gather each element and call the static scalar division.

// 1. Elementwise operations.
// 1.1. Negation.
// ****************************************************************************************************
void oarrm1n20_neg_to(oarrm1n20_t* arr, oarrm1n20_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check first dimensions.
    oarrm1n20_dimCheck_OO_elementwise(arr,arr,res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr) + d * oarr_bstride(arr);
        coeff_t* pr       = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = -pa[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.2. Addition.
// ****************************************************************************************************
void oarrm1n20_sum_OO_to(oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr2,res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        const coeff_t* pb = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr       = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = pa[e] + pb[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sum_RO_to(darr_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r;

    // Check inputs:
    oarrm1n20_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr2, i, &x);
        onumm1n20_sum_ro_to(arr1->p_data[oarrm1n20_darr_at(arr2, arr1, i)], &x, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sum_oO_to(onumm1n20_t* num, oarrm1n20_t* arr1, oarrm1n20_t* res){

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){
            pr[e] = v + pa[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sum_rO_to(coeff_t num, oarrm1n20_t* arr1, oarrm1n20_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){
        pr[e] = num + pa[e];
    }

    for (d = 1; d < ONUMM1N20_NBLOCKS; d++){

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        if (pr != pa && n > 0){
            memcpy(pr, pa, n * sizeof(coeff_t));
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_trunc_sum_OO_to(ord_t order, oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, y, r;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr1, i, &x);
        oarrm1n20_gather(arr2, i, &y);
        onumm1n20_trunc_sum_oo_to(order, &x, &y, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.3. Subtraction.
// ****************************************************************************************************
void oarrm1n20_sub_OO_to( oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr2, res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        const coeff_t* pb = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr       = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = pa[e] - pb[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sub_OR_to( oarrm1n20_t* arr1, darr_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r;

    // Check inputs:
    oarrm1n20_dimCheck_RO_elementwise(arr2,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr1, i, &x);
        onumm1n20_sub_or_to(&x, arr2->p_data[oarrm1n20_darr_at(arr1, arr2, i)], &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sub_RO_to( darr_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r;

    // Check inputs:
    oarrm1n20_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr2, i, &x);
        onumm1n20_sub_ro_to(arr1->p_data[oarrm1n20_darr_at(arr2, arr1, i)], &x, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sub_Oo_to( oarrm1n20_t* arr1, onumm1n20_t* num, oarrm1n20_t* res){

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){
            pr[e] = pa[e] - v;
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sub_oO_to( onumm1n20_t* num, oarrm1n20_t* arr1, oarrm1n20_t* res){

    uint64_t n = oarr_size(arr1), e;
    int64_t d;
    const coeff_t* c = (const coeff_t*)num;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);
        coeff_t v = c[d];

        for (e = 0; e < n; e++){
            pr[e] = v - pa[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sub_Or_to( oarrm1n20_t* arr1, coeff_t num, oarrm1n20_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){
        pr[e] = pa[e] - num;
    }

    for (d = 1; d < ONUMM1N20_NBLOCKS; d++){

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        if (pr != pa && n > 0){
            memcpy(pr, pa, n * sizeof(coeff_t));
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_sub_rO_to( coeff_t num, oarrm1n20_t* arr1, oarrm1n20_t* res){

    uint64_t n = oarr_size(res), e;
    int64_t d;
    const coeff_t* pa = oarr_data(arr1);
    coeff_t* pr       = oarr_data(res);

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for (e = 0; e < n; e++){
        pr[e] = num - pa[e];
    }

    for (d = 1; d < ONUMM1N20_NBLOCKS; d++){

        pa = oarr_data(arr1) + d * oarr_bstride(arr1);
        pr = oarr_data(res)  + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = -pa[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_trunc_sub_OO_to(ord_t order, oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, y, r;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr1, i, &x);
        oarrm1n20_gather(arr2, i, &y);
        onumm1n20_trunc_sub_oo_to(order, &x, &y, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.4. Multiplication.
// ****************************************************************************************************
void oarrm1n20_mul_OO_to(oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    oarrm1n20_t tmp;
    oarrm1n20_t* out = res;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr2,res);

    // The kernel's result must not overlap its operands (restrict): in place goes through a buffer.
    if (oarrm1n20_alias(res, arr1) || oarrm1n20_alias(res, arr2)){
        tmp = oarrm1n20_empty_like(res);
        out = &tmp;
    }

    oarrm1n20_kernel_mul(oarr_data(arr1), oarr_bstride(arr1), oarr_data(arr2), oarr_bstride(arr2),
                          oarr_data(out), oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){
        oarrm1n20_copy_to(out, res);
        oarrm1n20_free(&tmp);
    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_mul_RO_to(darr_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t n = oarr_size(arr2), e;
    int64_t d;

    // Check inputs:
    oarrm1n20_dimCheck_RO_elementwise(arr1,arr2,res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = arr1->p_data[oarrm1n20_darr_at(arr2, arr1, e)] * pa[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_mul_oO_to(onumm1n20_t* num, oarrm1n20_t* arr2, oarrm1n20_t* res){

    oarrm1n20_t tmp;
    oarrm1n20_t* out = res;
    onumm1n20_t a = *num;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr2,arr2,res);

    if (oarrm1n20_alias(res, arr2)){
        tmp = oarrm1n20_empty_like(res);
        out = &tmp;
    }

    oarrm1n20_kernel_mul_o((const coeff_t*)&a, oarr_data(arr2), oarr_bstride(arr2), oarr_data(out),
                            oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){
        oarrm1n20_copy_to(out, res);
        oarrm1n20_free(&tmp);
    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_mul_rO_to(coeff_t num, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t n = oarr_size(arr2), e;
    int64_t d;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr2,arr2,res);

    for (d = 0; d < ONUMM1N20_NBLOCKS; d++){

        const coeff_t* pa = oarr_data(arr2) + d * oarr_bstride(arr2);
        coeff_t* pr = oarr_data(res) + d * oarr_bstride(res);

        for (e = 0; e < n; e++){
            pr[e] = num * pa[e];
        }

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_gem_OO_to(oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* arr3, oarrm1n20_t* res){

    oarrm1n20_t tmp;
    oarrm1n20_t* out = res;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr2,res);
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr3,res);

    // res = arr3, then res += arr1 * arr2 (arr3 may be res; arr1 / arr2 may not be the kernel's R).
    if (oarrm1n20_alias(res, arr1) || oarrm1n20_alias(res, arr2)){
        tmp = oarrm1n20_copy(arr3);
        out = &tmp;
    } else {
        oarrm1n20_copy_to(arr3, res);
    }

    oarrm1n20_kernel_mul_acc(oarr_data(arr1), oarr_bstride(arr1), oarr_data(arr2),
                              oarr_bstride(arr2), oarr_data(out), oarr_bstride(out),
                              (int64_t)oarr_size(res));

    if (out != res){
        oarrm1n20_copy_to(out, res);
        oarrm1n20_free(&tmp);
    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_gem_oO_to(onumm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* arr3, oarrm1n20_t* res){

    oarrm1n20_t tmp;
    oarrm1n20_t* out = res;
    onumm1n20_t a = *arr1;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr2,arr3,res);

    if (oarrm1n20_alias(res, arr2)){
        tmp = oarrm1n20_copy(arr3);
        out = &tmp;
    } else {
        oarrm1n20_copy_to(arr3, res);
    }

    oarrm1n20_kernel_mul_acc_o((const coeff_t*)&a, oarr_data(arr2), oarr_bstride(arr2),
                                oarr_data(out), oarr_bstride(out), (int64_t)oarr_size(res));

    if (out != res){
        oarrm1n20_copy_to(out, res);
        oarrm1n20_free(&tmp);
    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 1.5. Division
// ****************************************************************************************************
void oarrm1n20_div_OO_to(oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, y, r;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr1, i, &x);
        oarrm1n20_gather(arr2, i, &y);
        onumm1n20_div_oo_to(&x, &y, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_div_OR_to(oarrm1n20_t* arr1, darr_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r;

    // Check inputs:
    oarrm1n20_dimCheck_RO_elementwise(arr2,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr1, i, &x);
        onumm1n20_div_or_to(&x, arr2->p_data[oarrm1n20_darr_at(arr1, arr2, i)], &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_div_RO_to(darr_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r;

    // Check inputs:
    oarrm1n20_dimCheck_RO_elementwise(arr1,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr2, i, &x);
        onumm1n20_div_ro_to(arr1->p_data[oarrm1n20_darr_at(arr2, arr1, i)], &x, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_div_oO_to(onumm1n20_t* num, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r, a = *num;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr2,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr2, i, &x);
        onumm1n20_div_oo_to(&a, &x, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_div_Oo_to(oarrm1n20_t* arr1, onumm1n20_t* num, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r, a = *num;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr1, i, &x);
        onumm1n20_div_oo_to(&x, &a, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_div_rO_to(coeff_t num, oarrm1n20_t* arr2, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr2,arr2,res);

    for ( i = 0; i < oarr_size(arr2); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr2, i, &x);
        onumm1n20_div_ro_to(num, &x, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_div_Or_to(oarrm1n20_t* arr1, coeff_t num, oarrm1n20_t* res){

    uint64_t i;
    onumm1n20_t x, r;

    // Check inputs:
    oarrm1n20_dimCheck_OO_elementwise(arr1,arr1,res);

    for ( i = 0; i < oarr_size(arr1); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm1n20_gather(res, i, &r);
        oarrm1n20_gather(arr1, i, &x);
        onumm1n20_div_or_to(&x, num, &r);
        oarrm1n20_scatter(&r, i, res);

    }

    oarrm1n20_pin(res);

}
// ----------------------------------------------------------------------------------------------------
