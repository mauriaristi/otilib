// Semi-sparse Gauss-point types, SoA batched over integration points (PLAN-semisparse-sparse-
// leveling.md, Phase 4). Declarations and layout in include/oti/semisparse/gauss/gauss.h.
//
// A feoarrss_t embeds one oarrss_t of shape nip x (nrows * ncols). Everything elementwise is the
// oarrss_t operation on it; this file adds point and entry access, broadcasts, per-point matrix
// products, dot products, integration, det and inv. Reuses, from the same unity build, the SoA
// internals oarrss_shape_size, oarrss_kernel_expand and the product-index sources of
// src/c/semisparse/soa/kernels.c. Every scratch buffer here is allocated and freed within the call.


// *******************************************************************************************************
// Allocates n coefficients (at least one byte), returning OTI_ERR_MEMORY on overflow or failure.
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Allocates n bases (at least one byte), returning OTI_ERR_MEMORY on failure.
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Number of direction blocks (real one included) of an array.
static inline uint64_t fe_nblocks(const oarrss_t* a){

    return 1 + (uint64_t)sshelp_ndir_total(oarrss_nbases(a), oarrss_trc_order(a));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Positions of the sorted set `sub` inside the sorted superset `sup` (every label must be present).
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Coefficients of `src` in the layout of the superset (bases, k) at order trc >= src's order.
// Sets *out to src's buffer when the layouts already match (*tmp = NULL); otherwise allocates *tmp.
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// res (nip x n) = columns cols[0..n) of a (nip x *), same active set and order. res != a.
static int fe_gather_cols(const oarrss_t* a, const uint64_t* cols, uint64_t n, oarrss_t* res){

    uint64_t nip = oarrss_nrows(a), asz = oarrss_size(a), nb = fe_nblocks(a), d, c;
    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a), act = oarrss_act_order(a);
    const coeff_t* ad = oarrss_data(a);
    coeff_t* rd;
    uint64_t rsz;
    int st;

    st = oarrss_reserve(res, k, nip, n, trc);

    if (st == OTI_OK){
        st = oarrss_relayout(res, 0, 0, k, oarrss_bases(a), trc);
    }

    if (st != OTI_OK){
        return st;
    }

    oarrss_set_layout(res, nb, nip, n);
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Writes column src_cols[c] (identity when NULL) of src (nip x *) into column dst_cols[c] of dst,
// for c < n, growing dst's set and order to include src's. src != dst.
static int fe_scatter_cols(const oarrss_t* src, const uint64_t* src_cols, const uint64_t* dst_cols,
                           uint64_t n, oarrss_t* dst){

    uint64_t nip = oarrss_nrows(dst), dsz, ssz = oarrss_size(src), nb, d, c;
    ord_t strc = oarrss_trc_order(src), sact = oarrss_act_order(src);
    const coeff_t* S = NULL;
    coeff_t *tmp = NULL, *dd;
    ord_t act;
    int st = OTI_OK;

    if (!oarrss_res_writeable(dst)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_nrows(src) != nip){
        return OTI_ERR_SIZE;
    }

    if (strc > oarrss_trc_order(dst)){
        st = oarrss_reserve(dst, oarrss_nbases(dst), oarrss_nrows(dst), oarrss_ncols(dst), strc);
    }

    if (st == OTI_OK){
        st = oarrss_add_bases(oarrss_bases(src), oarrss_nbases(src), dst);
    }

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


// *******************************************************************************************************
// Replaces *res by *tmp (moving its buffers) and resets *tmp.
static void fe_move(feoarrss_t* tmp, feoarrss_t* res){

    feoarrss_free(res);
    *res = *tmp;
    *tmp = feoarrss_init();

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MEMORY     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
feoarrss_t feoarrss_init(void){

    feoarrss_t fe;

    oarrss_init_empty(&fe.arr);
    fe.nrows = 0;
    fe.ncols = 0;
    fe.nip   = 0;

    return fe;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
feoarrss_t feoarrss_zeros(const bases_t* bases, bases_t k, uint64_t nrows, uint64_t ncols,
                          uint64_t nip, ord_t trc_order){

    feoarrss_t fe = feoarrss_init();
    uint64_t m = 0;

    if (oarrss_shape_size(nrows, ncols, &m) != OTI_OK){
        return fe;
    }

    fe.arr = oarrss_zeros(bases, k, nip, m, trc_order);

    if (nip > 0 && m > 0 && oarrss_data(&fe.arr) == NULL){
        return fe;
    }

    fe.nrows = nrows;
    fe.ncols = ncols;
    fe.nip   = nip;

    return fe;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void feoarrss_free(feoarrss_t* fe){

    oarrss_free(&fe->arr);
    *fe = feoarrss_init();

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_copy_to(const feoarrss_t* fe, feoarrss_t* res){

    int st;

    if (fe == res){
        return OTI_OK;
    }

    st = oarrss_copy_to(&fe->arr, &res->arr);

    if (st == OTI_OK){
        feoarrss_set_shape(fe->nrows, fe->ncols, fe->nip, res);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_grow(const bases_t* bases, bases_t k, ord_t trc_order, feoarrss_t* fe){

    int st = OTI_OK;

    if (trc_order > oarrss_trc_order(&fe->arr)){
        st = oarrss_reserve(&fe->arr, oarrss_nbases(&fe->arr), oarrss_nrows(&fe->arr),
                            oarrss_ncols(&fe->arr), trc_order);
    }

    if (st == OTI_OK){
        st = oarrss_add_bases(bases, k, &fe->arr);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void feoarrss_set_shape(uint64_t nrows, uint64_t ncols, uint64_t nip, feoarrss_t* fe){

    fe->nrows = nrows;
    fe->ncols = ncols;
    fe->nip   = nip;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int feoarrss_get_ip_to(uint64_t ip, const feoarrss_t* fe, oarrss_t* res){

    const oarrss_t* a = &fe->arr;
    uint64_t nip = fe->nip, m = oarrss_ncols(a), asz = oarrss_size(a), nb = fe_nblocks(a), d, e;
    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a), act = oarrss_act_order(a);
    const coeff_t* ad = oarrss_data(a);
    coeff_t* rd;
    int st;

    if (ip >= nip){
        return OTI_ERR_INDEX;
    }

    st = oarrss_reserve(res, k, fe->nrows, fe->ncols, trc);

    if (st == OTI_OK){
        st = oarrss_relayout(res, 0, 0, k, oarrss_bases(a), trc);
    }

    if (st != OTI_OK){
        return st;
    }

    oarrss_set_layout(res, nb, fe->nrows, fe->ncols);
    oarrss_set_act_order(res, act);
    rd = oarrss_data(res);

    for (d = 0; d < nb; d++){

        const coeff_t* S = ad + d * asz + ip;
        coeff_t* D = rd + d * m;

        for (e = 0; e < m; e++){
            D[e] = S[e * nip];
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_set_ip(const oarrss_t* val, uint64_t ip, feoarrss_t* fe){

    oarrss_t* a = &fe->arr;
    uint64_t nip = fe->nip, m, asz, nb, d, e;
    ord_t vtrc = oarrss_trc_order(val), vact = oarrss_act_order(val);
    const coeff_t* S = NULL;
    coeff_t *tmp = NULL, *ad;
    ord_t act;
    int st;

    if (ip >= nip){
        return OTI_ERR_INDEX;
    }

    if (oarrss_nrows(val) != fe->nrows || oarrss_ncols(val) != fe->ncols){
        return OTI_ERR_SIZE;
    }

    st = feoarrss_grow(oarrss_bases(val), oarrss_nbases(val), vtrc, fe);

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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_get_slice_to(const feoarrss_t* fe, uint64_t i0, uint64_t ni, int64_t istep,
                          uint64_t j0, uint64_t nj, int64_t jstep, feoarrss_t* res){

    uint64_t n = 0, ii, jj;
    uint64_t* cols;
    int st;

    if (res == fe){
        return OTI_ERR_ARGUMENT;
    }

    st = oarrss_shape_size(ni, nj, &n);

    if (st != OTI_OK){
        return st;
    }

    cols = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);

    if (cols == NULL){
        return OTI_ERR_MEMORY;
    }

    for (jj = 0; jj < nj; jj++){

        for (ii = 0; ii < ni; ii++){

            uint64_t i = (uint64_t)((int64_t)i0 + (int64_t)ii * istep);
            uint64_t j = (uint64_t)((int64_t)j0 + (int64_t)jj * jstep);

            if (i >= fe->nrows || j >= fe->ncols){
                free(cols);
                return OTI_ERR_INDEX;
            }

            cols[ii + jj * ni] = i + j * fe->nrows;

        }

    }

    st = fe_gather_cols(&fe->arr, cols, n, &res->arr);

    if (st == OTI_OK){
        feoarrss_set_shape(ni, nj, fe->nip, res);
    }

    free(cols);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_set_slice(const feoarrss_t* val, uint64_t i0, uint64_t ni, int64_t istep, uint64_t j0,
                       uint64_t nj, int64_t jstep, feoarrss_t* fe){

    uint64_t n = 0, ii, jj, c;
    uint64_t *dst_cols = NULL, *src_cols = NULL;
    int bcast, st;

    if (val == fe){
        return OTI_ERR_ARGUMENT;
    }

    if (val->nip != fe->nip){
        return OTI_ERR_SIZE;
    }

    st = oarrss_shape_size(ni, nj, &n);

    if (st != OTI_OK){
        return st;
    }

    bcast = (val->nrows == 1 && val->ncols == 1 && n != 1);

    if (!bcast && (val->nrows != ni || val->ncols != nj)){
        return OTI_ERR_SIZE;
    }

    dst_cols = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);

    if (dst_cols == NULL){
        return OTI_ERR_MEMORY;
    }

    for (jj = 0; jj < nj; jj++){

        for (ii = 0; ii < ni; ii++){

            uint64_t i = (uint64_t)((int64_t)i0 + (int64_t)ii * istep);
            uint64_t j = (uint64_t)((int64_t)j0 + (int64_t)jj * jstep);

            if (i >= fe->nrows || j >= fe->ncols){
                free(dst_cols);
                return OTI_ERR_INDEX;
            }

            dst_cols[ii + jj * ni] = i + j * fe->nrows;

        }

    }

    if (bcast){

        src_cols = (uint64_t*)calloc((size_t)n + 1, sizeof(uint64_t));

        if (src_cols == NULL){
            free(dst_cols);
            return OTI_ERR_MEMORY;
        }

        for (c = 0; c < n; c++){
            src_cols[c] = 0;
        }

    }

    st = fe_scatter_cols(&val->arr, src_cols, dst_cols, n, &fe->arr);

    free(dst_cols);
    free(src_cols);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_set_ijk_o(const ssotinum_t* num, uint64_t i, uint64_t j, uint64_t ip, feoarrss_t* fe){

    int st;

    if (i >= fe->nrows || j >= fe->ncols || ip >= fe->nip){
        return OTI_ERR_INDEX;
    }

    st = feoarrss_grow(num->p_bases, num->nbases, num->trc_order, fe);

    if (st == OTI_OK){
        st = oarrss_set_item(num, ip, i + j * fe->nrows, &fe->arr);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_set_ijk_r(coeff_t val, uint64_t i, uint64_t j, uint64_t ip, feoarrss_t* fe){

    if (i >= fe->nrows || j >= fe->ncols || ip >= fe->nip){
        return OTI_ERR_INDEX;
    }

    return oarrss_set_item_r(val, ip, i + j * fe->nrows, &fe->arr);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     BROADCASTS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int feoarrss_from_oarrss_to(const oarrss_t* arr, uint64_t nip, feoarrss_t* res){

    uint64_t nb = fe_nblocks(arr), m = oarrss_size(arr), rsz, d, e, t;
    bases_t k = oarrss_nbases(arr);
    ord_t trc = oarrss_trc_order(arr), act = oarrss_act_order(arr);
    const coeff_t* ad = oarrss_data(arr);
    coeff_t* rd;
    int st;

    st = oarrss_reserve(&res->arr, k, nip, m, trc);

    if (st == OTI_OK){
        st = oarrss_relayout(&res->arr, 0, 0, k, oarrss_bases(arr), trc);
    }

    if (st != OTI_OK){
        return st;
    }

    oarrss_set_layout(&res->arr, nb, nip, m);
    oarrss_set_act_order(&res->arr, act);
    rd  = oarrss_data(&res->arr);
    rsz = oarrss_size(&res->arr);

    for (d = 0; d < nb; d++){

        const coeff_t* S = ad + d * m;
        coeff_t* D = rd + d * rsz;

        for (e = 0; e < m; e++){

            for (t = 0; t < nip; t++){
                D[e * nip + t] = S[e];
            }

        }

    }

    feoarrss_set_shape(oarrss_nrows(arr), oarrss_ncols(arr), nip, res);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_bcast_to(const feoarrss_t* num, uint64_t nrows, uint64_t ncols, feoarrss_t* res){

    uint64_t n = 0;
    uint64_t* cols;
    int st;

    if (num == res){
        return OTI_ERR_ARGUMENT;
    }

    if (num->nrows != 1 || num->ncols != 1){
        return OTI_ERR_SIZE;
    }

    st = oarrss_shape_size(nrows, ncols, &n);

    if (st != OTI_OK){
        return st;
    }

    cols = (uint64_t*)calloc((size_t)n + 1, sizeof(uint64_t));

    if (cols == NULL){
        return OTI_ERR_MEMORY;
    }

    st = fe_gather_cols(&num->arr, cols, n, &res->arr);

    if (st == OTI_OK){
        feoarrss_set_shape(nrows, ncols, num->nip, res);
    }

    free(cols);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     LINEAR ALGEBRA     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int feoarrss_transpose_to(const feoarrss_t* fe, feoarrss_t* res){

    uint64_t n = fe->nrows, m = fe->ncols, r, c, nm = 0;
    uint64_t* cols;
    feoarrss_t tmp = feoarrss_init();
    int st;

    st = oarrss_shape_size(n, m, &nm);

    if (st != OTI_OK){
        return st;
    }

    cols = (uint64_t*)malloc((size_t)nm * sizeof(uint64_t) + 1);

    if (cols == NULL){
        return OTI_ERR_MEMORY;
    }

    // Result entry (r, c), r < m, c < n, is entry (c, r) of fe.
    for (c = 0; c < n; c++){

        for (r = 0; r < m; r++){
            cols[r + c * m] = c + r * n;
        }

    }

    st = fe_gather_cols(&fe->arr, cols, nm, &tmp.arr);

    if (st == OTI_OK){
        feoarrss_set_shape(m, n, fe->nip, &tmp);
        fe_move(&tmp, res);
    } else {
        feoarrss_free(&tmp);
    }

    free(cols);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_matmul_FF_to(const feoarrss_t* a, const feoarrss_t* b, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = a->nrows, q = a->ncols, m = b->ncols, nip = a->nip;
    uint64_t sa = oarrss_size(&a->arr), sb = oarrss_size(&b->arr), nm = 0, sr = 0, c, s, r, t;
    bases_t ka = oarrss_nbases(&a->arr), kb = oarrss_nbases(&b->arr), nu;
    ord_t atrc = oarrss_trc_order(&a->arr), btrc = oarrss_trc_order(&b->arr);
    ord_t aact = oarrss_act_order(&a->arr), bact = oarrss_act_order(&b->arr);
    bases_t *p_u = NULL, *pos_a = NULL, *pos_b = NULL;
    ord_t trc, atop, btop, p, pq;
    ndir_t nimag = 0, i, j, Np, Nq;
    coeff_t *R = NULL, *tmp_a = NULL, *tmp_b = NULL;
    const coeff_t *A = NULL, *B = NULL;
    feoarrss_t out = feoarrss_init();
    size_t rbytes = 0;
    int st = OTI_OK;

    if (b->nrows != q || b->nip != nip){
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

        // Block offsets once per order (block of direction i of order p: bp + i).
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

    st = oarrss_reserve(&out.arr, nu, nip, nm, trc);

    if (st == OTI_OK){
        st = oarrss_relayout(&out.arr, 0, 0, nu, p_u, trc);
    }

    if (st != OTI_OK){
        goto cleanup;
    }

    if (rbytes > 0){
        memcpy(oarrss_data(&out.arr), R, rbytes);
    }

    oarrss_set_layout(&out.arr, 1 + (uint64_t)nimag, nip, nm);
    oarrss_set_act_order(&out.arr, (atop + btop < trc) ? (ord_t)(atop + btop) : trc);
    feoarrss_set_shape(n, m, nip, &out);

    fe_move(&out, res);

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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_matmul_FO_to(const feoarrss_t* a, const oarrss_t* b, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = a->nrows, q = a->ncols, m = oarrss_ncols(b), nip = a->nip, nipn = 0, nm = 0;
    oarrss_t av;
    feoarrss_t out = feoarrss_init();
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

    // a.arr (nip x n*q, column-major over (ip, r, s)) is the same memory as an (nip*n) x q matrix.
    oarrss_view_temp(&a->arr, nipn, q, &av);

    status = oarrss_matmul_OO_to(&av, b, &out.arr, dhl);

    if (status != 0){
        feoarrss_free(&out);
        return status;
    }

    // The (nip*n) x m product is the nip x (n*m) layout of the per-point results.
    oarrss_set_matrix_shape(&out.arr, nip, nm);
    feoarrss_set_shape(n, m, nip, &out);

    fe_move(&out, res);

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_matmul_OF_to(const oarrss_t* a, const feoarrss_t* b, feoarrss_t* res, dhelpl_t dhl){

    feoarrss_t bt = feoarrss_init(), rt = feoarrss_init();
    oarrss_t at;
    int status;

    oarrss_init_empty(&at);

    if (oarrss_ncols(a) != b->nrows){
        return OTI_LINALG_ERR_SIZE;
    }

    // (a b_ip)^T = b_ip^T a^T.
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_dot_product_FO_to(const feoarrss_t* a, const oarrss_t* b, feoarrss_t* res,
                               dhelpl_t dhl){

    uint64_t N = oarrss_ncols(&a->arr);
    oarrss_t bv;
    feoarrss_t out = feoarrss_init();
    int status;

    if (oarrss_size(b) != N){
        return OTI_LINALG_ERR_SIZE;
    }

    // b's column-major entries as an N x 1 vector.
    oarrss_view_temp(b, N, 1, &bv);

    status = oarrss_matmul_OO_to(&a->arr, &bv, &out.arr, dhl);

    if (status != 0){
        feoarrss_free(&out);
        return status;
    }

    feoarrss_set_shape(1, 1, a->nip, &out);
    fe_move(&out, res);

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_dot_product_FF_to(const feoarrss_t* a, const feoarrss_t* b, feoarrss_t* res,
                               dhelpl_t dhl){

    uint64_t N = oarrss_ncols(&a->arr), nip = a->nip, nb, d, e, t, psz;
    const coeff_t* pd;
    coeff_t* od;
    feoarrss_t prod = feoarrss_init(), out = feoarrss_init();
    int status;

    if (oarrss_ncols(&b->arr) != N || b->nip != nip){
        return OTI_LINALG_ERR_SIZE;
    }

    status = oarrss_mul_OO_to(&a->arr, &b->arr, &prod.arr, dhl);

    if (status != OTI_OK){
        feoarrss_free(&prod);
        return status;
    }

    // Sum of the N columns of the product.
    nb  = fe_nblocks(&prod.arr);
    psz = oarrss_size(&prod.arr);
    pd  = oarrss_data(&prod.arr);
    out = feoarrss_zeros(oarrss_bases(&prod.arr), oarrss_nbases(&prod.arr), 1, 1, nip,
                         oarrss_trc_order(&prod.arr));

    if (nip > 0 && oarrss_data(&out.arr) == NULL){
        feoarrss_free(&prod);
        return OTI_ERR_MEMORY;
    }

    oarrss_set_act_order(&out.arr, oarrss_act_order(&prod.arr));
    od = oarrss_data(&out.arr);

    for (d = 0; d < nb; d++){

        const coeff_t* S = pd + d * psz;
        coeff_t* D = od + d * nip;

        for (e = 0; e < N; e++){

            for (t = 0; t < nip; t++){
                D[t] += S[e * nip + t];
            }

        }

    }

    fe_move(&out, res);
    feoarrss_free(&prod);

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_integrate_to(const feoarrss_t* val, const feoarrss_t* w, oarrss_t* res, dhelpl_t dhl){

    oarrss_t wv;
    int status;

    if (w->nrows != 1 || w->ncols != 1 || w->nip != val->nip){
        return OTI_LINALG_ERR_SIZE;
    }

    // w (nip x 1) is the same memory as the 1 x nip row w^T.
    oarrss_view_temp(&w->arr, 1, w->nip, &wv);

    status = oarrss_matmul_OO_to(&wv, &val->arr, res, dhl);

    if (status != 0){
        return status;
    }

    // The 1 x (nrows*ncols) row is the column-major nrows x ncols matrix.
    oarrss_set_matrix_shape(res, val->nrows, val->ncols);

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// out (nip x 1) = entry (i, j) of fe at every point.
static int fe_entry(const feoarrss_t* fe, uint64_t i, uint64_t j, oarrss_t* out){

    uint64_t col = i + j * fe->nrows;

    return fe_gather_cols(&fe->arr, &col, 1, out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// out = x * y - u * v (entry vectors over the points).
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
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Closed-form det (and, with inv != NULL, inverse) for n <= 3, batched over the points.
static int fe_closed_form(const feoarrss_t* fe, feoarrss_t* det, feoarrss_t* inv, dhelpl_t dhl){

    uint64_t n = fe->nrows, r, c, nip = fe->nip;
    oarrss_t E[9], C[9], d, rd, t;
    int st = OTI_OK;

    oarrss_init_empty(&d);
    oarrss_init_empty(&rd);
    oarrss_init_empty(&t);

    for (r = 0; r < 9; r++){
        oarrss_init_empty(&E[r]);
        oarrss_init_empty(&C[r]);
    }

    for (c = 0; c < n && st == OTI_OK; c++){

        for (r = 0; r < n && st == OTI_OK; r++){
            st = fe_entry(fe, r, c, &E[r + 3 * c]);
        }

    }

    // Cofactors C[r + 3c]; with them det = sum_c a_0c C_0c and inv_rc = C_cr / det.
    if (st == OTI_OK && n == 1){

        st = oarrss_copy_to(&E[0], &d);

        if (st == OTI_OK){

            C[0] = oarrss_zeros(NULL, 0, nip, 1, 0);

            if (nip > 0 && oarrss_data(&C[0]) == NULL){
                st = OTI_ERR_MEMORY;
            } else {
                for (r = 0; r < nip; r++){
                    oarrss_data(&C[0])[r] = 1.0;
                }
            }

        }

    } else if (st == OTI_OK && n == 2){

        st = oarrss_copy_to(&E[1 + 3], &C[0]);        // C00 =  a11
        if (st == OTI_OK){ st = oarrss_neg_to(&E[1], &C[3], dhl); } // C01 = -a10
        if (st == OTI_OK){ st = oarrss_neg_to(&E[3], &C[1], dhl); } // C10 = -a01
        if (st == OTI_OK){ st = oarrss_copy_to(&E[0], &C[1 + 3]); } // C11 =  a00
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

    if (st == OTI_OK && det != NULL){

        feoarrss_t out = feoarrss_init();

        st = oarrss_copy_to(&d, &out.arr);

        if (st == OTI_OK){
            feoarrss_set_shape(1, 1, nip, &out);
            fe_move(&out, det);
        } else {
            feoarrss_free(&out);
        }

    }

    if (st == OTI_OK && inv != NULL){

        feoarrss_t out = feoarrss_zeros(NULL, 0, n, n, nip, 0);

        if (nip > 0 && oarrss_data(&out.arr) == NULL){
            st = OTI_ERR_MEMORY;
        } else {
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
            fe_move(&out, inv);
        } else {
            feoarrss_free(&out);
        }

    }

    for (r = 0; r < 9; r++){
        oarrss_free(&E[r]);
        oarrss_free(&C[r]);
    }

    oarrss_free(&d);
    oarrss_free(&rd);
    oarrss_free(&t);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_det_to(const feoarrss_t* fe, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = fe->nrows, ip;
    feoarrss_t out = feoarrss_init();
    oarrss_t A, s;
    ssotinum_t dnum = ssoti_init();
    int status = 0;

    oarrss_init_empty(&A);
    oarrss_init_empty(&s);

    if (fe->ncols != n){
        return OTI_LINALG_ERR_SIZE;
    }

    if (n >= 1 && n <= 3){
        return fe_closed_form(fe, res, NULL, dhl);
    }

    out = feoarrss_zeros(NULL, 0, 1, 1, fe->nip, 0);

    if (fe->nip > 0 && oarrss_data(&out.arr) == NULL){
        return OTI_ERR_MEMORY;
    }

    for (ip = 0; ip < fe->nip && status == 0; ip++){

        status = feoarrss_get_ip_to(ip, fe, &A);

        if (status == 0){
            status = oarrss_det_to(&A, &dnum, dhl);
        }

        if (status == 0){

            oarrss_free(&s);
            s = oarrss_zeros(NULL, 0, 1, 1, dnum.trc_order);

            if (oarrss_data(&s) == NULL){
                status = OTI_ERR_MEMORY;
            } else {
                status = oarrss_set_item(&dnum, 0, 0, &s);
            }

            if (status == 0){
                status = feoarrss_set_ip(&s, ip, &out);
            }

        }

    }

    if (status == 0){
        fe_move(&out, res);
    }

    feoarrss_free(&out);
    oarrss_free(&A);
    oarrss_free(&s);
    ssoti_free(&dnum);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int feoarrss_inv_to(const feoarrss_t* fe, feoarrss_t* res, dhelpl_t dhl){

    uint64_t n = fe->nrows, ip;
    feoarrss_t out = feoarrss_init();
    oarrss_t A, Ai;
    int status = 0;

    oarrss_init_empty(&A);
    oarrss_init_empty(&Ai);

    if (fe->ncols != n){
        return OTI_LINALG_ERR_SIZE;
    }

    if (n >= 1 && n <= 3){
        return fe_closed_form(fe, NULL, res, dhl);
    }

    out = feoarrss_zeros(NULL, 0, n, n, fe->nip, 0);

    if (fe->nip > 0 && n > 0 && oarrss_data(&out.arr) == NULL){
        return OTI_ERR_MEMORY;
    }

    for (ip = 0; ip < fe->nip && status == 0; ip++){

        status = feoarrss_get_ip_to(ip, fe, &A);

        if (status == 0){
            status = oarrss_inv_to(&A, &Ai, dhl);
        }

        if (status == 0){
            status = feoarrss_set_ip(&Ai, ip, &out);
        }

    }

    if (status == 0){
        fe_move(&out, res);
    }

    feoarrss_free(&out);
    oarrss_free(&A);
    oarrss_free(&Ai);

    return status;

}
// -------------------------------------------------------------------------------------------------------
