


// 1. Vector operations.
// 1.1.  Dot product.
// 1.1.1  dotproduct(O,O)
// ****************************************************************************************************
void arrso_dotproduct_OO_to(arrso_t* arr1, arrso_t* arr2, sotinum_t* res, dhelpl_t dhl){

    ord_t order;
    // sotinum_t* tmpl;
    int maxThrds;

    // check for dimensions.
    arrso_dimCheck_OO_samesize( arr1, arr2 );

    // Extract temporal 5.
    order = MAX(arrso_get_order( arr1 ), arrso_get_order( arr2 ));
    
    // // Allocate List of temporals for the total number of values there are.  
    // // maxThrds = omp_get_max_threads();
    // tmpl=(sotinum_t*)malloc(maxThrds*sizeof(sotinum_t));
    // if(tmpl==NULL){
    //     printf("MEMORY ERROR: Not enough memory get list of temporals in dotproduct_OO\n");
    //     exit(OTI_OutOfMemory);
    // }

    // Loop for every element and add real to the oti number.
    // #ifdef _OPENMP
    // #pragma omp parallel
    // #endif
    // {
    
    // #ifdef _OPENMP
    // int id = omp_get_thread_num();
    // int nThrds = omp_get_num_threads();
    // #else
    int id = 0;
    int nThrds = 1;
    // #endif

    int N = arr1->size;
    int istart = id*N/nThrds;
    int iend = (id+1)*N/nThrds;
    if (iend>N) iend=N;

        
    uint64_t i;
    sotinum_t tmp;

    if (id==0){
        maxThrds = nThrds;
    }

    tmp = soti_get_tmp( 5, order ,dhl);
    soti_set_r( 0.0, &tmp, dhl);

    for ( i = id; i < arr1->size; i+=nThrds){
    // for( i = istart; i<iend; i++){        

        soti_gem_oo_to( &arr1->p_data[ i ], &arr2->p_data[ i ], &tmp, &tmp, dhl);
                   
    }

    // tmpl[id] = tmp;

    // }

    // // Loop to add up all temporals.
    // sotinum_t tmp;
    // uint64_t i;
    // tmp = soti_get_tmp( 6, order ,dhl);
    // soti_set_r( 0.0, &tmp, dhl);
    // for (i=0;i<maxThrds;i++){
    //     soti_sum_oo_to( &tmp, &tmpl[i], &tmp, dhl);
    // }
    soti_set_o(&tmp, res, dhl);
    // free(tmpl);
}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void arrso_dotproduct_RO_to(const ndarr_t* arr1, arrso_t* arr2, sotinum_t* res, dhelpl_t dhl){

    uint64_t i;
    uint64_t size;
    ord_t order;
    sotinum_t tmp;

    // check for dimensions.
    arrso_dimCheck_RO_samesize( arr1, arr2 );

    size = arrso_nd_size(arr1);

    // Extract temporal 5.
    order =  arrso_get_order( arr2 );
    tmp = soti_get_tmp( 5, order ,dhl);

    soti_set_r( 0.0, &tmp, dhl);

    for ( i = 0; i < size; i++){

        soti_gem_ro_to( arrso_nd_get_i(arr1, i), &arr2->p_data[ i ], &tmp, &tmp, dhl);
                   
    }

    soti_set_o(&tmp, res, dhl);

}
// ----------------------------------------------------------------------------------------------------



// 2. Array operations.
// 2.1. Inner product.
// 2.2. Transpose.
// 2.3. Inversion.
// 2.4. Determinant.
// 2.5. Norm.

