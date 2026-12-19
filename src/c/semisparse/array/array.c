// Semi-sparse AoS arrays (arrss_t). See include/oti/semisparse/array/array.h.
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
arrss_t arrss_init(void){

    arrss_t arr;

    arr.p_data = NULL;
    arr.nrows  = 0;
    arr.ncols  = 0;
    arr.size   = 0;
    arr.flag   = 1;

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrss_t arrss_zeros(uint64_t nrows, uint64_t ncols, ord_t trc_order){

    arrss_t arr = arrss_init();

    if (arrss_resize(nrows, ncols, trc_order, &arr) != OTI_OK){
        arrss_free(&arr);
    }

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_resize(uint64_t nrows, uint64_t ncols, ord_t trc_order, arrss_t* arr){

    uint64_t e, size = 0;
    ssotinum_t* p_data;
    int st;

    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    st = oarrss_shape_size(nrows, ncols, &size);

    if (st != OTI_OK){
        return st;
    }

    if (size != arr->size){

        if (size > SIZE_MAX / sizeof(ssotinum_t) - 1){
            return OTI_ERR_MEMORY;
        }

        if (size > arr->size){

            p_data = (ssotinum_t*)realloc(arr->p_data, (size_t)size * sizeof(ssotinum_t) + 1);

            if (p_data == NULL){
                return OTI_ERR_MEMORY;
            }

            arr->p_data = p_data;

            for (e = arr->size; e < size; e++){
                arr->p_data[e] = ssoti_create_r(0.0, trc_order);
            }

        } else {

            for (e = size; e < arr->size; e++){
                ssoti_free(&arr->p_data[e]);
            }

            p_data = (ssotinum_t*)realloc(arr->p_data, (size_t)size * sizeof(ssotinum_t) + 1);

            if (p_data != NULL){
                arr->p_data = p_data;
            }

        }

    }

    arr->nrows = nrows;
    arr->ncols = ncols;
    arr->size  = size;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void arrss_free(arrss_t* arr){

    uint64_t e;

    if (arr->flag != 0){

        for (e = 0; e < arr->size; e++){
            ssoti_free(&arr->p_data[e]);
        }

        free(arr->p_data);

    }

    *arr = arrss_init();

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_copy_to(const arrss_t* arr1, arrss_t* res){

    uint64_t e;
    int st;

    if (arr1 == res){
        return OTI_OK;
    }

    st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);

    if (st != OTI_OK){
        return st;
    }

    for (e = 0; e < arr1->size; e++){

        st = ssoti_copy_to(&arr1->p_data[e], &res->p_data[e]);

        if (st != OTI_OK){
            return st;
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrss_t arrss_copy(const arrss_t* arr1){

    arrss_t res = arrss_init();

    if (arrss_copy_to(arr1, &res) != OTI_OK){
        arrss_free(&res);
    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
const ssotinum_t* arrss_get_item_ptr(uint64_t i, uint64_t j, const arrss_t* arr1){

    return &arr1->p_data[j + i * arr1->ncols];

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_set_item(const ssotinum_t* num, uint64_t i, uint64_t j, arrss_t* arr1){

    return ssoti_copy_to(num, &arr1->p_data[j + i * arr1->ncols]);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void arrss_set_item_r(coeff_t val, uint64_t i, uint64_t j, arrss_t* arr1){

    ssoti_set_r(val, &arr1->p_data[j + i * arr1->ncols]);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrss_t arrss_from_arrso(const arrso_t* arr1, dhelpl_t dhl){

    arrss_t res = arrss_zeros(arr1->nrows, arr1->ncols, 0);
    uint64_t e;

    for (e = 0; e < res.size; e++){

        ssoti_free(&res.p_data[e]);
        res.p_data[e] = ssoti_from_soti(&arr1->p_data[e], dhl);

    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrso_t arrss_to_arrso(const arrss_t* arr1, dhelpl_t dhl){

    arrso_t res = arrso_init();
    uint64_t e;

    if (arr1->size > SIZE_MAX / sizeof(sotinum_t) - 1){
        return res;
    }

    res.p_data = (sotinum_t*)malloc((size_t)arr1->size * sizeof(sotinum_t) + 1);

    if (res.p_data == NULL){
        return res;
    }

    for (e = 0; e < arr1->size; e++){
        res.p_data[e] = ssoti_to_soti(&arr1->p_data[e], dhl);
    }

    res.nrows = arr1->nrows;
    res.ncols = arr1->ncols;
    res.size  = arr1->size;
    res.flag  = 1;

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// qsort comparator for base labels.
static int arrss_cmp_bases(const void* a, const void* b){

    bases_t x = *(const bases_t*)a, y = *(const bases_t*)b;

    return (x > y) - (x < y);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_to_oarrss(const arrss_t* arr1, oarrss_t* res){

    uint64_t e, n = arr1->nrows, m = arr1->ncols;
    size_t total = 0, t, maxk = 0, dbytes = 0;
    bases_t *p_u = NULL, ku = 0, *pos = NULL;
    ord_t trc = 0, act = 0;
    ndir_t nimag = 0, d;
    coeff_t* dst = NULL;
    int st = OTI_OK;

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    // Union of the sets (sort and unique the concatenated lists); truncation order = the largest.
    for (e = 0; e < arr1->size; e++){

        total += arr1->p_data[e].nbases;
        maxk   = (arr1->p_data[e].nbases > maxk) ? arr1->p_data[e].nbases : maxk;

    }

    p_u = (bases_t*)malloc(total * sizeof(bases_t) + 1);
    pos = (bases_t*)malloc(maxk * sizeof(bases_t) + 1);

    if (p_u == NULL || pos == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }

    for (e = 0, t = 0; e < arr1->size; e++){

        const ssotinum_t* x = &arr1->p_data[e];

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
        st = oarrss_databytes(ku, trc, arr1->size, &dbytes);
    }

    if (st == OTI_OK){
        st = oarrss_reserve(res, ku, n, m, trc);
    }

    if (st == OTI_OK){
        st = oarrss_relayout(res, 0, 0, ku, p_u, trc);
    }

    if (st != OTI_OK){
        goto cleanup;
    }

    oarrss_set_layout(res, 1 + (uint64_t)nimag, n, m);

    if (dbytes > 0){
        memset(oarrss_data(res), 0, dbytes);
    }

    dst = (coeff_t*)malloc((size_t)nimag * sizeof(coeff_t) + 1);

    if (dst == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }

    // Element (i, j) (row-major here) goes to i + j*n in every block (column-major).
    for (e = 0; e < arr1->size; e++){

        const ssotinum_t* x = &arr1->p_data[e];
        uint64_t i = e / m, j = e % m, s = i + j * n;
        coeff_t* rd = oarrss_data(res);

        for (d = 0; d < x->nbases; d++){

            // Binary search of the element's base in the union.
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
            rd[(1 + d) * arr1->size + s] = dst[d];
        }

        act = (x->act_order > act) ? x->act_order : act;

    }

    oarrss_set_act_order(res, (act < trc) ? act : trc);

cleanup:

    free(dst);
    free(p_u);
    free(pos);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_from_oarrss(const oarrss_t* arr1, arrss_t* res){

    uint64_t i, j, nr = oarrss_nrows(arr1), nc = oarrss_ncols(arr1);
    int st;

    st = arrss_resize(nr, nc, oarrss_trc_order(arr1), res);

    if (st != OTI_OK){
        return st;
    }

    for (i = 0; i < nr; i++){

        for (j = 0; j < nc; j++){

            st = oarrss_get_item_to(i, j, arr1, &res->p_data[j + i * nc]);

            if (st != OTI_OK){
                return st;
            }

        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------     FIXED-CHUNK DISPATCH     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Runs fixed chunks of `chunk_sz` elements over [0, n) through oti_parallel_for() / oti_serial_for().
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int arrss_ew_chunk(void* arg, int64_t chunk, int32_t worker){

    const arrss_ew_job_t* j = (const arrss_ew_job_t*)arg;
    uint64_t e0 = (uint64_t)chunk * ARRSS_EW_CHUNK, e1 = e0 + ARRSS_EW_CHUNK, e;
    int st = OTI_OK;

    (void)worker;

    if (e1 > j->a->size){
        e1 = j->a->size;
    }

    for (e = e0; e < e1 && st == OTI_OK; e++){

        switch (j->kind){
            case 0: st = j->bin_oo(&j->a->p_data[e], &j->b->p_data[e], &j->res->p_data[e], j->dhl);
                break;
            case 1: st = j->bin_oo(j->num, &j->a->p_data[e], &j->res->p_data[e], j->dhl); break;
            case 2: st = j->bin_oo(&j->a->p_data[e], j->num, &j->res->p_data[e], j->dhl); break;
            case 3: st = j->bin_or(&j->a->p_data[e], j->val, &j->res->p_data[e], j->dhl); break;
            case 4: st = j->bin_ro(j->val, &j->a->p_data[e], &j->res->p_data[e], j->dhl); break;
            case 5: st = j->unary_d(&j->a->p_data[e], &j->res->p_data[e], j->dhl); break;
            case 6: st = j->unary_r(&j->a->p_data[e], j->val, &j->res->p_data[e], j->dhl); break;
            case 7: st = j->trunc_im(j->idx, j->order, &j->a->p_data[e], &j->res->p_data[e]); break;
            case 8: st = j->trunc_ord(j->order, &j->a->p_data[e], &j->res->p_data[e]); break;
            default: st = j->compact(&j->a->p_data[e], &j->res->p_data[e]); break;
        }

    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
#define ARRSS_DEF_OO(name, fn)                                                                       \
int name(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl){                      \
    arrss_ew_job_t j;                                                                                \
    int st;                                                                                          \
    if (arr1->nrows != arr2->nrows || arr1->ncols != arr2->ncols){ return OTI_ERR_SIZE; }            \
    st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);                                             \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.b = arr2; j.res = res; j.dhl = dhl; j.bin_oo = fn; j.kind = 0;                     \
    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);       \
}

#define ARRSS_DEF_oO(name, fn)                                                                       \
int name(const ssotinum_t* num, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                    \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);                                         \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.num = num; j.res = res; j.dhl = dhl; j.bin_oo = fn; j.kind = 1;                    \
    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);       \
}

#define ARRSS_DEF_Oo(name, fn)                                                                       \
int name(const arrss_t* arr1, const ssotinum_t* num, arrss_t* res, dhelpl_t dhl){                    \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);                                         \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.num = num; j.res = res; j.dhl = dhl; j.bin_oo = fn; j.kind = 2;                    \
    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);       \
}

#define ARRSS_DEF_Or(name, fn)                                                                       \
int name(const arrss_t* arr1, coeff_t val, arrss_t* res, dhelpl_t dhl){                              \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);                                         \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.val = val; j.res = res; j.dhl = dhl; j.bin_or = fn; j.kind = 3;                    \
    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);       \
}

#define ARRSS_DEF_rO(name, fn)                                                                       \
int name(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                              \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);                                         \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.val = val; j.res = res; j.dhl = dhl; j.bin_ro = fn; j.kind = 4;                    \
    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);       \
}

#define ARRSS_DEF_rO_Or(name, fn)                                                                    \
int name(coeff_t val, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                              \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);                                         \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.val = val; j.res = res; j.dhl = dhl; j.bin_or = fn; j.kind = 3;                    \
    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);       \
}

#define ARRSS_DEF_UNARY(name, fn)                                                                    \
int name(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){                                           \
    arrss_ew_job_t j;                                                                                \
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);                                         \
    if (st != OTI_OK){ return st; }                                                                  \
    memset(&j, 0, sizeof(j));                                                                        \
    j.a = arr1; j.res = res; j.dhl = dhl; j.unary_d = fn; j.kind = 5;                                \
    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);       \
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_pow_to(const arrss_t* arr1, coeff_t ex, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.val = ex; j.res = res; j.dhl = dhl; j.unary_r = ssoti_pow_to; j.kind = 6;

    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_truncate_im_to(imdir_t idx, ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.idx = idx; j.order = order; j.res = res; j.trunc_im = ssoti_truncate_im_to;
    j.kind = 7;

    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_truncate_order_to(ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.order = order; j.res = res; j.trunc_ord = ssoti_truncate_order_to; j.kind = 8;

    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_get_order_im_to(ord_t order, const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.order = order; j.res = res; j.trunc_ord = ssoti_get_order_im_to; j.kind = 8;

    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_compact_to(const arrss_t* arr1, arrss_t* res, dhelpl_t dhl){

    arrss_ew_job_t j;
    int st = arrss_resize(arr1->nrows, arr1->ncols, 0, res);

    (void)dhl;

    if (st != OTI_OK){
        return st;
    }

    memset(&j, 0, sizeof(j));
    j.a = arr1; j.res = res; j.compact = ssoti_compact_to; j.kind = 9;

    return arrss_run_chunks(arr1->size, ARRSS_EW_CHUNK, ARRSS_EW_MIN_PAR, arrss_ew_chunk, &j);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    const arrss_t* a;
    const arrss_t* b;
    arrss_t*     tmp;
    uint64_t       m;
    uint64_t       p;
    uint64_t      np;
    dhelpl_t     dhl;
} arrss_mm_job_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int arrss_mm_chunk(void* arg, int64_t chunk, int32_t worker){

    const arrss_mm_job_t* j = (const arrss_mm_job_t*)arg;
    uint64_t e0 = (uint64_t)chunk * ARRSS_MM_CHUNK, e1 = e0 + ARRSS_MM_CHUNK, e, l;
    ssotinum_t prod = ssoti_init();
    int st = OTI_OK;

    (void)worker;

    if (e1 > j->np){
        e1 = j->np;
    }

    for (e = e0; e < e1 && st == OTI_OK; e++){

        uint64_t r = e / j->p, c = e % j->p;
        ssotinum_t* acc = &j->tmp->p_data[e];

        if (j->m > 0){
            st = ssoti_mul_oo_to(&j->a->p_data[r * j->m], &j->b->p_data[c], acc, j->dhl);
        }

        for (l = 1; l < j->m && st == OTI_OK; l++){

            st = ssoti_mul_oo_to(&j->a->p_data[l + r * j->m], &j->b->p_data[c + l * j->p],
                                 &prod, j->dhl);

            if (st == OTI_OK){
                st = ssoti_sum_oo_to(acc, &prod, acc, j->dhl);
            }

        }

    }

    ssoti_free(&prod);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_matmul_OO_to(const arrss_t* arr1, const arrss_t* arr2, arrss_t* res, dhelpl_t dhl){

    uint64_t n = arr1->nrows, m = arr1->ncols, p = arr2->ncols, np = 0;
    arrss_t tmp = arrss_init();
    arrss_mm_job_t j;
    int st;

    if (arr2->nrows != m){
        return OTI_ERR_SIZE;
    }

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

    arrss_free(res);
    *res = tmp;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_transpose_to(const arrss_t* arr1, arrss_t* res){

    uint64_t i, j;
    arrss_t tmp = arrss_init();
    int st;

    st = arrss_resize(arr1->ncols, arr1->nrows, 0, &tmp);

    if (st != OTI_OK){
        arrss_free(&tmp);
        return st;
    }

    for (i = 0; i < arr1->nrows; i++){

        for (j = 0; j < arr1->ncols; j++){

            st = ssoti_copy_to(&arr1->p_data[j + i * arr1->ncols], &tmp.p_data[i + j * arr1->nrows]);

            if (st != OTI_OK){
                arrss_free(&tmp);
                return st;
            }

        }

    }

    arrss_free(res);
    *res = tmp;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int arrss_solve_to(const arrss_t* K, const arrss_t* b, arrss_t* x, dhelpl_t dhl){

    oarrss_t sK, sb, sx;
    int status;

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
