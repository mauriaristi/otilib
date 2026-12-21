#ifndef OTI_REAL_ARRAY_GAUSS_STRUCTURES_H
#define OTI_REAL_ARRAY_GAUSS_STRUCTURES_H

// ----------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        --------------------------------------
// ----------------------------------------------------------------------------------------------------

typedef struct {
    ndarr_t nd; ///< Shape (nip, nrows, ncols), OTI_F64, F-order (points fastest).
} fedarr_t;     ///< Gauss array of real array.

// ----------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ---------------------------------------
// ----------------------------------------------------------------------------------------------------

static inline uint64_t fedarr_nip(const fedarr_t* arr){
    return (arr == NULL || arr->nd.ndim != 3) ? 0u : (uint64_t)arr->nd.shape[0];
}

static inline uint64_t fedarr_nrows(const fedarr_t* arr){
    return (arr == NULL || arr->nd.ndim != 3) ? 0u : (uint64_t)arr->nd.shape[1];
}

static inline uint64_t fedarr_ncols(const fedarr_t* arr){
    return (arr == NULL || arr->nd.ndim != 3) ? 0u : (uint64_t)arr->nd.shape[2];
}

static inline uint64_t fedarr_size(const fedarr_t* arr){
    return (arr == NULL || arr->nd.ndim != 3) ? 0u
         : (uint64_t)arr->nd.shape[1] * (uint64_t)arr->nd.shape[2];
}

static inline coeff_t* fedarr_data(const fedarr_t* arr){
    if (arr == NULL || arr->nd.ndim != 3 ||
        arr->nd.shape[0] <= 0 || arr->nd.shape[1] <= 0 || arr->nd.shape[2] <= 0){
        return NULL;
    }
    return nd_f64(&arr->nd);
}

static inline void fedarr_init_empty(fedarr_t* arr){
    if (arr != NULL){
        nd_init_empty(&arr->nd);
    }
}

#endif