// 2.1. Inner product.
// 2.1.1. OTI Array   - OTI Array.
// ****************************************************************************************************
void arrso_matmul_OO_to(arrso_t* arr1, arrso_t* arr2, arrso_t* res, dhelpl_t dhl){

    uint64_t size;
    ord_t order;

    // check for dimensions.
    arrso_dimCheck_OO_matmul(arr1, arr2, res);

    // Extract temporal 5.
    order = MAX(arrso_get_order( arr1 ), arrso_get_order( arr2 ));
    size = arr1->nrows*arr2->ncols;

    // Loop for every element and add real to the oti number.
    // #ifdef _OPENMP
    //     #pragma omp parallel
    // #endif
    // {
    
        // #ifdef _OPENMP
        //     int id = omp_get_thread_num();
        //     int nThrds = omp_get_num_threads();
        // #else
            int id = 0;
            int nThrds = 1;
        // #endif

        uint64_t ii, i, j, k;
        sotinum_t tmp;

        tmp = soti_get_tmp( 5, order ,dhl);

        for ( ii = id; ii < size; ii+=nThrds){
            
            j = ii % arr2->ncols;
            i = ii / arr2->ncols;
            
            
            // tmp = 0
            soti_set_r( 0.0, &tmp, dhl);

            for( k = 0; k < arr1->ncols; k++){

                // tmp = arr1[i,k] * arr2[k,j] + tmp

                soti_gem_oo_to( &arr1->p_data[ k + i * arr1->ncols ],
                                &arr2->p_data[ j + k * arr2->ncols ],
                                &tmp, &tmp, dhl);
                   
            }
            
            arrso_set_item_ij_o( &tmp, i, j, res, dhl);            

        }

    // }
    

}
// ----------------------------------------------------------------------------------------------------


// 2.1.2. OTI Array   - Real Array.
// ****************************************************************************************************
void arrso_matmul_OR_to(arrso_t* arr1, const ndarr_t* arr2, arrso_t* res, dhelpl_t dhl){
        
    uint64_t i, j, k;
    uint64_t rcols;
    ord_t order;
    sotinum_t tmp;

    // check for dimensions.
    arrso_dimCheck_OR_matmul(arr1, arr2, res);

    rcols = arrso_nd_ncols(arr2);
    order = arrso_get_order( arr1 );
    
    // Extract temporal 5.
    tmp = soti_get_tmp( 5, order, dhl);

    for ( i = 0; i < arr1->nrows; i++){
        
        for( j = 0; j < rcols; j++){

            soti_set_r( 0.0, &tmp, dhl);

            for( k = 0; k < arr1->ncols; k++){

                soti_gem_ro_to(  arrso_nd_get(arr2, k, j),
                                &arr1->p_data[ k + i * arr1->ncols ],
                                &tmp ,&tmp, dhl);
                   
            }

            arrso_set_item_ij_o( &tmp, i, j, res, dhl);

        }

    }

}
// ----------------------------------------------------------------------------------------------------


// 2.1.3. Real Array  - OTI Array.
// ****************************************************************************************************
void arrso_matmul_RO_to(const ndarr_t* arr1, arrso_t* arr2, arrso_t* res, dhelpl_t dhl){
        
    uint64_t i, j, k;
    uint64_t lrows, lcols;
    ord_t order;
    sotinum_t tmp;

    // check for dimensions.
    arrso_dimCheck_RO_matmul(arr1, arr2, res);

    lrows = arrso_nd_nrows(arr1);
    lcols = arrso_nd_ncols(arr1);
    order = arrso_get_order( arr2 );

    // Extract temporal 5.
    tmp = soti_get_tmp( 5, order, dhl);

    for ( i = 0; i < lrows; i++){
        
        for( j = 0; j < arr2->ncols; j++){

            soti_set_r( 0.0, &tmp, dhl);

            for( k = 0; k < lcols; k++){

                soti_gem_ro_to(  arrso_nd_get(arr1, i, k),
                                &arr2->p_data[ j + k * arr2->ncols ],
                                &tmp ,&tmp, dhl);
                   
            }

            arrso_set_item_ij_o( &tmp, i, j, res, dhl);

        }

    }

}
// ----------------------------------------------------------------------------------------------------

















// 2.2. Transpose.
// ****************************************************************************************************
void arrso_transpose_to(arrso_t* arr1, arrso_t* res, dhelpl_t dhl){
    
    uint64_t i, j;

    for ( i = 0; i<arr1->nrows; i++){

        for ( j = 0; j<arr1->ncols; j++){
            
            arrso_set_item_ij_o( &arr1->p_data[  j + i*arr1->ncols  ], 
                                 j, i, res, dhl);

        }

    }
    
}
// ----------------------------------------------------------------------------------------------------























