// Real Gauss array (fedarr_t) dimension checkers.

// ****************************************************************************************************
static inline void rfna_r_shape(const ndarr_t* r, uint64_t* nrows, uint64_t* ncols){

    if (r == NULL || r->ndim < 0 || r->ndim > 2){

        *nrows = 0u;
        *ncols = 0u;
        return;

    }

    if (r->ndim == 0){

        *nrows = 1u;
        *ncols = 1u;

    } else if (r->ndim == 1){

        *nrows = (uint64_t)r->shape[0];
        *ncols = 1u;

    } else {

        *nrows = (uint64_t)r->shape[0];
        *ncols = (uint64_t)r->shape[1];

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_FF_samesize(fedarr_t* arr1, fedarr_t* arr2, fednum_t* res){

    if (fedarr_size(arr1) != fedarr_size(arr2) ||
        fedarr_nip(arr1) != fedarr_nip(arr2) ||
        fedarr_nip(arr2) != fednum_nip(res)){

        printf("ERROR: Wrong dimensions in elementwise operation between two fedarr arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_RF_samesize(const ndarr_t* arr1, fedarr_t* arr2, fednum_t* res){

    uint64_t r1, c1;

    rfna_r_shape(arr1, &r1, &c1);

    if (r1 * c1 != fedarr_size(arr2) || fedarr_nip(arr2) != fednum_nip(res)){

        printf("ERROR: Wrong dimensions in elementwise operation between fedarr and real arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_FF_elementwise(fedarr_t* arr1, fedarr_t* arr2, fedarr_t* res){

    if (!rfna_same_shape(arr1, arr2) || !rfna_same_shape(arr1, res)){

        printf("ERROR: Wrong dimensions in elementwise operation between two fedarr arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_fF_elementwise(fednum_t* num1, fedarr_t* arr2, fedarr_t* res){

    if (!rfna_same_shape(arr2, res) || fednum_nip(num1) != fedarr_nip(arr2)){

        printf("ERROR: Wrong dimensions in elementwise operation between fednum and fedarr arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_Ff_elementwise(fedarr_t* arr1, fednum_t* num2, fedarr_t* res){

    if (!rfna_same_shape(arr1, res) || fedarr_nip(arr1) != fednum_nip(num2)){

        printf("ERROR: Wrong dimensions in elementwise operation between fedarr and fednum arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_RF_elementwise(const ndarr_t* arr1, fedarr_t* arr2, fedarr_t* res){

    uint64_t r1, c1;

    rfna_r_shape(arr1, &r1, &c1);

    if (r1 != fedarr_nrows(arr2) || c1 != fedarr_ncols(arr2) || !rfna_same_shape(arr2, res)){

        printf("ERROR: Wrong dimensions in elementwise operation between fedarr and real arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_FfR_integrate(fedarr_t* arr, fednum_t* num, const ndarr_t* res){

    uint64_t rr, rc;

    rfna_r_shape(res, &rr, &rc);

    if (fedarr_nrows(arr) != rr || fedarr_ncols(arr) != rc ||
        fedarr_nip(arr) != fednum_nip(num)){

        printf("ERROR: Wrong dimensions in integration operation between fedarr and fednum.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_FF_matmul(fedarr_t* lhs, fedarr_t* rhs, fedarr_t* res){

    if (fedarr_ncols(lhs) != fedarr_nrows(rhs) ||
        fedarr_nrows(lhs) != fedarr_nrows(res) ||
        fedarr_ncols(rhs) != fedarr_ncols(res) ||
        fedarr_nip(lhs) != fedarr_nip(res) ||
        fedarr_nip(rhs) != fedarr_nip(res)){

        printf("ERROR: Wrong dimensions in matmul-like operation between two fedarr arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_RF_matmul(const ndarr_t* lhs, fedarr_t* rhs, fedarr_t* res){

    uint64_t lr, lc;

    rfna_r_shape(lhs, &lr, &lc);

    if (lc != fedarr_nrows(rhs) ||
        lr != fedarr_nrows(res) ||
        fedarr_ncols(rhs) != fedarr_ncols(res) ||
        fedarr_nip(rhs) != fedarr_nip(res)){

        printf("ERROR: Wrong dimensions in matmul-like operation between real and fedarr arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_FR_matmul(fedarr_t* lhs, const ndarr_t* rhs, fedarr_t* res){

    uint64_t rr, rc;

    rfna_r_shape(rhs, &rr, &rc);

    if (fedarr_ncols(lhs) != rr ||
        fedarr_nrows(lhs) != fedarr_nrows(res) ||
        rc != fedarr_ncols(res) ||
        fedarr_nip(lhs) != fedarr_nip(res)){

        printf("ERROR: Wrong dimensions in matmul-like operation between fedarr and real arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_F_squareness(fedarr_t* arr1, fedarr_t* res){

    if (fedarr_ncols(arr1) != fedarr_nrows(arr1) || !rfna_same_shape(arr1, res)){

        printf("ERROR: fedarr array not square.\n");

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dimCheck_F_transpose(fedarr_t* arr1, fedarr_t* res){

    if (fedarr_nrows(arr1) != fedarr_ncols(res) ||
        fedarr_ncols(arr1) != fedarr_nrows(res) ||
        fedarr_nip(arr1) != fedarr_nip(res)){

        printf("ERROR: fedarr array not compliant with transpose operation.\n");

    }

}
// ----------------------------------------------------------------------------------------------------
