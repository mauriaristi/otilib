// Diagonal semi-sparse SoA arrays: memory, element and block access, truncation, compaction,
// closed-form full <-> diagonal conversions, and n-D views/indexing (PLAN-diagonal.md Phase 2).
// Unity-included from src/c/diagonal.c; static prefix: dgob_.
//
// ORDER-MAJOR layout:
//   - nblocks = 1 + k * trc (checked via oarrdss_nblocks_checked).
//   - Block 0 is the real part.
//   - Order p in 1..trc, local basis u in 0..k-1 sits at block 1 + (p - 1) * k + u.
// Dual-kind ready: supports OTI_META_DIAG_BASES (sorted labels) and OTI_META_DIAG_DENSE (NULL labels).
// Zero precomputed multiplication tables; zero exit() calls; zero #pragma omp critical.

#define DGOB_MAX_SDIM    (OTI_ND_MAXDIM - 1)
#define DGOB_MAX_KEY     64
#define DGOB_LAYOUT_NONE 0
#define DGOB_LAYOUT_F    1
#define DGOB_LAYOUT_C    2

typedef struct {
    int32_t  sdim;
    int32_t  layout;
    uint64_t ext[DGOB_MAX_SDIM];
} dgob_shape_t;

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SHAPE & LAYOUT HELPERS     --------------------------------------
// -------------------------------------------------------------------------------------------------------

static inline dgob_shape_t dgob_shape2(uint64_t nrows, uint64_t ncols, int32_t layout){
    dgob_shape_t s;
    s.sdim   = 2;
    s.layout = layout;
    s.ext[0] = nrows;
    s.ext[1] = ncols;
    return s;
}

static inline dgob_shape_t dgob_shape_of(const oarrdss_t* a){
    dgob_shape_t s;
    int32_t d;
    s.sdim   = (a->blocks.ndim >= 1) ? (a->blocks.ndim - 1) : 0;
    s.layout = (a->blocks.flags & ND_F_CONTIG) ? ND_LAYOUT_F
             : ((a->blocks.flags & ND_C_CONTIG) ? ND_LAYOUT_C : ND_LAYOUT_F);
    if (s.sdim > DGOB_MAX_SDIM){
        s.sdim = DGOB_MAX_SDIM;
    }
    for (d = 0; d < s.sdim; d++){
        s.ext[d] = (uint64_t)a->blocks.shape[1 + d];
    }
    return s;
}

static inline dgob_shape_t dgob_shape_f(const oarrdss_t* a){
    dgob_shape_t s = dgob_shape_of(a);
    s.layout = ND_LAYOUT_F;
    return s;
}

static inline int dgob_shape_is(const oarrdss_t* a, const dgob_shape_t* s){
    int32_t d;
    if (a->blocks.ndim != s->sdim + 1){
        return 0;
    }
    for (d = 0; d < s->sdim; d++){
        if ((uint64_t)a->blocks.shape[1 + d] != s->ext[d]){
            return 0;
        }
    }
    return 1;
}

static inline int dgob_same_shape(const oarrdss_t* a, const oarrdss_t* b){
    int32_t d;
    if (a->blocks.ndim != b->blocks.ndim){
        return 0;
    }
    for (d = 1; d < a->blocks.ndim; d++){
        if (a->blocks.shape[d] != b->blocks.shape[d]){
            return 0;
        }
    }
    return 1;
}

static int dgob_check_order(ord_t trc){
    return (trc > _MAXORDER_OTI) ? OTI_ERR_INDEX : OTI_OK;
}

static int dgob_check_labels(const bases_t* bases, bases_t k){
    bases_t i;
    if (k == 0){
        return OTI_OK;
    }
    if (bases == NULL || bases[0] == 0){
        return OTI_ERR_ARGUMENT;
    }
    for (i = 1; i < k; i++){
        if (bases[i] <= bases[i - 1]){
            return OTI_ERR_ARGUMENT;
        }
    }
    return OTI_OK;
}

static inline int dgob_check_kind(const oarrdss_t* a){
    if (a != NULL && a->meta != NULL && !oti_meta_is_diagonal(a->meta->kind)){
        return OTI_ERR_ARGUMENT;
    }
    return OTI_OK;
}

static inline int dgob_kind_of(const oarrdss_t* a){
    if (a != NULL && a->meta != NULL && oti_meta_is_diagonal(a->meta->kind)){
        return a->meta->kind;
    }
    return OTI_META_DIAG_BASES;
}

static inline int dgob_is_any_view(const oarrdss_t* a){
    return (a->flags & OARR_VIEW)
           || (!(a->blocks.flags & ND_RETAINED)
               && (a->meta != NULL || a->blocks.buf != NULL || a->blocks.data != NULL));
}

static inline int dgob_sole(const oarrdss_t* a){
    return a->blocks.buf != NULL && a->meta != NULL
           && nd_buffer_refs(a->blocks.buf) == 1
           && __atomic_load_n(&a->meta->refs, __ATOMIC_ACQUIRE) == 1;
}

static inline int dgob_res_writeable(const oarrdss_t* res){
    return res != NULL && (res->blocks.flags & ND_WRITEABLE);
}

