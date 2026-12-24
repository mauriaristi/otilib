// Semi-sparse Gauss-point types, unified layout (Phase 8, mirroring src/c/dense/gauss/gauss.c).
// A feoarrss_t embeds one oarrss_t whose blocks descriptor is (nblocks, nip, nrows, ncols) in F order
// inside a block (OARR_GAUSS). Every scratch buffer is allocated and freed within the call.


static int fe_alloc(size_t n, int zero, coeff_t** out){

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


static int fe_alloc_bases(size_t n, bases_t** out){

    bases_t* p;

    *out = NULL;

    if (n > SIZE_MAX / sizeof(bases_t) - 1){
        return OTI_ERR_MEMORY;
    }

    p = (bases_t*)malloc(n * sizeof(bases_t) + 1);

    if (p == NULL){
        return OTI_ERR_MEMORY;
    }

    *out = p;

    return OTI_OK;

}


static inline uint64_t fe_nblocks(const oarrss_t* a){

    return 1 + (uint64_t)sshelp_ndir_total(oarrss_nbases(a), oarrss_trc_order(a));

}


static int fe_check(uint64_t nblocks, uint64_t nrows, uint64_t ncols, uint64_t nip){

    oarrss_shape_t S;
    uint64_t size = 0;

    S.sdim   = 3;
    S.layout = ND_LAYOUT_F;
    S.ext[0] = nip;
    S.ext[1] = nrows;
    S.ext[2] = ncols;

    if (oarrss_shape_size_s(&S, &size) != OTI_OK){
        return OTI_ERR_MEMORY;
    }

    return oarrss_layout_ok(nblocks, &S);

}


static void fe_label(feoarrss_t* fe, uint64_t nrows, uint64_t ncols, uint64_t nip){

    oarrss_shape_t S;

    S.sdim   = 3;
    S.layout = ND_LAYOUT_F;
    S.ext[0] = nip;
    S.ext[1] = nrows;
    S.ext[2] = ncols;

    oarrss_set_layout_s(&fe->arr, (uint64_t)fe->arr.blocks.shape[0], &S);
    fe->arr.flags |= OARR_GAUSS;

}


static void fe_move(feoarrss_t* tmp, feoarrss_t* res){

    feoarrss_free(res);
    oarrss_take(&tmp->arr, &res->arr);
    feoarrss_init_empty(tmp);

}


static inline int fe_res_direct(const feoarrss_t* res){

    return res != NULL && (res->arr.blocks.flags & ND_WRITEABLE) && !oarrss_is_shared(&res->arr);

}


static int fe_store(feoarrss_t* tmp, feoarrss_t* res){

    int status;

    if (res == NULL || !(res->arr.blocks.flags & ND_WRITEABLE)){
        status = OTI_ERR_READONLY;
    } else if (oarrss_is_shared(&res->arr)){
        status = oarrss_same_shape(&tmp->arr, &res->arr)
                 ? oarrss_assign_to(&tmp->arr, &res->arr) : OTI_ERR_BUSY;
    } else {
        fe_move(tmp, res);
        return OTI_OK;
    }

    feoarrss_free(tmp);

    return status;

}


static void fe_stack(const feoarrss_t* fe, oarrss_t* v){

    oarrss_take(&fe->arr, v);
    v->blocks.flags &= ~(ND_RETAINED | ND_EXPORTED);
    v->cap   = 0;
    v->flags = 0;

}


static int fe_positions(const bases_t* sub, bases_t ksub, const bases_t* sup, bases_t ksup,
                        bases_t* pos){

    bases_t i, u = 0;

    for (i = 0; i < ksub; i++){
        while (u < ksup && sup[u] < sub[i]){
            u++;
        }
        if (u == ksup || sup[u] != sub[i]){
            return OTI_ERR_INDEX;
        }
        pos[i] = u;
    }

    return OTI_OK;

}


static int fe_in_layout(const oarrss_t* src, const bases_t* bases, bases_t k, ord_t trc,
                        const coeff_t** out, coeff_t** tmp){

    bases_t* pos = NULL;
    bases_t sk = oarrss_nbases(src);
    ord_t strc = oarrss_trc_order(src);
    size_t nbytes = 0;
    int st;

    *tmp = NULL;
    *out = NULL;

    if (sk == k && strc == trc){
        *out = oarrss_data(src);
        return OTI_OK;
    }

    st = oarrss_databytes(k, trc, oarrss_size(src), &nbytes);

    if (st == OTI_OK){
        st = fe_alloc_bases(sk, &pos);
    }

    if (st == OTI_OK){
        st = fe_alloc(nbytes / sizeof(coeff_t), 0, tmp);
    }

    if (st == OTI_OK){
        st = fe_positions(oarrss_bases(src), sk, bases, k, pos);
    }

    if (st == OTI_OK){
        st = oarrss_kernel_expand(src, pos, k, trc, *tmp);
    }

    free(pos);

    if (st != OTI_OK){
        free(*tmp);
        *tmp = NULL;
        return st;
    }

    *out = *tmp;

    return OTI_OK;

}


static int fe_gather_cols(const oarrss_t* a, const uint64_t* cols, uint64_t n, oarrss_t* res){

    uint64_t nip = oarrss_nrows(a), asz = oarrss_size(a), nb = fe_nblocks(a), d, c;
    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a), act = oarrss_act_order(a);
    oarrss_shape_t S = oarrss_shape2(nip, n, ND_LAYOUT_F);
    const coeff_t* ad = oarrss_data(a);
    coeff_t* rd;
    uint64_t rsz;
    int st;

    st = oarrss_result_shape_s(res, oarrss_bases(a), k, &S, trc, NULL);

    if (st != OTI_OK){
        return st;
    }

    oarrss_set_act_order(res, act);
    rd  = oarrss_data(res);
    rsz = oarrss_size(res);

    for (d = 0; d < nb; d++){
        for (c = 0; c < n; c++){
            memcpy(rd + d * rsz + c * nip, ad + d * asz + cols[c] * nip,
                   (size_t)nip * sizeof(coeff_t));
        }
    }

    return OTI_OK;

}


