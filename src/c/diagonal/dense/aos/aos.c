// Diagonal dense AoS array (arrdo_t): n-D ndarray container of dotinum_t.
// Unity-included from src/c/diagonal/dense.c; static prefix: dgdaos_.

dotinum_t* arrdo_data(const arrdo_t* a){
    return (a != NULL) ? (dotinum_t*)a->elems.data : NULL;
}
ndarr_t* arrdo_elems(arrdo_t* a){
    return (a != NULL) ? &a->elems : NULL;
}
int32_t arrdo_ndim(const arrdo_t* a){
    return (a != NULL) ? a->elems.ndim : 0;
}
int64_t arrdo_shape(const arrdo_t* a, int32_t d){
    return (a != NULL && d >= 0 && d < a->elems.ndim) ? a->elems.shape[d] : 0;
}
uint64_t arrdo_nrows(const arrdo_t* a){
    if (a == NULL || a->elems.ndim == 0){ return 1u; }
    return (uint64_t)a->elems.shape[0];
}
uint64_t arrdo_ncols(const arrdo_t* a){
    int32_t d;
    uint64_t prod = 1u;
    if (a == NULL || a->elems.ndim <= 1){ return 1u; }
    for (d = 1; d < a->elems.ndim; d++){ prod *= (uint64_t)a->elems.shape[d]; }
    return prod;
}
uint64_t arrdo_size(const arrdo_t* a){
    int32_t d;
    uint64_t prod = 1u;
    if (a == NULL || a->elems.data == NULL){ return 0u; }
    for (d = 0; d < a->elems.ndim; d++){ prod *= (uint64_t)a->elems.shape[d]; }
    return prod;
}

void arrdo_init_empty(arrdo_t* arr){
    if (arr != NULL){ nd_init_empty(&arr->elems); }
}
arrdo_t arrdo_init(void){
    arrdo_t a;
    arrdo_init_empty(&a);
    return a;
}

#define ARRD_W ((int64_t)(sizeof(dotinum_t) / sizeof(coeff_t)))

typedef struct {
    uint64_t  n;
    dotinum_t e[1];
} dgdaos_store_t;

static void dgdaos_store_release(void* ctx){
    dgdaos_store_t* st = (dgdaos_store_t*)ctx;
    uint64_t i;
    for (i = 0; i < st->n; i++){ doti_free(&st->e[i]); }
    free(st);
}

static size_t dgdaos_store_bytes(uint64_t sz){
    uint64_t slots = (sz > 0) ? sz : 1u;
    if (slots > (SIZE_MAX - offsetof(dgdaos_store_t, e)) / sizeof(dotinum_t)){ return 0u; }
    return offsetof(dgdaos_store_t, e) + (size_t)slots * sizeof(dotinum_t);
}

