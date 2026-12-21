// Diagonal semi-sparse AoS arrays (arrdss_t) on ndarr_t (PLAN-diagonal.md Phase 3).
// Unity-included from src/c/diagonal.c; static prefix: dgaa_.
// Zero precomputed multiplication tables; zero dhelpl_t (except arrdss_to_arrso); zero exit().

#define DGAA_EW_CHUNK   16
#define DGAA_EW_MIN_PAR 64
#define DGAA_MAX_SDIM   (OTI_ND_MAXDIM - 1)

typedef struct {
    uint64_t    n;   ///< Elements owned by the store (freed with it).
    dssotinum_t e[1]; ///< Elements (at least one slot allocated, also for empty arrays).
} dgaa_store_t;

static void dgaa_store_release(void* ctx){
    dgaa_store_t* st = (dgaa_store_t*)ctx;
    uint64_t e;

    for (e = 0; e < st->n; e++){
        dssoti_free(&st->e[e]);
    }
    free(st);
}

static inline dgaa_store_t* dgaa_store_of(const arrdss_t* arr){
    return (dgaa_store_t*)nd_buffer_base(arr->elems.buf);
}

static int dgaa_shape_size(uint64_t nrows, uint64_t ncols, uint64_t* out){
    if (nrows != 0 && ncols > UINT64_MAX / nrows){
        return OTI_ERR_SIZE;
    }
    *out = nrows * ncols;
    return OTI_OK;
}

static size_t dgaa_store_bytes(uint64_t size){
    uint64_t slots = (size > 0) ? size : 1;

    if (slots > (SIZE_MAX - offsetof(dgaa_store_t, e)) / sizeof(dssotinum_t)){
        return 0;
    }
    return offsetof(dgaa_store_t, e) + (size_t)slots * sizeof(dssotinum_t);
}

static void dgaa_set_layout(ndarr_t* d, uint64_t nrows, uint64_t ncols){
    d->ndim       = 2;
    d->dtype      = OTI_F64;
    d->shape[0]   = (int64_t)nrows;
    d->shape[1]   = (int64_t)ncols;
    d->strides[0] = (int64_t)ncols * ARRDSS_W;
    d->strides[1] = ARRDSS_W;
    nd_update_flags(d);
}

static void dgaa_set_shape(ndarr_t* d, int32_t ndim, const int64_t* shape){
    int64_t st = ARRDSS_W;
    int32_t k;

    d->ndim  = ndim;
    d->dtype = OTI_F64;
    for (k = ndim - 1; k >= 0; k--){
        d->shape[k]   = shape[k];
        d->strides[k] = st;
        st *= (shape[k] > 0) ? shape[k] : 1;
    }
    nd_update_flags(d);
}

static int dgaa_has_shape(const arrdss_t* arr, int32_t ndim, const int64_t* shape){
    int32_t d;

    if (arr->elems.ndim != ndim){
        return 0;
    }
    for (d = 0; d < ndim; d++){
        if (arr->elems.shape[d] != shape[d]){
            return 0;
        }
    }
    return 1;
}

static int dgaa_same_shape(const arrdss_t* a, const arrdss_t* b){
    return dgaa_has_shape(a, b->elems.ndim, b->elems.shape);
}

static int dgaa_check_shape(uint64_t nrows, uint64_t ncols){
    uint64_t lim = (uint64_t)INT64_MAX / sizeof(dssotinum_t);

    if (nrows > lim || ncols > lim){
        return OTI_ERR_SIZE;
    }
    if (nrows != 0 && ncols != 0 && nrows > lim / ncols){
        return OTI_ERR_SIZE;
    }
    return OTI_OK;
}

static int dgaa_check_unshared(const arrdss_t* arr){
    if (!(arr->elems.flags & ND_RETAINED)){
        return OTI_OK;
    }
    if (nd_buffer_refs(arr->elems.buf) == 1 && nd_buffer_exports(arr->elems.buf) == 0){
        return OTI_OK;
    }
    return OTI_ERR_BUSY;
}

