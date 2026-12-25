// Real Gauss array (fedarr_t) elementwise algebra and integration over ndarr_t.

// ****************************************************************************************************
fedarr_t fedarr_neg(fedarr_t* arr){

    if (arr == NULL || arr->nd.ndim != 3){

        fedarr_t res;
        fedarr_init_empty(&res);
        return res;

    }

    fedarr_t res = fedarr_createEmpty(fedarr_nrows(arr), fedarr_ncols(arr), fedarr_nip(arr));
    fedarr_neg_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_neg_to(fedarr_t* arr, fedarr_t* res){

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

            fedarr_neg_to(arr, &tmp);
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

            rd[k] = -ad[k];

        }

        return;

    }

    as0 = arr->nd.strides[0];
    as1 = arr->nd.strides[1];
    as2 = arr->nd.strides[2];
    rs0 = res->nd.strides[0];
    rs1 = res->nd.strides[1];
    rs2 = res->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            const coeff_t* ap = ad + i * as1 + j * as2;
            coeff_t*       rp = rd + i * rs1 + j * rs2;

            for (k = 0; k < nip; k++){

                rp[k * rs0] = -ap[k * as0];

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// Macros for FF, fF, Ff, RF, FR, rF, Fr elementwise operations.
#define RFNA_DEF_EW_FF(name, op)                                                                    \
    fedarr_t fedarr_##name##_FF(fedarr_t* lhs, fedarr_t* rhs){                                      \
        if (rhs == NULL || rhs->nd.ndim != 3){                                                      \
            fedarr_t res; fedarr_init_empty(&res); return res;                                      \
        }                                                                                           \
        fedarr_t res = fedarr_createEmpty(fedarr_nrows(rhs), fedarr_ncols(rhs), fedarr_nip(rhs));   \
        fedarr_##name##_FF_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fedarr_##name##_FF_to(fedarr_t* lhs, fedarr_t* rhs, fedarr_t* res){                        \
        int64_t        nip, nrows, ncols, i, j, k;                                                  \
        int64_t        ls0, ls1, ls2, xs0, xs1, xs2, rs0, rs1, rs2;                                 \
        const coeff_t* ld;                                                                          \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfna_same_shape(lhs, rhs) || !rfna_same_shape(rhs, res) ||                             \
            !rfna_writable(res)){ return; }                                                         \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&lhs->nd, &res->nd) == ND_SHARE_MAYBE ||                            \
            nd_may_share_memory(&rhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);     \
            if (fedarr_data(&tmp) != NULL){                                                         \
                fedarr_##name##_FF_to(lhs, rhs, &tmp);                                              \
                fedarr_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fedarr_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        ld = fedarr_data(lhs); xd = fedarr_data(rhs); rd = fedarr_data(res);                        \
        if (ld == NULL || xd == NULL || rd == NULL){ return; }                                      \
        if (rfna_is_f_contig(lhs) && rfna_is_f_contig(rhs) && rfna_is_f_contig(res)){               \
            int64_t n = nip * nrows * ncols;                                                        \
            for (k = 0; k < n; k++){ rd[k] = (ld[k] op xd[k]); }                                    \
            return;                                                                                 \
        }                                                                                           \
        ls0 = lhs->nd.strides[0]; ls1 = lhs->nd.strides[1]; ls2 = lhs->nd.strides[2];               \
        xs0 = rhs->nd.strides[0]; xs1 = rhs->nd.strides[1]; xs2 = rhs->nd.strides[2];               \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                const coeff_t* lp = ld + i * ls1 + j * ls2;                                         \
                const coeff_t* xp = xd + i * xs1 + j * xs2;                                         \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ rp[k * rs0] = (lp[k * ls0] op xp[k * xs0]); }            \
            }                                                                                       \
        }                                                                                           \
    }