static void dgdaos_set_shape(ndarr_t* d, int32_t ndim, const int64_t* shape){
    int64_t st = ARRD_W;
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

void arrdo_free(arrdo_t* arr){
    if (arr == NULL){ return; }
    if (arr->elems.flags & ND_RETAINED){
        nd_release(&arr->elems);
    }
    arrdo_init_empty(arr);
}

static int dgdaos_alloc_nd(int32_t ndim, const int64_t* shape, ord_t trc_order, arrdo_t* res){
    uint64_t i, sz = 1u;
    int32_t d;
    size_t nbytes;
    dgdaos_store_t* store;
    ndarr_t desc;
    int st;
    if (res == NULL){ return OTI_ERR_ARGUMENT; }
    if (ndim < 0 || ndim > OTI_ND_MAXDIM || (ndim > 0 && shape == NULL)){ return OTI_ERR_SIZE; }
    if (trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    for (d = 0; d < ndim; d++){
        if (shape[d] < 0){ return OTI_ERR_SIZE; }
        sz *= (uint64_t)shape[d];
    }
    nbytes = dgdaos_store_bytes(sz);
    if (nbytes == 0 || nbytes > (size_t)INT64_MAX){ return OTI_ERR_SIZE; }
    store = (dgdaos_store_t*)calloc(1, nbytes);
    if (store == NULL){ return OTI_ERR_MEMORY; }
    store->n = sz;
    for (i = 0; i < sz; i++){ store->e[i] = doti_create_r(0.0, trc_order); }

    nd_init_empty(&desc);
    desc.data  = &store->e[0].re;
    desc.flags = ND_WRITEABLE;
    dgdaos_set_shape(&desc, ndim, shape);

    arrdo_free(res);
    st = nd_wrap(NULL, &desc, store, (int64_t)nbytes, dgdaos_store_release, store, &res->elems);
    if (st != OTI_OK){
        dgdaos_store_release(store);
        return st;
    }
    return OTI_OK;
}

int arrdo_zeros_nd_to(int32_t ndim, const int64_t* shape, ord_t trc_order, arrdo_t* res){
    return dgdaos_alloc_nd(ndim, shape, trc_order, res);
}
int arrdo_zeros_to(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdo_t* res){
    int64_t sh[2] = {(int64_t)nrows, (int64_t)ncols};
    return dgdaos_alloc_nd(2, sh, trc_order, res);
}
arrdo_t arrdo_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order){
    arrdo_t a = arrdo_init();
    if (arrdo_zeros_to(nrows, ncols, trc_order, &a) != OTI_OK){ arrdo_free(&a); }
    return a;
}
int arrdo_reshape(int32_t ndim, const int64_t* shape, arrdo_t* arr){
    uint64_t old_sz, new_sz = 1u;
    int32_t d;
    if (arr == NULL || ndim < 0 || ndim > OTI_ND_MAXDIM){ return OTI_ERR_ARGUMENT; }
    old_sz = arrdo_size(arr);
    for (d = 0; d < ndim; d++){
        if (shape[d] < 0){ return OTI_ERR_SIZE; }
        new_sz *= (uint64_t)shape[d];
    }
    if (new_sz != old_sz){ return OTI_ERR_SIZE; }
    dgdaos_set_shape(&arr->elems, ndim, shape);
    return OTI_OK;
}
int arrdo_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrdo_t* arr){
    return arrdo_zeros_to(nrows, ncols, trc_order, arr);
}

int arrdo_copy_to(const arrdo_t* arr1, arrdo_t* res){
    uint64_t i, sz;
    arrdo_t tmp = arrdo_init();
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (arr1 == res){ return OTI_OK; }
    st = dgdaos_alloc_nd(arr1->elems.ndim, arr1->elems.shape, 0, &tmp);
    if (st != OTI_OK){ return st; }
    sz = arrdo_size(arr1);
    for (i = 0; i < sz; i++){
        st = doti_copy_to(&arrdo_data(arr1)[i], &arrdo_data(&tmp)[i]);
        if (st != OTI_OK){ arrdo_free(&tmp); return st; }
    }
    arrdo_free(res);
    *res = tmp;
    return OTI_OK;
}
arrdo_t arrdo_copy(const arrdo_t* arr1){
    arrdo_t r = arrdo_init();
    if (arrdo_copy_to(arr1, &r) != OTI_OK){ arrdo_free(&r); }
    return r;
}

const dotinum_t* arrdo_get_item_ptr(uint64_t i, uint64_t j, const arrdo_t* arr1){
    uint64_t nc;
    if (arr1 == NULL || i >= arrdo_nrows(arr1) || j >= arrdo_ncols(arr1)){ return NULL; }
    nc = arrdo_ncols(arr1);
    return &arrdo_data(arr1)[i * nc + j];
}
int arrdo_set_item(const dotinum_t* num, uint64_t i, uint64_t j, arrdo_t* arr1){
    uint64_t nc;
    if (arr1 == NULL || num == NULL || i >= arrdo_nrows(arr1) || j >= arrdo_ncols(arr1)){
        return OTI_ERR_INDEX;
    }
    nc = arrdo_ncols(arr1);
    return doti_copy_to(num, &arrdo_data(arr1)[i * nc + j]);
}
int arrdo_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrdo_t* arr1){
    uint64_t nc;
    if (arr1 == NULL || i >= arrdo_nrows(arr1) || j >= arrdo_ncols(arr1)){ return OTI_ERR_INDEX; }
    nc = arrdo_ncols(arr1);
    doti_set_r(val, &arrdo_data(arr1)[i * nc + j]);
    return OTI_OK;
}

