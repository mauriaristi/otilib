// Real Gauss array (fedarr_t) math functions over ndarr_t.

#define RFNA_DEF_UNARY(name, expr)                                                                  \
    void fedarr_##name##_to(fedarr_t* arr, fedarr_t* res){                                          \
        int64_t        nip, nrows, ncols, i, j, k;                                                  \
        int64_t        as0, as1, as2, rs0, rs1, rs2;                                                \
        const coeff_t* ad;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfna_same_shape(arr, res) || !rfna_writable(res)){ return; }                           \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&arr->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);     \
            if (fedarr_data(&tmp) != NULL){                                                         \
                fedarr_##name##_to(arr, &tmp);                                                      \
                fedarr_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fedarr_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        ad = fedarr_data(arr); rd = fedarr_data(res);                                               \
        if (ad == NULL || rd == NULL){ return; }                                                    \
        if (rfna_is_f_contig(arr) && rfna_is_f_contig(res)){                                        \
            int64_t n = nip * nrows * ncols;                                                        \
            for (k = 0; k < n; k++){ coeff_t x = ad[k]; rd[k] = (expr); }                           \
            return;                                                                                 \
        }                                                                                           \
        as0 = arr->nd.strides[0]; as1 = arr->nd.strides[1]; as2 = arr->nd.strides[2];               \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                const coeff_t* ap = ad + i * as1 + j * as2;                                         \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ coeff_t x = ap[k * as0]; rp[k * rs0] = (expr); }         \
            }                                                                                       \
        }                                                                                           \
    }                                                                                               \
    fedarr_t fedarr_##name(fedarr_t* arr){                                                          \
        fedarr_t res = fedarr_init();                                                               \
        if (arr == NULL || arr->nd.ndim != 3){ return res; }                                        \
        res = fedarr_createEmpty(fedarr_nrows(arr), fedarr_ncols(arr), fedarr_nip(arr));            \
        fedarr_##name##_to(arr, &res);                                                              \
        return res;                                                                                 \
    }

RFNA_DEF_UNARY(erf,   erf(x))
RFNA_DEF_UNARY(atanh, atanh(x))
RFNA_DEF_UNARY(asinh, asinh(x))
RFNA_DEF_UNARY(acosh, acosh(x))
RFNA_DEF_UNARY(tanh,  tanh(x))
RFNA_DEF_UNARY(cbrt,  cbrt(x))
RFNA_DEF_UNARY(sqrt,  sqrt(x))
RFNA_DEF_UNARY(cosh,  cosh(x))
RFNA_DEF_UNARY(sinh,  sinh(x))
RFNA_DEF_UNARY(asin,  asin(x))
RFNA_DEF_UNARY(acos,  acos(x))
RFNA_DEF_UNARY(atan,  atan(x))
RFNA_DEF_UNARY(tan,   tan(x))
RFNA_DEF_UNARY(cos,   cos(x))
RFNA_DEF_UNARY(sin,   sin(x))
RFNA_DEF_UNARY(log10, log10(x))
RFNA_DEF_UNARY(log,   log(x))
RFNA_DEF_UNARY(exp,   exp(x))

#undef RFNA_DEF_UNARY

// ****************************************************************************************************
fedarr_t fedarr_logb(fedarr_t* arr, double base){

    fedarr_t res = fedarr_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    res = fedarr_createEmpty(fedarr_nrows(arr), fedarr_ncols(arr), fedarr_nip(arr));
    fedarr_logb_to(arr, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_logb_to(fedarr_t* arr, double base, fedarr_t* res){

    int64_t        nip, nrows, ncols, i, j, k;
    int64_t        as0, as1, as2, rs0, rs1, rs2;
    const coeff_t* ad;
    coeff_t*       rd;
    coeff_t        lbase = log(base);

    if (!rfna_same_shape(arr, res) || !rfna_writable(res)){

        return;

    }

    nip   = (int64_t)fedarr_nip(res);
    nrows = (int64_t)fedarr_nrows(res);
    ncols = (int64_t)fedarr_ncols(res);

    if (nip == 0 || nrows == 0 || ncols == 0){

        return;

    }

    if (nd_may_share_memory(&arr->nd, &res->nd) == ND_SHARE_MAYBE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_logb_to(arr, base, &tmp);
            fedarr_copy_to(&tmp, res);

        }

        fedarr_free(&tmp);
        return;

    }

    ad = fedarr_data(arr);
    rd = fedarr_data(res);

    if (ad == NULL || rd == NULL){

        return;

    }

    if (rfna_is_f_contig(arr) && rfna_is_f_contig(res)){

        int64_t n = nip * nrows * ncols;

        for (k = 0; k < n; k++){

            rd[k] = log(ad[k]) / lbase;

        }

        return;

    }

    as0 = arr->nd.strides[0]; as1 = arr->nd.strides[1]; as2 = arr->nd.strides[2];
    rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            const coeff_t* ap = ad + i * as1 + j * as2;
            coeff_t*       rp = rd + i * rs1 + j * rs2;

            for (k = 0; k < nip; k++){

                rp[k * rs0] = log(ap[k * as0]) / lbase;

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_pow(fedarr_t* arr, double e){

    fedarr_t res = fedarr_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    res = fedarr_createEmpty(fedarr_nrows(arr), fedarr_ncols(arr), fedarr_nip(arr));
    fedarr_pow_to(arr, e, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_pow_to(fedarr_t* arr, double e, fedarr_t* res){

    int64_t        nip, nrows, ncols, i, j, k;
    int64_t        as0, as1, as2, rs0, rs1, rs2;
    const coeff_t* ad;
    coeff_t*       rd;

    if (!rfna_same_shape(arr, res) || !rfna_writable(res)){

        return;

    }

    nip   = (int64_t)fedarr_nip(res);
    nrows = (int64_t)fedarr_nrows(res);
    ncols = (int64_t)fedarr_ncols(res);

    if (nip == 0 || nrows == 0 || ncols == 0){

        return;

    }

    if (nd_may_share_memory(&arr->nd, &res->nd) == ND_SHARE_MAYBE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_pow_to(arr, e, &tmp);
            fedarr_copy_to(&tmp, res);

        }

        fedarr_free(&tmp);
        return;

    }

    ad = fedarr_data(arr);
    rd = fedarr_data(res);

    if (ad == NULL || rd == NULL){

        return;

    }

    if (rfna_is_f_contig(arr) && rfna_is_f_contig(res)){

        int64_t n = nip * nrows * ncols;

        for (k = 0; k < n; k++){

            rd[k] = pow(ad[k], e);

        }

        return;

    }

    as0 = arr->nd.strides[0]; as1 = arr->nd.strides[1]; as2 = arr->nd.strides[2];
    rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            const coeff_t* ap = ad + i * as1 + j * as2;
            coeff_t*       rp = rd + i * rs1 + j * rs2;

            for (k = 0; k < nip; k++){

                rp[k * rs0] = pow(ap[k * as0], e);

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------
