// Real ndarray Tier-2 linear algebra (include/oti/real/ndarray/linalg.h):
// QR, least squares, symmetric / generalized symmetric eigenproblem, SVD, general real eigenproblem.
// Unity-included from src/c/real_ndarray.c; file-static prefix: ndl2_.

#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// *******************************************************************************************************
// Maps a raw LAPACK info code from a Tier-2 wrapper into an OTI status code.
static inline int ndl2_lapack_status(int info, int convergence_op){

    if (info == 0){
        return OTI_OK;
    }
    if (info == INT_MIN){
        return OTI_ERR_BACKEND;
    }
    if (info < 0){
        return OTI_ERR_ARGUMENT;
    }

    return convergence_op ? OTI_ERR_CONVERGE : info;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Batch metadata for stacked (..., m, n) arrays.
typedef struct {
    int32_t bndim;
    int64_t bshape[OTI_ND_MAXDIM];
    int64_t nbatch;
    int64_t m;
    int64_t n;
} ndl2_batch_t;

static int ndl2_batch_of(const ndarr_t* a, int require_square, ndl2_batch_t* bm){

    int32_t i;
    int64_t nb = 1;

    memset(bm, 0, sizeof(*bm));

    if (a->ndim < 2){
        return OTI_ERR_SHAPE;
    }

    bm->m = a->shape[a->ndim - 2];
    bm->n = a->shape[a->ndim - 1];

    if (require_square && bm->m != bm->n){
        return OTI_ERR_SHAPE;
    }
    if (!oti_lapack_fits((uint64_t)(bm->m > bm->n ? bm->m : bm->n))){
        return OTI_ERR_SIZE;
    }

    bm->bndim = a->ndim - 2;
    for (i = 0; i < bm->bndim; i++){
        bm->bshape[i] = a->shape[i];
        if (oti_ckd_mul_i64(nb, bm->bshape[i], &nb)){
            return OTI_ERR_SIZE;
        }
    }
    bm->nbatch = nb;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Copies batch matrix `bi` (m x n) from `src` into column-major `dst` (lda = max(1, m)).
static void ndl2_pack_f(const ndarr_t* src, int64_t bi, const ndl2_batch_t* bm, double* dst){

    int64_t idx = bi;
    int64_t base = 0;
    int64_t r, c;
    int64_t sm = src->strides[src->ndim - 2];
    int64_t sn = src->strides[src->ndim - 1];
    int64_t ld = bm->m > 0 ? bm->m : 1;
    const double* ps = (const double*)src->data;
    int32_t i;

    for (i = bm->bndim - 1; i >= 0; i--){
        int64_t d = bm->bshape[i];
        int64_t coord = idx % d;
        idx /= d;
        base += coord * src->strides[i];
    }

    for (c = 0; c < bm->n; c++){
        for (r = 0; r < bm->m; r++){
            dst[c * ld + r] = ps[base + r * sm + c * sn];
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Copies column-major `src` (m x n, ld = max(1, m)) into batch matrix `bi` of `dst` (C-contiguous).
static void ndl2_unpack_f(const double* src, int64_t ld, int64_t m, int64_t n,
                          int64_t bi, ndarr_t* dst){

    double* pd = (double*)dst->data + bi * m * n;
    int64_t r, c;

    for (r = 0; r < m; r++){
        for (c = 0; c < n; c++){
            pd[r * n + c] = src[c * ld + r];
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Checked allocation of double / int work buffers.
static int ndl2_alloc_work(oti_ctx* ctx, int64_t nd, double** dwork, int64_t ni, int** iwork){

    int64_t bd = 0, bi = 0, total = 0;
    int st = OTI_OK;

    if (dwork != NULL){
        *dwork = NULL;
        if (nd < 0 || oti_ckd_mul_i64(nd, (int64_t)sizeof(double), &bd)){
            return OTI_ERR_SIZE;
        }
    }
    if (iwork != NULL){
        *iwork = NULL;
        if (ni < 0 || oti_ckd_mul_i64(ni, (int64_t)sizeof(int), &bi)){
            return OTI_ERR_SIZE;
        }
    }
    if (oti_ckd_add_i64(bd, bi, &total)){
        return OTI_ERR_SIZE;
    }

    st = oti_ctx_check_temp(ctx, total);
    if (st != OTI_OK){
        return st;
    }

    if (dwork != NULL && nd > 0){
        *dwork = (double*)ndb_aligned_alloc((size_t)bd);
        if (*dwork == NULL){
            return OTI_ERR_MEMORY;
        }
    }
    if (iwork != NULL && ni > 0){
        *iwork = (int*)malloc((size_t)bi);
        if (*iwork == NULL){
            if (dwork != NULL){
                ndb_aligned_free(*dwork);
                *dwork = NULL;
            }
            return OTI_ERR_MEMORY;
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Helper to allocate a C-contiguous batch output with extra tail dimensions (0, 1, or 2).
static int ndl2_alloc_batch_out(oti_ctx* ctx, const ndl2_batch_t* bm, int32_t nextra,
                                int64_t d0, int64_t d1, ndarr_t* out){

    int64_t sh[OTI_ND_MAXDIM];
    int32_t i;

    if (bm->bndim + nextra > OTI_ND_MAXDIM){
        return OTI_ERR_SHAPE;
    }
    for (i = 0; i < bm->bndim; i++){
        sh[i] = bm->bshape[i];
    }
    if (nextra >= 1){
        sh[bm->bndim] = d0;
    }
    if (nextra >= 2){
        sh[bm->bndim + 1] = d1;
    }

    return nd_alloc(ctx, OTI_F64, bm->bndim + nextra, sh, ND_LAYOUT_C, 0, out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                                          nd_qr
// *******************************************************************************************************
typedef struct {
    oti_ctx*            ctx;
    const ndarr_t*      a;
    const ndl2_batch_t* bm;
    int32_t             mode;
    ndarr_t*            q;
    ndarr_t*            r;
} ndl2_qr_arg_t;

static int ndl2_qr_chunk(void* varg, int64_t bi, int32_t worker){

    ndl2_qr_arg_t* arg = (ndl2_qr_arg_t*)varg;
    int64_t m = arg->bm->m, n = arg->bm->n;
    int64_t k = m < n ? m : n;
    int64_t rrows = (arg->mode == ND_QR_COMPLETE) ? m : k;
    int64_t qcols = (arg->mode == ND_QR_COMPLETE) ? m : k;
    int64_t acols = qcols > n ? qcols : n;
    int64_t ld = m > 0 ? m : 1;
    int lwork_q = 1, lwork_g = 1, lwork = 1;
    double wq = 0.0, *af = NULL, *tau = NULL, *work = NULL;
    int info = 0, st = OTI_OK;

    (void)worker;

    if (m == 0 || n == 0){
        if (arg->mode == ND_QR_COMPLETE && m > 0 && n == 0 && arg->q != NULL){
            double* pq = (double*)arg->q->data + bi * m * m;
            int64_t i;
            memset(pq, 0, (size_t)(m * m) * sizeof(double));
            for (i = 0; i < m; i++){
                pq[i * m + i] = 1.0;
            }
        }
        return OTI_OK;
    }

    st = ndl2_alloc_work(arg->ctx, ld * acols + k, &af, 0, NULL);
    if (st != OTI_OK){
        return st;
    }
    tau = af + ld * acols;

    oti_dgeqrf((int)m, (int)n, af, (int)ld, tau, &wq, -1, &info);
    st = ndl2_lapack_status(info, 0);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_q) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    if (st == OTI_OK && arg->mode != ND_QR_R){
        wq = 0.0;
        oti_dorgqr((int)m, (int)qcols, (int)k, af, (int)ld, tau, &wq, -1, &info);
        st = ndl2_lapack_status(info, 0);
        if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork_g) != OTI_OK){
            st = OTI_ERR_SIZE;
        }
    }
    lwork = lwork_q > lwork_g ? lwork_q : lwork_g;
    if (st == OTI_OK){
        st = ndl2_alloc_work(arg->ctx, (int64_t)lwork, &work, 0, NULL);
    }

    if (st == OTI_OK){
        memset(af, 0, (size_t)(ld * acols) * sizeof(double));
        ndl2_pack_f(arg->a, bi, arg->bm, af);
        oti_dgeqrf((int)m, (int)n, af, (int)ld, tau, work, lwork, &info);
        st = ndl2_lapack_status(info, 0);
    }
    if (st == OTI_OK && arg->r != NULL){
        double* pr = (double*)arg->r->data + bi * rrows * n;
        int64_t r0, c0;
        for (r0 = 0; r0 < rrows; r0++){
            for (c0 = 0; c0 < n; c0++){
                pr[r0 * n + c0] = (r0 <= c0) ? af[c0 * ld + r0] : 0.0;
            }
        }
    }
    if (st == OTI_OK && arg->mode != ND_QR_R && arg->q != NULL){
        oti_dorgqr((int)m, (int)qcols, (int)k, af, (int)ld, tau, work, lwork, &info);
        st = ndl2_lapack_status(info, 0);
        if (st == OTI_OK){
            ndl2_unpack_f(af, ld, m, qcols, bi, arg->q);
        }
    }

    ndb_aligned_free(work);
    ndb_aligned_free(af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_qr(oti_ctx* ctx, const ndarr_t* a, int32_t mode, ndarr_t* q, ndarr_t* r){

    ndl2_batch_t bm;
    ndl2_qr_arg_t arg;
    int64_t k, qcols, rrows;
    int st = oti_ctx_check(ctx);

    if (q != NULL){
        nd_init_empty(q);
    }
    if (r != NULL){
        nd_init_empty(r);
    }
    if (st == OTI_OK && (mode != ND_QR_REDUCED && mode != ND_QR_COMPLETE && mode != ND_QR_R)){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK && (r == NULL || (mode != ND_QR_R && q == NULL))){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK){
        st = ndbl_check_in(a);
    }
    if (st == OTI_OK){
        st = ndl2_batch_of(a, 0, &bm);
    }
    if (st == OTI_OK){
        k = bm.m < bm.n ? bm.m : bm.n;
        qcols = (mode == ND_QR_COMPLETE) ? bm.m : k;
        rrows = (mode == ND_QR_COMPLETE) ? bm.m : k;
        if (mode != ND_QR_R){
            st = ndl2_alloc_batch_out(ctx, &bm, 2, bm.m, qcols, q);
        }
        if (st == OTI_OK){
            st = ndl2_alloc_batch_out(ctx, &bm, 2, rrows, bm.n, r);
        }
    }
    if (st == OTI_OK && bm.nbatch > 0){
        arg.ctx  = ctx;
        arg.a    = a;
        arg.bm   = &bm;
        arg.mode = mode;
        arg.q    = q;
        arg.r    = r;
        st = oti_parallel_for_blas(ctx, bm.nbatch, ndl2_qr_chunk, &arg);
    }
    if (st != OTI_OK){
        if (q != NULL){ nd_release(q); }
        if (r != NULL){ nd_release(r); }
        oti_ctx_set_error(ctx, st, "nd_qr", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                                          nd_lstsq
// *******************************************************************************************************
int nd_lstsq(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b, double rcond, ndarr_t* x,
             ndarr_t* residuals, int64_t* rank, ndarr_t* s){

    int64_t m, n, nrhs, k, lda, ldb, liwork = 1;
    int64_t b_is_1d = 0, i, j;
    int rnk = 0, info = 0, iw_q = 0, lwork = 1;
    double wq = 0.0;
    double *af = NULL, *bf = NULL, *sv = NULL, *work = NULL;
    int *iwork = NULL;
    int st = oti_ctx_check(ctx);

    if (x != NULL){ nd_init_empty(x); }
    if (residuals != NULL){ nd_init_empty(residuals); }
    if (s != NULL){ nd_init_empty(s); }
    if (rank != NULL){ *rank = 0; }

    if (st == OTI_OK && x == NULL){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK){ st = ndbl_check_in(a); }
    if (st == OTI_OK){ st = ndbl_check_in(b); }
    if (st == OTI_OK && (a->ndim != 2 || (b->ndim != 1 && b->ndim != 2))){
        st = OTI_ERR_SHAPE;
    }
    if (st == OTI_OK && a->shape[0] != b->shape[0]){
        st = OTI_ERR_SHAPE;
    }
    if (st != OTI_OK){
        oti_ctx_set_error(ctx, st, "nd_lstsq", NULL);
        return st;
    }

    m = a->shape[0];
    n = a->shape[1];
    b_is_1d = (b->ndim == 1);
    nrhs = b_is_1d ? 1 : b->shape[1];
    k = m < n ? m : n;

    if (!oti_lapack_fits((uint64_t)(m > n ? (m > nrhs ? m : nrhs) : (n > nrhs ? n : nrhs)))){
        st = OTI_ERR_SIZE;
        goto fail;
    }

    if (rcond < 0.0){
        rcond = (double)(m > n ? m : n) * DBL_EPSILON;
    }

    if (b_is_1d){
        st = nd_alloc(ctx, OTI_F64, 1, &n, ND_LAYOUT_C, 0, x);
    } else {
        int64_t xsh[2] = { n, nrhs };
        st = nd_alloc(ctx, OTI_F64, 2, xsh, ND_LAYOUT_C, 0, x);
    }
    if (st == OTI_OK && s != NULL){
        st = nd_alloc(ctx, OTI_F64, 1, &k, ND_LAYOUT_C, 0, s);
    }
    if (st == OTI_OK && residuals != NULL){
        int64_t rlen = (m > n && nrhs > 0) ? nrhs : 0;
        st = nd_alloc(ctx, OTI_F64, 1, &rlen, ND_LAYOUT_C, 0, residuals);
    }
    if (st != OTI_OK){
        goto fail;
    }

    if (m == 0 || n == 0 || nrhs == 0){
        if (m == 0 || n == 0){
            st = nd_fill(ctx, x, 0.0);
            if (st == OTI_OK && s != NULL && k > 0){
                st = nd_fill(ctx, s, 0.0);
            }
        }
        if (st == OTI_OK){
            return OTI_OK;
        }
        goto fail;
    }

    lda = m > 0 ? m : 1;
    ldb = (m > n ? m : n);
    if (ldb < 1){ ldb = 1; }

    st = ndl2_alloc_work(ctx, lda * n + ldb * nrhs + k, &af, 0, NULL);
    if (st != OTI_OK){
        goto fail;
    }
    bf = af + lda * n;
    sv = bf + ldb * nrhs;

    {
        const double* pa = (const double*)a->data;
        const double* pb = (const double*)b->data;
        for (j = 0; j < n; j++){
            for (i = 0; i < m; i++){
                af[j * lda + i] = pa[i * a->strides[0] + j * a->strides[1]];
            }
        }
        memset(bf, 0, (size_t)(ldb * nrhs) * sizeof(double));
        for (j = 0; j < nrhs; j++){
            int64_t sj = b_is_1d ? 0 : b->strides[1];
            for (i = 0; i < m; i++){
                bf[j * ldb + i] = pb[i * b->strides[0] + j * sj];
            }
        }
    }

    oti_dgelsd((int)m, (int)n, (int)nrhs, af, (int)lda, bf, (int)ldb, sv, rcond, &rnk,
               &wq, -1, &iw_q, &info);
    st = ndl2_lapack_status(info, 1);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    liwork = iw_q > 1 ? (int64_t)iw_q : 1;
    if (st == OTI_OK){
        st = ndl2_alloc_work(ctx, (int64_t)lwork, &work, liwork, &iwork);
    }
    if (st == OTI_OK){
        oti_dgelsd((int)m, (int)n, (int)nrhs, af, (int)lda, bf, (int)ldb, sv, rcond, &rnk,
                   work, lwork, iwork, &info);
        st = ndl2_lapack_status(info, 1);
    }

    if (st == OTI_OK){
        double* px = (double*)x->data;
        for (i = 0; i < n; i++){
            for (j = 0; j < nrhs; j++){
                px[i * nrhs + j] = bf[j * ldb + i];
            }
        }
        if (rank != NULL){
            *rank = (int64_t)rnk;
        }
        if (s != NULL){
            memcpy(s->data, sv, (size_t)k * sizeof(double));
        }
        if (residuals != NULL && m > n){
            double* pr = (double*)residuals->data;
            if (rnk == n){
                for (j = 0; j < nrhs; j++){
                    double sum = 0.0;
                    for (i = n; i < m; i++){
                        double v = bf[j * ldb + i];
                        sum += v * v;
                    }
                    pr[j] = sum;
                }
            } else {
                int64_t empty = 0;
                nd_release(residuals);
                st = nd_alloc(ctx, OTI_F64, 1, &empty, ND_LAYOUT_C, 0, residuals);
            }
        }
    }

    ndb_aligned_free(work);
    free(iwork);
    ndb_aligned_free(af);

    if (st == OTI_OK){
        return OTI_OK;
    }

fail:
    if (x != NULL){ nd_release(x); }
    if (residuals != NULL){ nd_release(residuals); }
    if (s != NULL){ nd_release(s); }
    oti_ctx_set_error(ctx, st, "nd_lstsq", NULL);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                                          nd_eigh
// *******************************************************************************************************
typedef struct {
    oti_ctx*            ctx;
    const ndarr_t*      a;
    const ndl2_batch_t* bm;
    int32_t             lower;
    int32_t             eigvals_only;
    ndarr_t*            w;
    ndarr_t*            v;
} ndl2_eigh_arg_t;

static int ndl2_eigh_chunk(void* varg, int64_t bi, int32_t worker){

    ndl2_eigh_arg_t* arg = (ndl2_eigh_arg_t*)varg;
    int64_t n = arg->bm->n;
    int64_t ld = n > 0 ? n : 1;
    char jobz = arg->eigvals_only ? 'N' : 'V';
    char uplo = arg->lower ? 'L' : 'U';
    int64_t liwork = 1;
    int lwork = 1, iw_q = 0, info = 0, st = OTI_OK;
    double wq = 0.0, *af = NULL, *wf = NULL, *work = NULL;
    int *iwork = NULL;

    (void)worker;

    if (n == 0){
        return OTI_OK;
    }

    st = ndl2_alloc_work(arg->ctx, ld * n + n, &af, 0, NULL);
    if (st != OTI_OK){
        return st;
    }
    wf = af + ld * n;

    oti_dsyevd(jobz, uplo, (int)n, af, (int)ld, wf, &wq, -1, &iw_q, -1, &info);
    st = ndl2_lapack_status(info, 1);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    liwork = iw_q > 1 ? (int64_t)iw_q : 1;
    if (st == OTI_OK){
        st = ndl2_alloc_work(arg->ctx, (int64_t)lwork, &work, liwork, &iwork);
    }

    if (st == OTI_OK){
        ndl2_pack_f(arg->a, bi, arg->bm, af);
        oti_dsyevd(jobz, uplo, (int)n, af, (int)ld, wf, work, lwork, iwork, (int)liwork, &info);
        st = ndl2_lapack_status(info, 1);
    }
    if (st == OTI_OK){
        memcpy((double*)arg->w->data + bi * n, wf, (size_t)n * sizeof(double));
        if (!arg->eigvals_only && arg->v != NULL){
            ndl2_unpack_f(af, ld, n, n, bi, arg->v);
        }
    }

    ndb_aligned_free(work);
    free(iwork);
    ndb_aligned_free(af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_eigh(oti_ctx* ctx, const ndarr_t* a, int32_t lower, int32_t eigvals_only, ndarr_t* w,
            ndarr_t* v){

    ndl2_batch_t bm;
    ndl2_eigh_arg_t arg;
    int st = oti_ctx_check(ctx);

    if (w != NULL){ nd_init_empty(w); }
    if (v != NULL){ nd_init_empty(v); }
    if (st == OTI_OK && (lower != 0 && lower != 1)){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK && (w == NULL || (!eigvals_only && v == NULL))){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK){
        st = ndbl_check_in(a);
    }
    if (st == OTI_OK){
        st = ndl2_batch_of(a, 1, &bm);
    }
    if (st == OTI_OK){
        st = ndl2_alloc_batch_out(ctx, &bm, 1, bm.n, 0, w);
        if (st == OTI_OK && !eigvals_only){
            st = ndl2_alloc_batch_out(ctx, &bm, 2, bm.n, bm.n, v);
        }
    }
    if (st == OTI_OK && bm.nbatch > 0){
        arg.ctx          = ctx;
        arg.a            = a;
        arg.bm           = &bm;
        arg.lower        = lower;
        arg.eigvals_only = eigvals_only;
        arg.w            = w;
        arg.v            = v;
        st = oti_parallel_for_blas(ctx, bm.nbatch, ndl2_eigh_chunk, &arg);
    }
    if (st != OTI_OK){
        if (w != NULL){ nd_release(w); }
        if (v != NULL){ nd_release(v); }
        oti_ctx_set_error(ctx, st, "nd_eigh", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                                          nd_geigh
// *******************************************************************************************************
typedef struct {
    oti_ctx*            ctx;
    const ndarr_t*      a;
    const ndarr_t*      b;
    const ndl2_batch_t* bm;
    int32_t             lower;
    int32_t             eigvals_only;
    ndarr_t*            w;
    ndarr_t*            v;
} ndl2_geigh_arg_t;

static int ndl2_geigh_chunk(void* varg, int64_t bi, int32_t worker){

    ndl2_geigh_arg_t* arg = (ndl2_geigh_arg_t*)varg;
    int64_t n = arg->bm->n;
    int64_t ld = n > 0 ? n : 1;
    char jobz = arg->eigvals_only ? 'N' : 'V';
    int64_t liwork = 1;
    int lwork = 1, iw_q = 0, info = 0, st = OTI_OK;
    double wq = 0.0, *af = NULL, *bf = NULL, *wf = NULL, *work = NULL;
    int *iwork = NULL;
    int64_t i, j;

    (void)worker;

    if (n == 0){
        return OTI_OK;
    }

    st = ndl2_alloc_work(arg->ctx, 2 * ld * n + n, &af, 0, NULL);
    if (st != OTI_OK){
        return st;
    }
    bf = af + ld * n;
    wf = bf + ld * n;

    oti_dsyevd(jobz, 'L', (int)n, af, (int)ld, wf, &wq, -1, &iw_q, -1, &info);
    st = ndl2_lapack_status(info, 1);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    liwork = iw_q > 1 ? (int64_t)iw_q : 1;
    if (st == OTI_OK){
        st = ndl2_alloc_work(arg->ctx, (int64_t)lwork, &work, liwork, &iwork);
    }

    if (st == OTI_OK){
        ndl2_pack_f(arg->a, bi, arg->bm, af);
        ndl2_pack_f(arg->b, bi, arg->bm, bf);

        /* Symmetrize af and bf using selected triangle. */
        for (j = 0; j < n; j++){
            for (i = j + 1; i < n; i++){
                if (arg->lower){
                    af[i * ld + j] = af[j * ld + i];
                    bf[i * ld + j] = bf[j * ld + i];
                } else {
                    af[j * ld + i] = af[i * ld + j];
                    bf[j * ld + i] = bf[i * ld + j];
                }
            }
        }

        /* B = L L^T */
        oti_dpotrf('L', (int)n, bf, (int)ld, &info);
        if (info > 0){
            st = OTI_ERR_NOTPD;
        } else if (info < 0){
            st = OTI_ERR_ARGUMENT;
        }
    }
    if (st == OTI_OK){
        /* C = L^{-1} A L^{-T} */
        oti_dtrsm('L', 'L', 'N', 'N', (int)n, (int)n, 1.0, bf, (int)ld, af, (int)ld);
        oti_dtrsm('R', 'L', 'T', 'N', (int)n, (int)n, 1.0, bf, (int)ld, af, (int)ld);

        for (j = 0; j < n; j++){
            for (i = j + 1; i < n; i++){
                double avg = 0.5 * (af[j * ld + i] + af[i * ld + j]);
                af[j * ld + i] = avg;
                af[i * ld + j] = avg;
            }
        }

        oti_dsyevd(jobz, 'L', (int)n, af, (int)ld, wf, work, lwork, iwork, (int)liwork, &info);
        st = ndl2_lapack_status(info, 1);
    }
    if (st == OTI_OK){
        memcpy((double*)arg->w->data + bi * n, wf, (size_t)n * sizeof(double));
        if (!arg->eigvals_only && arg->v != NULL){
            /* V = L^{-T} Y */
            oti_dtrsm('L', 'L', 'T', 'N', (int)n, (int)n, 1.0, bf, (int)ld, af, (int)ld);
            ndl2_unpack_f(af, ld, n, n, bi, arg->v);
        }
    }

    ndb_aligned_free(work);
    free(iwork);
    ndb_aligned_free(af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_geigh(oti_ctx* ctx, const ndarr_t* a, const ndarr_t* b, int32_t lower, int32_t eigvals_only,
             ndarr_t* w, ndarr_t* v){

    ndl2_batch_t bm, bmb;
    ndl2_geigh_arg_t arg;
    int st = oti_ctx_check(ctx);

    if (w != NULL){ nd_init_empty(w); }
    if (v != NULL){ nd_init_empty(v); }
    if (st == OTI_OK && (lower != 0 && lower != 1)){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK && (w == NULL || (!eigvals_only && v == NULL))){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK){ st = ndbl_check_in(a); }
    if (st == OTI_OK){ st = ndbl_check_in(b); }
    if (st == OTI_OK){ st = ndl2_batch_of(a, 1, &bm); }
    if (st == OTI_OK){ st = ndl2_batch_of(b, 1, &bmb); }
    if (st == OTI_OK && !ndbl_same_shape(b, a->ndim, a->shape)){
        st = OTI_ERR_SHAPE;
    }
    if (st == OTI_OK){
        st = ndl2_alloc_batch_out(ctx, &bm, 1, bm.n, 0, w);
        if (st == OTI_OK && !eigvals_only){
            st = ndl2_alloc_batch_out(ctx, &bm, 2, bm.n, bm.n, v);
        }
    }
    if (st == OTI_OK && bm.nbatch > 0){
        arg.ctx          = ctx;
        arg.a            = a;
        arg.b            = b;
        arg.bm           = &bm;
        arg.lower        = lower;
        arg.eigvals_only = eigvals_only;
        arg.w            = w;
        arg.v            = v;
        st = oti_parallel_for_blas(ctx, bm.nbatch, ndl2_geigh_chunk, &arg);
    }
    if (st != OTI_OK){
        if (w != NULL){ nd_release(w); }
        if (v != NULL){ nd_release(v); }
        oti_ctx_set_error(ctx, st, "nd_geigh", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                                          nd_svd
// *******************************************************************************************************
typedef struct {
    oti_ctx*            ctx;
    const ndarr_t*      a;
    const ndl2_batch_t* bm;
    int32_t             full_matrices;
    int32_t             compute_uv;
    ndarr_t*            u;
    ndarr_t*            s;
    ndarr_t*            vt;
} ndl2_svd_arg_t;

static int ndl2_svd_chunk(void* varg, int64_t bi, int32_t worker){

    ndl2_svd_arg_t* arg = (ndl2_svd_arg_t*)varg;
    int64_t m = arg->bm->m, n = arg->bm->n;
    int64_t k = m < n ? m : n;
    int64_t ucols = arg->full_matrices ? m : k;
    int64_t vtrows = arg->full_matrices ? n : k;
    int64_t lda = m > 0 ? m : 1;
    int64_t ldu = m > 0 ? m : 1;
    int64_t ldvt = vtrows > 0 ? vtrows : 1;
    char jobz = !arg->compute_uv ? 'N' : (arg->full_matrices ? 'A' : 'S');
    int64_t liwork = 8 * (k > 1 ? k : 1);
    double wq = 0.0, *af = NULL, *sf = NULL, *uf = NULL, *vtf = NULL, *work = NULL;
    int *iwork = NULL;
    int lwork = 1, info = 0, st = OTI_OK;

    (void)worker;

    if (m == 0 || n == 0){
        if (arg->compute_uv && arg->full_matrices){
            if (m > 0 && arg->u != NULL){
                double* pu = (double*)arg->u->data + bi * m * m;
                int64_t i;
                memset(pu, 0, (size_t)(m * m) * sizeof(double));
                for (i = 0; i < m; i++){ pu[i * m + i] = 1.0; }
            }
            if (n > 0 && arg->vt != NULL){
                double* pvt = (double*)arg->vt->data + bi * n * n;
                int64_t i;
                memset(pvt, 0, (size_t)(n * n) * sizeof(double));
                for (i = 0; i < n; i++){ pvt[i * n + i] = 1.0; }
            }
        }
        return OTI_OK;
    }

    st = ndl2_alloc_work(arg->ctx,
                         lda * n + k + (arg->compute_uv ? (ldu * ucols + ldvt * n) : 0),
                         &af, liwork, &iwork);
    if (st != OTI_OK){
        return st;
    }
    sf = af + lda * n;
    if (arg->compute_uv){
        uf  = sf + k;
        vtf = uf + ldu * ucols;
    }

    oti_dgesdd(jobz, (int)m, (int)n, af, (int)lda, sf,
               arg->compute_uv ? uf : af, (int)(arg->compute_uv ? ldu : 1),
               arg->compute_uv ? vtf : af, (int)(arg->compute_uv ? ldvt : 1),
               &wq, -1, iwork, &info);
    st = ndl2_lapack_status(info, 1);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    if (st == OTI_OK){
        st = ndl2_alloc_work(arg->ctx, (int64_t)lwork, &work, 0, NULL);
    }

    if (st == OTI_OK){
        ndl2_pack_f(arg->a, bi, arg->bm, af);
        oti_dgesdd(jobz, (int)m, (int)n, af, (int)lda, sf,
                   arg->compute_uv ? uf : af, (int)(arg->compute_uv ? ldu : 1),
                   arg->compute_uv ? vtf : af, (int)(arg->compute_uv ? ldvt : 1),
                   work, lwork, iwork, &info);
        st = ndl2_lapack_status(info, 1);
    }
    if (st == OTI_OK){
        memcpy((double*)arg->s->data + bi * k, sf, (size_t)k * sizeof(double));
        if (arg->compute_uv){
            ndl2_unpack_f(uf, ldu, m, ucols, bi, arg->u);
            ndl2_unpack_f(vtf, ldvt, vtrows, n, bi, arg->vt);
        }
    }

    ndb_aligned_free(work);
    free(iwork);
    ndb_aligned_free(af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_svd(oti_ctx* ctx, const ndarr_t* a, int32_t full_matrices, int32_t compute_uv, ndarr_t* u,
           ndarr_t* s, ndarr_t* vt){

    ndl2_batch_t bm;
    ndl2_svd_arg_t arg;
    int64_t k, ucols, vtrows;
    int st = oti_ctx_check(ctx);

    if (u != NULL){ nd_init_empty(u); }
    if (s != NULL){ nd_init_empty(s); }
    if (vt != NULL){ nd_init_empty(vt); }

    if (st == OTI_OK && (s == NULL || (compute_uv && (u == NULL || vt == NULL)))){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK){ st = ndbl_check_in(a); }
    if (st == OTI_OK){ st = ndl2_batch_of(a, 0, &bm); }
    if (st == OTI_OK){
        k = bm.m < bm.n ? bm.m : bm.n;
        ucols = full_matrices ? bm.m : k;
        vtrows = full_matrices ? bm.n : k;
        st = ndl2_alloc_batch_out(ctx, &bm, 1, k, 0, s);
        if (st == OTI_OK && compute_uv){
            st = ndl2_alloc_batch_out(ctx, &bm, 2, bm.m, ucols, u);
        }
        if (st == OTI_OK && compute_uv){
            st = ndl2_alloc_batch_out(ctx, &bm, 2, vtrows, bm.n, vt);
        }
    }
    if (st == OTI_OK && bm.nbatch > 0){
        arg.ctx           = ctx;
        arg.a             = a;
        arg.bm            = &bm;
        arg.full_matrices = full_matrices;
        arg.compute_uv    = compute_uv;
        arg.u             = u;
        arg.s             = s;
        arg.vt            = vt;
        st = oti_parallel_for_blas(ctx, bm.nbatch, ndl2_svd_chunk, &arg);
    }
    if (st != OTI_OK){
        if (u != NULL){ nd_release(u); }
        if (s != NULL){ nd_release(s); }
        if (vt != NULL){ nd_release(vt); }
        oti_ctx_set_error(ctx, st, "nd_svd", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
//                                          nd_eig
// *******************************************************************************************************
typedef struct {
    oti_ctx*            ctx;
    const ndarr_t*      a;
    const ndl2_batch_t* bm;
    int32_t             compute_vr;
    ndarr_t*            wr;
    ndarr_t*            wi;
    ndarr_t*            vr;
} ndl2_eig_arg_t;

static int ndl2_eig_chunk(void* varg, int64_t bi, int32_t worker){

    ndl2_eig_arg_t* arg = (ndl2_eig_arg_t*)varg;
    int64_t n = arg->bm->n;
    int64_t ld = n > 0 ? n : 1;
    char jobvr = arg->compute_vr ? 'V' : 'N';
    double wq = 0.0, dummy = 0.0;
    double *af = NULL, *wrf = NULL, *wif = NULL, *vrf = NULL, *work = NULL;
    int lwork = 1, info = 0, st = OTI_OK;

    (void)worker;

    if (n == 0){
        return OTI_OK;
    }

    st = ndl2_alloc_work(arg->ctx, ld * n + 2 * n + (arg->compute_vr ? ld * n : 0),
                         &af, 0, NULL);
    if (st != OTI_OK){
        return st;
    }
    wrf = af + ld * n;
    wif = wrf + n;
    vrf = arg->compute_vr ? (wif + n) : &dummy;

    oti_dgeev('N', jobvr, (int)n, af, (int)ld, wrf, wif, &dummy, 1,
              vrf, (int)(arg->compute_vr ? ld : 1), &wq, -1, &info);
    st = ndl2_lapack_status(info, 1);
    if (st == OTI_OK && oti_lapack_lwork(wq, 1, &lwork) != OTI_OK){
        st = OTI_ERR_SIZE;
    }
    if (st == OTI_OK){
        st = ndl2_alloc_work(arg->ctx, (int64_t)lwork, &work, 0, NULL);
    }

    if (st == OTI_OK){
        ndl2_pack_f(arg->a, bi, arg->bm, af);
        oti_dgeev('N', jobvr, (int)n, af, (int)ld, wrf, wif, &dummy, 1,
                  vrf, (int)(arg->compute_vr ? ld : 1), work, lwork, &info);
        st = ndl2_lapack_status(info, 1);
    }
    if (st == OTI_OK){
        memcpy((double*)arg->wr->data + bi * n, wrf, (size_t)n * sizeof(double));
        memcpy((double*)arg->wi->data + bi * n, wif, (size_t)n * sizeof(double));
        if (arg->compute_vr && arg->vr != NULL){
            ndl2_unpack_f(vrf, ld, n, n, bi, arg->vr);
        }
    }

    ndb_aligned_free(work);
    ndb_aligned_free(af);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int nd_eig(oti_ctx* ctx, const ndarr_t* a, int32_t compute_vr, ndarr_t* wr, ndarr_t* wi,
           ndarr_t* vr){

    ndl2_batch_t bm;
    ndl2_eig_arg_t arg;
    int st = oti_ctx_check(ctx);

    if (wr != NULL){ nd_init_empty(wr); }
    if (wi != NULL){ nd_init_empty(wi); }
    if (vr != NULL){ nd_init_empty(vr); }

    if (st == OTI_OK && (wr == NULL || wi == NULL || (compute_vr && vr == NULL))){
        st = OTI_ERR_ARGUMENT;
    }
    if (st == OTI_OK){ st = ndbl_check_in(a); }
    if (st == OTI_OK){ st = ndl2_batch_of(a, 1, &bm); }
    if (st == OTI_OK){
        st = ndl2_alloc_batch_out(ctx, &bm, 1, bm.n, 0, wr);
        if (st == OTI_OK){
            st = ndl2_alloc_batch_out(ctx, &bm, 1, bm.n, 0, wi);
        }
        if (st == OTI_OK && compute_vr){
            st = ndl2_alloc_batch_out(ctx, &bm, 2, bm.n, bm.n, vr);
        }
    }
    if (st == OTI_OK && bm.nbatch > 0){
        arg.ctx        = ctx;
        arg.a          = a;
        arg.bm         = &bm;
        arg.compute_vr = compute_vr;
        arg.wr         = wr;
        arg.wi         = wi;
        arg.vr         = vr;
        st = oti_parallel_for_blas(ctx, bm.nbatch, ndl2_eig_chunk, &arg);
    }
    if (st != OTI_OK){
        if (wr != NULL){ nd_release(wr); }
        if (wi != NULL){ nd_release(wi); }
        if (vr != NULL){ nd_release(vr); }
        oti_ctx_set_error(ctx, st, "nd_eig", NULL);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------