int arrdo_from_oarrd(const oarrd_t* arr1, arrdo_t* res){
    int64_t sh[OTI_ND_MAXDIM];
    int32_t d, nd;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    nd = oarrdss_ndim(arr1);
    for (d = 0; d < nd; d++){ sh[d] = oarrdss_shape(arr1, d); }
    st = dgdaos_alloc_nd(nd, sh, oarrdss_trc_order(arr1), res);
    if (st != OTI_OK){ return st; }
    if (nd == 2){
        uint64_t i, j, nr = oarrdss_nrows(arr1), nc = oarrdss_ncols(arr1);
        for (i = 0; i < nr; i++){
            for (j = 0; j < nc; j++){
                st = oarrd_get_item_to(i, j, arr1, &arrdo_data(res)[i * nc + j]);
                if (st != OTI_OK){ return st; }
            }
        }
    } else {
        uint64_t e, sz = oarrdss_size(arr1);
        int64_t idx[OTI_ND_MAXDIM];
        for (e = 0; e < sz; e++){
            uint64_t tmp = e;
            for (d = nd - 1; d >= 0; d--){
                idx[d] = (int64_t)(tmp % (uint64_t)sh[d]);
                tmp /= (uint64_t)sh[d];
            }
            st = oarrd_get_elem_to(arr1, nd, idx, &arrdo_data(res)[e]);
            if (st != OTI_OK){ return st; }
        }
    }
    return OTI_OK;
}

int arrdo_to_oarrd(const arrdo_t* arr1, oarrd_t* res){
    int64_t sh[OTI_ND_MAXDIM];
    int32_t d, nd;
    bases_t nact = 0;
    ord_t trc = 0;
    uint64_t e, sz;
    int st;
    if (arr1 == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    nd = arr1->elems.ndim;
    sz = arrdo_size(arr1);
    for (d = 0; d < nd; d++){ sh[d] = arr1->elems.shape[d]; }
    for (e = 0; e < sz; e++){
        const dotinum_t* it = &arrdo_data(arr1)[e];
        if (it->nact > nact){ nact = it->nact; }
        if (it->trc_order > trc){ trc = it->trc_order; }
    }
    st = oarrd_zeros_nd_to(nact, nd, sh, ND_LAYOUT_F, trc, res);
    if (st != OTI_OK || sz == 0){ return st; }
    {
        coeff_t* rd = oarrdss_data(res);
        ord_t max_act = 0;
        for (e = 0; e < sz; e++){
            const dotinum_t* it = &arrdo_data(arr1)[e];
            uint64_t off = e;
            if (nd == 2){
                uint64_t nc = (uint64_t)sh[1], nr = (uint64_t)sh[0];
                uint64_t r = e / nc, c = e % nc;
                off = r + c * nr;
            }
            rd[off] = it->re;
            if (it->act_order > max_act){ max_act = it->act_order; }
            if (it->p_im != NULL && it->nact > 0){
                ord_t p;
                bases_t u;
                for (p = 1; p <= it->act_order && p <= it->trc_order; p++){
                    for (u = 0; u < it->nact; u++){
                        rd[oarrdss_block_index(nact, p, u) * sz + off] =
                            it->p_im[doti_im_index(it->nact, p, u)];
                    }
                }
            }
        }
        oarrdss_set_act_order(res, max_act);
    }
    return OTI_OK;
}

arrdo_t arrdo_from_arrso(const arrso_t* arr1){
    oarrd_t soa = oarrd_from_arrso(arr1);
    arrdo_t r = arrdo_init();
    if (arrdo_from_oarrd(&soa, &r) != OTI_OK){ arrdo_free(&r); }
    oarrdss_free(&soa);
    return r;
}

arrso_t arrdo_to_arrso(const arrdo_t* arr1, dhelpl_t dhl){
    oarrd_t soa = oarrd_init();
    arrso_t r = arrso_init();
    if (arrdo_to_oarrd(arr1, &soa) == OTI_OK){
        (void)oarrdss_to_arrso_to(&soa, &r, dhl);
    }
    oarrdss_free(&soa);
    return r;
}

#define DGDAOS_BIN_OO(op)                                                                        \
    int arrdo_##op##_OO_to(const arrdo_t* a, const arrdo_t* b, arrdo_t* res){                    \
        oarrd_t sa = oarrd_init(), sb = oarrd_init(), sr = oarrd_init();                         \
        int st = arrdo_to_oarrd(a, &sa);                                                         \
        if (st == OTI_OK){ st = arrdo_to_oarrd(b, &sb); }                                        \
        if (st == OTI_OK){ st = oarrdss_##op##_OO_to(&sa, &sb, &sr); }                           \
        if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }                                    \
        oarrdss_free(&sa); oarrdss_free(&sb); oarrdss_free(&sr);                                 \
        return st;                                                                               \
    }