static int fe_scatter_cols(const oarrss_t* src, const uint64_t* src_cols, const uint64_t* dst_cols,
                           uint64_t n, oarrss_t* dst){

    uint64_t nip = oarrss_nrows(dst), dsz, ssz = oarrss_size(src), nb, d, c;
    ord_t strc = oarrss_trc_order(src), sact = oarrss_act_order(src);
    const coeff_t* S = NULL;
    coeff_t *tmp = NULL, *dd;
    ord_t act;
    int st = OTI_OK;

    if (dst == NULL || !(dst->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_nrows(src) != nip){
        return OTI_ERR_SIZE;
    }

    st = oarrss_assign_grow(dst, oarrss_bases(src), oarrss_nbases(src), strc);

    if (st != OTI_OK){
        return st;
    }

    st = fe_in_layout(src, oarrss_bases(dst), oarrss_nbases(dst), oarrss_trc_order(dst), &S, &tmp);

    if (st != OTI_OK){
        return st;
    }

    nb  = fe_nblocks(dst);
    dd  = oarrss_data(dst);
    dsz = oarrss_size(dst);

    for (d = 0; d < nb; d++){
        for (c = 0; c < n; c++){
            uint64_t cs = (src_cols == NULL) ? c : src_cols[c];
            memcpy(dd + d * dsz + dst_cols[c] * nip, S + d * ssz + cs * nip,
                   (size_t)nip * sizeof(coeff_t));
        }
    }

    act = (sact < strc) ? sact : strc;

    if (act > oarrss_act_order(dst)){
        oarrss_set_act_order(dst, act);
    }

    free(tmp);

    return OTI_OK;

}


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

void feoarrss_init_empty(feoarrss_t* fe){

    oarrss_init_empty(&fe->arr);
    fe_label(fe, 0, 0, 0);

}


feoarrss_t feoarrss_init(void){

    feoarrss_t fe;

    feoarrss_init_empty(&fe);

    return fe;

}


void feoarrss_move(feoarrss_t* src, feoarrss_t* res){

    if (src != res){
        fe_move(src, res);
    }

}


int feoarrss_zeros_to(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                      uint64_t nip, ord_t trc_order, feoarrss_t* res){

    int64_t sh[3];
    ndir_t nimag = 0;
    feoarrss_t tmp;
    feoarrss_t* out;
    int st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    st = ssoti_nimag_checked(k, trc_order, &nimag);

    if (st == OTI_OK){
        st = fe_check(1 + (uint64_t)nimag, nrows, ncols, nip);
    }

    if (st != OTI_OK){
        return st;
    }

    feoarrss_init_empty(&tmp);
    out   = fe_res_direct(res) ? res : &tmp;
    sh[0] = (int64_t)nip;
    sh[1] = (int64_t)nrows;
    sh[2] = (int64_t)ncols;
    st    = oarrss_zeros_nd_to(bases, k, 3, sh, ND_LAYOUT_F, trc_order, &out->arr);

    if (st == OTI_OK){
        fe_label(out, nrows, ncols, nip);
    }

    if (st == OTI_OK && out == &tmp){
        st = fe_store(&tmp, res);
    }

    feoarrss_free(&tmp);

    return st;

}


feoarrss_t feoarrss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                          uint64_t nip, ord_t trc_order){

    feoarrss_t fe;

    feoarrss_init_empty(&fe);

    if (feoarrss_zeros_to(bases, k, nrows, ncols, nip, trc_order, &fe) != OTI_OK){
        feoarrss_free(&fe);
    }

    return fe;

}


void feoarrss_free(feoarrss_t* fe){

    if (fe == NULL){
        return;
    }

    oarrss_free(&fe->arr);
    feoarrss_init_empty(fe);

}