static int dgaa_store_new(uint64_t nrows, uint64_t ncols, uint64_t size, int zero, ndarr_t* out){
    size_t nbytes = dgaa_store_bytes(size);
    dgaa_store_t* st;
    ndarr_t d;

    nd_init_empty(out);
    if (nbytes == 0 || nbytes > (size_t)INT64_MAX){
        return OTI_ERR_SIZE;
    }
    st = zero ? (dgaa_store_t*)calloc(1, nbytes) : (dgaa_store_t*)malloc(nbytes);
    if (st == NULL){
        return OTI_ERR_MEMORY;
    }
    st->n = 0;

    nd_init_empty(&d);
    d.data  = &st->e[0].re;
    d.flags = ND_WRITEABLE;
    dgaa_set_layout(&d, nrows, ncols);

    return (nd_wrap(NULL, &d, st, (int64_t)nbytes, dgaa_store_release, st, out) == OTI_OK)
           ? OTI_OK : OTI_ERR_MEMORY;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     LIFECYCLE     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

void arrdss_init_empty(arrdss_t* arr){
    nd_init_empty(&arr->elems);
    arr->elems.flags = ND_C_CONTIG | ND_F_CONTIG | ND_WRITEABLE;
    dgaa_set_layout(&arr->elems, 0, 0);
}

arrdss_t arrdss_init(void){
    arrdss_t arr;
    arrdss_init_empty(&arr);
    return arr;
}

int arrdss_zeros_to(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdss_t* res){
    int had_data, st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    had_data = (res->elems.flags & ND_RETAINED) != 0 && arrdss_size(res) > 0;
    st       = arrdss_resize(nrows, ncols, trc_order, res);
    if (st == OTI_OK && had_data){
        uint64_t e, n = arrdss_size(res);
        dssotinum_t* p = arrdss_data(res);
        for (e = 0; e < n; e++){
            dssoti_free(&p[e]);
            p[e] = dssoti_create_r(0.0, trc_order);
        }
    }
    return st;
}

arrdss_t arrdss_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order){
    arrdss_t arr;
    arrdss_init_empty(&arr);
    if (arrdss_resize(nrows, ncols, trc_order, &arr) != OTI_OK){
        arrdss_free(&arr);
    }
    return arr;
}

int arrdss_reshape(int32_t ndim, const int64_t* shape, arrdss_t* arr){
    uint64_t size = 1, nz = 1, lim = (uint64_t)INT64_MAX / sizeof(dssotinum_t);
    int32_t d;
    int status;

    if (arr == NULL || ndim < 0 || ndim > DGAA_MAX_SDIM || (ndim > 0 && shape == NULL)){
        return OTI_ERR_SIZE;
    }
    for (d = 0; d < ndim; d++){
        if (shape[d] < 0 || (shape[d] != 0 && size > UINT64_MAX / (uint64_t)shape[d])){
            return OTI_ERR_SIZE;
        }
        if (shape[d] > 0){
            if ((uint64_t)shape[d] > lim || nz > lim / (uint64_t)shape[d]){
                return OTI_ERR_SIZE;
            }
            nz *= (uint64_t)shape[d];
        }
        size *= (uint64_t)shape[d];
    }
    if (size != arrdss_size(arr)){
        return OTI_ERR_SIZE;
    }
    if (dgaa_has_shape(arr, ndim, shape)){
        return OTI_OK;
    }
    status = dgaa_check_unshared(arr);
    if (status != OTI_OK){
        return status;
    }
    dgaa_set_shape(&arr->elems, ndim, shape);
    return OTI_OK;
}

int arrdss_zeros_nd_to(int32_t ndim, const int64_t* shape, ord_t trc_order, arrdss_t* res){
    uint64_t nr, nc = 1;
    int32_t d;
    int status;

    if (res == NULL || ndim < 0 || ndim > DGAA_MAX_SDIM || (ndim > 0 && shape == NULL)){
        return OTI_ERR_SIZE;
    }
    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    for (d = 0; d < ndim; d++){
        if (shape[d] < 0){
            return OTI_ERR_SIZE;
        }
    }
    nr = (ndim >= 1) ? (uint64_t)shape[0] : 1;
    for (d = 1; d < ndim; d++){
        if (shape[d] != 0 && nc > UINT64_MAX / (uint64_t)shape[d]){
            return OTI_ERR_SIZE;
        }
        nc *= (uint64_t)shape[d];
    }
    status = arrdss_zeros_to(nr, nc, trc_order, res);
    if (status == OTI_OK && ndim != 2){
        status = arrdss_reshape(ndim, shape, res);
    }
    return status;
}