#define DGDAOS_BIN_oO(op)                                                                        \
    int arrdo_##op##_oO_to(const dotinum_t* n, const arrdo_t* a, arrdo_t* res){                  \
        oarrd_t sa = oarrd_init(), sr = oarrd_init();                                            \
        int st = arrdo_to_oarrd(a, &sa);                                                         \
        if (st == OTI_OK){ st = oarrd_##op##_oO_to(n, &sa, &sr); }                               \
        if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }                                    \
        oarrdss_free(&sa); oarrdss_free(&sr);                                                    \
        return st;                                                                               \
    }
#define DGDAOS_BIN_Oo(op)                                                                        \
    int arrdo_##op##_Oo_to(const arrdo_t* a, const dotinum_t* n, arrdo_t* res){                  \
        oarrd_t sa = oarrd_init(), sr = oarrd_init();                                            \
        int st = arrdo_to_oarrd(a, &sa);                                                         \
        if (st == OTI_OK){ st = oarrd_##op##_Oo_to(&sa, n, &sr); }                               \
        if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }                                    \
        oarrdss_free(&sa); oarrdss_free(&sr);                                                    \
        return st;                                                                               \
    }
#define DGDAOS_BIN_rO(op)                                                                        \
    int arrdo_##op##_rO_to(coeff_t v, const arrdo_t* a, arrdo_t* res){                           \
        oarrd_t sa = oarrd_init(), sr = oarrd_init();                                            \
        int st = arrdo_to_oarrd(a, &sa);                                                         \
        if (st == OTI_OK){ st = oarrdss_##op##_rO_to(v, &sa, &sr); }                             \
        if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }                                    \
        oarrdss_free(&sa); oarrdss_free(&sr);                                                    \
        return st;                                                                               \
    }
#define DGDAOS_BIN_Or(op)                                                                        \
    int arrdo_##op##_Or_to(const arrdo_t* a, coeff_t v, arrdo_t* res){                           \
        oarrd_t sa = oarrd_init(), sr = oarrd_init();                                            \
        int st = arrdo_to_oarrd(a, &sa);                                                         \
        if (st == OTI_OK){ st = oarrdss_##op##_Or_to(&sa, v, &sr); }                             \
        if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }                                    \
        oarrdss_free(&sa); oarrdss_free(&sr);                                                    \
        return st;                                                                               \
    }
#define DGDAOS_UNARY(op)                                                                         \
    int arrdo_##op##_to(const arrdo_t* a, arrdo_t* res){                                         \
        oarrd_t sa = oarrd_init(), sr = oarrd_init();                                            \
        int st = arrdo_to_oarrd(a, &sa);                                                         \
        if (st == OTI_OK){ st = oarrdss_##op##_to(&sa, &sr); }                                   \
        if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }                                    \
        oarrdss_free(&sa); oarrdss_free(&sr);                                                    \
        return st;                                                                               \
    }
#define DGDAOS_PARAM(op)                                                                         \
    int arrdo_##op##_to(const arrdo_t* a, coeff_t p, arrdo_t* res){                              \
        oarrd_t sa = oarrd_init(), sr = oarrd_init();                                            \
        int st = arrdo_to_oarrd(a, &sa);                                                         \
        if (st == OTI_OK){ st = oarrdss_##op##_to(&sa, p, &sr); }                                \
        if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }                                    \
        oarrdss_free(&sa); oarrdss_free(&sr);                                                    \
        return st;                                                                               \
    }