int feoarrss_copy_to(const feoarrss_t* fe, feoarrss_t* res){

    int st;

    if (fe == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (fe == res){
        return (res->arr.blocks.flags & ND_WRITEABLE) ? OTI_OK : OTI_ERR_READONLY;
    }

    st = oarrss_copy_to(&fe->arr, &res->arr);

    if (st == OTI_OK){
        fe_label(res, feoarrss_nrows(fe), feoarrss_ncols(fe), feoarrss_nip(fe));
    }

    return st;

}


int feoarrss_grow(const bases_t* bases, bases_t k, ord_t trc_order, feoarrss_t* fe){

    if (fe == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (!(fe->arr.blocks.flags & ND_WRITEABLE)
        && !oti_meta_fits(fe->arr.meta, (int32_t)trc_order, (int32_t)k, bases)){
        return OTI_ERR_READONLY;
    }

    return oarrss_grow_layout(&fe->arr, bases, k, trc_order);

}


int feoarrss_set_shape(uint64_t nrows, uint64_t ncols, uint64_t nip, feoarrss_t* fe){

    uint64_t m = 0;

    if (fe == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_shape_size(nrows, ncols, &m) != OTI_OK
        || fe_check((uint64_t)fe->arr.blocks.shape[0], nrows, ncols, nip) != OTI_OK
        || oarrss_nrows(&fe->arr) != nip || oarrss_ncols(&fe->arr) != m){
        return OTI_ERR_SIZE;
    }

    if ((nrows != feoarrss_nrows(fe) || ncols != feoarrss_ncols(fe) || nip != feoarrss_nip(fe))
        && oarrss_is_shared(&fe->arr)){
        return OTI_ERR_BUSY;
    }

    fe_label(fe, nrows, ncols, nip);

    return OTI_OK;

}


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

int feoarrss_get_ip_to(uint64_t ip, const feoarrss_t* fe, oarrss_t* res){

    const oarrss_t* a = &fe->arr;
    uint64_t nip = feoarrss_nip(fe), m = oarrss_ncols(a), asz = oarrss_size(a);
    uint64_t nb = fe_nblocks(a), d, e;
    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a), act = oarrss_act_order(a);
    oarrss_shape_t S = oarrss_shape2(feoarrss_nrows(fe), feoarrss_ncols(fe), ND_LAYOUT_F);
    oarrss_t local;
    oarrss_t* out;
    const coeff_t* ad = oarrss_data(a);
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

    oarrss_init_empty(&local);
    out = oarrss_res_direct(res) ? res : &local;
    st  = oarrss_result_shape_s(out, oarrss_bases(a), k, &S, trc, NULL);

    if (st != OTI_OK){
        oarrss_free(&local);
        return st;
    }

    oarrss_set_act_order(out, act);
    rd = oarrss_data(out);

    for (d = 0; d < nb; d++){
        const coeff_t* Src = ad + d * asz + ip;
        coeff_t* Dst = rd + d * m;
        for (e = 0; e < m; e++){
            Dst[e] = Src[e * nip];
        }
    }

    if (out == &local){
        return oarrss_store(&local, res);
    }

    return OTI_OK;

}


int feoarrss_set_ip(const oarrss_t* val, uint64_t ip, feoarrss_t* fe){

    oarrss_t* a = &fe->arr;
    uint64_t nip = feoarrss_nip(fe), m, asz, nb, d, e;
    ord_t vtrc = oarrss_trc_order(val), vact = oarrss_act_order(val);
    const coeff_t* S = NULL;
    coeff_t *tmp = NULL, *ad;
    ord_t act;
    int st;

    if (ip >= nip){
        return OTI_ERR_INDEX;
    }

    if (oarrss_nrows(val) != feoarrss_nrows(fe) || oarrss_ncols(val) != feoarrss_ncols(fe)){
        return OTI_ERR_SIZE;
    }

    if (val == a){
        return OTI_ERR_ARGUMENT;
    }

    if (!(a->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    st = oarrss_assign_grow(a, oarrss_bases(val), oarrss_nbases(val), vtrc);

    if (st != OTI_OK){
        return st;
    }

    st = fe_in_layout(val, oarrss_bases(a), oarrss_nbases(a), oarrss_trc_order(a), &S, &tmp);

    if (st != OTI_OK){
        return st;
    }

    m   = oarrss_ncols(a);
    asz = oarrss_size(a);
    ad  = oarrss_data(a);
    nb  = fe_nblocks(a);

    for (d = 0; d < nb; d++){
        coeff_t* D = ad + d * asz + ip;
        const coeff_t* Sd = S + d * m;
        for (e = 0; e < m; e++){
            D[e * nip] = Sd[e];
        }
    }

    act = (vact < vtrc) ? vact : vtrc;

    if (act > oarrss_act_order(a)){
        oarrss_set_act_order(a, act);
    }

    free(tmp);

    return OTI_OK;

}


static int fe_slice_index_ok(uint64_t start, uint64_t count, int64_t step, uint64_t bound){

    uint64_t mag, span;

    if (count == 0){
        return 1;
    }

    if (start >= bound){
        return 0;
    }

    if (step == 0 || count == 1){
        return 1;
    }

    mag  = (step > 0) ? (uint64_t)step : (uint64_t)(-(step + 1)) + 1;
    span = (step > 0) ? (bound - 1 - start) / mag : start / mag;

    return count - 1 <= span;

}


int feoarrss_get_slice_to(const feoarrss_t* fe, uint64_t i0, uint64_t ni, int64_t istep,
                          uint64_t j0, uint64_t nj, int64_t jstep, feoarrss_t* res){

    uint64_t nr = feoarrss_nrows(fe), nc = feoarrss_ncols(fe), nip = feoarrss_nip(fe);
    uint64_t n = 0, ii, jj, *cols = NULL;
    feoarrss_t tmp;
    feoarrss_t* out;
    int st;

    if (res == fe){
        return OTI_ERR_ARGUMENT;
    }

    if (!fe_slice_index_ok(i0, (nj > 0) ? ni : 0, istep, nr)
        || !fe_slice_index_ok(j0, (ni > 0) ? nj : 0, jstep, nc)){
        return OTI_ERR_INDEX;
    }

    st = oarrss_shape_size(ni, nj, &n);

    if (st == OTI_OK){
        st = fe_check(fe_nblocks(&fe->arr), ni, nj, nip);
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
        uint64_t j = j0 + jj * (uint64_t)jstep;
        for (ii = 0; ii < ni; ii++){
            uint64_t i = i0 + ii * (uint64_t)istep;
            cols[ii + jj * ni] = i + j * nr;
        }
    }

    feoarrss_init_empty(&tmp);
    out = fe_res_direct(res) ? res : &tmp;
    st  = fe_gather_cols(&fe->arr, cols, n, &out->arr);

    if (st == OTI_OK){
        fe_label(out, ni, nj, nip);
    }

    if (st == OTI_OK && out == &tmp){
        st = fe_store(&tmp, res);
    }

    feoarrss_free(&tmp);
    free(cols);

    return st;

}


int feoarrss_set_slice(const feoarrss_t* val, uint64_t i0, uint64_t ni, int64_t istep, uint64_t j0,
                       uint64_t nj, int64_t jstep, feoarrss_t* fe){

    uint64_t nr = feoarrss_nrows(fe), nc = feoarrss_ncols(fe), nip = feoarrss_nip(fe);
    uint64_t n = 0, ii, jj, *dst_cols = NULL, *src_cols = NULL;
    int bcast = (feoarrss_nrows(val) == 1 && feoarrss_ncols(val) == 1 && (ni != 1 || nj != 1));
    int st;

    if (val == fe){
        return OTI_ERR_ARGUMENT;
    }

    if (feoarrss_nip(val) != nip
        || (!bcast && (feoarrss_nrows(val) != ni || feoarrss_ncols(val) != nj))){
        return OTI_ERR_SIZE;
    }

    if (ni == 0 || nj == 0){
        return OTI_OK;
    }

    if (!fe_slice_index_ok(i0, ni, istep, nr) || !fe_slice_index_ok(j0, nj, jstep, nc)){
        return OTI_ERR_INDEX;
    }

    st = oarrss_shape_size(ni, nj, &n);

    if (st != OTI_OK || n > SIZE_MAX / sizeof(uint64_t) - 1){
        return OTI_ERR_MEMORY;
    }

    dst_cols = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);

    if (dst_cols == NULL){
        return OTI_ERR_MEMORY;
    }

    for (jj = 0; jj < nj; jj++){
        uint64_t j = j0 + jj * (uint64_t)jstep;
        for (ii = 0; ii < ni; ii++){
            uint64_t i = i0 + ii * (uint64_t)istep;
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

    st = fe_scatter_cols(&val->arr, src_cols, dst_cols, n, &fe->arr);

    free(dst_cols);
    free(src_cols);

    return st;

}


int feoarrss_set_ijk_o(const ssotinum_t* num, uint64_t i, uint64_t j, uint64_t ip,
                       feoarrss_t* fe){

    nd_index_t key[3];

    if (i >= feoarrss_nrows(fe) || j >= feoarrss_ncols(fe) || ip >= feoarrss_nip(fe)){
        return OTI_ERR_INDEX;
    }

    key[0].kind = ND_IDX_INT; key[0].has = 0; key[0].start = (int64_t)ip;
    key[0].stop = 0; key[0].step = 0; key[0].arr = NULL;
    key[1].kind = ND_IDX_INT; key[1].has = 0; key[1].start = (int64_t)i;
    key[1].stop = 0; key[1].step = 0; key[1].arr = NULL;
    key[2].kind = ND_IDX_INT; key[2].has = 0; key[2].start = (int64_t)j;
    key[2].stop = 0; key[2].step = 0; key[2].arr = NULL;

    return oarrss_index_set_o(&fe->arr, 3, key, num);

}


int feoarrss_set_ijk_r(coeff_t val, uint64_t i, uint64_t j, uint64_t ip, feoarrss_t* fe){

    nd_index_t key[3];

    if (i >= feoarrss_nrows(fe) || j >= feoarrss_ncols(fe) || ip >= feoarrss_nip(fe)){
        return OTI_ERR_INDEX;
    }

    key[0].kind = ND_IDX_INT; key[0].has = 0; key[0].start = (int64_t)ip;
    key[0].stop = 0; key[0].step = 0; key[0].arr = NULL;
    key[1].kind = ND_IDX_INT; key[1].has = 0; key[1].start = (int64_t)i;
    key[1].stop = 0; key[1].step = 0; key[1].arr = NULL;
    key[2].kind = ND_IDX_INT; key[2].has = 0; key[2].start = (int64_t)j;
    key[2].stop = 0; key[2].step = 0; key[2].arr = NULL;

    return oarrss_index_set_r(&fe->arr, 3, key, val);

}


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     BROADCASTS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

int feoarrss_from_oarrss_to(const oarrss_t* arr, uint64_t nip, feoarrss_t* res){

    oarrss_t apack;
    const oarrss_t* a = arr;
    uint64_t nb, m, d, e, t, rsz;
    const coeff_t* S;
    coeff_t* D;
    oarrss_shape_t Ssh;
    feoarrss_t tmp;
    feoarrss_t* out;
    int st;

    if (arr == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    oarrss_init_empty(&apack);

    if (!oarrss_block_layout_ok(arr, ND_LAYOUT_F)){
        oarrss_shape_t Sa = oarrss_shape_f(arr);
        st = oarrss_pack(arr, &Sa, &apack);
        if (st != OTI_OK){
            return st;
        }
        a = &apack;
    }

    nb = fe_nblocks(a);
    m  = oarrss_size(a);
    st = fe_check(nb, oarrss_nrows(a), oarrss_ncols(a), nip);

    if (st != OTI_OK){
        oarrss_free(&apack);
        return st;
    }

    feoarrss_init_empty(&tmp);
    out = (arr == &res->arr || !fe_res_direct(res)) ? &tmp : res;

    Ssh.sdim   = 3;
    Ssh.layout = ND_LAYOUT_F;
    Ssh.ext[0] = nip;
    Ssh.ext[1] = oarrss_nrows(a);
    Ssh.ext[2] = oarrss_ncols(a);
    st = oarrss_result_shape_s(&out->arr, oarrss_bases(a), oarrss_nbases(a), &Ssh,
                               oarrss_trc_order(a), NULL);

    if (st == OTI_OK){
        rsz = oarrss_size(&out->arr);
        for (d = 0; d < nb; d++){
            S = oarrss_data(a) + d * m;
            D = oarrss_data(&out->arr) + d * rsz;
            for (e = 0; e < m; e++){
                for (t = 0; t < nip; t++){
                    D[e * nip + t] = S[e];
                }
            }
        }
        oarrss_set_act_order(&out->arr, oarrss_act_order(a));
        fe_label(out, oarrss_nrows(a), oarrss_ncols(a), nip);
    }

    oarrss_free(&apack);

    if (st == OTI_OK && out == &tmp){
        st = fe_store(&tmp, res);
    }

    feoarrss_free(&tmp);

    return st;

}


int feoarrss_bcast_to(const feoarrss_t* num, uint64_t nrows, uint64_t ncols, feoarrss_t* res){

    uint64_t n = 0, nip = feoarrss_nip(num), c;
    uint64_t* cols;
    feoarrss_t tmp;
    feoarrss_t* out;
    int st;

    if (num == res){
        return OTI_ERR_ARGUMENT;
    }

    if (feoarrss_nrows(num) != 1 || feoarrss_ncols(num) != 1){
        return OTI_ERR_SIZE;
    }

    st = oarrss_shape_size(nrows, ncols, &n);

    if (st == OTI_OK){
        st = fe_check(fe_nblocks(&num->arr), nrows, ncols, nip);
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

    (void)c;
    feoarrss_init_empty(&tmp);
    out = fe_res_direct(res) ? res : &tmp;
    st  = fe_gather_cols(&num->arr, cols, n, &out->arr);

    if (st == OTI_OK){
        fe_label(out, nrows, ncols, nip);
    }

    if (st == OTI_OK && out == &tmp){
        st = fe_store(&tmp, res);
    }

    feoarrss_free(&tmp);
    free(cols);

    return st;

}


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     LINEAR ALGEBRA     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

int feoarrss_transpose_to(const feoarrss_t* fe, feoarrss_t* res){

    uint64_t n = feoarrss_nrows(fe), m = feoarrss_ncols(fe), nip = feoarrss_nip(fe);
    uint64_t r, c, nm = 0;
    uint64_t* cols;
    feoarrss_t tmp;
    int st;

    st = oarrss_shape_size(n, m, &nm);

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

    feoarrss_init_empty(&tmp);
    st = fe_gather_cols(&fe->arr, cols, nm, &tmp.arr);

    if (st == OTI_OK){
        fe_label(&tmp, m, n, nip);
        st = fe_store(&tmp, res);
    }

    feoarrss_free(&tmp);
    free(cols);

    return st;

}


int feoarrss_matmul_FF_to(const feoarrss_t* a, const feoarrss_t* b, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = feoarrss_nrows(a), q = feoarrss_ncols(a), m = feoarrss_ncols(b);
    uint64_t nip = feoarrss_nip(a);
    uint64_t sa = oarrss_size(&a->arr), sb = oarrss_size(&b->arr), nm = 0, sr = 0, c, s, r, t;
    bases_t ka = oarrss_nbases(&a->arr), kb = oarrss_nbases(&b->arr), nu;
    ord_t atrc = oarrss_trc_order(&a->arr), btrc = oarrss_trc_order(&b->arr);
    ord_t aact = oarrss_act_order(&a->arr), bact = oarrss_act_order(&b->arr);
    bases_t *p_u = NULL, *pos_a = NULL, *pos_b = NULL;
    ord_t trc, atop, btop, p, pq;
    ndir_t nimag = 0, i, j, Np, Nq;
    coeff_t *R = NULL, *tmp_a = NULL, *tmp_b = NULL;
    const coeff_t *A = NULL, *B = NULL;
    oarrss_shape_t Ssh;
    feoarrss_t out;
    size_t rbytes = 0;
    int st = OTI_OK;

    if (feoarrss_nrows(b) != q || feoarrss_nip(b) != nip){
        return OTI_LINALG_ERR_SIZE;
    }

    st = oarrss_shape_size(n, m, &nm);

    if (st == OTI_OK){
        st = oarrss_shape_size(nip, nm, &sr);
    }

    if (st != OTI_OK){
        return st;
    }

    trc = (atrc > btrc) ? atrc : btrc;

    feoarrss_init_empty(&out);
    st = fe_alloc_bases((size_t)ka + kb, &p_u);

    if (st == OTI_OK){
        st = fe_alloc_bases(ka, &pos_a);
    }

    if (st == OTI_OK){
        st = fe_alloc_bases(kb, &pos_b);
    }

    if (st != OTI_OK){
        goto cleanup;
    }

    nu = sshelp_union_bases(oarrss_bases(&a->arr), ka, oarrss_bases(&b->arr), kb,
                            p_u, pos_a, pos_b);
    st = ssoti_nimag_checked(nu, trc, &nimag);

    if (st == OTI_OK){
        st = oarrss_databytes(nu, trc, sr, &rbytes);
    }

    if (st == OTI_OK){
        st = fe_in_layout(&a->arr, p_u, nu, trc, &A, &tmp_a);
    }

    if (st == OTI_OK){
        st = fe_in_layout(&b->arr, p_u, nu, trc, &B, &tmp_b);
    }

    if (st == OTI_OK){
        st = fe_alloc(rbytes / sizeof(coeff_t), 1, &R);
    }

    if (st != OTI_OK){
        goto cleanup;
    }

    atop = (aact < trc) ? aact : trc;
    btop = (bact < trc) ? bact : trc;

    for (p = 0; p <= atop; p++){

        uint64_t bp = oarrss_block_index(nu, p, 0);
        Np = sshelp_ndir_order(nu, p);

        for (pq = 0; pq <= btop && p + pq <= trc; pq++){

            uint64_t bq = oarrss_block_index(nu, pq, 0), bpq = oarrss_block_index(nu, p + pq, 0);
            oarrss_pairsrc_t src;

            Nq = sshelp_ndir_order(nu, pq);
            st = oarrss_pairsrc_init(nu, p, pq, dhl, &src);

            if (st != OTI_OK){
                goto cleanup;
            }

            for (i = 0; i < Np; i++){
                const coeff_t* Ai = A + (bp + i) * sa;
                if (oarrss_all_zero(Ai, sa)){
                    continue;
                }
                for (j = 0; j < Nq; j++){
                    const coeff_t* Bj = B + (bq + j) * sb;
                    coeff_t* Rd = R + (bpq + oarrss_pairsrc_idx(&src, i, j)) * sr;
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
            }

            oarrss_pairsrc_free(&src);

        }

    }

    Ssh.sdim   = 3;
    Ssh.layout = ND_LAYOUT_F;
    Ssh.ext[0] = nip;
    Ssh.ext[1] = n;
    Ssh.ext[2] = m;
    st = oarrss_result_shape_s(&out.arr, p_u, nu, &Ssh, trc, NULL);

    if (st != OTI_OK){
        goto cleanup;
    }

    if (rbytes > 0){
        memcpy(oarrss_data(&out.arr), R, rbytes);
    }

    oarrss_set_act_order(&out.arr, (atop + btop < trc) ? (ord_t)(atop + btop) : trc);
    fe_label(&out, n, m, nip);
    st = fe_store(&out, res);

cleanup:

    feoarrss_free(&out);
    free(R);
    free(tmp_a);
    free(tmp_b);
    free(p_u);
    free(pos_a);
    free(pos_b);

    return st;

}


int feoarrss_matmul_FO_to(const feoarrss_t* a, const oarrss_t* b, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = feoarrss_nrows(a), q = feoarrss_ncols(a), m = oarrss_ncols(b);
    uint64_t nip = feoarrss_nip(a), nipn = 0, nm = 0;
    oarrss_t av;
    feoarrss_t out;
    int status;

    if (oarrss_nrows(b) != q){
        return OTI_LINALG_ERR_SIZE;
    }

    status = oarrss_shape_size(nip, n, &nipn);

    if (status == OTI_OK){
        status = oarrss_shape_size(n, m, &nm);
    }

    if (status != OTI_OK){
        return status;
    }

    feoarrss_init_empty(&out);
    oarrss_view_temp(&a->arr, nipn, q, &av);
    status = oarrss_matmul_2d(&av, b, 0, &out.arr, dhl);

    if (status == OTI_OK){
        fe_label(&out, n, m, nip);
        status = fe_store(&out, res);
    }

    feoarrss_free(&out);

    return status;

}


int feoarrss_matmul_OF_to(const oarrss_t* a, const feoarrss_t* b, feoarrss_t* res, dhelpl_t dhl){

    feoarrss_t bt, rt;
    oarrss_t at;
    int status;

    feoarrss_init_empty(&bt);
    feoarrss_init_empty(&rt);
    oarrss_init_empty(&at);

    if (oarrss_ncols(a) != feoarrss_nrows(b)){
        return OTI_LINALG_ERR_SIZE;
    }

    status = feoarrss_transpose_to(b, &bt);

    if (status == OTI_OK){
        status = oarrss_transpose_to(a, &at, dhl);
    }

    if (status == OTI_OK){
        status = feoarrss_matmul_FO_to(&bt, &at, &rt, dhl);
    }

    if (status == OTI_OK){
        status = feoarrss_transpose_to(&rt, res);
    }

    feoarrss_free(&bt);
    feoarrss_free(&rt);
    oarrss_free(&at);

    return status;

}


int feoarrss_dot_product_FO_to(const feoarrss_t* a, const oarrss_t* b, feoarrss_t* res,
                               dhelpl_t dhl){

    uint64_t N = oarrss_ncols(&a->arr), nip = feoarrss_nip(a);
    oarrss_t av, bv;
    feoarrss_t out;
    int status;

    if (oarrss_size(b) != N){
        return OTI_LINALG_ERR_SIZE;
    }

    feoarrss_init_empty(&out);
    oarrss_view_temp(&a->arr, nip, N, &av);
    oarrss_view_temp(b, N, 1, &bv);
    status = oarrss_matmul_2d(&av, &bv, 0, &out.arr, dhl);

    if (status == OTI_OK){
        fe_label(&out, 1, 1, nip);
        status = fe_store(&out, res);
    }

    feoarrss_free(&out);

    return status;

}


int feoarrss_dot_product_FF_to(const feoarrss_t* a, const feoarrss_t* b, feoarrss_t* res,
                               dhelpl_t dhl){

    uint64_t N = oarrss_ncols(&a->arr), nip = feoarrss_nip(a), nb, d, e, t, psz;
    const coeff_t* pd;
    coeff_t* od;
    oarrss_t va, vb;
    feoarrss_t prod, out;
    int status;

    if (oarrss_ncols(&b->arr) != N || feoarrss_nip(b) != nip){
        return OTI_LINALG_ERR_SIZE;
    }

    feoarrss_init_empty(&prod);
    feoarrss_init_empty(&out);
    oarrss_view_temp(&a->arr, nip, N, &va);
    oarrss_view_temp(&b->arr, nip, N, &vb);

    status = oarrss_mul_OO_to(&va, &vb, &prod.arr, dhl);

    if (status == OTI_OK){
        status = feoarrss_zeros_to(oarrss_bases(&prod.arr), oarrss_nbases(&prod.arr), 1, 1, nip,
                                   oarrss_trc_order(&prod.arr), &out);
    }

    if (status != OTI_OK){
        feoarrss_free(&prod);
        feoarrss_free(&out);
        return status;
    }

    nb  = fe_nblocks(&prod.arr);
    psz = oarrss_size(&prod.arr);
    pd  = oarrss_data(&prod.arr);
    od  = oarrss_data(&out.arr);
    oarrss_set_act_order(&out.arr, oarrss_act_order(&prod.arr));

    for (d = 0; d < nb; d++){
        const coeff_t* S = pd + d * psz;
        coeff_t* D = od + d * nip;
        for (e = 0; e < N; e++){
            for (t = 0; t < nip; t++){
                D[t] += S[e * nip + t];
            }
        }
    }

    status = fe_store(&out, res);
    feoarrss_free(&prod);

    return status;

}


int feoarrss_integrate_to(const feoarrss_t* val, const feoarrss_t* w, oarrss_t* res, dhelpl_t dhl){

    oarrss_t wv, vv, local;
    oarrss_t* out;
    int status;

    if (res == NULL || !(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (feoarrss_nrows(w) != 1 || feoarrss_ncols(w) != 1
        || feoarrss_nip(w) != feoarrss_nip(val)){
        return OTI_LINALG_ERR_SIZE;
    }

    oarrss_init_empty(&local);
    out = oarrss_res_direct(res) ? res : &local;
    oarrss_view_temp(&w->arr, 1, feoarrss_nip(w), &wv);
    oarrss_view_temp(&val->arr, feoarrss_nip(val), oarrss_ncols(&val->arr), &vv);

    status = oarrss_matmul_2d(&wv, &vv, 0, out, dhl);

    if (status == OTI_OK){
        oarrss_set_matrix_shape(out, feoarrss_nrows(val), feoarrss_ncols(val));
        if (out == &local){
            status = oarrss_store(&local, res);
        }
    } else {
        oarrss_free(&local);
    }

    return status;

}


static int fe_entry(const feoarrss_t* fe, uint64_t i, uint64_t j, oarrss_t* out){

    uint64_t col = i + j * feoarrss_nrows(fe);

    return fe_gather_cols(&fe->arr, &col, 1, out);

}


static int fe_cross2(const oarrss_t* x, const oarrss_t* y, const oarrss_t* u, const oarrss_t* v,
                     oarrss_t* out, dhelpl_t dhl){

    oarrss_t t1, t2;
    int st;

    oarrss_init_empty(&t1);
    oarrss_init_empty(&t2);

    st = oarrss_mul_OO_to(x, y, &t1, dhl);

    if (st == OTI_OK){
        st = oarrss_mul_OO_to(u, v, &t2, dhl);
    }

    if (st == OTI_OK){
        st = oarrss_sub_OO_to(&t1, &t2, out, dhl);
    }

    oarrss_free(&t1);
    oarrss_free(&t2);

    return st;

}


static int fe_closed_form(const feoarrss_t* fe, feoarrss_t* det, feoarrss_t* inv, int check,
                          dhelpl_t dhl){

    uint64_t n = feoarrss_nrows(fe), r, c, nip = feoarrss_nip(fe);
    oarrss_t E[9], C[9], d, rd, t;
    feoarrss_t out;
    int st = OTI_OK;

    oarrss_init_empty(&d);
    oarrss_init_empty(&rd);
    oarrss_init_empty(&t);
    feoarrss_init_empty(&out);

    for (r = 0; r < 9; r++){
        oarrss_init_empty(&E[r]);
        oarrss_init_empty(&C[r]);
    }

    for (c = 0; c < n && st == OTI_OK; c++){
        for (r = 0; r < n && st == OTI_OK; r++){
            st = fe_entry(fe, r, c, &E[r + 3 * c]);
        }
    }

    if (st == OTI_OK && n == 1){
        st = oarrss_copy_to(&E[0], &d);
        if (st == OTI_OK){
            st = oarrss_zeros_nd_to(NULL, 0, 1, (int64_t[]){(int64_t)nip}, ND_LAYOUT_F, 0, &C[0]);
            for (r = 0; st == OTI_OK && r < nip; r++){
                oarrss_data(&C[0])[r] = 1.0;
            }
        }
    } else if (st == OTI_OK && n == 2){
        st = oarrss_copy_to(&E[1 + 3], &C[0]);
        if (st == OTI_OK){ st = oarrss_neg_to(&E[1], &C[3], dhl); }
        if (st == OTI_OK){ st = oarrss_neg_to(&E[3], &C[1], dhl); }
        if (st == OTI_OK){ st = oarrss_copy_to(&E[0], &C[1 + 3]); }
        if (st == OTI_OK){ st = fe_cross2(&E[0], &E[1 + 3], &E[3], &E[1], &d, dhl); }
    } else if (st == OTI_OK){
        for (r = 0; r < 3 && st == OTI_OK; r++){
            uint64_t r1 = (r + 1) % 3, r2 = (r + 2) % 3;
            for (c = 0; c < 3 && st == OTI_OK; c++){
                uint64_t c1 = (c + 1) % 3, c2 = (c + 2) % 3;
                st = fe_cross2(&E[r1 + 3 * c1], &E[r2 + 3 * c2], &E[r1 + 3 * c2], &E[r2 + 3 * c1],
                               &C[r + 3 * c], dhl);
            }
        }
        if (st == OTI_OK){
            st = oarrss_mul_OO_to(&E[0], &C[0], &d, dhl);
        }
        for (c = 1; c < 3 && st == OTI_OK; c++){
            st = oarrss_mul_OO_to(&E[3 * c], &C[3 * c], &t, dhl);
            if (st == OTI_OK){
                st = oarrss_sum_OO_to(&d, &t, &d, dhl);
            }
        }
    }

    for (r = 0; check && st == OTI_OK && r < nip; r++){
        if (oarrss_data(&d)[r] == 0.0){
            st = oarrss_linalg_small_info(oarrss_data(&fe->arr) + r, (int64_t)nip, n);
        }
    }

    if (st == OTI_OK && det != NULL){
        st = oarrss_copy_to(&d, &out.arr);
        if (st == OTI_OK){
            oarrss_set_act_order(&out.arr, (oarrss_nbases(&out.arr) == 0)
                                 ? 0 : oarrss_trc_order(&out.arr));
            fe_label(&out, 1, 1, nip);
            st = fe_store(&out, det);
        }
    }

    if (st == OTI_OK && inv != NULL){
        st = feoarrss_zeros_to(NULL, 0, n, n, nip, 0, &out);
        if (st == OTI_OK){
            st = oarrss_div_rO_to(1.0, &d, &rd, dhl);
        }
        for (c = 0; c < n && st == OTI_OK; c++){
            for (r = 0; r < n && st == OTI_OK; r++){
                uint64_t col = r + c * n;
                st = oarrss_mul_OO_to(&C[c + 3 * r], &rd, &t, dhl);
                if (st == OTI_OK){
                    st = fe_scatter_cols(&t, NULL, &col, 1, &out.arr);
                }
            }
        }
        if (st == OTI_OK){
            st = fe_store(&out, inv);
        }
    }

    for (r = 0; r < 9; r++){
        oarrss_free(&E[r]);
        oarrss_free(&C[r]);
    }

    oarrss_free(&d);
    oarrss_free(&rd);
    oarrss_free(&t);
    feoarrss_free(&out);

    return st;

}


// *******************************************************************************************************
int feoarrss_det_ex_to(const feoarrss_t* fe, int32_t singular, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = feoarrss_nrows(fe), ip;
    feoarrss_t out;
    oarrss_t A;
    int status;

    if (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT){
        return OTI_ERR_ARGUMENT;
    }

    if (res == NULL || !(res->arr.blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (feoarrss_ncols(fe) != n){
        return OTI_LINALG_ERR_SIZE;
    }

    if (n >= 1 && n <= 3){
        return fe_closed_form(fe, res, NULL, singular == OARR_DET_ERROR, dhl);
    }

    feoarrss_init_empty(&out);

    if (n == 0){
        status = feoarrss_zeros_to(oarrss_bases(&fe->arr), oarrss_nbases(&fe->arr), 1, 1,
                                   feoarrss_nip(fe), oarrss_trc_order(&fe->arr), &out);
        for (ip = 0; ip < feoarrss_nip(fe) && status == OTI_OK; ip++){
            oarrss_data(&out.arr)[ip] = 1.0;
        }
    } else {
        fe_stack(fe, &A);
        status = oarrss_det_nd_to(&A, singular, &out.arr, dhl);
        if (status == OTI_OK && oarrss_nbases(&fe->arr) > 0){
            oarrss_set_act_order(&out.arr, oarrss_trc_order(&fe->arr));
        }
    }

    if (status == OTI_OK){
        fe_label(&out, 1, 1, feoarrss_nip(fe));
        status = fe_store(&out, res);
    }

    feoarrss_free(&out);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_det_to(const feoarrss_t* fe, feoarrss_t* res, dhelpl_t dhl){

    return feoarrss_det_ex_to(fe, OARR_DET_ERROR, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_inv_to(const feoarrss_t* fe, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = feoarrss_nrows(fe);
    feoarrss_t out;
    oarrss_t A;
    int status;

    if (feoarrss_ncols(fe) != n){
        return OTI_LINALG_ERR_SIZE;
    }

    if (n >= 1 && n <= 3){
        return fe_closed_form(fe, NULL, res, 0, dhl);
    }

    feoarrss_init_empty(&out);
    fe_stack(fe, &A);
    status = oarrss_inv_to(&A, &out.arr, dhl);

    if (status == OTI_OK && oarrss_nbases(&fe->arr) > 0){
        oarrss_set_act_order(&out.arr, oarrss_trc_order(&fe->arr));
    }

    if (status == OTI_OK){
        fe_label(&out, n, n, feoarrss_nip(fe));
        status = fe_store(&out, res);
    }

    feoarrss_free(&out);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_solve_to(const feoarrss_t* K, const feoarrss_t* b, feoarrss_t* x, dhelpl_t dhl){

    uint64_t n = feoarrss_nrows(K), m = feoarrss_ncols(b), nip = feoarrss_nip(K);
    feoarrss_t out;
    oarrss_t Kv, bv;
    int status;

    if (feoarrss_ncols(K) != n || feoarrss_nrows(b) != n || feoarrss_nip(b) != nip){
        return OTI_LINALG_ERR_SIZE;
    }

    feoarrss_init_empty(&out);
    fe_stack(K, &Kv);
    fe_stack(b, &bv);
    status = oarrss_solve_to(&Kv, &bv, &out.arr, dhl);

    if (status == OTI_OK){
        fe_label(&out, n, m, nip);
        status = fe_store(&out, x);
    }

    feoarrss_free(&out);

    return status;

}
// -------------------------------------------------------------------------------------------------------