int arrdss_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdss_t* arr){
    uint64_t e, size = 0, old, keep;
    int owns, st;
    dgaa_store_t *st_old, *st_new;
    ndarr_t d;

    if (arr == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(arr->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    st = dgaa_shape_size(nrows, ncols, &size);
    if (st != OTI_OK || dgaa_check_shape(nrows, ncols) != OTI_OK){
        return OTI_ERR_SIZE;
    }
    owns = (arr->elems.flags & ND_RETAINED) != 0;
    old  = owns ? arrdss_size(arr) : 0;

    if (arrdss_ndim(arr) == 2 && nrows == arrdss_nrows(arr) && ncols == arrdss_ncols(arr)
        && (owns || size == 0)){
        return OTI_OK;
    }
    st = dgaa_check_unshared(arr);
    if (st != OTI_OK){
        return st;
    }
    if (size == old){
        dgaa_set_layout(&arr->elems, nrows, ncols);
        return OTI_OK;
    }
    if (size > old && trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (size >= SIZE_MAX / sizeof(dssotinum_t)){
        return OTI_ERR_SIZE;
    }

    keep = (size < old) ? size : old;
    st   = dgaa_store_new(nrows, ncols, size, keep == 0, &d);
    if (st != OTI_OK){
        return st;
    }
    st_new = (dgaa_store_t*)nd_buffer_base(d.buf);
    if (keep > 0){
        memcpy(st_new->e, arrdss_data(arr), (size_t)keep * sizeof(dssotinum_t));
        st_new->n = keep;
        for (e = keep; e < size; e++){
            st_new->e[e] = dssoti_create_r(0.0, trc_order);
            st_new->n    = e + 1;
        }
    } else {
        for (e = 0; e < size; e++){
            st_new->e[e].trc_order = trc_order;
            st_new->e[e].flag      = 1;
        }
        st_new->n = size;
    }

    if (owns){
        st_old = dgaa_store_of(arr);
        for (e = size; e < old; e++){
            dssoti_free(&st_old->e[e]);
        }
        st_old->n = 0;
        nd_release(&arr->elems);
    }
    nd_move(&d, &arr->elems);
    return OTI_OK;
}

static int dgaa_resize_nd(int32_t ndim, const int64_t* shape, ord_t trc_order, arrdss_t* res){
    uint64_t nr = (ndim >= 1) ? (uint64_t)shape[0] : 1, nc = 1;
    int32_t d;
    int st;

    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (dgaa_has_shape(res, ndim, shape)
        && ((res->elems.flags & ND_RETAINED) || arrdss_size(res) == 0)){
        return OTI_OK;
    }
    for (d = 1; d < ndim; d++){
        if (shape[d] < 0 || (shape[d] != 0 && nc > UINT64_MAX / (uint64_t)shape[d])){
            return OTI_ERR_SIZE;
        }
        nc *= (uint64_t)shape[d];
    }
    st = arrdss_resize(nr, nc, trc_order, res);
    if (st == OTI_OK && ndim != 2){
        st = arrdss_reshape(ndim, shape, res);
    }
    return st;
}

static int dgaa_resize_like(const arrdss_t* arr1, ord_t trc_order, arrdss_t* res){
    return dgaa_resize_nd(arrdss_ndim(arr1), arr1->elems.shape, trc_order, res);
}

void arrdss_free(arrdss_t* arr){
    if (arr == NULL){
        return;
    }
    if (arr->elems.flags & ND_RETAINED){
        nd_release(&arr->elems);
    }
    arrdss_init_empty(arr);
}

int arrdss_copy_to(const arrdss_t* arr1, arrdss_t* res){
    uint64_t e, n;
    int st;

    if (arr1 == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (arr1 == res){
        return (res->elems.flags & ND_WRITEABLE) ? OTI_OK : OTI_ERR_READONLY;
    }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){
        return st;
    }
    n = arrdss_size(arr1);
    for (e = 0; e < n; e++){
        st = dssoti_copy_to(&arrdss_data(arr1)[e], &arrdss_data(res)[e]);
        if (st != OTI_OK){
            return st;
        }
    }
    return OTI_OK;
}

arrdss_t arrdss_copy(const arrdss_t* arr1){
    arrdss_t res;
    arrdss_init_empty(&res);
    if (arrdss_copy_to(arr1, &res) != OTI_OK){
        arrdss_free(&res);
    }
    return res;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ITEM ACCESS     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

const dssotinum_t* arrdss_get_item_ptr(uint64_t i, uint64_t j, const arrdss_t* arr1){
    if (arr1 == NULL || i >= arrdss_nrows(arr1) || j >= arrdss_ncols(arr1)){
        return NULL;
    }
    return &arrdss_data(arr1)[j + i * arrdss_ncols(arr1)];
}

int arrdss_set_item(const dssotinum_t* num, uint64_t i, uint64_t j, arrdss_t* arr1){
    if (num == NULL || arr1 == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(arr1->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (i >= arrdss_nrows(arr1) || j >= arrdss_ncols(arr1)){
        return OTI_ERR_INDEX;
    }
    return dssoti_copy_to(num, &arrdss_data(arr1)[j + i * arrdss_ncols(arr1)]);
}

int arrdss_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrdss_t* arr1){
    if (arr1 == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(arr1->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (i >= arrdss_nrows(arr1) || j >= arrdss_ncols(arr1)){
        return OTI_ERR_INDEX;
    }
    dssoti_set_r(val, &arrdss_data(arr1)[j + i * arrdss_ncols(arr1)]);
    return OTI_OK;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     CONVERSIONS     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

arrdss_t arrdss_from_arrso(const arrso_t* arr1){
    arrdss_t res = arrdss_zeros(arr1->nrows, arr1->ncols, 0);
    uint64_t e, n = arrdss_size(&res);
    dssotinum_t* p = arrdss_data(&res);

    for (e = 0; e < n; e++){
        dssoti_free(&p[e]);
        p[e] = dssoti_from_soti(&arr1->p_data[e]);
    }
    return res;
}

arrso_t arrdss_to_arrso(const arrdss_t* arr1, dhelpl_t dhl){
    arrso_t res = arrso_init();
    uint64_t e, n = arrdss_size(arr1);
    const dssotinum_t* p = arrdss_data(arr1);

    if (n > SIZE_MAX / sizeof(sotinum_t) - 1){
        return res;
    }
    res.p_data = (sotinum_t*)malloc((size_t)n * sizeof(sotinum_t) + 1);
    if (res.p_data == NULL){
        return res;
    }
    for (e = 0; e < n; e++){
        res.p_data[e] = dssoti_to_soti(&p[e], dhl);
    }
    res.nrows = arrdss_nrows(arr1);
    res.ncols = arrdss_ncols(arr1);
    res.size  = n;
    res.flag  = 1;
    return res;
}

static int dgaa_cmp_bases(const void* a, const void* b){
    bases_t x = *(const bases_t*)a, y = *(const bases_t*)b;
    return (x > y) - (x < y);
}

int arrdss_to_oarrdss(const arrdss_t* arr1, oarrdss_t* res){
    uint64_t e, n, m, sz;
    int32_t nd, k_ax;
    const dssotinum_t* adata;
    size_t total = 0, t, maxk = 0;
    bases_t *p_u = NULL, ku = 0, *pos = NULL;
    ord_t trc = 0, act = 0, p;
    oarrdss_t local;
    oarrdss_t* out = res;
    int st = OTI_OK, use_local = 0;

    if (arr1 == NULL || res == NULL || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    n     = arrdss_nrows(arr1);
    m     = arrdss_ncols(arr1);
    sz    = arrdss_size(arr1);
    nd    = arrdss_ndim(arr1);
    adata = arrdss_data(arr1);

    oarrdss_init_empty(&local);
    if (!dgob_res_direct(res)){
        out       = &local;
        use_local = 1;
    }

    for (e = 0; e < sz; e++){
        total += adata[e].nbases;
        if (adata[e].nbases > maxk){
            maxk = adata[e].nbases;
        }
    }

    p_u = (bases_t*)malloc(total * sizeof(bases_t) + 1);
    pos = (bases_t*)malloc(maxk * sizeof(bases_t) + 1);
    if (p_u == NULL || pos == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }

    for (e = 0, t = 0; e < sz; e++){
        const dssotinum_t* x = &adata[e];
        if (x->nbases > 0){
            if (x->p_bases != NULL){
                memcpy(p_u + t, x->p_bases, (size_t)x->nbases * sizeof(bases_t));
            } else {
                bases_t u;
                for (u = 0; u < x->nbases; u++){
                    p_u[t + u] = (bases_t)(u + 1u);
                }
            }
        }
        t += x->nbases;
        if (x->trc_order > trc){
            trc = x->trc_order;
        }
    }

    if (total > 1){
        qsort(p_u, total, sizeof(bases_t), dgaa_cmp_bases);
    }
    for (t = 0; t < total; t++){
        if (ku == 0 || p_u[ku - 1] != p_u[t]){
            p_u[ku++] = p_u[t];
        }
    }

    st = oarrdss_zeros_nd_to((ku > 0) ? p_u : NULL, ku, nd,
                             (nd > 0) ? arr1->elems.shape : NULL, ND_LAYOUT_F, trc, out);
    if (st != OTI_OK){
        goto cleanup;
    }

    for (e = 0; e < sz; e++){
        const dssotinum_t* x = &adata[e];
        int64_t s = 0;
        coeff_t* rd = oarrdss_data(out);
        ord_t top = (x->act_order < trc) ? x->act_order : trc;
        bases_t u;

        if (nd == 2){
            uint64_t i = e / m, j = e % m;
            s = (int64_t)(i + j * n);
        } else {
            uint64_t r = e;
            for (k_ax = nd - 1; k_ax >= 0; k_ax--){
                int64_t ext = arr1->elems.shape[k_ax];
                int64_t ix  = (int64_t)(r % (uint64_t)ext);
                r          /= (uint64_t)ext;
                s          += ix * out->blocks.strides[1 + k_ax];
            }
        }

        rd[s] = x->re;

        if (x->nbases > 0 && top > 0 && x->p_im != NULL){
            for (u = 0; u < x->nbases; u++){
                bases_t lbl = (x->p_bases != NULL) ? x->p_bases[u] : (bases_t)(u + 1u);
                size_t lo = 0, hi = ku;
                while (lo < hi){
                    size_t mid = lo + (hi - lo) / 2u;
                    if (p_u[mid] < lbl){
                        lo = mid + 1u;
                    } else {
                        hi = mid;
                    }
                }
                pos[u] = (bases_t)lo;
            }
            for (p = 1; p <= top; p++){
                const coeff_t* src_p = x->p_im + (size_t)(p - 1u) * (size_t)x->nbases;
                for (u = 0; u < x->nbases; u++){
                    uint64_t blk = oarrdss_block_index(ku, p, pos[u]);
                    rd[blk * sz + (uint64_t)s] = src_p[u];
                }
            }
        }

        if (top > act){
            act = top;
        }
    }

    oarrdss_set_act_order(out, act);
    if (use_local){
        st = dgob_store(&local, res);
    }

cleanup:
    if (use_local){
        oarrdss_free(&local);
    }
    free(p_u);
    free(pos);
    return st;
}

int arrdss_from_oarrdss(const oarrdss_t* arr1, arrdss_t* res){
    int32_t nd, d;
    uint64_t e, sz;
    int64_t idx[OTI_ND_MAXDIM];
    int st;

    if (arr1 == NULL || res == NULL || dgob_check_kind(arr1) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    nd = oarrdss_ndim(arr1);
    st = dgaa_resize_nd(nd, (nd > 0) ? arr1->blocks.shape + 1 : NULL,
                        oarrdss_trc_order(arr1), res);
    if (st != OTI_OK){
        return st;
    }

    if (nd == 2){
        uint64_t i, j, nr = oarrdss_nrows(arr1), nc = oarrdss_ncols(arr1);
        for (i = 0; i < nr; i++){
            for (j = 0; j < nc; j++){
                st = oarrdss_get_item_to(i, j, arr1, &arrdss_data(res)[j + i * nc]);
                if (st != OTI_OK){
                    return st;
                }
            }
        }
        return OTI_OK;
    }

    sz = arrdss_size(res);
    for (d = 0; d < nd; d++){
        idx[d] = 0;
    }
    for (e = 0; e < sz; e++){
        st = oarrdss_get_elem_to(arr1, nd, idx, &arrdss_data(res)[e]);
        if (st != OTI_OK){
            return st;
        }
        for (d = nd - 1; d >= 0; d--){
            if (++idx[d] < arr1->blocks.shape[1 + d]){
                break;
            }
            idx[d] = 0;
        }
    }
    return OTI_OK;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     FIXED-CHUNK DISPATCH     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgaa_run_chunks(uint64_t n, int64_t chunk_sz, uint64_t min_par,
                           oti_chunk_fn fn, void* arg){
    int64_t nch = oti_exec_nchunks((int64_t)n, chunk_sz);

    if (n >= min_par && nch >= 2){
        int32_t w = oti_exec_plan(NULL, (int64_t)n, chunk_sz, 1.0);
        if (w >= 2){
            oti_ctx run = *oti_ctx_default();
            run.exec.nthreads = w;
            return oti_parallel_for(&run, nch, fn, arg);
        }
    }
    return oti_serial_for(nch, fn, arg);
}

typedef struct {
    const arrdss_t*    a;
    const arrdss_t*    b;
    const dssotinum_t* num;
    coeff_t            val;
    bases_t            base;
    imdir_t            idx;
    ord_t              order;
    arrdss_t*          res;
    int (*bin_oo)(const dssotinum_t*, const dssotinum_t*, dssotinum_t*);
    int (*bin_or)(const dssotinum_t*, coeff_t, dssotinum_t*);
    int (*bin_ro)(coeff_t, const dssotinum_t*, dssotinum_t*);
    int (*unary_d)(const dssotinum_t*, dssotinum_t*);
    int (*unary_r)(const dssotinum_t*, coeff_t, dssotinum_t*);
    int kind;
} dgaa_ew_job_t;

static int dgaa_ew_chunk(void* arg, int64_t chunk, int32_t worker){
    const dgaa_ew_job_t* j = (const dgaa_ew_job_t*)arg;
    const dssotinum_t* ad = arrdss_data(j->a);
    const dssotinum_t* bd = (j->b != NULL) ? arrdss_data(j->b) : NULL;
    dssotinum_t* rd = arrdss_data(j->res);
    uint64_t n = arrdss_size(j->a);
    uint64_t e0 = (uint64_t)chunk * DGAA_EW_CHUNK, e1 = e0 + DGAA_EW_CHUNK, e;
    int st = OTI_OK;

    (void)worker;
    if (e1 > n){
        e1 = n;
    }

    for (e = e0; e < e1 && st == OTI_OK; e++){
        switch (j->kind){
            case 0: st = j->bin_oo(&ad[e], &bd[e], &rd[e]); break;
            case 1: st = j->bin_oo(j->num, &ad[e], &rd[e]); break;
            case 2: st = j->bin_oo(&ad[e], j->num, &rd[e]); break;
            case 3: st = j->bin_or(&ad[e], j->val, &rd[e]); break;
            case 4: st = j->bin_ro(j->val, &ad[e], &rd[e]); break;
            case 5: st = j->unary_d(&ad[e], &rd[e]); break;
            case 6: st = j->unary_r(&ad[e], j->val, &rd[e]); break;
            case 7:
                st = dssoti_copy_to(&ad[e], &rd[e]);
                if (st == OTI_OK){
                    st = dssoti_set_item_base(0.0, j->base, j->order, &rd[e]);
                }
                break;
            case 8:
                st = dssoti_copy_to(&ad[e], &rd[e]);
                if (st == OTI_OK){
                    bases_t b = 0;
                    if (j->order == 0){
                        rd[e].re = 0.0;
                    } else if (dssoti_global_to_pure_base(j->idx, j->order, &b)){
                        st = dssoti_set_item_base(0.0, b, j->order, &rd[e]);
                    }
                }
                break;
            case 9:
                st = dssoti_copy_to(&ad[e], &rd[e]);
                if (st == OTI_OK){
                    st = dssoti_truncate_order(j->order, &rd[e]);
                }
                break;
            case 10:
                st = dssoti_extract_im_to(&ad[e], j->order, &rd[e]);
                break;
            default:
                st = dssoti_copy_to(&ad[e], &rd[e]);
                if (st == OTI_OK){
                    st = dssoti_compact(&rd[e]);
                }
                break;
        }
    }
    return st;
}

#define DGAA_DEF_OO(name, fn)                                                                      \
int name(const arrdss_t* arr1, const arrdss_t* arr2, arrdss_t* res){                               \
    dgaa_ew_job_t j;                                                                               \
    int st;                                                                                        \
    if (arr1 == NULL || arr2 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }                   \
    if (!dgaa_same_shape(arr1, arr2)){ return OTI_ERR_SIZE; }                                      \
    st = dgaa_resize_like(arr1, 0, res);                                                           \
    if (st != OTI_OK){ return st; }                                                                \
    memset(&j, 0, sizeof(j));                                                                      \
    j.a = arr1; j.b = arr2; j.res = res; j.bin_oo = fn; j.kind = 0;                                \
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);  \
}

#define DGAA_DEF_oO(name, fn)                                                                      \
int name(const dssotinum_t* num, const arrdss_t* arr1, arrdss_t* res){                             \
    dgaa_ew_job_t j;                                                                               \
    int st;                                                                                        \
    if (num == NULL || arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }                    \
    st = dgaa_resize_like(arr1, 0, res);                                                           \
    if (st != OTI_OK){ return st; }                                                                \
    memset(&j, 0, sizeof(j));                                                                      \
    j.a = arr1; j.num = num; j.res = res; j.bin_oo = fn; j.kind = 1;                               \
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);  \
}

#define DGAA_DEF_Oo(name, fn)                                                                      \
int name(const arrdss_t* arr1, const dssotinum_t* num, arrdss_t* res){                             \
    dgaa_ew_job_t j;                                                                               \
    int st;                                                                                        \
    if (arr1 == NULL || num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }                    \
    st = dgaa_resize_like(arr1, 0, res);                                                           \
    if (st != OTI_OK){ return st; }                                                                \
    memset(&j, 0, sizeof(j));                                                                      \
    j.a = arr1; j.num = num; j.res = res; j.bin_oo = fn; j.kind = 2;                               \
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);  \
}

#define DGAA_DEF_Or(name, fn)                                                                      \
int name(const arrdss_t* arr1, coeff_t val, arrdss_t* res){                                        \
    dgaa_ew_job_t j;                                                                               \
    int st;                                                                                        \
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }                                   \
    st = dgaa_resize_like(arr1, 0, res);                                                           \
    if (st != OTI_OK){ return st; }                                                                \
    memset(&j, 0, sizeof(j));                                                                      \
    j.a = arr1; j.val = val; j.res = res; j.bin_or = fn; j.kind = 3;                               \
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);  \
}

#define DGAA_DEF_rO(name, fn)                                                                      \
int name(coeff_t val, const arrdss_t* arr1, arrdss_t* res){                                        \
    dgaa_ew_job_t j;                                                                               \
    int st;                                                                                        \
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }                                   \
    st = dgaa_resize_like(arr1, 0, res);                                                           \
    if (st != OTI_OK){ return st; }                                                                \
    memset(&j, 0, sizeof(j));                                                                      \
    j.a = arr1; j.val = val; j.res = res; j.bin_ro = fn; j.kind = 4;                               \
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);  \
}

#define DGAA_DEF_rO_Or(name, fn)                                                                   \
int name(coeff_t val, const arrdss_t* arr1, arrdss_t* res){                                        \
    dgaa_ew_job_t j;                                                                               \
    int st;                                                                                        \
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }                                   \
    st = dgaa_resize_like(arr1, 0, res);                                                           \
    if (st != OTI_OK){ return st; }                                                                \
    memset(&j, 0, sizeof(j));                                                                      \
    j.a = arr1; j.val = val; j.res = res; j.bin_or = fn; j.kind = 3;                               \
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);  \
}

#define DGAA_DEF_UNARY(name, fn)                                                                   \
int name(const arrdss_t* arr1, arrdss_t* res){                                                     \
    dgaa_ew_job_t j;                                                                               \
    int st;                                                                                        \
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }                                   \
    st = dgaa_resize_like(arr1, 0, res);                                                           \
    if (st != OTI_OK){ return st; }                                                                \
    memset(&j, 0, sizeof(j));                                                                      \
    j.a = arr1; j.res = res; j.unary_d = fn; j.kind = 5;                                           \
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);  \
}

