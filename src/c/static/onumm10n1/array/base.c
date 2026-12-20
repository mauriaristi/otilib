// Static array base functions on the fixed-(k, p) dense SoA layout (array/kernels.c). Elementwise
// operations walk the elements in storage order (all operands of one call have the same shape, so the
// same order); matrix indices go through oarrm10n1_at() and the 1.x row-major linear index through
// oarrm10n1_at_rm().

// ****************************************************************************************************
void oarrm10n1_taylor_integrate_to( coeff_t* deltas, oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr,res,res);

    for (i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_taylor_integrate_to( deltas, &x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_taylor_integrate( coeff_t* deltas, oarrm10n1_t* arr){

    oarrm10n1_t res;

    res = oarrm10n1_zeros( oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_taylor_integrate_to( deltas, arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_get_order_im_to( ord_t order, oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr,res,res);

    for (i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_get_order_im_to( order, &x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_get_order_im( ord_t order, oarrm10n1_t* arr){

    oarrm10n1_t res;

    res = oarrm10n1_zeros( oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_get_order_im_to( order, arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_truncate_im_to( imdir_t idx, ord_t order, oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    oarrm10n1_dimCheck_OO_elementwise(arr,res,res);

    for (i = 0; i < oarr_size(arr); i++){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_truncate_im_to( idx, order, &x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_truncate_im( imdir_t idx, ord_t order, oarrm10n1_t* arr){

    oarrm10n1_t res;

    res = oarrm10n1_zeros( oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_truncate_im_to( idx, order, arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// Copy operations.
// ****************************************************************************************************
void oarrm10n1_copy_to(oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t n = oarr_size(arr), d;

    if (oarr_nrows(res) != oarr_nrows(arr) || oarr_ncols(res) != oarr_ncols(arr)){
        printf("ERROR: Assignment mismatch in dimensions. Check destination.\n");
        exit(OTI_undetErr);
    }

    if (n == 0 || oarrm10n1_alias(arr, res)){
        return;
    }

    for (d = 0; d < ONUMM10N1_NBLOCKS; d++){

        memcpy(oarr_data(res) + d * oarr_bstride(res), oarr_data(arr) + d * oarr_bstride(arr),
               n * sizeof(coeff_t));

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_copy(oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_empty_like(arr);

    oarrm10n1_copy_to(arr,&res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// Setters.
// Setter by one index.

// ****************************************************************************************************
void oarrm10n1_set_all_r( coeff_t num, oarrm10n1_t* arr){

    uint64_t i;

    for (i = 0; i < oarr_size(arr); i++){
        oarrm10n1_scatter_r(num, i, arr);
    }

    oarrm10n1_pin(arr);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_r( coeff_t num, oarrm10n1_t* arr){

    oarrm10n1_set_all_r(num, arr);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_item_i_r( coeff_t num, uint64_t i, oarrm10n1_t* arr){

    if (i < oarr_size(arr)){

        oarrm10n1_scatter_r(num, oarrm10n1_at_rm(arr, i), arr);
        oarrm10n1_pin(arr);

    } else {

        printf("ERROR: Index out of bounds in oarrm10n1_get_item_i(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_item_ij_r( coeff_t num, uint64_t i, uint64_t j, oarrm10n1_t* arr){

    oarrm10n1_set_item_i_r( num, j + i * oarr_ncols(arr), arr);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_all_o( onumm10n1_t* num, oarrm10n1_t* arr){

    uint64_t i;
    onumm10n1_t x = *num;

    for (i = 0; i < oarr_size(arr); i++){
        oarrm10n1_scatter(&x, i, arr);
    }

    oarrm10n1_pin(arr);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_o( onumm10n1_t* num, oarrm10n1_t* arr){

    oarrm10n1_set_all_o(num, arr);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_item_i_o( onumm10n1_t* src, uint64_t i, oarrm10n1_t* arr){

    if (i < oarr_size(arr)){

        oarrm10n1_scatter(src, oarrm10n1_at_rm(arr, i), arr);
        oarrm10n1_pin(arr);

    } else {

        printf("ERROR: Index out of bounds in oarrm10n1_get_item_i(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_item_ij_o( onumm10n1_t* num, uint64_t i, uint64_t j, oarrm10n1_t* arr){

    if ( i < oarr_nrows(arr) && j < oarr_ncols(arr) ){

        oarrm10n1_scatter(num, oarrm10n1_at(arr, i, j), arr);
        oarrm10n1_pin(arr);

    } else {

        printf("ERROR: Index out of bounds in oarrm10n1_get_item_ij(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_slice_O( oarrm10n1_t* arr,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         oarrm10n1_t* res){

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;
    oarrm10n1_t src = oarrm10n1_init();
    onumm10n1_t x;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(arr) != ncols) || ((int64_t)oarr_nrows(arr) != nrows) ){

        printf("ERROR: Wrong dimensions for input array.\n");
        exit(OTI_BadIndx);

    }

    // A value that is the target itself is read from a copy (1.x read and wrote element by element).
    if (oarrm10n1_alias(arr, res)){
        src = oarrm10n1_copy(arr);
        arr = &src;
    }

    ii = starti;

    for ( i = 0; i < nrows; i++){

        jj = startj;

        for ( j = 0; j < ncols; j++){

            oarrm10n1_gather(arr, oarrm10n1_at(arr, (uint64_t)i, (uint64_t)j), &x);
            oarrm10n1_scatter(&x, oarrm10n1_at(res, (uint64_t)ii, (uint64_t)jj), res);

            jj += stepj;

        }

        ii += stepi;

    }

    oarrm10n1_free(&src);
    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_slice_o( onumm10n1_t* num,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         oarrm10n1_t* res){

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;
    onumm10n1_t x = *num;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(res) < ncols) || ((int64_t)oarr_nrows(res) < nrows) ){

        printf("ERROR: Wrong dimensions resulting slicing array.\n");
        exit(OTI_BadIndx);

    }

    ii = starti;

    for ( i = 0; i < nrows; i++){

        jj = startj;

        for ( j = 0; j < ncols; j++){

            oarrm10n1_scatter(&x, oarrm10n1_at(res, (uint64_t)ii, (uint64_t)jj), res);

            jj += stepj;

        }

        ii += stepi;

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_slice_r( coeff_t val,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         oarrm10n1_t* res){

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(res) < ncols) || ((int64_t)oarr_nrows(res) < nrows) ){

        printf("ERROR: Wrong dimensions resulting slicing array.\n");
        exit(OTI_BadIndx);

    }

    ii = starti;

    for ( i = 0; i < nrows; i++){

        jj = startj;

        for ( j = 0; j < ncols; j++){

            oarrm10n1_scatter_r(val, oarrm10n1_at(res, (uint64_t)ii, (uint64_t)jj), res);

            jj += stepj;

        }

        ii += stepi;

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_set_O( oarrm10n1_t* arrin, oarrm10n1_t* arr){

    oarrm10n1_copy_to( arrin, arr);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
darr_t oarrm10n1_get_im(imdir_t idx, ord_t order, oarrm10n1_t* arr){

    darr_t res = darr_zeros( oarr_nrows(arr), oarr_ncols(arr));
    uint64_t i;
    onumm10n1_t x;

    // darr_t is row-major: element i of res is the 1.x linear index i.
    for( i = 0; i < oarr_size(arr) ; i++ ){

        oarrm10n1_gather(arr, oarrm10n1_at_rm(arr, i), &x);
        darr_set_item_i( onumm10n1_get_item( idx, order, &x), i, &res);

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_extract_im(imdir_t idx, ord_t order, oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_zeros( oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_extract_im_to( idx, order, arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_extract_im_to(imdir_t idx, ord_t order, oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    // Check first dimensions.
    oarrm10n1_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_extract_im_to( idx, order, &x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
darr_t oarrm10n1_get_deriv(imdir_t idx, ord_t order, oarrm10n1_t* arr){

    darr_t res = darr_zeros( oarr_nrows(arr), oarr_ncols(arr));
    uint64_t i;
    onumm10n1_t x;

    for( i = 0; i < oarr_size(arr) ; i++ ){

        oarrm10n1_gather(arr, oarrm10n1_at_rm(arr, i), &x);
        darr_set_item_i( onumm10n1_get_deriv( idx, order, &x), i, &res);

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_get_im_o(imdir_t idx, ord_t order, oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_zeros( oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_get_im_to( idx, order, arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_get_im_to(imdir_t idx, ord_t order, oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    // Check first dimensions.
    oarrm10n1_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_get_im_to_o( idx, order, &x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_get_deriv_o(imdir_t idx, ord_t order, oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_zeros( oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_get_deriv_to( idx, order, arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_get_deriv_to(imdir_t idx, ord_t order, oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    // Check first dimensions.
    oarrm10n1_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_get_deriv_to( idx, order, &x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_extract_deriv(imdir_t idx, ord_t order, oarrm10n1_t* arr){

    oarrm10n1_t res = oarrm10n1_zeros( oarr_nrows(arr), oarr_ncols(arr));

    oarrm10n1_extract_deriv_to( idx, order, arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_extract_deriv_to(imdir_t idx, ord_t order, oarrm10n1_t* arr, oarrm10n1_t* res){

    uint64_t i;
    onumm10n1_t x, r;

    // Check first dimensions.
    oarrm10n1_dimCheck_OO_elementwise(arr,arr,res);

    for( i = 0; i < oarr_size(arr) ; i++ ){

        // Start from the result element: a scalar function may leave fields unwritten (1.x
        // wrote into the result element in place).
        oarrm10n1_gather(res, i, &r);
        oarrm10n1_gather(arr, i, &x);
        onumm10n1_extract_deriv_to( idx, order, &x, &r);
        oarrm10n1_scatter(&r, i, res);

    }

    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// Getters.
// ****************************************************************************************************
onumm10n1_t oarrm10n1_get_item_i(oarrm10n1_t* arr, uint64_t i){

    onumm10n1_t res;

    // Check boundness
    if (i < oarr_size(arr)){

        oarrm10n1_gather(arr, oarrm10n1_at_rm(arr, i), &res);

    } else {

        printf("ERROR: Index out of bounds in oarrm10n1_get_item_i(...)\n Exiting...\n");
        exit(OTI_BadIndx);

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
onumm10n1_t oarrm10n1_get_item_ij(oarrm10n1_t* arr, uint64_t i, uint64_t j){

    onumm10n1_t res = oarrm10n1_get_item_i(arr, j + i * oarr_ncols(arr) );

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_get_item_i_to(oarrm10n1_t* arr, uint64_t i, onumm10n1_t* res){

    // Check boundness
    if (i < oarr_size(arr)){

        oarrm10n1_gather(arr, oarrm10n1_at_rm(arr, i), res);

    } else {

        printf("ERROR: Index out of bounds in oarrm10n1_get_item_i_to(...)\n");
        exit(OTI_BadIndx);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_get_item_ij_to(oarrm10n1_t* arr, uint64_t i, uint64_t j, onumm10n1_t* res){

    oarrm10n1_get_item_i_to(arr, j + i * oarr_ncols(arr), res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_get_slice( oarrm10n1_t* arr,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj){

    uint64_t ncols, nrows; // Resulting number of rows and columns
    oarrm10n1_t res;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    res = oarrm10n1_zeros( nrows, ncols);

    oarrm10n1_get_slice_to( arr, starti, stopi, stepi, startj, stopj, stepj, &res);

    return res;
}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_get_slice_to( oarrm10n1_t* arr,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                         oarrm10n1_t* res){

    int64_t ncols = 0, nrows = 0; // Resulting number of rows and columns
    int64_t i, j, ii, jj;
    oarrm10n1_t src = oarrm10n1_init();
    onumm10n1_t x;

    nrows = slice_size(starti, stopi, stepi);
    ncols = slice_size(startj, stopj, stepj);

    // Check dimensions:
    if ( ((int64_t)oarr_ncols(res) != ncols) || ((int64_t)oarr_nrows(res) != nrows) ){

        printf("ERROR: Wrong dimensions resulting slicing array.\n");
        exit(OTI_BadIndx);

    }

    if (oarrm10n1_alias(arr, res)){
        src = oarrm10n1_copy(arr);
        arr = &src;
    }

    ii = starti;

    for ( i = 0; i < nrows; i++){

        jj = startj;

        for ( j = 0; j < ncols; j++){

            oarrm10n1_gather(arr, oarrm10n1_at(arr, (uint64_t)ii, (uint64_t)jj), &x);
            oarrm10n1_scatter(&x, oarrm10n1_at(res, (uint64_t)i, (uint64_t)j), res);

            jj += stepj;

        }

        ii += stepi;

    }

    oarrm10n1_free(&src);
    oarrm10n1_pin(res);

}
// ----------------------------------------------------------------------------------------------------

// Memory management.
// ****************************************************************************************************
oarrm10n1_t oarrm10n1_eye(uint64_t nrows){

    oarrm10n1_t  res;
    uint64_t i;

    res = oarrm10n1_zeros( nrows, nrows);

    for (i = 0; i < nrows; i++){
        oarr_data(&res)[oarrm10n1_at(&res, i, i)] = 1.0;
    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_ones(uint64_t nrows, uint64_t ncols){

    oarrm10n1_t  res;
    uint64_t i;

    res = oarrm10n1_zeros(nrows, ncols);

    for (i = 0; i < oarr_size(&res); i++){
        oarr_data(&res)[i] = 1.0;
    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_zeros(uint64_t nrows, uint64_t ncols){

    return oarrm10n1_createEmpty(nrows, ncols);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_empty_like(oarrm10n1_t* arr){

    return oarrm10n1_createEmpty(oarr_nrows(arr), oarr_ncols(arr));

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
oarrm10n1_t oarrm10n1_createEmpty(uint64_t nrows, uint64_t ncols){

    oarrm10n1_t res;
    oarr_init_empty(&res);

    // nact = 10, trc_order = 1, zero-filled; act_order = trc_order (every block live).
    if (oarr_zeros_to(10, nrows, ncols, 1, &res) != DN_OK){
        printf("ERROR: Not enough memory to handle oarrm10n1.\n Exiting...\n");
        exit(OTI_OutOfMemory);
    }

    oarrm10n1_pin(&res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm10n1_free(oarrm10n1_t* arr){

    oarr_free(arr);

}
// ----------------------------------------------------------------------------------------------------

// Initialization
// ****************************************************************************************************
oarrm10n1_t oarrm10n1_init(void){

    return oarr_init();

}
// ----------------------------------------------------------------------------------------------------
