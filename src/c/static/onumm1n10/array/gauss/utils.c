

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_FF_samesize(feoarrm1n10_t* arr1,feoarrm1n10_t* arr2,feonumm1n10_t* res){

     if( arr1->size != arr2->size || arr1->nip != arr2->nip || arr2->nip != res->nip ){
        printf("ERROR: Wrong dimensions in elementwise operation between two feoarrm1n10 arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_OF_samesize(oarrm1n10_t* arr1,feoarrm1n10_t* arr2, feonumm1n10_t* res){

     if( oarr_size(arr1) != arr2->size || arr2->nip != res->nip ){
        printf("ERROR: Wrong dimensions in elementwise operation between feoarrm1n10 and real arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_RF_samesize(darr_t* arr1, feoarrm1n10_t* arr2, feonumm1n10_t* res){

    if( arr1->size != arr2->size || arr2->nip != res->nip ){
        printf("ERROR: Wrong dimensions in elementwise operation between feoarrm1n10 and real arrays.\n");
        exit(OTI_BadDim);
    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_FF_elementwise(feoarrm1n10_t* arr1,feoarrm1n10_t* arr2,feoarrm1n10_t* res){

     if( arr1->size != arr2->size || arr1->ncols != arr2->ncols || arr1->nrows != arr2->nrows ||
         arr1->size !=  res->size || arr1->ncols !=  res->ncols || arr1->nrows !=  res->nrows ||
         arr1->nip != res->nip || arr2->nip != res->nip                         ){
        printf("ERROR: Wrong dimensions in elementwise operation between two feoarrm1n10 arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_fF_elementwise(feonumm1n10_t* arr1,feoarrm1n10_t* arr2,feoarrm1n10_t* res){

     if( arr2->size !=  res->size || arr2->ncols !=  res->ncols || arr2->nrows !=  res->nrows ||
         arr1->nip != res->nip || arr2->nip != res->nip                         ){
        printf("ERROR: Wrong dimensions in elementwise operation between two feoarrm1n10 arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_Ff_elementwise(feoarrm1n10_t* arr1,feonumm1n10_t* arr2,feoarrm1n10_t* res){

     if( arr1->size !=  res->size || arr1->ncols !=  res->ncols || arr1->nrows !=  res->nrows ||
         arr1->nip != res->nip || arr2->nip != res->nip                         ){
        printf("ERROR: Wrong dimensions in elementwise operation between two feoarrm1n10 arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_OF_elementwise(oarrm1n10_t* arr1,feoarrm1n10_t* arr2, feoarrm1n10_t* res){

     if( oarr_size(arr1) != arr2->size || oarr_ncols(arr1) != arr2->ncols || oarr_nrows(arr1) != arr2->nrows ||
         oarr_size(arr1) !=  res->size || oarr_ncols(arr1) !=  res->ncols || oarr_nrows(arr1) !=  res->nrows ||
         arr2->nip !=  res->nip   ){
        printf("ERROR: Wrong dimensions in elementwise operation between feoarrm1n10 and real arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_RF_elementwise(darr_t* arr1, feoarrm1n10_t* arr2, feoarrm1n10_t* res){

    if( arr1->size != arr2->size || arr1->ncols != arr2->ncols || arr1->nrows != arr2->nrows ||
        arr1->size !=  res->size || arr1->ncols !=  res->ncols || arr1->nrows !=  res->nrows ||
        arr2->nip != res->nip                         ){
        printf("ERROR: Wrong dimensions in elementwise operation between feoarrm1n10 and real arrays.\n");
        exit(OTI_BadDim);
    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_FfO_integrate(feoarrm1n10_t* arr,feonumm1n10_t* num,oarrm1n10_t* res){

     if( arr->size !=  oarr_size(res) || arr->ncols != oarr_ncols(res) || arr->nrows != oarr_nrows(res) ||
         arr->nip != num->nip   ){
        printf("ERROR: Wrong dimensions in integration operation between two feoarrm1n10 arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_FF_matmul( feoarrm1n10_t* arr1, feoarrm1n10_t* arr2, feoarrm1n10_t* res){

    if( arr1->ncols != arr2->nrows ||
        arr1->nrows !=  res->nrows || 
        arr2->ncols !=  res->ncols ||
        arr1->nip !=  res->nip || 
        arr2->nip !=  res->nip      ){
       printf("ERROR: Wrong dimensions in matmul-like operation between two feoarrm1n10 arrays.\n");
       exit(OTI_BadDim);
    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_OF_matmul( oarrm1n10_t* arr1, feoarrm1n10_t* arr2, feoarrm1n10_t* res){

    if( oarr_ncols(arr1) != arr2->nrows ||
        oarr_nrows(arr1) !=  res->nrows || 
        arr2->ncols !=  res->ncols ||
        arr2->nip !=  res->nip      ){
        printf("ERROR: Wrong dimensions in matmul-like operation between darr and feoarrm1n10 arrays.\n");
        exit(OTI_BadDim);
    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_RF_matmul( darr_t* arr1, feoarrm1n10_t* arr2, feoarrm1n10_t* res){

    if( arr1->ncols != arr2->nrows ||
        arr1->nrows !=  res->nrows || 
        arr2->ncols !=  res->ncols ||
        arr2->nip !=  res->nip      ){
        printf("ERROR: Wrong dimensions in matmul-like operation between darr and feoarrm1n10 arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_FO_matmul( feoarrm1n10_t* arr1, oarrm1n10_t* arr2, feoarrm1n10_t* res){

    if( arr1->ncols != oarr_nrows(arr2) ||
        arr1->nrows !=  res->nrows || 
        oarr_ncols(arr2) !=  res->ncols ||
        arr1->nip !=  res->nip    ){
        printf("ERROR: Wrong dimensions in matmul-like operation between feoarrm1n10 and darr arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_FR_matmul( feoarrm1n10_t* arr1, darr_t* arr2, feoarrm1n10_t* res){

    if( arr1->ncols != arr2->nrows ||
        arr1->nrows !=  res->nrows || 
        arr2->ncols !=  res->ncols ||
        arr1->nip !=  res->nip     ){
        printf("ERROR: Wrong dimensions in matmul-like operation between feoarrm1n10 and darr arrays.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_F_squareness( feoarrm1n10_t* arr1, feoarrm1n10_t* res){

    if( arr1->ncols != arr1->nrows ||
        arr1->nrows !=  res->nrows || 
        arr1->ncols !=  res->ncols ||
        arr1->nip !=  res->nip   ){
        printf("ERROR: feoarrm1n10 array not square.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
inline void feoarrm1n10_dimCheck_F_transpose( feoarrm1n10_t* arr1, feoarrm1n10_t* res){

    if( arr1->nrows !=  res->ncols || 
        arr1->ncols !=  res->nrows ||
        arr1->nip !=  res->nip   ){
        printf("ERROR: feoarrm1n10 array not compliant with transpose operation.\n");
        exit(OTI_BadDim);
     }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void feoarrm1n10_get_active_bases(feoarrm1n10_t* arr, imdir_t* list_vals){
    
    uint64_t i;
    
    // Finds the active imaginary directions in the array.
    for( i=0; i<arr->nip; i++ ){
        
        oarrm1n10_get_active_bases( &arr->p_data[i], list_vals);
    
    }
    
}
// ----------------------------------------------------------------------------------------------------