DGAA_DEF_OO(arrdss_sum_OO_to, dssoti_sum_oo_to)
DGAA_DEF_oO(arrdss_sum_oO_to, dssoti_sum_oo_to)
DGAA_DEF_rO_Or(arrdss_sum_rO_to, dssoti_sum_or_to)
DGAA_DEF_OO(arrdss_sub_OO_to, dssoti_sub_oo_to)
DGAA_DEF_oO(arrdss_sub_oO_to, dssoti_sub_oo_to)
DGAA_DEF_rO(arrdss_sub_rO_to, dssoti_sub_ro_to)
DGAA_DEF_Oo(arrdss_sub_Oo_to, dssoti_sub_oo_to)
DGAA_DEF_Or(arrdss_sub_Or_to, dssoti_sub_or_to)
DGAA_DEF_OO(arrdss_mul_OO_to, dssoti_mul_oo_to)
DGAA_DEF_oO(arrdss_mul_oO_to, dssoti_mul_oo_to)
DGAA_DEF_rO_Or(arrdss_mul_rO_to, dssoti_mul_or_to)
DGAA_DEF_OO(arrdss_div_OO_to, dssoti_div_oo_to)
DGAA_DEF_oO(arrdss_div_oO_to, dssoti_div_oo_to)
DGAA_DEF_rO(arrdss_div_rO_to, dssoti_div_ro_to)
DGAA_DEF_Oo(arrdss_div_Oo_to, dssoti_div_oo_to)
DGAA_DEF_Or(arrdss_div_Or_to, dssoti_div_or_to)

