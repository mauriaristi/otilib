// Semi-sparse SoA arrays: memory, element and block access, conversions to and from arrso_t,
// truncation. Conventions in include/oti/semisparse/soa/base.h. Backed by oarr_t with
// meta->kind == OTI_META_BASES (PLAN-ndarray.md Phase U, Milestone 3): the coefficient blocks live
// in one nd_buffer_t (nd_alloc_extra(), meta embedded via OTI_META_EMBEDDED), and layout changes run
// inside a meta/buffer layout transaction (oti_meta_layout_begin/relayout/end, nd_grow_locked).
// Reuses the scalar module's workspace and overflow helpers (ssoti_ws, ssoti_ws_need,
// ssoti_nimag_checked from semisparse/scalar/memory.c).


// *******************************************************************************************************
// Total elements of a shape, returning OTI_ERR_MEMORY on uint64_t / int64_t overflow.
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
// Checks that an array is a view (retained OARR_VIEW or temporary non-retained view).
static inline int oarrss_is_any_view(const oarrss_t* a){

    return (a->flags & OARR_VIEW)
           || (!(a->blocks.flags & ND_RETAINED)
               && (a->meta != NULL || a->blocks.buf != NULL || a->blocks.data != NULL));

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
// Tells whether the 2-D element axes of an array are compact in `layout` (ND_LAYOUT_F or _C).
static int oarrss_elems_compact(const oarrss_t* a, int32_t layout){

    int64_t nr = a->blocks.shape[1], nc = a->blocks.shape[2];

    if (nr == 0 || nc == 0){
        return 1;
    }

    if (layout == ND_LAYOUT_C){
        return (nc == 1 || a->blocks.strides[2] == 1)
               && (nr == 1 || a->blocks.strides[1] == nc);
    }

    return (nr == 1 || a->blocks.strides[1] == 1)
           && (nc == 1 || a->blocks.strides[2] == nr);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether element axes are compact in `layout` and block stride equals element count.
static int oarrss_block_layout_ok(const oarrss_t* a, int32_t layout){

    int64_t m = a->blocks.shape[1] * a->blocks.shape[2];

    if (a->blocks.data == NULL){
        return 1;
    }

    if (m == 0 || a->blocks.shape[0] <= 1){
        return oarrss_elems_compact(a, layout);
    }

    return oarrss_elems_compact(a, layout) && a->blocks.strides[0] == m;

}
// -------------------------------------------------------------------------------------------------------


/// Sentinel for "no compact element layout" (ND_LAYOUT_C is 0 and ND_LAYOUT_F is 1).
#define OARRSS_LAYOUT_NONE (-1)

// *******************************************************************************************************
// Compact element layout: ND_LAYOUT_F, ND_LAYOUT_C, or OARRSS_LAYOUT_NONE for non-compact.
static inline int32_t oarrss_compact_layout(const oarrss_t* a){

    int64_t m = a->blocks.shape[1] * a->blocks.shape[2];

    if ((a->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON){
        return ND_LAYOUT_F;
    }

    if (a->blocks.data == NULL){
        return ND_LAYOUT_F;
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
// Sets the compact 3-D descriptor (nblocks, nrows, ncols) in F or C order on an owning array.
static void oarrss_set_layout_order(oarrss_t* a, uint64_t nblocks, uint64_t nrows, uint64_t ncols,
                                    int32_t layout){

    a->blocks.ndim     = 3;
    a->blocks.shape[0] = (int64_t)nblocks;
    a->blocks.shape[1] = (int64_t)nrows;
    a->blocks.shape[2] = (int64_t)ncols;

    if (layout == ND_LAYOUT_C){

        a->blocks.strides[2] = 1;
        a->blocks.strides[1] = (int64_t)ncols;

    } else {

        a->blocks.strides[1] = 1;
        a->blocks.strides[2] = (int64_t)nrows;

    }

    a->blocks.strides[0] = (int64_t)(nrows * ncols);
    nd_update_flags(&a->blocks);

    a->flags &= ~OARR_CANON;

    if (oarr_owns(a) && (layout != ND_LAYOUT_C || oarrss_elems_compact(a, ND_LAYOUT_F))){
        a->flags |= OARR_CANON;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Sets the compact F-order 3-D descriptor (nblocks, nrows, ncols) on an owning array.
static void oarrss_set_layout(oarrss_t* a, uint64_t nblocks, uint64_t nrows, uint64_t ncols){

    oarrss_set_layout_order(a, nblocks, nrows, ncols, ND_LAYOUT_F);

}
// -------------------------------------------------------------------------------------------------------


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
// Copies a compact (F or C) buffer of (nblocks, nr, nc) into a possibly strided destination `res`.
static void oarrss_write_compact_to_arr(const coeff_t* src, int32_t src_layout, uint64_t nblocks,
                                        uint64_t nr, uint64_t nc, oarrss_t* res){

    uint64_t m = nr * nc, b, r, c;
    int64_t sb = res->blocks.strides[0];
    int64_t s1 = res->blocks.strides[1], s2 = res->blocks.strides[2];
    coeff_t* rd = oarrss_data(res);

    if (m == 0 || nblocks == 0){
        return;
    }

    if (oarrss_block_layout_ok(res, src_layout)){
        memcpy(rd, src, (size_t)nblocks * (size_t)m * sizeof(coeff_t));
        return;
    }

    for (b = 0; b < nblocks; b++){

        const coeff_t* pb = src + b * m;
        coeff_t* db = rd + (int64_t)b * sb;

        for (c = 0; c < nc; c++){
            for (r = 0; r < nr; r++){
                uint64_t idx = (src_layout == ND_LAYOUT_C) ? (r * nc + c) : (r + c * nr);
                db[(int64_t)r * s1 + (int64_t)c * s2] = pb[idx];
            }
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Copies all `nblocks` of `src` into `dst` element-by-element via nd_iter (never touches dst strides).
static void oarrss_copy_blocks_strided(const oarrss_t* src, oarrss_t* dst, uint64_t nblocks){

    uint64_t nr = oarrss_nrows(src), nc = oarrss_ncols(src), b, r, c;
    int64_t sb_s = src->blocks.strides[0], s1_s = src->blocks.strides[1], s2_s = src->blocks.strides[2];
    int64_t sb_d = dst->blocks.strides[0], s1_d = dst->blocks.strides[1], s2_d = dst->blocks.strides[2];
    const coeff_t* sd = oarrss_data(src);
    coeff_t* dd = oarrss_data(dst);

    for (b = 0; b < nblocks; b++){

        const coeff_t* ps = sd + (int64_t)b * sb_s;
        coeff_t* pd = dd + (int64_t)b * sb_d;

        for (c = 0; c < nc; c++){
            for (r = 0; r < nr; r++){
                pd[(int64_t)r * s1_d + (int64_t)c * s2_d] =
                    ps[(int64_t)r * s1_s + (int64_t)c * s2_s];
            }
        }

    }

}
// -------------------------------------------------------------------------------------------------------


int oarrss_reserve(oarrss_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order){

    uint64_t new_size = 0, old_size = oarrss_size(arr);
    bases_t kold = oarrss_nbases(arr);
    ord_t old_trc = oarrss_trc_order(arr);
    int same_size, same_shape, need_grow, st;
    int32_t keep_layout = ND_LAYOUT_F;
    size_t nbytes = 0;

    if (!oarrss_res_writeable(arr)){
        return OTI_ERR_READONLY;
    }

    st = oarrss_check_order(trc_order);

    if (st != OTI_OK){
        return st;
    }

    st = oarrss_shape_size(nrows, ncols, &new_size);

    if (st != OTI_OK){
        return st;
    }

    same_size  = (new_size == old_size);
    same_shape = (oarrss_nrows(arr) == nrows && oarrss_ncols(arr) == ncols);
    need_grow  = (cap > arr->cap) || (trc_order > old_trc) || !same_size || !oarr_owns(arr);

    if (oarrss_is_any_view(arr)){

        if (cap > arr->cap || trc_order > old_trc || !same_size){
            return OTI_ERR_BUSY;
        }

        if (!same_shape){
            oarrss_set_matrix_shape(arr, nrows, ncols);
        }

        return OTI_OK;

    }

    if (!oarr_owns(arr)){

        st = oarrss_databytes(cap, trc_order, new_size, &nbytes);

        if (st != OTI_OK){
            return st;
        }

        st = oarrss_new_owned(arr, nbytes / sizeof(coeff_t), 0, NULL, cap, trc_order, 1);

        if (st != OTI_OK){
            return st;
        }

        oarrss_set_layout(arr, 1 + (uint64_t)sshelp_ndir_total(0, trc_order), nrows, ncols);
        return OTI_OK;

    }

    if (same_shape && oarrss_block_layout_ok(arr, ND_LAYOUT_C)
        && !oarrss_block_layout_ok(arr, ND_LAYOUT_F)){
        keep_layout = ND_LAYOUT_C;
    }

    if (need_grow){

        bases_t new_cap = (cap > arr->cap) ? cap : arr->cap;
        ord_t new_trc = (trc_order > old_trc) ? trc_order : old_trc;
        size_t need_reals, have_reals, grow_reals, keep_reals;

        st = oarrss_databytes(new_cap, new_trc, new_size, &nbytes);

        if (st != OTI_OK){
            return st;
        }

        need_reals = nbytes / sizeof(coeff_t);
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
        oarrss_set_layout_order(arr, 1 + (uint64_t)sshelp_ndir_total(kold, new_trc),
                                nrows, ncols, keep_layout);

    } else {

        oarrss_set_layout_order(arr, 1 + (uint64_t)sshelp_ndir_total(kold, old_trc),
                                nrows, ncols, keep_layout);

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarrss_free(oarrss_t* arr){

    // Meta must be released before blocks: embedded meta lives in the buffer's extra zone.
    if (arr->blocks.flags & ND_RETAINED){

        oti_meta_release(&arr->meta);
        nd_release(&arr->blocks);

    }

    oarrss_init_empty(arr);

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

    bases_t k = oarrss_nbases(arr);
    ord_t trc = oarrss_trc_order(arr);
    uint64_t nrows = oarrss_nrows(arr), ncols = oarrss_ncols(arr), size = oarrss_size(arr);
    uint64_t nblocks = 1 + (uint64_t)sshelp_ndir_total(k, trc);
    int32_t layout = oarrss_compact_layout(arr);
    int32_t out_layout = ND_LAYOUT_F;
    int overlap, st;
    size_t nbytes = 0;

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (arr == res){
        return OTI_OK;
    }

    overlap = (oarrss_data(res) != NULL && oarrss_data(arr) != NULL
               && nd_may_share_memory(&res->blocks, &arr->blocks) != ND_SHARE_NONE);

    if (oarrss_is_any_view(res)){

        st = oarrss_reserve(res, k, nrows, ncols, trc);

        if (st == OTI_OK){
            st = oarrss_relayout(res, 0, 0, k, oarrss_bases(arr), trc);
        }

        if (st != OTI_OK){
            return st;
        }

        if (size > 0){

            if (overlap){

                coeff_t* tmp;
                const coeff_t* ad = oarrss_data(arr);
                int64_t sb = arr->blocks.strides[0];
                int64_t s1 = arr->blocks.strides[1], s2 = arr->blocks.strides[2];
                uint64_t b, r, c;

                st = oarrss_databytes(k, trc, size, &nbytes);

                if (st != OTI_OK){
                    return st;
                }

                tmp = (coeff_t*)malloc(nbytes + 1);

                if (tmp == NULL){
                    return OTI_ERR_MEMORY;
                }

                for (b = 0; b < nblocks; b++){
                    const coeff_t* ps = ad + (int64_t)b * sb;
                    coeff_t* pt = tmp + b * size;
                    for (c = 0; c < ncols; c++){
                        for (r = 0; r < nrows; r++){
                            pt[r + c * nrows] = ps[(int64_t)r * s1 + (int64_t)c * s2];
                        }
                    }
                }

                oarrss_write_compact_to_arr(tmp, ND_LAYOUT_F, nblocks, nrows, ncols, res);
                free(tmp);

            } else if (layout != OARRSS_LAYOUT_NONE && oarrss_block_layout_ok(res, layout)){

                st = oarrss_databytes(k, trc, size, &nbytes);

                if (st != OTI_OK){
                    return st;
                }

                memcpy(oarrss_data(res), oarrss_data(arr), nbytes);

            } else {

                oarrss_copy_blocks_strided(arr, res, nblocks);

            }

        }

        oarrss_set_act_order(res, oarrss_act_order(arr));
        return OTI_OK;

    }

    if (layout == ND_LAYOUT_C && oarr_owns(res)
        && oarrss_nrows(res) == nrows && oarrss_ncols(res) == ncols
        && oarrss_block_layout_ok(res, ND_LAYOUT_C)){
        out_layout = ND_LAYOUT_C;
    }

    if (overlap && size > 0){

        coeff_t* tmp;
        const coeff_t* ad = oarrss_data(arr);
        int64_t sb = arr->blocks.strides[0];
        int64_t s1 = arr->blocks.strides[1], s2 = arr->blocks.strides[2];
        uint64_t b, r, c;

        st = oarrss_databytes(k, trc, size, &nbytes);

        if (st != OTI_OK){
            return st;
        }

        tmp = (coeff_t*)malloc(nbytes + 1);

        if (tmp == NULL){
            return OTI_ERR_MEMORY;
        }

        for (b = 0; b < nblocks; b++){
            const coeff_t* ps = ad + (int64_t)b * sb;
            coeff_t* pt = tmp + b * size;
            for (c = 0; c < ncols; c++){
                for (r = 0; r < nrows; r++){
                    pt[r + c * nrows] = ps[(int64_t)r * s1 + (int64_t)c * s2];
                }
            }
        }

        st = oarrss_reserve(res, k, nrows, ncols, trc);

        if (st == OTI_OK){
            st = oarrss_relayout(res, 0, 0, k, oarrss_bases(arr), trc);
        }

        if (st != OTI_OK){
            free(tmp);
            return st;
        }

        oarrss_set_layout_order(res, nblocks, nrows, ncols, out_layout);
        oarrss_write_compact_to_arr(tmp, ND_LAYOUT_F, nblocks, nrows, ncols, res);
        free(tmp);
        oarrss_set_act_order(res, oarrss_act_order(arr));
        return OTI_OK;

    }

    st = oarrss_reserve(res, k, nrows, ncols, trc);

    if (st == OTI_OK){
        st = oarrss_relayout(res, 0, 0, k, oarrss_bases(arr), trc);
    }

    if (st != OTI_OK){
        return st;
    }

    if (layout != OARRSS_LAYOUT_NONE && layout == out_layout){

        st = oarrss_databytes(k, trc, size, &nbytes);

        if (st != OTI_OK){
            return st;
        }

        if (nbytes > 0){
            memcpy(oarrss_data(res), oarrss_data(arr), nbytes);
        }

        oarrss_set_layout_order(res, nblocks, nrows, ncols, out_layout);

    } else {

        const coeff_t* ad = oarrss_data(arr);
        coeff_t* rd = oarrss_data(res);
        int64_t sb = arr->blocks.strides[0];
        int64_t s1 = arr->blocks.strides[1], s2 = arr->blocks.strides[2];
        uint64_t b, r, c;

        for (b = 0; b < nblocks; b++){

            const coeff_t* src = ad + (int64_t)b * sb;
            coeff_t* dst = rd + b * size;

            for (c = 0; c < ncols; c++){
                for (r = 0; r < nrows; r++){
                    dst[r + c * nrows] = src[(int64_t)r * s1 + (int64_t)c * s2];
                }
            }

        }

        oarrss_set_layout_order(res, nblocks, nrows, ncols, ND_LAYOUT_F);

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

    sshelp_ws_t* ws = ssoti_ws();
    bases_t *p_union, *p_pos, nu, kold = oarrss_nbases(arr);
    ord_t trc = oarrss_trc_order(arr);
    uint64_t nrows = oarrss_nrows(arr), ncols = oarrss_ncols(arr), m = oarrss_size(arr);
    size_t nb = (size_t)kold + k;
    int32_t keep_layout = (oarr_owns(arr) && oarrss_block_layout_ok(arr, ND_LAYOUT_C)
                           && !oarrss_block_layout_ok(arr, ND_LAYOUT_F))
                          ? ND_LAYOUT_C : ND_LAYOUT_F;
    ord_t p;
    int st;

    if (!oarrss_res_writeable(arr)){
        return OTI_ERR_READONLY;
    }

    if (k == 0){
        return OTI_OK;
    }

    st = ssoti_ws_need(ws, 0, 0, 2 * nb);

    if (st != OTI_OK){
        return st;
    }

    p_union = ws->p_bases;
    p_pos   = ws->p_bases + nb;

    nu = sshelp_union_bases(oarrss_bases(arr), kold, bases, k, p_union, p_pos, NULL);

    if (nu == kold){
        return OTI_OK;
    }

    st = oarrss_reserve(arr, nu, nrows, ncols, trc);

    if (st != OTI_OK){
        return st;
    }

    if (sshelp_is_leading(p_pos, kold)){

        coeff_t* d = oarrss_data(arr);

        // Zero-extension in place, highest order first: every block moves up by `size` stride.
        if (m > 0){

            for (p = trc; p >= 1; p--){

                ndir_t off_old = sshelp_order_offset(kold, p), n_old = sshelp_ndir_order(kold, p);
                ndir_t off_new = sshelp_order_offset(nu, p),   n_new = sshelp_ndir_order(nu, p);

                if (n_old > 0){
                    memmove(d + (1 + off_new) * m, d + (1 + off_old) * m,
                            (size_t)n_old * (size_t)m * sizeof(coeff_t));
                }

                memset(d + (1 + off_new + n_old) * m, 0,
                       (size_t)(n_new - n_old) * (size_t)m * sizeof(coeff_t));

            }

        }

    } else {

        // Remap through call-local scratch: the source layout is still the old set's.
        size_t need_bytes = 0;

        st = oarrss_databytes(nu, trc, m, &need_bytes);

        if (st != OTI_OK){
            return st;
        }

        if (need_bytes > 0){

            coeff_t* scratch = (coeff_t*)malloc(need_bytes);

            if (scratch == NULL){
                return OTI_ERR_MEMORY;
            }

            st = oarrss_kernel_expand(arr, p_pos, nu, trc, scratch);

            if (st != OTI_OK){
                free(scratch);
                return st;
            }

            memcpy(oarrss_data(arr), scratch, need_bytes);
            free(scratch);

        }

    }

    st = oarrss_relayout(arr, 0, 0, nu, p_union, trc);

    if (st != OTI_OK){
        return st;
    }

    oarrss_set_layout_order(arr, 1 + (uint64_t)sshelp_ndir_total(nu, trc),
                            nrows, ncols, keep_layout);

    return OTI_OK;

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
int oarrss_get_item_to(uint64_t i, uint64_t j, const oarrss_t* arr, ssotinum_t* res){

    bases_t k = oarrss_nbases(arr);
    ord_t trc = oarrss_trc_order(arr);
    int64_t sb = arr->blocks.strides[0];
    int64_t e = (int64_t)i * arr->blocks.strides[1] + (int64_t)j * arr->blocks.strides[2];
    const coeff_t* d = oarrss_data(arr);
    ord_t p;
    int st;

    st = ssoti_reserve(res, k, trc);

    if (st != OTI_OK){
        return st;
    }

    if (k > 0){
        memcpy(res->p_bases, oarrss_bases(arr), (size_t)k * sizeof(bases_t));
    }

    res->re = d[e];

    for (p = 1; p <= trc; p++){

        ndir_t np  = sshelp_ndir_order(k, p);
        ndir_t off = sshelp_order_offset(k, p);
        ndir_t idx;

        // Direction idx of order p is block 1 + off + idx (oarrss_block_index).
        for (idx = 0; idx < np; idx++){
            res->p_im[off + idx] = d[(int64_t)(1 + off + idx) * sb + e];
        }

    }

    res->nbases    = k;
    res->trc_order = trc;
    res->act_order = oarrss_act_order(arr);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_set_item(const ssotinum_t* num, uint64_t i, uint64_t j, oarrss_t* arr){

    int64_t e, sb;
    bases_t k;
    const bases_t* abases;
    ord_t trc, p, top;
    coeff_t* d;
    ndir_t idx;
    int st;

    if (!oarrss_res_writeable(arr)){
        return OTI_ERR_READONLY;
    }

    st = oarrss_add_bases(num->p_bases, num->nbases, arr);

    if (st != OTI_OK){
        return st;
    }

    k      = oarrss_nbases(arr);
    abases = oarrss_bases(arr);
    trc    = oarrss_trc_order(arr);
    sb     = arr->blocks.strides[0];
    d      = oarrss_data(arr);
    e      = (int64_t)i * arr->blocks.strides[1] + (int64_t)j * arr->blocks.strides[2];

    // Full overwrite: zero every existing slot of this element first.
    d[e] = 0.0;

    for (p = 1; p <= trc; p++){

        ndir_t np = sshelp_ndir_order(k, p);
        uint64_t b0 = oarrss_block_index(k, p, 0);

        for (idx = 0; idx < np; idx++){
            d[(int64_t)(b0 + idx) * sb + e] = 0.0;
        }

    }

    d[e] = num->re;

    top = (num->act_order < trc) ? num->act_order : trc;

    for (p = 1; p <= top; p++){

        ndir_t np  = sshelp_ndir_order(num->nbases, p);
        ndir_t off = sshelp_order_offset(num->nbases, p);
        uint64_t b0 = oarrss_block_index(k, p, 0);

        for (idx = 0; idx < np; idx++){

            coeff_t val = num->p_im[off + idx];
            imdir_t gidx;
            ndir_t aidx;

            if (val == 0.0){
                continue;
            }

            if (sshelp_local_to_global(idx, p, num->p_bases, num->nbases, &gidx) != SSHELP_OK){
                continue;
            }

            if (sshelp_global_to_local(gidx, p, abases, k, &aidx) != 1){
                continue;
            }

            d[(int64_t)(b0 + aidx) * sb + e] = val;

        }

    }

    if (top > oarrss_act_order(arr)){
        oarrss_set_act_order(arr, top);
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_set_item_r(coeff_t val, uint64_t i, uint64_t j, oarrss_t* arr){

    bases_t k = oarrss_nbases(arr);
    ord_t trc = oarrss_trc_order(arr);
    int64_t sb = arr->blocks.strides[0];
    int64_t e = (int64_t)i * arr->blocks.strides[1] + (int64_t)j * arr->blocks.strides[2];
    coeff_t* d = oarrss_data(arr);
    ord_t p;

    if (!oarrss_res_writeable(arr)){
        return OTI_ERR_READONLY;
    }

    d[e] = val;

    for (p = 1; p <= trc; p++){

        ndir_t np = sshelp_ndir_order(k, p);
        uint64_t b0 = oarrss_block_index(k, p, 0);
        ndir_t idx;

        for (idx = 0; idx < np; idx++){
            d[(int64_t)(b0 + idx) * sb + e] = 0.0;
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
double oarrss_density(const oarrss_t* arr){

    ndir_t nimag = sshelp_ndir_total(oarrss_nbases(arr), oarrss_trc_order(arr));
    uint64_t size = oarrss_size(arr);
    uint64_t nslots = (uint64_t)nimag * size;
    const coeff_t* d = oarrss_data(arr);
    uint64_t nnz = 0, n;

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
    int st;

    st = oarrss_copy_to(arr, res);

    if (st != OTI_OK){
        return st;
    }

    k    = oarrss_nbases(res);
    trc  = oarrss_trc_order(res);
    act  = oarrss_act_order(res);
    size = oarrss_size(res);
    d    = oarrss_data(res);

    // Order 0 removes everything, the real part included; the truncation order is kept
    // (ssoti_truncate_order_to()).
    if (order == 0){

        if (size > 0){
            memset(d, 0, (size_t)size * sizeof(coeff_t));
        }

        st = oarrss_relayout(res, 0, 0, 0, NULL, trc);

        if (st != OTI_OK){
            return st;
        }

        oarrss_set_layout(res, 1, oarrss_nrows(res), oarrss_ncols(res));
        oarrss_set_act_order(res, 0);
        return OTI_OK;

    }

    if (order > trc){
        return OTI_OK;
    }

    // Zero the blocks of orders >= order so that orders above act_order hold zeros.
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

    bases_t k = oarrss_nbases(arr), nu = 0, u_idx;
    const bases_t* abases = oarrss_bases(arr);
    ord_t trc = oarrss_trc_order(arr), act = oarrss_act_order(arr), p, new_act;
    uint64_t nrows = oarrss_nrows(arr), ncols = oarrss_ncols(arr), size = oarrss_size(arr);
    int32_t src_layout = oarrss_compact_layout(arr);
    int32_t out_layout = ND_LAYOUT_F;
    uint64_t nblocks_new;
    const coeff_t* ad = oarrss_data(arr);
    uint8_t* keep = NULL;
    bases_t* keep_old_local = NULL;
    bases_t* new_bases = NULL;
    size_t need_bytes = 0;
    coeff_t* scratch = NULL;
    int st = OTI_OK;

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (k == 0){
        return oarrss_copy_to(arr, res);
    }

    if (src_layout == OARRSS_LAYOUT_NONE){

        oarrss_t packed;

        oarrss_init_empty(&packed);
        st = oarrss_copy_to(arr, &packed);

        if (st == OTI_OK){
            st = oarrss_compact_to(&packed, res);
        }

        oarrss_free(&packed);
        return st;

    }

    if (src_layout == ND_LAYOUT_C && oarr_owns(res)
        && oarrss_nrows(res) == nrows && oarrss_ncols(res) == ncols
        && oarrss_block_layout_ok(res, ND_LAYOUT_C)){
        out_layout = ND_LAYOUT_C;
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
        return oarrss_copy_to(arr, res);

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

    // Call-local: nothing coefficient-sized outlives the call (res may alias arr).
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
    new_act = oarrss_scan_act_order_buf(scratch, nu, size, act);

    st = oarrss_reserve(res, nu, nrows, ncols, trc);

    if (st == OTI_OK){
        st = oarrss_relayout(res, 0, 0, nu, new_bases, trc);
    }

    if (st == OTI_OK){

        if (oarrss_is_any_view(res)){

            oarrss_write_compact_to_arr(scratch, src_layout, nblocks_new, nrows, ncols, res);

        } else {

            oarrss_set_layout_order(res, nblocks_new, nrows, ncols, out_layout);
            oarrss_write_compact_to_arr(scratch, src_layout, nblocks_new, nrows, ncols, res);

        }

        oarrss_set_act_order(res, new_act);

    }

    free(scratch);
    free(keep_old_local);
    free(new_bases);

    return st;

}
// -------------------------------------------------------------------------------------------------------
