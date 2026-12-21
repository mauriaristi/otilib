// Diagonal semi-sparse Gauss-point types, unified layout (PLAN-diagonal.md Phase 3).
// Unity-included from src/c/diagonal.c; static prefix: dggs_.
// Embedded oarrdss_t with blocks (nblocks, nip, nrows, ncols) in F order (OARR_GAUSS).
// Zero precomputed multiplication tables; zero dhelpl_t; zero exit().

static int dggs_alloc(size_t n, int zero, coeff_t** out){
    coeff_t* p;
    *out = NULL;
    if (n > SIZE_MAX / sizeof(coeff_t) - 1){
        return OTI_ERR_MEMORY;
    }
    p = zero ? (coeff_t*)calloc(n + 1, sizeof(coeff_t)) : (coeff_t*)malloc(n * sizeof(coeff_t) + 1);
    if (p == NULL){
        return OTI_ERR_MEMORY;
    }
    *out = p;
    return OTI_OK;
}

static int dggs_shape_size(uint64_t a, uint64_t b, uint64_t* out){
    if (a != 0 && b > UINT64_MAX / a){
        return OTI_ERR_SIZE;
    }
    *out = a * b;
    return OTI_OK;
}

static inline uint64_t dggs_nblocks(const oarrdss_t* a){
    return 1u + (uint64_t)oarrdss_nbases(a) * (uint64_t)oarrdss_trc_order(a);
}

static int dggs_all_zero(const coeff_t* x, uint64_t n){
    uint64_t e;
    for (e = 0; e < n; e++){
        if (x[e] != 0.0){
            return 0;
        }
    }
    return 1;
}

static int dggs_check(bases_t k, ord_t trc, uint64_t nrows, uint64_t ncols, uint64_t nip){
    dgob_shape_t S;
    uint64_t nblocks = 0, sz = 0;
    size_t reals = 0;

    S.sdim   = 3;
    S.layout = ND_LAYOUT_F;
    S.ext[0] = nip;
    S.ext[1] = nrows;
    S.ext[2] = ncols;
    return dgob_layout_size(k, trc, &S, 1, &nblocks, &sz, &reals);
}

static void dggs_label(feoarrdss_t* fe, uint64_t nrows, uint64_t ncols, uint64_t nip){
    dgob_shape_t S;
    S.sdim   = 3;
    S.layout = ND_LAYOUT_F;
    S.ext[0] = nip;
    S.ext[1] = nrows;
    S.ext[2] = ncols;
    dgob_set_layout_s(&fe->arr, (uint64_t)fe->arr.blocks.shape[0], &S);
    fe->arr.flags |= OARR_GAUSS;
}

static void dggs_move(feoarrdss_t* tmp, feoarrdss_t* res){
    feoarrdss_free(res);
    dgob_take(&tmp->arr, &res->arr);
    feoarrdss_init_empty(tmp);
}

static inline int dggs_res_direct(const feoarrdss_t* res){
    return res != NULL && (res->arr.blocks.flags & ND_WRITEABLE) && !oarrdss_is_shared(&res->arr);
}

static int dggs_store(feoarrdss_t* tmp, feoarrdss_t* res){
    int status;
    if (res == NULL || !(res->arr.blocks.flags & ND_WRITEABLE)){
        status = OTI_ERR_READONLY;
    } else if (oarrdss_is_shared(&res->arr)){
        status = dgob_same_shape(&tmp->arr, &res->arr)
                 ? oarrdss_assign_to(&tmp->arr, &res->arr) : OTI_ERR_BUSY;
    } else {
        dggs_move(tmp, res);
        return OTI_OK;
    }
    feoarrdss_free(tmp);
    return status;
}

static void dggs_stack(const feoarrdss_t* fe, oarrdss_t* v){
    dgob_take(&fe->arr, v);
    v->blocks.flags &= ~(ND_RETAINED | ND_EXPORTED);
    v->cap   = 0;
    v->flags = 0;
}

static int dggs_small_info(const coeff_t* a0, int64_t stride, uint64_t n){
    coeff_t tmp[9];
    int ipiv[3], info = 0;
    uint64_t r, c;

    for (c = 0; c < n; c++){
        for (r = 0; r < n; r++){
            tmp[r + c * n] = a0[(int64_t)(r + c * n) * stride];
        }
    }
    oti_dgetrf((int)n, (int)n, tmp, (int)n, ipiv, &info);
    return (info > 0) ? info : 0;
}

static int dggs_positions(const oarrdss_t* sub, const oarrdss_t* sup, int32_t* pos){
    bases_t ksub = oarrdss_nbases(sub), i;
    int dsub = oarrdss_is_dense(sub);
    const bases_t* bsub = oarrdss_bases(sub);

    for (i = 0; i < ksub; i++){
        bases_t lbl = dsub ? (bases_t)(i + 1u) : bsub[i];
        int32_t u = dgob_find_base(sup, lbl);
        if (u < 0){
            return OTI_ERR_INDEX;
        }
        pos[i] = u;
    }
    return OTI_OK;
}

// Expands order-major `src` (size ssz) into layout (dst_k, dst_trc, dst_bases) without any tables.
static int dggs_in_layout(const oarrdss_t* src, const oarrdss_t* dst,
                          const coeff_t** out, coeff_t** tmp){
    bases_t sk = oarrdss_nbases(src), dk = oarrdss_nbases(dst), u;
    ord_t strc = oarrdss_trc_order(src), dtrc = oarrdss_trc_order(dst), stop, p;
    uint64_t sz = oarrdss_size(src), nblocks_d = 1;
    int32_t* pos = NULL;
    const coeff_t* sd = oarrdss_data(src);
    int st = OTI_OK;

    *tmp = NULL;
    *out = NULL;

    if (sk == dk && strc == dtrc && dgob_same_bases(src, dst)){
        *out = sd;
        return OTI_OK;
    }

    st = oarrdss_nblocks_checked(dk, dtrc, &nblocks_d);
    if (st != OTI_OK || (sz > 0 && nblocks_d > SIZE_MAX / sz)){
        return OTI_ERR_SIZE;
    }
    st = dggs_alloc((size_t)(nblocks_d * sz), 1, tmp);
    if (st != OTI_OK){
        return st;
    }
    if (sz > 0){
        memcpy(*tmp, sd, (size_t)sz * sizeof(coeff_t));
    }

    stop = (oarrdss_act_order(src) < strc) ? oarrdss_act_order(src) : strc;
    if (dtrc < stop){
        stop = dtrc;
    }

    if (sk > 0 && stop > 0 && sz > 0){
        pos = (int32_t*)malloc((size_t)sk * sizeof(int32_t));
        if (pos == NULL){
            free(*tmp);
            *tmp = NULL;
            return OTI_ERR_MEMORY;
        }
        st = dggs_positions(src, dst, pos);
        if (st != OTI_OK){
            free(pos);
            free(*tmp);
            *tmp = NULL;
            return st;
        }
        for (p = 1; p <= stop; p++){
            for (u = 0; u < sk; u++){
                uint64_t sb = oarrdss_block_index(sk, p, u);
                uint64_t db = oarrdss_block_index(dk, p, (bases_t)pos[u]);
                memcpy(*tmp + db * sz, sd + sb * sz, (size_t)sz * sizeof(coeff_t));
            }
        }
        free(pos);
    }

    *out = *tmp;
    return OTI_OK;
}

