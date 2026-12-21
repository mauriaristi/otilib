// Semi-sparse AoS arrays (arrss_t) on ndarr_t. See include/oti/semisparse/array/array.h.
// All elementwise and matmul loops dispatch fixed logical chunks through oti_parallel_for() /
// oti_serial_for() so results are bit-identical across worker counts.


/// Fixed chunk size (elements) for AoS elementwise loops.
#define ARRSS_EW_CHUNK 16

/// Minimum element count to run AoS elementwise loops in parallel.
#define ARRSS_EW_MIN_PAR 64

/// Fixed chunk size (elements) for AoS matrix multiplication.
#define ARRSS_MM_CHUNK 4

/// Minimum output element count to run AoS matrix multiplication in parallel.
#define ARRSS_MM_MIN_PAR 16


// *******************************************************************************************************
typedef struct {
    uint64_t      n; ///< Elements owned by the store (freed with it).
    ssotinum_t e[1]; ///< Elements (at least one slot allocated, also for empty arrays).
} arrss_store_t;
// -------------------------------------------------------------------------------------------------------


static void arrss_store_release(void* ctx){

    arrss_store_t* st = (arrss_store_t*)ctx;
    uint64_t e;

    for (e = 0; e < st->n; e++){
        ssoti_free(&st->e[e]);
    }

    free(st);

}


static inline arrss_store_t* arrss_store_of(const arrss_t* arr){

    return (arrss_store_t*)nd_buffer_base(arr->elems.buf);

}


static size_t arrss_store_bytes(uint64_t size){

    uint64_t slots = (size > 0) ? size : 1;

    if (slots > (SIZE_MAX - offsetof(arrss_store_t, e)) / sizeof(ssotinum_t)){
        return 0;
    }

    return offsetof(arrss_store_t, e) + (size_t)slots * sizeof(ssotinum_t);

}


static void arrss_set_layout(ndarr_t* d, uint64_t nrows, uint64_t ncols){

    d->ndim       = 2;
    d->dtype      = OTI_F64;
    d->shape[0]   = (int64_t)nrows;
    d->shape[1]   = (int64_t)ncols;
    d->strides[0] = (int64_t)ncols * ARRSS_W;
    d->strides[1] = ARRSS_W;
    nd_update_flags(d);

}


