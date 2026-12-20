
// ****************************************************************************************************
void oarrm1n20_dimCheck_OO_elementwise(oarrm1n20_t* arr1,oarrm1n20_t* arr2,oarrm1n20_t* res){

     if( oarr_ncols(arr1) != oarr_ncols(arr2) ||
         oarr_nrows(arr1) != oarr_nrows(arr2) ||
         oarr_ncols(arr1) != oarr_ncols(res)  ||
         oarr_nrows(arr1) != oarr_nrows(res)     ){

        printf("ERROR: Wrong dimensions in elementwise operation between two oarrm1n20 arrays.\n");
        printf("Exiting from test.\n");
        error_exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_dimCheck_RO_elementwise(darr_t* arr1,oarrm1n20_t* arr2, oarrm1n20_t* res){

     if( arr1->size  != oarr_size(arr2)  ||
         arr1->ncols != oarr_ncols(arr2) ||
         arr1->nrows != oarr_nrows(arr2) ||
         arr1->size  != oarr_size(res)   ||
         arr1->ncols != oarr_ncols(res)  ||
         arr1->nrows != oarr_nrows(res)     ){

        printf("ERROR: Wrong dimensions in elementwise operation between oarrm1n20 and real arrays.\n");
        exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_dimCheck_OO_matmul( oarrm1n20_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

     if( oarr_ncols(arr1) != oarr_nrows(arr2) ||
         oarr_nrows(arr1) != oarr_nrows(res)  ||
         oarr_ncols(arr2) != oarr_ncols(res)     ){

        printf("lhs(%llu,%llu), rhs(%llu,%llu), res(%llu,%llu)\n",
            (unsigned long long)oarr_nrows(arr1), (unsigned long long)oarr_ncols(arr1),
            (unsigned long long)oarr_nrows(arr2), (unsigned long long)oarr_ncols(arr2),
            (unsigned long long)oarr_nrows(res),  (unsigned long long)oarr_ncols(res));
        printf("ERROR: Wrong dimensions in matmul-like operation between two oarrm1n20 arrays.\n");
        exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_dimCheck_RO_matmul( darr_t* arr1, oarrm1n20_t* arr2, oarrm1n20_t* res){

     if( arr1->ncols != oarr_nrows(arr2) ||
         arr1->nrows != oarr_nrows(res)  ||
         oarr_ncols(arr2) != oarr_ncols(res) ){

        printf("ERROR: Wrong dimensions in matmul-like operation between darr and oarrm1n20 arrays.\n");
        exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_dimCheck_OR_matmul( oarrm1n20_t* arr1, darr_t* arr2, oarrm1n20_t* res){

     if( oarr_ncols(arr1) != arr2->nrows ||
         oarr_nrows(arr1) != oarr_nrows(res) ||
         arr2->ncols != oarr_ncols(res) ){

        printf("ERROR: Wrong dimensions in matmul-like operation between oarrm1n20 and darr arrays.\n");
        exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_dimCheck_OO_samesize( oarrm1n20_t* arr1, oarrm1n20_t* arr2){

     if( oarr_size(arr1) != oarr_size(arr2) ){

        printf("ERROR: Arrays don't have the same number of elements.\n");
        exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_dimCheck_RO_samesize( darr_t* arr1, oarrm1n20_t* arr2){

     if( arr1->size != oarr_size(arr2) ){

        printf("ERROR: Arrays don't have the same number of elements.\n");
        exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_dimCheck_O_squareness( oarrm1n20_t* arr1, oarrm1n20_t* res){

     if( oarr_nrows(arr1) != oarr_ncols(arr1) ||
         oarr_nrows(arr1) != oarr_nrows(res)  ||
         oarr_ncols(arr1) != oarr_ncols(res)     ){

        printf("ERROR: Arrso array not square.\n");
        exit(OTI_BadDim);

     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
ord_t oarrm1n20_get_order( oarrm1n20_t* arr ){

    ord_t order = 0;
    uint64_t i;
    onumm1n20_t x;

    // Finds the maximum order in the array.
    for( i = 0; i < oarr_size(arr); i++ ){

        oarrm1n20_gather(arr, i, &x);
        order = MAX( order, onumm1n20_get_order(&x) );

    }

    return order;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void oarrm1n20_get_active_bases(oarrm1n20_t* arr, imdir_t* list_vals){

    uint64_t i;
    onumm1n20_t x;

    // Finds the active imaginary directions in the array.
    for( i = 0; i < oarr_size(arr); i++ ){

        oarrm1n20_gather(arr, i, &x);
        onumm1n20_get_active_bases( &x, list_vals);

    }

}
// ----------------------------------------------------------------------------------------------------