DGAA_DEF_UNARY(arrdss_neg_to,   dssoti_neg_to)
DGAA_DEF_UNARY(arrdss_abs_to,   dssoti_abs_to)
DGAA_DEF_UNARY(arrdss_exp_to,   dssoti_exp_to)
DGAA_DEF_UNARY(arrdss_log_to,   dssoti_log_to)
DGAA_DEF_UNARY(arrdss_log10_to, dssoti_log10_to)
DGAA_DEF_UNARY(arrdss_sqrt_to,  dssoti_sqrt_to)
DGAA_DEF_UNARY(arrdss_cbrt_to,  dssoti_cbrt_to)
DGAA_DEF_UNARY(arrdss_sin_to,   dssoti_sin_to)
DGAA_DEF_UNARY(arrdss_cos_to,   dssoti_cos_to)
DGAA_DEF_UNARY(arrdss_tan_to,   dssoti_tan_to)
DGAA_DEF_UNARY(arrdss_asin_to,  dssoti_asin_to)
DGAA_DEF_UNARY(arrdss_acos_to,  dssoti_acos_to)
DGAA_DEF_UNARY(arrdss_atan_to,  dssoti_atan_to)
DGAA_DEF_UNARY(arrdss_sinh_to,  dssoti_sinh_to)
DGAA_DEF_UNARY(arrdss_cosh_to,  dssoti_cosh_to)
DGAA_DEF_UNARY(arrdss_tanh_to,  dssoti_tanh_to)
DGAA_DEF_UNARY(arrdss_asinh_to, dssoti_asinh_to)
DGAA_DEF_UNARY(arrdss_acosh_to, dssoti_acosh_to)
DGAA_DEF_UNARY(arrdss_atanh_to, dssoti_atanh_to)
DGAA_DEF_UNARY(arrdss_erf_to,   dssoti_erf_to)

