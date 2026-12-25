// Real Gauss array (fedarr_t) backed by ndarr_t with shape (nip, nrows, ncols), F-order
// (integration points fastest: strides = (1, nip, nip * nrows)).

// ****************************************************************************************************
static inline int rfna_same_shape(const fedarr_t* a, const fedarr_t* b){

    return (a != NULL && b != NULL &&
            a->nd.ndim == 3 && b->nd.ndim == 3 &&
            a->nd.shape[0] == b->nd.shape[0] &&
            a->nd.shape[1] == b->nd.shape[1] &&
            a->nd.shape[2] == b->nd.shape[2]);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
static inline int rfna_writable(const fedarr_t* a){

    return (a != NULL && (a->nd.flags & ND_WRITEABLE) != 0);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
static inline int rfna_is_f_contig(const fedarr_t* a){

    return (a != NULL && a->nd.ndim == 3 && (a->nd.flags & ND_F_CONTIG) != 0);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
static inline int rfna_r_unpack(const ndarr_t* r, int64_t* nrows, int64_t* ncols,
                                int64_t* sr, int64_t* sc, const coeff_t** data){

    if (r == NULL || r->dtype != OTI_F64 || r->ndim < 0 || r->ndim > 2){

        return 0;

    }

    if (r->ndim == 0){

        *nrows = 1;
        *ncols = 1;
        *sr    = 0;
        *sc    = 0;
        *data  = (const coeff_t*)r->data;
        return (*data != NULL);

    }

    if (r->ndim == 1){

        *nrows = r->shape[0];
        *ncols = 1;
        *sr    = r->strides[0];
        *sc    = 0;
        *data  = (*nrows == 0) ? NULL : (const coeff_t*)r->data;
        return (*nrows == 0 || *data != NULL);

    }

    *nrows = r->shape[0];
    *ncols = r->shape[1];
    *sr    = r->strides[0];
    *sc    = r->strides[1];
    *data  = (*nrows == 0 || *ncols == 0) ? NULL : (const coeff_t*)r->data;
    return (*nrows == 0 || *ncols == 0 || *data != NULL);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
static inline int rfna_r_unpack_rw(ndarr_t* r, int64_t* nrows, int64_t* ncols,
                                   int64_t* sr, int64_t* sc, coeff_t** data){

    if (r == NULL || r->dtype != OTI_F64 || r->ndim < 0 || r->ndim > 2 ||
        (r->flags & ND_WRITEABLE) == 0){

        return 0;

    }

    if (r->ndim == 0){

        *nrows = 1;
        *ncols = 1;
        *sr    = 0;
        *sc    = 0;
        *data  = (coeff_t*)r->data;
        return (*data != NULL);

    }

    if (r->ndim == 1){

        *nrows = r->shape[0];
        *ncols = 1;
        *sr    = r->strides[0];
        *sc    = 0;
        *data  = (*nrows == 0) ? NULL : (coeff_t*)r->data;
        return (*nrows == 0 || *data != NULL);

    }

    *nrows = r->shape[0];
    *ncols = r->shape[1];
    *sr    = r->strides[0];
    *sc    = r->strides[1];
    *data  = (*nrows == 0 || *ncols == 0) ? NULL : (coeff_t*)r->data;
    return (*nrows == 0 || *ncols == 0 || *data != NULL);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
static inline int rfna_alloc_flags(uint64_t nrows, uint64_t ncols, uint64_t nip,
                                   int32_t alloc_flags, fedarr_t* res){

    int64_t shape[3];

    nd_init_empty(&res->nd);

    if (nip > (uint64_t)INT64_MAX ||
        nrows > (uint64_t)INT64_MAX ||
        ncols > (uint64_t)INT64_MAX){

        return OTI_ERR_SIZE;

    }

    shape[0] = (int64_t)nip;
    shape[1] = (int64_t)nrows;
    shape[2] = (int64_t)ncols;

    return nd_alloc(NULL, OTI_F64, 3, shape, ND_LAYOUT_F, alloc_flags, &res->nd);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_init(void){

    fedarr_t res;

    nd_init_empty(&res.nd);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_free(fedarr_t* arr){

    if (arr != NULL){

        nd_release(&arr->nd);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_createEmpty(uint64_t nrows, uint64_t ncols, uint64_t nip){

    fedarr_t res = fedarr_init();

    if (rfna_alloc_flags(nrows, ncols, nip, 0, &res) != OTI_OK){

        nd_init_empty(&res.nd);

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_zeros(uint64_t nrows, uint64_t ncols, uint64_t nip){

    fedarr_t res = fedarr_init();

    if (rfna_alloc_flags(nrows, ncols, nip, ND_ALLOC_ZERO, &res) != OTI_OK){

        nd_init_empty(&res.nd);

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_ones(uint64_t nrows, uint64_t ncols, uint64_t nip){

    fedarr_t res = fedarr_createEmpty(nrows, ncols, nip);

    fedarr_set_all_r(1.0, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_eye(uint64_t size, uint64_t nip){

    int64_t  i, k, s0, s1, s2, sz, np;
    coeff_t* d;
    fedarr_t res = fedarr_zeros(size, size, nip);

    d = fedarr_data(&res);

    if (d == NULL){

        return res;

    }

    sz = (int64_t)size;
    np = (int64_t)nip;
    s0 = res.nd.strides[0];
    s1 = res.nd.strides[1];
    s2 = res.nd.strides[2];

    for (i = 0; i < sz; i++){

        coeff_t* diag = d + i * (s1 + s2);

        for (k = 0; k < np; k++){

            diag[k * s0] = 1.0;

        }

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_copy_to(fedarr_t* src, fedarr_t* dst){

    int64_t        nip, nrows, ncols, i, j, k;
    int64_t        ss0, ss1, ss2, ds0, ds1, ds2;
    const coeff_t* sd;
    coeff_t*       dd;
    int            share;

    if (!rfna_same_shape(src, dst) || !rfna_writable(dst) || src == dst){

        return;

    }

    nip   = (int64_t)fedarr_nip(src);
    nrows = (int64_t)fedarr_nrows(src);
    ncols = (int64_t)fedarr_ncols(src);

    if (nip == 0 || nrows == 0 || ncols == 0){

        return;

    }

    sd = fedarr_data(src);
    dd = fedarr_data(dst);

    if (sd == NULL || dd == NULL){

        return;

    }

    if (rfna_is_f_contig(src) && rfna_is_f_contig(dst)){

        memmove(dd, sd, (size_t)(nip * nrows * ncols) * sizeof(coeff_t));
        return;

    }

    share = nd_may_share_memory(&src->nd, &dst->nd);

    if (share == ND_SHARE_EXACT){

        return;

    }

    if (share == ND_SHARE_MAYBE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)nrows, (uint64_t)ncols, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_copy_to(src, &tmp);
            fedarr_copy_to(&tmp, dst);

        }

        fedarr_free(&tmp);
        return;

    }

    ss0 = src->nd.strides[0];
    ss1 = src->nd.strides[1];
    ss2 = src->nd.strides[2];
    ds0 = dst->nd.strides[0];
    ds1 = dst->nd.strides[1];
    ds2 = dst->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            const coeff_t* sp = sd + i * ss1 + j * ss2;
            coeff_t*       dp = dd + i * ds1 + j * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = sp[k * ss0];

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_copy(fedarr_t* src){

    fedarr_t res = fedarr_init();

    if (src == NULL || src->nd.ndim != 3){

        return res;

    }

    res = fedarr_createEmpty(fedarr_nrows(src), fedarr_ncols(src), fedarr_nip(src));
    fedarr_copy_to(src, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
darr_t fedarr_get_item_k(fedarr_t* arr, uint64_t k){

    darr_t   res = darr_init();
    ndarr_t  view;
    uint64_t nrows, ncols;

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    nrows = fedarr_nrows(arr);
    ncols = fedarr_ncols(arr);
    res   = darr_zeros(nrows, ncols);

    if (k < fedarr_nip(arr) && nrows > 0 && ncols > 0){

        nd_init_empty(&view);

        if (nd_from_darr(NULL, &res, ND_DARR_BORROW, &view) == OTI_OK){

            fedarr_get_item_k_to(arr, k, &view);

        }

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_get_item_k_to(fedarr_t* arr, uint64_t k, ndarr_t* res){

    int64_t        nip, nrows, ncols, rnrows, rncols, i, j;
    int64_t        sr, sc, s0, s1, s2;
    const coeff_t* sd;
    coeff_t*       rd;
    ndarr_t        tmp;

    if (arr == NULL || arr->nd.ndim != 3 || res == NULL){

        return;

    }

    nip   = (int64_t)fedarr_nip(arr);
    nrows = (int64_t)fedarr_nrows(arr);
    ncols = (int64_t)fedarr_ncols(arr);

    if (k >= (uint64_t)nip){

        return;

    }

    if (!rfna_r_unpack_rw(res, &rnrows, &rncols, &sr, &sc, &rd)){

        return;

    }

    if (rnrows != nrows || rncols != ncols){

        return;

    }

    if (nrows == 0 || ncols == 0){

        return;

    }

    sd = fedarr_data(arr);

    if (sd == NULL || rd == NULL){

        return;

    }

    if (nd_may_share_memory(&arr->nd, res) != ND_SHARE_NONE){

        nd_init_empty(&tmp);

        if (nd_copy(NULL, &arr->nd, ND_LAYOUT_F, &tmp) == OTI_OK){

            fedarr_t tmpf;
            tmpf.nd = tmp;
            fedarr_get_item_k_to(&tmpf, k, res);
            nd_release(&tmpf.nd);

        }

        return;

    }

    s0 = arr->nd.strides[0];
    s1 = arr->nd.strides[1];
    s2 = arr->nd.strides[2];
    sd += (int64_t)k * s0;

    for (i = 0; i < nrows; i++){

        for (j = 0; j < ncols; j++){

            rd[i * sr + j * sc] = sd[i * s1 + j * s2];

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fedarr_get_item_ij(fedarr_t* arr, uint64_t i, uint64_t j){

    fednum_t res = fednum_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    res = fednum_zeros(fedarr_nip(arr));
    fedarr_get_item_ij_to(arr, i, j, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_get_item_ij_to(fedarr_t* arr, uint64_t i, uint64_t j, fednum_t* res){

    int64_t        nip, k, s0, s1, s2, rs;
    const coeff_t* sd;
    coeff_t*       rd;

    if (arr == NULL || arr->nd.ndim != 3 || !rfns_writable(res)){

        return;

    }

    nip = (int64_t)fedarr_nip(arr);

    if ((int64_t)fednum_nip(res) != nip ||
        i >= fedarr_nrows(arr) || j >= fedarr_ncols(arr)){

        return;

    }

    if (nip == 0){

        return;

    }

    if (nd_may_share_memory(&arr->nd, &res->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_createEmpty((uint64_t)nip);

        if (fednum_data(&tmp) != NULL){

            fedarr_get_item_ij_to(arr, i, j, &tmp);
            fednum_copy_to(&tmp, res);

        }

        fednum_free(&tmp);
        return;

    }

    sd = fedarr_data(arr);
    rd = fednum_data(res);

    if (sd == NULL || rd == NULL){

        return;

    }

    s0 = arr->nd.strides[0];
    s1 = arr->nd.strides[1];
    s2 = arr->nd.strides[2];
    rs = res->nd.strides[0];
    sd += (int64_t)i * s1 + (int64_t)j * s2;

    for (k = 0; k < nip; k++){

        rd[k * rs] = sd[k * s0];

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
coeff_t fedarr_get_item_ijk(fedarr_t* arr, uint64_t i, uint64_t j, uint64_t k){

    const coeff_t* d;

    if (arr == NULL || arr->nd.ndim != 3 ||
        k >= fedarr_nip(arr) || i >= fedarr_nrows(arr) || j >= fedarr_ncols(arr)){

        return NAN;

    }

    d = fedarr_data(arr);

    if (d == NULL){

        return NAN;

    }

    return d[(int64_t)k * arr->nd.strides[0] +
             (int64_t)i * arr->nd.strides[1] +
             (int64_t)j * arr->nd.strides[2]];

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_get_item_ijk_to(fedarr_t* arr, uint64_t i, uint64_t j, uint64_t k, coeff_t* res){

    if (res == NULL){

        return;

    }

    *res = fedarr_get_item_ijk(arr, i, j, k);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fedarr_t fedarr_get_slice(fedarr_t* arr,
                          int64_t starti, int64_t stopi, int64_t stepi,
                          int64_t startj, int64_t stopj, int64_t stepj){

    int64_t  nrows, ncols;
    fedarr_t res = fedarr_init();

    if (arr == NULL || arr->nd.ndim != 3){

        return res;

    }

    nrows = get_slice_size(starti, stopi, stepi);
    ncols = get_slice_size(startj, stopj, stepj);

    if (nrows < 0 || ncols < 0){

        return res;

    }

    res = fedarr_zeros((uint64_t)nrows, (uint64_t)ncols, fedarr_nip(arr));
    fedarr_get_slice_to(arr, starti, stopi, stepi, startj, stopj, stepj, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_get_slice_to(fedarr_t* arr,
                         int64_t starti, int64_t stopi, int64_t stepi,
                         int64_t startj, int64_t stopj, int64_t stepj,
                         fedarr_t* res){

    int64_t        snrows, sncols, ii, jj, nip, k;
    int64_t        ss0, ss1, ss2, ds0, ds1, ds2;
    const coeff_t* sd;
    coeff_t*       dd;

    if (arr == NULL || arr->nd.ndim != 3 || !rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    snrows = get_slice_size(starti, stopi, stepi);
    sncols = get_slice_size(startj, stopj, stepj);

    if (snrows < 0 || sncols < 0 ||
        (uint64_t)snrows != fedarr_nrows(res) ||
        (uint64_t)sncols != fedarr_ncols(res) ||
        fedarr_nip(arr) != fedarr_nip(res)){

        return;

    }

    nip = (int64_t)fedarr_nip(res);

    if (nip == 0 || snrows == 0 || sncols == 0){

        return;

    }

    if (nd_may_share_memory(&arr->nd, &res->nd) != ND_SHARE_NONE){

        fedarr_t tmp = fedarr_createEmpty((uint64_t)snrows, (uint64_t)sncols, (uint64_t)nip);

        if (fedarr_data(&tmp) != NULL){

            fedarr_get_slice_to(arr, starti, stopi, stepi, startj, stopj, stepj, &tmp);
            fedarr_copy_to(&tmp, res);

        }

        fedarr_free(&tmp);
        return;

    }

    sd = fedarr_data(arr);
    dd = fedarr_data(res);

    if (sd == NULL || dd == NULL){

        return;

    }

    ss0 = arr->nd.strides[0];
    ss1 = arr->nd.strides[1];
    ss2 = arr->nd.strides[2];
    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (jj = 0; jj < sncols; jj++){

        int64_t j_src = startj + jj * stepj;

        if (j_src < 0 || (uint64_t)j_src >= fedarr_ncols(arr)){

            continue;

        }

        for (ii = 0; ii < snrows; ii++){

            int64_t i_src = starti + ii * stepi;

            if (i_src < 0 || (uint64_t)i_src >= fedarr_nrows(arr)){

                continue;

            }

            const coeff_t* sp = sd + i_src * ss1 + j_src * ss2;
            coeff_t*       dp = dd + ii * ds1 + jj * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = sp[k * ss0];

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_slice_r(coeff_t val,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                        fedarr_t* res){

    int64_t  snrows, sncols, ii, jj, nip, k, ds0, ds1, ds2;
    coeff_t* dd;

    if (!rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    snrows = get_slice_size(starti, stopi, stepi);
    sncols = get_slice_size(startj, stopj, stepj);
    nip    = (int64_t)fedarr_nip(res);

    if (snrows <= 0 || sncols <= 0 || nip == 0){

        return;

    }

    dd = fedarr_data(res);

    if (dd == NULL){

        return;

    }

    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (jj = 0; jj < sncols; jj++){

        int64_t j_dst = startj + jj * stepj;

        if (j_dst < 0 || (uint64_t)j_dst >= fedarr_ncols(res)){

            continue;

        }

        for (ii = 0; ii < snrows; ii++){

            int64_t i_dst = starti + ii * stepi;

            if (i_dst < 0 || (uint64_t)i_dst >= fedarr_nrows(res)){

                continue;

            }

            coeff_t* dp = dd + i_dst * ds1 + j_dst * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = val;

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_slice_f(fednum_t* val,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                        fedarr_t* res){

    int64_t        snrows, sncols, ii, jj, nip, k;
    int64_t        vs, ds0, ds1, ds2;
    const coeff_t* vd;
    coeff_t*       dd;

    if (val == NULL || !rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    nip = (int64_t)fedarr_nip(res);

    if ((int64_t)fednum_nip(val) != nip){

        return;

    }

    snrows = get_slice_size(starti, stopi, stepi);
    sncols = get_slice_size(startj, stopj, stepj);

    if (snrows <= 0 || sncols <= 0 || nip == 0){

        return;

    }

    if (nd_may_share_memory(&val->nd, &res->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_copy(val);

        if (fednum_data(&tmp) != NULL){

            fedarr_set_slice_f(&tmp, starti, stopi, stepi, startj, stopj, stepj, res);

        }

        fednum_free(&tmp);
        return;

    }

    vd = fednum_data(val);
    dd = fedarr_data(res);

    if (vd == NULL || dd == NULL){

        return;

    }

    vs  = val->nd.strides[0];
    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (jj = 0; jj < sncols; jj++){

        int64_t j_dst = startj + jj * stepj;

        if (j_dst < 0 || (uint64_t)j_dst >= fedarr_ncols(res)){

            continue;

        }

        for (ii = 0; ii < snrows; ii++){

            int64_t i_dst = starti + ii * stepi;

            if (i_dst < 0 || (uint64_t)i_dst >= fedarr_nrows(res)){

                continue;

            }

            coeff_t* dp = dd + i_dst * ds1 + j_dst * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = vd[k * vs];

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_slice_R(const ndarr_t* val,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                        fedarr_t* res){

    int64_t        snrows, sncols, ii, jj, nip, rnrows, rncols, k;
    int64_t        sr, sc, ds0, ds1, ds2;
    const coeff_t* vd;
    coeff_t*       dd;
    ndarr_t        tmp;

    if (val == NULL || !rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    snrows = get_slice_size(starti, stopi, stepi);
    sncols = get_slice_size(startj, stopj, stepj);
    nip    = (int64_t)fedarr_nip(res);

    if (snrows <= 0 || sncols <= 0 || nip == 0){

        return;

    }

    if (!rfna_r_unpack(val, &rnrows, &rncols, &sr, &sc, &vd)){

        return;

    }

    if (rnrows != snrows || rncols != sncols){

        return;

    }

    dd = fedarr_data(res);

    if (vd == NULL || dd == NULL){

        return;

    }

    if (nd_may_share_memory(val, &res->nd) != ND_SHARE_NONE){

        nd_init_empty(&tmp);

        if (nd_copy(NULL, val, ND_LAYOUT_C, &tmp) == OTI_OK){

            fedarr_set_slice_R(&tmp, starti, stopi, stepi, startj, stopj, stepj, res);
            nd_release(&tmp);

        }

        return;

    }

    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (jj = 0; jj < sncols; jj++){

        int64_t j_dst = startj + jj * stepj;

        if (j_dst < 0 || (uint64_t)j_dst >= fedarr_ncols(res)){

            continue;

        }

        for (ii = 0; ii < snrows; ii++){

            int64_t i_dst = starti + ii * stepi;

            if (i_dst < 0 || (uint64_t)i_dst >= fedarr_nrows(res)){

                continue;

            }

            coeff_t  v  = vd[ii * sr + jj * sc];
            coeff_t* dp = dd + i_dst * ds1 + j_dst * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = v;

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_slice_F(fedarr_t* val,
                        int64_t starti, int64_t stopi, int64_t stepi,
                        int64_t startj, int64_t stopj, int64_t stepj,
                        fedarr_t* res){

    int64_t        snrows, sncols, ii, jj, nip, k;
    int64_t        vs0, vs1, vs2, ds0, ds1, ds2;
    const coeff_t* vd;
    coeff_t*       dd;

    if (val == NULL || !rfna_writable(res) || val->nd.ndim != 3 || res->nd.ndim != 3){

        return;

    }

    nip = (int64_t)fedarr_nip(res);

    if ((int64_t)fedarr_nip(val) != nip){

        return;

    }

    snrows = get_slice_size(starti, stopi, stepi);
    sncols = get_slice_size(startj, stopj, stepj);

    if (snrows <= 0 || sncols <= 0 || nip == 0){

        return;

    }

    if ((int64_t)fedarr_nrows(val) != snrows || (int64_t)fedarr_ncols(val) != sncols){

        return;

    }

    if (nd_may_share_memory(&val->nd, &res->nd) != ND_SHARE_NONE){

        fedarr_t tmp = fedarr_copy(val);

        if (fedarr_data(&tmp) != NULL){

            fedarr_set_slice_F(&tmp, starti, stopi, stepi, startj, stopj, stepj, res);

        }

        fedarr_free(&tmp);
        return;

    }

    vd = fedarr_data(val);
    dd = fedarr_data(res);

    if (vd == NULL || dd == NULL){

        return;

    }

    vs0 = val->nd.strides[0];
    vs1 = val->nd.strides[1];
    vs2 = val->nd.strides[2];
    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (jj = 0; jj < sncols; jj++){

        int64_t j_dst = startj + jj * stepj;

        if (j_dst < 0 || (uint64_t)j_dst >= fedarr_ncols(res)){

            continue;

        }

        for (ii = 0; ii < snrows; ii++){

            int64_t i_dst = starti + ii * stepi;

            if (i_dst < 0 || (uint64_t)i_dst >= fedarr_nrows(res)){

                continue;

            }

            const coeff_t* vp = vd + ii * vs1 + jj * vs2;
            coeff_t*       dp = dd + i_dst * ds1 + j_dst * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = vp[k * vs0];

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_item_k_r(coeff_t elm, uint64_t k, fedarr_t* res){

    int64_t  nrows, ncols, i, j, ds0, ds1, ds2;
    coeff_t* dd;

    if (!rfna_writable(res) || res->nd.ndim != 3 || k >= fedarr_nip(res)){

        return;

    }

    nrows = (int64_t)fedarr_nrows(res);
    ncols = (int64_t)fedarr_ncols(res);

    if (nrows == 0 || ncols == 0){

        return;

    }

    dd = fedarr_data(res);

    if (dd == NULL){

        return;

    }

    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];
    dd += (int64_t)k * ds0;

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            dd[i * ds1 + j * ds2] = elm;

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_item_k_R(const ndarr_t* elm, uint64_t k, fedarr_t* res){

    int64_t        nrows, ncols, rnrows, rncols, i, j;
    int64_t        sr, sc, ds0, ds1, ds2;
    const coeff_t* vd;
    coeff_t*       dd;
    ndarr_t        tmp;

    if (elm == NULL || !rfna_writable(res) || res->nd.ndim != 3 || k >= fedarr_nip(res)){

        return;

    }

    nrows = (int64_t)fedarr_nrows(res);
    ncols = (int64_t)fedarr_ncols(res);

    if (!rfna_r_unpack(elm, &rnrows, &rncols, &sr, &sc, &vd)){

        return;

    }

    if (rnrows != nrows || rncols != ncols || nrows == 0 || ncols == 0){

        return;

    }

    dd = fedarr_data(res);

    if (vd == NULL || dd == NULL){

        return;

    }

    if (nd_may_share_memory(elm, &res->nd) != ND_SHARE_NONE){

        nd_init_empty(&tmp);

        if (nd_copy(NULL, elm, ND_LAYOUT_C, &tmp) == OTI_OK){

            fedarr_set_item_k_R(&tmp, k, res);
            nd_release(&tmp);

        }

        return;

    }

    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];
    dd += (int64_t)k * ds0;

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            dd[i * ds1 + j * ds2] = vd[i * sr + j * sc];

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_item_ij_f(fednum_t* num, uint64_t i, uint64_t j, fedarr_t* res){

    int64_t        nip, k, vs, ds0, ds1, ds2;
    const coeff_t* vd;
    coeff_t*       dd;

    if (num == NULL || !rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    nip = (int64_t)fedarr_nip(res);

    if ((int64_t)fednum_nip(num) != nip ||
        i >= fedarr_nrows(res) || j >= fedarr_ncols(res) || nip == 0){

        return;

    }

    if (nd_may_share_memory(&num->nd, &res->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_copy(num);

        if (fednum_data(&tmp) != NULL){

            fedarr_set_item_ij_f(&tmp, i, j, res);

        }

        fednum_free(&tmp);
        return;

    }

    vd = fednum_data(num);
    dd = fedarr_data(res);

    if (vd == NULL || dd == NULL){

        return;

    }

    vs  = num->nd.strides[0];
    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];
    dd += (int64_t)i * ds1 + (int64_t)j * ds2;

    for (k = 0; k < nip; k++){

        dd[k * ds0] = vd[k * vs];

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_item_ij_r(coeff_t num, uint64_t i, uint64_t j, fedarr_t* res){

    int64_t  nip, k, ds0, ds1, ds2;
    coeff_t* dd;

    if (!rfna_writable(res) || res->nd.ndim != 3 ||
        i >= fedarr_nrows(res) || j >= fedarr_ncols(res)){

        return;

    }

    nip = (int64_t)fedarr_nip(res);

    if (nip == 0){

        return;

    }

    dd = fedarr_data(res);

    if (dd == NULL){

        return;

    }

    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];
    dd += (int64_t)i * ds1 + (int64_t)j * ds2;

    for (k = 0; k < nip; k++){

        dd[k * ds0] = num;

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_item_ijk_r(coeff_t num, uint64_t i, uint64_t j, uint64_t k, fedarr_t* res){

    coeff_t* dd;

    if (!rfna_writable(res) || res->nd.ndim != 3 ||
        k >= fedarr_nip(res) || i >= fedarr_nrows(res) || j >= fedarr_ncols(res)){

        return;

    }

    dd = fedarr_data(res);

    if (dd == NULL){

        return;

    }

    dd[(int64_t)k * res->nd.strides[0] +
       (int64_t)i * res->nd.strides[1] +
       (int64_t)j * res->nd.strides[2]] = num;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_f(fednum_t* num, fedarr_t* res){

    fedarr_set_all_f(num, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_R(const ndarr_t* arr, fedarr_t* res){

    int64_t        nip, nrows, ncols, rnrows, rncols, i, j, k;
    int64_t        sr, sc, ds0, ds1, ds2;
    const coeff_t* vd;
    coeff_t*       dd;
    ndarr_t        tmp;

    if (arr == NULL || !rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    nip   = (int64_t)fedarr_nip(res);
    nrows = (int64_t)fedarr_nrows(res);
    ncols = (int64_t)fedarr_ncols(res);

    if (!rfna_r_unpack(arr, &rnrows, &rncols, &sr, &sc, &vd)){

        return;

    }

    if (rnrows != nrows || rncols != ncols || nip == 0 || nrows == 0 || ncols == 0){

        return;

    }

    dd = fedarr_data(res);

    if (vd == NULL || dd == NULL){

        return;

    }

    if (nd_may_share_memory(arr, &res->nd) != ND_SHARE_NONE){

        nd_init_empty(&tmp);

        if (nd_copy(NULL, arr, ND_LAYOUT_C, &tmp) == OTI_OK){

            fedarr_set_R(&tmp, res);
            nd_release(&tmp);

        }

        return;

    }

    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            coeff_t  v  = vd[i * sr + j * sc];
            coeff_t* dp = dd + i * ds1 + j * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = v;

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_F(fedarr_t* num, fedarr_t* res){

    fedarr_copy_to(num, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_r(coeff_t num, fedarr_t* res){

    fedarr_set_all_r(num, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_all_f(fednum_t* num, fedarr_t* res){

    int64_t        nip, nrows, ncols, i, j, k;
    int64_t        vs, ds0, ds1, ds2;
    const coeff_t* vd;
    coeff_t*       dd;

    if (num == NULL || !rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    nip   = (int64_t)fedarr_nip(res);
    nrows = (int64_t)fedarr_nrows(res);
    ncols = (int64_t)fedarr_ncols(res);

    if ((int64_t)fednum_nip(num) != nip || nip == 0 || nrows == 0 || ncols == 0){

        return;

    }

    if (nd_may_share_memory(&num->nd, &res->nd) != ND_SHARE_NONE){

        fednum_t tmp = fednum_copy(num);

        if (fednum_data(&tmp) != NULL){

            fedarr_set_all_f(&tmp, res);

        }

        fednum_free(&tmp);
        return;

    }

    vd = fednum_data(num);
    dd = fedarr_data(res);

    if (vd == NULL || dd == NULL){

        return;

    }

    vs  = num->nd.strides[0];
    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            coeff_t* dp = dd + i * ds1 + j * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = vd[k * vs];

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fedarr_set_all_r(coeff_t num, fedarr_t* res){

    int64_t  nip, nrows, ncols, i, j, k, ds0, ds1, ds2;
    coeff_t* dd;

    if (!rfna_writable(res) || res->nd.ndim != 3){

        return;

    }

    nip   = (int64_t)fedarr_nip(res);
    nrows = (int64_t)fedarr_nrows(res);
    ncols = (int64_t)fedarr_ncols(res);

    if (nip == 0 || nrows == 0 || ncols == 0){

        return;

    }

    dd = fedarr_data(res);

    if (dd == NULL){

        return;

    }

    if (rfna_is_f_contig(res)){

        int64_t n = nip * nrows * ncols;

        for (k = 0; k < n; k++){

            dd[k] = num;

        }

        return;

    }

    ds0 = res->nd.strides[0];
    ds1 = res->nd.strides[1];
    ds2 = res->nd.strides[2];

    for (j = 0; j < ncols; j++){

        for (i = 0; i < nrows; i++){

            coeff_t* dp = dd + i * ds1 + j * ds2;

            for (k = 0; k < nip; k++){

                dp[k * ds0] = num;

            }

        }

    }

}
// ----------------------------------------------------------------------------------------------------