#define RFNA_DEF_EW_fF(name, op)                                                                    \
    fedarr_t fedarr_##name##_fF(fednum_t* lhs, fedarr_t* rhs){                                      \
        if (rhs == NULL || rhs->nd.ndim != 3){                                                      \
            fedarr_t res; fedarr_init_empty(&res); return res;                                      \
        }                                                                                           \
        fedarr_t res = fedarr_createEmpty(fedarr_nrows(rhs), fedarr_ncols(rhs), fedarr_nip(rhs));   \
        fedarr_##name##_fF_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fedarr_##name##_fF_to(fednum_t* lhs, fedarr_t* rhs, fedarr_t* res){                        \
        int64_t        nip, nrows, ncols, i, j, k;                                                  \
        int64_t        ls, xs0, xs1, xs2, rs0, rs1, rs2;                                            \
        const coeff_t* ld;                                                                          \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        if (lhs == NULL || !rfna_same_shape(rhs, res) || !rfna_writable(res) ||                     \
            fednum_nip(lhs) != fedarr_nip(rhs)){ return; }                                          \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&lhs->nd, &res->nd) != ND_SHARE_NONE ||                             \
            nd_may_share_memory(&rhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);     \
            if (fedarr_data(&tmp) != NULL){                                                         \
                fedarr_##name##_fF_to(lhs, rhs, &tmp);                                              \
                fedarr_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fedarr_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        ld = fednum_data(lhs); xd = fedarr_data(rhs); rd = fedarr_data(res);                        \
        if (ld == NULL || xd == NULL || rd == NULL){ return; }                                      \
        ls = lhs->nd.strides[0];                                                                    \
        xs0 = rhs->nd.strides[0]; xs1 = rhs->nd.strides[1]; xs2 = rhs->nd.strides[2];               \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                const coeff_t* xp = xd + i * xs1 + j * xs2;                                         \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ rp[k * rs0] = (ld[k * ls] op xp[k * xs0]); }             \
            }                                                                                       \
        }                                                                                           \
    }

#define RFNA_DEF_EW_Ff(name, op)                                                                    \
    fedarr_t fedarr_##name##_Ff(fedarr_t* lhs, fednum_t* rhs){                                      \
        if (lhs == NULL || lhs->nd.ndim != 3){                                                      \
            fedarr_t res; fedarr_init_empty(&res); return res;                                      \
        }                                                                                           \
        fedarr_t res = fedarr_createEmpty(fedarr_nrows(lhs), fedarr_ncols(lhs), fedarr_nip(lhs));   \
        fedarr_##name##_Ff_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fedarr_##name##_Ff_to(fedarr_t* lhs, fednum_t* rhs, fedarr_t* res){                        \
        int64_t        nip, nrows, ncols, i, j, k;                                                  \
        int64_t        ls0, ls1, ls2, xs, rs0, rs1, rs2;                                            \
        const coeff_t* ld;                                                                          \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        if (rhs == NULL || !rfna_same_shape(lhs, res) || !rfna_writable(res) ||                     \
            fednum_nip(rhs) != fedarr_nip(lhs)){ return; }                                          \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&lhs->nd, &res->nd) == ND_SHARE_MAYBE ||                            \
            nd_may_share_memory(&rhs->nd, &res->nd) != ND_SHARE_NONE){                              \
            fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);     \
            if (fedarr_data(&tmp) != NULL){                                                         \
                fedarr_##name##_Ff_to(lhs, rhs, &tmp);                                              \
                fedarr_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fedarr_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        ld = fedarr_data(lhs); xd = fednum_data(rhs); rd = fedarr_data(res);                        \
        if (ld == NULL || xd == NULL || rd == NULL){ return; }                                      \
        ls0 = lhs->nd.strides[0]; ls1 = lhs->nd.strides[1]; ls2 = lhs->nd.strides[2];               \
        xs = rhs->nd.strides[0];                                                                    \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                const coeff_t* lp = ld + i * ls1 + j * ls2;                                         \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ rp[k * rs0] = (lp[k * ls0] op xd[k * xs]); }             \
            }                                                                                       \
        }                                                                                           \
    }