int arrdss_pow_to(const arrdss_t* arr1, coeff_t ex, arrdss_t* res){
    dgaa_ew_job_t j;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){ return st; }
    memset(&j, 0, sizeof(j));
    j.a = arr1; j.val = ex; j.res = res; j.unary_r = dssoti_pow_to; j.kind = 6;
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);
}

int arrdss_logb_to(const arrdss_t* arr1, coeff_t base, arrdss_t* res){
    dgaa_ew_job_t j;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){ return st; }
    memset(&j, 0, sizeof(j));
    j.a = arr1; j.val = base; j.res = res; j.unary_r = dssoti_logb_to; j.kind = 6;
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);
}

int arrdss_truncate_base_to(bases_t base, ord_t order, const arrdss_t* arr1, arrdss_t* res){
    dgaa_ew_job_t j;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){ return st; }
    memset(&j, 0, sizeof(j));
    j.a = arr1; j.base = base; j.order = order; j.res = res; j.kind = 7;
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);
}

int arrdss_truncate_im_to(imdir_t idx, ord_t order, const arrdss_t* arr1, arrdss_t* res){
    dgaa_ew_job_t j;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){ return st; }
    memset(&j, 0, sizeof(j));
    j.a = arr1; j.idx = idx; j.order = order; j.res = res; j.kind = 8;
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);
}

