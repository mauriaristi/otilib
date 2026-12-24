// Semi-sparse SoA arrays: memory, element and block access, conversions to and from arrso_t,
// truncation. Conventions in include/oti/semisparse/soa/base.h. Backed by oarr_t with
// meta->kind == OTI_META_BASES (PLAN-ndarray.md Phase U, Milestone 3): the coefficient blocks live
// in one nd_buffer_t (nd_alloc_extra(), meta embedded via OTI_META_EMBEDDED), and layout changes run
// inside a meta/buffer layout transaction (oti_meta_layout_begin/relayout/end, nd_grow_locked).
// Reuses the scalar module's workspace and overflow helpers (ssoti_ws, ssoti_ws_need,
// ssoti_nimag_checked from semisparse/scalar/memory.c).


/// Largest number of element axes (S): the block axis takes one of the OTI_ND_MAXDIM axes.
#define OARRSS_MAX_SDIM (OTI_ND_MAXDIM - 1)

/// Largest number of items of an index key (newaxis items included).
#define OARRSS_MAX_KEY 64

/// Sentinel for "no compact element layout" (ND_LAYOUT_C is 0 and ND_LAYOUT_F is 1).
#define OARRSS_LAYOUT_NONE (-1)

// *******************************************************************************************************
// Element shape S of a semi-sparse SoA array: sdim extents and axis order inside a block.
typedef struct {
    int32_t        sdim;               ///< Number of element axes, 0 .. OARRSS_MAX_SDIM.
    int32_t      layout;               ///< ND_LAYOUT_F (canonical) or ND_LAYOUT_C.
    uint64_t ext[OARRSS_MAX_SDIM];     ///< Extents.
} oarrss_shape_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline oarrss_shape_t oarrss_shape2(uint64_t nrows, uint64_t ncols, int32_t layout){

    oarrss_shape_t s;

    s.sdim   = 2;
    s.layout = layout;
    s.ext[0] = nrows;
    s.ext[1] = ncols;

    return s;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Checks that labels[0..k-1] are strictly increasing (sorted and distinct).
static int oarrss_check_labels(const bases_t* bases, bases_t k){

    bases_t i;

    if (k > 0 && bases == NULL){
        return OTI_ERR_ARGUMENT;
    }

    for (i = 1; i < k; i++){

        if (bases[i] <= bases[i - 1]){
            return OTI_ERR_ARGUMENT;
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Total elements of a 2-D shape, returning OTI_ERR_MEMORY on uint64_t / int64_t overflow.
static int oarrss_shape_size(uint64_t nrows, uint64_t ncols, uint64_t* out){

    if (nrows > (uint64_t)INT64_MAX || ncols > (uint64_t)INT64_MAX){
        return OTI_ERR_MEMORY;
    }

    if (ncols != 0 && nrows > UINT64_MAX / ncols){
        return OTI_ERR_MEMORY;
    }

    if (nrows * ncols > (uint64_t)INT64_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    *out = nrows * ncols;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// prod(S) into *p_size, checking every extent and the nonzero product fit int64_t in bytes.
static int oarrss_shape_size_s(const oarrss_shape_t* S, uint64_t* p_size){

    uint64_t nz = 1;
    int32_t d;
    int empty = 0;

    for (d = 0; d < S->sdim; d++){

        if (S->ext[d] > (uint64_t)INT64_MAX){
            return OTI_ERR_MEMORY;
        }

        if (S->ext[d] == 0){
            empty = 1;
        } else if (oarrss_shape_size(nz, S->ext[d], &nz) != OTI_OK){
            return OTI_ERR_MEMORY;
        }

    }

    *p_size = empty ? 0 : nz;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// OTI_OK when the descriptor (nblocks, *S) is representable in ndarr_t (even when S has a 0 extent).
static int oarrss_layout_ok(uint64_t nblocks, const oarrss_shape_t* S){

    uint64_t nz = nblocks;
    int32_t d;

    if (nblocks == 0 || nblocks > (uint64_t)INT64_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    for (d = 0; d < S->sdim; d++){

        if (S->ext[d] != 0 && (S->ext[d] > UINT64_MAX / nz
                               || nz * S->ext[d] > (uint64_t)INT64_MAX / sizeof(coeff_t))){
            return OTI_ERR_MEMORY;
        }

        if (S->ext[d] != 0){
            nz *= S->ext[d];
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Bytes of a (1 + nimag(k, trc)) * size coefficient buffer, returning status on overflow.
static int oarrss_databytes(bases_t k, ord_t trc, uint64_t size, size_t* out){

    ndir_t nimag = 0;
    uint64_t nblocks, nelems;
    int st;

    st = ssoti_nimag_checked(k, trc, &nimag);

    if (st != OTI_OK){
        return st;
    }

    nblocks = 1 + (uint64_t)nimag;

    if (nblocks > (uint64_t)INT64_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    if (nblocks != 0 && size > UINT64_MAX / nblocks){
        return OTI_ERR_MEMORY;
    }

    nelems = nblocks * size;

    if (nelems > (uint64_t)INT64_MAX / sizeof(coeff_t) || nelems > SIZE_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    *out = (size_t)nelems * sizeof(coeff_t);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Layout (k, trc, S) validated in one pass: block count, element count, buffer reals (budget optional).
static int oarrss_layout_size(bases_t k, ord_t trc, const oarrss_shape_t* S, int check_budget,
                              uint64_t* p_nblocks, uint64_t* p_size, size_t* p_reals){

    ndir_t nimag = 0;
    uint64_t nblocks, nz = 1, lz;
    int32_t d;
    int empty = 0, st;

    st = ssoti_nimag_checked(k, trc, &nimag);

    if (st != OTI_OK){
        return st;
    }

    if (nimag >= (ndir_t)INT64_MAX){
        return OTI_ERR_MEMORY;
    }

    nblocks = 1 + (uint64_t)nimag;

    if (nblocks > (uint64_t)INT64_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    lz = nblocks;

    for (d = 0; d < S->sdim; d++){

        if (S->ext[d] > (uint64_t)INT64_MAX){
            return OTI_ERR_MEMORY;
        }

        if (S->ext[d] == 0){
            empty = 1;
            continue;
        }

        if (S->ext[d] > UINT64_MAX / lz
            || lz * S->ext[d] > (uint64_t)INT64_MAX / sizeof(coeff_t)
            || lz * S->ext[d] > SIZE_MAX / sizeof(coeff_t)){
            return OTI_ERR_MEMORY;
        }

        lz *= S->ext[d];
        nz *= S->ext[d];

    }

    if (check_budget && !empty
        && oti_ctx_check_alloc(NULL, (int64_t)(lz * sizeof(coeff_t))) != OTI_OK){
        return OTI_ERR_MEMORY;
    }

    *p_nblocks = nblocks;
    *p_size    = empty ? 0 : nz;
    *p_reals   = empty ? 0 : (size_t)lz;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Checks that an array is a view (retained OARR_VIEW or temporary non-retained view).
static inline int oarrss_is_any_view(const oarrss_t* a){

    return (a->flags & OARR_VIEW)
           || (!(a->blocks.flags & ND_RETAINED)
               && (a->meta != NULL || a->blocks.buf != NULL || a->blocks.data != NULL));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when nobody else holds the buffer (exports included) or the meta of an owning root.
static inline int oarrss_sole(const oarrss_t* a){

    return a->blocks.buf != NULL && a->meta != NULL
           && nd_buffer_refs(a->blocks.buf) == 1
           && __atomic_load_n(&a->meta->refs, __ATOMIC_ACQUIRE) == 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when `res` can be replaced (not a view, and either unowned or sole owner of buffer + meta).
static inline int oarrss_can_replace(const oarrss_t* res){

    if (oarrss_is_any_view(res)){
        return 0;
    }

    return !oarr_owns(res) || oarrss_sole(res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when `res` accepts a direct write (NULL, empty, or writeable unshared root).
static inline int oarrss_res_direct(const oarrss_t* res){

    if (res == NULL){
        return 1;
    }

    if ((res->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON){
        return (res->blocks.flags & ND_WRITEABLE) && oarrss_sole(res);
    }

    return (res->blocks.flags & ND_WRITEABLE) && !oarrss_is_any_view(res)
           && (!oarr_owns(res) || oarrss_sole(res));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Checks that a layout truncation order is within _MAXORDER_OTI (oti_meta_init/relayout limit).
static int oarrss_check_order(ord_t trc){

    if (trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether the element axes S are compact in `layout` (ND_LAYOUT_F or _C), ignoring extent 1.
static int oarrss_elems_compact(const oarrss_t* a, int32_t layout){

    int64_t st = 1;
    int32_t e, d, sdim = a->blocks.ndim - 1;

    for (e = 0; e < sdim; e++){

        d = (layout == ND_LAYOUT_C) ? sdim - e : 1 + e;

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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether element axes are compact in `layout` and block stride equals element count.
static int oarrss_block_layout_ok(const oarrss_t* a, int32_t layout){

    int64_t m = 1;
    int32_t d;

    if (a->blocks.data == NULL){
        return 1;
    }

    for (d = 1; d < a->blocks.ndim; d++){
        m *= a->blocks.shape[d];
    }

    if (m == 0 || a->blocks.shape[0] <= 1){
        return oarrss_elems_compact(a, layout);
    }

    return oarrss_elems_compact(a, layout) && a->blocks.strides[0] == m;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Full canonical check: element axes compact in F order and block stride == element count.
static int oarrss_canon_full(const oarrss_t* a){

    return oarrss_block_layout_ok(a, ND_LAYOUT_F);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Fast canonical check using OARR_CANON (never set on views).
static inline int oarrss_canon(const oarrss_t* a){

    if ((a->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON){

#ifdef OTI_ND_DEBUG
        assert(oarr_owns(a) && oarrss_canon_full(a));
#endif

        return 1;

    }

    return oarrss_canon_full(a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compact element layout: ND_LAYOUT_F, ND_LAYOUT_C, or OARRSS_LAYOUT_NONE for non-compact.
static inline int32_t oarrss_compact_layout(const oarrss_t* a){

    int64_t m = 1;
    int32_t d;

    if ((a->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON){
        return ND_LAYOUT_F;
    }

    if (a->blocks.data == NULL){
        return ND_LAYOUT_F;
    }

    for (d = 1; d < a->blocks.ndim; d++){
        m *= a->blocks.shape[d];
    }

    if (m > 0 && a->blocks.shape[0] > 1 && a->blocks.strides[0] != m){
        return OARRSS_LAYOUT_NONE;
    }

    if (oarrss_elems_compact(a, ND_LAYOUT_F)){
        return ND_LAYOUT_F;
    }

    if (oarrss_elems_compact(a, ND_LAYOUT_C)){
        return ND_LAYOUT_C;
    }

    return OARRSS_LAYOUT_NONE;

}
// -------------------------------------------------------------------------------------------------------


// The shapes below set only ext[0 .. sdim-1]; copying the unset tail of the struct is harmless, and
// zeroing it would cost time on every call. GCC warns at each inlined copy.
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif

// *******************************************************************************************************
// Element shape S of an array (layout ND_LAYOUT_F unless C-compact and not F-compact).
static inline oarrss_shape_t oarrss_shape_of(const oarrss_t* a){

    oarrss_shape_t s;
    int32_t d;

    s.sdim   = a->blocks.ndim - 1;
    s.layout = ND_LAYOUT_F;

    for (d = 0; d < s.sdim; d++){
        s.ext[d] = (uint64_t)a->blocks.shape[1 + d];
    }

    if (oarrss_elems_compact(a, ND_LAYOUT_C) && !oarrss_elems_compact(a, ND_LAYOUT_F)){
        s.layout = ND_LAYOUT_C;
    }

    return s;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline oarrss_shape_t oarrss_shape_f(const oarrss_t* a){

    oarrss_shape_t s;
    int32_t d;

    s.sdim   = a->blocks.ndim - 1;
    s.layout = ND_LAYOUT_F;

    for (d = 0; d < s.sdim; d++){
        s.ext[d] = (uint64_t)a->blocks.shape[1 + d];
    }

    return s;

}
// -------------------------------------------------------------------------------------------------------

#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif


// *******************************************************************************************************
static inline int oarrss_shape_is(const oarrss_t* a, const oarrss_shape_t* S){

    int32_t d;

    if (a->blocks.ndim != 1 + S->sdim){
        return 0;
    }

    for (d = 0; d < S->sdim; d++){

        if ((uint64_t)a->blocks.shape[1 + d] != S->ext[d]){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline int oarrss_same_shape(const oarrss_t* a, const oarrss_t* b){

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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// NumPy broadcast of n element shapes (NULL entries skipped) into *S (F order).
static int oarrss_bcast_shape(int32_t n, const oarrss_t* const* x, oarrss_shape_t* S){

    int32_t i, d, e, sdim = 0;

    for (i = 0; i < n; i++){

        if (x[i] != NULL && oarrss_ndim(x[i]) > sdim){
            sdim = oarrss_ndim(x[i]);
        }

    }

    S->sdim   = sdim;
    S->layout = ND_LAYOUT_F;

    for (d = 0; d < sdim; d++){
        S->ext[d] = 1;
    }

    for (i = 0; i < n; i++){

        if (x[i] == NULL){
            continue;
        }

        for (e = 0; e < oarrss_ndim(x[i]); e++){

            uint64_t ext = (uint64_t)oarrss_shape(x[i], e);

            d = sdim - oarrss_ndim(x[i]) + e;

            if (ext == S->ext[d] || ext == 1){
                continue;
            }

            if (S->ext[d] != 1){
                return OTI_ERR_SIZE;
            }

            S->ext[d] = ext;

        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Temporary descriptor of blocks [b0, b0 + nb) of `a`, element axes broadcast to S (rule S1).
static int oarrss_bcast_blocks(const oarrss_t* a, uint64_t b0, uint64_t nb, const oarrss_shape_t* S,
                               ndarr_t* out){

    int32_t sa = oarrss_ndim(a), skip = (sa > S->sdim) ? sa - S->sdim : 0, d, e;

    nd_init_empty(out);

    for (e = 0; e < skip; e++){

        if (oarrss_shape(a, e) != 1){
            return OTI_ERR_SIZE;
        }

    }

    out->dtype      = OTI_F64;
    out->buf        = a->blocks.buf;
    out->ndim       = 1 + S->sdim;
    out->shape[0]   = (int64_t)nb;
    out->strides[0] = a->blocks.strides[0];
    out->data       = (a->blocks.data == NULL) ? NULL
                      : (void*)((coeff_t*)a->blocks.data + (int64_t)b0 * a->blocks.strides[0]);

    for (d = 0; d < S->sdim; d++){

        e = d - (S->sdim - sa);
        out->shape[1 + d] = (int64_t)S->ext[d];

        if (e < 0){
            out->strides[1 + d] = 0;
        } else if (oarrss_shape(a, e) == (int64_t)S->ext[d]){
            out->strides[1 + d] = a->blocks.strides[1 + e];
        } else if (oarrss_shape(a, e) == 1){
            out->strides[1 + d] = 0;
        } else {
            return OTI_ERR_SIZE;
        }

    }

    out->flags = 0;
    nd_update_flags(out);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Temporary descriptor of blocks [b0, b0 + nb) of `a` with its own element axes.
static void oarrss_block_range(const oarrss_t* a, uint64_t b0, uint64_t nb, ndarr_t* out){

    *out          = a->blocks;
    out->flags   &= ~(ND_RETAINED | ND_EXPORTED);
    out->shape[0] = (int64_t)nb;

    if (out->data != NULL){
        out->data = (void*)((coeff_t*)out->data + (int64_t)b0 * a->blocks.strides[0]);
    }

    nd_update_flags(out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Shared compact element layout of two arrays (ND_LAYOUT_F, _C, or OARRSS_LAYOUT_NONE).
static inline int32_t oarrss_shared_layout(const oarrss_t* a, const oarrss_t* b){

    int32_t la, lb;

    if ((a->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON
        && (b->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON){
        return ND_LAYOUT_F;
    }

    la = oarrss_compact_layout(a);

    if (la == OARRSS_LAYOUT_NONE){
        return OARRSS_LAYOUT_NONE;
    }

    lb = oarrss_compact_layout(b);

    if (lb == OARRSS_LAYOUT_NONE){
        return OARRSS_LAYOUT_NONE;
    }

    if (la == lb){
        return la;
    }

    if (oarrss_block_layout_ok(a, lb)){
        return lb;
    }

    if (oarrss_block_layout_ok(b, la)){
        return la;
    }

    return OARRSS_LAYOUT_NONE;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Sets the compact n-D descriptor (nblocks, *S) in S->layout order on an owning array.
static void oarrss_set_layout_s(oarrss_t* a, uint64_t nblocks, const oarrss_shape_t* S){

    ndarr_t* b = &a->blocks;
    int64_t st = 1;
    int32_t d, e;

    b->ndim     = 1 + S->sdim;
    b->shape[0] = (int64_t)nblocks;

    for (e = 0; e < S->sdim; e++){

        d = (S->layout == ND_LAYOUT_C) ? S->sdim - 1 - e : e;
        b->shape[1 + d]   = (int64_t)S->ext[d];
        b->strides[1 + d] = st;
        st *= (int64_t)S->ext[d];

    }

    b->strides[0] = st;
    nd_update_flags(b);

    a->flags &= ~OARR_CANON;

    if (oarr_owns(a) && (S->layout != ND_LAYOUT_C || oarrss_elems_compact(a, ND_LAYOUT_F))){
        a->flags |= OARR_CANON;
    }

#ifdef OTI_ND_DEBUG
    if (b->buf != NULL){

        const char* lo = (const char*)nd_buffer_base(b->buf);

        assert(nd_validate(b, lo, lo + nd_buffer_nbytes(b->buf), ND_V_SPAN) == OTI_OK);

    }
#endif

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Sets the compact 3-D descriptor (nblocks, nrows, ncols) in F or C order on an owning array.
static void oarrss_set_layout_order(oarrss_t* a, uint64_t nblocks, uint64_t nrows, uint64_t ncols,
                                    int32_t layout){

    oarrss_shape_t S = oarrss_shape2(nrows, ncols, layout);

    oarrss_set_layout_s(a, nblocks, &S);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Sets the compact F-order 3-D descriptor (nblocks, nrows, ncols) on an owning array.
static void oarrss_set_layout(oarrss_t* a, uint64_t nblocks, uint64_t nrows, uint64_t ncols){

    oarrss_set_layout_order(a, nblocks, nrows, ncols, ND_LAYOUT_F);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Preserves the element shape of an n-D/Gauss array when given matching matricized dimensions.
static inline void oarrss_keep_shape(const oarrss_t* res, oarrss_shape_t* S){

    if (S->sdim == 2 && oarr_owns(res) && (res->flags & OARR_GAUSS) && res->blocks.ndim == 4
        && S->ext[0] == oarrss_nrows(res) && S->ext[1] == oarrss_ncols(res)){
        *S = oarrss_shape_of(res);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Rejects diagonal metas so full semi-sparse kernels never misread order-major diagonal blocks.
static inline int oarrss_check_kind(const oarrss_t* a){

    return (a != NULL && a->meta != NULL && oti_meta_is_diagonal(a->meta->kind))
           ? OTI_ERR_ARGUMENT : OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether `m` already holds the exact sorted basis list bases[0..k-1] and truncation order trc.
static inline int oarrss_meta_exact(const oti_meta_t* m, const bases_t* bases, bases_t k, ord_t trc){

    return m != NULL && m->kind == OTI_META_BASES
           && m->trc_order == (int32_t)trc && m->nbases == (int32_t)k
           && (k == 0 || bases == m->bases
               || (bases != NULL && m->bases != NULL
                   && memcmp(bases, m->bases, (size_t)k * sizeof(bases_t)) == 0));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Copies fields of `src` into `res` (first ndim axes only), without releasing or resetting anything.
static inline void oarrss_take(const oarrss_t* src, oarrss_t* res){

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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Moves an owning array into `res` (releasing prior contents of `res`), resetting `src`.
static void oarrss_move(oarrss_t* src, oarrss_t* res);


// *******************************************************************************************************
// Gives `res` a new buffer of max(need_reals, 1) reals and an embedded OTI_META_BASES meta over
// (k, bases, cap_bases, trc). Does not release any prior state on `res`.
static int oarrss_new_owned(oarrss_t* res, size_t need_reals, bases_t k, const bases_t* bases,
                            bases_t cap_bases, ord_t trc, int zero_init){

    int64_t len = (need_reals > 0) ? (int64_t)need_reals : 1;
    void* zone = NULL;
    oti_meta_t* m;
    ndarr_t b;
    int status;

    status = oarrss_check_order(trc);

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
    status = oti_meta_init(m, OTI_META_BASES, trc, (int32_t)k, bases, (int32_t)cap_bases);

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
    res->cap             = cap_bases;
    res->flags           = 0;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Runs a meta relayout transaction updating (trc, nbases, bases) and optionally growing the buffer.
static int oarrss_relayout(oarrss_t* arr, size_t grow_reals, size_t keep_reals, bases_t nbases,
                           const bases_t* bases, ord_t trc){

    int status;

    // Fast path: layout already matches and buffer does not grow (avoids lock + bases_i64 rebuild).
    if (grow_reals == 0 && arr->meta != NULL && trc == (ord_t)arr->meta->trc_order
        && nbases == (bases_t)arr->meta->nbases
        && (nbases == 0 || bases == arr->meta->bases
            || (bases != NULL && arr->meta->bases != NULL
                && memcmp(bases, arr->meta->bases, (size_t)nbases * sizeof(bases_t)) == 0))){
        return OTI_OK;
    }

    status = oti_meta_layout_begin(arr->meta, arr->blocks.buf);

    if (status != OTI_OK){
        return status;
    }

    if (grow_reals > 0){

        if (grow_reals > (size_t)INT64_MAX / sizeof(coeff_t)
            || keep_reals > (size_t)INT64_MAX / sizeof(coeff_t)){
            status = OTI_ERR_MEMORY;
        } else {
            status = nd_grow_locked(NULL, &arr->blocks, (int64_t)(grow_reals * sizeof(coeff_t)),
                                    (int64_t)(keep_reals * sizeof(coeff_t)));
        }

    }

    if (status == OTI_OK){
        status = oti_meta_relayout(arr->meta, (int32_t)trc, (int32_t)nbases, bases);
    }

    oti_meta_layout_end(arr->meta, arr->blocks.buf);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
oarrss_t oarrss_init(void){

    oarrss_t arr;

    arr.blocks.data       = NULL;
    arr.blocks.ndim       = 3;
    arr.blocks.dtype      = OTI_F64;
    arr.blocks.flags      = ND_C_CONTIG | ND_F_CONTIG | ND_WRITEABLE;
    arr.blocks.reserved   = 0;
    arr.blocks.buf        = NULL;
    arr.blocks.shape[0]   = 1;
    arr.blocks.shape[1]   = 0;
    arr.blocks.shape[2]   = 0;
    arr.blocks.strides[0] = 0;
    arr.blocks.strides[1] = 1;
    arr.blocks.strides[2] = 0;
    arr.meta              = NULL;
    arr.cap               = 0;
    arr.flags             = 0;

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
oarrss_t oarrss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                      ord_t trc_order){

    oarrss_t arr;
    uint64_t size = 0, nblocks;
    size_t nbytes = 0, nreals;

    oarrss_init_empty(&arr);

    if (oarrss_check_order(trc_order) != OTI_OK
        || oarrss_shape_size(nrows, ncols, &size) != OTI_OK
        || oarrss_databytes(k, trc_order, size, &nbytes) != OTI_OK){
        return arr;
    }

    nreals  = nbytes / sizeof(coeff_t);
    nblocks = 1 + (uint64_t)sshelp_ndir_total(k, trc_order);

    if (oarrss_new_owned(&arr, nreals, k, bases, k, trc_order, 1) != OTI_OK){
        oarrss_init_empty(&arr);
        return arr;
    }

    oarrss_set_layout(&arr, nblocks, nrows, ncols);

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
oarrss_t oarrss_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order){

    oarrss_t arr = oarrss_zeros(NULL, 0, nrows, ncols, trc_order);
    uint64_t size = oarrss_size(&arr);

    if (data != NULL && size > 0){
        memcpy(oarrss_data(&arr), data, (size_t)size * sizeof(coeff_t));
    }

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
oarrss_t oarrss_eye(uint64_t n, ord_t trc_order){

    oarrss_t arr = oarrss_zeros(NULL, 0, n, n, trc_order);
    coeff_t* d = oarrss_data(&arr);
    uint64_t i;

    for (i = 0; i < n; i++){
        d[i + i * n] = 1.0;
    }

    return arr;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// *******************************************************************************************************
// True when `res` is non-NULL and writeable (ND_WRITEABLE).
static inline int oarrss_res_writeable(const oarrss_t* res){

    return res != NULL && (res->blocks.flags & ND_WRITEABLE);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Validates `res` and lays it out over (bases, k, trc, S). Reuses an existing buffer when large enough.
// Contents are unspecified and act_order is left to the caller (clipped to trc).
static int oarrss_result_shape_s(oarrss_t* res, const bases_t* bases, bases_t k,
                                 const oarrss_shape_t* S, ord_t trc, size_t* p_reals){

    uint64_t size, nblocks;
    size_t need, have;
    bases_t cap;
    oarrss_shape_t Sr = *S;
    int status, view;

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    status = oarrss_check_order(trc);

    if (status != OTI_OK){
        return status;
    }

    status = oarrss_check_labels(bases, k);

    if (status != OTI_OK){
        return status;
    }

    view = oarrss_is_any_view(res);
    oarrss_keep_shape(res, &Sr);

    if ((view || oarr_owns(res)) && oarrss_meta_exact(res->meta, bases, k, trc)
        && oarrss_shape_is(res, &Sr) && oarrss_block_layout_ok(res, Sr.layout)){

        if (p_reals != NULL){
            *p_reals = (size_t)res->blocks.shape[0] * (size_t)oarrss_size(res);
        }

        return OTI_OK;

    }

    if (view){
        return OTI_ERR_BUSY;
    }

    status = oarrss_layout_size(k, trc, &Sr, oarr_owns(res), &nblocks, &size, &need);

    if (status != OTI_OK){
        return status;
    }

    if (!oarr_owns(res)){

        status = oarrss_new_owned(res, need, k, bases, k, trc, 0);
        cap    = k;

    } else {

        if (!oarrss_sole(res)){
            return OTI_ERR_BUSY;
        }

        have = nd_buffer_nbytes(res->blocks.buf) / sizeof(coeff_t);

        if (need > have){

            cap    = k;
            status = oarrss_relayout(res, need, 0, k, bases, trc);

        } else {

            if (size == oarrss_size(res) && trc <= oarrss_trc_order(res) && res->cap >= k){
                cap = res->cap;
            } else {
                cap = k;
            }

            status = oarrss_relayout(res, 0, 0, k, bases, trc);

        }

    }

    if (status != OTI_OK){
        return status;
    }

    res->cap = cap;
    oarrss_set_layout_s(res, nblocks, &Sr);

    if (p_reals != NULL){
        *p_reals = need;
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Packs `a` into `res` (empty on entry): a compact root of shape S (broadcast if needed) in S->layout.
static int oarrss_pack(const oarrss_t* a, const oarrss_shape_t* S, oarrss_t* res){

    ndarr_t src;
    int status;

    if (oarrss_check_kind(a) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_result_shape_s(res, oarrss_bases(a), oarrss_nbases(a), S,
                                   oarrss_trc_order(a), NULL);

    if (status != OTI_OK){
        oarrss_free(res);
        return status;
    }

    oarrss_set_act_order(res, (oarrss_act_order(a) < oarrss_trc_order(a)) ? oarrss_act_order(a)
                                                                          : oarrss_trc_order(a));

    if (oarrss_size(res) == 0){
        return OTI_OK;
    }

    status = oarrss_bcast_blocks(a, 0, (uint64_t)res->blocks.shape[0], S, &src);

    if (status == OTI_OK){
        status = nd_assign(NULL, &src, &res->blocks);
    }

    if (status != OTI_OK){
        oarrss_free(res);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Copies a compact (F or C) buffer of (nblocks, *S) into a possibly strided destination `res`.
static void oarrss_write_compact_to_arr_s(const coeff_t* src, int32_t src_layout, uint64_t nblocks,
                                          const oarrss_shape_t* S, oarrss_t* res){

    oarrss_shape_t Ds = *S;
    ndarr_t sd, dd;
    int64_t st = 1;
    int32_t e, d;

    if (nblocks == 0 || oarrss_size(res) == 0){
        return;
    }

    Ds.layout = src_layout;

    if (oarrss_block_layout_ok(res, src_layout)){

        size_t n = (size_t)nblocks * (size_t)oarrss_size(res);

        memcpy(oarrss_data(res), src, n * sizeof(coeff_t));
        return;

    }

    nd_init_empty(&sd);
    sd.data       = (void*)src;
    sd.dtype      = OTI_F64;
    sd.ndim       = 1 + Ds.sdim;
    sd.shape[0]   = (int64_t)nblocks;

    for (e = 0; e < Ds.sdim; e++){
        d = (src_layout == ND_LAYOUT_C) ? Ds.sdim - 1 - e : e;
        sd.shape[1 + d]   = (int64_t)Ds.ext[d];
        sd.strides[1 + d] = st;
        st *= (int64_t)Ds.ext[d];
    }

    sd.strides[0] = st;
    sd.flags      = 0;
    nd_update_flags(&sd);

    oarrss_block_range(res, 0, nblocks, &dd);
    (void)nd_assign(NULL, &sd, &dd);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Reserves capacity `cap` bases, truncation order `trc_order`, and element shape S on `arr`.
static int oarrss_reserve_s(oarrss_t* arr, bases_t cap, const oarrss_shape_t* S, ord_t trc_order){

    uint64_t new_size = 0, old_size = oarrss_size(arr), nblocks;
    bases_t kold = oarrss_nbases(arr);
    ord_t old_trc = oarrss_trc_order(arr);
    oarrss_shape_t Sr = *S;
    int same_size, same_shape, need_grow, st;
    int32_t keep_layout = ND_LAYOUT_F;
    size_t need_reals = 0;

    if (!oarrss_res_writeable(arr)){
        return OTI_ERR_READONLY;
    }

    st = oarrss_check_order(trc_order);

    if (st != OTI_OK){
        return st;
    }

    oarrss_keep_shape(arr, &Sr);
    st = oarrss_shape_size_s(&Sr, &new_size);

    if (st != OTI_OK){
        return st;
    }

    same_size  = (new_size == old_size);
    same_shape = oarrss_shape_is(arr, &Sr);
    need_grow  = (cap > arr->cap) || (trc_order > old_trc) || !same_size || !oarr_owns(arr);

    if (oarrss_is_any_view(arr)){

        if (cap > kold || trc_order > old_trc || !same_shape){
            return OTI_ERR_BUSY;
        }

        return OTI_OK;

    }

    if (!oarr_owns(arr)){

        st = oarrss_layout_size(cap, trc_order, &Sr, 0, &nblocks, &new_size, &need_reals);

        if (st != OTI_OK){
            return st;
        }

        st = oarrss_new_owned(arr, need_reals, 0, NULL, cap, trc_order, 1);

        if (st != OTI_OK){
            return st;
        }

        Sr.layout = ND_LAYOUT_F;
        oarrss_set_layout_s(arr, 1 + (uint64_t)sshelp_ndir_total(0, trc_order), &Sr);
        return OTI_OK;

    }

    if (!same_shape && !oarrss_sole(arr)){
        return OTI_ERR_BUSY;
    }

    if (same_shape && oarrss_block_layout_ok(arr, ND_LAYOUT_C)
        && !oarrss_block_layout_ok(arr, ND_LAYOUT_F)){
        keep_layout = ND_LAYOUT_C;
    }

    Sr.layout = keep_layout;

    if (need_grow){

        bases_t new_cap = (cap > arr->cap) ? cap : arr->cap;
        ord_t new_trc = (trc_order > old_trc) ? trc_order : old_trc;
        size_t have_reals, grow_reals, keep_reals;

        st = oarrss_layout_size(new_cap, new_trc, &Sr, 1, &nblocks, &new_size, &need_reals);

        if (st != OTI_OK){
            return st;
        }

        have_reals = nd_buffer_nbytes(arr->blocks.buf) / sizeof(coeff_t);
        grow_reals = (need_reals > have_reals) ? need_reals : 0;
        keep_reals = same_size
            ? (size_t)(1 + (uint64_t)sshelp_ndir_total(kold, old_trc)) * (size_t)old_size : 0;

        st = oarrss_relayout(arr, grow_reals, keep_reals, kold, arr->meta->bases, new_trc);

        if (st != OTI_OK){
            return st;
        }

        if (same_size && new_trc > old_trc && old_size > 0){

            uint64_t nused_old = (1 + (uint64_t)sshelp_ndir_total(kold, old_trc)) * old_size;
            uint64_t nused_new = (1 + (uint64_t)sshelp_ndir_total(kold, new_trc)) * old_size;

            if (nused_new > nused_old){
                memset(oarrss_data(arr) + nused_old, 0,
                       (size_t)(nused_new - nused_old) * sizeof(coeff_t));
            }

        }

        arr->cap = new_cap;
        oarrss_set_layout_s(arr, 1 + (uint64_t)sshelp_ndir_total(kold, new_trc), &Sr);

    } else {

        oarrss_set_layout_s(arr, 1 + (uint64_t)sshelp_ndir_total(kold, old_trc), &Sr);

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


int oarrss_reserve(oarrss_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order){

    oarrss_shape_t S;

    if (arr == NULL || oarrss_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_ndim(arr) != 2 && oarrss_nrows(arr) == nrows && oarrss_ncols(arr) == ncols){
        S = oarrss_shape_of(arr);
    } else {
        S = oarrss_shape2(nrows, ncols, ND_LAYOUT_F);
    }

    return oarrss_reserve_s(arr, cap, &S, trc_order);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarrss_free(oarrss_t* arr){

    // Meta must be released before blocks: embedded meta lives in the buffer's extra zone.
    if (arr == NULL){
        return;
    }

    if (arr->blocks.flags & ND_RETAINED){

        oti_meta_release(&arr->meta);
        nd_release(&arr->blocks);

    }

    oarrss_init_empty(arr);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Moves an owning array into `res` (releasing prior contents of `res`), resetting `src`.
static void oarrss_move(oarrss_t* src, oarrss_t* res){

    if (src == res){
        return;
    }

#ifdef OTI_ND_DEBUG
    assert(oarrss_can_replace(res));
#endif

    oarrss_free(res);
    oarrss_take(src, res);
    oarrss_init_empty(src);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Stores a new owning root `local` into `res`: moved when direct, assigned otherwise.
static int oarrss_store(oarrss_t* local, oarrss_t* res){

    int status;

    if (oarrss_res_direct(res)){
        oarrss_move(local, res);
        return OTI_OK;
    }

    status = oarrss_same_shape(local, res) ? oarrss_assign_to(local, res) : OTI_ERR_SIZE;
    oarrss_free(local);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
oarrss_t oarrss_copy(const oarrss_t* arr){

    oarrss_t res;

    oarrss_init_empty(&res);

    if (oarrss_copy_to(arr, &res) != OTI_OK){
        oarrss_free(&res);
    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_copy_to(const oarrss_t* arr, oarrss_t* res){

    oarrss_shape_t S;
    int32_t layout;
    size_t nreals = 0;
    int st;

    if (arr == NULL || res == NULL
        || oarrss_check_kind(arr) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (arr == res){
        return OTI_OK;
    }

    // View or shared root destination follows contracts 7.3 via oarrss_assign_to().
    if (!oarrss_res_direct(res)){
        return oarrss_same_shape(arr, res) ? oarrss_assign_to(arr, res) : OTI_ERR_SIZE;
    }

    S      = oarrss_shape_of(arr);
    layout = oarrss_compact_layout(arr);

    // Overlapping source/destination (e.g. root receiving a view of itself): snapshot first.
    if (oarrss_data(res) != NULL && oarrss_data(arr) != NULL
        && nd_may_share_memory(&res->blocks, &arr->blocks) != ND_SHARE_NONE){

        oarrss_t snap;

        oarrss_init_empty(&snap);
        S.layout = (layout == ND_LAYOUT_C) ? ND_LAYOUT_C : ND_LAYOUT_F;
        st       = oarrss_pack(arr, &S, &snap);

        if (st == OTI_OK){
            oarrss_move(&snap, res);
        }

        oarrss_free(&snap);
        return st;

    }

    if (layout == OARRSS_LAYOUT_NONE){

        oarrss_t packed;

        oarrss_init_empty(&packed);
        S.layout = ND_LAYOUT_F;
        st       = oarrss_pack(arr, &S, &packed);

        if (st == OTI_OK){
            oarrss_move(&packed, res);
        }

        oarrss_free(&packed);
        return st;

    }

    S.layout = layout;
    st = oarrss_result_shape_s(res, oarrss_bases(arr), oarrss_nbases(arr), &S,
                               oarrss_trc_order(arr), &nreals);

    if (st != OTI_OK){
        return st;
    }

    if (nreals > 0){
        memcpy(oarrss_data(res), oarrss_data(arr), nreals * sizeof(coeff_t));
    }

    oarrss_set_act_order(res, oarrss_act_order(arr));

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_kernel_expand(const oarrss_t* arr, const bases_t* pos, bases_t ku, ord_t trc,
                         coeff_t* dst){

    bases_t k = oarrss_nbases(arr);
    int leading = sshelp_is_leading(pos, k);
    ord_t act = oarrss_act_order(arr);
    ord_t p, i, top = (act < trc) ? act : trc;
    ndir_t j, Ns, Nd;
    uint64_t m = oarrss_size(arr);
    const coeff_t* src_d = oarrss_data(arr);
    const coeff_t* S;
    coeff_t* D;
    sshelp_rank_tab_t tab = {NULL, 0, 0};
    bases_t u[256], v[256];

    if (m == 0){
        return OTI_OK;
    }

    memcpy(dst, src_d, (size_t)m * sizeof(coeff_t));

    if (!leading && sshelp_rank_tab_init(&tab, ku, trc) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }

    for (p = 1; p <= trc; p++){

        Nd = sshelp_ndir_order(ku, p);
        D  = dst + oarrss_block_index(ku, p, 0) * m;

        if (p > top || k == 0){

            memset(D, 0, (size_t)Nd * m * sizeof(coeff_t));
            continue;

        }

        Ns = sshelp_ndir_order(k, p);
        S  = src_d + oarrss_block_index(k, p, 0) * m;

        if (leading){

            memcpy(D, S, (size_t)Ns * m * sizeof(coeff_t));
            memset(D + (size_t)Ns * m, 0, (size_t)(Nd - Ns) * m * sizeof(coeff_t));

        } else {

            memset(D, 0, (size_t)Nd * m * sizeof(coeff_t));

            for (i = 0; i < p; i++){
                u[i] = 0;
            }

            for (j = 0; j < Ns; j++){

                for (i = 0; i < p; i++){
                    v[i] = pos[u[i]];
                }

                memcpy(D + (size_t)sshelp_rank(v, p, &tab) * m, S + (size_t)j * m,
                       (size_t)m * sizeof(coeff_t));
                sshelp_next_dir(u, p, k);

            }

        }

    }

    sshelp_rank_tab_free(&tab);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_add_bases(const bases_t* bases, bases_t k, oarrss_t* arr){

    if (arr == NULL){
        return OTI_ERR_ARGUMENT;
    }

    return oarrss_grow_layout(arr, bases, k, oarrss_trc_order(arr));

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
coeff_t* oarrss_get_block(imdir_t idx, ord_t order, const oarrss_t* arr){

    ndir_t local;

    if (order == 0){
        return oarrss_data(arr);
    }

    if (order > oarrss_trc_order(arr)){
        return NULL;
    }

    if (sshelp_global_to_local(idx, order, oarrss_bases(arr), oarrss_nbases(arr), &local) != 1){
        return NULL;
    }

    return oarrss_data(arr) + (int64_t)oarrss_block_index(oarrss_nbases(arr), order, local)
                            * oarrss_bstride(arr);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
ssotinum_t oarrss_get_item(uint64_t i, uint64_t j, const oarrss_t* arr){

    ssotinum_t res = ssoti_init();

    if (oarrss_get_item_to(i, j, arr, &res) != OTI_OK){
        ssoti_free(&res);
        return ssoti_nan();
    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Element e (flat F order) of a canonical array as a full index.
static void oarrss_unflat(const oarrss_t* a, uint64_t e, int64_t* index){

    int32_t d;

    for (d = 0; d < oarrss_ndim(a); d++){
        index[d] = (int64_t)(e % (uint64_t)oarrss_shape(a, d));
        e       /= (uint64_t)oarrss_shape(a, d);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Maps (i, j) on the matricized shape to a full index (rejecting rank > 2 with OTI_ERR_SIZE).
static int oarrss_index2(const oarrss_t* arr, uint64_t i, uint64_t j, int64_t* index, int32_t* n){

    if (i >= oarrss_nrows(arr) || j >= oarrss_ncols(arr)){
        return (oarrss_ndim(arr) <= 2 || (arr->flags & OARR_GAUSS)) ? OTI_ERR_INDEX : OTI_ERR_SIZE;
    }

    if (arr->flags & OARR_GAUSS){
        *n = oarrss_ndim(arr);
        oarrss_unflat(arr, i + j * oarrss_nrows(arr), index);
        return OTI_OK;
    }

    if (oarrss_ndim(arr) > 2){
        return OTI_ERR_SIZE;
    }

    *n       = oarrss_ndim(arr);
    index[0] = (int64_t)i;
    index[1] = (int64_t)j;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_key2(const oarrss_t* arr, uint64_t i, uint64_t j, nd_index_t* key, int32_t* n){

    int64_t index[OTI_ND_MAXDIM];
    int32_t d;
    int status = oarrss_index2(arr, i, j, index, n);

    for (d = 0; d < *n && status == OTI_OK; d++){
        key[d].kind  = ND_IDX_INT;
        key[d].has   = 0;
        key[d].start = index[d];
        key[d].stop  = 0;
        key[d].step  = 0;
        key[d].arr   = NULL;
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_get_item_to(uint64_t i, uint64_t j, const oarrss_t* arr, ssotinum_t* res){

    int64_t index[OTI_ND_MAXDIM];
    int32_t n;
    int status;

    if (arr == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_index2(arr, i, j, index, &n);

    return (status != OTI_OK) ? status : oarrss_get_elem_to(arr, n, index, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_set_item(const ssotinum_t* num, uint64_t i, uint64_t j, oarrss_t* arr){

    nd_index_t key[OTI_ND_MAXDIM];
    int32_t n;
    int status;

    if (num == NULL || arr == NULL){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_key2(arr, i, j, key, &n);

    return (status != OTI_OK) ? status : oarrss_index_set_o(arr, n, key, num);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_set_item_r(coeff_t val, uint64_t i, uint64_t j, oarrss_t* arr){

    nd_index_t key[OTI_ND_MAXDIM];
    int32_t n;
    int status;

    if (arr == NULL){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_key2(arr, i, j, key, &n);

    return (status != OTI_OK) ? status : oarrss_index_set_r(arr, n, key, val);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
double oarrss_density(const oarrss_t* arr){

    ndir_t nimag;
    uint64_t size, nslots, nnz = 0, n;
    const coeff_t* d;

    if (arr == NULL){
        return 0.0;
    }

    if (oarrss_compact_layout(arr) == OARRSS_LAYOUT_NONE){

        oarrss_t t;
        oarrss_shape_t S = oarrss_shape_f(arr);
        double den = 0.0;

        oarrss_init_empty(&t);

        if (oarrss_pack(arr, &S, &t) == OTI_OK){
            den = oarrss_density(&t);
        }

        oarrss_free(&t);
        return den;

    }

    nimag  = sshelp_ndir_total(oarrss_nbases(arr), oarrss_trc_order(arr));
    size   = oarrss_size(arr);
    nslots = (uint64_t)nimag * size;
    d      = oarrss_data(arr);

    if (nslots == 0){
        return 0.0;
    }

    for (n = 0; n < nslots; n++){

        if (d[size + n] != 0.0){
            nnz++;
        }

    }

    return (double)nnz / (double)nslots;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
size_t oarrss_memory_size(const oarrss_t* arr){

    size_t bytes = sizeof(oarrss_t), dbytes = 0;
    bases_t cap = oarrss_cap_bases(arr);

    if (arr->meta != NULL){
        bytes += sizeof(oti_meta_t) + (size_t)arr->meta->cap_bases * (sizeof(bases_t) + sizeof(int64_t));
    }

    if (oarrss_databytes(cap, oarrss_trc_order(arr), oarrss_size(arr), &dbytes) == OTI_OK){
        bytes += dbytes;
    }

    return bytes;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     CONVERSION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
oarrss_t oarrss_from_arrso(const arrso_t* arr, dhelpl_t dhl){

    uint64_t i, j, k, n = arr->size;
    ssotinum_t* tmp = NULL;
    bases_t* p_union = NULL;
    bases_t nu = 0;
    ord_t trc = 0;
    oarrss_t res;

    oarrss_init_empty(&res);

    if (n > 0){

        tmp = (ssotinum_t*)calloc(n, sizeof(ssotinum_t));

        if (tmp == NULL){
            return res;
        }

        trc = arr->p_data[0].trc_order;

    }

    // arrso_t stores elements row-major: (i, j) is p_data[j + i*ncols].
    for (i = 0; i < arr->nrows; i++){

        for (j = 0; j < arr->ncols; j++){

            uint64_t e_row = j + i * arr->ncols;
            bases_t* p_new;
            bases_t nnew;

            tmp[e_row] = ssoti_from_soti(&arr->p_data[e_row], dhl);

            if (isnan(tmp[e_row].re) && !isnan(arr->p_data[e_row].re)){
                goto fail;
            }

            if (arr->p_data[e_row].trc_order > trc){
                trc = arr->p_data[e_row].trc_order;
            }

            p_new = (bases_t*)malloc(((size_t)nu + tmp[e_row].nbases) * sizeof(bases_t) + 1);

            if (p_new == NULL){
                goto fail;
            }

            nnew = sshelp_union_bases(p_union, nu, tmp[e_row].p_bases, tmp[e_row].nbases, p_new,
                                      NULL, NULL);

            free(p_union);
            p_union = p_new;
            nu      = nnew;

        }

    }

    // oarrss_t blocks are column-major: (i, j) is data[i + j*nrows].
    res = oarrss_zeros(p_union, nu, arr->nrows, arr->ncols, trc);

    if (n > 0 && oarrss_data(&res) == NULL){
        goto fail;
    }

    for (i = 0; i < arr->nrows; i++){

        for (j = 0; j < arr->ncols; j++){

            uint64_t e_row = j + i * arr->ncols;

            if (oarrss_set_item(&tmp[e_row], i, j, &res) != OTI_OK){
                oarrss_free(&res);
                goto fail;
            }

            ssoti_free(&tmp[e_row]);

        }

    }

    free(p_union);
    free(tmp);

    return res;

fail:

    for (k = 0; k < n; k++){
        ssoti_free(&tmp[k]);
    }

    free(p_union);
    free(tmp);
    oarrss_free(&res);

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
arrso_t oarrss_to_arrso(const oarrss_t* arr, dhelpl_t dhl){

    uint64_t nrows = oarrss_nrows(arr), ncols = oarrss_ncols(arr);
    arrso_t res = arrso_zeros_bases(nrows, ncols, 0, 0, dhl);
    ssotinum_t tmp = ssoti_init();
    uint64_t i, j;

    for (i = 0; i < nrows; i++){

        for (j = 0; j < ncols; j++){

            sotinum_t stmp;

            oarrss_get_item_to(i, j, arr, &tmp);
            stmp = ssoti_to_soti(&tmp, dhl);
            // arrso_t stores elements row-major; arrso_set_item_ij_o handles the j + i*ncols mapping.
            arrso_set_item_ij_o(&stmp, i, j, &res, dhl);
            soti_free(&stmp);

        }

    }

    ssoti_free(&tmp);

    return res;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TRUNCATION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Tells whether the sorted multiset `small` (length p) is contained in the sorted multiset `big`
// (length q).
static int oarrss_submultiset(const bases_t* small, ord_t p, const bases_t* big, ord_t q){

    ord_t si = 0, bi = 0;

    while (si < p && bi < q){

        if (small[si] == big[bi]){

            si++;
            bi++;

        } else if (big[bi] < small[si]){

            bi++;

        } else {

            return 0;

        }

    }

    return si == p;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Binary search of a global base label in a sorted active-base list.
static int oarrss_base_search(bases_t label, const bases_t* bases, bases_t k, bases_t* out){

    bases_t lo = 0, hi = k;

    while (lo < hi){

        bases_t mid = (bases_t)(lo + (hi - lo) / 2);

        if (bases[mid] == label){

            *out = mid;
            return 1;

        }

        if (bases[mid] < label){
            lo = (bases_t)(mid + 1);
        } else {
            hi = mid;
        }

    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_truncate_im_to(imdir_t idx, ord_t order, const oarrss_t* arr, oarrss_t* res){

    bases_t g[256], gl[256];
    ord_t q, i, trc;
    bases_t k;
    const bases_t* r_bases;
    uint64_t size;
    coeff_t* d;
    int all_active = 1, st;

    if (arr == NULL || res == NULL
        || oarrss_check_kind(arr) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_compact_layout(arr) == OARRSS_LAYOUT_NONE || !oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_copy_to(arr, &local);

        if (st == OTI_OK){
            st = oarrss_truncate_im_to(idx, order, &local, &local);
        }

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_copy_to(arr, res);

    if (st != OTI_OK){
        return st;
    }

    trc     = oarrss_trc_order(res);
    k       = oarrss_nbases(res);
    r_bases = oarrss_bases(res);
    size    = oarrss_size(res);
    d       = oarrss_data(res);

    if (order == 0 || order > trc || size == 0){
        return OTI_OK;
    }

    if (sshelp_global_unrank(idx, order, g) != SSHELP_OK){
        return OTI_OK;
    }

    for (i = 0; i < order; i++){

        if (!oarrss_base_search(g[i], r_bases, k, &gl[i])){

            all_active = 0;
            break;

        }

    }

    if (!all_active){
        return OTI_OK;
    }

    for (q = order; q <= trc; q++){

        ndir_t Nq = sshelp_ndir_order(k, q), jj;
        bases_t* dirs = (bases_t*)malloc((size_t)Nq * q * sizeof(bases_t) + 1);

        if (dirs == NULL){
            return OTI_ERR_MEMORY;
        }

        sshelp_local_dirs(k, q, dirs);

        for (jj = 0; jj < Nq; jj++){

            if (oarrss_submultiset(gl, order, &dirs[(size_t)jj * q], q)){

                coeff_t* blk = d + oarrss_block_index(k, q, jj) * size;
                memset(blk, 0, (size_t)size * sizeof(coeff_t));

            }

        }

        free(dirs);

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_truncate_order_to(ord_t order, const oarrss_t* arr, oarrss_t* res){

    bases_t k;
    ord_t trc, act;
    uint64_t size, off, nblocks;
    coeff_t* d;
    oarrss_shape_t Sr;
    int st;

    if (arr == NULL || res == NULL
        || oarrss_check_kind(arr) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_compact_layout(arr) == OARRSS_LAYOUT_NONE || !oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_copy_to(arr, &local);

        if (st == OTI_OK){
            st = oarrss_truncate_order_to(order, &local, &local);
        }

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_copy_to(arr, res);

    if (st != OTI_OK){
        return st;
    }

    k    = oarrss_nbases(res);
    trc  = oarrss_trc_order(res);
    act  = oarrss_act_order(res);
    size = oarrss_size(res);
    d    = oarrss_data(res);

    // Order 0 removes everything, the real part included; the truncation order is kept.
    if (order == 0){

        Sr = oarrss_shape_of(res);

        if (size > 0){
            memset(d, 0, (size_t)size * sizeof(coeff_t));
        }

        st = oarrss_relayout(res, 0, 0, 0, NULL, trc);

        if (st != OTI_OK){
            return st;
        }

        oarrss_set_layout_s(res, 1, &Sr);
        oarrss_set_act_order(res, 0);
        return OTI_OK;

    }

    if (order > trc){
        return OTI_OK;
    }

    off     = oarrss_block_index(k, order, 0);
    nblocks = 1 + (uint64_t)sshelp_ndir_total(k, trc);

    if (nblocks > off && size > 0){
        memset(d + off * size, 0, (size_t)((nblocks - off) * size) * sizeof(coeff_t));
    }

    oarrss_set_act_order(res, (act < order - 1) ? act : (ord_t)(order - 1));

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_get_order_im_to(ord_t order, const oarrss_t* arr, oarrss_t* res){

    bases_t k;
    ord_t trc, p;
    uint64_t size;
    coeff_t* d;
    int st;

    if (arr == NULL || res == NULL
        || oarrss_check_kind(arr) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_compact_layout(arr) == OARRSS_LAYOUT_NONE || !oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_copy_to(arr, &local);

        if (st == OTI_OK){
            st = oarrss_get_order_im_to(order, &local, &local);
        }

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_copy_to(arr, res);

    if (st != OTI_OK){
        return st;
    }

    k    = oarrss_nbases(res);
    trc  = oarrss_trc_order(res);
    size = oarrss_size(res);
    d    = oarrss_data(res);

    if (size > 0){

        if (order != 0){
            memset(d, 0, (size_t)size * sizeof(coeff_t));
        }

        for (p = 1; p <= trc; p++){

            if (p == order){
                continue;
            }

            {
                ndir_t Np = sshelp_ndir_order(k, p);
                uint64_t off = oarrss_block_index(k, p, 0) * size;
                uint64_t len = (uint64_t)Np * size;

                memset(d + off, 0, (size_t)len * sizeof(coeff_t));

            }

        }

    }

    oarrss_set_act_order(res, (order <= trc) ? order : trc);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether n reals starting at blk are all zero.
static int oarrss_block_is_zero(const coeff_t* blk, uint64_t n){

    uint64_t e;

    for (e = 0; e < n; e++){

        if (blk[e] != 0.0){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Highest order at or below `start` holding a nonzero block in a compact buffer of `size` elems.
static ord_t oarrss_scan_act_order_buf(const coeff_t* d, bases_t k, uint64_t size, ord_t start){

    ord_t p;

    if (size == 0 || k == 0){
        return 0;
    }

    for (p = start; p >= 1; p--){

        ndir_t Np = sshelp_ndir_order(k, p);
        uint64_t off = oarrss_block_index(k, p, 0) * size;
        uint64_t n = (uint64_t)Np * size;

        if (!oarrss_block_is_zero(d + off, n)){
            return p;
        }

    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_compact_to(const oarrss_t* arr, oarrss_t* res){

    bases_t k, nu = 0, u_idx;
    const bases_t* abases;
    ord_t trc, act, p, new_act;
    uint64_t size, nblocks_new;
    oarrss_shape_t S;
    int32_t src_layout;
    const coeff_t* ad;
    uint8_t* keep = NULL;
    bases_t* keep_old_local = NULL;
    bases_t* new_bases = NULL;
    size_t need_bytes = 0;
    coeff_t* scratch = NULL;
    int st = OTI_OK;

    if (arr == NULL || res == NULL
        || oarrss_check_kind(arr) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    k          = oarrss_nbases(arr);
    abases     = oarrss_bases(arr);
    trc        = oarrss_trc_order(arr);
    act        = oarrss_act_order(arr);
    size       = oarrss_size(arr);
    S          = oarrss_shape_of(arr);
    src_layout = oarrss_compact_layout(arr);
    ad         = oarrss_data(arr);

    if (k == 0){
        return oarrss_copy_to(arr, res);
    }

    // In-place compaction on a view or shared root would change its layout (contracts 7.2).
    if (res == arr && (oarrss_is_any_view(res) || (oarr_owns(res) && !oarrss_sole(res)))){
        return OTI_ERR_BUSY;
    }

    if (src_layout == OARRSS_LAYOUT_NONE){

        oarrss_t packed;

        oarrss_init_empty(&packed);
        S.layout = ND_LAYOUT_F;
        st       = oarrss_pack(arr, &S, &packed);

        if (st == OTI_OK){
            st = oarrss_compact_to(&packed, res);
        }

        oarrss_free(&packed);
        return st;

    }

    keep = (uint8_t*)calloc(k, sizeof(uint8_t));

    if (keep == NULL){
        return OTI_ERR_MEMORY;
    }

    for (u_idx = 0; u_idx < k; u_idx++){

        int used = 0;

        for (p = 1; p <= trc && !used; p++){

            ndir_t Np = sshelp_ndir_order(k, p), jj;
            bases_t* dirs = (bases_t*)malloc((size_t)Np * p * sizeof(bases_t) + 1);

            if (dirs == NULL){
                free(keep);
                return OTI_ERR_MEMORY;
            }

            sshelp_local_dirs(k, p, dirs);

            for (jj = 0; jj < Np; jj++){

                ord_t d;
                int contains = 0;

                for (d = 0; d < p; d++){

                    if (dirs[(size_t)jj * p + d] == u_idx){
                        contains = 1;
                        break;
                    }

                }

                if (contains){

                    const coeff_t* blk = ad + oarrss_block_index(k, p, jj) * size;

                    if (!oarrss_block_is_zero(blk, size)){
                        used = 1;
                        break;
                    }

                }

            }

            free(dirs);

        }

        if (used){
            keep[u_idx] = 1;
            nu++;
        }

    }

    if (nu == k){
        free(keep);
        if (res == arr){
            oarrss_set_act_order(res, oarrss_scan_act_order_buf(ad, k, size, act));
            return OTI_OK;
        }
        return oarrss_copy_to(arr, res);
    }

    // In-place compaction on a view or shared root would change its layout (contracts 7.2).
    if (res == arr){

        if (oarrss_is_any_view(res)){
            free(keep);
            return OTI_ERR_BUSY;
        }

        if (oarr_owns(res) && !oarrss_sole(res)){
            free(keep);
            return OTI_ERR_BUSY;
        }

    }

    keep_old_local = (bases_t*)malloc((size_t)nu * sizeof(bases_t) + 1);
    new_bases      = (bases_t*)malloc((size_t)nu * sizeof(bases_t) + 1);

    if (keep_old_local == NULL || new_bases == NULL){
        free(keep);
        free(keep_old_local);
        free(new_bases);
        return OTI_ERR_MEMORY;
    }

    {
        bases_t w = 0;

        for (u_idx = 0; u_idx < k; u_idx++){

            if (keep[u_idx]){
                keep_old_local[w] = u_idx;
                new_bases[w]      = abases[u_idx];
                w++;
            }

        }

    }

    free(keep);
    keep = NULL;

    st = oarrss_databytes(nu, trc, size, &need_bytes);

    if (st != OTI_OK){
        free(keep_old_local);
        free(new_bases);
        return st;
    }

    scratch = (coeff_t*)malloc(need_bytes + 1);

    if (scratch == NULL){
        free(keep_old_local);
        free(new_bases);
        return OTI_ERR_MEMORY;
    }

    if (size > 0){
        memcpy(scratch, ad, (size_t)size * sizeof(coeff_t));
    }

    for (p = 1; p <= trc && size > 0; p++){

        ndir_t Np_new = sshelp_ndir_order(nu, p);

        if (Np_new == 0){
            continue;
        }

        {
            sshelp_rank_tab_t tab = {NULL, 0, 0};
            ndir_t* map = (ndir_t*)malloc((size_t)Np_new * sizeof(ndir_t));
            bases_t* u = (bases_t*)malloc((size_t)p * sizeof(bases_t) + 1);
            ndir_t jj;

            if (map == NULL || u == NULL || sshelp_rank_tab_init(&tab, k, trc) != SSHELP_OK){
                sshelp_rank_tab_free(&tab);
                free(map);
                free(u);
                free(scratch);
                free(keep_old_local);
                free(new_bases);
                return OTI_ERR_MEMORY;
            }

            sshelp_remap_order(nu, keep_old_local, p, &tab, map, u);

            for (jj = 0; jj < Np_new; jj++){

                const coeff_t* src = ad + oarrss_block_index(k, p, map[jj]) * size;
                coeff_t* dst = scratch + oarrss_block_index(nu, p, jj) * size;

                memcpy(dst, src, (size_t)size * sizeof(coeff_t));

            }

            sshelp_rank_tab_free(&tab);
            free(map);
            free(u);

        }

    }

    nblocks_new = 1 + (uint64_t)sshelp_ndir_total(nu, trc);
    new_act     = oarrss_scan_act_order_buf(scratch, nu, size, act);
    S.layout    = src_layout;

    if (res == arr && oarr_owns(res)){

        st = oti_meta_layout_begin(res->meta, res->blocks.buf);

        if (st == OTI_OK){

            if (need_bytes > 0){
                memcpy(oarrss_data(res), scratch, need_bytes);
            }

            st = oti_meta_relayout(res->meta, (int32_t)trc, (int32_t)nu, new_bases);
            oti_meta_layout_end(res->meta, res->blocks.buf);

        }

        if (st == OTI_OK){
            oarrss_set_layout_s(res, nblocks_new, &S);
            oarrss_set_act_order(res, new_act);
        }

    } else if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_result_shape_s(&local, new_bases, nu, &S, trc, NULL);

        if (st == OTI_OK){
            if (need_bytes > 0){
                memcpy(oarrss_data(&local), scratch, need_bytes);
            }
            oarrss_set_act_order(&local, new_act);
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

    } else {

        st = oarrss_result_shape_s(res, new_bases, nu, &S, trc, NULL);

        if (st == OTI_OK){
            if (need_bytes > 0){
                memcpy(oarrss_data(res), scratch, need_bytes);
            }
            oarrss_set_act_order(res, new_act);
        }

    }

    free(scratch);
    free(keep_old_local);
    free(new_bases);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     N-D ARRAYS (8)     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarrss_zeros_nd_to(const bases_t* bases, bases_t k, int32_t ndim, const int64_t* shape,
                       int32_t layout, ord_t trc_order, oarrss_t* res){

    oarrss_shape_t S;
    size_t nreals = 0;
    int32_t d;
    int status;

    if (res == NULL || ndim < 0 || (ndim > 0 && shape == NULL)
        || (layout != ND_LAYOUT_F && layout != ND_LAYOUT_C)){
        return OTI_ERR_ARGUMENT;
    }

    if (ndim > OARRSS_MAX_SDIM){
        return OTI_ERR_SIZE;
    }

    S.sdim   = ndim;
    S.layout = layout;

    for (d = 0; d < ndim; d++){

        if (shape[d] < 0){
            return OTI_ERR_SIZE;
        }

        S.ext[d] = (uint64_t)shape[d];

    }

    status = oarrss_result_shape_s(res, bases, k, &S, trc_order, &nreals);

    if (status != OTI_OK){
        return status;
    }

    if (nreals > 0){
        memset(oarrss_data(res), 0, nreals * sizeof(coeff_t));
    }

    oarrss_set_act_order(res, 0);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrss_t* res){

    ndarr_t real;
    int status;

    if (data == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (data->dtype != OTI_F64){
        return OTI_ERR_DTYPE;
    }

    status = oarrss_zeros_nd_to(NULL, 0, data->ndim, data->shape, layout, trc_order, res);

    if (status != OTI_OK || oarrss_size(res) == 0){
        return status;
    }

    oarrss_block_range(res, 0, 1, &real);
    status = nd_assign(NULL, data, &real);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Offset (in reals from element 0 of a block) of element `index` of `a`.
static int oarrss_elem_offset(const oarrss_t* a, int32_t n, const int64_t* index, int64_t* off){

    int64_t o = 0, i;
    int32_t d;

    if (n != oarrss_ndim(a) || (n > 0 && index == NULL)){
        return OTI_ERR_INDEX;
    }

    for (d = 0; d < n; d++){

        i = index[d];

        if (i < 0){
            i += oarrss_shape(a, d);
        }

        if (i < 0 || i >= oarrss_shape(a, d)){
            return OTI_ERR_INDEX;
        }

        o += i * a->blocks.strides[1 + d];

    }

    *off = o;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_get_elem_to(const oarrss_t* arr, int32_t n, const int64_t* index, ssotinum_t* res){

    int64_t off, bs;
    bases_t k;
    ord_t trc, p;
    const coeff_t* d;
    int status;

    if (arr == NULL || res == NULL || arr->meta == NULL){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_elem_offset(arr, n, index, &off);

    if (status != OTI_OK){
        return status;
    }

    k   = oarrss_nbases(arr);
    trc = oarrss_trc_order(arr);
    status = ssoti_reserve(res, k, trc);

    if (status != OTI_OK){
        return status;
    }

    if (k > 0){
        memcpy(res->p_bases, oarrss_bases(arr), (size_t)k * sizeof(bases_t));
    }

    d  = oarrss_data(arr) + off;
    bs = oarrss_bstride(arr);

    res->re = d[0];

    for (p = 1; p <= trc; p++){

        ndir_t np  = sshelp_ndir_order(k, p);
        ndir_t off_p = sshelp_order_offset(k, p);
        ndir_t idx;

        for (idx = 0; idx < np; idx++){
            res->p_im[off_p + idx] = d[(int64_t)(1 + off_p + idx) * bs];
        }

    }

    res->nbases    = k;
    res->trc_order = trc;
    res->act_order = oarrss_act_order(arr);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_view_matrix(const oarrss_t* arr, uint64_t nrows, uint64_t ncols, oarrss_t* view){

    uint64_t size = 0;
    oarrss_shape_t S = oarrss_shape2(nrows, ncols, ND_LAYOUT_F);

    if (arr == NULL || view == NULL || (view == arr && oarr_owns(arr))){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_shape_size_s(&S, &size) != OTI_OK || size != oarrss_size(arr)
        || !oarrss_canon(arr)
        || oarrss_layout_ok((uint64_t)arr->blocks.shape[0], &S) != OTI_OK){
        return OTI_ERR_SIZE;
    }

    view->blocks.data     = arr->blocks.data;
    view->blocks.dtype    = OTI_F64;
    view->blocks.reserved = 0;
    view->blocks.buf      = arr->blocks.buf;
    view->blocks.flags    = arr->blocks.flags & ND_WRITEABLE;
    view->meta            = arr->meta;
    view->cap             = 0;
    view->flags           = 0;

    oarrss_set_layout_s(view, (uint64_t)arr->blocks.shape[0], &S);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Writes `num` into element offset `off` of `dst` (whose layout already holds num's: OTI_ERR_ARGUMENT
// if a base is missing). Directions are mapped local to local through base positions, never through a
// global index, which does not fit in 64 bits for large labels. On error the element is unchanged.
static int oarrss_put_elem(oarrss_t* dst, int64_t off, const ssotinum_t* num){

    bases_t kd = oarrss_nbases(dst), kn = num->nbases, i, j;
    const bases_t* abases = oarrss_bases(dst);
    ord_t trc = oarrss_trc_order(dst), p, q, top;
    uint64_t b, nb = 1 + (uint64_t)sshelp_ndir_total(kd, trc);
    int64_t bs = oarrss_bstride(dst);
    coeff_t* d = oarrss_data(dst) + off;
    bases_t* pos = NULL;
    sshelp_rank_tab_t tab = {NULL, 0, 0};
    bases_t u[256], v[256];
    ndir_t idx;
    int leading, status;

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;

    if (top > trc){
        top = trc;
    }

    // Leading set: every direction keeps its local index (prefix property).
    leading = (kn == 0 || top == 0
               || (kn <= kd && memcmp(num->p_bases, abases, (size_t)kn * sizeof(bases_t)) == 0));

    // Everything that can fail comes before the first write.
    if (!leading){

        sshelp_ws_t* ws = ssoti_ws();

        status = ssoti_ws_need(ws, 0, 0, kn);

        if (status != OTI_OK){
            return status;
        }

        pos = ws->p_bases;

        for (i = 0, j = 0; i < kn; i++, j++){

            while (j < kd && abases[j] < num->p_bases[i]){
                j++;
            }

            if (j == kd || abases[j] != num->p_bases[i]){
                return OTI_ERR_ARGUMENT;
            }

            pos[i] = j;

        }

        if (sshelp_rank_tab_init(&tab, kd, top) != SSHELP_OK){
            return OTI_ERR_MEMORY;
        }

    }

    for (b = 1; b < nb; b++){
        d[(int64_t)b * bs] = 0.0;
    }

    d[0] = num->re;

    for (p = 1; p <= top && kn > 0; p++){

        ndir_t np = sshelp_ndir_order(kn, p);
        const coeff_t* S = num->p_im + sshelp_order_offset(kn, p);
        coeff_t* D = d + (int64_t)oarrss_block_index(kd, p, 0) * bs;

        if (leading){

            for (idx = 0; idx < np; idx++){
                D[(int64_t)idx * bs] = S[idx];
            }

            continue;

        }

        for (q = 0; q < p; q++){
            u[q] = 0;
        }

        for (idx = 0; idx < np; idx++){

            for (q = 0; q < p; q++){
                v[q] = pos[u[q]];
            }

            D[(int64_t)sshelp_rank(v, p, &tab) * bs] = S[idx];
            sshelp_next_dir(u, p, kn);

        }

    }

    sshelp_rank_tab_free(&tab);
    oarrss_raise_act(dst, top);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_from_ssoti_to(const ssotinum_t* num, oarrss_t* res){

    int status;

    if (num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_zeros_nd_to(num->p_bases, num->nbases, 0, NULL, ND_LAYOUT_F,
                                num->trc_order, res);

    if (status == OTI_OK){

        status = oarrss_put_elem(res, 0, num);

        if (status != OTI_OK){
            oarrss_free(res);
        }

    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_grow_layout(oarrss_t* arr, const bases_t* bases, bases_t k, ord_t trc_order){

    sshelp_ws_t* ws = ssoti_ws();
    bases_t *p_union, *p_pos, nu, kold;
    ord_t t0, new_trc, p, top;
    uint64_t m, nblocks_new, nused_old;
    size_t nb, need_reals = 0, have_reals = 0;
    oarrss_shape_t S;
    coeff_t* scratch = NULL;
    int st;

    if (arr == NULL || oarrss_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    st = oarrss_check_labels(bases, k);

    if (st != OTI_OK){
        return st;
    }

    st = oarrss_check_order(trc_order);

    if (st != OTI_OK){
        return st;
    }

    kold    = oarrss_nbases(arr);
    t0      = oarrss_trc_order(arr);
    new_trc = (trc_order > t0) ? trc_order : t0;

    if (k == 0 && new_trc == t0 && (oarr_owns(arr) || oarrss_is_any_view(arr))){
        return OTI_OK;
    }

    nb = (size_t)kold + (size_t)k;
    st = ssoti_ws_need(ws, 0, 0, 2 * nb + 1);

    if (st != OTI_OK){
        return st;
    }

    p_union = ws->p_bases;
    p_pos   = ws->p_bases + nb;
    nu      = sshelp_union_bases(oarrss_bases(arr), kold, bases, k, p_union, p_pos, NULL);

    if (nu == kold && new_trc == t0 && (oarr_owns(arr) || oarrss_is_any_view(arr))){
        return OTI_OK;
    }

    if (!oarrss_res_writeable(arr)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_is_any_view(arr)){
        return OTI_ERR_BUSY;
    }

    S = oarrss_shape_of(arr);
    st = oarrss_layout_size(nu, new_trc, &S, oarr_owns(arr), &nblocks_new, &m, &need_reals);

    if (st != OTI_OK){
        return st;
    }

    if (!oarr_owns(arr)){

        st = oarrss_new_owned(arr, need_reals, nu, p_union, nu, new_trc, 1);

        if (st != OTI_OK){
            return st;
        }

        oarrss_set_layout_s(arr, nblocks_new, &S);
        oarrss_set_act_order(arr, 0);
        return OTI_OK;

    }

    // Prepare remap scratch before starting the transaction so an OOM leaves arr untouched.
    if (m > 0 && nu > kold && !sshelp_is_leading(p_pos, kold)){

        size_t need_bytes = need_reals * sizeof(coeff_t);

        scratch = (coeff_t*)malloc(need_bytes);

        if (scratch == NULL){
            return OTI_ERR_MEMORY;
        }

        st = oarrss_kernel_expand(arr, p_pos, nu, new_trc, scratch);

        if (st != OTI_OK){
            free(scratch);
            return st;
        }

    }

    st = oti_meta_layout_begin(arr->meta, arr->blocks.buf);

    if (st != OTI_OK){
        free(scratch);
        return st;
    }

    have_reals = nd_buffer_nbytes(arr->blocks.buf) / sizeof(coeff_t);
    nused_old  = (1 + (uint64_t)sshelp_ndir_total(kold, t0)) * m;

    if (need_reals > have_reals){

        if (need_reals > (size_t)INT64_MAX / sizeof(coeff_t)
            || nused_old > (uint64_t)INT64_MAX / sizeof(coeff_t)){
            st = OTI_ERR_MEMORY;
        } else {
            st = nd_grow_locked(NULL, &arr->blocks, (int64_t)(need_reals * sizeof(coeff_t)),
                                (int64_t)(nused_old * sizeof(coeff_t)));
        }

        if (st != OTI_OK){
            oti_meta_layout_end(arr->meta, arr->blocks.buf);
            free(scratch);
            return st;
        }

    }

    if (m > 0){

        coeff_t* d = oarrss_data(arr);

        if (scratch != NULL){

            memcpy(d, scratch, need_reals * sizeof(coeff_t));

        } else if (nu == kold){

            if (need_reals > (size_t)nused_old){
                memset(d + nused_old, 0, (need_reals - (size_t)nused_old) * sizeof(coeff_t));
            }

        } else {

            // Leading prefix: zero-extend in place, highest order first.
            top = (oarrss_act_order(arr) < t0) ? oarrss_act_order(arr) : t0;

            for (p = new_trc; p > t0; p--){
                ndir_t off_new = sshelp_order_offset(nu, p), n_new = sshelp_ndir_order(nu, p);
                if (n_new > 0){
                    memset(d + (1 + (uint64_t)off_new) * m, 0,
                           (size_t)n_new * (size_t)m * sizeof(coeff_t));
                }
            }

            for (p = t0; p >= 1; p--){

                ndir_t off_old = sshelp_order_offset(kold, p), n_old = sshelp_ndir_order(kold, p);
                ndir_t off_new = sshelp_order_offset(nu, p),   n_new = sshelp_ndir_order(nu, p);

                if (p > top){
                    n_old = 0;
                }

                if (n_old > 0){
                    memmove(d + (1 + (uint64_t)off_new) * m, d + (1 + (uint64_t)off_old) * m,
                            (size_t)n_old * (size_t)m * sizeof(coeff_t));
                }

                if (n_new > n_old){
                    memset(d + (1 + (uint64_t)off_new + (uint64_t)n_old) * m, 0,
                           (size_t)(n_new - n_old) * (size_t)m * sizeof(coeff_t));
                }

            }

        }

    }

    st = oti_meta_relayout(arr->meta, (int32_t)new_trc, (int32_t)nu, p_union);
    oti_meta_layout_end(arr->meta, arr->blocks.buf);
    free(scratch);

    if (st != OTI_OK){
        return st;
    }

    if (need_reals > have_reals || new_trc > t0){
        arr->cap = nu;
    } else if (nu > arr->cap){
        arr->cap = nu;
    }

    oarrss_set_layout_s(arr, nblocks_new, &S);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Grows `dst` to contain bases[0..k-1] and trc_order when not already fitting (OTI_ERR_BUSY on views).
static int oarrss_assign_grow(oarrss_t* dst, const bases_t* bases, bases_t k, ord_t trc){

    if (oti_meta_fits(dst->meta, (int32_t)trc, (int32_t)k, bases)){
        return OTI_OK;
    }

    if (oarrss_is_any_view(dst)){
        return OTI_ERR_BUSY;
    }

    return oarrss_grow_layout(dst, bases, k, trc);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_assign_to(const oarrss_t* src, oarrss_t* dst){

    bases_t ks, kd;
    ord_t ts, td, as, p;
    oarrss_t snap;
    oarrss_shape_t S;
    ndarr_t sd, dd;
    sshelp_ws_t* ws = ssoti_ws();
    bases_t *p_u, *pos_s;
    sshelp_rank_tab_t tab = {NULL, 0, 0};
    int status;

    if (src == NULL || dst == NULL || dst->meta == NULL
        || oarrss_check_kind(src) != OTI_OK || oarrss_check_kind(dst) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (src == dst){
        return OTI_OK;
    }

    oarrss_init_empty(&snap);
    ks = oarrss_nbases(src);
    ts = oarrss_trc_order(src);
    S  = oarrss_shape_of(dst);

    status = oarrss_bcast_blocks(src, 0, 1, &S, &sd);

    if (status != OTI_OK){
        return status;
    }

    status = oarrss_assign_grow(dst, oarrss_bases(src), ks, ts);

    if (status != OTI_OK){
        return status;
    }

    if (oarrss_size(dst) == 0){
        return OTI_OK;
    }

    if (src->blocks.buf != NULL && src->blocks.buf == dst->blocks.buf
        && nd_may_share_memory(&src->blocks, &dst->blocks) != ND_SHARE_NONE){

        oarrss_shape_t Ss = oarrss_shape_f(src);

        status = oarrss_pack(src, &Ss, &snap);

        if (status != OTI_OK){
            return status;
        }

        src = &snap;

    }

    kd = oarrss_nbases(dst);
    td = oarrss_trc_order(dst);
    as = (oarrss_act_order(src) < ts) ? oarrss_act_order(src) : ts;

    if (ks > 0 && as > 0){

        status = ssoti_ws_need(ws, 0, 0, (size_t)kd + 2 * (size_t)ks + 1);

        if (status != OTI_OK){
            oarrss_free(&snap);
            return status;
        }

        p_u   = ws->p_bases;
        pos_s = ws->p_bases + (size_t)kd + (size_t)ks;
        (void)sshelp_union_bases(oarrss_bases(src), ks, oarrss_bases(dst), kd, p_u, pos_s, NULL);

        if (!sshelp_is_leading(pos_s, ks) && sshelp_rank_tab_init(&tab, kd, as) != SSHELP_OK){
            oarrss_free(&snap);
            return OTI_ERR_MEMORY;
        }

    } else {
        pos_s = NULL;
    }

    // Order 0: real block.
    status = oarrss_bcast_blocks(src, 0, 1, &S, &sd);

    if (status == OTI_OK){
        oarrss_block_range(dst, 0, 1, &dd);
        status = nd_assign(NULL, &sd, &dd);
    }

    for (p = 1; p <= td && status == OTI_OK; p++){

        uint64_t Nd = sshelp_ndir_order(kd, p);
        uint64_t Ns = (p > as || ks == 0) ? 0 : sshelp_ndir_order(ks, p);
        uint64_t bd = oarrss_block_index(kd, p, 0);

        if (Nd == 0){
            continue;
        }

        if (Ns == 0){

            oarrss_block_range(dst, bd, Nd, &dd);
            status = nd_fill(NULL, &dd, 0.0);

        } else if (sshelp_is_leading(pos_s, ks)){

            status = oarrss_bcast_blocks(src, oarrss_block_index(ks, p, 0), Ns, &S, &sd);

            if (status == OTI_OK){
                oarrss_block_range(dst, bd, Ns, &dd);
                status = nd_assign(NULL, &sd, &dd);
            }

            if (status == OTI_OK && Nd > Ns){
                oarrss_block_range(dst, bd + Ns, Nd - Ns, &dd);
                status = nd_fill(NULL, &dd, 0.0);
            }

        } else {

            ndir_t* map = (ndir_t*)malloc((size_t)Ns * sizeof(ndir_t));
            bases_t* u = (bases_t*)malloc((size_t)p * sizeof(bases_t) + 1);
            uint64_t bs = oarrss_block_index(ks, p, 0);
            ndir_t j;

            if (map == NULL || u == NULL){
                free(map);
                free(u);
                status = OTI_ERR_MEMORY;
                break;
            }

            oarrss_block_range(dst, bd, Nd, &dd);
            status = nd_fill(NULL, &dd, 0.0);

            if (status == OTI_OK){

                sshelp_remap_order(ks, pos_s, p, &tab, map, u);

                for (j = 0; j < Ns && status == OTI_OK; j++){

                    status = oarrss_bcast_blocks(src, bs + j, 1, &S, &sd);

                    if (status == OTI_OK){
                        oarrss_block_range(dst, bd + map[j], 1, &dd);
                        status = nd_assign(NULL, &sd, &dd);
                    }

                }

            }

            free(map);
            free(u);

        }

    }

    sshelp_rank_tab_free(&tab);
    oarrss_free(&snap);

    if (status != OTI_OK){
        return status;
    }

    oarrss_raise_act(dst, as);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Makes `res` a retained view (OARR_VIEW set, OARR_CANON clear) retaining both buffer and meta.
static int oarrss_view_finish(const oarrss_t* src, const ndarr_t* v, oarrss_t* res){

    oarrss_t r;
    int status;

    oarrss_init_empty(&r);
    status = nd_view_retain(v, &r.blocks);

    if (status != OTI_OK){
        return status;
    }

    r.meta  = oti_meta_retain(src->meta);
    r.cap   = 0;
    r.flags = OARR_VIEW;

    oarrss_free(res);
    *res = r;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Key on the block array with the block axis first: full slice, then the caller's key.
static int oarrss_key_first(int32_t nidx, const nd_index_t* idx, int allow_array, nd_index_t* items,
                            int32_t* n){

    int32_t i;

    if (nidx < 0 || (nidx > 0 && idx == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    if (nidx > OARRSS_MAX_KEY){
        return OTI_ERR_INDEX;
    }

    items[0].kind  = ND_IDX_SLICE;
    items[0].has   = 0;
    items[0].start = 0;
    items[0].stop  = 0;
    items[0].step  = 0;
    items[0].arr   = NULL;

    for (i = 0; i < nidx; i++){

        if (idx[i].kind == ND_IDX_ARRAY && !allow_array){
            return OTI_ERR_ARGUMENT;
        }

        items[1 + i] = idx[i];

    }

    *n = nidx + 1;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Key on the block array with the block axis last ((*S, nblocks)).
static int oarrss_key_last(int32_t nidx, const nd_index_t* idx, nd_index_t* items, int32_t* n){

    int32_t i, k = 0, ellipsis = 0;

    if (nidx < 0 || (nidx > 0 && idx == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    if (nidx > OARRSS_MAX_KEY){
        return OTI_ERR_INDEX;
    }

    for (i = 0; i < nidx; i++){
        ellipsis |= (idx[i].kind == ND_IDX_ELLIPSIS);
        items[k++] = idx[i];
    }

    if (!ellipsis){
        items[k].kind  = ND_IDX_ELLIPSIS;
        items[k].has   = 0;
        items[k].start = 0;
        items[k].stop  = 0;
        items[k].step  = 0;
        items[k].arr   = NULL;
        k++;
    }

    items[k].kind  = ND_IDX_SLICE;
    items[k].has   = 0;
    items[k].start = 0;
    items[k].stop  = 0;
    items[k].step  = 0;
    items[k].arr   = NULL;

    *n = k + 1;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Temporary descriptor of `a->blocks` with axis 0 moved last: (*S, nblocks).
static int oarrss_blocks_last(const oarrss_t* a, ndarr_t* out){

    int32_t perm[OTI_ND_MAXDIM], d, sdim = oarrss_ndim(a);

    for (d = 0; d < sdim; d++){
        perm[d] = 1 + d;
    }

    perm[sdim] = 0;
    nd_init_empty(out);

    return nd_view_transpose(&a->blocks, sdim + 1, perm, out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_view_index(const oarrss_t* src, int32_t nidx, const nd_index_t* idx, oarrss_t* res){

    nd_index_t items[OARRSS_MAX_KEY + 1];
    ndarr_t v;
    int32_t n;
    int status;

    if (src == NULL || res == NULL || src->meta == NULL){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_key_first(nidx, idx, 0, items, &n);

    if (status != OTI_OK){
        return status;
    }

    nd_init_empty(&v);
    status = nd_view_index(&src->blocks, n, items, &v);

    return (status != OTI_OK) ? status : oarrss_view_finish(src, &v, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_view_transpose(const oarrss_t* src, int32_t naxes, const int32_t* axes, oarrss_t* res){

    int32_t perm[OTI_ND_MAXDIM], d, a, sdim;
    ndarr_t v;
    int status;

    if (src == NULL || res == NULL || src->meta == NULL){
        return OTI_ERR_ARGUMENT;
    }

    sdim    = oarrss_ndim(src);
    perm[0] = 0;

    if (axes == NULL){

        if (naxes != 0){
            return OTI_ERR_ARGUMENT;
        }

        for (d = 0; d < sdim; d++){
            perm[1 + d] = sdim - d;
        }

    } else {

        if (naxes != sdim){
            return OTI_ERR_ARGUMENT;
        }

        for (d = 0; d < sdim; d++){

            a = (axes[d] < 0) ? axes[d] + sdim : axes[d];

            if (a < 0 || a >= sdim){
                return OTI_ERR_INDEX;
            }

            perm[1 + d] = 1 + a;

        }

    }

    nd_init_empty(&v);
    status = nd_view_transpose(&src->blocks, sdim + 1, perm, &v);

    return (status != OTI_OK) ? status : oarrss_view_finish(src, &v, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Resolves reshape target shape (one -1 allowed) into (nblocks, *shape).
static int oarrss_reshape_shape(const oarrss_t* src, int32_t ndim, const int64_t* shape,
                                int64_t* full){

    int64_t known = 1, nz, size = (int64_t)oarrss_size(src);
    int32_t d, free_axis = -1;

    if (ndim < 0 || ndim > OARRSS_MAX_SDIM || (ndim > 0 && shape == NULL)){
        return OTI_ERR_SIZE;
    }

    full[0] = src->blocks.shape[0];
    nz      = (full[0] > 0) ? full[0] : 1;

    for (d = 0; d < ndim; d++){

        if (shape[d] == -1){

            if (free_axis >= 0){
                return OTI_ERR_ARGUMENT;
            }

            free_axis = d;

        } else if (shape[d] < 0){
            return OTI_ERR_SIZE;
        } else if (shape[d] > 0){

            if (nz > (INT64_MAX / (int64_t)sizeof(coeff_t)) / shape[d]){
                return OTI_ERR_SIZE;
            }

            nz    *= shape[d];
            known *= shape[d];

        } else {
            known = 0;
        }

        full[1 + d] = shape[d];

    }

    if (free_axis >= 0){

        if (known == 0 || size % known != 0){
            return OTI_ERR_SIZE;
        }

        full[1 + free_axis] = size / known;
        known = size;

    }

    return (known == size) ? OTI_OK : OTI_ERR_SIZE;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_view_reshape(const oarrss_t* src, int32_t ndim, const int64_t* shape, int32_t layout,
                        oarrss_t* res){

    int64_t full[OTI_ND_MAXDIM];
    ndarr_t v;
    int status;

    if (src == NULL || res == NULL || src->meta == NULL
        || (layout != ND_LAYOUT_C && layout != ND_LAYOUT_F)){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_reshape_shape(src, ndim, shape, full);

    if (status != OTI_OK){
        return status;
    }

    nd_init_empty(&v);
    status = nd_view_reshape(&src->blocks, ndim + 1, full, layout, &v);

    return (status != OTI_OK) ? status : oarrss_view_finish(src, &v, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_reshape_copy_to(const oarrss_t* src, int32_t ndim, const int64_t* shape, int32_t layout,
                           oarrss_t* res){

    int64_t full[OTI_ND_MAXDIM];
    oarrss_shape_t S, S2;
    oarrss_t r;
    int32_t d;
    int status;

    if (src == NULL || res == NULL || src->meta == NULL
        || (layout != ND_LAYOUT_C && layout != ND_LAYOUT_F)){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    status = oarrss_reshape_shape(src, ndim, shape, full);

    if (status != OTI_OK){
        return status;
    }

    oarrss_init_empty(&r);
    S        = oarrss_shape_of(src);
    S.layout = layout;
    status   = oarrss_pack(src, &S, &r);

    if (status != OTI_OK){
        return status;
    }

    S2.sdim   = ndim;
    S2.layout = layout;

    for (d = 0; d < ndim; d++){
        S2.ext[d] = (uint64_t)full[1 + d];
    }

    oarrss_set_layout_s(&r, (uint64_t)r.blocks.shape[0], &S2);

    return oarrss_store(&r, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_reshape_root(oarrss_t* arr, int32_t ndim, const int64_t* shape){

    int64_t full[OTI_ND_MAXDIM];
    oarrss_shape_t S;
    int32_t d;
    int status;

    if (arr == NULL || !oarr_owns(arr)){
        return OTI_ERR_ARGUMENT;
    }

    status = oarrss_reshape_shape(arr, ndim, shape, full);

    if (status != OTI_OK){
        return status;
    }

    if (ndim == oarrss_ndim(arr)){

        int same = 1;

        for (d = 0; d < ndim; d++){

            if (full[1 + d] != oarrss_shape(arr, d)){
                same = 0;
                break;
            }

        }

        if (same){
            return OTI_OK;
        }

    }

    // Check OTI_ERR_BUSY (shared/exported root) before OTI_ERR_LAYOUT (non-F-compact).
    if (!oarrss_sole(arr)){
        return OTI_ERR_BUSY;
    }

    if (!oarrss_canon(arr)){
        return OTI_ERR_LAYOUT;
    }

    S.sdim   = ndim;
    S.layout = ND_LAYOUT_F;

    for (d = 0; d < ndim; d++){
        S.ext[d] = (uint64_t)full[1 + d];
    }

    oarrss_set_layout_s(arr, (uint64_t)arr->blocks.shape[0], &S);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_index_get_to(const oarrss_t* src, int32_t nidx, const nd_index_t* idx, oarrss_t* res){

    nd_index_t items[OARRSS_MAX_KEY + 2];
    int32_t perm[OTI_ND_MAXDIM], n, d, sdim;
    ndarr_t last, got;
    oarrss_t wrap, r;
    oarrss_shape_t S;
    int status;

    if (src == NULL || res == NULL || src->meta == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    oarrss_init_empty(&wrap);
    oarrss_init_empty(&r);

    status = oarrss_key_last(nidx, idx, items, &n);

    if (status == OTI_OK){
        status = oarrss_blocks_last(src, &last);
    }

    if (status != OTI_OK){
        return status;
    }

    nd_init_empty(&got);
    status = nd_index_get(NULL, &last, n, items, &got);

    if (status != OTI_OK){
        return status;
    }

    sdim    = got.ndim - 1;
    perm[0] = sdim;

    for (d = 0; d < sdim; d++){
        perm[1 + d] = d;
    }

    status = nd_view_transpose(&got, sdim + 1, perm, &wrap.blocks);

    if (status == OTI_OK){
        wrap.meta = src->meta;
        S         = oarrss_shape_f(&wrap);
        status    = oarrss_pack(&wrap, &S, &r);
    }

    nd_release(&got);

    if (status != OTI_OK){
        return status;
    }

    return oarrss_store(&r, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_key_advanced(int32_t nidx, const nd_index_t* idx){

    int32_t i;

    for (i = 0; i < nidx; i++){

        if (idx[i].kind == ND_IDX_ARRAY){
            return 1;
        }

    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Validates an OTI_I64 index array's values against [0, extent) without modifying dst.
static int oarrss_check_i64_bounds(const ndarr_t* a, int64_t extent){

    int64_t idx[OTI_ND_MAXDIM];
    int64_t n = nd_size(a), i;
    int32_t d, nd = a->ndim;

    if (n == 0){
        return OTI_OK;
    }

    if (nd == 0){
        int64_t v = *(const int64_t*)a->data;
        if (v < 0){
            v += extent;
        }
        return (v < 0 || v >= extent) ? OTI_ERR_INDEX : OTI_OK;
    }

    for (d = 0; d < nd; d++){
        idx[d] = 0;
    }

    for (i = 0; i < n; i++){
        int64_t off = 0, v;
        for (d = 0; d < nd; d++){
            off += idx[d] * a->strides[d];
        }
        v = ((const int64_t*)a->data)[off];
        if (v < 0){
            v += extent;
        }
        if (v < 0 || v >= extent){
            return OTI_ERR_INDEX;
        }
        for (d = nd - 1; d >= 0; d--){
            if (++idx[d] < a->shape[d]){
                break;
            }
            idx[d] = 0;
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Counts nonzero elements of an OTI_U8 mask (rank >= 1).
static int64_t oarrss_mask_nnz(const ndarr_t* m){

    int64_t idx[OTI_ND_MAXDIM];
    int64_t n = nd_size(m), i, nnz = 0;
    int32_t d, nd = m->ndim;

    if (n == 0){
        return 0;
    }

    for (d = 0; d < nd; d++){
        idx[d] = 0;
    }

    for (i = 0; i < n; i++){
        int64_t off = 0;
        for (d = 0; d < nd; d++){
            off += idx[d] * m->strides[d];
        }
        if (((const uint8_t*)m->data)[off] != 0){
            nnz++;
        }
        for (d = nd - 1; d >= 0; d--){
            if (++idx[d] < m->shape[d]){
                break;
            }
            idx[d] = 0;
        }
    }

    return nnz;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Validates an advanced oarrss_index_set() call before growing dst (keeps dst untouched on error).
static int oarrss_adv_set_check(const ndarr_t* D, int32_t nidx, const nd_index_t* idx,
                                const oarrss_shape_t* src_s){

    nd_index_t bl[2 * OTI_ND_MAXDIM + 1];
    ndarr_t sub, bv;
    int64_t bshape[OTI_ND_MAXDIM], rshape[OTI_ND_MAXDIM];
    int64_t i64_ext[OTI_ND_MAXDIM];
    const ndarr_t* i64_arr[OTI_ND_MAXDIM];
    int32_t nconsumed = 0, nell = 0, nnew = 0, nint = 0, nfax = 0, nbool0 = 0;
    int32_t nbl = 0, ax = 0, rdim = 0, state = -1, pos = 0, bnd = 0, ni64 = 0;
    int32_t i, k, vnd, rnd, elem_rnd;
    int64_t zero_d = 1, nb = 1;
    int st;

    if (nd_size(D) > 0 && nd_internal_overlap(D)){
        return OTI_ERR_LAYOUT;
    }

    for (i = 0; i < nidx; i++){
        const nd_index_t* it = &idx[i];
        switch (it->kind){
        case ND_IDX_INT:
            nint++;
            nconsumed++;
            break;
        case ND_IDX_SLICE:
            nconsumed++;
            break;
        case ND_IDX_NEWAXIS:
            nnew++;
            break;
        case ND_IDX_ELLIPSIS:
            nell++;
            break;
        case ND_IDX_ARRAY:
            if (it->arr == NULL){
                return OTI_ERR_ARGUMENT;
            }
            if (it->arr->dtype == OTI_I64 && it->arr->ndim == 0){
                nint++;
                nconsumed++;
            } else if (it->arr->dtype == OTI_I64){
                nconsumed++;
                nfax++;
            } else if (it->arr->dtype == OTI_U8){
                nconsumed += it->arr->ndim;
                nfax += it->arr->ndim;
                nbool0 += (it->arr->ndim == 0);
            } else {
                return OTI_ERR_DTYPE;
            }
            break;
        default:
            return OTI_ERR_ARGUMENT;
        }
    }

    if (nell > 1 || nconsumed > D->ndim){
        return OTI_ERR_INDEX;
    }

    vnd = D->ndim - nint - nfax + nnew;
    if (vnd > OTI_ND_MAXDIM){
        return OTI_ERR_SHAPE;
    }

    sub = *D;
    sub.flags &= ~ND_RETAINED;

    for (i = 0; i < nidx; i++){
        const nd_index_t* it = &idx[i];
        int32_t adv = (it->kind == ND_IDX_INT || it->kind == ND_IDX_ARRAY);
        if (adv){
            if (state == -1){
                pos = rdim;
                state = 0;
            } else if (state == 1){
                pos = 0;
                state = 2;
            }
        } else if (state == 0){
            state = 1;
        }

        if (it->kind == ND_IDX_INT || it->kind == ND_IDX_SLICE){
            bl[nbl++] = *it;
            rdim += (it->kind == ND_IDX_SLICE);
            ax++;
        } else if (it->kind == ND_IDX_NEWAXIS){
            bl[nbl++] = *it;
            rdim++;
        } else if (it->kind == ND_IDX_ELLIPSIS){
            bl[nbl++] = *it;
            rdim += D->ndim - nconsumed;
            ax += D->ndim - nconsumed;
        } else {
            const ndarr_t* a = it->arr;
            int32_t nax = (a->dtype == OTI_I64) ? 1 : a->ndim;
            int64_t csh[OTI_ND_MAXDIM];
            int32_t cnd = 0;

            if (a->dtype == OTI_U8 && a->ndim == 0){
                zero_d = zero_d && (*(const uint8_t*)a->data != 0);
                continue;
            }
            if (a->dtype == OTI_I64 && a->ndim == 0){
                bl[nbl] = *it;
                bl[nbl].kind = ND_IDX_INT;
                bl[nbl].start = *(const int64_t*)a->data;
                bl[nbl].arr = NULL;
                nbl++;
                ax++;
                continue;
            }
            for (k = 0; k < nax; k++){
                if (a->dtype == OTI_U8 && a->shape[k] != 0 && a->shape[k] != D->shape[ax + k]){
                    return OTI_ERR_INDEX;
                }
                if (sub.shape[ax + k] == 0){
                    sub.shape[ax + k] = 1;
                }
                bl[nbl].kind = ND_IDX_INT;
                bl[nbl].has = 0;
                bl[nbl].start = 0;
                bl[nbl].stop = 0;
                bl[nbl].step = 0;
                bl[nbl].arr = NULL;
                nbl++;
            }
            if (a->dtype == OTI_I64){
                cnd = a->ndim;
                for (k = 0; k < cnd; k++){
                    csh[k] = a->shape[k];
                }
                i64_arr[ni64] = a;
                i64_ext[ni64] = D->shape[ax];
                ni64++;
            } else {
                cnd = 1;
                csh[0] = oarrss_mask_nnz(a);
            }
            if (cnd > bnd){
                int32_t off = cnd - bnd;
                for (k = bnd - 1; k >= 0; k--){
                    bshape[k + off] = bshape[k];
                }
                for (k = 0; k < off; k++){
                    bshape[k] = 1;
                }
                bnd = cnd;
            }
            for (k = 0; k < cnd; k++){
                int32_t bi = bnd - cnd + k;
                if (csh[k] == 1 || csh[k] == bshape[bi]){
                    continue;
                }
                if (bshape[bi] != 1){
                    return OTI_ERR_SHAPE;
                }
                bshape[bi] = csh[k];
            }
            ax += nax;
        }
    }

    if (nbool0 > 0){
        if (bnd == 0){
            bnd = 1;
            bshape[0] = zero_d;
        } else if (zero_d != 1 && bshape[bnd - 1] != zero_d){
            if (bshape[bnd - 1] != 1){
                return OTI_ERR_SHAPE;
            }
            bshape[bnd - 1] = zero_d;
        }
    }

    nd_init_empty(&bv);
    st = nd_view_index(&sub, nbl, bl, &bv);
    if (st != OTI_OK){
        return st;
    }

    rnd = bv.ndim + bnd;
    if (rnd > OTI_ND_MAXDIM){
        return OTI_ERR_SHAPE;
    }

    for (k = 0; k < pos; k++){
        rshape[k] = bv.shape[k];
    }
    for (k = 0; k < bnd; k++){
        rshape[pos + k] = bshape[k];
    }
    for (k = pos; k < bv.ndim; k++){
        rshape[bnd + k] = bv.shape[k];
    }

    elem_rnd = rnd - 1;
    if (src_s->sdim > elem_rnd){
        return OTI_ERR_SHAPE;
    }
    for (k = 0; k < src_s->sdim; k++){
        int64_t se = (int64_t)src_s->ext[k];
        int64_t re = rshape[elem_rnd - src_s->sdim + k];
        if (se != 1 && se != re){
            return OTI_ERR_SHAPE;
        }
    }

    for (k = 0; k < bnd; k++){
        if (bshape[k] == 0){
            nb = 0;
            break;
        }
    }
    if (nb > 0){
        for (i = 0; i < ni64; i++){
            st = oarrss_check_i64_bounds(i64_arr[i], i64_ext[i]);
            if (st != OTI_OK){
                return st;
            }
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_index_set(oarrss_t* dst, int32_t nidx, const nd_index_t* idx, const oarrss_t* src){

    nd_index_t items[OARRSS_MAX_KEY + 2];
    oarrss_t T, V;
    oarrss_shape_t S;
    ndarr_t D, Vl;
    int32_t n, e, lead;
    ord_t as;
    int status;

    if (dst == NULL || src == NULL || dst->meta == NULL || (nidx > 0 && idx == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    if (!(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    oarrss_init_empty(&V);

    if (!oarrss_key_advanced(nidx, idx)){

        status = oarrss_key_first(nidx, idx, 0, items, &n);

        if (status == OTI_OK){
            nd_init_empty(&T.blocks);
            status = nd_view_index(&dst->blocks, n, items, &T.blocks);
        }

        if (status == OTI_OK){
            ndarr_t dummy;
            T.meta  = dst->meta;
            T.cap   = 0;
            T.flags = 0;
            S       = oarrss_shape_of(&T);
            status  = oarrss_bcast_blocks(src, 0, 1, &S, &dummy);
        }

        if (status == OTI_OK){
            status = oarrss_assign_grow(dst, oarrss_bases(src), oarrss_nbases(src),
                                        oarrss_trc_order(src));
        }

        if (status != OTI_OK){
            return status;
        }

        nd_init_empty(&T.blocks);
        status = nd_view_index(&dst->blocks, n, items, &T.blocks);

        if (status != OTI_OK){
            return status;
        }

        T.meta  = dst->meta;
        T.cap   = 0;
        T.flags = 0;

        return oarrss_assign_to(src, &T);

    }

    S = oarrss_shape_f(src);

    for (lead = 0; lead < S.sdim && S.ext[lead] == 1; lead++){
    }

    for (e = lead; e < S.sdim; e++){
        S.ext[e - lead] = S.ext[e];
    }

    S.sdim -= lead;

    status = oarrss_key_last(nidx, idx, items, &n);

    if (status == OTI_OK && !oti_meta_fits(dst->meta, (int32_t)oarrss_trc_order(src),
                                           (int32_t)oarrss_nbases(src), oarrss_bases(src))){
        status = oarrss_blocks_last(dst, &D);
        if (status == OTI_OK){
            status = oarrss_adv_set_check(&D, n, items, &S);
        }
    }

    if (status == OTI_OK){
        status = oarrss_assign_grow(dst, oarrss_bases(src), oarrss_nbases(src),
                                    oarrss_trc_order(src));
    }

    if (status != OTI_OK){
        return status;
    }

    status = oarrss_result_shape_s(&V, oarrss_bases(dst), oarrss_nbases(dst), &S,
                                   oarrss_trc_order(dst), NULL);

    if (status == OTI_OK){
        oarrss_set_act_order(&V, 0);
        status = oarrss_assign_to(src, &V);
    }

    if (status == OTI_OK){
        status = oarrss_blocks_last(dst, &D);
    }

    if (status == OTI_OK){
        status = oarrss_blocks_last(&V, &Vl);
    }

    if (status == OTI_OK){
        status = nd_index_set(NULL, &D, n, items, &Vl);
    }

    as = oarrss_act_order(&V);
    oarrss_free(&V);

    if (status != OTI_OK){
        return status;
    }

    oarrss_raise_act(dst, as);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_key_elem(const oarrss_t* a, int32_t nidx, const nd_index_t* idx, int64_t* off,
                           int* is_elem){

    int64_t index[OTI_ND_MAXDIM];
    int32_t i;

    *is_elem = 0;

    if (nidx != oarrss_ndim(a)){
        return OTI_OK;
    }

    for (i = 0; i < nidx; i++){

        if (idx[i].kind != ND_IDX_INT){
            return OTI_OK;
        }

        index[i] = idx[i].start;

    }

    *is_elem = 1;

    return oarrss_elem_offset(a, nidx, index, off);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_index_set_o(oarrss_t* dst, int32_t nidx, const nd_index_t* idx, const ssotinum_t* num){

    oarrss_t t;
    int64_t off;
    int is_elem, status;

    if (dst == NULL || num == NULL || dst->meta == NULL || (nidx > 0 && idx == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    if (!(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    status = oarrss_key_elem(dst, nidx, idx, &off, &is_elem);

    if (status != OTI_OK){
        return status;
    }

    if (is_elem){

        status = oarrss_assign_grow(dst, num->p_bases, num->nbases, num->trc_order);

        if (status == OTI_OK){
            status = oarrss_put_elem(dst, off, num);
        }

        return status;

    }

    oarrss_init_empty(&t);
    status = oarrss_from_ssoti_to(num, &t);

    if (status == OTI_OK){
        status = oarrss_index_set(dst, nidx, idx, &t);
    }

    oarrss_free(&t);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_index_set_r(oarrss_t* dst, int32_t nidx, const nd_index_t* idx, coeff_t val){

    ssotinum_t num;
    int status;

    if (dst == NULL || (nidx > 0 && idx == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    num    = ssoti_init();
    num.re = val;
    status = oarrss_index_set_o(dst, nidx, idx, &num);
    ssoti_free(&num);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_is_shared(const oarrss_t* arr){

    if (arr == NULL){
        return 0;
    }

    if ((arr->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON){
        return !oarrss_sole(arr);
    }

    return oarrss_is_any_view(arr) || (oarr_owns(arr) && !oarrss_sole(arr));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarrss_raise_act(oarrss_t* arr, ord_t act){

    if (arr != NULL && arr->meta != NULL){

        ord_t top = (act < oarrss_trc_order(arr)) ? act : oarrss_trc_order(arr);

        if ((int32_t)top > arr->meta->act_order){
            arr->meta->act_order = (int32_t)top;
        }

    }

}
// -------------------------------------------------------------------------------------------------------