static inline int dgob_res_direct(const oarrdss_t* res){
    if (res == NULL){
        return 1;
    }
    if ((res->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON){
        return (res->blocks.flags & ND_WRITEABLE) && dgob_sole(res);
    }
    return (res->blocks.flags & ND_WRITEABLE) && !dgob_is_any_view(res)
           && (!oarr_owns(res) || dgob_sole(res));
}

static int dgob_elems_compact(const oarrdss_t* a, int32_t layout){
    int64_t st = 1;
    int32_t e, d, sdim = a->blocks.ndim - 1;

    for (e = 0; e < sdim; e++){
        d = (layout == ND_LAYOUT_C) ? (sdim - e) : (1 + e);
        if (a->blocks.shape[d] == 0){
            return 1;
        }
        if (a->blocks.shape[d] != 1){
            if (a->blocks.strides[d] != st){
                return 0;
            }
            st *= a->blocks.shape[d];
        }
    }
    return 1;
}

static int dgob_block_layout_ok(const oarrdss_t* a, int32_t layout){
    int64_t m = 1;
    int32_t d;

    if (a->blocks.data == NULL){
        return 1;
    }
    if (!dgob_elems_compact(a, layout)){
        return 0;
    }
    if (a->blocks.shape[0] <= 1){
        return 1;
    }
    for (d = 1; d < a->blocks.ndim; d++){
        if (a->blocks.shape[d] == 0){
            return 1;
        }
        m *= a->blocks.shape[d];
    }
    return a->blocks.strides[0] == m;
}

static int dgob_compact_layout(const oarrdss_t* a){
    if (a->blocks.data == NULL || (a->flags & OARR_CANON)){
        return DGOB_LAYOUT_F;
    }
    if (dgob_block_layout_ok(a, ND_LAYOUT_F)){
        return DGOB_LAYOUT_F;
    }
    if (dgob_block_layout_ok(a, ND_LAYOUT_C)){
        return DGOB_LAYOUT_C;
    }
    return DGOB_LAYOUT_NONE;
}

static inline int dgob_canon(const oarrdss_t* a){
    if (a->blocks.data == NULL || (a->flags & OARR_CANON)){
        return 1;
    }
    return dgob_block_layout_ok(a, ND_LAYOUT_F);
}

static int dgob_layout_size(bases_t k, ord_t trc, const dgob_shape_t* s, int check_i64,
                            uint64_t* p_nblocks, uint64_t* p_size, size_t* p_reals){
    uint64_t nblocks = 1, nz = 1;
    int32_t d;
    int empty = 0;

    if (s->sdim < 0 || s->sdim > DGOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }
    if (oarrdss_nblocks_checked(k, trc, &nblocks) != OTI_OK){
        return OTI_ERR_SIZE;
    }
    for (d = 0; d < s->sdim; d++){
        if (check_i64 && s->ext[d] > (uint64_t)INT64_MAX){
            return OTI_ERR_SIZE;
        }
        if (s->ext[d] == 0){
            empty = 1;
        } else if (!empty){
            if (nz > UINT64_MAX / s->ext[d]){
                return OTI_ERR_SIZE;
            }
            nz *= s->ext[d];
        }
    }
    if (!empty){
        if (check_i64 && nz > (uint64_t)INT64_MAX){
            return OTI_ERR_SIZE;
        }
        if (nblocks > (uint64_t)INT64_MAX / nz || nblocks > SIZE_MAX / sizeof(coeff_t) / nz){
            return OTI_ERR_SIZE;
        }
    }
    *p_nblocks = nblocks;
    *p_size    = empty ? 0u : nz;
    *p_reals   = empty ? 0u : (size_t)(nblocks * nz);
    return OTI_OK;
}

static void dgob_set_layout_s(oarrdss_t* a, uint64_t nblocks, const dgob_shape_t* s){
    int32_t d, e;
    int64_t st = 1;

    a->blocks.ndim     = s->sdim + 1;
    a->blocks.shape[0] = (int64_t)nblocks;

    for (d = 0; d < s->sdim; d++){
        a->blocks.shape[1 + d] = (int64_t)s->ext[d];
    }
    for (e = 0; e < s->sdim; e++){
        d = (s->layout == ND_LAYOUT_C) ? (s->sdim - e) : (1 + e);
        a->blocks.strides[d] = st;
        st *= a->blocks.shape[d];
    }
    a->blocks.strides[0] = st;
    nd_update_flags(&a->blocks);

    if (oarr_owns(a) && s->layout == ND_LAYOUT_F){
        a->flags |= OARR_CANON;
    } else {
        a->flags &= ~OARR_CANON;
    }
}

static inline void dgob_keep_shape(const oarrdss_t* res, dgob_shape_t* s){
    if (s->sdim == 2 && oarr_owns(res) && (res->flags & OARR_GAUSS) && res->blocks.ndim == 4
        && s->ext[0] == oarrdss_nrows(res) && s->ext[1] == oarrdss_ncols(res)){
        *s = dgob_shape_of(res);
    }
}

static inline int dgob_meta_exact(const oti_meta_t* m, int32_t kind, const bases_t* bases,
                                  bases_t k, ord_t trc){
    if (m == NULL || m->kind != kind || m->trc_order != (int32_t)trc || m->nbases != (int32_t)k){
        return 0;
    }
    if (kind == OTI_META_DIAG_DENSE || k == 0){
        return 1;
    }
    return bases == m->bases
           || (bases != NULL && m->bases != NULL
               && memcmp(bases, m->bases, (size_t)k * sizeof(bases_t)) == 0);
}

static inline void dgob_take(const oarrdss_t* src, oarrdss_t* res){
    int32_t d;
    res->blocks.data     = src->blocks.data;
    res->blocks.ndim     = src->blocks.ndim;
    res->blocks.dtype    = src->blocks.dtype;
    res->blocks.flags    = src->blocks.flags;
    res->blocks.reserved = src->blocks.reserved;
    res->blocks.buf      = src->blocks.buf;
    for (d = 0; d < src->blocks.ndim; d++){
        res->blocks.shape[d]   = src->blocks.shape[d];
        res->blocks.strides[d] = src->blocks.strides[d];
    }
    res->meta  = src->meta;
    res->cap   = src->cap;
    res->flags = src->flags;
}

static void dgob_move(oarrdss_t* src, oarrdss_t* res){
    if (src == res){
        return;
    }
    oarrdss_free(res);
    dgob_take(src, res);
    oarrdss_init_empty(src);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     OWNERSHIP & RELAYOUT     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgob_new_owned(oarrdss_t* res, size_t need_reals, int32_t kind, bases_t k,
                          const bases_t* bases, bases_t cap_bases, ord_t trc, int zero_init){
    int64_t len = (need_reals > 0) ? (int64_t)need_reals : 1;
    void* zone = NULL;
    oti_meta_t* m;
    ndarr_t b;
    int status;

    status = dgob_check_order(trc);
    if (status != OTI_OK){
        return status;
    }

    nd_init_empty(&b);
    status = nd_alloc_extra(NULL, OTI_F64, 1, &len, NULL, ND_LAYOUT_C, 0,
                            (int64_t)sizeof(oti_meta_t), &zone, &b);
    if (status != OTI_OK){
        return status;
    }

    m = (oti_meta_t*)zone;
    if (kind == OTI_META_DIAG_DENSE){
        status = oti_meta_init(m, OTI_META_DIAG_DENSE, trc, (int32_t)k, NULL, 0);
    } else {
        status = oti_meta_init(m, OTI_META_DIAG_BASES, trc, (int32_t)k, bases, (int32_t)cap_bases);
    }
    if (status != OTI_OK){
        nd_release(&b);
        return status;
    }

    if (zero_init){
        memset(b.data, 0, (size_t)len * sizeof(coeff_t));
    }

    res->blocks.data     = b.data;
    res->blocks.dtype    = OTI_F64;
    res->blocks.buf      = b.buf;
    res->blocks.flags    = ND_WRITEABLE | ND_RETAINED;
    res->blocks.reserved = 0;
    res->meta            = m;
    res->cap             = (kind == OTI_META_DIAG_DENSE) ? k : cap_bases;
    res->flags           = 0;
    return OTI_OK;
}

static int dgob_relayout(oarrdss_t* arr, size_t grow_reals, size_t keep_reals, int32_t kind,
                         bases_t nbases, const bases_t* bases, ord_t trc){
    int status;

    if (grow_reals == 0 && dgob_meta_exact(arr->meta, kind, bases, nbases, trc)){
        return OTI_OK;
    }

    status = oti_meta_layout_begin(arr->meta, arr->blocks.buf);
    if (status != OTI_OK){
        return status;
    }

    if (grow_reals > 0){
        if (grow_reals > SIZE_MAX / sizeof(coeff_t)){
            oti_meta_layout_end(arr->meta, arr->blocks.buf);
            return OTI_ERR_SIZE;
        }
        status = nd_grow_locked(NULL, &arr->blocks, (int64_t)(grow_reals * sizeof(coeff_t)),
                                (int64_t)(keep_reals * sizeof(coeff_t)));
        if (status != OTI_OK){
            oti_meta_layout_end(arr->meta, arr->blocks.buf);
            return status;
        }
    }

    status = oti_meta_relayout(arr->meta, trc, (int32_t)nbases,
                               (kind == OTI_META_DIAG_DENSE) ? NULL : bases);
    oti_meta_layout_end(arr->meta, arr->blocks.buf);
    return status;
}

// Prepares an owning result array with exact layout (kind, k, bases, trc) and shape `s`.
static int dgob_result_shape_kind(oarrdss_t* res, int32_t kind, const bases_t* bases, bases_t k,
                                  const dgob_shape_t* s, ord_t trc, size_t* p_reals){
    uint64_t nblocks = 1, sz = 0;
    size_t need = 0, have = 0;
    dgob_shape_t Sr = *s;
    int st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    if (dgob_is_any_view(res)){
        return OTI_ERR_BUSY;
    }

    dgob_keep_shape(res, &Sr);
    st = dgob_check_order(trc);
    if (st != OTI_OK){
        return st;
    }
    st = dgob_layout_size(k, trc, &Sr, 1, &nblocks, &sz, &need);
    if (st != OTI_OK){
        return st;
    }

    if (oarr_owns(res)){
        if (!dgob_sole(res)){
            return OTI_ERR_BUSY;
        }
        have = nd_buffer_nbytes(res->blocks.buf) / sizeof(coeff_t);
        if (res->meta != NULL && res->meta->kind == kind){
            bases_t cap_need = (k > res->cap) ? k : res->cap;
            size_t grow = (need > have) ? need : 0;
            st = dgob_relayout(res, grow, 0, kind, k, bases, trc);
            if (st == OTI_OK){
                res->cap = (kind == OTI_META_DIAG_DENSE) ? k : cap_need;
                dgob_set_layout_s(res, nblocks, &Sr);
                if (p_reals != NULL){
                    *p_reals = need;
                }
                return OTI_OK;
            }
            if (st == OTI_ERR_BUSY){
                return st;
            }
        }
        oarrdss_free(res);
    }

    st = dgob_new_owned(res, need, kind, k, bases, k, trc, 0);
    if (st != OTI_OK){
        return st;
    }
    dgob_set_layout_s(res, nblocks, &Sr);
    if (p_reals != NULL){
        *p_reals = need;
    }
    return OTI_OK;
}

static int dgob_result_shape_s(oarrdss_t* res, const bases_t* bases, bases_t k,
                               const dgob_shape_t* s, ord_t trc, size_t* p_reals){
    return dgob_result_shape_kind(res, OTI_META_DIAG_BASES, bases, k, s, trc, p_reals);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BINARY BASIS MERGE     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

static bases_t dgob_union_bases(const bases_t* ba, bases_t ka, int dense_a,
                                const bases_t* bb, bases_t kb, int dense_b,
                                bases_t* u_out, int32_t* ia_out, int32_t* ib_out){
    bases_t i = 0, j = 0, nu = 0;

    if (dense_a && dense_b){
        bases_t mx = (ka > kb) ? ka : kb;
        for (i = 0; i < mx; i++){
            if (u_out != NULL){ u_out[i] = (bases_t)(i + 1u); }
            if (ia_out != NULL){ ia_out[i] = (i < ka) ? (int32_t)i : -1; }
            if (ib_out != NULL){ ib_out[i] = (i < kb) ? (int32_t)i : -1; }
        }
        return mx;
    }

    while (i < ka && j < kb){
        bases_t va = dense_a ? (bases_t)(i + 1u) : ba[i];
        bases_t vb = dense_b ? (bases_t)(j + 1u) : bb[j];
        if (va < vb){
            if (u_out != NULL){ u_out[nu] = va; }
            if (ia_out != NULL){ ia_out[nu] = (int32_t)i; }
            if (ib_out != NULL){ ib_out[nu] = -1; }
            i++;
        } else if (vb < va){
            if (u_out != NULL){ u_out[nu] = vb; }
            if (ia_out != NULL){ ia_out[nu] = -1; }
            if (ib_out != NULL){ ib_out[nu] = (int32_t)j; }
            j++;
        } else {
            if (u_out != NULL){ u_out[nu] = va; }
            if (ia_out != NULL){ ia_out[nu] = (int32_t)i; }
            if (ib_out != NULL){ ib_out[nu] = (int32_t)j; }
            i++;
            j++;
        }
        nu++;
    }
    while (i < ka){
        bases_t va = dense_a ? (bases_t)(i + 1u) : ba[i];
        if (u_out != NULL){ u_out[nu] = va; }
        if (ia_out != NULL){ ia_out[nu] = (int32_t)i; }
        if (ib_out != NULL){ ib_out[nu] = -1; }
        i++;
        nu++;
    }
    while (j < kb){
        bases_t vb = dense_b ? (bases_t)(j + 1u) : bb[j];
        if (u_out != NULL){ u_out[nu] = vb; }
        if (ia_out != NULL){ ia_out[nu] = -1; }
        if (ib_out != NULL){ ib_out[nu] = (int32_t)j; }
        j++;
        nu++;
    }
    return nu;
}

static inline int32_t dgob_find_base(const oarrdss_t* a, bases_t b){
    bases_t k = oarrdss_nbases(a);
    const bases_t* ab;
    bases_t lo = 0, hi;

    if (b == 0 || k == 0){
        return -1;
    }
    if (oarrdss_is_dense(a)){
        return (b <= k) ? (int32_t)(b - 1u) : -1;
    }
    ab = oarrdss_bases(a);
    if (ab == NULL){
        return -1;
    }
    hi = k;
    while (lo < hi){
        bases_t mid = lo + (hi - lo) / 2u;
        if (ab[mid] == b){
            return (int32_t)mid;
        }
        if (ab[mid] < b){
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    return -1;
}

static inline int dgob_same_bases(const oarrdss_t* a, const oarrdss_t* b){
    bases_t ka = oarrdss_nbases(a), kb = oarrdss_nbases(b);
    int da = oarrdss_is_dense(a), db = oarrdss_is_dense(b);
    if (ka != kb){
        return 0;
    }
    if (ka == 0){
        return 1;
    }
    if (da && db){
        return 1;
    }
    if (!da && !db){
        const bases_t* ba = oarrdss_bases(a);
        const bases_t* bb = oarrdss_bases(b);
        return ba == bb || (ba != NULL && bb != NULL
                            && memcmp(ba, bb, (size_t)ka * sizeof(bases_t)) == 0);
    }
    return 0;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     PACKING & BROADCASTING     --------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgob_bcast_blocks(const oarrdss_t* a, uint64_t b0, uint64_t nb,
                             const dgob_shape_t* s, ndarr_t* out){
    int32_t sdim_a = oarrdss_ndim(a), d, e;
    int32_t skip = (sdim_a > s->sdim) ? (sdim_a - s->sdim) : 0;

    for (e = 0; e < skip; e++){
        if (a->blocks.shape[1 + e] != 1){
            return OTI_ERR_SIZE;
        }
    }
    nd_init_empty(out);
    out->dtype      = OTI_F64;
    out->ndim       = 1 + s->sdim;
    out->buf        = a->blocks.buf;
    out->data       = (a->blocks.data == NULL) ? NULL
                      : (oarrdss_data(a) + (int64_t)b0 * a->blocks.strides[0]);
    out->shape[0]   = (int64_t)nb;
    out->strides[0] = (nb <= 1) ? 0 : a->blocks.strides[0];
    out->flags      = 0;

    for (d = 0; d < s->sdim; d++){
        int64_t es = (int64_t)s->ext[d];
        e = d - (s->sdim - sdim_a);
        out->shape[1 + d] = es;
        if (e < 0){
            out->strides[1 + d] = 0;
        } else {
            int64_t ea = a->blocks.shape[1 + e];
            if (ea == es){
                out->strides[1 + d] = a->blocks.strides[1 + e];
            } else if (ea == 1){
                out->strides[1 + d] = 0;
            } else {
                return OTI_ERR_SIZE;
            }
        }
    }
    nd_update_flags(out);
    return OTI_OK;
}

static int dgob_bcast_shape(int32_t n, const oarrdss_t* const* x, dgob_shape_t* out){
    const ndarr_t* ops[4];
    int64_t full[OTI_ND_MAXDIM];
    int32_t i, ndim = 0, sdim, nops = 0;
    ndarr_t tmp[4];

    for (i = 0; i < n; i++){
        int32_t d;
        if (x[i] == NULL){
            continue;
        }
        nd_init_empty(&tmp[nops]);
        tmp[nops].ndim = oarrdss_ndim(x[i]);
        for (d = 0; d < tmp[nops].ndim; d++){
            tmp[nops].shape[d] = x[i]->blocks.shape[1 + d];
        }
        ops[nops] = &tmp[nops];
        nops++;
    }
    if (nops == 0){
        out->sdim   = 0;
        out->layout = ND_LAYOUT_F;
        return OTI_OK;
    }
    if (nd_broadcast_shapes(nops, ops, &ndim, full) != OTI_OK || ndim > DGOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }
    sdim        = ndim;
    out->sdim   = sdim;
    out->layout = ND_LAYOUT_F;
    for (i = 0; i < sdim; i++){
        out->ext[i] = (uint64_t)full[i];
    }
    return OTI_OK;
}

static int dgob_pack(const oarrdss_t* a, const dgob_shape_t* s, oarrdss_t* res){
    ndarr_t src;
    int32_t kind = dgob_kind_of(a);
    int st;

    if (dgob_check_kind(a) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    st = dgob_result_shape_kind(res, kind, oarrdss_bases(a), oarrdss_nbases(a), s,
                                oarrdss_trc_order(a), NULL);
    if (st != OTI_OK){
        oarrdss_free(res);
        return st;
    }
    oarrdss_set_act_order(res, (oarrdss_act_order(a) < oarrdss_trc_order(a))
                               ? oarrdss_act_order(a) : oarrdss_trc_order(a));
    if (oarrdss_size(res) == 0){
        return OTI_OK;
    }
    st = dgob_bcast_blocks(a, 0, (uint64_t)res->blocks.shape[0], s, &src);
    if (st == OTI_OK){
        st = nd_assign(NULL, &src, &res->blocks);
    }
    if (st != OTI_OK){
        oarrdss_free(res);
    }
    return st;
}

static void dgob_elem_desc(const oarrdss_t* a, int wr, ndarr_t* out){
    int32_t d, sdim = oarrdss_ndim(a);
    nd_init_empty(out);
    out->data  = a->blocks.data;
    out->dtype = OTI_F64;
    out->ndim  = sdim;
    out->buf   = a->blocks.buf;
    out->flags = wr ? (a->blocks.flags & ND_WRITEABLE) : 0;
    for (d = 0; d < sdim; d++){
        out->shape[d]   = a->blocks.shape[1 + d];
        out->strides[d] = a->blocks.strides[1 + d];
    }
    nd_update_flags(out);
}

static void dgob_block_desc(const oarrdss_t* a, uint64_t blk, int wr, ndarr_t* out){
    dgob_elem_desc(a, wr, out);
    if (a->blocks.data != NULL){
        out->data = oarrdss_data(a) + (int64_t)blk * a->blocks.strides[0];
    }
}

static int dgob_store(oarrdss_t* local, oarrdss_t* res){
    int st;
    if (res == NULL){
        oarrdss_free(local);
        return OTI_OK;
    }
    if (dgob_res_direct(res)){
        dgob_move(local, res);
        return OTI_OK;
    }
    st = dgob_same_shape(local, res) ? oarrdss_assign_to(local, res) : OTI_ERR_SIZE;
    oarrdss_free(local);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     PUBLIC MEMORY & CREATORS     ------------------------------------
// -------------------------------------------------------------------------------------------------------

oarrdss_t oarrdss_init(void){
    oarrdss_t a;
    oarrdss_init_empty(&a);
    return a;
}

int oarrdss_zeros_nd_kind_to(int32_t kind, const bases_t* bases, bases_t k, int32_t ndim,
                             const int64_t* shape, int32_t layout, ord_t trc_order, oarrdss_t* res){
    dgob_shape_t s;
    uint64_t nblocks = 1, sz = 0;
    size_t need = 0;
    int32_t d;
    int st;

    if (res == NULL || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (kind != OTI_META_DIAG_BASES && kind != OTI_META_DIAG_DENSE){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    if (ndim < 0 || ndim > DGOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }
    if (ndim > 0 && shape == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (layout != ND_LAYOUT_F && layout != ND_LAYOUT_C){
        return OTI_ERR_ARGUMENT;
    }
    if (kind == OTI_META_DIAG_BASES){
        st = dgob_check_labels(bases, k);
        if (st != OTI_OK){
            return st;
        }
    } else {
        bases = NULL;
    }
    st = dgob_check_order(trc_order);
    if (st != OTI_OK){
        return st;
    }

    s.sdim   = ndim;
    s.layout = layout;
    for (d = 0; d < ndim; d++){
        if (shape[d] < 0){
            return OTI_ERR_SIZE;
        }
        s.ext[d] = (uint64_t)shape[d];
    }

    st = dgob_layout_size(k, trc_order, &s, 1, &nblocks, &sz, &need);
    if (st != OTI_OK){
        return st;
    }

    if (dgob_is_any_view(res)){
        return OTI_ERR_BUSY;
    }
    if (oarr_owns(res) && !dgob_sole(res)){
        return OTI_ERR_BUSY;
    }

    st = dgob_result_shape_kind(res, kind, bases, k, &s, trc_order, &need);
    if (st != OTI_OK){
        return st;
    }
    if (need > 0){
        memset(oarrdss_data(res), 0, need * sizeof(coeff_t));
    }
    oarrdss_set_act_order(res, 0);
    return OTI_OK;
}

int oarrdss_zeros_nd_to(const bases_t* bases, bases_t k, int32_t ndim, const int64_t* shape,
                        int32_t layout, ord_t trc_order, oarrdss_t* res){
    return oarrdss_zeros_nd_kind_to(OTI_META_DIAG_BASES, bases, k, ndim, shape, layout, trc_order,
                                    res);
}

oarrdss_t oarrdss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                        ord_t trc_order){
    oarrdss_t a;
    int64_t sh[2];
    oarrdss_init_empty(&a);
    if (nrows > (uint64_t)INT64_MAX || ncols > (uint64_t)INT64_MAX){
        oti_ctx_set_error(NULL, OTI_ERR_SIZE, "oarrdss_zeros", "shape exceeds int64");
        return a;
    }
    sh[0] = (int64_t)nrows;
    sh[1] = (int64_t)ncols;
    if (oarrdss_zeros_nd_to(bases, k, 2, sh, ND_LAYOUT_F, trc_order, &a) != OTI_OK){
        oarrdss_free(&a);
    }
    return a;
}

oarrdss_t oarrdss_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order){
    oarrdss_t a = oarrdss_zeros(NULL, 0, nrows, ncols, trc_order);
    if (data != NULL && oarrdss_size(&a) > 0 && oarrdss_data(&a) != NULL){
        memcpy(oarrdss_data(&a), data, (size_t)oarrdss_size(&a) * sizeof(coeff_t));
    }
    return a;
}

int oarrdss_from_real_nd_kind_to(const ndarr_t* data, int32_t kind, ord_t trc_order, int32_t layout,
                                 oarrdss_t* res){
    dgob_shape_t s;
    ndarr_t blk0;
    size_t need = 0;
    int32_t d;
    int st;

    if (data == NULL || res == NULL || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (kind != OTI_META_DIAG_BASES && kind != OTI_META_DIAG_DENSE){
        return OTI_ERR_ARGUMENT;
    }
    if (data->dtype != OTI_F64){
        return OTI_ERR_DTYPE;
    }
    if (data->ndim < 0 || data->ndim > DGOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }
    if (layout != ND_LAYOUT_F && layout != ND_LAYOUT_C){
        return OTI_ERR_ARGUMENT;
    }
    s.sdim   = data->ndim;
    s.layout = layout;
    for (d = 0; d < data->ndim; d++){
        if (data->shape[d] < 0){
            return OTI_ERR_SIZE;
        }
        s.ext[d] = (uint64_t)data->shape[d];
    }

    st = dgob_result_shape_kind(res, kind, NULL, 0, &s, trc_order, &need);
    if (st != OTI_OK){
        return st;
    }
    if (need > 0){
        dgob_block_desc(res, 0, 1, &blk0);
        st = nd_assign(NULL, data, &blk0);
        if (st != OTI_OK){
            return st;
        }
    }
    oarrdss_set_act_order(res, 0);
    return OTI_OK;
}

int oarrdss_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrdss_t* res){
    return oarrdss_from_real_nd_kind_to(data, OTI_META_DIAG_BASES, trc_order, layout, res);
}

oarrdss_t oarrdss_eye(uint64_t n, ord_t trc_order){
    oarrdss_t a = oarrdss_zeros(NULL, 0, n, n, trc_order);
    coeff_t* d = oarrdss_data(&a);
    uint64_t i;
    if (d != NULL && oarrdss_size(&a) > 0){
        for (i = 0; i < n; i++){
            d[i + i * n] = 1.0;
        }
    }
    return a;
}

int oarrdss_from_dssoti_to(const dssotinum_t* num, oarrdss_t* res){
    dgob_shape_t s;
    bases_t k;
    ord_t trc, top, p;
    coeff_t* d;
    int32_t kind;
    int st;

    if (num == NULL || res == NULL || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    s.sdim   = 0;
    s.layout = ND_LAYOUT_F;
    k    = num->nbases;
    trc  = num->trc_order;
    kind = (k > 0 && num->p_bases == NULL) ? OTI_META_DIAG_DENSE : OTI_META_DIAG_BASES;

    st = dgob_result_shape_kind(res, kind, num->p_bases, k, &s, trc, NULL);
    if (st != OTI_OK){
        return st;
    }
    d = oarrdss_data(res);
    d[0] = num->re;
    top = (num->act_order < trc) ? num->act_order : trc;
    if (k > 0 && trc > 0){
        if (top > 0 && num->p_im != NULL){
            memcpy(d + 1, num->p_im, (size_t)k * (size_t)top * sizeof(coeff_t));
        }
        if (top < trc){
            size_t off = 1u + (size_t)k * (size_t)top;
            size_t rem = (size_t)k * (size_t)(trc - top);
            memset(d + off, 0, rem * sizeof(coeff_t));
        }
    }
    (void)p;
    oarrdss_set_act_order(res, top);
    return OTI_OK;
}

void oarrdss_free(oarrdss_t* arr){
    if (arr == NULL){
        return;
    }
    if (arr->blocks.flags & ND_RETAINED){
        oti_meta_release(&arr->meta);
        nd_release(&arr->blocks);
    }
    oarrdss_init_empty(arr);
}

static int dgob_reserve_s(oarrdss_t* arr, int32_t init_kind, bases_t cap, const dgob_shape_t* s,
                          ord_t trc_order){
    bases_t kold, new_cap;
    ord_t old_trc, new_trc;
    uint64_t old_size, new_size = 0, nblocks = 0;
    size_t have_reals, need_reals = 0, grow_reals, keep_reals;
    int32_t kind;
    int same_shape, same_size, need_grow, st;

    if (arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (init_kind != OTI_META_DIAG_BASES && init_kind != OTI_META_DIAG_DENSE){
        return OTI_ERR_ARGUMENT;
    }
    st = dgob_check_order(trc_order);
    if (st != OTI_OK){
        return st;
    }
    if (!oarr_owns(arr)){
        if (dgob_is_any_view(arr)){
            dgob_shape_t cur = dgob_shape_of(arr);
            int ok = (cur.sdim == s->sdim && trc_order <= oarrdss_trc_order(arr)
                      && cap <= oarrdss_nbases(arr));
            if (ok){
                int32_t d;
                for (d = 0; d < cur.sdim; d++){
                    if (cur.ext[d] != s->ext[d]){
                        ok = 0;
                        break;
                    }
                }
            }
            return ok ? OTI_OK : OTI_ERR_BUSY;
        }
        st = dgob_layout_size(cap, trc_order, s, 1, &nblocks, &new_size, &need_reals);
        if (st != OTI_OK){
            return st;
        }
        st = dgob_new_owned(arr, need_reals, init_kind, 0, NULL,
                            (init_kind == OTI_META_DIAG_DENSE) ? 0 : cap, trc_order, 1);
        if (st != OTI_OK){
            return st;
        }
        arr->cap = cap;
        {
            dgob_shape_t Sr = *s;
            Sr.layout = ND_LAYOUT_F;
            dgob_set_layout_s(arr, (init_kind == OTI_META_DIAG_DENSE) ? 1u : nblocks, &Sr);
        }
        return OTI_OK;
    }

    kind    = dgob_kind_of(arr);
    kold    = oarrdss_nbases(arr);
    old_trc = oarrdss_trc_order(arr);
    old_size = oarrdss_size(arr);
    new_cap = (cap > arr->cap) ? cap : arr->cap;
    new_trc = (trc_order > old_trc) ? trc_order : old_trc;
    same_shape = dgob_shape_is(arr, s);
    new_size = 1;
    {
        int32_t d;
        for (d = 0; d < s->sdim; d++){
            if (s->ext[d] == 0){
                new_size = 0;
                break;
            }
            new_size *= s->ext[d];
        }
    }
    same_size = (new_size == old_size);
    need_grow = (new_cap > arr->cap) || (new_trc > old_trc);

    if (!(arr->blocks.flags & ND_WRITEABLE) && (!same_shape || need_grow)){
        return OTI_ERR_READONLY;
    }
    if (!same_shape && !dgob_sole(arr)){
        return OTI_ERR_BUSY;
    }

    if (need_grow){
        dgob_shape_t Sr = *s;
        if (same_shape && dgob_block_layout_ok(arr, ND_LAYOUT_C)
            && !dgob_block_layout_ok(arr, ND_LAYOUT_F)){
            Sr.layout = ND_LAYOUT_C;
        }
        st = dgob_layout_size(new_cap, new_trc, &Sr, 1, &nblocks, &new_size, &need_reals);
        if (st != OTI_OK){
            return st;
        }
        have_reals = nd_buffer_nbytes(arr->blocks.buf) / sizeof(coeff_t);
        grow_reals = (need_reals > have_reals) ? need_reals : 0;
        keep_reals = same_size
            ? (size_t)(1u + (uint64_t)kold * (uint64_t)old_trc) * (size_t)old_size : 0u;
        st = dgob_relayout(arr, grow_reals, keep_reals, kind, kold,
                           (kind == OTI_META_DIAG_DENSE) ? NULL : arr->meta->bases, new_trc);
        if (st != OTI_OK){
            return st;
        }
        // Order-major layout: growing trc strictly appends zero blocks at the end (no shuffle).
        if (same_size && new_trc > old_trc && old_size > 0){
            uint64_t nused_old = (1u + (uint64_t)kold * (uint64_t)old_trc) * old_size;
            uint64_t nused_new = (1u + (uint64_t)kold * (uint64_t)new_trc) * old_size;
            if (nused_new > nused_old){
                memset(oarrdss_data(arr) + nused_old, 0,
                       (size_t)(nused_new - nused_old) * sizeof(coeff_t));
            }
        }
        arr->cap = new_cap;
        dgob_set_layout_s(arr, 1u + (uint64_t)kold * (uint64_t)new_trc, &Sr);
    } else if (!same_shape){
        dgob_shape_t Sr = *s;
        dgob_set_layout_s(arr, 1u + (uint64_t)kold * (uint64_t)old_trc, &Sr);
    }
    return OTI_OK;
}

int oarrdss_reserve_kind(oarrdss_t* arr, int32_t kind, bases_t cap, uint64_t nrows,
                         uint64_t ncols, ord_t trc_order){
    dgob_shape_t s;
    if (arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(arr) != 2 && oarrdss_nrows(arr) == nrows && oarrdss_ncols(arr) == ncols){
        s = dgob_shape_of(arr);
    } else {
        s = dgob_shape2(nrows, ncols, ND_LAYOUT_F);
    }
    return dgob_reserve_s(arr, kind, cap, &s, trc_order);
}

int oarrdss_reserve(oarrdss_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order){
    return oarrdss_reserve_kind(arr, OTI_META_DIAG_BASES, cap, nrows, ncols, trc_order);
}

int oarrdss_copy_to(const oarrdss_t* arr, oarrdss_t* res){
    dgob_shape_t s;
    int32_t layout, kind;
    size_t nreals = 0;
    int st;

    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    if (arr == res){
        return OTI_OK;
    }
    if (!dgob_res_direct(res)){
        return dgob_same_shape(arr, res) ? oarrdss_assign_to(arr, res) : OTI_ERR_SIZE;
    }

    kind   = dgob_kind_of(arr);
    s      = dgob_shape_of(arr);
    layout = dgob_compact_layout(arr);

    if (oarrdss_data(res) != NULL && oarrdss_data(arr) != NULL
        && nd_may_share_memory(&res->blocks, &arr->blocks) != ND_SHARE_NONE){
        oarrdss_t snap;
        oarrdss_init_empty(&snap);
        st = dgob_pack(arr, &s, &snap);
        if (st == OTI_OK){
            dgob_move(&snap, res);
        }
        return st;
    }

    if (layout == DGOB_LAYOUT_NONE){
        s.layout = ND_LAYOUT_F;
        return dgob_pack(arr, &s, res);
    }

    s.layout = (layout == DGOB_LAYOUT_C) ? ND_LAYOUT_C : ND_LAYOUT_F;
    st = dgob_result_shape_kind(res, kind, oarrdss_bases(arr), oarrdss_nbases(arr), &s,
                                oarrdss_trc_order(arr), &nreals);
    if (st != OTI_OK){
        return st;
    }
    if (nreals > 0 && oarrdss_data(arr) != NULL){
        memcpy(oarrdss_data(res), oarrdss_data(arr), nreals * sizeof(coeff_t));
    } else if (nreals > 0){
        memset(oarrdss_data(res), 0, nreals * sizeof(coeff_t));
    }
    oarrdss_set_act_order(res, oarrdss_act_order(arr));
    return OTI_OK;
}

oarrdss_t oarrdss_copy(const oarrdss_t* arr){
    oarrdss_t res;
    oarrdss_init_empty(&res);
    if (arr != NULL && oarrdss_copy_to(arr, &res) != OTI_OK){
        oarrdss_free(&res);
    }
    return res;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     GROW LAYOUT & ADD BASES     -------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_grow_layout(oarrdss_t* arr, const bases_t* bases, bases_t k, ord_t trc_order){
    bases_t u_stk[128], *p_u = u_stk;
    int32_t ia_stk[128], *p_ia = ia_stk;
    int32_t pos_stk[128], *p_pos = pos_stk;
    bases_t kold, nu, u;
    ord_t t0, new_trc, p, top;
    uint64_t m, nblocks_new, nused_old;
    size_t nb, need_reals = 0, have_reals = 0;
    dgob_shape_t s;
    int32_t kind;
    int st;

    if (arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    kind = dgob_kind_of(arr);
    if (!(kind == OTI_META_DIAG_DENSE && bases == NULL)){
        st = dgob_check_labels(bases, k);
        if (st != OTI_OK){
            return st;
        }
    }
    st = dgob_check_order(trc_order);
    if (st != OTI_OK){
        return st;
    }
    if (!(arr->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    kold = oarrdss_nbases(arr);
    t0   = oarrdss_trc_order(arr);
    new_trc = (trc_order > t0) ? trc_order : t0;

    if (!oarr_owns(arr)){
        if (dgob_is_any_view(arr)){
            if (trc_order > t0){
                return OTI_ERR_BUSY;
            }
            if (kind == OTI_META_DIAG_DENSE && bases == NULL){
                return (k > kold) ? OTI_ERR_BUSY : OTI_OK;
            }
            if (k > 0 && !oti_meta_fits(arr->meta, trc_order, (int32_t)k, bases)){
                return OTI_ERR_BUSY;
            }
            return OTI_OK;
        }
        s = dgob_shape_of(arr);
        st = dgob_layout_size(k, new_trc, &s, 1, &nblocks_new, &m, &need_reals);
        if (st != OTI_OK){
            return st;
        }
        st = dgob_new_owned(arr, need_reals, kind, k,
                            (kind == OTI_META_DIAG_DENSE) ? NULL : bases, k, new_trc, 1);
        if (st != OTI_OK){
            return st;
        }
        dgob_set_layout_s(arr, nblocks_new, &s);
        return OTI_OK;
    }

    if (kind == OTI_META_DIAG_DENSE){
        bases_t mx = kold;
        bases_t i;
        if (bases == NULL){
            if (k > mx){
                mx = k;
            }
        } else {
            for (i = 0; i < k; i++){
                if (bases[i] > mx){
                    mx = bases[i];
                }
            }
        }
        nu = mx;
        if (nu == kold && new_trc == t0){
            return OTI_OK;
        }
    } else {
        nb = (size_t)kold + (size_t)k;
        if (nb > 128){
            p_u   = (bases_t*)malloc(nb * sizeof(bases_t));
            p_ia  = (int32_t*)malloc(nb * sizeof(int32_t));
            p_pos = (int32_t*)malloc((kold > 0 ? (size_t)kold : 1u) * sizeof(int32_t));
            if (p_u == NULL || p_ia == NULL || p_pos == NULL){
                free(p_u);
                free(p_ia);
                free(p_pos);
                return OTI_ERR_MEMORY;
            }
        }
        nu = dgob_union_bases(oarrdss_bases(arr), kold, 0, bases, k, 0, p_u, p_ia, NULL);
        for (u = 0; u < nu; u++){
            if (p_ia[u] >= 0){
                p_pos[p_ia[u]] = (int32_t)u;
            }
        }
        if (nu == kold && new_trc == t0){
            if (p_u != u_stk){ free(p_u); free(p_ia); free(p_pos); }
            return OTI_OK;
        }
    }

    if (!dgob_sole(arr)){
        if (p_u != u_stk){ free(p_u); free(p_ia); free(p_pos); }
        return OTI_ERR_BUSY;
    }

    s = dgob_shape_of(arr);
    st = dgob_layout_size(nu, new_trc, &s, 1, &nblocks_new, &m, &need_reals);
    if (st != OTI_OK){
        if (p_u != u_stk){ free(p_u); free(p_ia); free(p_pos); }
        return st;
    }

    nused_old = (1u + (uint64_t)kold * (uint64_t)t0) * m;
    have_reals = nd_buffer_nbytes(arr->blocks.buf) / sizeof(coeff_t);
    st = dgob_relayout(arr, (need_reals > have_reals) ? need_reals : 0, (size_t)nused_old,
                       kind, nu, (kind == OTI_META_DIAG_DENSE) ? NULL : p_u, new_trc);
    if (st != OTI_OK){
        if (p_u != u_stk){ free(p_u); free(p_ia); free(p_pos); }
        return st;
    }

    // In-place Order-Major remap: move from p = top down to 1, u = kold-1 down to 0 so
    // dst_blk = 1 + (p-1)*nu + pos[u] >= 1 + (p-1)*kold + u never overwrites unread data.
    if (m > 0 && nu > kold){
        coeff_t* d = oarrdss_data(arr);
        top = oarrdss_act_order(arr);
        if (top > t0){ top = t0; }
        if (top > new_trc){ top = new_trc; }

        if (kind == OTI_META_DIAG_DENSE){
            for (p = top; p >= 1; p--){
                uint64_t src_off = oarrdss_order_offset(kold, p);
                uint64_t dst_off = oarrdss_order_offset(nu, p);
                if (kold > 0){
                    memmove(d + dst_off * m, d + src_off * m,
                            (size_t)kold * (size_t)m * sizeof(coeff_t));
                }
                memset(d + (dst_off + kold) * m, 0,
                       (size_t)(nu - kold) * (size_t)m * sizeof(coeff_t));
            }
        } else {
            for (p = top; p >= 1; p--){
                uint64_t src_off = oarrdss_order_offset(kold, p);
                uint64_t dst_off = oarrdss_order_offset(nu, p);
                int64_t write_u = (int64_t)nu - 1;
                int64_t read_u;
                for (read_u = (int64_t)kold - 1; read_u >= 0; read_u--){
                    int64_t target_u = (int64_t)p_pos[read_u];
                    while (write_u > target_u){
                        memset(d + (dst_off + (uint64_t)write_u) * m, 0,
                               (size_t)m * sizeof(coeff_t));
                        write_u--;
                    }
                    if (dst_off + (uint64_t)target_u != src_off + (uint64_t)read_u){
                        memmove(d + (dst_off + (uint64_t)target_u) * m,
                                d + (src_off + (uint64_t)read_u) * m,
                                (size_t)m * sizeof(coeff_t));
                    }
                    write_u--;
                }
                while (write_u >= 0){
                    memset(d + (dst_off + (uint64_t)write_u) * m, 0, (size_t)m * sizeof(coeff_t));
                    write_u--;
                }
            }
        }
        if (top < new_trc){
            uint64_t zoff = oarrdss_order_offset(nu, (ord_t)(top + 1u));
            memset(d + zoff * m, 0, (size_t)(nblocks_new - zoff) * (size_t)m * sizeof(coeff_t));
        }
        (void)u;
    } else if (m > 0 && new_trc > t0){
        uint64_t nused_new = nblocks_new * m;
        memset(oarrdss_data(arr) + nused_old, 0, (size_t)(nused_new - nused_old) * sizeof(coeff_t));
    }

    arr->cap = nu;
    dgob_set_layout_s(arr, nblocks_new, &s);

    if (p_u != u_stk){
        free(p_u);
        free(p_ia);
        free(p_pos);
    }
    return OTI_OK;
}

int oarrdss_add_bases(const bases_t* bases, bases_t k, oarrdss_t* arr){
    if (arr == NULL){
        return OTI_ERR_ARGUMENT;
    }
    return oarrdss_grow_layout(arr, bases, k, oarrdss_trc_order(arr));
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     ELEMENT & BLOCK ACCESS     --------------------------------------
// -------------------------------------------------------------------------------------------------------

coeff_t* oarrdss_get_block_base(bases_t base, ord_t order, const oarrdss_t* arr){
    int32_t u;
    uint64_t blk;

    if (arr == NULL || oarrdss_data(arr) == NULL || dgob_check_kind(arr) != OTI_OK){
        return NULL;
    }
    if (order == 0){
        return oarrdss_data(arr);
    }
    if (order > oarrdss_trc_order(arr)){
        return NULL;
    }
    u = dgob_find_base(arr, base);
    if (u < 0){
        return NULL;
    }
    blk = oarrdss_block_index(oarrdss_nbases(arr), order, (bases_t)u);
    return oarrdss_data(arr) + (int64_t)blk * oarrdss_bstride(arr);
}

coeff_t* oarrdss_get_block(imdir_t idx, ord_t order, const oarrdss_t* arr){
    bases_t base;
    if (arr == NULL || oarrdss_data(arr) == NULL || dgob_check_kind(arr) != OTI_OK){
        return NULL;
    }
    if (order == 0){
        return (idx == 0) ? oarrdss_data(arr) : NULL;
    }
    if (!dssoti_global_to_pure_base(idx, order, &base)){
        return NULL;
    }
    return oarrdss_get_block_base(base, order, arr);
}

static int dgob_get_elem_offset(const oarrdss_t* arr, int64_t off, dssotinum_t* res){
    bases_t k = oarrdss_nbases(arr);
    bases_t stk[128], *heap = NULL;
    const bases_t* pb = oarrdss_bases(arr);
    ord_t trc = oarrdss_trc_order(arr), act = oarrdss_act_order(arr), p;
    int64_t bs = oarrdss_bstride(arr);
    const coeff_t* d = oarrdss_data(arr) + off;
    int st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (k > 0 && pb == NULL && oarrdss_is_dense(arr)){
        bases_t u, *buf = stk;
        if (k > 128){
            buf = (bases_t*)malloc((size_t)k * sizeof(bases_t));
            if (buf == NULL){
                return OTI_ERR_MEMORY;
            }
            heap = buf;
        }
        for (u = 0; u < k; u++){
            buf[u] = (bases_t)(u + 1u);
        }
        pb = buf;
    }
    st = dssoti_create_empty_to(pb, k, trc, res);
    free(heap);
    if (st != OTI_OK){
        return st;
    }
    res->re = d[0];
    if (act > trc){
        act = trc;
    }
    if (k > 0 && act > 0 && res->p_im != NULL){
        for (p = 1; p <= act; p++){
            uint64_t p0 = oarrdss_order_offset(k, p);
            bases_t u;
            for (u = 0; u < k; u++){
                res->p_im[dssoti_im_index(k, p, u)] = d[(int64_t)(p0 + u) * bs];
            }
        }
    }
    res->act_order = act;
    return OTI_OK;
}

// Offset (in reals from element 0 of a block) of the element at `index` of `a`.
static int dgob_elem_offset(const oarrdss_t* a, int32_t n, const int64_t* index, int64_t* off){
    int64_t o = 0;
    int32_t d;

    if (n != oarrdss_ndim(a)){
        return OTI_ERR_INDEX;
    }
    if (n > 0 && index == NULL){
        return OTI_ERR_ARGUMENT;
    }
    for (d = 0; d < n; d++){
        int64_t ext = a->blocks.shape[1 + d];
        int64_t idx = index[d];
        if (idx < 0){
            idx += ext;
        }
        if (idx < 0 || idx >= ext){
            return OTI_ERR_INDEX;
        }
        o += idx * a->blocks.strides[1 + d];
    }
    *off = o;
    return OTI_OK;
}

// Offset of element (i, j) of an array of rank 0, 1 or 2 (OTI_ERR_INDEX above).
static int dgob_item_offset(const oarrdss_t* a, uint64_t i, uint64_t j, int64_t* off){
    int64_t idx[2];
    int32_t n = oarrdss_ndim(a);

    if (i >= oarrdss_nrows(a) || j >= oarrdss_ncols(a)){
        return OTI_ERR_INDEX;
    }
    idx[0] = (int64_t)i;
    idx[1] = (int64_t)j;
    return dgob_elem_offset(a, (n < 2) ? n : 2, idx, off);
}

int oarrdss_get_elem_to(const oarrdss_t* arr, int32_t n, const int64_t* index, dssotinum_t* res){
    int64_t off = 0;
    int st;

    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    st = dgob_elem_offset(arr, n, index, &off);
    return (st == OTI_OK) ? dgob_get_elem_offset(arr, off, res) : st;
}

int oarrdss_get_item_to(uint64_t i, uint64_t j, const oarrdss_t* arr, dssotinum_t* res){
    int64_t idx[2];
    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (i >= oarrdss_nrows(arr) || j >= oarrdss_ncols(arr)){
        return OTI_ERR_INDEX;
    }
    if (oarrdss_ndim(arr) == 1){
        idx[0] = (int64_t)i;
        return oarrdss_get_elem_to(arr, 1, idx, res);
    }
    if (oarrdss_ndim(arr) == 0){
        return oarrdss_get_elem_to(arr, 0, NULL, res);
    }
    idx[0] = (int64_t)i;
    idx[1] = (int64_t)j;
    return oarrdss_get_elem_to(arr, 2, idx, res);
}

dssotinum_t oarrdss_get_item(uint64_t i, uint64_t j, const oarrdss_t* arr){
    dssotinum_t r = dssoti_init();
    if (oarrdss_get_item_to(i, j, arr, &r) != OTI_OK){
        dssoti_free(&r);
    }
    return r;
}

// Writes `num` into element offset `off` of `dst`, whose layout already holds num's: OTI_ERR_ARGUMENT if
// a base is missing (orders above dst's are dropped). On error the element is unchanged.
static int dgob_put_elem(oarrdss_t* dst, int64_t off, const dssotinum_t* num){
    bases_t kd = oarrdss_nbases(dst), kn = num->nbases, u;
    const bases_t *ab = oarrdss_bases(dst), *nb = num->p_bases;
    int32_t pos_stk[128], *pos = pos_stk;
    ord_t trc = oarrdss_trc_order(dst), top, p;
    uint64_t nblocks = 1u + (uint64_t)kd * (uint64_t)trc, b;
    int64_t bs = oarrdss_bstride(dst);
    coeff_t* d = oarrdss_data(dst) + off;
    int leading = 1;

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    if (top > trc){
        top = trc;
    }
    if (kn == 0 || num->p_im == NULL){
        top = 0;
    }

    // Leading bases keep their positions. NULL labels are 1..k; labels are strictly increasing, so a
    // list is 1..kn when its last one is kn.
    if (top > 0){
        if (kn > kd){
            leading = 0;
        } else if (nb != NULL && ab != NULL){
            leading = (memcmp(nb, ab, (size_t)kn * sizeof(bases_t)) == 0);
        } else {
            leading = ((nb == NULL || nb[kn - 1] == kn) && (ab == NULL || ab[kn - 1] == kn));
        }
    }

    // Everything that can fail comes before the first write.
    if (!leading){
        if (kn > 128){
            pos = (int32_t*)malloc((size_t)kn * sizeof(int32_t));
            if (pos == NULL){
                return OTI_ERR_MEMORY;
            }
        }
        for (u = 0; u < kn; u++){
            pos[u] = dgob_find_base(dst, (nb != NULL) ? nb[u] : (bases_t)(u + 1u));
            if (pos[u] < 0){
                if (pos != pos_stk){ free(pos); }
                return OTI_ERR_ARGUMENT;
            }
        }
    }

    for (b = 1; b < nblocks; b++){
        d[(int64_t)b * bs] = 0.0;
    }
    d[0] = num->re;

    for (p = 1; p <= top; p++){
        const coeff_t* S = num->p_im + dssoti_im_index(kn, p, 0);
        coeff_t* D = d + (int64_t)oarrdss_block_index(kd, p, 0) * bs;
        if (leading){
            for (u = 0; u < kn; u++){
                D[(int64_t)u * bs] = S[u];
            }
        } else {
            for (u = 0; u < kn; u++){
                D[(int64_t)pos[u] * bs] = S[u];
            }
        }
    }

    if (pos != pos_stk){ free(pos); }
    if (top > 0){
        oarrdss_raise_act(dst, top);
    }
    return OTI_OK;
}

// Grows `dst` to num's bases and truncation order (OTI_ERR_BUSY through a view), then writes the element.
static int dgob_grow_put(oarrdss_t* dst, int64_t off, const dssotinum_t* num){
    // Implicit labels 1..k can only grow a dense layout; dgob_put_elem() checks them otherwise.
    bases_t k = (num->p_bases == NULL && !oarrdss_is_dense(dst)) ? 0 : num->nbases;
    int st = oarrdss_grow_layout(dst, num->p_bases, k, num->trc_order);

    // A growth moves the buffer, not the element offsets.
    return (st == OTI_OK) ? dgob_put_elem(dst, off, num) : st;
}

int oarrdss_set_item(const dssotinum_t* num, uint64_t i, uint64_t j, oarrdss_t* arr){
    int64_t off = 0;
    int st;
    if (num == NULL || arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!(arr->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    st = dgob_item_offset(arr, i, j, &off);
    return (st == OTI_OK) ? dgob_grow_put(arr, off, num) : st;
}

int oarrdss_set_item_r(coeff_t val, uint64_t i, uint64_t j, oarrdss_t* arr){
    int64_t off = 0, bs;
    int st;
    uint64_t nb, b;
    coeff_t* d;

    if (arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!(arr->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    st = dgob_item_offset(arr, i, j, &off);
    if (st != OTI_OK){
        return st;
    }
    bs = oarrdss_bstride(arr);
    nb = (uint64_t)arr->blocks.shape[0];
    d  = oarrdss_data(arr) + off;
    d[0] = val;
    for (b = 1; b < nb; b++){
        d[(int64_t)b * bs] = 0.0;
    }
    return OTI_OK;
}

double oarrdss_density(const oarrdss_t* arr){
    uint64_t sz, k, trc, nimag, nz = 0, b;
    oarrdss_t tmp;
    const oarrdss_t* a = arr;
    const coeff_t* d;

    if (arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return 0.0;
    }
    sz  = oarrdss_size(arr);
    k   = oarrdss_nbases(arr);
    trc = oarrdss_trc_order(arr);
    nimag = k * trc * sz;
    if (nimag == 0){
        return 0.0;
    }
    oarrdss_init_empty(&tmp);
    if (!dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_f(arr);
        if (dgob_pack(arr, &s, &tmp) != OTI_OK){
            return 0.0;
        }
        a = &tmp;
    }
    d = oarrdss_data(a);
    for (b = 1; b <= k * trc; b++){
        uint64_t e;
        const coeff_t* blk = d + b * sz;
        for (e = 0; e < sz; e++){
            if (blk[e] != 0.0){
                nz++;
            }
        }
    }
    oarrdss_free(&tmp);
    return (double)nz / (double)nimag;
}

size_t oarrdss_memory_size(const oarrdss_t* arr){
    size_t sz = sizeof(oarrdss_t);
    if (arr == NULL){
        return 0;
    }
    if (arr->blocks.buf != NULL){
        sz += nd_buffer_nbytes(arr->blocks.buf);
    }
    return sz;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     TRUNCATION & COMPACTION     -------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_truncate_base_to(bases_t base, ord_t order, const oarrdss_t* arr, oarrdss_t* res){
    oarrdss_t local;
    int32_t u;
    int st;

    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&local);
    st = oarrdss_copy_to(arr, (dgob_res_direct(res) && arr != res) ? res : &local);
    if (st != OTI_OK){
        oarrdss_free(&local);
        return st;
    }
    {
        oarrdss_t* target = (dgob_res_direct(res) && arr != res) ? res : &local;
        if (order >= 1 && order <= oarrdss_trc_order(target)){
            u = dgob_find_base(target, base);
            if (u >= 0){
                bases_t k = oarrdss_nbases(target);
                uint64_t blk = oarrdss_block_index(k, order, (bases_t)u);
                uint64_t sz = oarrdss_size(target);
                if (sz > 0){
                    memset(oarrdss_data(target) + blk * sz, 0, (size_t)sz * sizeof(coeff_t));
                }
            }
        }
        if (target == &local){
            return dgob_store(&local, res);
        }
    }
    return OTI_OK;
}

int oarrdss_truncate_im_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res){
    bases_t base;
    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (order >= 1 && dssoti_global_to_pure_base(idx, order, &base)){
        return oarrdss_truncate_base_to(base, order, arr, res);
    }
    return oarrdss_copy_to(arr, res);
}

int oarrdss_truncate_order_to(ord_t order, const oarrdss_t* arr, oarrdss_t* res){
    oarrdss_t local;
    oarrdss_t* target;
    ord_t trc, act;
    bases_t k;
    uint64_t sz;
    int st;

    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    oarrdss_init_empty(&local);
    if (dgob_res_direct(res) && arr != res){
        st = oarrdss_copy_to(arr, res);
        target = res;
    } else {
        st = oarrdss_copy_to(arr, &local);
        target = &local;
    }
    if (st != OTI_OK){
        oarrdss_free(&local);
        return st;
    }
    trc = oarrdss_trc_order(target);
    act = oarrdss_act_order(target);
    k   = oarrdss_nbases(target);
    sz  = oarrdss_size(target);
    if (order <= trc && k > 0 && sz > 0){
        uint64_t off = (order == 0) ? 0u : oarrdss_order_offset(k, order);
        uint64_t nb  = (uint64_t)target->blocks.shape[0];
        if (off < nb){
            memset(oarrdss_data(target) + off * sz, 0,
                   (size_t)(nb - off) * (size_t)sz * sizeof(coeff_t));
        }
    }
    if (order == 0){
        oarrdss_set_act_order(target, 0);
    } else if (act >= order){
        oarrdss_set_act_order(target, (ord_t)(order - 1u));
    }
    return (target == &local) ? dgob_store(&local, res) : OTI_OK;
}

int oarrdss_get_order_im_to(ord_t order, const oarrdss_t* arr, oarrdss_t* res){
    oarrdss_t local;
    oarrdss_t* target;
    ord_t trc, act;
    bases_t k;
    uint64_t sz;
    int st;

    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    oarrdss_init_empty(&local);
    if (dgob_res_direct(res) && arr != res){
        st = oarrdss_copy_to(arr, res);
        target = res;
    } else {
        st = oarrdss_copy_to(arr, &local);
        target = &local;
    }
    if (st != OTI_OK){
        oarrdss_free(&local);
        return st;
    }
    trc = oarrdss_trc_order(target);
    act = oarrdss_act_order(target);
    k   = oarrdss_nbases(target);
    sz  = oarrdss_size(target);
    if (sz > 0){
        uint64_t nb = (uint64_t)target->blocks.shape[0];
        if (order > trc || order > act){
            memset(oarrdss_data(target), 0, (size_t)nb * (size_t)sz * sizeof(coeff_t));
            oarrdss_set_act_order(target, 0);
        } else if (order == 0){
            if (nb > 1){
                memset(oarrdss_data(target) + sz, 0,
                       (size_t)(nb - 1u) * (size_t)sz * sizeof(coeff_t));
            }
            oarrdss_set_act_order(target, 0);
        } else if (k > 0){
            uint64_t p0 = oarrdss_order_offset(k, order);
            uint64_t p1 = p0 + k;
            memset(oarrdss_data(target), 0, (size_t)p0 * (size_t)sz * sizeof(coeff_t));
            if (p1 < nb){
                memset(oarrdss_data(target) + p1 * sz, 0,
                       (size_t)(nb - p1) * (size_t)sz * sizeof(coeff_t));
            }
            oarrdss_set_act_order(target, order);
        }
    }
    return (target == &local) ? dgob_store(&local, res) : OTI_OK;
}

int oarrdss_compact_to(const oarrdss_t* arr, oarrdss_t* res){
    oarrdss_t packed, local;
    const oarrdss_t* a = arr;
    dgob_shape_t s;
    bases_t k, u, kn = 0;
    ord_t trc, act, max_act = 0, p;
    uint64_t sz;
    bases_t keep_stk[128], *keep_b = keep_stk;
    int32_t idx_stk[128], *keep_u = idx_stk;
    int st;

    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&packed);
    oarrdss_init_empty(&local);
    s = dgob_shape_f(arr);
    if (!dgob_canon(arr)){
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){
            return st;
        }
        a = &packed;
    }

    k   = oarrdss_nbases(a);
    trc = oarrdss_trc_order(a);
    act = oarrdss_act_order(a);
    if (act > trc){ act = trc; }
    sz  = oarrdss_size(a);

    if (k == 0 || act == 0 || sz == 0){
        st = dgob_result_shape_kind(&local, dgob_kind_of(a), NULL, 0, &s, trc, NULL);
        if (st == OTI_OK && sz > 0){
            memcpy(oarrdss_data(&local), oarrdss_data(a), (size_t)sz * sizeof(coeff_t));
        }
        oarrdss_set_act_order(&local, 0);
        oarrdss_free(&packed);
        return (st == OTI_OK) ? dgob_store(&local, res) : st;
    }

    if (oarrdss_is_dense(a)){
        bases_t max_u = 0;
        for (u = 0; u < k; u++){
            int nz = 0;
            for (p = 1; p <= act; p++){
                const coeff_t* blk = oarrdss_data(a) + oarrdss_block_index(k, p, u) * sz;
                uint64_t e;
                for (e = 0; e < sz; e++){
                    if (blk[e] != 0.0){
                        nz = 1;
                        if (p > max_act){ max_act = p; }
                        break;
                    }
                }
            }
            if (nz){
                max_u = (bases_t)(u + 1u);
            }
        }
        st = dgob_result_shape_kind(&local, OTI_META_DIAG_DENSE, NULL, max_u, &s, trc, NULL);
        if (st == OTI_OK){
            coeff_t* d = oarrdss_data(&local);
            const coeff_t* src = oarrdss_data(a);
            size_t nb = (size_t)(1u + (uint64_t)max_u * (uint64_t)trc);
            memset(d, 0, nb * (size_t)sz * sizeof(coeff_t));
            memcpy(d, src, (size_t)sz * sizeof(coeff_t));
            for (p = 1; p <= max_act; p++){
                memcpy(d + oarrdss_order_offset(max_u, p) * sz,
                       src + oarrdss_order_offset(k, p) * sz,
                       (size_t)max_u * (size_t)sz * sizeof(coeff_t));
            }
            oarrdss_set_act_order(&local, max_act);
        }
        oarrdss_free(&packed);
        return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
    }

    if (k > 128){
        keep_b = (bases_t*)malloc((size_t)k * sizeof(bases_t));
        keep_u = (int32_t*)malloc((size_t)k * sizeof(int32_t));
        if (keep_b == NULL || keep_u == NULL){
            free(keep_b);
            free(keep_u);
            oarrdss_free(&packed);
            return OTI_ERR_MEMORY;
        }
    }

    for (u = 0; u < k; u++){
        int nz = 0;
        for (p = 1; p <= act; p++){
            const coeff_t* blk = oarrdss_data(a) + oarrdss_block_index(k, p, u) * sz;
            uint64_t e;
            for (e = 0; e < sz; e++){
                if (blk[e] != 0.0){
                    nz = 1;
                    if (p > max_act){
                        max_act = p;
                    }
                    break;
                }
            }
        }
        if (nz){
            keep_b[kn] = oarrdss_is_dense(a) ? (bases_t)(u + 1u) : oarrdss_bases(a)[u];
            keep_u[kn] = (int32_t)u;
            kn++;
        }
    }

    st = dgob_result_shape_s(&local, (kn > 0) ? keep_b : NULL, kn, &s, trc, NULL);
    if (st == OTI_OK){
        coeff_t* d = oarrdss_data(&local);
        const coeff_t* src = oarrdss_data(a);
        size_t nb = (size_t)(1u + (uint64_t)kn * (uint64_t)trc);
        memset(d, 0, nb * (size_t)sz * sizeof(coeff_t));
        memcpy(d, src, (size_t)sz * sizeof(coeff_t));
        for (p = 1; p <= max_act; p++){
            for (u = 0; u < kn; u++){
                memcpy(d + oarrdss_block_index(kn, p, u) * sz,
                       src + oarrdss_block_index(k, p, (bases_t)keep_u[u]) * sz,
                       (size_t)sz * sizeof(coeff_t));
            }
        }
        oarrdss_set_act_order(&local, max_act);
    }

    if (keep_b != keep_stk){
        free(keep_b);
        free(keep_u);
    }
    oarrdss_free(&packed);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     FULL <-> DIAGONAL CONVERSIONS     -------------------------------
// -------------------------------------------------------------------------------------------------------

static inline int dgob_full_pure_block(bases_t k, ord_t p, bases_t u, uint64_t* out){
    uint64_t c = (p == 1) ? ((uint64_t)u + 1u) : sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p);
    if (c == SSHELP_COMB_OVERFLOW || c == 0){
        return OTI_ERR_SIZE;
    }
    *out = 1u + (uint64_t)sshelp_order_offset(k, p) + (c - 1u);
    return OTI_OK;
}

int oarrdss_from_oarrss_to(const oarrss_t* src, oarrdss_t* res){
    oarrss_t sp;
    const oarrss_t* s = src;
    oarrdss_t local;
    dgob_shape_t sh;
    bases_t k, u;
    ord_t trc, act, p;
    uint64_t sz;
    int st;

    if (src == NULL || res == NULL || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (src->meta != NULL && oti_meta_is_diagonal(src->meta->kind)){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    oarrss_init_empty(&sp);
    oarrdss_init_empty(&local);

    if (!dgob_block_layout_ok(src, ND_LAYOUT_F)){
        st = oarrss_copy_to(src, &sp);
        if (st != OTI_OK){
            return st;
        }
        s = &sp;
        if (!dgob_block_layout_ok(s, ND_LAYOUT_F)){
            int64_t ext[DGOB_MAX_SDIM];
            int32_t d;
            oarrss_t fsp;
            for (d = 0; d < oarrss_ndim(s); d++){
                ext[d] = oarrss_shape(s, d);
            }
            oarrss_init_empty(&fsp);
            st = oarrss_reshape_copy_to(s, oarrss_ndim(s), ext, ND_LAYOUT_F, &fsp);
            oarrss_free(&sp);
            if (st != OTI_OK){
                return st;
            }
            sp = fsp;
            s = &sp;
        }
    }

    k   = oarrss_nbases(s);
    trc = oarrss_trc_order(s);
    act = oarrss_act_order(s);
    if (act > trc){ act = trc; }
    sh.sdim   = oarrss_ndim(s);
    sh.layout = ND_LAYOUT_F;
    for (p = 0; p < (ord_t)sh.sdim; p++){
        sh.ext[p] = (uint64_t)oarrss_shape(s, (int32_t)p);
    }

    st = dgob_result_shape_s(&local, oarrss_bases(s), k, &sh, trc, NULL);
    if (st == OTI_OK){
        sz = oarrdss_size(&local);
        if (sz > 0){
            coeff_t* d = oarrdss_data(&local);
            const coeff_t* sd = oarrss_data(s);
            size_t nb = (size_t)(1u + (uint64_t)k * (uint64_t)trc);
            memset(d, 0, nb * (size_t)sz * sizeof(coeff_t));
            memcpy(d, sd, (size_t)sz * sizeof(coeff_t));
            for (p = 1; p <= act && k > 0; p++){
                for (u = 0; u < k; u++){
                    uint64_t fblk = 0;
                    st = dgob_full_pure_block(k, p, u, &fblk);
                    if (st != OTI_OK){
                        break;
                    }
                    memcpy(d + oarrdss_block_index(k, p, u) * sz,
                           sd + fblk * sz, (size_t)sz * sizeof(coeff_t));
                }
                if (st != OTI_OK){
                    break;
                }
            }
        }
        oarrdss_set_act_order(&local, act);
    }

    oarrss_free(&sp);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

int oarrdss_to_oarrss_to(const oarrdss_t* src, oarrss_t* res){
    oarrdss_t sp;
    const oarrdss_t* s = src;
    oarrss_t local;
    dgob_shape_t sh;
    int64_t ext[DGOB_MAX_SDIM];
    bases_t k, u;
    ord_t trc, act, p;
    uint64_t sz;
    int32_t d;
    int st;

    if (src == NULL || res == NULL || dgob_check_kind(src) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (res->meta != NULL && oti_meta_is_diagonal(res->meta->kind)){
        return OTI_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&sp);
    oarrss_init_empty(&local);

    if (!dgob_canon(src)){
        sh = dgob_shape_f(src);
        st = dgob_pack(src, &sh, &sp);
        if (st != OTI_OK){
            return st;
        }
        s = &sp;
    }

    k   = oarrdss_nbases(s);
    trc = oarrdss_trc_order(s);
    act = oarrdss_act_order(s);
    if (act > trc){ act = trc; }
    for (d = 0; d < oarrdss_ndim(s); d++){
        ext[d] = oarrdss_shape(s, d);
    }

    {
        bases_t b_stk[128], *pb = NULL;
        if (k > 0){
            if (oarrdss_is_dense(s)){
                pb = (k <= 128) ? b_stk : (bases_t*)malloc((size_t)k * sizeof(bases_t));
                if (pb == NULL){
                    oarrdss_free(&sp);
                    return OTI_ERR_MEMORY;
                }
                for (u = 0; u < k; u++){
                    pb[u] = (bases_t)(u + 1u);
                }
            } else {
                pb = (bases_t*)oarrdss_bases(s);
            }
        }
        st = oarrss_zeros_nd_to(pb, k, oarrdss_ndim(s), ext, ND_LAYOUT_F, trc, &local);
        if (pb != NULL && pb != b_stk && oarrdss_is_dense(s)){
            free(pb);
        }
    }

    if (st == OTI_OK){
        sz = oarrss_size(&local);
        if (sz > 0){
            coeff_t* dst = oarrss_data(&local);
            const coeff_t* sd = oarrdss_data(s);
            memcpy(dst, sd, (size_t)sz * sizeof(coeff_t));
            for (p = 1; p <= act && k > 0; p++){
                for (u = 0; u < k; u++){
                    uint64_t fblk = 0;
                    st = dgob_full_pure_block(k, p, u, &fblk);
                    if (st != OTI_OK){
                        break;
                    }
                    memcpy(dst + fblk * sz,
                           sd + oarrdss_block_index(k, p, u) * sz,
                           (size_t)sz * sizeof(coeff_t));
                }
                if (st != OTI_OK){
                    break;
                }
            }
        }
        oarrss_set_act_order(&local, act);
    }

    oarrdss_free(&sp);
    if (st == OTI_OK){
        st = oarrss_copy_to(&local, res);
    }
    oarrss_free(&local);
    return st;
}

int oarrdss_from_oarr_to(const oarr_t* src, oarrdss_t* res){
    oarr_t sp;
    const oarr_t* s = src;
    oarrdss_t local;
    dgob_shape_t sh;
    bases_t k, u, b_stk[128], *pb = NULL;
    ord_t trc, act, p;
    uint64_t sz;
    int32_t d;
    int st;

    if (src == NULL || res == NULL || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (src->meta != NULL && oti_meta_is_diagonal(src->meta->kind)){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    oarr_init_empty(&sp);
    oarrdss_init_empty(&local);

    if (!dgob_canon(src)){
        st = oarr_copy_to(src, &sp);
        if (st != OTI_OK){
            return st;
        }
        s = &sp;
    }

    k   = oarr_nact(s);
    trc = oarr_trc_order(s);
    act = oarr_act_order(s);
    if (act > trc){ act = trc; }
    sh.sdim   = oarr_ndim(s);
    sh.layout = ND_LAYOUT_F;
    for (d = 0; d < sh.sdim; d++){
        sh.ext[d] = (uint64_t)oarr_shape(s, d);
    }

    if (k > 0){
        pb = (k <= 128) ? b_stk : (bases_t*)malloc((size_t)k * sizeof(bases_t));
        if (pb == NULL){
            oarr_free(&sp);
            return OTI_ERR_MEMORY;
        }
        for (u = 0; u < k; u++){
            pb[u] = (bases_t)(u + 1u);
        }
    }

    st = dgob_result_shape_s(&local, pb, k, &sh, trc, NULL);
    if (pb != b_stk){
        free(pb);
    }
    if (st == OTI_OK){
        sz = oarrdss_size(&local);
        if (sz > 0){
            coeff_t* dst = oarrdss_data(&local);
            const coeff_t* sd = oarr_data(s);
            size_t nb = (size_t)(1u + (uint64_t)k * (uint64_t)trc);
            memset(dst, 0, nb * (size_t)sz * sizeof(coeff_t));
            memcpy(dst, sd, (size_t)sz * sizeof(coeff_t));
            for (p = 1; p <= act && k > 0; p++){
                for (u = 0; u < k; u++){
                    uint64_t fblk = 0;
                    st = dgob_full_pure_block(k, p, u, &fblk);
                    if (st != OTI_OK){
                        break;
                    }
                    memcpy(dst + oarrdss_block_index(k, p, u) * sz,
                           sd + fblk * sz, (size_t)sz * sizeof(coeff_t));
                }
                if (st != OTI_OK){
                    break;
                }
            }
        }
        oarrdss_set_act_order(&local, act);
    }

    oarr_free(&sp);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

int oarrdss_to_oarr_to(const oarrdss_t* src, oarr_t* res){
    oarrdss_t sp;
    const oarrdss_t* s = src;
    oarr_t local;
    dgob_shape_t sh;
    int64_t ext[DGOB_MAX_SDIM];
    bases_t k, nact, u;
    ord_t trc, act, p;
    uint64_t sz;
    ndir_t nimag = 0;
    int32_t d;
    int st;

    if (src == NULL || res == NULL || dgob_check_kind(src) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (res->meta != NULL && oti_meta_is_diagonal(res->meta->kind)){
        return OTI_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&sp);
    oarr_init_empty(&local);

    if (!dgob_canon(src)){
        sh = dgob_shape_f(src);
        st = dgob_pack(src, &sh, &sp);
        if (st != OTI_OK){
            return st;
        }
        s = &sp;
    }

    k    = oarrdss_nbases(s);
    trc  = oarrdss_trc_order(s);
    act  = oarrdss_act_order(s);
    if (act > trc){ act = trc; }
    nact = (k == 0) ? 0 : (oarrdss_is_dense(s) ? k : oarrdss_bases(s)[k - 1u]);

    if (sshelp_ndir_total_checked(nact, trc, &nimag) != SSHELP_OK){
        oarrdss_free(&sp);
        return OTI_ERR_SIZE;
    }

    for (d = 0; d < oarrdss_ndim(s); d++){
        ext[d] = oarrdss_shape(s, d);
    }

    st = oarr_zeros_nd_to(nact, oarrdss_ndim(s), ext, ND_LAYOUT_F, trc, &local);
    if (st == OTI_OK){
        sz = oarr_size(&local);
        if (sz > 0){
            coeff_t* dst = oarr_data(&local);
            const coeff_t* sd = oarrdss_data(s);
            memcpy(dst, sd, (size_t)sz * sizeof(coeff_t));
            for (p = 1; p <= act && k > 0; p++){
                for (u = 0; u < k; u++){
                    bases_t b = oarrdss_is_dense(s) ? (bases_t)(u + 1u) : oarrdss_bases(s)[u];
                    uint64_t fblk = 0;
                    st = dgob_full_pure_block(nact, p, (bases_t)(b - 1u), &fblk);
                    if (st != OTI_OK){
                        break;
                    }
                    memcpy(dst + fblk * sz,
                           sd + oarrdss_block_index(k, p, u) * sz,
                           (size_t)sz * sizeof(coeff_t));
                }
                if (st != OTI_OK){
                    break;
                }
            }
        }
        oarr_set_act_order(&local, act);
    }

    oarrdss_free(&sp);
    if (st == OTI_OK){
        st = oarr_copy_to(&local, res);
    }
    oarr_free(&local);
    return st;
}

static int dgob_bases_insert_sorted(bases_t** pp, bases_t* p_len, bases_t* p_cap, bases_t b){
    bases_t *arr = *pp, len = *p_len, cap = *p_cap;
    bases_t lo = 0, hi = len;

    while (lo < hi){
        bases_t mid = lo + (hi - lo) / 2u;
        if (arr[mid] == b){
            return OTI_OK;
        }
        if (arr[mid] < b){
            lo = mid + 1u;
        } else {
            hi = mid;
        }
    }
    if (len == cap){
        bases_t ncap = (cap == 0) ? 16u : (cap > 32767u ? 65535u : cap * 2u);
        bases_t* nbuf = (bases_t*)realloc(arr, (size_t)ncap * sizeof(bases_t));
        if (nbuf == NULL){
            return OTI_ERR_MEMORY;
        }
        *pp    = arr = nbuf;
        *p_cap = cap = ncap;
    }
    if (lo < len){
        memmove(arr + lo + 1, arr + lo, (size_t)(len - lo) * sizeof(bases_t));
    }
    arr[lo] = b;
    *p_len  = len + 1u;
    return OTI_OK;
}

int oarrdss_from_arrso_pruned(const arrso_t* arr, int32_t lk, const bases_t* keep_bases,
                              bases_t nb, oarrdss_t* res){
    bases_t *keep_sorted = NULL, *bset = NULL;
    bases_t nkeep = 0, bcap = 0, nb_out = 0;
    ord_t max_trc = 0, max_act = 0;
    uint64_t r, c, nr, nc, sz;
    oarrdss_t local;
    int32_t ndim;
    int64_t ext[2];
    int st = OTI_OK;

    if (arr == NULL || res == NULL || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    if (lk < 0 || lk > 2){
        return OTI_ERR_ARGUMENT;
    }

    if (keep_bases != NULL && nb > 0){
        bases_t i;
        keep_sorted = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        if (keep_sorted == NULL){
            return OTI_ERR_MEMORY;
        }
        for (i = 0; i < nb; i++){
            if (keep_bases[i] == 0){
                free(keep_sorted);
                return OTI_ERR_ARGUMENT;
            }
            st = dgob_bases_insert_sorted(&keep_sorted, &nkeep, &nb, keep_bases[i]);
            if (st != OTI_OK){
                free(keep_sorted);
                return st;
            }
        }
    }

    nr = arr->nrows;
    nc = arr->ncols;
    sz = nr * nc;

    // Pass 1: collect sorted pure bases and max truncation order.
    for (r = 0; r < nr && st == OTI_OK; r++){
        for (c = 0; c < nc && st == OTI_OK; c++){
            const sotinum_t* el = &arr->p_data[r * nc + c];
            ord_t p, el_act = (el->act_order < el->trc_order) ? el->act_order : el->trc_order;
            if (keep_bases == NULL && el->trc_order > max_trc){
                max_trc = el->trc_order;
            }
            for (p = 1; p <= el_act && el->p_im != NULL; p++){
                ndir_t t, nnz = el->p_nnz[p - 1u];
                for (t = 0; t < nnz; t++){
                    bases_t b = 0;
                    if (el->p_im[p - 1u][t] == 0.0){
                        continue;
                    }
                    if (!dssoti_global_to_pure_base(el->p_idx[p - 1u][t], p, &b)){
                        continue;
                    }
                    if (keep_sorted != NULL){
                        bases_t lo = 0, hi = nkeep;
                        int found = 0;
                        while (lo < hi){
                            bases_t mid = lo + (hi - lo) / 2u;
                            if (keep_sorted[mid] == b){ found = 1; break; }
                            if (keep_sorted[mid] < b){ lo = mid + 1u; } else { hi = mid; }
                        }
                        if (!found){
                            continue;
                        }
                    }
                    st = dgob_bases_insert_sorted(&bset, &nb_out, &bcap, b);
                    if (st != OTI_OK){
                        break;
                    }
                    if (p > max_act){
                        max_act = p;
                    }
                }
            }
        }
    }

    if (st != OTI_OK){
        free(keep_sorted);
        free(bset);
        return st;
    }

    if (max_act > max_trc){
        max_trc = max_act;
    }

    ndim   = (lk == 2) ? 0 : ((lk == 1) ? 1 : 2);
    ext[0] = (int64_t)nr;
    ext[1] = (int64_t)nc;
    oarrdss_init_empty(&local);
    st = oarrdss_zeros_nd_to(bset, nb_out, ndim, (ndim > 0) ? ext : NULL, ND_LAYOUT_F,
                             max_trc, &local);
    if (st == OTI_OK && sz > 0){
        coeff_t* d = oarrdss_data(&local);
        for (r = 0; r < nr; r++){
            for (c = 0; c < nc; c++){
                const sotinum_t* el = &arr->p_data[r * nc + c];
                uint64_t e = r + c * nr;
                ord_t p, el_act = (el->act_order < el->trc_order) ? el->act_order : el->trc_order;
                d[e] = el->re;
                for (p = 1; p <= el_act && p <= max_act && el->p_im != NULL; p++){
                    // Monotone two-pointer scan over sorted el->p_idx[p-1] and sorted bset.
                    bases_t u = 0;
                    ndir_t t, nnz = el->p_nnz[p - 1u];
                    for (t = 0; t < nnz; t++){
                        imdir_t g = el->p_idx[p - 1u][t];
                        coeff_t val = el->p_im[p - 1u][t];
                        if (val == 0.0){
                            continue;
                        }
                        while (u < nb_out){
                            imdir_t bg = 0;
                            if (dssoti_pure_global_index(bset[u], p, &bg) != OTI_OK){
                                u++;
                                continue;
                            }
                            if (bg < g){
                                u++;
                            } else {
                                if (bg == g){
                                    d[oarrdss_block_index(nb_out, p, u) * sz + e] = val;
                                    u++;
                                }
                                break;
                            }
                        }
                    }
                }
            }
        }
        oarrdss_set_act_order(&local, max_act);
    }

    free(keep_sorted);
    free(bset);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

int oarrdss_from_arrso_to(const arrso_t* src, oarrdss_t* res){
    return oarrdss_from_arrso_pruned(src, 0, NULL, 0, res);
}

oarrdss_t oarrdss_from_arrso(const arrso_t* src){
    oarrdss_t r;
    oarrdss_init_empty(&r);
    if (src != NULL && oarrdss_from_arrso_to(src, &r) != OTI_OK){
        oarrdss_free(&r);
    }
    return r;
}

int oarrdss_to_arrso_to(const oarrdss_t* arr, arrso_t* res, dhelpl_t dhl){
    oarrdss_t sp;
    const oarrdss_t* a = arr;
    dgob_shape_t s;
    bases_t k, u;
    ord_t trc, act, p;
    uint64_t nr, nc, sz, r, c;
    imdir_t* gtab = NULL;
    arrso_t out;
    int st = OTI_OK;

    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(arr) > 2){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&sp);
    if (!dgob_canon(arr)){
        s = dgob_shape_f(arr);
        st = dgob_pack(arr, &s, &sp);
        if (st != OTI_OK){
            return st;
        }
        a = &sp;
    }

    nr  = oarrdss_nrows(a);
    nc  = oarrdss_ncols(a);
    sz  = nr * nc;
    k   = oarrdss_nbases(a);
    trc = oarrdss_trc_order(a);
    act = oarrdss_act_order(a);
    if (act > trc){ act = trc; }

    if (k > 0 && act > 0){
        if ((size_t)k > SIZE_MAX / (size_t)act / sizeof(imdir_t)){
            oarrdss_free(&sp);
            return OTI_ERR_SIZE;
        }
        gtab = (imdir_t*)malloc((size_t)k * (size_t)act * sizeof(imdir_t));
        if (gtab == NULL){
            oarrdss_free(&sp);
            return OTI_ERR_MEMORY;
        }
        for (p = 1; p <= act; p++){
            for (u = 0; u < k; u++){
                bases_t b = oarrdss_is_dense(a) ? (bases_t)(u + 1u) : oarrdss_bases(a)[u];
                st = dssoti_pure_global_index(b, p, &gtab[(size_t)(p - 1u) * (size_t)k + u]);
                if (st != OTI_OK){
                    free(gtab);
                    oarrdss_free(&sp);
                    return st;
                }
            }
        }
    }

    {
        ndir_t* nnz_zero = NULL;
        if (act > 0){
            nnz_zero = (ndir_t*)calloc((size_t)act, sizeof(ndir_t));
            if (nnz_zero == NULL){
                free(gtab);
                oarrdss_free(&sp);
                return OTI_ERR_MEMORY;
            }
        }
        out = arrso_zeros(nr, nc, nnz_zero, act, dhl);
        free(nnz_zero);
    }
    {
        const coeff_t* d = oarrdss_data(a);
        for (r = 0; r < nr; r++){
            for (c = 0; c < nc; c++){
                uint64_t e = r + c * nr;
                sotinum_t el = soti_createReal(d[e], act, dhl);
                for (p = 1; p <= act && k > 0; p++){
                    for (u = 0; u < k; u++){
                        coeff_t val = d[oarrdss_block_index(k, p, u) * sz + e];
                        if (val != 0.0){
                            soti_set_item(val, gtab[(size_t)(p - 1u) * (size_t)k + u], p, &el, dhl);
                        }
                    }
                }
                soti_free(&out.p_data[r * nc + c]);
                out.p_data[r * nc + c] = el;
            }
        }
    }

    free(gtab);
    oarrdss_free(&sp);
    arrso_free(res);
    *res = out;
    return OTI_OK;
}

arrso_t oarrdss_to_arrso(const oarrdss_t* arr, dhelpl_t dhl){
    arrso_t r = arrso_init();
    if (arr != NULL && oarrdss_to_arrso_to(arr, &r, dhl) != OTI_OK){
        arrso_free(&r);
    }
    return r;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     N-D VIEWS & INDEXING     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_view_matrix(const oarrdss_t* arr, uint64_t nrows, uint64_t ncols, oarrdss_t* view){
    if (arr == NULL || view == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_canon(arr) || nrows * ncols != oarrdss_size(arr)){
        return OTI_ERR_SIZE;
    }
    oarrdss_view_temp(arr, nrows, ncols, view);
    return OTI_OK;
}

static int dgob_key_advanced(int32_t nidx, const nd_index_t* idx){
    int32_t i;
    for (i = 0; i < nidx; i++){
        if (idx[i].kind == ND_IDX_ARRAY){
            return 1;
        }
    }
    return 0;
}

static int dgob_key_first(int32_t nidx, const nd_index_t* idx, int allow_adv,
                          nd_index_t* out, int32_t* p_n){
    int32_t i;
    if (nidx < 0 || nidx > DGOB_MAX_KEY){
        return OTI_ERR_INDEX;
    }
    if (nidx > 0 && idx == NULL){
        return OTI_ERR_ARGUMENT;
    }
    out[0].kind  = ND_IDX_SLICE;
    out[0].has   = 0;
    out[0].start = 0;
    out[0].stop  = 0;
    out[0].step  = 1;
    out[0].arr   = NULL;
    for (i = 0; i < nidx; i++){
        if (!allow_adv && idx[i].kind == ND_IDX_ARRAY){
            return OTI_ERR_ARGUMENT;
        }
        out[1 + i] = idx[i];
    }
    *p_n = 1 + nidx;
    return OTI_OK;
}

static int dgob_view_finish(const oarrdss_t* src, const ndarr_t* v, oarrdss_t* res){
    oarrdss_t out;
    int st;

    if (res == NULL || src->blocks.buf == NULL || src->meta == NULL){
        return OTI_ERR_ARGUMENT;
    }
    oarrdss_init_empty(&out);
    st = nd_view_retain(v, &out.blocks);
    if (st != OTI_OK){
        return st;
    }
    out.meta  = oti_meta_retain(src->meta);
    out.cap   = 0;
    out.flags = OARR_VIEW;
    oarrdss_free(res);
    *res = out;
    return OTI_OK;
}

static int dgob_blocks_last(const oarrdss_t* a, ndarr_t* out){
    int32_t perm[OTI_ND_MAXDIM], d, sdim = oarrdss_ndim(a);
    for (d = 0; d < sdim; d++){
        perm[d] = 1 + d;
    }
    perm[sdim] = 0;
    nd_init_empty(out);
    return nd_view_transpose(&a->blocks, sdim + 1, perm, out);
}

int oarrdss_view_index(const oarrdss_t* src, int32_t nidx, const nd_index_t* idx, oarrdss_t* res){
    nd_index_t items[DGOB_MAX_KEY + 1];
    ndarr_t v;
    int32_t n;
    int st;

    if (src == NULL || res == NULL || src->meta == NULL || dgob_check_kind(src) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    st = dgob_key_first(nidx, idx, 0, items, &n);
    if (st != OTI_OK){
        return st;
    }
    nd_init_empty(&v);
    st = nd_view_index(&src->blocks, n, items, &v);
    return (st != OTI_OK) ? st : dgob_view_finish(src, &v, res);
}

int oarrdss_view_transpose(const oarrdss_t* src, int32_t naxes, const int32_t* axes,
                           oarrdss_t* res){
    int32_t perm[OTI_ND_MAXDIM], sdim, d;
    ndarr_t v;
    int st;

    if (src == NULL || res == NULL || src->meta == NULL || dgob_check_kind(src) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    sdim = oarrdss_ndim(src);
    perm[0] = 0;
    if (naxes == 0 && axes == NULL){
        for (d = 0; d < sdim; d++){
            perm[1 + d] = sdim - d;
        }
    } else if (naxes == sdim && axes != NULL){
        for (d = 0; d < sdim; d++){
            int32_t ax = axes[d];
            if (ax < 0){ ax += sdim; }
            if (ax < 0 || ax >= sdim){
                return OTI_ERR_INDEX;
            }
            perm[1 + d] = 1 + ax;
        }
    } else {
        return OTI_ERR_ARGUMENT;
    }
    nd_init_empty(&v);
    st = nd_view_transpose(&src->blocks, sdim + 1, perm, &v);
    return (st != OTI_OK) ? st : dgob_view_finish(src, &v, res);
}

static int dgob_resolve_reshape(const oarrdss_t* src, int32_t ndim, const int64_t* shape,
                                int64_t* full){
    uint64_t total = oarrdss_size(src), prod = 1;
    int32_t d, infer = -1;

    if (ndim < 0 || ndim > DGOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }
    if (ndim > 0 && shape == NULL){
        return OTI_ERR_ARGUMENT;
    }
    full[0] = src->blocks.shape[0];
    for (d = 0; d < ndim; d++){
        if (shape[d] == -1){
            if (infer >= 0){
                return OTI_ERR_ARGUMENT;
            }
            infer = d;
            full[1 + d] = 0;
        } else if (shape[d] < 0){
            return OTI_ERR_SIZE;
        } else {
            full[1 + d] = shape[d];
            if (shape[d] == 0){
                prod = 0;
            } else if (prod > 0){
                if ((uint64_t)shape[d] > UINT64_MAX / prod){
                    return OTI_ERR_SIZE;
                }
                prod *= (uint64_t)shape[d];
            }
        }
    }
    if (infer >= 0){
        if (prod == 0){
            if (total != 0){
                return OTI_ERR_SIZE;
            }
            full[1 + infer] = 0;
        } else {
            if (total % prod != 0){
                return OTI_ERR_SIZE;
            }
            full[1 + infer] = (int64_t)(total / prod);
        }
    } else if (prod != total){
        return OTI_ERR_SIZE;
    }
    return OTI_OK;
}

int oarrdss_view_reshape(const oarrdss_t* src, int32_t ndim, const int64_t* shape, int32_t layout,
                         oarrdss_t* res){
    int64_t full[OTI_ND_MAXDIM];
    ndarr_t v;
    int st;

    if (src == NULL || res == NULL || src->meta == NULL || dgob_check_kind(src) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (layout != ND_LAYOUT_F && layout != ND_LAYOUT_C){
        return OTI_ERR_ARGUMENT;
    }
    st = dgob_resolve_reshape(src, ndim, shape, full);
    if (st != OTI_OK){
        return st;
    }
    nd_init_empty(&v);
    st = nd_view_reshape(&src->blocks, ndim + 1, full, layout, &v);
    return (st != OTI_OK) ? st : dgob_view_finish(src, &v, res);
}

int oarrdss_reshape_copy_to(const oarrdss_t* src, int32_t ndim, const int64_t* shape,
                            int32_t layout, oarrdss_t* res){
    int64_t full[OTI_ND_MAXDIM];
    oarrdss_t local;
    dgob_shape_t s;
    int32_t d;
    int st;

    if (src == NULL || res == NULL || src->meta == NULL
        || dgob_check_kind(src) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (layout != ND_LAYOUT_F && layout != ND_LAYOUT_C){
        return OTI_ERR_ARGUMENT;
    }
    st = dgob_resolve_reshape(src, ndim, shape, full);
    if (st != OTI_OK){
        return st;
    }
    oarrdss_init_empty(&local);
    st = oarrdss_copy_to(src, &local);
    if (st != OTI_OK){
        return st;
    }
    s.sdim   = ndim;
    s.layout = layout;
    for (d = 0; d < ndim; d++){
        s.ext[d] = (uint64_t)full[1 + d];
    }
    if (layout != (dgob_compact_layout(&local) == DGOB_LAYOUT_C ? ND_LAYOUT_C : ND_LAYOUT_F)){
        oarrdss_t re;
        dgob_shape_t sc_old = dgob_shape_of(&local);
        sc_old.layout = layout;
        oarrdss_init_empty(&re);
        st = dgob_result_shape_kind(&re, dgob_kind_of(&local), oarrdss_bases(&local),
                                    oarrdss_nbases(&local), &sc_old, oarrdss_trc_order(&local), NULL);
        if (st == OTI_OK && oarrdss_size(&local) > 0){
            st = nd_assign(NULL, &local.blocks, &re.blocks);
        }
        if (st == OTI_OK){
            oarrdss_set_act_order(&re, oarrdss_act_order(&local));
            dgob_set_layout_s(&re, (uint64_t)re.blocks.shape[0], &s);
        }
        oarrdss_free(&local);
        if (st != OTI_OK){
            oarrdss_free(&re);
            return st;
        }
        local = re;
    } else {
        dgob_set_layout_s(&local, (uint64_t)local.blocks.shape[0], &s);
    }
    return dgob_store(&local, res);
}

int oarrdss_reshape_root(oarrdss_t* arr, int32_t ndim, const int64_t* shape){
    int64_t full[OTI_ND_MAXDIM];
    dgob_shape_t s;
    int32_t d;
    int same, st;

    if (arr == NULL || !oarr_owns(arr) || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    st = dgob_resolve_reshape(arr, ndim, shape, full);
    if (st != OTI_OK){
        return st;
    }
    same = (ndim == oarrdss_ndim(arr));
    for (d = 0; same && d < ndim; d++){
        if (arr->blocks.shape[1 + d] != full[1 + d]){
            same = 0;
        }
    }
    if (same){
        return OTI_OK;
    }
    if (!dgob_sole(arr)){
        return OTI_ERR_BUSY;
    }
    if (!dgob_canon(arr)){
        return OTI_ERR_LAYOUT;
    }
    s.sdim   = ndim;
    s.layout = ND_LAYOUT_F;
    for (d = 0; d < ndim; d++){
        s.ext[d] = (uint64_t)full[1 + d];
    }
    dgob_set_layout_s(arr, (uint64_t)arr->blocks.shape[0], &s);
    return OTI_OK;
}

int oarrdss_assign_to(const oarrdss_t* src, oarrdss_t* dst){
    bases_t ks, kd, u_stk[128], *p_u = u_stk;
    int32_t pos_stk[128], *pos_s = pos_stk;
    ord_t ts, td, as, p;
    oarrdss_t snap;
    dgob_shape_t s;
    ndarr_t sd, dd;
    int32_t kind_s, kind_d;
    int st;

    if (src == NULL || dst == NULL || dst->meta == NULL
        || dgob_check_kind(src) != OTI_OK || dgob_check_kind(dst) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (src == dst){
        return OTI_OK;
    }

    oarrdss_init_empty(&snap);
    kind_s = dgob_kind_of(src);
    kind_d = dgob_kind_of(dst);
    ks = oarrdss_nbases(src);
    ts = oarrdss_trc_order(src);
    s  = dgob_shape_of(dst);

    st = dgob_bcast_blocks(src, 0, 1, &s, &sd);
    if (st != OTI_OK){
        return st;
    }

    if (oarr_owns(dst) && dgob_sole(dst)){
        st = oarrdss_grow_layout(dst, oarrdss_bases(src), ks, ts);
        if (st != OTI_OK){
            return st;
        }
    } else {
        if (ts > oarrdss_trc_order(dst)
            || (ks > 0 && kind_s == OTI_META_DIAG_BASES
                && !oti_meta_fits(dst->meta, ts, (int32_t)ks, oarrdss_bases(src)))
            || (ks > 0 && kind_s == OTI_META_DIAG_DENSE && ks > oarrdss_nbases(dst))){
            return OTI_ERR_BUSY;
        }
    }

    if (oarrdss_data(src) != NULL && oarrdss_data(dst) != NULL
        && nd_may_share_memory(&src->blocks, &dst->blocks) != ND_SHARE_NONE){
        dgob_shape_t sf = dgob_shape_f(src);
        st = dgob_pack(src, &sf, &snap);
        if (st != OTI_OK){
            return st;
        }
        src = &snap;
    }

    kd = oarrdss_nbases(dst);
    td = oarrdss_trc_order(dst);
    as = oarrdss_act_order(src);
    if (as > ts){ as = ts; }
    if (as > td){ as = td; }

    if (oarrdss_size(dst) == 0){
        oarrdss_free(&snap);
        return OTI_OK;
    }

    // Copy real block.
    st = dgob_bcast_blocks(src, 0, 1, &s, &sd);
    if (st == OTI_OK){
        dgob_block_desc(dst, 0, 1, &dd);
        st = nd_assign(NULL, &sd, &dd);
    }

    // Copy imaginary blocks (order-major): matched bases copied, absent bases zeroed.
    if (st == OTI_OK && kd > 0 && td > 0){
        bases_t u;
        if (ks > 128){
            pos_s = (int32_t*)malloc((size_t)kd * sizeof(int32_t));
            if (pos_s == NULL){
                oarrdss_free(&snap);
                return OTI_ERR_MEMORY;
            }
        }
        (void)p_u;
        (void)kind_d;
        for (u = 0; u < kd; u++){
            bases_t db = oarrdss_is_dense(dst) ? (bases_t)(u + 1u) : oarrdss_bases(dst)[u];
            int32_t su = dgob_find_base(src, db);
            if (su < 0 || as == 0){
                for (p = 1; p <= td; p++){
                    dgob_block_desc(dst, oarrdss_block_index(kd, p, u), 1, &dd);
                    nd_fill(NULL, &dd, 0.0);
                }
            } else {
                for (p = 1; p <= as; p++){
                    st = dgob_bcast_blocks(src, oarrdss_block_index(ks, p, (bases_t)su), 1, &s, &sd);
                    if (st != OTI_OK){ break; }
                    dgob_block_desc(dst, oarrdss_block_index(kd, p, u), 1, &dd);
                    st = nd_assign(NULL, &sd, &dd);
                    if (st != OTI_OK){ break; }
                }
                for (p = (ord_t)(as + 1u); p <= td && st == OTI_OK; p++){
                    dgob_block_desc(dst, oarrdss_block_index(kd, p, u), 1, &dd);
                    nd_fill(NULL, &dd, 0.0);
                }
            }
            if (st != OTI_OK){ break; }
        }
        if (pos_s != pos_stk){
            free(pos_s);
        }
        oarrdss_raise_act(dst, as);
    }

    oarrdss_free(&snap);
    return st;
}

int oarrdss_index_get_to(const oarrdss_t* src, int32_t nidx, const nd_index_t* idx, oarrdss_t* res){
    nd_index_t items[DGOB_MAX_KEY + 2];
    int32_t perm[OTI_ND_MAXDIM], n, d, sdim;
    ndarr_t last, got;
    oarrdss_t wrap, r;
    dgob_shape_t s;
    int st;

    if (src == NULL || res == NULL || src->meta == NULL
        || dgob_check_kind(src) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    if (nidx < 0 || nidx > DGOB_MAX_KEY){
        return OTI_ERR_INDEX;
    }
    if (nidx > 0 && idx == NULL){
        return OTI_ERR_ARGUMENT;
    }

    sdim = oarrdss_ndim(src);
    if (!dgob_key_advanced(nidx, idx)){
        oarrdss_t v;
        oarrdss_init_empty(&v);
        st = oarrdss_view_index(src, nidx, idx, &v);
        if (st == OTI_OK){
            s  = dgob_shape_f(&v);
            st = dgob_pack(&v, &s, &r);
            oarrdss_free(&v);
            if (st == OTI_OK){
                return dgob_store(&r, res);
            }
        }
        return st;
    }

    st = dgob_blocks_last(src, &last);
    if (st != OTI_OK){
        return st;
    }
    for (d = 0; d < nidx; d++){
        items[d] = idx[d];
    }
    items[nidx].kind  = ND_IDX_SLICE;
    items[nidx].has   = 0;
    items[nidx].start = 0;
    items[nidx].stop  = 0;
    items[nidx].step  = 1;
    items[nidx].arr   = NULL;
    n = nidx + 1;

    nd_init_empty(&got);
    st = nd_index_get(NULL, &last, n, items, &got);
    if (st != OTI_OK){
        return st;
    }

    // Move trailing block axis back to axis 0.
    perm[0] = got.ndim - 1;
    for (d = 0; d < got.ndim - 1; d++){
        perm[1 + d] = d;
    }
    oarrdss_init_empty(&wrap);
    st = nd_view_transpose(&got, got.ndim, perm, &wrap.blocks);
    if (st == OTI_OK){
        wrap.meta  = src->meta;
        wrap.cap   = src->cap;
        wrap.flags = OARR_VIEW;
        s = dgob_shape_f(&wrap);
        oarrdss_init_empty(&r);
        st = dgob_pack(&wrap, &s, &r);
    }
    nd_release(&got);
    (void)sdim;
    return (st == OTI_OK) ? dgob_store(&r, res) : st;
}

int oarrdss_index_set(oarrdss_t* dst, int32_t nidx, const nd_index_t* idx, const oarrdss_t* src){
    nd_index_t items[DGOB_MAX_KEY + 2];
    oarrdss_t v, snap;
    ndarr_t dl, sl;
    int32_t d, n;
    int st;

    if (dst == NULL || src == NULL || dst->meta == NULL
        || dgob_check_kind(dst) != OTI_OK || dgob_check_kind(src) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (nidx < 0 || nidx > DGOB_MAX_KEY || (nidx > 0 && idx == NULL)){
        return OTI_ERR_INDEX;
    }

    if (oarr_owns(dst) && dgob_sole(dst)){
        st = oarrdss_grow_layout(dst, oarrdss_bases(src), oarrdss_nbases(src),
                                 oarrdss_trc_order(src));
        if (st != OTI_OK){
            return st;
        }
    }

    if (!dgob_key_advanced(nidx, idx)){
        oarrdss_init_empty(&v);
        st = oarrdss_view_index(dst, nidx, idx, &v);
        if (st == OTI_OK){
            st = oarrdss_assign_to(src, &v);
        }
        oarrdss_free(&v);
        return st;
    }

    if (oarrdss_trc_order(src) > oarrdss_trc_order(dst)
        || (oarrdss_nbases(src) > 0
            && !oti_meta_fits(dst->meta, oarrdss_trc_order(src),
                              (int32_t)oarrdss_nbases(src), oarrdss_bases(src)))){
        return OTI_ERR_BUSY;
    }

    oarrdss_init_empty(&snap);
    st = dgob_blocks_last(dst, &dl);
    if (st != OTI_OK){
        return st;
    }
    // Expand src into dst's layout before scatter.
    {
        dgob_shape_t ss = dgob_shape_f(src);
        bases_t kd = oarrdss_nbases(dst), u;
        ord_t td = oarrdss_trc_order(dst), as = oarrdss_act_order(src), p;
        size_t need = 0;
        st = dgob_result_shape_kind(&snap, dgob_kind_of(dst), oarrdss_bases(dst), kd, &ss,
                                    td, &need);
        if (st != OTI_OK){
            return st;
        }
        if (need > 0){
            memset(oarrdss_data(&snap), 0, need * sizeof(coeff_t));
        }
        if (oarrdss_size(src) > 0){
            ndarr_t s0, d0;
            dgob_block_desc(src, 0, 0, &s0);
            dgob_block_desc(&snap, 0, 1, &d0);
            st = nd_assign(NULL, &s0, &d0);
            if (as > td){ as = td; }
            for (u = 0; u < oarrdss_nbases(src) && st == OTI_OK; u++){
                bases_t sb = oarrdss_is_dense(src) ? (bases_t)(u + 1u) : oarrdss_bases(src)[u];
                int32_t du = dgob_find_base(&snap, sb);
                if (du < 0){ continue; }
                for (p = 1; p <= as && st == OTI_OK; p++){
                    dgob_block_desc(src, oarrdss_block_index(oarrdss_nbases(src), p, u), 0, &s0);
                    dgob_block_desc(&snap, oarrdss_block_index(kd, p, (bases_t)du), 1, &d0);
                    st = nd_assign(NULL, &s0, &d0);
                }
            }
        }
        if (st != OTI_OK){
            oarrdss_free(&snap);
            return st;
        }
    }
    st = dgob_blocks_last(&snap, &sl);
    if (st == OTI_OK){
        for (d = 0; d < nidx; d++){
            items[d] = idx[d];
        }
        items[nidx].kind  = ND_IDX_SLICE;
        items[nidx].has   = 0;
        items[nidx].start = 0;
        items[nidx].stop  = 0;
        items[nidx].step  = 1;
        items[nidx].arr   = NULL;
        n = nidx + 1;
        st = nd_index_set(NULL, &dl, n, items, &sl);
        if (st == OTI_OK){
            oarrdss_raise_act(dst, oarrdss_act_order(src));
        }
    }
    oarrdss_free(&snap);
    return st;
}

// Tells whether a key is one integer per axis; then `off` is that element's offset.
static int dgob_key_elem(const oarrdss_t* a, int32_t nidx, const nd_index_t* idx, int64_t* off,
                         int* is_elem){
    int64_t index[OTI_ND_MAXDIM];
    int32_t i;

    *is_elem = 0;
    if (nidx != oarrdss_ndim(a)){
        return OTI_OK;
    }
    for (i = 0; i < nidx; i++){
        if (idx[i].kind != ND_IDX_INT){
            return OTI_OK;
        }
        index[i] = idx[i].start;
    }
    *is_elem = 1;
    return dgob_elem_offset(a, nidx, index, off);
}

int oarrdss_index_set_o(oarrdss_t* dst, int32_t nidx, const nd_index_t* idx,
                        const dssotinum_t* num){
    oarrdss_t sc;
    int64_t off = 0;
    int is_elem, st;

    if (dst == NULL || num == NULL || dst->meta == NULL || dgob_check_kind(dst) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (nidx > 0 && idx == NULL){
        return OTI_ERR_INDEX;
    }

    // One element: written in place (the common assembly case).
    st = dgob_key_elem(dst, nidx, idx, &off, &is_elem);
    if (st != OTI_OK){
        return st;
    }
    if (is_elem){
        return dgob_grow_put(dst, off, num);
    }

    // Any other key: the value as a 0-D array, assigned.
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){
        st = oarrdss_index_set(dst, nidx, idx, &sc);
    }
    oarrdss_free(&sc);
    return st;
}

int oarrdss_index_set_r(oarrdss_t* dst, int32_t nidx, const nd_index_t* idx, coeff_t val){
    dssotinum_t num = dssoti_init();

    num.re = val;
    return oarrdss_index_set_o(dst, nidx, idx, &num);
}

int oarrdss_is_shared(const oarrdss_t* arr){
    if (arr == NULL){
        return 0;
    }
    return dgob_is_any_view(arr) || (oarr_owns(arr) && !dgob_sole(arr));
}

void oarrdss_raise_act(oarrdss_t* arr, ord_t act){
    if (arr == NULL || arr->meta == NULL){
        return;
    }
    if (act > oarrdss_act_order(arr)){
        oarrdss_set_act_order(arr, act);
    }
}