// 2.3. Inversion.
// ****************************************************************************************************
int arrso_invert_to(arrso_t* arr1, arrso_t* res, dhelpl_t dhl){

    arrso_t tmpA1 = arrso_init();
    arrso_t eye   = arrso_init();
    arrso_t copy  = arrso_init();
    ord_t order;
    int info;
    sotinum_t tmp1, det;

    // Check dimensions.
    arrso_dimCheck_O_squareness( arr1, res);

    if ( arr1->ncols == 0 ){
        return 0;
    }

    // Larger matrices: block solver on the LAPACK LU factors of the real part, A X = I.
    if ( arr1->ncols > _OTI_LINALG_CLOSED_FORM_MAX || arr1->ncols > 3 ){

        eye  = arrso_eye_bases( arr1->nrows, 0, 0, dhl);
        info = arrso_solve_to( arr1, &eye, res, dhl);
        arrso_free(&eye);

        return info;

    }

    // Closed forms (cofactors / determinant). Singular real part: no inverse.
    if ( arr1->ncols == 1 && arr1->p_data[0].re == 0.0 ){
        arrso_set_nan( res, dhl);
        return 1;
    }

    // The closed forms read arr1 while writing res.
    if ( arr1 == res ){
        copy = arrso_copy( arr1, dhl);
        arr1 = &copy;
    }

    order = arrso_get_order( arr1 );

    tmp1 = soti_get_tmp( 5, order, dhl);
    det  = soti_get_tmp( 8, order, dhl);

    if(arr1->ncols == 1){

        soti_pow_to(&arr1->p_data[0],-1.0,&res->p_data[0],dhl);

    } else if (arr1->ncols == 2){

        arrso_det_to( arr1, &det, dhl); // Get determinant.

        if ( det.re == 0.0 ){
            arrso_free(&copy);
            arrso_set_nan( res, dhl);
            return 1;
        }

        // res->p_data[0] =  arr1->p_data[3]/det;
        soti_div_oo_to(&arr1->p_data[3],&det,&tmp1,dhl);
        soti_set_o( &tmp1, &res->p_data[0],dhl);

        // res->p_data[1] = -arr1->p_data[1]/det;
        soti_div_oo_to(&arr1->p_data[1],&det,&tmp1,dhl);
        soti_set_o( &tmp1, &res->p_data[1],dhl);
        soti_neg_to(&res->p_data[1],&res->p_data[1],dhl);

        // res->p_data[2] = -arr1->p_data[2]/det;
        soti_div_oo_to(&arr1->p_data[2],&det,&tmp1,dhl);
        soti_set_o( &tmp1, &res->p_data[2],dhl);
        soti_neg_to(&res->p_data[2],&res->p_data[2],dhl);

        // res->p_data[3] =  arr1->p_data[0]/det;
        soti_div_oo_to(&arr1->p_data[0],&det,&tmp1,dhl);
        soti_set_o( &tmp1, &res->p_data[3],dhl);

    } else if (arr1->ncols == 3){
        
        tmpA1 = arrso_zeros_bases( 2, 2, 0, 0,dhl );
        tmpA1.p_data[0] = soti_get_tmp(  9, order, dhl);
        tmpA1.p_data[1] = soti_get_tmp( 10, order, dhl);
        tmpA1.p_data[2] = soti_get_tmp( 11, order, dhl);
        tmpA1.p_data[3] = soti_get_tmp( 12, order, dhl);
        
        arrso_det_to( arr1, &det, dhl); // Get determinant.

        if ( det.re == 0.0 ){
            arrso_free(&tmpA1);
            arrso_free(&copy);
            arrso_set_nan( res, dhl);
            return 1;
        }
        
        // Set position 0,0
        // tmpA1.p_data[0] = arr1->p_data[4];
        soti_set_o( &arr1->p_data[4], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[5];
        soti_set_o( &arr1->p_data[5], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[7];
        soti_set_o( &arr1->p_data[7], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[8];
        soti_set_o( &arr1->p_data[8], &tmpA1.p_data[3],dhl);
        
        
        
        
        // res->p_data[0] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[0], dhl);

        

        // Set position 0,1
        // tmpA1.p_data[0] = arr1->p_data[2];
        soti_set_o( &arr1->p_data[2], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[1];
        soti_set_o( &arr1->p_data[1], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[8];
        soti_set_o( &arr1->p_data[8], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[7];
        soti_set_o( &arr1->p_data[7], &tmpA1.p_data[3],dhl);

        
        // res->p_data[1] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[1], dhl);




        // Set position 0,2
        // tmpA1.p_data[0] = arr1->p_data[1];
        soti_set_o( &arr1->p_data[1], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[2];
        soti_set_o( &arr1->p_data[2], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[4];
        soti_set_o( &arr1->p_data[4], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[5];
        soti_set_o( &arr1->p_data[5], &tmpA1.p_data[3],dhl);
        
        // res->p_data[2] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[2], dhl);



        // Set position 1,0
        // tmpA1.p_data[0] = arr1->p_data[5];
        soti_set_o( &arr1->p_data[5], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[3];
        soti_set_o( &arr1->p_data[3], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[8];
        soti_set_o( &arr1->p_data[8], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[6];
        soti_set_o( &arr1->p_data[6], &tmpA1.p_data[3],dhl);
        
        // res->p_data[3] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[3], dhl);



        // Set position 1,1
        // tmpA1.p_data[0] = arr1->p_data[0];
        soti_set_o( &arr1->p_data[0], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[2];
        soti_set_o( &arr1->p_data[2], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[6];
        soti_set_o( &arr1->p_data[6], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[8];
        soti_set_o( &arr1->p_data[8], &tmpA1.p_data[3],dhl);
        

        // res->p_data[4] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[4], dhl);




        // Set position 1,2
        // tmpA1.p_data[0] = arr1->p_data[2];
        soti_set_o( &arr1->p_data[2], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[0];
        soti_set_o( &arr1->p_data[0], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[5];
        soti_set_o( &arr1->p_data[5], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[3];
        soti_set_o( &arr1->p_data[3], &tmpA1.p_data[3],dhl);
        
        // res->p_data[5] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[5], dhl);





        // Set position 2,0
        // tmpA1.p_data[0] = arr1->p_data[3];
        soti_set_o( &arr1->p_data[3], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[4];
        soti_set_o( &arr1->p_data[4], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[6];
        soti_set_o( &arr1->p_data[6], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[7];
        soti_set_o( &arr1->p_data[7], &tmpA1.p_data[3],dhl);
        
        // res->p_data[6] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[6], dhl);




        // Set position 2,1
        // tmpA1.p_data[0] = arr1->p_data[1];
        soti_set_o( &arr1->p_data[1], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[0];
        soti_set_o( &arr1->p_data[0], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[7];
        soti_set_o( &arr1->p_data[7], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[6];
        soti_set_o( &arr1->p_data[6], &tmpA1.p_data[3],dhl);
        
        // res->p_data[7] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[7], dhl);




        // Set position 2,2
        // tmpA1.p_data[0] = arr1->p_data[0];
        soti_set_o( &arr1->p_data[0], &tmpA1.p_data[0],dhl);
        // tmpA1.p_data[1] = arr1->p_data[1];
        soti_set_o( &arr1->p_data[1], &tmpA1.p_data[1],dhl);
        // tmpA1.p_data[2] = arr1->p_data[3];
        soti_set_o( &arr1->p_data[3], &tmpA1.p_data[2],dhl);
        // tmpA1.p_data[3] = arr1->p_data[4];
        soti_set_o( &arr1->p_data[4], &tmpA1.p_data[3],dhl);

        // res->p_data[8] = darr_det( &tmpA1 )/det;
        arrso_det_to(  &tmpA1, &tmp1,                  dhl);
        soti_div_oo_to( &tmp1,  &det, &res->p_data[8], dhl);

        arrso_free(&tmpA1);

    } 

    arrso_free(&copy);

    return 0;

}
// ----------------------------------------------------------------------------------------------------






















// 2.4. Determinant.

// ****************************************************************************************************
static int arrso_det_lu_to(arrso_t* arr1, sotinum_t* res, dhelpl_t dhl){
    // det A = sign(P) prod_i U_ii, from arrso_lu_factor_to. A singular real part is not supported
    // (known limitation): the status is returned and res is set to NaN.

    uint64_t  i, n = arr1->nrows;
    int       info, npiv = 0;
    int32_t*  ipiv;
    ord_t     order;
    arrso_t   LU = arrso_init();
    sotinum_t tmp1, tmp2;

    ipiv = (int32_t*)malloc( n * sizeof(int32_t) );
    if ( ipiv == NULL ){
        soti_set_r( NAN, res, dhl);
        return OTI_LINALG_ERR_MEMORY;
    }

    LU   = arrso_zeros_bases( n, n, 0, 0, dhl);
    info = arrso_lu_factor_to( arr1, &LU, ipiv, dhl);

    if ( info != 0 ){
        soti_set_r( NAN, res, dhl);
    } else {

        order = MAX( arrso_get_order( arr1 ), arrso_get_order( &LU ) );
        tmp1  = soti_get_tmp( 5, order, dhl);
        tmp2  = soti_get_tmp( 6, order, dhl);

        // tmp1 = prod_i U_ii
        soti_set_o( &LU.p_data[0], &tmp1, dhl);
        for (i = 1; i < n; i++){
            soti_mul_oo_to( &tmp1, &LU.p_data[ i + i*n ], &tmp2, dhl);
            soti_set_o( &tmp2, &tmp1, dhl);
        }

        // sign(P) = (-1)^(number of actual interchanges)
        for (i = 0; i < n; i++){
            if ( (uint64_t)ipiv[i] != i + 1 ){
                npiv++;
            }
        }
        if ( npiv % 2 ){
            soti_neg_to( &tmp1, &tmp1, dhl);
        }

        soti_set_o( &tmp1, res, dhl);

    }

    free(ipiv);
    arrso_free(&LU);

    return info;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
int arrso_det_to(arrso_t* arr1, sotinum_t* res, dhelpl_t dhl){
    
    uint64_t i, j;

    ord_t order;
    sotinum_t tmp1, tmp2, tmp3;

    // Check dimensions.
    arrso_dimCheck_O_squareness( arr1, arr1);

    if ( arr1->ncols == 0 ){
        soti_set_r( 1.0, res, dhl);
        return 0;
    }

    // Larger matrices: det A = sign(P) prod_i U_ii from the OTI LU factorization.
    if ( arr1->ncols > _OTI_LINALG_CLOSED_FORM_MAX || arr1->ncols > 3 ){
        return arrso_det_lu_to( arr1, res, dhl);
    }
    
    order = arrso_get_order( arr1 );

    // Extract temporal 5.
    tmp1 = soti_get_tmp( 5, order, dhl);
    tmp2 = soti_get_tmp( 6, order, dhl);
    tmp3 = soti_get_tmp( 7, order, dhl);

    if ( arr1->ncols == 1 ){

        soti_copy_to(&arr1->p_data[0], res, dhl);

    } else if (arr1->ncols == 2){

        soti_mul_oo_to(
            &arr1->p_data[0],
            &arr1->p_data[3],
            &tmp1,
            dhl   ); 

        soti_mul_oo_to(
            &arr1->p_data[1],
            &arr1->p_data[2],
            &tmp2,
            dhl   ); 

        soti_sub_oo_to(
            &tmp1,
            &tmp2,
            res,
            dhl);

    } else if (arr1->ncols == 3){
        
        // Rule of Sarrus (3x3 only).
        // tmp3 = 0
        soti_set_r( 0.0, &tmp3, dhl);

        for (j=0; j<arr1->ncols; j++){
            
            // tmp1 = arr1->p_data[j]
            soti_set_o(&arr1->p_data[j], &tmp1, dhl);

            for (i=1; i<arr1->nrows; i++){        
                
                //tmp2 = tmp1 * arr1->p_data[ ( (i+j)%arr1->ncols ) + i*arr1->ncols];
                soti_mul_oo_to(
                    &tmp1,
                    &arr1->p_data[ ( (i+j)%arr1->ncols ) + i*arr1->ncols],
                    &tmp2,
                    dhl   ); 

                soti_set_o( &tmp2, &tmp1, dhl);

            }

            // tmp2 = tmp3 + tmp1;
            soti_sum_oo_to(
                &tmp1,
                &tmp3,
                &tmp2,
                dhl   );

            // tmp3 = tmp2;
            soti_set_o( &tmp2, &tmp3, dhl);             

        }
        
        for ( j = 0; j<arr1->ncols; j++){
            
            // tmp1 = arr1->p_data[arr1->ncols-1-j];
            soti_set_o(&arr1->p_data[arr1->ncols-1-j], &tmp1, dhl);
            
            for ( i = 1; i<arr1->nrows; i++){        
                
                // tmp1 *= arr1->p_data[ (arr1->ncols-1 - (i+j)%arr1->ncols ) + i*arr1->ncols];
                soti_mul_oo_to(
                    &tmp1,
                    &arr1->p_data[ (arr1->ncols-1 - (i+j)%arr1->ncols ) + i*arr1->ncols],
                    &tmp2,
                    dhl   ); 

                soti_set_o( &tmp2, &tmp1, dhl);

            }

            // tmp2 = tmp3 - tmp1;
            soti_sub_oo_to(
                &tmp3,
                &tmp1,
                &tmp2,
                dhl   );

            // tmp3 = tmp2;
            soti_set_o( &tmp2, &tmp3, dhl);  

        }

        // res = tmp3
        soti_set_o(&tmp3, res, dhl);

    }

    return 0;

}
// ----------------------------------------------------------------------------------------------------





// 2.5. Norm

// ****************************************************************************************************
void arrso_norm_to(arrso_t* arr1, sotinum_t* res, dhelpl_t dhl){
    
    
    uint64_t i;
    ord_t order;
    sotinum_t tmp1, tmp2, tmp3;

    order = arrso_get_order( arr1 );

    tmp1 = soti_get_tmp( 5, order, dhl);
    tmp2 = soti_get_tmp( 6, order, dhl);
    tmp3 = soti_get_tmp( 7, order, dhl);
    
    soti_set_r( 0.0, &tmp3, dhl);    
    // 
    for( i = 0; i<arr1->size; i++){

        // tmp1 = (arr1->p_data[i])^2.0;
        soti_pow_to( &arr1->p_data[i], 2.0, &tmp1, dhl);
        
        // tmp2 = tmp3 + tmp1;
        soti_sum_oo_to( &tmp1, &tmp3, &tmp2, dhl);

        // tmp3 = tmp2;
        soti_set_o( &tmp2, &tmp3, dhl);
    
    }

    // res = sqrt(tmp3);
    soti_sqrt_to(&tmp3, res, dhl);
    
}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void arrso_pnorm_to(arrso_t* arr1, coeff_t p, sotinum_t* res, dhelpl_t dhl){
    
    
    uint64_t i;
    ord_t order;
    sotinum_t tmp1, tmp2, tmp3;

    order = arrso_get_order( arr1 );

    tmp1 = soti_get_tmp( 5, order, dhl);
    tmp2 = soti_get_tmp( 6, order, dhl);
    tmp3 = soti_get_tmp( 7, order, dhl);
    
    soti_set_r( 0.0, &tmp3, dhl);    
    // 
    for( i = 0; i<arr1->size; i++){

        // tmp1 = (arr1->p_data[i])^p;
        soti_abs_to( &arr1->p_data[i], &tmp2, dhl);
        soti_pow_to( &tmp2, p, &tmp1, dhl);
        
        // tmp2 = tmp3 + tmp1;
        soti_sum_oo_to( &tmp1, &tmp3, &tmp2, dhl);

        // tmp3 = tmp2;
        soti_set_o( &tmp2, &tmp3, dhl);
    
    }

    // res = (tmp3)^(1/p);
    soti_pow_to(&tmp3, 1.0/p, res, dhl);
    
}
// ----------------------------------------------------------------------------------------------------