#define RFNA_DEF_EW_RF(name, op)                                                                    \
    fedarr_t fedarr_##name##_RF(const ndarr_t* lhs, fedarr_t* rhs){                                 \
        if (rhs == NULL || rhs->nd.ndim != 3){                                                      \
            fedarr_t res; fedarr_init_empty(&res); return res;                                      \
        }                                                                                           \
        fedarr_t res = fedarr_createEmpty(fedarr_nrows(rhs), fedarr_ncols(rhs), fedarr_nip(rhs));   \
        fedarr_##name##_RF_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fedarr_##name##_RF_to(const ndarr_t* lhs, fedarr_t* rhs, fedarr_t* res){                   \
        int64_t        nip, nrows, ncols, rnrows, rncols, i, j, k;                                  \
        int64_t        sr, sc, xs0, xs1, xs2, rs0, rs1, rs2;                                        \
        const coeff_t* ld;                                                                          \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        ndarr_t        tmp;                                                                         \
        if (!rfna_same_shape(rhs, res) || !rfna_writable(res)){ return; }                           \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (!rfna_r_unpack(lhs, &rnrows, &rncols, &sr, &sc, &ld)){ return; }                        \
        if (rnrows != nrows || rncols != ncols){ return; }                                          \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&rhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fedarr_t tmpf = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);    \
            if (fedarr_data(&tmpf) != NULL){                                                        \
                fedarr_##name##_RF_to(lhs, rhs, &tmpf);                                             \
                fedarr_copy_to(&tmpf, res);                                                         \
            }                                                                                       \
            fedarr_free(&tmpf);                                                                     \
            return;                                                                                 \
        }                                                                                           \
        if (nd_may_share_memory(lhs, &res->nd) != ND_SHARE_NONE){                                   \
            nd_init_empty(&tmp);                                                                    \
            if (nd_copy(NULL, lhs, ND_LAYOUT_C, &tmp) == OTI_OK){                                   \
                fedarr_##name##_RF_to(&tmp, rhs, res);                                              \
                nd_release(&tmp);                                                                   \
            }                                                                                       \
            return;                                                                                 \
        }                                                                                           \
        xd = fedarr_data(rhs); rd = fedarr_data(res);                                               \
        if (ld == NULL || xd == NULL || rd == NULL){ return; }                                      \
        xs0 = rhs->nd.strides[0]; xs1 = rhs->nd.strides[1]; xs2 = rhs->nd.strides[2];               \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                coeff_t        lv = ld[i * sr + j * sc];                                            \
                const coeff_t* xp = xd + i * xs1 + j * xs2;                                         \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ rp[k * rs0] = (lv op xp[k * xs0]); }                     \
            }                                                                                       \
        }                                                                                           \
    }

#define RFNA_DEF_EW_FR(name, op)                                                                    \
    fedarr_t fedarr_##name##_FR(fedarr_t* lhs, const ndarr_t* rhs){                                 \
        if (lhs == NULL || lhs->nd.ndim != 3){                                                      \
            fedarr_t res; fedarr_init_empty(&res); return res;                                      \
        }                                                                                           \
        fedarr_t res = fedarr_createEmpty(fedarr_nrows(lhs), fedarr_ncols(lhs), fedarr_nip(lhs));   \
        fedarr_##name##_FR_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fedarr_##name##_FR_to(fedarr_t* lhs, const ndarr_t* rhs, fedarr_t* res){                   \
        int64_t        nip, nrows, ncols, rnrows, rncols, i, j, k;                                  \
        int64_t        sr, sc, ls0, ls1, ls2, rs0, rs1, rs2;                                        \
        const coeff_t* ld;                                                                          \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        ndarr_t        tmp;                                                                         \
        if (!rfna_same_shape(lhs, res) || !rfna_writable(res)){ return; }                           \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (!rfna_r_unpack(rhs, &rnrows, &rncols, &sr, &sc, &xd)){ return; }                        \
        if (rnrows != nrows || rncols != ncols){ return; }                                          \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&lhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fedarr_t tmpf = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);    \
            if (fedarr_data(&tmpf) != NULL){                                                        \
                fedarr_##name##_FR_to(lhs, rhs, &tmpf);                                             \
                fedarr_copy_to(&tmpf, res);                                                         \
            }                                                                                       \
            fedarr_free(&tmpf);                                                                     \
            return;                                                                                 \
        }                                                                                           \
        if (nd_may_share_memory(rhs, &res->nd) != ND_SHARE_NONE){                                   \
            nd_init_empty(&tmp);                                                                    \
            if (nd_copy(NULL, rhs, ND_LAYOUT_C, &tmp) == OTI_OK){                                   \
                fedarr_##name##_FR_to(lhs, &tmp, res);                                              \
                nd_release(&tmp);                                                                   \
            }                                                                                       \
            return;                                                                                 \
        }                                                                                           \
        ld = fedarr_data(lhs); rd = fedarr_data(res);                                               \
        if (ld == NULL || xd == NULL || rd == NULL){ return; }                                      \
        ls0 = lhs->nd.strides[0]; ls1 = lhs->nd.strides[1]; ls2 = lhs->nd.strides[2];               \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                const coeff_t* lp = ld + i * ls1 + j * ls2;                                         \
                coeff_t        rv = xd[i * sr + j * sc];                                            \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ rp[k * rs0] = (lp[k * ls0] op rv); }                     \
            }                                                                                       \
        }                                                                                           \
    }

