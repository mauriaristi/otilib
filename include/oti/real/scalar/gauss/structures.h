#ifndef OTI_REAL_SCALAR_GAUSS_STRUCTURES_H
#define OTI_REAL_SCALAR_GAUSS_STRUCTURES_H

// ----------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        --------------------------------------
// ----------------------------------------------------------------------------------------------------

typedef struct {
    ndarr_t nd; ///< Shape (nip,), OTI_F64, contiguous.
} fednum_t;     ///< Gauss structure of real scalar.

// ----------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ---------------------------------------
// ----------------------------------------------------------------------------------------------------

static inline uint64_t fednum_nip(const fednum_t* num){
    return (num == NULL || num->nd.ndim < 1) ? 0u : (uint64_t)num->nd.shape[0];
}

static inline coeff_t* fednum_data(const fednum_t* num){
    if (num == NULL || num->nd.ndim < 1 || num->nd.shape[0] <= 0){
        return NULL;
    }
    return nd_f64(&num->nd);
}

static inline void fednum_init_empty(fednum_t* num){
    if (num != NULL){
        nd_init_empty(&num->nd);
    }
}

#endif
