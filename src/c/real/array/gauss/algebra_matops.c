// Real Gauss array (fedarr_t) matrix and vector operations over ndarr_t.

// ****************************************************************************************************
fednum_t fedarr_dotproduct_FF(fedarr_t* lhs, fedarr_t* rhs){

    fednum_t res = fednum_init();

    if (rhs == NULL || rhs->nd.ndim != 3){

        return res;

    }

    res = fednum_createEmpty(fedarr_nip(rhs));
    fedarr_dotproduct_FF_to(lhs, rhs, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dotproduct_FF_to(fedarr_t* lhs, fedarr_t* rhs, fednum_t* res){

    int64_t        nip, lsize, rsize, lncols, rncols, idx, k;
    int64_t        ls0, ls1, ls2, xs0, xs1, xs2, rs;
    const coeff_t* ld;
    const coeff_t* xd;
    coeff_t*       rd;

    if (lhs == NULL || rhs == NULL || !rfns_writable(res) ||
        lhs->nd.ndim != 3 || rhs->nd.ndim != 3){

        return;

    }

    nip   = (int64_t)fednum_nip(res);
    lsize = (int64_t)fedarr_size(lhs);
    rsize = (int64_t)fedarr_size(rhs);

    if (lsize != rsize || (int64_t)fedarr_nip(lhs) != nip || (int64_t)fedarr_nip(rhs) != nip){

        return;

    }

    if (nip == 0){

        return;

    }

    if (nd_may_share_memory(&res->nd, &lhs->nd) != ND_SHARE_NONE ||
        nd_may_share_memory(&res->nd, &rhs->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_createEmpty((uint64_t)nip);

        if (fednum_data(&tmp) != NULL){

            fedarr_dotproduct_FF_to(lhs, rhs, &tmp);
            fednum_copy_to(&tmp, res);

        }

        fednum_free(&tmp);
        return;

    }

    rd = fednum_data(res);

    if (rd == NULL){

        return;

    }

    rs = res->nd.strides[0];

    for (k = 0; k < nip; k++){

        rd[k * rs] = 0.0;

    }

    if (lsize == 0){

        return;

    }

    ld = fedarr_data(lhs);
    xd = fedarr_data(rhs);

    if (ld == NULL || xd == NULL){

        return;

    }

    lncols = (int64_t)fedarr_ncols(lhs);
    rncols = (int64_t)fedarr_ncols(rhs);
    ls0 = lhs->nd.strides[0]; ls1 = lhs->nd.strides[1]; ls2 = lhs->nd.strides[2];
    xs0 = rhs->nd.strides[0]; xs1 = rhs->nd.strides[1]; xs2 = rhs->nd.strides[2];

    for (idx = 0; idx < lsize; idx++){

        int64_t li = idx / lncols;
        int64_t lj = idx % lncols;
        int64_t xi = idx / rncols;
        int64_t xj = idx % rncols;
        const coeff_t* lp = ld + li * ls1 + lj * ls2;
        const coeff_t* xp = xd + xi * xs1 + xj * xs2;

        for (k = 0; k < nip; k++){

            rd[k * rs] += lp[k * ls0] * xp[k * xs0];

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fedarr_dotproduct_RF(const ndarr_t* lhs, fedarr_t* rhs){

    fednum_t res = fednum_init();

    if (rhs == NULL || rhs->nd.ndim != 3){

        return res;

    }

    res = fednum_createEmpty(fedarr_nip(rhs));
    fedarr_dotproduct_RF_to(lhs, rhs, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_dotproduct_RF_to(const ndarr_t* lhs, fedarr_t* rhs, fednum_t* res){

    int64_t        nip, lnrows, lncols, rsize, rncols, idx, k;
    int64_t        sr, sc, xs0, xs1, xs2, rs;
    const coeff_t* ld;
    const coeff_t* xd;
    coeff_t*       rd;

    if (lhs == NULL || rhs == NULL || !rfns_writable(res) || rhs->nd.ndim != 3){

        return;

    }

    if (!rfna_r_unpack(lhs, &lnrows, &lncols, &sr, &sc, &ld)){

        return;

    }

    nip   = (int64_t)fednum_nip(res);
    rsize = (int64_t)fedarr_size(rhs);

    if (lnrows * lncols != rsize || (int64_t)fedarr_nip(rhs) != nip){

        return;

    }

    if (nip == 0){

        return;

    }

    if (nd_may_share_memory(&res->nd, lhs) != ND_SHARE_NONE ||
        nd_may_share_memory(&res->nd, &rhs->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_createEmpty((uint64_t)nip);

        if (fednum_data(&tmp) != NULL){

            fedarr_dotproduct_RF_to(lhs, rhs, &tmp);
            fednum_copy_to(&tmp, res);

        }

        fednum_free(&tmp);
        return;

    }

    rd = fednum_data(res);

    if (rd == NULL){

        return;

    }

    rs = res->nd.strides[0];

    for (k = 0; k < nip; k++){

        rd[k * rs] = 0.0;

    }

    if (rsize == 0){

        return;

    }

    xd = fedarr_data(rhs);

    if (ld == NULL || xd == NULL){

        return;

    }

    rncols = (int64_t)fedarr_ncols(rhs);
    xs0 = rhs->nd.strides[0]; xs1 = rhs->nd.strides[1]; xs2 = rhs->nd.strides[2];

    for (idx = 0; idx < rsize; idx++){

        int64_t li = idx / lncols;
        int64_t lj = idx % lncols;
        int64_t xi = idx / rncols;
        int64_t xj = idx % rncols;
        coeff_t        lv = ld[li * sr + lj * sc];
        const coeff_t* xp = xd + xi * xs1 + xj * xs2;

        for (k = 0; k < nip; k++){

            rd[k * rs] += lv * xp[k * xs0];

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_matmul_FF(fedarr_t* lhs, fedarr_t* rhs){

    fedarr_t res = fedarr_init();

    if (lhs == NULL || rhs == NULL || lhs->nd.ndim != 3 || rhs->nd.ndim != 3){

        return res;

    }

    res = fedarr_createEmpty(fedarr_nrows(lhs), fedarr_ncols(rhs), fedarr_nip(lhs));
    fedarr_matmul_FF_to(lhs, rhs, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_matmul_FF_to(fedarr_t* lhs, fedarr_t* rhs, fedarr_t* res){

    int64_t        nip, m, p, n, i, j, l, k;
    int64_t        as0, as1, as2, bs0, bs1, bs2, cs0, cs1, cs2;
    const coeff_t* ad;
    const coeff_t* bd;
    coeff_t*       cd;

    if (lhs == NULL || rhs == NULL || !rfna_writable(res) ||
        lhs->nd.ndim != 3 || rhs->nd.ndim != 3 || res->nd.ndim != 3){

        return;

    }

    m   = (int64_t)fedarr_nrows(lhs);
    p   = (int64_t)fedarr_ncols(lhs);
    n   = (int64_t)fedarr_ncols(rhs);
    nip = (int64_t)fedarr_nip(res);

    if (p != (int64_t)fedarr_nrows(rhs) || m != (int64_t)fedarr_nrows(res) ||
        n != (int64_t)fedarr_ncols(res) ||
        (int64_t)fedarr_nip(lhs) != nip || (int64_t)fedarr_nip(rhs) != nip){

        return;

    }

    if (nip == 0 || m == 0 || n == 0){

        return;

    }

    if (p == 0){

        fedarr_set_all_r(0.0, res);
        return;

    }

    if (lhs == res || rhs == res ||
        nd_may_share_memory(&res->nd, &lhs->nd) != ND_SHARE_NONE ||
        nd_may_share_memory(&res->nd, &rhs->nd) != ND_SHARE_NONE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)m, (uint64_t)n, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_matmul_FF_to(lhs, rhs, &tmp);
            fedarr_copy_to(&tmp, res);

        }

        fedarr_free(&tmp);
        return;

    }

    ad = fedarr_data(lhs);
    bd = fedarr_data(rhs);
    cd = fedarr_data(res);

    if (ad == NULL || bd == NULL || cd == NULL){

        return;

    }

    as0 = lhs->nd.strides[0]; as1 = lhs->nd.strides[1]; as2 = lhs->nd.strides[2];
    bs0 = rhs->nd.strides[0]; bs1 = rhs->nd.strides[1]; bs2 = rhs->nd.strides[2];
    cs0 = res->nd.strides[0]; cs1 = res->nd.strides[1]; cs2 = res->nd.strides[2];

    for (j = 0; j < n; j++){

        for (i = 0; i < m; i++){

            coeff_t* cp = cd + i * cs1 + j * cs2;

            for (k = 0; k < nip; k++){

                cp[k * cs0] = 0.0;

            }

        }

        for (l = 0; l < p; l++){

            const coeff_t* bp = bd + l * bs1 + j * bs2;

            for (i = 0; i < m; i++){

                const coeff_t* ap = ad + i * as1 + l * as2;
                coeff_t*       cp = cd + i * cs1 + j * cs2;

                for (k = 0; k < nip; k++){

                    cp[k * cs0] += ap[k * as0] * bp[k * bs0];

                }

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_matmul_RF(const ndarr_t* lhs, fedarr_t* rhs){

    int64_t        lm, lp, lsr, lsc;
    const coeff_t* ld;
    fedarr_t       res = fedarr_init();

    if (lhs == NULL || rhs == NULL || rhs->nd.ndim != 3){

        return res;

    }

    if (!rfna_r_unpack(lhs, &lm, &lp, &lsr, &lsc, &ld)){

        return res;

    }

    res = fedarr_createEmpty((uint64_t)lm, fedarr_ncols(rhs), fedarr_nip(rhs));
    fedarr_matmul_RF_to(lhs, rhs, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_matmul_RF_to(const ndarr_t* lhs, fedarr_t* rhs, fedarr_t* res){

    int64_t        nip, m, p, n, i, j, l, k;
    int64_t        asr, asc, bs0, bs1, bs2, cs0, cs1, cs2;
    const coeff_t* ad;
    const coeff_t* bd;
    coeff_t*       cd;

    if (lhs == NULL || rhs == NULL || !rfna_writable(res) ||
        rhs->nd.ndim != 3 || res->nd.ndim != 3){

        return;

    }

    if (!rfna_r_unpack(lhs, &m, &p, &asr, &asc, &ad)){

        return;

    }

    n   = (int64_t)fedarr_ncols(rhs);
    nip = (int64_t)fedarr_nip(res);

    if (p != (int64_t)fedarr_nrows(rhs) || m != (int64_t)fedarr_nrows(res) ||
        n != (int64_t)fedarr_ncols(res) ||
        (int64_t)fedarr_nip(rhs) != nip){

        return;

    }

    if (nip == 0 || m == 0 || n == 0){

        return;

    }

    if (p == 0){

        fedarr_set_all_r(0.0, res);
        return;

    }

    if (rhs == res ||
        nd_may_share_memory(&res->nd, lhs) != ND_SHARE_NONE ||
        nd_may_share_memory(&res->nd, &rhs->nd) != ND_SHARE_NONE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)m, (uint64_t)n, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_matmul_RF_to(lhs, rhs, &tmp);
            fedarr_copy_to(&tmp, res);

        }

        fedarr_free(&tmp);
        return;

    }

    bd = fedarr_data(rhs);
    cd = fedarr_data(res);

    if (ad == NULL || bd == NULL || cd == NULL){

        return;

    }

    bs0 = rhs->nd.strides[0]; bs1 = rhs->nd.strides[1]; bs2 = rhs->nd.strides[2];
    cs0 = res->nd.strides[0]; cs1 = res->nd.strides[1]; cs2 = res->nd.strides[2];

    for (j = 0; j < n; j++){

        for (i = 0; i < m; i++){

            coeff_t* cp = cd + i * cs1 + j * cs2;

            for (k = 0; k < nip; k++){

                cp[k * cs0] = 0.0;

            }

        }

        for (l = 0; l < p; l++){

            const coeff_t* bp = bd + l * bs1 + j * bs2;

            for (i = 0; i < m; i++){

                coeff_t  av = ad[i * asr + l * asc];
                coeff_t* cp = cd + i * cs1 + j * cs2;

                for (k = 0; k < nip; k++){

                    cp[k * cs0] += av * bp[k * bs0];

                }

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_matmul_FR(fedarr_t* lhs, const ndarr_t* rhs){

    int64_t        rp, rn, rsr, rsc;
    const coeff_t* rd;
    fedarr_t       res = fedarr_init();

    if (lhs == NULL || rhs == NULL || lhs->nd.ndim != 3){

        return res;

    }

    if (!rfna_r_unpack(rhs, &rp, &rn, &rsr, &rsc, &rd)){

        return res;

    }

    res = fedarr_createEmpty(fedarr_nrows(lhs), (uint64_t)rn, fedarr_nip(lhs));
    fedarr_matmul_FR_to(lhs, rhs, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_matmul_FR_to(fedarr_t* lhs, const ndarr_t* rhs, fedarr_t* res){

    int64_t        nip, m, p, n, rp, i, j, l, k;
    int64_t        bsr, bsc, as0, as1, as2, cs0, cs1, cs2;
    const coeff_t* ad;
    const coeff_t* bd;
    coeff_t*       cd;

    if (lhs == NULL || rhs == NULL || !rfna_writable(res) ||
        lhs->nd.ndim != 3 || res->nd.ndim != 3){

        return;

    }

    if (!rfna_r_unpack(rhs, &rp, &n, &bsr, &bsc, &bd)){

        return;

    }

    m   = (int64_t)fedarr_nrows(lhs);
    p   = (int64_t)fedarr_ncols(lhs);
    nip = (int64_t)fedarr_nip(res);

    if (p != rp || m != (int64_t)fedarr_nrows(res) || n != (int64_t)fedarr_ncols(res) ||
        (int64_t)fedarr_nip(lhs) != nip){

        return;

    }

    if (nip == 0 || m == 0 || n == 0){

        return;

    }

    if (p == 0){

        fedarr_set_all_r(0.0, res);
        return;

    }

    if (lhs == res ||
        nd_may_share_memory(&res->nd, &lhs->nd) != ND_SHARE_NONE ||
        nd_may_share_memory(&res->nd, rhs) != ND_SHARE_NONE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)m, (uint64_t)n, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_matmul_FR_to(lhs, rhs, &tmp);
            fedarr_copy_to(&tmp, res);

        }

        fedarr_free(&tmp);
        return;

    }

    ad = fedarr_data(lhs);
    cd = fedarr_data(res);

    if (ad == NULL || bd == NULL || cd == NULL){

        return;

    }

    as0 = lhs->nd.strides[0]; as1 = lhs->nd.strides[1]; as2 = lhs->nd.strides[2];
    cs0 = res->nd.strides[0]; cs1 = res->nd.strides[1]; cs2 = res->nd.strides[2];

    for (j = 0; j < n; j++){

        for (i = 0; i < m; i++){

            coeff_t* cp = cd + i * cs1 + j * cs2;

            for (k = 0; k < nip; k++){

                cp[k * cs0] = 0.0;

            }

        }

        for (l = 0; l < p; l++){

            coeff_t bv = bd[l * bsr + j * bsc];

            for (i = 0; i < m; i++){

                const coeff_t* ap = ad + i * as1 + l * as2;
                coeff_t*       cp = cd + i * cs1 + j * cs2;

                for (k = 0; k < nip; k++){

                    cp[k * cs0] += ap[k * as0] * bv;

                }

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fedarr_norm(fedarr_t* arr){

    return fedarr_pnorm(arr, 2.0);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_norm_to(fedarr_t* arr, fednum_t* res){

    fedarr_pnorm_to(arr, 2.0, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fedarr_pnorm(fedarr_t* arr, coeff_t p){

    fednum_t res = fednum_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    res = fednum_createEmpty(fedarr_nip(arr));
    fedarr_pnorm_to(arr, p, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_pnorm_to(fedarr_t* arr, coeff_t p, fednum_t* res){

    int64_t        nip, nrows, ncols, i, j, k;
    int64_t        as0, as1, as2, rs;
    const coeff_t* ad;
    coeff_t*       rd;
    coeff_t        invp;

    if (arr == NULL || !rfns_writable(res) || arr->nd.ndim != 3){

        return;

    }

    nip   = (int64_t)fedarr_nip(arr);
    nrows = (int64_t)fedarr_nrows(arr);
    ncols = (int64_t)fedarr_ncols(arr);

    if ((int64_t)fednum_nip(res) != nip || nip == 0){

        return;

    }

    if (nd_may_share_memory(&res->nd, &arr->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_createEmpty((uint64_t)nip);

        if (fednum_data(&tmp) != NULL){

            fedarr_pnorm_to(arr, p, &tmp);
            fednum_copy_to(&tmp, res);

        }

        fednum_free(&tmp);
        return;

    }

    rd = fednum_data(res);

    if (rd == NULL){

        return;

    }

    rs = res->nd.strides[0];

    for (k = 0; k < nip; k++){

        rd[k * rs] = 0.0;

    }

    if (nrows == 0 || ncols == 0){

        return;

    }

    ad = fedarr_data(arr);

    if (ad == NULL){

        return;

    }

    as0 = arr->nd.strides[0];
    as1 = arr->nd.strides[1];
    as2 = arr->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            const coeff_t* ap = ad + i * as1 + j * as2;

            for (k = 0; k < nip; k++){

                rd[k * rs] += pow(ap[k * as0], p);

            }

        }

    }

    invp = 1.0 / p;

    for (k = 0; k < nip; k++){

        rd[k * rs] = pow(rd[k * rs], invp);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fedarr_det(fedarr_t* arr){

    fednum_t res = fednum_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    res = fednum_createEmpty(fedarr_nip(arr));
    fedarr_det_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_det_to(fedarr_t* arr, fednum_t* res){

    int64_t        nip, n, k, as0, rs;
    int64_t        sh[2], st[2];
    const coeff_t* ad;
    coeff_t*       rd;

    if (arr == NULL || !rfns_writable(res) || arr->nd.ndim != 3){

        return;

    }

    n   = (int64_t)fedarr_nrows(arr);
    nip = (int64_t)fedarr_nip(arr);

    if (n != (int64_t)fedarr_ncols(arr) || (int64_t)fednum_nip(res) != nip || nip == 0){

        return;

    }

    if (nd_may_share_memory(&res->nd, &arr->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_createEmpty((uint64_t)nip);

        if (fednum_data(&tmp) != NULL){

            fedarr_det_to(arr, &tmp);
            fednum_copy_to(&tmp, res);

        }

        fednum_free(&tmp);
        return;

    }

    rd = fednum_data(res);

    if (rd == NULL){

        return;

    }

    rs = res->nd.strides[0];

    if (n == 0){

        for (k = 0; k < nip; k++){

            rd[k * rs] = 1.0;

        }

        return;

    }

    ad = fedarr_data(arr);

    if (ad == NULL){

        return;

    }

    as0   = arr->nd.strides[0];
    sh[0] = n;
    sh[1] = n;
    st[0] = arr->nd.strides[1];
    st[1] = arr->nd.strides[2];

    for (k = 0; k < nip; k++){

        ndarr_t slice_k;
        ndarr_t det_res;
        int     status;

        nd_init_empty(&slice_k);
        nd_init_empty(&det_res);

        status = nd_wrap_trusted((void*)(ad + k * as0), OTI_F64, 2, sh, st, 0, &slice_k);

        if (status == OTI_OK){

            status = nd_det(NULL, &slice_k, &det_res);

        }

        if (status == OTI_OK && det_res.data != NULL){

            rd[k * rs] = nd_f64(&det_res)[0];

        } else {

            rd[k * rs] = NAN;

        }

        nd_release(&det_res);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_invert(fedarr_t* arr){

    fedarr_t res = fedarr_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    res = fedarr_createEmpty(fedarr_nrows(arr), fedarr_ncols(arr), fedarr_nip(arr));
    fedarr_invert_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_invert_to(fedarr_t* arr, fedarr_t* res){

    int64_t        nip, n, i, j, k, as0, rs0, rs1, rs2;
    int64_t        sh[2], st[2];
    const coeff_t* ad;
    coeff_t*       rd;

    if (arr == NULL || !rfna_writable(res) || arr->nd.ndim != 3 || res->nd.ndim != 3){

        return;

    }

    n   = (int64_t)fedarr_nrows(arr);
    nip = (int64_t)fedarr_nip(arr);

    if (n != (int64_t)fedarr_ncols(arr) || n != (int64_t)fedarr_nrows(res) ||
        n != (int64_t)fedarr_ncols(res) || (int64_t)fedarr_nip(res) != nip){

        return;

    }

    if (nip == 0 || n == 0){

        return;

    }

    if (arr == res || nd_may_share_memory(&arr->nd, &res->nd) != ND_SHARE_NONE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)n, (uint64_t)n, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_invert_to(arr, &tmp);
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

    as0   = arr->nd.strides[0];
    rs0   = res->nd.strides[0];
    rs1   = res->nd.strides[1];
    rs2   = res->nd.strides[2];
    sh[0] = n;
    sh[1] = n;
    st[0] = arr->nd.strides[1];
    st[1] = arr->nd.strides[2];

    for (k = 0; k < nip; k++){

        ndarr_t slice_k;
        ndarr_t inv_res;
        int     status;

        nd_init_empty(&slice_k);
        nd_init_empty(&inv_res);

        status = nd_wrap_trusted((void*)(ad + k * as0), OTI_F64, 2, sh, st, 0, &slice_k);

        if (status == OTI_OK){

            status = nd_inv(NULL, &slice_k, &inv_res);

        }

        if (status == OTI_OK && inv_res.data != NULL){

            const coeff_t* id  = nd_f64(&inv_res);
            int64_t        is0 = inv_res.strides[0];
            int64_t        is1 = inv_res.strides[1];
            coeff_t*       rp  = rd + k * rs0;

            for (j = 0; j < n; j++){

                for (i = 0; i < n; i++){

                    rp[i * rs1 + j * rs2] = id[i * is0 + j * is1];

                }

            }

        } else {

            coeff_t* rp = rd + k * rs0;

            for (j = 0; j < n; j++){

                for (i = 0; i < n; i++){

                    rp[i * rs1 + j * rs2] = NAN;

                }

            }

        }

        nd_release(&inv_res);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_transpose(fedarr_t* arr){

    fedarr_t res = fedarr_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    res = fedarr_createEmpty(fedarr_ncols(arr), fedarr_nrows(arr), fedarr_nip(arr));
    fedarr_transpose_to(arr, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_transpose_to(fedarr_t* arr, fedarr_t* res){

    int64_t        nip, nrows, ncols, i, j, k;
    int64_t        as0, as1, as2, rs0, rs1, rs2;
    const coeff_t* ad;
    coeff_t*       rd;

    if (arr == NULL || !rfna_writable(res) || arr->nd.ndim != 3 || res->nd.ndim != 3){

        return;

    }

    nrows = (int64_t)fedarr_nrows(arr);
    ncols = (int64_t)fedarr_ncols(arr);
    nip   = (int64_t)fedarr_nip(arr);

    if (nrows != (int64_t)fedarr_ncols(res) || ncols != (int64_t)fedarr_nrows(res) ||
        (int64_t)fedarr_nip(res) != nip){

        return;

    }

    if (nip == 0 || nrows == 0 || ncols == 0){

        return;

    }

    if (arr == res || nd_may_share_memory(&arr->nd, &res->nd) != ND_SHARE_NONE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)ncols, (uint64_t)nrows, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_transpose_to(arr, &tmp);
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

    as0 = arr->nd.strides[0];
    as1 = arr->nd.strides[1];
    as2 = arr->nd.strides[2];
    rs0 = res->nd.strides[0];
    rs1 = res->nd.strides[1];
    rs2 = res->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            const coeff_t* ap = ad + i * as1 + j * as2;
            coeff_t*       rp = rd + j * rs1 + i * rs2;

            for (k = 0; k < nip; k++){

                rp[k * rs0] = ap[k * as0];

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------
