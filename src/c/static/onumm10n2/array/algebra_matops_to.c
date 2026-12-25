
// Matrix operations. Products run the dense SoA product (oarr_matmul_OO_to(), src/c/dense/soa/) on
// the fixed-(k, p) arrays: a real operand (darr_t) becomes a real dense array (nact 0) first. The
// dense kernels take an empty direction helper list here: they rank products through the
// process-wide table cache (sshelp_get_pair()). det and invert keep the 1.x closed forms for n <= 3
// (same scalar operations, same results) and use the dense LU (oarr_det_to(), oarr_inv_to()) for
// n >= 4, where the 1.x code returned a wrong determinant and left the inverse unset.

// ****************************************************************************************************
// The empty direction helper list the dense calls take.
static dhelpl_t oarrm10n2_dhl(void){

    dhelpl_t dhl;

    dhl.p_dh  = NULL;
    dhl.ndh   = 0;
    dhl.order = NULL;

    return dhl;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// Exits on a failed dense call, as the static library does on every error.
static void oarrm10n2_check(int status, const char* what){

    if (status != DN_OK){
        printf("ERROR: %s failed in oarrm10n2 (status %d).\n Exiting...\n", what, status);
        exit(OTI_undetErr);
    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// A darr_t (row-major) as a real dense array (nact 0, trc_order 2, column-major).
static oarr_t oarrm10n2_real_dense(darr_t* arr){

    oarr_t res;
    oarr_init_empty(&res);
    coeff_t* col;
    uint64_t i, j;

    col = (coeff_t*)malloc((arr->size > 0 ? arr->size : 1) * sizeof(coeff_t));

    if (col == NULL){
        printf("ERROR: Not enough memory to handle oarrm10n2.\n Exiting...\n");
        exit(OTI_OutOfMemory);
    }

    for (i = 0; i < arr->nrows; i++){
        for (j = 0; j < arr->ncols; j++){
            col[i + j * arr->nrows] = arr->p_data[j + i * arr->ncols];
        }
    }

    oarrm10n2_check(oarr_from_real_to(col, arr->nrows, arr->ncols, 2, &res),
                     "oarr_from_real_to");
    free(col);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// Gathers the n x n matrix arr row-major into a (the 1.x linear order of the closed forms).
static void oarrm10n2_gather_rm(oarrm10n2_t* arr, uint64_t n, onumm10n2_t* a){

    uint64_t k;

    for (k = 0; k < n * n; k++){
        oarrm10n2_gather(arr, oarrm10n2_at_rm(arr, k), &a[k]);
    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// res = m0 * m3 - m1 * m2 (the 1.x 2 x 2 determinant).
static void oarrm10n2_det2(onumm10n2_t* m0, onumm10n2_t* m1, onumm10n2_t* m2, onumm10n2_t* m3,
                            onumm10n2_t* res){

    onumm10n2_t tmp1, tmp2;

    onumm10n2_mul_oo_to(m0, m3, &tmp1);
    onumm10n2_mul_oo_to(m1, m2, &tmp2);
    onumm10n2_sub_oo_to(&tmp1, &tmp2, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
// The 1.x n x n determinant formula (rule of Sarrus) on the row-major elements a; exact for n == 3.
static void oarrm10n2_det_sarrus(onumm10n2_t* a, uint64_t n, onumm10n2_t* res){

    uint64_t i, j;
    onumm10n2_t tmp1, tmp2, tmp3;

    onumm10n2_set_r( 0.0, &tmp3);

    for (j = 0; j < n; j++){

        onumm10n2_set_o(&a[j], &tmp1);

        for (i = 1; i < n; i++){
            onumm10n2_mul_oo_to(&tmp1, &a[ ((i + j) % n) + i * n], &tmp2);
            onumm10n2_set_o( &tmp2, &tmp1);
        }

        onumm10n2_sum_oo_to(&tmp1, &tmp3, &tmp2);
        onumm10n2_set_o( &tmp2, &tmp3);

    }

    for (j = 0; j < n; j++){

        onumm10n2_set_o(&a[n - 1 - j], &tmp1);

        for (i = 1; i < n; i++){
            onumm10n2_mul_oo_to(&tmp1, &a[ (n - 1 - (i + j) % n) + i * n], &tmp2);
            onumm10n2_set_o( &tmp2, &tmp1);
        }

        onumm10n2_sub_oo_to(&tmp3, &tmp1, &tmp2);
        onumm10n2_set_o( &tmp2, &tmp3);

    }

    onumm10n2_set_o(&tmp3, res);

}
// ----------------------------------------------------------------------------------------------------

// 1. Vector operations.
// 1.1.  Dot product.
// 1.1.1  dotproduct(O,O)
// ****************************************************************************************************
void oarrm10n2_dotproduct_OO_to(oarrm10n2_t* arr1, oarrm10n2_t* arr2, onumm10n2_t* res){

    uint64_t i;
    onumm10n2_t tmp, x, y;

    // check for dimensions.
    oarrm10n2_dimCheck_OO_samesize( arr1, arr2 );

    onumm10n2_set_r( 0.0, &tmp);

    // Elements paired by their 1.x linear (row-major) index.
    for ( i = 0; i < oarr_size(arr1); i++){

        oarrm10n2_gather(arr1, oarrm10n2_at_rm(arr1, i), &x);
        oarrm10n2_gather(arr2, oarrm10n2_at_rm(arr2, i), &y);
        onumm10n2_gem_oo_to( &x, &y, &tmp, &tmp);

    }

    onumm10n2_set_o(&tmp, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_dotproduct_RO_to(darr_t* arr1, oarrm10n2_t* arr2, onumm10n2_t* res){

    uint64_t i;
    onumm10n2_t tmp, y;

    // check for dimensions.
    oarrm10n2_dimCheck_RO_samesize( arr1, arr2 );

    onumm10n2_set_r( 0.0, &tmp);

    for ( i = 0; i < arr1->size; i++){

        oarrm10n2_gather(arr2, oarrm10n2_at_rm(arr2, i), &y);
        onumm10n2_gem_ro_to( arr1->p_data[ i ], &y, &tmp, &tmp);

    }

    onumm10n2_set_o(&tmp, res);

}
// ----------------------------------------------------------------------------------------------------

// 2. Array operations.
// 2.1. Inner product.
// 2.1.1. OTI Array   - OTI Array.
// ****************************************************************************************************
void oarrm10n2_matmul_OO_to(oarrm10n2_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    // check for dimensions.
    oarrm10n2_dimCheck_OO_matmul(arr1, arr2, res);

    oarrm10n2_check(oarr_matmul_OO_to(arr1, arr2, res, oarrm10n2_dhl()), "oarr_matmul_OO_to");
    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 2.1.2. OTI Array   - Real Array.
// ****************************************************************************************************
void oarrm10n2_matmul_OR_to(oarrm10n2_t* arr1, darr_t* arr2, oarrm10n2_t* res){

    oarr_t real;

    // check for dimensions.
    oarrm10n2_dimCheck_OR_matmul(arr1, arr2, res);

    real = oarrm10n2_real_dense(arr2);
    oarrm10n2_check(oarr_matmul_OO_to(arr1, &real, res, oarrm10n2_dhl()), "oarr_matmul_OO_to");
    oarr_free(&real);
    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 2.1.3. Real Array   - OTI Array.
// ****************************************************************************************************
void oarrm10n2_matmul_RO_to(darr_t* arr1, oarrm10n2_t* arr2, oarrm10n2_t* res){

    oarr_t real;

    // check for dimensions.
    oarrm10n2_dimCheck_RO_matmul(arr1, arr2, res);

    real = oarrm10n2_real_dense(arr1);
    oarrm10n2_check(oarr_matmul_OO_to(&real, arr2, res, oarrm10n2_dhl()), "oarr_matmul_OO_to");
    oarr_free(&real);
    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 2.2. Transpose.
// ****************************************************************************************************
void oarrm10n2_transpose_to(oarrm10n2_t* arr1, oarrm10n2_t* res){

    uint64_t i, j;
    oarrm10n2_t src = oarrm10n2_init();
    onumm10n2_t x;

    if (oarrm10n2_alias(arr1, res)){
        src = oarrm10n2_copy(arr1);
        arr1 = &src;
    }

    for ( i = 0; i < oarr_nrows(arr1); i++){

        for ( j = 0; j < oarr_ncols(arr1); j++){

            oarrm10n2_gather(arr1, oarrm10n2_at(arr1, i, j), &x);
            oarrm10n2_set_item_ij_o( &x, j, i, res);

        }

    }

    oarrm10n2_free(&src);

}
// ----------------------------------------------------------------------------------------------------

// 2.3. Inversion.
// ****************************************************************************************************
void oarrm10n2_invert_to(oarrm10n2_t* arr1, oarrm10n2_t* res){

    uint64_t n, k;
    onumm10n2_t a[9], r[9], tmp1, det;

    // Check dimensions.
    oarrm10n2_dimCheck_O_squareness( arr1, res);

    n = oarr_ncols(arr1);

    if (n >= 4){

        oarrm10n2_check(oarr_inv_to(arr1, res, oarrm10n2_dhl()), "oarr_inv_to");
        oarrm10n2_pin(res);
        return;

    }

    if (n == 0){
        return;
    }

    oarrm10n2_gather_rm(arr1, n, a);

    if (n == 1){

        onumm10n2_pow_to(&a[0], -1.0, &r[0]);

    } else if (n == 2){

        oarrm10n2_det2(&a[0], &a[1], &a[2], &a[3], &det);

        onumm10n2_div_oo_to(&a[3], &det, &r[0]);
        onumm10n2_div_oo_to(&a[1], &det, &tmp1);
        onumm10n2_neg_to(&tmp1, &r[1]);
        onumm10n2_div_oo_to(&a[2], &det, &tmp1);
        onumm10n2_neg_to(&tmp1, &r[2]);
        onumm10n2_div_oo_to(&a[0], &det, &r[3]);

    } else {

        oarrm10n2_det_sarrus(a, 3, &det);

        // Cofactors (1.x order of the 2 x 2 minors), each divided by det.
        oarrm10n2_det2(&a[4], &a[5], &a[7], &a[8], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[0]);
        oarrm10n2_det2(&a[2], &a[1], &a[8], &a[7], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[1]);
        oarrm10n2_det2(&a[1], &a[2], &a[4], &a[5], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[2]);
        oarrm10n2_det2(&a[5], &a[3], &a[8], &a[6], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[3]);
        oarrm10n2_det2(&a[0], &a[2], &a[6], &a[8], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[4]);
        oarrm10n2_det2(&a[2], &a[0], &a[5], &a[3], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[5]);
        oarrm10n2_det2(&a[3], &a[4], &a[6], &a[7], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[6]);
        oarrm10n2_det2(&a[1], &a[0], &a[7], &a[6], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[7]);
        oarrm10n2_det2(&a[0], &a[1], &a[3], &a[4], &tmp1);
        onumm10n2_div_oo_to(&tmp1, &det, &r[8]);

    }

    for (k = 0; k < n * n; k++){
        oarrm10n2_scatter(&r[k], oarrm10n2_at_rm(res, k), res);
    }

    oarrm10n2_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// 2.4. Determinant.
// ****************************************************************************************************
void oarrm10n2_det_to(oarrm10n2_t* arr1, onumm10n2_t* res){

    uint64_t n;
    onumm10n2_t a[9];

    // Check dimensions.
    oarrm10n2_dimCheck_O_squareness( arr1, arr1);

    n = oarr_ncols(arr1);

    if (n >= 4){

        otinum_t det = oti_init();
        coeff_t* x = (coeff_t*)res;
        bases_t k;
        ord_t p, ptop;
        ndir_t i, nd;

        oarrm10n2_check(oarr_det_to(arr1, &det, oarrm10n2_dhl()), "oarr_det_to");

        // Dense colex order: direction (i, p) over k <= 10 bases is block 1 + offset(10, p) + i.
        onumm10n2_set_r(det.re, res);
        k = (det.nact < 10) ? det.nact : 10;
        ptop = (det.trc_order < 2) ? det.trc_order : 2;

        for (p = 1; p <= ptop && k > 0; p++){

            nd = sshelp_ndir_order(k, p);

            for (i = 0; i < nd; i++){
                x[1 + sshelp_order_offset(10, p) + i] =
                    det.p_im[sshelp_order_offset(det.nact, p) + i];
            }

        }

        oti_free(&det);
        return;

    }

    if (n == 0){
        return;
    }

    oarrm10n2_gather_rm(arr1, n, a);

    if ( n == 1 ){

        onumm10n2_copy_to(&a[0], res);

    } else if (n == 2){

        oarrm10n2_det2(&a[0], &a[1], &a[2], &a[3], res);

    } else {

        oarrm10n2_det_sarrus(a, 3, res);

    }

}
// ----------------------------------------------------------------------------------------------------

// 2.5. Norm
// ****************************************************************************************************
void oarrm10n2_norm_to(oarrm10n2_t* arr1, onumm10n2_t* res){

    uint64_t i;
    onumm10n2_t tmp1, tmp2, tmp3, x;

    onumm10n2_set_r( 0.0, &tmp3);

    for( i = 0; i < oarr_size(arr1); i++){

        oarrm10n2_gather(arr1, oarrm10n2_at_rm(arr1, i), &x);
        onumm10n2_pow_to( &x, 2.0, &tmp1);
        onumm10n2_sum_oo_to( &tmp1, &tmp3, &tmp2);
        onumm10n2_set_o( &tmp2, &tmp3);

    }

    onumm10n2_sqrt_to(&tmp3, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n2_pnorm_to(oarrm10n2_t* arr1, coeff_t p, onumm10n2_t* res){

    uint64_t i;
    onumm10n2_t tmp1, tmp2, tmp3, x;

    onumm10n2_set_r( 0.0, &tmp3);

    for( i = 0; i < oarr_size(arr1); i++){

        oarrm10n2_gather(arr1, oarrm10n2_at_rm(arr1, i), &x);
        onumm10n2_abs_to( &x, &tmp2);
        onumm10n2_pow_to( &tmp2, p, &tmp1);
        onumm10n2_sum_oo_to( &tmp1, &tmp3, &tmp2);
        onumm10n2_set_o( &tmp2, &tmp3);

    }

    onumm10n2_pow_to(&tmp3, 1.0/p, res);

}
// ----------------------------------------------------------------------------------------------------