#define RFNA_DEF_EW_rF(name, op)                                                                    \
    fedarr_t fedarr_##name##_rF(coeff_t lhs, fedarr_t* rhs){                                        \
        if (rhs == NULL || rhs->nd.ndim != 3){                                                      \
            fedarr_t res; fedarr_init_empty(&res); return res;                                      \
        }                                                                                           \
        fedarr_t res = fedarr_createEmpty(fedarr_nrows(rhs), fedarr_ncols(rhs), fedarr_nip(rhs));   \
        fedarr_##name##_rF_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fedarr_##name##_rF_to(coeff_t lhs, fedarr_t* rhs, fedarr_t* res){                          \
        int64_t        nip, nrows, ncols, i, j, k;                                                  \
        int64_t        xs0, xs1, xs2, rs0, rs1, rs2;                                                \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfna_same_shape(rhs, res) || !rfna_writable(res)){ return; }                           \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&rhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);     \
            if (fedarr_data(&tmp) != NULL){                                                         \
                fedarr_##name##_rF_to(lhs, rhs, &tmp);                                              \
                fedarr_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fedarr_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        xd = fedarr_data(rhs); rd = fedarr_data(res);                                               \
        if (xd == NULL || rd == NULL){ return; }                                                    \
        if (rfna_is_f_contig(rhs) && rfna_is_f_contig(res)){                                        \
            int64_t n = nip * nrows * ncols;                                                        \
            for (k = 0; k < n; k++){ rd[k] = (lhs op xd[k]); }                                      \
            return;                                                                                 \
        }                                                                                           \
        xs0 = rhs->nd.strides[0]; xs1 = rhs->nd.strides[1]; xs2 = rhs->nd.strides[2];               \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                const coeff_t* xp = xd + i * xs1 + j * xs2;                                         \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ rp[k * rs0] = (lhs op xp[k * xs0]); }                    \
            }                                                                                       \
        }                                                                                           \
    }