DGDAOS_BIN_OO(sum) DGDAOS_BIN_oO(sum) DGDAOS_BIN_rO(sum)
DGDAOS_BIN_OO(sub) DGDAOS_BIN_oO(sub) DGDAOS_BIN_rO(sub) DGDAOS_BIN_Oo(sub) DGDAOS_BIN_Or(sub)
DGDAOS_BIN_OO(mul) DGDAOS_BIN_oO(mul) DGDAOS_BIN_rO(mul)
DGDAOS_BIN_OO(div) DGDAOS_BIN_oO(div) DGDAOS_BIN_rO(div) DGDAOS_BIN_Oo(div) DGDAOS_BIN_Or(div)
DGDAOS_UNARY(neg) DGDAOS_UNARY(abs)
DGDAOS_UNARY(exp) DGDAOS_UNARY(log) DGDAOS_UNARY(log10) DGDAOS_UNARY(sqrt) DGDAOS_UNARY(cbrt)
DGDAOS_UNARY(sin) DGDAOS_UNARY(cos) DGDAOS_UNARY(tan) DGDAOS_UNARY(asin) DGDAOS_UNARY(acos)
DGDAOS_UNARY(atan) DGDAOS_UNARY(sinh) DGDAOS_UNARY(cosh) DGDAOS_UNARY(tanh)
DGDAOS_UNARY(asinh) DGDAOS_UNARY(acosh) DGDAOS_UNARY(atanh) DGDAOS_UNARY(erf)
DGDAOS_PARAM(pow) DGDAOS_PARAM(logb)
DGDAOS_UNARY(compact)
DGDAOS_UNARY(transpose)
DGDAOS_UNARY(inv)
DGDAOS_BIN_OO(matmul)

int arrdo_truncate_base_to(bases_t base, ord_t order, const arrdo_t* a, arrdo_t* res){
    oarrd_t sa = oarrd_init(), sr = oarrd_init();
    int st = arrdo_to_oarrd(a, &sa);
    if (st == OTI_OK){ st = oarrdss_truncate_base_to(base, order, &sa, &sr); }
    if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }
    oarrdss_free(&sa); oarrdss_free(&sr);
    return st;
}
int arrdo_truncate_im_to(imdir_t idx, ord_t order, const arrdo_t* a, arrdo_t* res){
    oarrd_t sa = oarrd_init(), sr = oarrd_init();
    int st = arrdo_to_oarrd(a, &sa);
    if (st == OTI_OK){ st = oarrdss_truncate_im_to(idx, order, &sa, &sr); }
    if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }
    oarrdss_free(&sa); oarrdss_free(&sr);
    return st;
}
int arrdo_truncate_order_to(ord_t order, const arrdo_t* a, arrdo_t* res){
    oarrd_t sa = oarrd_init(), sr = oarrd_init();
    int st = arrdo_to_oarrd(a, &sa);
    if (st == OTI_OK){ st = oarrdss_truncate_order_to(order, &sa, &sr); }
    if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }
    oarrdss_free(&sa); oarrdss_free(&sr);
    return st;
}
int arrdo_get_order_im_to(ord_t order, const arrdo_t* a, arrdo_t* res){
    oarrd_t sa = oarrd_init(), sr = oarrd_init();
    int st = arrdo_to_oarrd(a, &sa);
    if (st == OTI_OK){ st = oarrdss_get_order_im_to(order, &sa, &sr); }
    if (st == OTI_OK){ st = arrdo_from_oarrd(&sr, res); }
    oarrdss_free(&sa); oarrdss_free(&sr);
    return st;
}
int arrdo_solve_to(const arrdo_t* K, const arrdo_t* b, arrdo_t* x){
    oarrd_t sK = oarrd_init(), sb = oarrd_init(), sx = oarrd_init();
    int st = arrdo_to_oarrd(K, &sK);
    if (st == OTI_OK){ st = arrdo_to_oarrd(b, &sb); }
    if (st == OTI_OK){ st = oarrdss_solve_to(&sK, &sb, &sx); }
    if (st == OTI_OK){ st = arrdo_from_oarrd(&sx, x); }
    oarrdss_free(&sK); oarrdss_free(&sb); oarrdss_free(&sx);
    return st;
}
int arrdo_det_to(const arrdo_t* A, dotinum_t* res){
    oarrd_t sA = oarrd_init();
    int st = arrdo_to_oarrd(A, &sA);
    if (st == OTI_OK){ st = oarrd_det_to(&sA, res); }
    oarrdss_free(&sA);
    return st;
}
#undef DGDAOS_BIN_OO
#undef DGDAOS_BIN_oO
#undef DGDAOS_BIN_Oo
#undef DGDAOS_BIN_rO
#undef DGDAOS_BIN_Or
#undef DGDAOS_UNARY
#undef DGDAOS_PARAM