int arrdss_truncate_order_to(ord_t order, const arrdss_t* arr1, arrdss_t* res){
    dgaa_ew_job_t j;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){ return st; }
    memset(&j, 0, sizeof(j));
    j.a = arr1; j.order = order; j.res = res; j.kind = 9;
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);
}

int arrdss_get_order_im_to(ord_t order, const arrdss_t* arr1, arrdss_t* res){
    dgaa_ew_job_t j;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){ return st; }
    memset(&j, 0, sizeof(j));
    j.a = arr1; j.order = order; j.res = res; j.kind = 10;
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);
}

int arrdss_compact_to(const arrdss_t* arr1, arrdss_t* res){
    dgaa_ew_job_t j;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgaa_resize_like(arr1, 0, res);
    if (st != OTI_OK){ return st; }
    memset(&j, 0, sizeof(j));
    j.a = arr1; j.res = res; j.kind = 11;
    return dgaa_run_chunks(arrdss_size(arr1), DGAA_EW_CHUNK, DGAA_EW_MIN_PAR, dgaa_ew_chunk, &j);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     MATRIX & LINEAR ALGEBRA     -------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgaa_store_replace(arrdss_t* tmp, arrdss_t* res){
    if (!(res->elems.flags & ND_WRITEABLE)){
        arrdss_free(tmp);
        return OTI_ERR_READONLY;
    }
    if (dgaa_check_unshared(res) != OTI_OK){
        arrdss_free(tmp);
        return OTI_ERR_BUSY;
    }
    if (res->elems.flags & ND_RETAINED){
        nd_release(&res->elems);
    }
    nd_move(&tmp->elems, &res->elems);
    arrdss_init_empty(tmp);
    return OTI_OK;
}

int arrdss_transpose_to(const arrdss_t* arr1, arrdss_t* res){
    uint64_t i, j, nr, nc;
    const dssotinum_t* ad;
    dssotinum_t* td;
    arrdss_t tmp;
    int st;

    if (arr1 == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    nr = arrdss_nrows(arr1);
    nc = arrdss_ncols(arr1);
    ad = arrdss_data(arr1);

    arrdss_init_empty(&tmp);
    st = arrdss_resize(nc, nr, 0, &tmp);
    if (st != OTI_OK){
        arrdss_free(&tmp);
        return st;
    }
    td = arrdss_data(&tmp);
    for (i = 0; i < nr; i++){
        for (j = 0; j < nc; j++){
            st = dssoti_copy_to(&ad[j + i * nc], &td[i + j * nr]);
            if (st != OTI_OK){
                arrdss_free(&tmp);
                return st;
            }
        }
    }
    return dgaa_store_replace(&tmp, res);
}

int arrdss_matmul_OO_to(const arrdss_t* arr1, const arrdss_t* arr2, arrdss_t* res){
    oarrdss_t sA, sB, sR;
    int st;

    if (arr1 == NULL || arr2 == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (arrdss_ncols(arr1) != arrdss_nrows(arr2)){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&sA);
    oarrdss_init_empty(&sB);
    oarrdss_init_empty(&sR);

    st = arrdss_to_oarrdss(arr1, &sA);
    if (st == OTI_OK){
        st = arrdss_to_oarrdss(arr2, &sB);
    }
    if (st == OTI_OK){
        st = oarrdss_matmul_OO_to(&sA, &sB, &sR);
    }
    if (st == OTI_OK){
        st = arrdss_from_oarrdss(&sR, res);
    }

    oarrdss_free(&sA);
    oarrdss_free(&sB);
    oarrdss_free(&sR);
    return st;
}

int arrdss_solve_to(const arrdss_t* K, const arrdss_t* b, arrdss_t* x){
    oarrdss_t sK, sb, sx;
    int status;

    if (K == NULL || b == NULL || x == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(x->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&sK);
    oarrdss_init_empty(&sb);
    oarrdss_init_empty(&sx);

    status = arrdss_to_oarrdss(K, &sK);
    if (status == OTI_OK){
        status = arrdss_to_oarrdss(b, &sb);
    }
    if (status == OTI_OK){
        status = oarrdss_solve_to(&sK, &sb, &sx);
    }
    if (status == OTI_OK){
        status = arrdss_from_oarrdss(&sx, x);
    }

    oarrdss_free(&sK);
    oarrdss_free(&sb);
    oarrdss_free(&sx);
    return status;
}

int arrdss_inv_to(const arrdss_t* A, arrdss_t* res){
    oarrdss_t sA, sr;
    int status;

    if (A == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&sA);
    oarrdss_init_empty(&sr);

    status = arrdss_to_oarrdss(A, &sA);
    if (status == OTI_OK){
        status = oarrdss_inv_to(&sA, &sr);
    }
    if (status == OTI_OK){
        status = arrdss_from_oarrdss(&sr, res);
    }

    oarrdss_free(&sA);
    oarrdss_free(&sr);
    return status;
}

int arrdss_det_to(const arrdss_t* A, dssotinum_t* res){
    oarrdss_t sA;
    int status;

    if (A == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&sA);
    status = arrdss_to_oarrdss(A, &sA);
    if (status == OTI_OK){
        status = oarrdss_det_to(&sA, res);
    }
    oarrdss_free(&sA);
    return status;
}