#define RFNA_DEF_EW_Fr(name, op)                                                                    \
    fedarr_t fedarr_##name##_Fr(fedarr_t* lhs, coeff_t rhs){                                        \
        if (lhs == NULL || lhs->nd.ndim != 3){                                                      \
            fedarr_t res; fedarr_init_empty(&res); return res;                                      \
        }                                                                                           \
        fedarr_t res = fedarr_createEmpty(fedarr_nrows(lhs), fedarr_ncols(lhs), fedarr_nip(lhs));   \
        fedarr_##name##_Fr_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fedarr_##name##_Fr_to(fedarr_t* lhs, coeff_t rhs, fedarr_t* res){                          \
        int64_t        nip, nrows, ncols, i, j, k;                                                  \
        int64_t        ls0, ls1, ls2, rs0, rs1, rs2;                                                \
        const coeff_t* ld;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfna_same_shape(lhs, res) || !rfna_writable(res)){ return; }                           \
        nip = (int64_t)fedarr_nip(res);                                                             \
        nrows = (int64_t)fedarr_nrows(res);                                                         \
        ncols = (int64_t)fedarr_ncols(res);                                                         \
        if (nip == 0 || nrows == 0 || ncols == 0){ return; }                                        \
        if (nd_may_share_memory(&lhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);     \
            if (fedarr_data(&tmp) != NULL){                                                         \
                fedarr_##name##_Fr_to(lhs, rhs, &tmp);                                              \
                fedarr_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fedarr_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        ld = fedarr_data(lhs); rd = fedarr_data(res);                                               \
        if (ld == NULL || rd == NULL){ return; }                                                    \
        if (rfna_is_f_contig(lhs) && rfna_is_f_contig(res)){                                        \
            int64_t n = nip * nrows * ncols;                                                        \
            for (k = 0; k < n; k++){ rd[k] = (ld[k] op rhs); }                                      \
            return;                                                                                 \
        }                                                                                           \
        ls0 = lhs->nd.strides[0]; ls1 = lhs->nd.strides[1]; ls2 = lhs->nd.strides[2];               \
        rs0 = res->nd.strides[0]; rs1 = res->nd.strides[1]; rs2 = res->nd.strides[2];               \
        for (j = 0; j < ncols; j++){                                                                \
            for (i = 0; i < nrows; i++){                                                            \
                const coeff_t* lp = ld + i * ls1 + j * ls2;                                         \
                coeff_t*       rp = rd + i * rs1 + j * rs2;                                         \
                for (k = 0; k < nip; k++){ rp[k * rs0] = (lp[k * ls0] op rhs); }                    \
            }                                                                                       \
        }                                                                                           \
    }

// Addition.
RFNA_DEF_EW_FF(sum, +)
RFNA_DEF_EW_fF(sum, +)
RFNA_DEF_EW_RF(sum, +)
RFNA_DEF_EW_rF(sum, +)

// Subtraction.
RFNA_DEF_EW_FF(sub, -)
RFNA_DEF_EW_fF(sub, -)
RFNA_DEF_EW_Ff(sub, -)
RFNA_DEF_EW_RF(sub, -)
RFNA_DEF_EW_FR(sub, -)
RFNA_DEF_EW_rF(sub, -)
RFNA_DEF_EW_Fr(sub, -)

// Multiplication.
RFNA_DEF_EW_FF(mul, *)
RFNA_DEF_EW_fF(mul, *)
RFNA_DEF_EW_RF(mul, *)
RFNA_DEF_EW_rF(mul, *)

// Division.
RFNA_DEF_EW_FF(div, /)
RFNA_DEF_EW_fF(div, /)
RFNA_DEF_EW_Ff(div, /)
RFNA_DEF_EW_RF(div, /)
RFNA_DEF_EW_FR(div, /)
RFNA_DEF_EW_rF(div, /)
RFNA_DEF_EW_Fr(div, /)

#undef RFNA_DEF_EW_FF
#undef RFNA_DEF_EW_fF
#undef RFNA_DEF_EW_Ff
#undef RFNA_DEF_EW_RF
#undef RFNA_DEF_EW_FR
#undef RFNA_DEF_EW_rF
#undef RFNA_DEF_EW_Fr

// ****************************************************************************************************
darr_t fedarr_integrate(fedarr_t* arr, fednum_t* w){

    darr_t   res = darr_init();
    ndarr_t  view;
    uint64_t nrows, ncols;

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    nrows = fedarr_nrows(arr);
    ncols = fedarr_ncols(arr);
    res   = darr_zeros(nrows, ncols);

    if (nrows > 0 && ncols > 0){

        nd_init_empty(&view);

        if (nd_from_darr(NULL, &res, ND_DARR_BORROW, &view) == OTI_OK){

            fedarr_integrate_to(arr, w, &view);

        }

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_integrate_to(fedarr_t* arr, fednum_t* w, ndarr_t* res){

    int64_t        nip, nrows, ncols, rnrows, rncols, i, j, k;
    int64_t        sr, sc, s0, s1, s2, ws;
    const coeff_t* ad;
    const coeff_t* wd;
    coeff_t*       rd;
    ndarr_t        tmp;

    if (arr == NULL || w == NULL || res == NULL || arr->nd.ndim != 3){

        return;

    }

    nip   = (int64_t)fedarr_nip(arr);
    nrows = (int64_t)fedarr_nrows(arr);
    ncols = (int64_t)fedarr_ncols(arr);

    if ((int64_t)fednum_nip(w) != nip){

        return;

    }

    if (!rfna_r_unpack_rw(res, &rnrows, &rncols, &sr, &sc, &rd)){

        return;

    }

    if (rnrows != nrows || rncols != ncols || nrows == 0 || ncols == 0){

        return;

    }

    if (rd == NULL){

        return;

    }

    if (nip == 0){

        for (i = 0; i < nrows; i++){

            for (j = 0; j < ncols; j++){

                rd[i * sr + j * sc] = 0.0;

            }

        }

        return;

    }

    ad = fedarr_data(arr);
    wd = fednum_data(w);

    if (ad == NULL || wd == NULL){

        return;

    }

    if (nd_may_share_memory(&arr->nd, res) != ND_SHARE_NONE ||
        nd_may_share_memory(&w->nd, res) != ND_SHARE_NONE){

        nd_init_empty(&tmp);

        if (nd_zeros(NULL, res->ndim, res->shape, ND_LAYOUT_C, &tmp) == OTI_OK){

            fedarr_integrate_to(arr, w, &tmp);
            nd_assign(NULL, &tmp, res);
            nd_release(&tmp);

        }

        return;

    }

    s0 = arr->nd.strides[0];
    s1 = arr->nd.strides[1];
    s2 = arr->nd.strides[2];
    ws = w->nd.strides[0];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            const coeff_t* ap  = ad + i * s1 + j * s2;
            coeff_t        acc = 0.0;

            for (k = 0; k < nip; k++){

                acc += wd[k * ws] * ap[k * s0];

            }

            rd[i * sr + j * sc] = acc;

        }

    }

}
// ----------------------------------------------------------------------------------------------------
