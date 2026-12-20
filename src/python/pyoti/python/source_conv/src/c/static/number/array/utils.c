
// ****************************************************************************************************
void {arr_func}_dimCheck_OO_elementwise({arr_type}* arr1,{arr_type}* arr2,{arr_type}* res){{

     if( oarr_ncols(arr1) != oarr_ncols(arr2) ||
         oarr_nrows(arr1) != oarr_nrows(arr2) ||
         oarr_ncols(arr1) != oarr_ncols(res)  ||
         oarr_nrows(arr1) != oarr_nrows(res)     ){{

        printf("ERROR: Wrong dimensions in elementwise operation between two {arr_func} arrays.\n");
        printf("Exiting from test.\n");
        error_exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dimCheck_RO_elementwise(darr_t* arr1,{arr_type}* arr2, {arr_type}* res){{

     if( arr1->size  != oarr_size(arr2)  ||
         arr1->ncols != oarr_ncols(arr2) ||
         arr1->nrows != oarr_nrows(arr2) ||
         arr1->size  != oarr_size(res)   ||
         arr1->ncols != oarr_ncols(res)  ||
         arr1->nrows != oarr_nrows(res)     ){{

        printf("ERROR: Wrong dimensions in elementwise operation between {arr_func} and real arrays.\n");
        exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dimCheck_OO_matmul( {arr_type}* arr1, {arr_type}* arr2, {arr_type}* res){{

     if( oarr_ncols(arr1) != oarr_nrows(arr2) ||
         oarr_nrows(arr1) != oarr_nrows(res)  ||
         oarr_ncols(arr2) != oarr_ncols(res)     ){{

        printf("lhs(%llu,%llu), rhs(%llu,%llu), res(%llu,%llu)\n",
            (unsigned long long)oarr_nrows(arr1), (unsigned long long)oarr_ncols(arr1),
            (unsigned long long)oarr_nrows(arr2), (unsigned long long)oarr_ncols(arr2),
            (unsigned long long)oarr_nrows(res),  (unsigned long long)oarr_ncols(res));
        printf("ERROR: Wrong dimensions in matmul-like operation between two {arr_func} arrays.\n");
        exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dimCheck_RO_matmul( darr_t* arr1, {arr_type}* arr2, {arr_type}* res){{

     if( arr1->ncols != oarr_nrows(arr2) ||
         arr1->nrows != oarr_nrows(res)  ||
         oarr_ncols(arr2) != oarr_ncols(res) ){{

        printf("ERROR: Wrong dimensions in matmul-like operation between darr and {arr_func} arrays.\n");
        exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dimCheck_OR_matmul( {arr_type}* arr1, darr_t* arr2, {arr_type}* res){{

     if( oarr_ncols(arr1) != arr2->nrows ||
         oarr_nrows(arr1) != oarr_nrows(res) ||
         arr2->ncols != oarr_ncols(res) ){{

        printf("ERROR: Wrong dimensions in matmul-like operation between {arr_func} and darr arrays.\n");
        exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dimCheck_OO_samesize( {arr_type}* arr1, {arr_type}* arr2){{

     if( oarr_size(arr1) != oarr_size(arr2) ){{

        printf("ERROR: Arrays don't have the same number of elements.\n");
        exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dimCheck_RO_samesize( darr_t* arr1, {arr_type}* arr2){{

     if( arr1->size != oarr_size(arr2) ){{

        printf("ERROR: Arrays don't have the same number of elements.\n");
        exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_dimCheck_O_squareness( {arr_type}* arr1, {arr_type}* res){{

     if( oarr_nrows(arr1) != oarr_ncols(arr1) ||
         oarr_nrows(arr1) != oarr_nrows(res)  ||
         oarr_ncols(arr1) != oarr_ncols(res)     ){{

        printf("ERROR: Arrso array not square.\n");
        exit(OTI_BadDim);

     }}

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
ord_t {arr_func}_get_order( {arr_type}* arr ){{

    ord_t order = 0;
    uint64_t i;
    {num_type} x;

    // Finds the maximum order in the array.
    for( i = 0; i < oarr_size(arr); i++ ){{

        {arr_func}_gather(arr, i, &x);
        order = MAX( order, {num_func}_get_order(&x) );

    }}

    return order;

}}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void {arr_func}_get_active_bases({arr_type}* arr, imdir_t* list_vals){{

    uint64_t i;
    {num_type} x;

    // Finds the active imaginary directions in the array.
    for( i = 0; i < oarr_size(arr); i++ ){{

        {arr_func}_gather(arr, i, &x);
        {num_func}_get_active_bases( &x, list_vals);

    }}

}}
// ----------------------------------------------------------------------------------------------------
