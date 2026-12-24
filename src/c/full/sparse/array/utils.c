
// ****************************************************************************************************
inline void arrso_dimCheck_OO_elementwise(arrso_t* arr1,arrso_t* arr2,arrso_t* res){

     if( arr1->size  != arr2->size  || 
         arr1->ncols != arr2->ncols ||
         arr1->nrows != arr2->nrows ||
         arr1->size  !=  res->size  || 
         arr1->ncols !=  res->ncols ||
         arr1->nrows !=  res->nrows    ){
        printf("ERROR: Wrong dimensions in elementwise operation between two arrso arrays.\n");
        printf("Exiting from test.\n");
        error_exit(OTI_BadDim);
        // exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void arrso_dimCheck_RO_elementwise(const ndarr_t* arr1, arrso_t* arr2, arrso_t* res){

     uint64_t nrows, ncols, size;

     arrso_nd_check_real(arr1, "arrso_dimCheck_RO_elementwise");
     nrows = arrso_nd_nrows(arr1);
     ncols = arrso_nd_ncols(arr1);
     size  = nrows * ncols;

     if( size  != arr2->size  || 
         ncols != arr2->ncols ||
         nrows != arr2->nrows ||
         size  !=  res->size  || 
         ncols !=  res->ncols ||
         nrows !=  res->nrows    ){
        printf("ERROR: Wrong dimensions in elementwise operation between arrso and real arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
inline void arrso_dimCheck_OO_matmul( arrso_t* arr1, arrso_t* arr2, arrso_t* res){

     if( arr1->ncols != arr2->nrows ||
         arr1->nrows !=  res->nrows || 
         arr2->ncols !=  res->ncols    ){
        printf("lhs(%" PRIu64 ",%" PRIu64 "), rhs(%" PRIu64 ",%" PRIu64 "), res(%" PRIu64 ",%" PRIu64 ")\n",
            arr1->nrows,arr1->ncols, 
            arr2->nrows,arr2->ncols,
             res->nrows, res->ncols  );
        printf("ERROR: Wrong dimensions in matmul-like operation between two arrso arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void arrso_dimCheck_RO_matmul(const ndarr_t* arr1, arrso_t* arr2, arrso_t* res){

     uint64_t nrows, ncols;

     arrso_nd_check_real(arr1, "arrso_dimCheck_RO_matmul");
     nrows = arrso_nd_nrows(arr1);
     ncols = arrso_nd_ncols(arr1);

     if( ncols != arr2->nrows ||
         nrows !=  res->nrows || 
         arr2->ncols !=  res->ncols    ){
        printf("ERROR: Wrong dimensions in matmul-like operation between ndarr and arrso arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void arrso_dimCheck_OR_matmul(arrso_t* arr1, const ndarr_t* arr2, arrso_t* res){

     uint64_t nrows, ncols;

     arrso_nd_check_real(arr2, "arrso_dimCheck_OR_matmul");
     nrows = arrso_nd_nrows(arr2);
     ncols = arrso_nd_ncols(arr2);

     if( arr1->ncols != nrows ||
         arr1->nrows !=  res->nrows || 
         ncols !=  res->ncols    ){
        printf("ERROR: Wrong dimensions in matmul-like operation between arrso and ndarr arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void arrso_dimCheck_OO_samesize( arrso_t* arr1, arrso_t* arr2){

     if( arr1->size != arr2->size ){
        printf("ERROR: Arrays don't have the same number of elements.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void arrso_dimCheck_RO_samesize(const ndarr_t* arr1, arrso_t* arr2){

     arrso_nd_check_real(arr1, "arrso_dimCheck_RO_samesize");

     if( arrso_nd_size(arr1) != arr2->size ){
        printf("ERROR: Arrays don't have the same number of elements.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void arrso_dimCheck_O_squareness( arrso_t* arr1, arrso_t* res){

     if( arr1->nrows != arr1->ncols ||
         arr1->nrows !=  res->nrows || 
         arr1->ncols !=  res->ncols    ){
        printf("ERROR: Arrso array not square.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
ord_t arrso_get_order( arrso_t* arr ){
    
    ord_t order = 0;
    uint64_t i;

    // Finds the maximum order in the array.
    for( i=0; i<arr->size; i++ ){
        
        order = MAX(order,arr->p_data[i].trc_order);
    
    }

    return order;
    
}
// ----------------------------------------------------------------------------------------------------



// ****************************************************************************************************
void arrso_get_active_bases(arrso_t* arr, imdir_t* list_vals, dhelpl_t dhl){
    
    uint64_t i;
    
    // Finds the active imaginary directions in the array.
    for( i=0; i<arr->size; i++ ){
        
        soti_get_active_bases( &arr->p_data[i], list_vals, dhl);
    
    }
    
}
// ----------------------------------------------------------------------------------------------------