static void arrss_set_shape(ndarr_t* d, int32_t ndim, const int64_t* shape){

    int64_t st = ARRSS_W;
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


static int arrss_has_shape(const arrss_t* arr, int32_t ndim, const int64_t* shape){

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


static int arrss_same_shape(const arrss_t* a, const arrss_t* b){

    return arrss_has_shape(a, b->elems.ndim, b->elems.shape);

}


static int arrss_check_shape(uint64_t nrows, uint64_t ncols){

    uint64_t lim = (uint64_t)INT64_MAX / sizeof(ssotinum_t);

    if (nrows > lim || ncols > lim){
        return OTI_ERR_MEMORY;
    }

    if (nrows != 0 && ncols != 0 && nrows > lim / ncols){
        return OTI_ERR_MEMORY;
    }

    return OTI_OK;

}


static int arrss_check_unshared(const arrss_t* arr){

    if (!(arr->elems.flags & ND_RETAINED)){
        return OTI_OK;
    }

    if (nd_buffer_refs(arr->elems.buf) == 1 && nd_buffer_exports(arr->elems.buf) == 0){
        return OTI_OK;
    }

    return OTI_ERR_BUSY;

}


static int arrss_store_new(uint64_t nrows, uint64_t ncols, uint64_t size, int zero, ndarr_t* out){

    size_t nbytes = arrss_store_bytes(size);
    arrss_store_t* st;
    ndarr_t d;

    nd_init_empty(out);

    if (nbytes == 0 || nbytes > (size_t)INT64_MAX){
        return OTI_ERR_MEMORY;
    }

    st = zero ? (arrss_store_t*)calloc(1, nbytes) : (arrss_store_t*)malloc(nbytes);

    if (st == NULL){
        return OTI_ERR_MEMORY;
    }

    st->n = 0;

    nd_init_empty(&d);
    d.data  = &st->e[0].re;
    d.flags = ND_WRITEABLE;
    arrss_set_layout(&d, nrows, ncols);

    return (nd_wrap(NULL, &d, st, (int64_t)nbytes, arrss_store_release, st, out) == OTI_OK)
           ? OTI_OK : OTI_ERR_MEMORY;

}


// *******************************************************************************************************
void arrss_init_empty(arrss_t* arr){

    nd_init_empty(&arr->elems);
    arr->elems.flags = ND_C_CONTIG | ND_F_CONTIG | ND_WRITEABLE;
    arrss_set_layout(&arr->elems, 0, 0);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrss_t arrss_init(void){

    arrss_t arr;

    arrss_init_empty(&arr);

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_zeros_to(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrss_t* res){

    int had_data, st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    had_data = (res->elems.flags & ND_RETAINED) != 0 && arrss_size(res) > 0;
    st       = arrss_resize(nrows, ncols, trc_order, res);

    if (st == OTI_OK && had_data){
        uint64_t e, n = arrss_size(res);
        ssotinum_t* p = arrss_data(res);
        for (e = 0; e < n; e++){
            ssoti_free(&p[e]);
            p[e] = ssoti_create_r(0.0, trc_order);
        }
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrss_t arrss_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order){

    arrss_t arr;

    arrss_init_empty(&arr);

    if (arrss_resize(nrows, ncols, trc_order, &arr) != OTI_OK){
        arrss_free(&arr);
    }

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_reshape(int32_t ndim, const int64_t* shape, arrss_t* arr){

    uint64_t size = 1, nz = 1, lim = (uint64_t)INT64_MAX / sizeof(ssotinum_t);
    int32_t d;
    int status;

    if (arr == NULL || ndim < 0 || ndim > OTI_ND_MAXDIM - 1 || (ndim > 0 && shape == NULL)){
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

    if (size != arrss_size(arr)){
        return OTI_ERR_SIZE;
    }

    if (arrss_has_shape(arr, ndim, shape)){
        return OTI_OK;
    }

    status = arrss_check_unshared(arr);

    if (status != OTI_OK){
        return status;
    }

    arrss_set_shape(&arr->elems, ndim, shape);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_zeros_nd_to(int32_t ndim, const int64_t* shape, ord_t trc_order, arrss_t* res){

    uint64_t nr, nc = 1;
    int32_t d;
    int status;

    if (res == NULL || ndim < 0 || ndim > OTI_ND_MAXDIM - 1 || (ndim > 0 && shape == NULL)){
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

    status = arrss_zeros_to(nr, nc, trc_order, res);

    if (status == OTI_OK && ndim != 2){
        status = arrss_reshape(ndim, shape, res);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrss_t* arr){

    uint64_t e, size = 0, old, keep;
    int owns;
    arrss_store_t *st_old, *st_new;
    ndarr_t d;
    int st;

    if (arr == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (!(arr->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    st = oarrss_shape_size(nrows, ncols, &size);

    if (st != OTI_OK){
        return OTI_ERR_MEMORY;
    }

    if (arrss_check_shape(nrows, ncols) != OTI_OK){
        return OTI_ERR_MEMORY;
    }

    owns = (arr->elems.flags & ND_RETAINED) != 0;
    old  = owns ? arrss_size(arr) : 0;

    if (arrss_ndim(arr) == 2 && nrows == arrss_nrows(arr) && ncols == arrss_ncols(arr)
        && (owns || size == 0)){
        return OTI_OK;
    }

    st = arrss_check_unshared(arr);

    if (st != OTI_OK){
        return st;
    }

    if (size == old){
        arrss_set_layout(&arr->elems, nrows, ncols);
        return OTI_OK;
    }

    if (size > old && trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    if (size >= SIZE_MAX / sizeof(ssotinum_t)){
        return OTI_ERR_MEMORY;
    }

    keep = (size < old) ? size : old;
    st   = arrss_store_new(nrows, ncols, size, keep == 0, &d);

    if (st != OTI_OK){
        return st;
    }

    st_new = (arrss_store_t*)nd_buffer_base(d.buf);

    if (keep > 0){
        memcpy(st_new->e, arrss_data(arr), (size_t)keep * sizeof(ssotinum_t));
        st_new->n = keep;

        for (e = keep; e < size; e++){
            st_new->e[e] = ssoti_create_r(0.0, trc_order);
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
        st_old = arrss_store_of(arr);
        for (e = size; e < old; e++){
            ssoti_free(&st_old->e[e]);
        }
        st_old->n = 0;
        nd_release(&arr->elems);
    }

    nd_move(&d, &arr->elems);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


static int arrss_resize_nd(int32_t ndim, const int64_t* shape, ord_t trc_order, arrss_t* res){

    uint64_t nr = (ndim >= 1) ? (uint64_t)shape[0] : 1, nc = 1;
    int32_t d;
    int st;

    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (arrss_has_shape(res, ndim, shape)
        && ((res->elems.flags & ND_RETAINED) || arrss_size(res) == 0)){
        return OTI_OK;
    }

    for (d = 1; d < ndim; d++){
        if (shape[d] < 0 || (shape[d] != 0 && nc > UINT64_MAX / (uint64_t)shape[d])){
            return OTI_ERR_SIZE;
        }
        nc *= (uint64_t)shape[d];
    }

    st = arrss_resize(nr, nc, trc_order, res);

    if (st == OTI_OK && ndim != 2){
        st = arrss_reshape(ndim, shape, res);
    }

    return st;

}


static int arrss_resize_like(const arrss_t* arr1, ord_t trc_order, arrss_t* res){

    return arrss_resize_nd(arrss_ndim(arr1), arr1->elems.shape, trc_order, res);

}


// *******************************************************************************************************
void arrss_free(arrss_t* arr){

    if (arr == NULL){
        return;
    }

    if (arr->elems.flags & ND_RETAINED){
        nd_release(&arr->elems);
    }

    arrss_init_empty(arr);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_copy_to(const arrss_t* arr1, arrss_t* res){

    uint64_t e, n;
    int st;

    if (arr1 == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (arr1 == res){
        return (res->elems.flags & ND_WRITEABLE) ? OTI_OK : OTI_ERR_READONLY;
    }

    st = arrss_resize_like(arr1, 0, res);

    if (st != OTI_OK){
        return st;
    }

    n = arrss_size(arr1);

    for (e = 0; e < n; e++){
        st = ssoti_copy_to(&arrss_data(arr1)[e], &arrss_data(res)[e]);
        if (st != OTI_OK){
            return st;
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrss_t arrss_copy(const arrss_t* arr1){

    arrss_t res;

    arrss_init_empty(&res);

    if (arrss_copy_to(arr1, &res) != OTI_OK){
        arrss_free(&res);
    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
const ssotinum_t* arrss_get_item_ptr(uint64_t i, uint64_t j, const arrss_t* arr1){

    if (arr1 == NULL || i >= arrss_nrows(arr1) || j >= arrss_ncols(arr1)){
        return NULL;
    }

    return &arrss_data(arr1)[j + i * arrss_ncols(arr1)];

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_set_item(const ssotinum_t* num, uint64_t i, uint64_t j, arrss_t* arr1){

    if (num == NULL || arr1 == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (!(arr1->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (i >= arrss_nrows(arr1) || j >= arrss_ncols(arr1)){
        return OTI_ERR_INDEX;
    }

    return ssoti_copy_to(num, &arrss_data(arr1)[j + i * arrss_ncols(arr1)]);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrss_t* arr1){

    if (arr1 == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (!(arr1->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (i >= arrss_nrows(arr1) || j >= arrss_ncols(arr1)){
        return OTI_ERR_INDEX;
    }

    ssoti_set_r(val, &arrss_data(arr1)[j + i * arrss_ncols(arr1)]);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrss_t arrss_from_arrso(const arrso_t* arr1, dhelpl_t dhl){

    arrss_t res = arrss_zeros(arr1->nrows, arr1->ncols, 0);
    uint64_t e, n = arrss_size(&res);
    ssotinum_t* p = arrss_data(&res);

    for (e = 0; e < n; e++){
        ssoti_free(&p[e]);
        p[e] = ssoti_from_soti(&arr1->p_data[e], dhl);
    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrso_t arrss_to_arrso(const arrss_t* arr1, dhelpl_t dhl){

    arrso_t res = arrso_init();
    uint64_t e, n = arrss_size(arr1);
    const ssotinum_t* p = arrss_data(arr1);

    if (n > SIZE_MAX / sizeof(sotinum_t) - 1){
        return res;
    }

    res.p_data = (sotinum_t*)malloc((size_t)n * sizeof(sotinum_t) + 1);

    if (res.p_data == NULL){
        return res;
    }

    for (e = 0; e < n; e++){
        res.p_data[e] = ssoti_to_soti(&p[e], dhl);
    }

    res.nrows = arrss_nrows(arr1);
    res.ncols = arrss_ncols(arr1);
    res.size  = n;
    res.flag  = 1;

    return res;

}
// -------------------------------------------------------------------------------------------------------


static int arrss_cmp_bases(const void* a, const void* b){

    bases_t x = *(const bases_t*)a, y = *(const bases_t*)b;

    return (x > y) - (x < y);

}


// *******************************************************************************************************
int arrss_to_oarrss(const arrss_t* arr1, oarrss_t* res){

    uint64_t e, n = arrss_nrows(arr1), m = arrss_ncols(arr1), sz = arrss_size(arr1);
    int32_t nd = arrss_ndim(arr1), k_ax;
    const ssotinum_t* adata = arrss_data(arr1);
    size_t total = 0, t, maxk = 0;
    bases_t *p_u = NULL, ku = 0, *pos = NULL;
    ord_t trc = 0, act = 0;
    ndir_t nimag = 0, d;
    coeff_t* dst = NULL;
    oarrss_t local;
    oarrss_t* out = res;
    int st = OTI_OK, use_local = 0;

    if (arr1 == NULL || !oarrss_res_writeable(res)){
        return (res == NULL || !(res->blocks.flags & ND_WRITEABLE)) ? OTI_ERR_READONLY
                                                                    : OTI_ERR_ARGUMENT;
    }

    oarrss_init_empty(&local);

    if (!oarrss_res_direct(res)){
        out       = &local;
        use_local = 1;
    }

    for (e = 0; e < sz; e++){
        total += adata[e].nbases;
        maxk   = (adata[e].nbases > maxk) ? adata[e].nbases : maxk;
    }

    p_u = (bases_t*)malloc(total * sizeof(bases_t) + 1);
    pos = (bases_t*)malloc(maxk * sizeof(bases_t) + 1);

    if (p_u == NULL || pos == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }

    for (e = 0, t = 0; e < sz; e++){
        const ssotinum_t* x = &adata[e];
        if (x->nbases > 0){
            memcpy(p_u + t, x->p_bases, (size_t)x->nbases * sizeof(bases_t));
        }
        t  += x->nbases;
        trc = (x->trc_order > trc) ? x->trc_order : trc;
    }

    qsort(p_u, total, sizeof(bases_t), arrss_cmp_bases);

    for (t = 0; t < total; t++){
        if (ku == 0 || p_u[ku - 1] != p_u[t]){
            p_u[ku++] = p_u[t];
        }
    }

    st = ssoti_nimag_checked(ku, trc, &nimag);

    if (st == OTI_OK){
        st = oarrss_zeros_nd_to(ku > 0 ? p_u : NULL, ku, nd,
                                nd > 0 ? arr1->elems.shape : NULL, ND_LAYOUT_F, trc, out);
    }

    if (st != OTI_OK){
        goto cleanup;
    }

    dst = (coeff_t*)malloc((size_t)nimag * sizeof(coeff_t) + 1);

    if (dst == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }

    for (e = 0; e < sz; e++){

        const ssotinum_t* x = &adata[e];
        int64_t s = 0;
        coeff_t* rd = oarrss_data(out);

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

        for (d = 0; d < x->nbases; d++){
            size_t lo = 0, hi = ku, mid;
            while (lo < hi){
                mid = lo + (hi - lo) / 2;
                if (p_u[mid] < x->p_bases[d]){
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
            pos[d] = (bases_t)lo;
        }

        st = ssoti_kernel_expand(x, pos, ku, trc, dst);

        if (st != OTI_OK){
            goto cleanup;
        }

        rd[s] = x->re;

        for (d = 0; d < nimag; d++){
            rd[(1 + d) * sz + (uint64_t)s] = dst[d];
        }

        act = (x->act_order > act) ? x->act_order : act;

    }

    oarrss_set_act_order(out, (act < trc) ? act : trc);

    if (use_local){
        st = oarrss_store(&local, res);
    }

cleanup:

    if (use_local){
        oarrss_free(&local);
    }

    free(dst);
    free(p_u);
    free(pos);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_from_oarrss(const oarrss_t* arr1, arrss_t* res){

    int32_t nd, d;
    uint64_t e, sz;
    int64_t idx[OTI_ND_MAXDIM];
    int st;

    if (arr1 == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    nd = oarrss_ndim(arr1);
    st = arrss_resize_nd(nd, (nd > 0) ? arr1->blocks.shape + 1 : NULL, oarrss_trc_order(arr1),
                         res);

    if (st != OTI_OK){
        return st;
    }

    if (nd == 2){
        uint64_t i, j, nr = oarrss_nrows(arr1), nc = oarrss_ncols(arr1);
        for (i = 0; i < nr; i++){
            for (j = 0; j < nc; j++){
                st = oarrss_get_item_to(i, j, arr1, &arrss_data(res)[j + i * nc]);
                if (st != OTI_OK){
                    return st;
                }
            }
        }
        return OTI_OK;
    }

    sz = arrss_size(res);

    for (d = 0; d < nd; d++){
        idx[d] = 0;
    }

    for (e = 0; e < sz; e++){
        st = oarrss_get_elem_to(arr1, nd, idx, &arrss_data(res)[e]);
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


// -------------------------------------------------------------------------------------------------------
// ---------------------------------     FIXED-CHUNK DISPATCH     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

static int arrss_run_chunks(uint64_t n, int64_t chunk_sz, uint64_t min_par,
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
    const arrss_t*       a;
    const arrss_t*       b;
    const ssotinum_t*  num;
    coeff_t            val;
    imdir_t            idx;
    ord_t            order;
    arrss_t*           res;
    dhelpl_t           dhl;
    int (*bin_oo)(const ssotinum_t*, const ssotinum_t*, ssotinum_t*, dhelpl_t);
    int (*bin_or)(const ssotinum_t*, coeff_t, ssotinum_t*, dhelpl_t);
    int (*bin_ro)(coeff_t, const ssotinum_t*, ssotinum_t*, dhelpl_t);
    int (*unary_d)(const ssotinum_t*, ssotinum_t*, dhelpl_t);
    int (*unary_r)(const ssotinum_t*, coeff_t, ssotinum_t*, dhelpl_t);
    int (*trunc_im)(imdir_t, ord_t, const ssotinum_t*, ssotinum_t*);
    int (*trunc_ord)(ord_t, const ssotinum_t*, ssotinum_t*);
    int (*compact)(const ssotinum_t*, ssotinum_t*);
    int               kind;
} arrss_ew_job_t;


static int arrss_ew_chunk(void* arg, int64_t chunk, int32_t worker){

    const arrss_ew_job_t* j = (const arrss_ew_job_t*)arg;
    const ssotinum_t* ad = arrss_data(j->a);
    const ssotinum_t* bd = (j->b != NULL) ? arrss_data(j->b) : NULL;
    ssotinum_t* rd = arrss_data(j->res);
    uint64_t n = arrss_size(j->a);
    uint64_t e0 = (uint64_t)chunk * ARRSS_EW_CHUNK, e1 = e0 + ARRSS_EW_CHUNK, e;
    int st = OTI_OK;

    (void)worker;

    if (e1 > n){
        e1 = n;
    }

    for (e = e0; e < e1 && st == OTI_OK; e++){
        switch (j->kind){
            case 0: st = j->bin_oo(&ad[e], &bd[e], &rd[e], j->dhl); break;
            case 1: st = j->bin_oo(j->num, &ad[e], &rd[e], j->dhl); break;
            case 2: st = j->bin_oo(&ad[e], j->num, &rd[e], j->dhl); break;
            case 3: st = j->bin_or(&ad[e], j->val, &rd[e], j->dhl); break;
            case 4: st = j->bin_ro(j->val, &ad[e], &rd[e], j->dhl); break;
            case 5: st = j->unary_d(&ad[e], &rd[e], j->dhl); break;
            case 6: st = j->unary_r(&ad[e], j->val, &rd[e], j->dhl); break;
            case 7: st = j->trunc_im(j->idx, j->order, &ad[e], &rd[e]); break;
            case 8: st = j->trunc_ord(j->order, &ad[e], &rd[e]); break;
            default: st = j->compact(&ad[e], &rd[e]); break;
        }
    }

    return st;

}


#define ARRSS_DEF_OO(name, fn)                                                                       \
int name(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl){                      \
    arrss_ew_job_t j;                                                                                \
    int st;                                                                                          \
    if (!arrss_same_shape(arr1, arr2)){ return OTI_ERR_SIZE; }                                       \
    st = arrss_resize_like(arr1, 0, res);                                                            \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.b = arr2; j.res = res; j.dhl = dhl; j.bin_oo = fn; j.kind = 0;                     \
    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j); \
}

#define ARRSS_DEF_oO(name, fn)                                                                       \
int name(const ssotinum_t* num, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                    \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize_like(arr1, 0, res);                                                        \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.num = num; j.res = res; j.dhl = dhl; j.bin_oo = fn; j.kind = 1;                    \
    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j); \
}

#define ARRSS_DEF_Oo(name, fn)                                                                       \
int name(const arrss_t* arr1, const ssotinum_t* num, arrss_t* res, dhelpl_t dhl){                    \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize_like(arr1, 0, res);                                                        \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.num = num; j.res = res; j.dhl = dhl; j.bin_oo = fn; j.kind = 2;                    \
    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j); \
}

#define ARRSS_DEF_Or(name, fn)                                                                       \
int name(const arrss_t* arr1, coeff_t val, arrss_t* res, dhelpl_t dhl){                              \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize_like(arr1, 0, res);                                                        \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.val = val; j.res = res; j.dhl = dhl; j.bin_or = fn; j.kind = 3;                    \
    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j); \
}

#define ARRSS_DEF_rO(name, fn)                                                                       \
int name(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                              \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize_like(arr1, 0, res);                                                        \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.val = val; j.res = res; j.dhl = dhl; j.bin_ro = fn; j.kind = 4;                    \
    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j); \
}

#define ARRSS_DEF_rO_Or(name, fn)                                                                    \
int name(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                              \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize_like(arr1, 0, res);                                                        \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.val = val; j.res = res; j.dhl = dhl; j.bin_or = fn; j.kind = 3;                    \
    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j); \
}

#define ARRSS_DEF_UNARY(name, fn)                                                                    \
int name(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                                           \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize_like(arr1, 0, res);                                                        \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.res = res; j.dhl = dhl; j.unary_d = fn; j.kind = 5;                                \
    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j); \
}

ARRSS_DEF_OO(arrss_sum_OO_to, ssoti_sum_oo_to)
ARRSS_DEF_oO(arrss_sum_oO_to, ssoti_sum_oo_to)
ARRSS_DEF_rO_Or(arrss_sum_rO_to, ssoti_sum_or_to)
ARRSS_DEF_OO(arrss_sub_OO_to, ssoti_sub_oo_to)
ARRSS_DEF_oO(arrss_sub_oO_to, ssoti_sub_oo_to)
ARRSS_DEF_rO(arrss_sub_rO_to, ssoti_sub_ro_to)
ARRSS_DEF_Oo(arrss_sub_Oo_to, ssoti_sub_oo_to)
ARRSS_DEF_Or(arrss_sub_Or_to, ssoti_sub_or_to)
ARRSS_DEF_OO(arrss_mul_OO_to, ssoti_mul_oo_to)
ARRSS_DEF_oO(arrss_mul_oO_to, ssoti_mul_oo_to)
ARRSS_DEF_rO_Or(arrss_mul_rO_to, ssoti_mul_or_to)
ARRSS_DEF_OO(arrss_div_OO_to, ssoti_div_oo_to)
ARRSS_DEF_oO(arrss_div_oO_to, ssoti_div_oo_to)
ARRSS_DEF_rO(arrss_div_rO_to, ssoti_div_ro_to)
ARRSS_DEF_Oo(arrss_div_Oo_to, ssoti_div_oo_to)
ARRSS_DEF_Or(arrss_div_Or_to, ssoti_div_or_to)

ARRSS_DEF_UNARY(arrss_neg_to,   ssoti_neg_to)
ARRSS_DEF_UNARY(arrss_exp_to,   ssoti_exp_to)
ARRSS_DEF_UNARY(arrss_log_to,   ssoti_log_to)
ARRSS_DEF_UNARY(arrss_log10_to, ssoti_log10_to)
ARRSS_DEF_UNARY(arrss_sqrt_to,  ssoti_sqrt_to)
ARRSS_DEF_UNARY(arrss_cbrt_to,  ssoti_cbrt_to)
ARRSS_DEF_UNARY(arrss_sin_to,   ssoti_sin_to)
ARRSS_DEF_UNARY(arrss_cos_to,   ssoti_cos_to)
ARRSS_DEF_UNARY(arrss_tan_to,   ssoti_tan_to)
ARRSS_DEF_UNARY(arrss_asin_to,  ssoti_asin_to)
ARRSS_DEF_UNARY(arrss_acos_to,  ssoti_acos_to)
ARRSS_DEF_UNARY(arrss_atan_to,  ssoti_atan_to)
ARRSS_DEF_UNARY(arrss_sinh_to,  ssoti_sinh_to)
ARRSS_DEF_UNARY(arrss_cosh_to,  ssoti_cosh_to)
ARRSS_DEF_UNARY(arrss_tanh_to,  ssoti_tanh_to)
ARRSS_DEF_UNARY(arrss_asinh_to, ssoti_asinh_to)
ARRSS_DEF_UNARY(arrss_acosh_to, ssoti_acosh_to)
ARRSS_DEF_UNARY(arrss_atanh_to, ssoti_atanh_to)
ARRSS_DEF_UNARY(arrss_erf_to,   ssoti_erf_to)


int arrss_pow_to(const arrss_t* arr1, coeff_t ex, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize_like(arr1, 0, res);

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.val = ex; j.res = res; j.dhl = dhl; j.unary_r = ssoti_pow_to; j.kind = 6;

    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}


int arrss_truncate_im_to(imdir_t idx, ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize_like(arr1, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.idx = idx; j.order = order; j.res = res; j.trunc_im = ssoti_truncate_im_to;
    j.kind = 7;

    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}


int arrss_truncate_order_to(ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize_like(arr1, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.order = order; j.res = res; j.trunc_ord = ssoti_truncate_order_to; j.kind = 8;

    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}


int arrss_get_order_im_to(ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize_like(arr1, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.order = order; j.res = res; j.trunc_ord = ssoti_get_order_im_to; j.kind = 8;

    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}


int arrss_compact_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize_like(arr1, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.res = res; j.compact = ssoti_compact_to; j.kind = 9;

    return arrss_run_chunks(arrss_size(arr1), ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}


typedef struct {
    const arrss_t* a;
    const arrss_t* b;
    arrss_t*     tmp;
    uint64_t       m;
    uint64_t       p;
    uint64_t      np;
    dhelpl_t     dhl;
} arrss_mm_job_t;


static int arrss_mm_chunk(void* arg, int64_t chunk, int32_t worker){

    const arrss_mm_job_t* j = (const arrss_mm_job_t*)arg;
    const ssotinum_t* ad = arrss_data(j->a);
    const ssotinum_t* bd = arrss_data(j->b);
    ssotinum_t* td = arrss_data(j->tmp);
    uint64_t e0 = (uint64_t)chunk * ARRSS_MM_CHUNK, e1 = e0 + ARRSS_MM_CHUNK, e, l;
    ssotinum_t prod = ssoti_init();
    int st = OTI_OK;

    (void)worker;

    if (e1 > j->np){
        e1 = j->np;
    }

    for (e = e0; e < e1 && st == OTI_OK; e++){
        uint64_t r = e / j->p, c = e % j->p;
        ssotinum_t* acc = &td[e];

        if (j->m > 0){
            st = ssoti_mul_oo_to(&ad[r * j->m], &bd[c], acc, j->dhl);
        }

        for (l = 1; l < j->m && st == OTI_OK; l++){
            st = ssoti_mul_oo_to(&ad[l + r * j->m], &bd[c + l * j->p], &prod, j->dhl);
            if (st == OTI_OK){
                st = ssoti_sum_oo_to(acc, &prod, acc, j->dhl);
            }
        }
    }

    ssoti_free(&prod);

    return st;

}


static int arrss_store_replace(arrss_t* tmp, arrss_t* res){

    int st;

    if (!(res->elems.flags & ND_WRITEABLE)){
        arrss_free(tmp);
        return OTI_ERR_READONLY;
    }

    if (arrss_check_unshared(res) != OTI_OK){
        arrss_free(tmp);
        return OTI_ERR_BUSY;
    }

    if (res->elems.flags & ND_RETAINED){
        nd_release(&res->elems);
    }

    nd_move(&tmp->elems, &res->elems);
    arrss_init_empty(tmp);
    st = OTI_OK;

    return st;

}


// *******************************************************************************************************
int arrss_matmul_OO_to(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl){

    uint64_t n = arrss_nrows(arr1), m = arrss_ncols(arr1), p = arrss_ncols(arr2), np = 0;
    arrss_t tmp;
    arrss_mm_job_t j;
    int st;

    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (arrss_nrows(arr2) != m){
        return OTI_ERR_SIZE;
    }

    arrss_init_empty(&tmp);
    st = oarrss_shape_size(n, p, &np);

    if (st == OTI_OK){
        st = arrss_resize(n, p, 0, &tmp);
    }

    if (st != OTI_OK){
        arrss_free(&tmp);
        return st;
    }

    j.a = arr1; j.b = arr2; j.tmp = &tmp; j.m = m; j.p = p; j.np = np; j.dhl = dhl;
    st = arrss_run_chunks(np, ARRSS_MM_CHUNK, ARRSS_MM_MIN_PAR, arrss_mm_chunk, &j);

    if (st != OTI_OK){
        arrss_free(&tmp);
        return st;
    }

    return arrss_store_replace(&tmp, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_transpose_to(const arrss_t* arr1, arrss_t* res){

    uint64_t i, j, nr = arrss_nrows(arr1), nc = arrss_ncols(arr1);
    const ssotinum_t* ad = arrss_data(arr1);
    ssotinum_t* td;
    arrss_t tmp;
    int st;

    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    arrss_init_empty(&tmp);
    st = arrss_resize(nc, nr, 0, &tmp);

    if (st != OTI_OK){
        arrss_free(&tmp);
        return st;
    }

    td = arrss_data(&tmp);

    for (i = 0; i < nr; i++){
        for (j = 0; j < nc; j++){
            st = ssoti_copy_to(&ad[j + i * nc], &td[i + j * nr]);
            if (st != OTI_OK){
                arrss_free(&tmp);
                return st;
            }
        }
    }

    return arrss_store_replace(&tmp, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_solve_to(const arrss_t* K, const arrss_t* b, arrss_t* x, dhelpl_t dhl){

    oarrss_t sK, sb, sx;
    int status;

    if (!(x->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    oarrss_init_empty(&sK);
    oarrss_init_empty(&sb);
    oarrss_init_empty(&sx);

    status = arrss_to_oarrss(K, &sK);

    if (status == OTI_OK){
        status = arrss_to_oarrss(b, &sb);
    }

    if (status == OTI_OK){
        status = oarrss_solve_to(&sK, &sb, &sx, dhl);
    }

    if (status == 0){
        status = arrss_from_oarrss(&sx, x);
    }

    oarrss_free(&sK);
    oarrss_free(&sb);
    oarrss_free(&sx);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_inv_to(const arrss_t* A, arrss_t* res, dhelpl_t dhl){

    oarrss_t sA, sr;
    int status;

    if (!(res->elems.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    oarrss_init_empty(&sA);
    oarrss_init_empty(&sr);

    status = arrss_to_oarrss(A, &sA);

    if (status == OTI_OK){
        status = oarrss_inv_to(&sA, &sr, dhl);
    }

    if (status == 0){
        status = arrss_from_oarrss(&sr, res);
    }

    oarrss_free(&sA);
    oarrss_free(&sr);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_det_to(const arrss_t* A, ssotinum_t* res, dhelpl_t dhl){

    oarrss_t sA;
    int status;

    oarrss_init_empty(&sA);

    status = arrss_to_oarrss(A, &sA);

    if (status == OTI_OK){
        status = oarrss_det_to(&sA, res, dhl);
    }

    oarrss_free(&sA);

    return status;

}
// -------------------------------------------------------------------------------------------------------