static int dggs_gather_cols(const oarrdss_t* a, const uint64_t* cols, uint64_t n, oarrdss_t* res){
    uint64_t nip = oarrdss_nrows(a), asz = oarrdss_size(a), nb = dggs_nblocks(a), d, c;
    bases_t k = oarrdss_nbases(a);
    ord_t trc = oarrdss_trc_order(a), act = oarrdss_act_order(a);
    dgob_shape_t S = dgob_shape2(nip, n, ND_LAYOUT_F);
    const coeff_t* ad = oarrdss_data(a);
    coeff_t* rd;
    uint64_t rsz;
    int st;

    st = dgob_result_shape_kind(res, dgob_kind_of(a), oarrdss_bases(a), k, &S, trc, NULL);
    if (st != OTI_OK){
        return st;
    }
    oarrdss_set_act_order(res, act);
    rd  = oarrdss_data(res);
    rsz = oarrdss_size(res);

    for (d = 0; d < nb; d++){
        for (c = 0; c < n; c++){
            memcpy(rd + d * rsz + c * nip, ad + d * asz + cols[c] * nip,
                   (size_t)nip * sizeof(coeff_t));
        }
    }
    return OTI_OK;
}

static int dggs_scatter_cols(const oarrdss_t* src, const uint64_t* src_cols,
                             const uint64_t* dst_cols, uint64_t n, oarrdss_t* dst){
    uint64_t nip = oarrdss_nrows(dst), dsz, ssz = oarrdss_size(src), nb, d, c;
    ord_t strc = oarrdss_trc_order(src), sact = oarrdss_act_order(src), act;
    const coeff_t* S = NULL;
    coeff_t *tmp = NULL, *dd;
    int st;

    if (dst == NULL || !(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (dgob_check_kind(src) != OTI_OK || dgob_check_kind(dst) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_nrows(src) != nip){
        return OTI_ERR_SIZE;
    }

    st = oarrdss_grow_layout(dst, oarrdss_bases(src), oarrdss_nbases(src), strc);
    if (st != OTI_OK){
        return st;
    }
    st = dggs_in_layout(src, dst, &S, &tmp);
    if (st != OTI_OK){
        return st;
    }

    nb  = dggs_nblocks(dst);
    dd  = oarrdss_data(dst);
    dsz = oarrdss_size(dst);
    for (d = 0; d < nb; d++){
        for (c = 0; c < n; c++){
            uint64_t cs = (src_cols == NULL) ? c : src_cols[c];
            memcpy(dd + d * dsz + dst_cols[c] * nip, S + d * ssz + cs * nip,
                   (size_t)nip * sizeof(coeff_t));
        }
    }

    act = (sact < strc) ? sact : strc;
    if (act > oarrdss_act_order(dst)){
        oarrdss_set_act_order(dst, act);
    }
    free(tmp);
    return OTI_OK;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

void feoarrdss_init_empty(feoarrdss_t* fe){
    oarrdss_init_empty(&fe->arr);
    dggs_label(fe, 0, 0, 0);
}

feoarrdss_t feoarrdss_init(void){
    feoarrdss_t fe;
    feoarrdss_init_empty(&fe);
    return fe;
}

void feoarrdss_move(feoarrdss_t* src, feoarrdss_t* res){
    if (src != res){
        dggs_move(src, res);
    }
}

int feoarrdss_zeros_kind_to(int32_t kind, const bases_t* bases, bases_t k, uint64_t nrows,
                            uint64_t ncols, uint64_t nip, ord_t trc_order, feoarrdss_t* res){
    int64_t sh[3];
    feoarrdss_t tmp;
    feoarrdss_t* out;
    int st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    st = dggs_check(k, trc_order, nrows, ncols, nip);
    if (st != OTI_OK){
        return st;
    }

    feoarrdss_init_empty(&tmp);
    out   = dggs_res_direct(res) ? res : &tmp;
    sh[0] = (int64_t)nip;
    sh[1] = (int64_t)nrows;
    sh[2] = (int64_t)ncols;
    st    = oarrdss_zeros_nd_kind_to(kind, bases, k, 3, sh, ND_LAYOUT_F, trc_order, &out->arr);
    if (st == OTI_OK){
        dggs_label(out, nrows, ncols, nip);
    }
    if (st == OTI_OK && out == &tmp){
        st = dggs_store(&tmp, res);
    }
    feoarrdss_free(&tmp);
    return st;
}

int feoarrdss_zeros_to(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                       uint64_t nip, ord_t trc_order, feoarrdss_t* res){
    return feoarrdss_zeros_kind_to(OTI_META_DIAG_BASES, bases, k, nrows, ncols, nip, trc_order,
                                   res);
}

feoarrdss_t feoarrdss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                            uint64_t nip, ord_t trc_order){
    feoarrdss_t fe;
    feoarrdss_init_empty(&fe);
    if (feoarrdss_zeros_to(bases, k, nrows, ncols, nip, trc_order, &fe) != OTI_OK){
        feoarrdss_free(&fe);
    }
    return fe;
}

void feoarrdss_free(feoarrdss_t* fe){
    if (fe == NULL){
        return;
    }
    oarrdss_free(&fe->arr);
    feoarrdss_init_empty(fe);
}

int feoarrdss_copy_to(const feoarrdss_t* fe, feoarrdss_t* res){
    int st;
    if (fe == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (fe == res){
        return (res->arr.blocks.flags & ND_WRITEABLE) ? OTI_OK : OTI_ERR_READONLY;
    }
    st = oarrdss_copy_to(&fe->arr, &res->arr);
    if (st == OTI_OK){
        dggs_label(res, feoarrdss_nrows(fe), feoarrdss_ncols(fe), feoarrdss_nip(fe));
    }
    return st;
}

int feoarrdss_grow(const bases_t* bases, bases_t k, ord_t trc_order, feoarrdss_t* fe){
    if (fe == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!(fe->arr.blocks.flags & ND_WRITEABLE)
        && !oti_meta_fits(fe->arr.meta, (int32_t)trc_order, (int32_t)k, bases)){
        return OTI_ERR_READONLY;
    }
    return oarrdss_grow_layout(&fe->arr, bases, k, trc_order);
}

int feoarrdss_set_shape(uint64_t nrows, uint64_t ncols, uint64_t nip, feoarrdss_t* fe){
    uint64_t m = 0;
    if (fe == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (dggs_shape_size(nrows, ncols, &m) != OTI_OK
        || dggs_check(oarrdss_nbases(&fe->arr), oarrdss_trc_order(&fe->arr),
                      nrows, ncols, nip) != OTI_OK
        || oarrdss_nrows(&fe->arr) != nip || oarrdss_ncols(&fe->arr) != m){
        return OTI_ERR_SIZE;
    }
    if ((nrows != feoarrdss_nrows(fe) || ncols != feoarrdss_ncols(fe) || nip != feoarrdss_nip(fe))
        && oarrdss_is_shared(&fe->arr)){
        return OTI_ERR_BUSY;
    }
    dggs_label(fe, nrows, ncols, nip);
    return OTI_OK;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

int feoarrdss_get_ip_to(uint64_t ip, const feoarrdss_t* fe, oarrdss_t* res){
    const oarrdss_t* a = &fe->arr;
    uint64_t nip = feoarrdss_nip(fe), m = oarrdss_ncols(a), asz = oarrdss_size(a);
    uint64_t nb = dggs_nblocks(a), d, e;
    dgob_shape_t S = dgob_shape2(feoarrdss_nrows(fe), feoarrdss_ncols(fe), ND_LAYOUT_F);
    oarrdss_t local;
    oarrdss_t* out;
    const coeff_t* ad = oarrdss_data(a);
    coeff_t* rd;
    int st;

    if (ip >= nip){
        return OTI_ERR_INDEX;
    }
    if (res == a){
        return OTI_ERR_ARGUMENT;
    }
    if (res == NULL || !(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&local);
    out = dgob_res_direct(res) ? res : &local;
    st  = dgob_result_shape_kind(out, dgob_kind_of(a), oarrdss_bases(a), oarrdss_nbases(a),
                                 &S, oarrdss_trc_order(a), NULL);
    if (st != OTI_OK){
        oarrdss_free(&local);
        return st;
    }
    oarrdss_set_act_order(out, oarrdss_act_order(a));
    rd = oarrdss_data(out);

    for (d = 0; d < nb; d++){
        const coeff_t* Src = ad + d * asz + ip;
        coeff_t* Dst = rd + d * m;
        for (e = 0; e < m; e++){
            Dst[e] = Src[e * nip];
        }
    }

    if (out == &local){
        return dgob_store(&local, res);
    }
    return OTI_OK;
}

int feoarrdss_set_ip(const oarrdss_t* val, uint64_t ip, feoarrdss_t* fe){
    oarrdss_t* a = &fe->arr;
    uint64_t nip = feoarrdss_nip(fe), m, asz, nb, d, e;
    ord_t vtrc, vact, act;
    const coeff_t* S = NULL;
    coeff_t *tmp = NULL, *ad;
    oarrdss_t vpack;
    const oarrdss_t* vuse = val;
    int st;

    if (val == NULL || fe == NULL || dgob_check_kind(val) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (ip >= nip){
        return OTI_ERR_INDEX;
    }
    if (!(a->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (oarrdss_nrows(val) != feoarrdss_nrows(fe) || oarrdss_ncols(val) != feoarrdss_ncols(fe)){
        return OTI_ERR_SIZE;
    }
    if (val == a){
        return OTI_ERR_ARGUMENT;
    }

    oarrdss_init_empty(&vpack);
    if (!dgob_canon(val)){
        dgob_shape_t Sv = dgob_shape_f(val);
        st = dgob_pack(val, &Sv, &vpack);
        if (st != OTI_OK){
            return st;
        }
        vuse = &vpack;
    }

    vtrc = oarrdss_trc_order(vuse);
    vact = oarrdss_act_order(vuse);
    st   = oarrdss_grow_layout(a, oarrdss_bases(vuse), oarrdss_nbases(vuse), vtrc);
    if (st == OTI_OK){
        st = dggs_in_layout(vuse, a, &S, &tmp);
    }
    if (st != OTI_OK){
        oarrdss_free(&vpack);
        return st;
    }

    m   = oarrdss_ncols(a);
    asz = oarrdss_size(a);
    ad  = oarrdss_data(a);
    nb  = dggs_nblocks(a);
    for (d = 0; d < nb; d++){
        coeff_t* D = ad + d * asz + ip;
        const coeff_t* Sd = S + d * m;
        for (e = 0; e < m; e++){
            D[e * nip] = Sd[e];
        }
    }

    act = (vact < vtrc) ? vact : vtrc;
    if (act > oarrdss_act_order(a)){
        oarrdss_set_act_order(a, act);
    }
    free(tmp);
    oarrdss_free(&vpack);
    return OTI_OK;
}

static int dggs_slice_index_ok(uint64_t start, uint64_t count, int64_t step, uint64_t bound){
    uint64_t mag, span;
    if (count == 0){ return 1; }
    if (start >= bound){ return 0; }
    if (step == 0 || count == 1){ return 1; }
    mag  = (step > 0) ? (uint64_t)step : (uint64_t)(-(step + 1)) + 1u;
    span = (step > 0) ? (bound - 1u - start) / mag : start / mag;
    return count - 1u <= span;
}

int feoarrdss_get_slice_to(const feoarrdss_t* fe, uint64_t i0, uint64_t ni, int64_t istep,
                           uint64_t j0, uint64_t nj, int64_t jstep, feoarrdss_t* res){
    uint64_t nr = feoarrdss_nrows(fe), nc = feoarrdss_ncols(fe), nip = feoarrdss_nip(fe);
    uint64_t n = 0, ii, jj, *cols = NULL;
    feoarrdss_t tmp;
    feoarrdss_t* out;
    int st;

    if (res == fe){
        return OTI_ERR_ARGUMENT;
    }
    if (!dggs_slice_index_ok(i0, (nj > 0) ? ni : 0, istep, nr)
        || !dggs_slice_index_ok(j0, (ni > 0) ? nj : 0, jstep, nc)){
        return OTI_ERR_INDEX;
    }
    st = dggs_shape_size(ni, nj, &n);
    if (st == OTI_OK){
        st = dggs_check(oarrdss_nbases(&fe->arr), oarrdss_trc_order(&fe->arr), ni, nj, nip);
    }
    if (st != OTI_OK){
        return st;
    }
    if (n > SIZE_MAX / sizeof(uint64_t) - 1){
        return OTI_ERR_MEMORY;
    }
    cols = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);
    if (cols == NULL){
        return OTI_ERR_MEMORY;
    }

    for (jj = 0; jj < nj; jj++){
        uint64_t j = (uint64_t)((int64_t)j0 + (int64_t)jj * jstep);
        for (ii = 0; ii < ni; ii++){
            uint64_t i = (uint64_t)((int64_t)i0 + (int64_t)ii * istep);
            cols[ii + jj * ni] = i + j * nr;
        }
    }

    feoarrdss_init_empty(&tmp);
    out = dggs_res_direct(res) ? res : &tmp;
    st  = dggs_gather_cols(&fe->arr, cols, n, &out->arr);
    if (st == OTI_OK){
        dggs_label(out, ni, nj, nip);
    }
    if (st == OTI_OK && out == &tmp){
        st = dggs_store(&tmp, res);
    }
    feoarrdss_free(&tmp);
    free(cols);
    return st;
}

int feoarrdss_set_slice(const feoarrdss_t* val, uint64_t i0, uint64_t ni, int64_t istep,
                        uint64_t j0, uint64_t nj, int64_t jstep, feoarrdss_t* fe){
    uint64_t nr = feoarrdss_nrows(fe), nc = feoarrdss_ncols(fe), nip = feoarrdss_nip(fe);
    uint64_t n = 0, ii, jj, *dst_cols = NULL, *src_cols = NULL;
    int bcast = (feoarrdss_nrows(val) == 1 && feoarrdss_ncols(val) == 1 && (ni != 1 || nj != 1));
    int st;

    if (val == fe){
        return OTI_ERR_ARGUMENT;
    }
    if (feoarrdss_nip(val) != nip
        || (!bcast && (feoarrdss_nrows(val) != ni || feoarrdss_ncols(val) != nj))){
        return OTI_ERR_SIZE;
    }
    if (ni == 0 || nj == 0){
        return OTI_OK;
    }
    if (!dggs_slice_index_ok(i0, ni, istep, nr) || !dggs_slice_index_ok(j0, nj, jstep, nc)){
        return OTI_ERR_INDEX;
    }
    st = dggs_shape_size(ni, nj, &n);
    if (st != OTI_OK || n > SIZE_MAX / sizeof(uint64_t) - 1){
        return OTI_ERR_MEMORY;
    }
    dst_cols = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);
    if (dst_cols == NULL){
        return OTI_ERR_MEMORY;
    }
    for (jj = 0; jj < nj; jj++){
        uint64_t j = (uint64_t)((int64_t)j0 + (int64_t)jj * jstep);
        for (ii = 0; ii < ni; ii++){
            uint64_t i = (uint64_t)((int64_t)i0 + (int64_t)ii * istep);
            dst_cols[ii + jj * ni] = i + j * nr;
        }
    }
    if (bcast){
        src_cols = (uint64_t*)calloc((size_t)n + 1, sizeof(uint64_t));
        if (src_cols == NULL){
            free(dst_cols);
            return OTI_ERR_MEMORY;
        }
    }
    st = dggs_scatter_cols(&val->arr, src_cols, dst_cols, n, &fe->arr);
    free(dst_cols);
    free(src_cols);
    return st;
}

int feoarrdss_set_ijk_o(const dssotinum_t* num, uint64_t i, uint64_t j, uint64_t ip,
                        feoarrdss_t* fe){
    nd_index_t key[3];
    if (i >= feoarrdss_nrows(fe) || j >= feoarrdss_ncols(fe) || ip >= feoarrdss_nip(fe)){
        return OTI_ERR_INDEX;
    }
    key[0].kind = ND_IDX_INT; key[0].has = 0; key[0].start = (int64_t)ip;
    key[0].stop = 0; key[0].step = 0; key[0].arr = NULL;
    key[1].kind = ND_IDX_INT; key[1].has = 0; key[1].start = (int64_t)i;
    key[1].stop = 0; key[1].step = 0; key[1].arr = NULL;
    key[2].kind = ND_IDX_INT; key[2].has = 0; key[2].start = (int64_t)j;
    key[2].stop = 0; key[2].step = 0; key[2].arr = NULL;
    return oarrdss_index_set_o(&fe->arr, 3, key, num);
}

int feoarrdss_set_ijk_r(coeff_t val, uint64_t i, uint64_t j, uint64_t ip, feoarrdss_t* fe){
    nd_index_t key[3];
    if (i >= feoarrdss_nrows(fe) || j >= feoarrdss_ncols(fe) || ip >= feoarrdss_nip(fe)){
        return OTI_ERR_INDEX;
    }
    key[0].kind = ND_IDX_INT; key[0].has = 0; key[0].start = (int64_t)ip;
    key[0].stop = 0; key[0].step = 0; key[0].arr = NULL;
    key[1].kind = ND_IDX_INT; key[1].has = 0; key[1].start = (int64_t)i;
    key[1].stop = 0; key[1].step = 0; key[1].arr = NULL;
    key[2].kind = ND_IDX_INT; key[2].has = 0; key[2].start = (int64_t)j;
    key[2].stop = 0; key[2].step = 0; key[2].arr = NULL;
    return oarrdss_index_set_r(&fe->arr, 3, key, val);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     BROADCASTS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

int feoarrdss_from_oarrdss_to(const oarrdss_t* arr, uint64_t nip, feoarrdss_t* res){
    oarrdss_t apack;
    const oarrdss_t* a = arr;
    uint64_t nb, m, d, e, t, rsz;
    const coeff_t* S;
    coeff_t* D;
    dgob_shape_t Ssh;
    feoarrdss_t tmp;
    feoarrdss_t* out;
    int st;

    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    oarrdss_init_empty(&apack);
    if (!dgob_block_layout_ok(arr, ND_LAYOUT_F)){
        dgob_shape_t Sa = dgob_shape_f(arr);
        st = dgob_pack(arr, &Sa, &apack);
        if (st != OTI_OK){
            return st;
        }
        a = &apack;
    }

    nb = dggs_nblocks(a);
    m  = oarrdss_size(a);
    st = dggs_check(oarrdss_nbases(a), oarrdss_trc_order(a),
                    oarrdss_nrows(a), oarrdss_ncols(a), nip);
    if (st != OTI_OK){
        oarrdss_free(&apack);
        return st;
    }

    feoarrdss_init_empty(&tmp);
    out = (arr == &res->arr || !dggs_res_direct(res)) ? &tmp : res;

    Ssh.sdim   = 3;
    Ssh.layout = ND_LAYOUT_F;
    Ssh.ext[0] = nip;
    Ssh.ext[1] = oarrdss_nrows(a);
    Ssh.ext[2] = oarrdss_ncols(a);
    st = dgob_result_shape_kind(&out->arr, dgob_kind_of(a), oarrdss_bases(a), oarrdss_nbases(a),
                                &Ssh, oarrdss_trc_order(a), NULL);
    if (st == OTI_OK){
        rsz = oarrdss_size(&out->arr);
        for (d = 0; d < nb; d++){
            S = oarrdss_data(a) + d * m;
            D = oarrdss_data(&out->arr) + d * rsz;
            for (e = 0; e < m; e++){
                for (t = 0; t < nip; t++){
                    D[e * nip + t] = S[e];
                }
            }
        }
        oarrdss_set_act_order(&out->arr, oarrdss_act_order(a));
        dggs_label(out, oarrdss_nrows(a), oarrdss_ncols(a), nip);
    }

    oarrdss_free(&apack);
    if (st == OTI_OK && out == &tmp){
        st = dggs_store(&tmp, res);
    }
    feoarrdss_free(&tmp);
    return st;
}

int feoarrdss_bcast_to(const feoarrdss_t* num, uint64_t nrows, uint64_t ncols, feoarrdss_t* res){
    uint64_t n = 0, nip = feoarrdss_nip(num);
    uint64_t* cols;
    feoarrdss_t tmp;
    feoarrdss_t* out;
    int st;

    if (num == res){
        return OTI_ERR_ARGUMENT;
    }
    if (feoarrdss_nrows(num) != 1 || feoarrdss_ncols(num) != 1){
        return OTI_ERR_SIZE;
    }
    st = dggs_shape_size(nrows, ncols, &n);
    if (st == OTI_OK){
        st = dggs_check(oarrdss_nbases(&num->arr), oarrdss_trc_order(&num->arr),
                        nrows, ncols, nip);
    }
    if (st != OTI_OK){
        return st;
    }
    if (n > SIZE_MAX / sizeof(uint64_t) - 1){
        return OTI_ERR_MEMORY;
    }
    cols = (uint64_t*)calloc((size_t)n + 1, sizeof(uint64_t));
    if (cols == NULL){
        return OTI_ERR_MEMORY;
    }

    feoarrdss_init_empty(&tmp);
    out = dggs_res_direct(res) ? res : &tmp;
    st  = dggs_gather_cols(&num->arr, cols, n, &out->arr);
    if (st == OTI_OK){
        dggs_label(out, nrows, ncols, nip);
    }
    if (st == OTI_OK && out == &tmp){
        st = dggs_store(&tmp, res);
    }
    feoarrdss_free(&tmp);
    free(cols);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     LINEAR ALGEBRA     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

static void dggs_mm_blk(const coeff_t* Ai, const coeff_t* Bj, coeff_t* Rd,
                        uint64_t n, uint64_t q, uint64_t m, uint64_t nip){
    uint64_t c, s, r, t;
    for (c = 0; c < m; c++){
        for (s = 0; s < q; s++){
            const coeff_t* Bc = Bj + (s + c * q) * nip;
            for (r = 0; r < n; r++){
                const coeff_t* Ac = Ai + (r + s * n) * nip;
                coeff_t* Rc = Rd + (r + c * n) * nip;
                for (t = 0; t < nip; t++){
                    Rc[t] += Ac[t] * Bc[t];
                }
            }
        }
    }
}

int feoarrdss_transpose_to(const feoarrdss_t* fe, feoarrdss_t* res){
    uint64_t n = feoarrdss_nrows(fe), m = feoarrdss_ncols(fe), nip = feoarrdss_nip(fe);
    uint64_t r, c, nm = 0;
    uint64_t* cols;
    feoarrdss_t tmp;
    int st;

    st = dggs_shape_size(n, m, &nm);
    if (st != OTI_OK || nm > SIZE_MAX / sizeof(uint64_t) - 1){
        return OTI_ERR_MEMORY;
    }
    cols = (uint64_t*)malloc((size_t)nm * sizeof(uint64_t) + 1);
    if (cols == NULL){
        return OTI_ERR_MEMORY;
    }
    for (c = 0; c < n; c++){
        for (r = 0; r < m; r++){
            cols[r + c * m] = c + r * n;
        }
    }

    feoarrdss_init_empty(&tmp);
    st = dggs_gather_cols(&fe->arr, cols, nm, &tmp.arr);
    if (st == OTI_OK){
        dggs_label(&tmp, m, n, nip);
        st = dggs_store(&tmp, res);
    }
    feoarrdss_free(&tmp);
    free(cols);
    return st;
}

int feoarrdss_matmul_FF_to(const feoarrdss_t* a, const feoarrdss_t* b, feoarrdss_t* res){
    uint64_t n, q, m, nip, sa, sb, nm = 0, sr = 0;
    bases_t ka, kb, nu, u;
    ord_t atrc, btrc, trc, atop, btop, p, qq, top_p;
    dgok_pair_plan_t plan;
    dgob_shape_t Ssh;
    feoarrdss_t out;
    const coeff_t *Ad, *Bd;
    coeff_t* Rd;
    int st;

    if (a == NULL || b == NULL || res == NULL
        || dgob_check_kind(&a->arr) != OTI_OK || dgob_check_kind(&b->arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    n   = feoarrdss_nrows(a);
    q   = feoarrdss_ncols(a);
    m   = feoarrdss_ncols(b);
    nip = feoarrdss_nip(a);
    if (feoarrdss_nrows(b) != q || feoarrdss_nip(b) != nip){
        return OTI_LINALG_ERR_SIZE;
    }

    st = dggs_shape_size(n, m, &nm);
    if (st == OTI_OK){
        st = dggs_shape_size(nip, nm, &sr);
    }
    if (st != OTI_OK){
        return st;
    }

    sa   = oarrdss_size(&a->arr);
    sb   = oarrdss_size(&b->arr);
    ka   = oarrdss_nbases(&a->arr);
    kb   = oarrdss_nbases(&b->arr);
    atrc = oarrdss_trc_order(&a->arr);
    btrc = oarrdss_trc_order(&b->arr);
    trc  = (atrc > btrc) ? atrc : btrc;
    atop = (oarrdss_act_order(&a->arr) < atrc) ? oarrdss_act_order(&a->arr) : atrc;
    btop = (oarrdss_act_order(&b->arr) < btrc) ? oarrdss_act_order(&b->arr) : btrc;
    top_p = ((unsigned)atop + (unsigned)btop < (unsigned)trc) ? (ord_t)(atop + btop) : trc;

    st = dgok_pair_init(&a->arr, &b->arr, &plan);
    if (st != OTI_OK){
        return st;
    }
    nu = plan.nu;

    Ssh.sdim   = 3;
    Ssh.layout = ND_LAYOUT_F;
    Ssh.ext[0] = nip;
    Ssh.ext[1] = n;
    Ssh.ext[2] = m;

    feoarrdss_init_empty(&out);
    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(&a->arr)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        size_t reals = 0;
        st = dgob_result_shape_kind(&out.arr, plan.kind, ub, nu, &Ssh, trc, &reals);
        if (st == OTI_OK && reals > 0){
            memset(oarrdss_data(&out.arr), 0, reals * sizeof(coeff_t));
        }
    }
    if (st != OTI_OK){
        dgok_pair_free(&plan);
        feoarrdss_free(&out);
        return st;
    }

    Ad = oarrdss_data(&a->arr);
    Bd = oarrdss_data(&b->arr);
    Rd = oarrdss_data(&out.arr);

    if (sr > 0 && q > 0){
        int a0_nz = !dggs_all_zero(Ad, sa);
        int b0_nz = !dggs_all_zero(Bd, sb);

        if (a0_nz && b0_nz){
            dggs_mm_blk(Ad, Bd, Rd, n, q, m, nip);
        }

        for (u = 0; u < nu; u++){
            int32_t ua = plan.path0 ? (int32_t)u : plan.ia[u];
            int32_t ub = plan.path0 ? (int32_t)u : plan.ib[u];

            for (p = 1; p <= top_p; p++){
                coeff_t* Rp = Rd + oarrdss_block_index(nu, p, u) * sr;

                // q = 0 term: A0 * B(ub, p)
                if (ua >= 0 && p <= atop && b0_nz){
                    const coeff_t* Ap = Ad + oarrdss_block_index(ka, p, (bases_t)ua) * sa;
                    if (!dggs_all_zero(Ap, sa)){
                        dggs_mm_blk(Ap, Bd, Rp, n, q, m, nip);
                    }
                }
                if (ub >= 0 && p <= btop && a0_nz){
                    const coeff_t* Bp = Bd + oarrdss_block_index(kb, p, (bases_t)ub) * sb;
                    if (!dggs_all_zero(Bp, sb)){
                        dggs_mm_blk(Ad, Bp, Rp, n, q, m, nip);
                    }
                }
                // Cross-order diagonal terms: A(ua, qq) * B(ub, p - qq)
                if (ua >= 0 && ub >= 0){
                    ord_t qlo = (p > btop) ? (ord_t)(p - btop) : 1;
                    ord_t qhi = (p > 1) ? (ord_t)(p - 1) : 0;
                    if (atop < qhi){ qhi = atop; }
                    for (qq = qlo; qq <= qhi; qq++){
                        ord_t rr = (ord_t)(p - qq);
                        const coeff_t* Aq = Ad + oarrdss_block_index(ka, qq, (bases_t)ua) * sa;
                        const coeff_t* Br = Bd + oarrdss_block_index(kb, rr, (bases_t)ub) * sb;
                        if (!dggs_all_zero(Aq, sa) && !dggs_all_zero(Br, sb)){
                            dggs_mm_blk(Aq, Br, Rp, n, q, m, nip);
                        }
                    }
                }
            }
        }
    }

    oarrdss_set_act_order(&out.arr, top_p);
    dggs_label(&out, n, m, nip);
    dgok_pair_free(&plan);
    return dggs_store(&out, res);
}

int feoarrdss_matmul_FO_to(const feoarrdss_t* a, const oarrdss_t* b, feoarrdss_t* res){
    uint64_t n = feoarrdss_nrows(a), q = feoarrdss_ncols(a), m = oarrdss_ncols(b);
    uint64_t nip = feoarrdss_nip(a), nipn = 0, nm = 0;
    oarrdss_t av, bpack;
    const oarrdss_t* buse = b;
    feoarrdss_t out;
    int status;

    if (oarrdss_nrows(b) != q){
        return OTI_LINALG_ERR_SIZE;
    }
    status = dggs_shape_size(nip, n, &nipn);
    if (status == OTI_OK){
        status = dggs_shape_size(n, m, &nm);
    }
    if (status != OTI_OK){
        return status;
    }

    oarrdss_init_empty(&bpack);
    if (!dgob_canon(b)){
        dgob_shape_t Sb = dgob_shape_f(b);
        status = dgob_pack(b, &Sb, &bpack);
        if (status != OTI_OK){
            return status;
        }
        buse = &bpack;
    }

    feoarrdss_init_empty(&out);
    oarrdss_view_temp(&a->arr, nipn, q, &av);
    status = oarrdss_matmul_OO_to(&av, buse, &out.arr);
    oarrdss_free(&bpack);
    if (status == OTI_OK){
        dggs_label(&out, n, m, nip);
        status = dggs_store(&out, res);
    }
    feoarrdss_free(&out);
    return status;
}

int feoarrdss_matmul_OF_to(const oarrdss_t* a, const feoarrdss_t* b, feoarrdss_t* res){
    feoarrdss_t bt, rt;
    oarrdss_t at;
    int status;

    if (oarrdss_ncols(a) != feoarrdss_nrows(b)){
        return OTI_LINALG_ERR_SIZE;
    }

    feoarrdss_init_empty(&bt);
    feoarrdss_init_empty(&rt);
    oarrdss_init_empty(&at);

    status = feoarrdss_transpose_to(b, &bt);
    if (status == OTI_OK){
        status = oarrdss_transpose_to(a, &at);
    }
    if (status == OTI_OK){
        status = feoarrdss_matmul_FO_to(&bt, &at, &rt);
    }
    if (status == OTI_OK){
        status = feoarrdss_transpose_to(&rt, res);
    }
    feoarrdss_free(&bt);
    feoarrdss_free(&rt);
    oarrdss_free(&at);
    return status;
}

int feoarrdss_dot_product_FO_to(const feoarrdss_t* a, const oarrdss_t* b, feoarrdss_t* res){
    uint64_t N = oarrdss_ncols(&a->arr), nip = feoarrdss_nip(a);
    oarrdss_t av, bv, bpack;
    const oarrdss_t* buse = b;
    feoarrdss_t out;
    int status;

    if (oarrdss_size(b) != N){
        return OTI_LINALG_ERR_SIZE;
    }

    oarrdss_init_empty(&bpack);
    if (!dgob_canon(b)){
        dgob_shape_t Sb = dgob_shape_f(b);
        status = dgob_pack(b, &Sb, &bpack);
        if (status != OTI_OK){
            return status;
        }
        buse = &bpack;
    }

    feoarrdss_init_empty(&out);
    oarrdss_view_temp(&a->arr, nip, N, &av);
    oarrdss_view_temp(buse, N, 1, &bv);
    status = oarrdss_matmul_OO_to(&av, &bv, &out.arr);
    oarrdss_free(&bpack);
    if (status == OTI_OK){
        dggs_label(&out, 1, 1, nip);
        status = dggs_store(&out, res);
    }
    feoarrdss_free(&out);
    return status;
}

int feoarrdss_dot_product_FF_to(const feoarrdss_t* a, const feoarrdss_t* b, feoarrdss_t* res){
    uint64_t N = oarrdss_ncols(&a->arr), nip = feoarrdss_nip(a), nb, d, e, t, psz;
    const coeff_t* pd;
    coeff_t* od;
    oarrdss_t va, vb;
    feoarrdss_t prod, out;
    int status;

    if (oarrdss_ncols(&b->arr) != N || feoarrdss_nip(b) != nip){
        return OTI_LINALG_ERR_SIZE;
    }

    feoarrdss_init_empty(&prod);
    feoarrdss_init_empty(&out);
    oarrdss_view_temp(&a->arr, nip, N, &va);
    oarrdss_view_temp(&b->arr, nip, N, &vb);

    status = oarrdss_mul_OO_to(&va, &vb, &prod.arr);
    if (status == OTI_OK){
        status = feoarrdss_zeros_kind_to(dgob_kind_of(&prod.arr), oarrdss_bases(&prod.arr),
                                         oarrdss_nbases(&prod.arr), 1, 1, nip,
                                         oarrdss_trc_order(&prod.arr), &out);
    }
    if (status != OTI_OK){
        feoarrdss_free(&prod);
        feoarrdss_free(&out);
        return status;
    }

    nb  = dggs_nblocks(&prod.arr);
    psz = oarrdss_size(&prod.arr);
    pd  = oarrdss_data(&prod.arr);
    od  = oarrdss_data(&out.arr);
    oarrdss_set_act_order(&out.arr, oarrdss_act_order(&prod.arr));

    for (d = 0; d < nb; d++){
        const coeff_t* S = pd + d * psz;
        coeff_t* D = od + d * nip;
        for (e = 0; e < N; e++){
            for (t = 0; t < nip; t++){
                D[t] += S[e * nip + t];
            }
        }
    }

    status = dggs_store(&out, res);
    feoarrdss_free(&prod);
    return status;
}

int feoarrdss_integrate_to(const feoarrdss_t* val, const feoarrdss_t* w, oarrdss_t* res){
    oarrdss_t wv, vv, local;
    oarrdss_t* out;
    int status;

    if (res == NULL || !(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (feoarrdss_nrows(w) != 1 || feoarrdss_ncols(w) != 1
        || feoarrdss_nip(w) != feoarrdss_nip(val)){
        return OTI_LINALG_ERR_SIZE;
    }

    oarrdss_init_empty(&local);
    out = dgob_res_direct(res) ? res : &local;
    oarrdss_view_temp(&w->arr, 1, feoarrdss_nip(w), &wv);
    oarrdss_view_temp(&val->arr, feoarrdss_nip(val), oarrdss_ncols(&val->arr), &vv);

    status = oarrdss_matmul_OO_to(&wv, &vv, out);
    if (status == OTI_OK){
        oarrdss_set_matrix_shape(out, feoarrdss_nrows(val), feoarrdss_ncols(val));
        if (out == &local){
            status = dgob_store(&local, res);
        }
    } else {
        oarrdss_free(&local);
    }
    return status;
}

static int dggs_entry(const feoarrdss_t* fe, uint64_t i, uint64_t j, oarrdss_t* out){
    uint64_t col = i + j * feoarrdss_nrows(fe);
    return dggs_gather_cols(&fe->arr, &col, 1, out);
}

static int dggs_cross2(const oarrdss_t* x, const oarrdss_t* y, const oarrdss_t* u,
                       const oarrdss_t* v, oarrdss_t* out){
    oarrdss_t t1, t2;
    int st;

    oarrdss_init_empty(&t1);
    oarrdss_init_empty(&t2);
    st = oarrdss_mul_OO_to(x, y, &t1);
    if (st == OTI_OK){
        st = oarrdss_mul_OO_to(u, v, &t2);
    }
    if (st == OTI_OK){
        st = oarrdss_sub_OO_to(&t1, &t2, out);
    }
    oarrdss_free(&t1);
    oarrdss_free(&t2);
    return st;
}

static int dggs_closed_form(const feoarrdss_t* fe, feoarrdss_t* det, feoarrdss_t* inv, int check){
    uint64_t n = feoarrdss_nrows(fe), r, c, nip = feoarrdss_nip(fe);
    oarrdss_t E[9], C[9], d, rd, t;
    feoarrdss_t out;
    int st = OTI_OK;

    oarrdss_init_empty(&d);
    oarrdss_init_empty(&rd);
    oarrdss_init_empty(&t);
    feoarrdss_init_empty(&out);
    for (r = 0; r < 9; r++){
        oarrdss_init_empty(&E[r]);
        oarrdss_init_empty(&C[r]);
    }

    for (c = 0; c < n && st == OTI_OK; c++){
        for (r = 0; r < n && st == OTI_OK; r++){
            st = dggs_entry(fe, r, c, &E[r + 3 * c]);
        }
    }

    if (st == OTI_OK && n == 1){
        st = oarrdss_copy_to(&E[0], &d);
        if (st == OTI_OK){
            int64_t sh[1] = {(int64_t)nip};
            st = oarrdss_zeros_nd_kind_to(dgob_kind_of(&fe->arr), NULL, 0, 1, sh, ND_LAYOUT_F, 0,
                                          &C[0]);
            for (r = 0; st == OTI_OK && r < nip; r++){
                oarrdss_data(&C[0])[r] = 1.0;
            }
        }
    } else if (st == OTI_OK && n == 2){
        st = oarrdss_copy_to(&E[1 + 3], &C[0]);
        if (st == OTI_OK){ st = oarrdss_neg_to(&E[1], &C[3]); }
        if (st == OTI_OK){ st = oarrdss_neg_to(&E[3], &C[1]); }
        if (st == OTI_OK){ st = oarrdss_copy_to(&E[0], &C[1 + 3]); }
        if (st == OTI_OK){ st = dggs_cross2(&E[0], &E[1 + 3], &E[3], &E[1], &d); }
    } else if (st == OTI_OK){
        for (r = 0; r < 3 && st == OTI_OK; r++){
            uint64_t r1 = (r + 1) % 3, r2 = (r + 2) % 3;
            for (c = 0; c < 3 && st == OTI_OK; c++){
                uint64_t c1 = (c + 1) % 3, c2 = (c + 2) % 3;
                st = dggs_cross2(&E[r1 + 3 * c1], &E[r2 + 3 * c2],
                                 &E[r1 + 3 * c2], &E[r2 + 3 * c1], &C[r + 3 * c]);
            }
        }
        if (st == OTI_OK){
            st = oarrdss_mul_OO_to(&E[0], &C[0], &d);
        }
        for (c = 1; c < 3 && st == OTI_OK; c++){
            st = oarrdss_mul_OO_to(&E[3 * c], &C[3 * c], &t);
            if (st == OTI_OK){
                st = oarrdss_sum_OO_to(&d, &t, &d);
            }
        }
    }

    for (r = 0; check && st == OTI_OK && r < nip; r++){
        if (oarrdss_data(&d)[r] == 0.0){
            st = dggs_small_info(oarrdss_data(&fe->arr) + r, (int64_t)nip, n);
        }
    }

    if (st == OTI_OK && det != NULL){
        st = oarrdss_copy_to(&d, &out.arr);
        if (st == OTI_OK){
            oarrdss_set_act_order(&out.arr, (oarrdss_nbases(&out.arr) == 0)
                                  ? 0 : oarrdss_trc_order(&out.arr));
            dggs_label(&out, 1, 1, nip);
            st = dggs_store(&out, det);
        }
    }

    if (st == OTI_OK && inv != NULL){
        st = feoarrdss_zeros_kind_to(dgob_kind_of(&fe->arr), NULL, 0, n, n, nip, 0, &out);
        if (st == OTI_OK){
            st = oarrdss_div_rO_to(1.0, &d, &rd);
        }
        for (c = 0; c < n && st == OTI_OK; c++){
            for (r = 0; r < n && st == OTI_OK; r++){
                uint64_t col = r + c * n;
                st = oarrdss_mul_OO_to(&C[c + 3 * r], &rd, &t);
                if (st == OTI_OK){
                    st = dggs_scatter_cols(&t, NULL, &col, 1, &out.arr);
                }
            }
        }
        if (st == OTI_OK){
            st = dggs_store(&out, inv);
        }
    }

    for (r = 0; r < 9; r++){
        oarrdss_free(&E[r]);
        oarrdss_free(&C[r]);
    }
    oarrdss_free(&d);
    oarrdss_free(&rd);
    oarrdss_free(&t);
    feoarrdss_free(&out);
    return st;
}

int feoarrdss_det_ex_to(const feoarrdss_t* fe, int32_t singular, feoarrdss_t* res){
    uint64_t n = feoarrdss_nrows(fe), ip;
    feoarrdss_t out;
    oarrdss_t A;
    int status;

    if (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT){
        return OTI_ERR_ARGUMENT;
    }
    if (res == NULL || !(res->arr.blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (feoarrdss_ncols(fe) != n){
        return OTI_LINALG_ERR_SIZE;
    }
    if (n >= 1 && n <= 3){
        return dggs_closed_form(fe, res, NULL, singular == OARR_DET_ERROR);
    }

    feoarrdss_init_empty(&out);
    if (n == 0){
        status = feoarrdss_zeros_kind_to(dgob_kind_of(&fe->arr), oarrdss_bases(&fe->arr),
                                         oarrdss_nbases(&fe->arr), 1, 1, feoarrdss_nip(fe),
                                         oarrdss_trc_order(&fe->arr), &out);
        for (ip = 0; ip < feoarrdss_nip(fe) && status == OTI_OK; ip++){
            oarrdss_data(&out.arr)[ip] = 1.0;
        }
    } else {
        dggs_stack(fe, &A);
        status = oarrdss_det_nd_to(&A, singular, &out.arr);
        if (status == OTI_OK && oarrdss_nbases(&fe->arr) > 0){
            oarrdss_set_act_order(&out.arr, oarrdss_trc_order(&fe->arr));
        }
    }
    if (status == OTI_OK){
        dggs_label(&out, 1, 1, feoarrdss_nip(fe));
        status = dggs_store(&out, res);
    }
    feoarrdss_free(&out);
    return status;
}

int feoarrdss_det_to(const feoarrdss_t* fe, feoarrdss_t* res){
    return feoarrdss_det_ex_to(fe, OARR_DET_ERROR, res);
}

int feoarrdss_inv_to(const feoarrdss_t* fe, feoarrdss_t* res){
    uint64_t n = feoarrdss_nrows(fe);
    feoarrdss_t out;
    oarrdss_t A;
    int status;

    if (res == NULL || !(res->arr.blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (feoarrdss_ncols(fe) != n){
        return OTI_LINALG_ERR_SIZE;
    }
    if (n == 0){
        return feoarrdss_zeros_kind_to(dgob_kind_of(&fe->arr), oarrdss_bases(&fe->arr),
                                       oarrdss_nbases(&fe->arr), 0, 0, feoarrdss_nip(fe),
                                       oarrdss_trc_order(&fe->arr), res);
    }
    if (n >= 1 && n <= 3){
        return dggs_closed_form(fe, NULL, res, 1);
    }

    feoarrdss_init_empty(&out);
    dggs_stack(fe, &A);
    status = oarrdss_inv_to(&A, &out.arr);
    if (status == OTI_OK && oarrdss_nbases(&fe->arr) > 0){
        oarrdss_set_act_order(&out.arr, oarrdss_trc_order(&fe->arr));
    }
    if (status == OTI_OK){
        dggs_label(&out, n, n, feoarrdss_nip(fe));
        status = dggs_store(&out, res);
    }
    feoarrdss_free(&out);
    return status;
}

int feoarrdss_solve_to(const feoarrdss_t* K, const feoarrdss_t* b, feoarrdss_t* x){
    uint64_t n = feoarrdss_nrows(K), m = feoarrdss_ncols(b), nip = feoarrdss_nip(K);
    feoarrdss_t out;
    oarrdss_t Kv, bv;
    int status;

    if (x == NULL || !(x->arr.blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (feoarrdss_ncols(K) != n || feoarrdss_nrows(b) != n || feoarrdss_nip(b) != nip){
        return OTI_LINALG_ERR_SIZE;
    }

    feoarrdss_init_empty(&out);
    dggs_stack(K, &Kv);
    dggs_stack(b, &bv);
    status = oarrdss_solve_to(&Kv, &bv, &out.arr);
    if (status == OTI_OK){
        dggs_label(&out, n, m, nip);
        status = dggs_store(&out, x);
    }
    feoarrdss_free(&out);
    return status;
}
