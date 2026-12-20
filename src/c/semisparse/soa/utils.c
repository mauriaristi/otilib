// Semi-sparse SoA arrays: order and derivative plumbing, trunc_dot / trunc_sub / dot_product,
// rom_eval, interp1d, moving_average, inv_block (PLAN-semisparse-sparse-leveling.md, Phase 2).
// Declarations in include/oti/semisparse/soa/utils.h. Unity-built after soa/kernels.c, whose
// product-index source (oarrss_pairsrc_*) it reuses. Temporaries are malloc'd and freed per call,
// so no result-sized buffer outlives a call (plan Phase 0).


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     HELPERS     -----------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Makes res a zero nrows x ncols array over the given bases at truncation order trc (act_order 0).
static int oarrss_util_setup(oarrss_t* res, const bases_t* bases, bases_t k, uint64_t nrows,
                             uint64_t ncols, ord_t trc){

    uint64_t size = 0;
    ndir_t nimag = 0;
    int st;

    st = oarrss_shape_size(nrows, ncols, &size);

    if (st == OTI_OK){
        st = ssoti_nimag_checked(k, trc, &nimag);
    }

    if (st == OTI_OK){
        st = oarrss_reserve(res, k, nrows, ncols, trc);
    }

    if (st == OTI_OK){
        st = oarrss_relayout(res, 0, 0, k, bases, trc);
    }

    if (st != OTI_OK){
        return st;
    }

    oarrss_set_layout(res, 1 + (uint64_t)nimag, nrows, ncols);

    // The order offsets depend only on (k, p), so a lower truncation order keeps a valid layout.
    if (size > 0){
        memset(oarrss_data(res), 0, (size_t)(1 + (uint64_t)nimag) * (size_t)size * sizeof(coeff_t));
    }

    oarrss_set_act_order(res, 0);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether res shares its buffer with arr (then results go through a temporary).
static int oarrss_util_alias(const oarrss_t* res, const oarrss_t* arr){

    return (res == arr) || (oarrss_data(res) != NULL && oarrss_data(res) == oarrss_data(arr));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether n reals are all zero.
static int oarrss_util_zero(const coeff_t* x, uint64_t n){

    uint64_t e;

    for (e = 0; e < n; e++){

        if (x[e] != 0.0){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Order-p blocks of arr in the layout of a union set of nu bases (pos from sshelp_union_bases()), or
// NULL when they are all zero. A pointer into arr when arr's set is the union; otherwise a buffer
// returned through *owned (caller frees).
static int oarrss_util_order_view(const oarrss_t* arr, ord_t p, const bases_t* pos, bases_t nu,
                                  const coeff_t** out, coeff_t** owned){

    bases_t k = oarrss_nbases(arr);
    ord_t trc = oarrss_trc_order(arr), act = oarrss_act_order(arr);
    uint64_t sz = oarrss_size(arr);
    const coeff_t* ad = oarrss_data(arr);
    ndir_t Nu;
    coeff_t* buf;
    int st;

    *owned = NULL;
    *out   = NULL;

    if (p == 0){
        *out = ad;
        return OTI_OK;
    }

    if (p > act || p > trc || k == 0){
        return OTI_OK;
    }

    if (k == nu){
        *out = ad + oarrss_block_index(nu, p, 0) * sz;
        return OTI_OK;
    }

    Nu  = sshelp_ndir_order(nu, p);
    buf = (coeff_t*)calloc((size_t)Nu * sz + 1, sizeof(coeff_t));

    if (buf == NULL){
        return OTI_ERR_MEMORY;
    }

    st = ssutil_expand_order_acc(ad + oarrss_block_index(k, p, 0) * sz,
                                 k, pos, nu, p, sz, 1.0, buf);

    if (st != OTI_OK){
        free(buf);
        return st;
    }

    *owned = buf;
    *out   = buf;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Union of two arrays' active sets: one malloc'd buffer holding the union and both position maps.
static int oarrss_util_union(const oarrss_t* A, const oarrss_t* B, bases_t* nu, bases_t** pos_a,
                             bases_t** pos_b, bases_t** out){

    bases_t ka = oarrss_nbases(A), kb = oarrss_nbases(B);
    size_t nb = (size_t)ka + kb + 1;
    bases_t* buf = (bases_t*)malloc(3 * nb * sizeof(bases_t));

    *out = NULL;

    if (buf == NULL){
        return OTI_ERR_MEMORY;
    }

    *pos_a = buf + nb;
    *pos_b = *pos_a + nb;
    *nu    = sshelp_union_bases(oarrss_bases(A), ka, oarrss_bases(B), kb, buf, *pos_a, *pos_b);
    *out   = buf;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     EXTRACTION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Shared body of oarrss_extract_im_to() and oarrss_extract_deriv_to().
static int oarrss_extract_common(imdir_t idx, ord_t order, const oarrss_t* arr, int deriv,
                                 oarrss_t* res){

    bases_t k = oarrss_nbases(arr), gl[256], r[256], d[256];
    const bases_t* ab = oarrss_bases(arr);
    ord_t trc = oarrss_trc_order(arr), act = oarrss_act_order(arr);
    uint64_t m = oarrss_size(arr), nr = oarrss_nrows(arr), nc = oarrss_ncols(arr), e;
    const coeff_t* ad = oarrss_data(arr);
    ord_t trc_r, act_r, s, i;
    oarrss_t tmp;
    oarrss_t* out;
    int alias = oarrss_util_alias(res, arr), st = OTI_OK;
    sshelp_rank_tab_t tab = {NULL, 0, 0};

    oarrss_init_empty(&tmp);

    if (order == 0){
        return oarrss_copy_to(arr, res);
    }

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    out = alias ? &tmp : res;

    // As arrso_extract_im(): a direction above act_order gives a real zero.
    if (order > act || order > trc){

        st = oarrss_util_setup(out, NULL, 0, nr, nc, 0);

    } else {

        trc_r = (ord_t)(trc - order);
        act_r = (ord_t)(act - order);

        st = oarrss_util_setup(out, ab, k, nr, nc, trc_r);

        if (st == OTI_OK && ssutil_global_to_tuple(idx, order, ab, k, gl)){

            coeff_t fg = deriv ? ssutil_tuple_factor(gl, order) : 1.0;
            coeff_t* od = oarrss_data(out);
            const coeff_t* src;

            if (sshelp_rank_tab_init(&tab, k, trc) != SSHELP_OK){
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }

            src = ad + oarrss_block_index(k, order, sshelp_rank(gl, order, &tab)) * m;

            for (e = 0; e < m; e++){
                od[e] = fg * src[e];
            }

            for (s = 1; s <= act_r; s++){

                ndir_t Ns = sshelp_ndir_order(k, s), j;
                ord_t so = (ord_t)(s + order);

                for (i = 0; i < s; i++){
                    r[i] = 0;
                }

                for (j = 0; j < Ns; j++){

                    coeff_t* dst = od + oarrss_block_index(k, s, j) * m;
                    coeff_t f = 1.0;

                    ssutil_merge_tuples(r, s, gl, order, d);
                    src = ad + oarrss_block_index(k, so, sshelp_rank(d, so, &tab)) * m;

                    if (deriv){
                        f = ssutil_tuple_factor(d, so) / ssutil_tuple_factor(r, s);
                    }

                    for (e = 0; e < m; e++){
                        dst[e] = f * src[e];
                    }

                    sshelp_next_dir(r, s, k);

                }

            }

            sshelp_rank_tab_free(&tab);
            oarrss_set_act_order(out, act_r);

        }

    }

    if (alias && st == OTI_OK){
        st = oarrss_copy_to(&tmp, res);
    }

cleanup:

    sshelp_rank_tab_free(&tab);
    oarrss_free(&tmp);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_extract_im_to(imdir_t idx, ord_t order, const oarrss_t* arr, oarrss_t* res){

    return oarrss_extract_common(idx, order, arr, 0, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_extract_deriv_to(imdir_t idx, ord_t order, const oarrss_t* arr, oarrss_t* res){

    return oarrss_extract_common(idx, order, arr, 1, res);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TRUNCATED ALGEBRA     -------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarrss_trunc_matmul_OO_to(ord_t orda, const oarrss_t* A, ord_t ordb, const oarrss_t* B,
                              oarrss_t* res, dhelpl_t dhl){

    uint64_t nrows = oarrss_nrows(A), ninner = oarrss_ncols(A), ncols = oarrss_ncols(B);
    uint64_t sa = nrows * ninner, sr = nrows * ncols, e;
    ord_t trc_a = oarrss_trc_order(A), trc_b = oarrss_trc_order(B);
    ord_t trc = (trc_a > trc_b) ? trc_a : trc_b;
    unsigned ordr = (unsigned)orda + ordb;
    bases_t *p_u = NULL, *pos_a = NULL, *pos_b = NULL, nu;
    const coeff_t *Ea = NULL, *Eb = NULL;
    coeff_t *own_a = NULL, *own_b = NULL, *work = NULL, *R;
    oarrss_t tmp;
    oarrss_t* out;
    int alias = oarrss_util_alias(res, A) || oarrss_util_alias(res, B), st = OTI_OK;
    ndir_t Na, Nb, i, j;

    oarrss_init_empty(&tmp);

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (ninner != oarrss_nrows(B)){
        return OTI_LINALG_ERR_SIZE;
    }

    if (!oti_lapack_fits(nrows) || !oti_lapack_fits(ninner) || !oti_lapack_fits(ncols)){
        return OTI_LINALG_ERR_SIZE;
    }

    st = oarrss_util_union(A, B, &nu, &pos_a, &pos_b, &p_u);

    if (st != OTI_OK){
        return st;
    }

    out = alias ? &tmp : res;

    Na = sshelp_ndir_order(nu, orda);
    Nb = sshelp_ndir_order(nu, ordb);

    if (ordr <= trc && !oti_lapack_fits(ncols * Nb)){

        free(p_u);
        return OTI_LINALG_ERR_SIZE;

    }

    if (ordr <= trc){

        st = oarrss_util_order_view(A, orda, pos_a, nu, &Ea, &own_a);

        if (st == OTI_OK){
            st = oarrss_util_order_view(B, ordb, pos_b, nu, &Eb, &own_b);
        }

    }

    if (st == OTI_OK){
        st = oarrss_util_setup(out, p_u, nu, nrows, ncols, trc);
    }

    if (st == OTI_OK && Ea != NULL && Eb != NULL && sr > 0 && ninner > 0){

        R = oarrss_data(out) + oarrss_block_index(nu, (ord_t)ordr, 0) * sr;

        if (orda == 0){

            // A_0 [B_1 ... B_Nb]: the order-ordb blocks of B and of the result are contiguous.
            oti_dgemm('N', 'N', (int)nrows, (int)(ncols * Nb), (int)ninner, 1.0, Ea, (int)nrows,
                      Eb, (int)ninner, 0.0, R, (int)nrows);

        } else if (ordb == 0){

            for (i = 0; i < Na; i++){

                const coeff_t* Ai = Ea + (uint64_t)i * sa;

                if (oarrss_util_zero(Ai, sa)){
                    continue;
                }

                oti_dgemm('N', 'N', (int)nrows, (int)ncols, (int)ninner, 1.0, Ai, (int)nrows, Eb,
                          (int)ninner, 0.0, R + (uint64_t)i * sr, (int)nrows);

            }

        } else {

            oarrss_pairsrc_t src;

            st = oarrss_pairsrc_init(nu, orda, ordb, dhl, &src);

            if (st == OTI_OK){

                work = (coeff_t*)malloc((size_t)sr * Nb * sizeof(coeff_t) + 1);

                if (work == NULL){
                    oarrss_pairsrc_free(&src);
                    st = OTI_ERR_MEMORY;
                }

            }

            if (st == OTI_OK){

                for (i = 0; i < Na; i++){

                    const coeff_t* Ai = Ea + (uint64_t)i * sa;

                    if (oarrss_util_zero(Ai, sa)){
                        continue;
                    }

                    oti_dgemm('N', 'N', (int)nrows, (int)(ncols * Nb), (int)ninner, 1.0, Ai,
                              (int)nrows, Eb, (int)ninner, 0.0, work, (int)nrows);

                    for (j = 0; j < Nb; j++){

                        const coeff_t* Wj = work + (uint64_t)j * sr;
                        coeff_t* Rd = R + (uint64_t)oarrss_pairsrc_idx(&src, i, j) * sr;

                        for (e = 0; e < sr; e++){
                            Rd[e] += Wj[e];
                        }

                    }

                }

                oarrss_pairsrc_free(&src);
                free(work);

            }

        }

        if (st == OTI_OK){
            oarrss_set_act_order(out, (ord_t)ordr);
        }

    }

    free(own_a);
    free(own_b);
    free(p_u);

    if (alias){

        if (st == OTI_OK){
            st = oarrss_copy_to(&tmp, res);
        }

        oarrss_free(&tmp);

    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_trunc_sub_OO_to(ord_t order, const oarrss_t* A, const oarrss_t* B, oarrss_t* res){

    bases_t ka = oarrss_nbases(A), kb = oarrss_nbases(B);
    ord_t trc_a = oarrss_trc_order(A), trc_b = oarrss_trc_order(B);
    ord_t act_a = oarrss_act_order(A), act_b = oarrss_act_order(B);
    ord_t trc = (trc_a > trc_b) ? trc_a : trc_b;
    uint64_t nr = oarrss_nrows(A), nc = oarrss_ncols(A), m = oarrss_size(A), e;
    const coeff_t *ad = oarrss_data(A), *bd = oarrss_data(B);
    bases_t *p_u = NULL, *pos_a = NULL, *pos_b = NULL, nu;
    oarrss_t tmp;
    oarrss_t* out;
    int alias = oarrss_util_alias(res, A) || oarrss_util_alias(res, B), st = OTI_OK;

    oarrss_init_empty(&tmp);

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (nr != oarrss_nrows(B) || nc != oarrss_ncols(B)){
        return OTI_LINALG_ERR_SIZE;
    }

    st = oarrss_util_union(A, B, &nu, &pos_a, &pos_b, &p_u);

    if (st != OTI_OK){
        return st;
    }

    out = alias ? &tmp : res;

    st = oarrss_util_setup(out, p_u, nu, nr, nc, trc);

    if (st == OTI_OK){

        if (order == 0){

            coeff_t* od = oarrss_data(out);

            for (e = 0; e < m; e++){
                od[e] = ad[e] - bd[e];
            }

        } else if (order <= trc){

            coeff_t* dst = oarrss_data(out) + oarrss_block_index(nu, order, 0) * m;

            if (order <= act_a && order <= trc_a && ka > 0){
                st = ssutil_expand_order_acc(ad + oarrss_block_index(ka, order, 0) * m,
                                             ka, pos_a, nu, order, m, 1.0, dst);
            }

            if (st == OTI_OK && order <= act_b && order <= trc_b && kb > 0){
                st = ssutil_expand_order_acc(bd + oarrss_block_index(kb, order, 0) * m,
                                             kb, pos_b, nu, order, m, -1.0, dst);
            }

            if (st == OTI_OK){
                oarrss_set_act_order(out, order);
            }

        }

    }

    free(p_u);

    if (alias){

        if (st == OTI_OK){
            st = oarrss_copy_to(&tmp, res);
        }

        oarrss_free(&tmp);

    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_dot_product_OO_to(const oarrss_t* A, const oarrss_t* B, ssotinum_t* res, dhelpl_t dhl){

    uint64_t m = oarrss_size(A), e;
    bases_t ka = oarrss_nbases(A), kb = oarrss_nbases(B);
    ord_t trc_a = oarrss_trc_order(A), trc_b = oarrss_trc_order(B);
    ord_t act_a = oarrss_act_order(A), act_b = oarrss_act_order(B);
    ord_t trc = (trc_a > trc_b) ? trc_a : trc_b;
    ord_t atop = (act_a < trc_a) ? act_a : trc_a;
    ord_t btop = (act_b < trc_b) ? act_b : trc_b;
    ord_t p, q;
    bases_t *p_u = NULL, *pos_a = NULL, *pos_b = NULL, nu;
    coeff_t *own_a = NULL, *own_b = NULL, s;
    const coeff_t *Ea, *Eb;
    ssotinum_t tmp = ssoti_init();
    size_t nbytes = 0;
    int st = OTI_OK;

    if (m != oarrss_size(B)){
        return OTI_LINALG_ERR_SIZE;
    }

    st = oarrss_util_union(A, B, &nu, &pos_a, &pos_b, &p_u);

    if (st != OTI_OK){
        return st;
    }

    // Operands over another set are expanded once into the union layout, orders 0..own trc.
    if (ka == nu){

        Ea = oarrss_data(A);

    } else {

        st = oarrss_databytes(nu, trc_a, m, &nbytes);

        if (st != OTI_OK){
            goto cleanup;
        }

        own_a = (coeff_t*)malloc(nbytes + 1);

        if (own_a == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }

        st = oarrss_kernel_expand(A, pos_a, nu, trc_a, own_a);

        if (st != OTI_OK){
            goto cleanup;
        }

        Ea = own_a;

    }

    if (kb == nu){

        Eb = oarrss_data(B);

    } else {

        st = oarrss_databytes(nu, trc_b, m, &nbytes);

        if (st != OTI_OK){
            goto cleanup;
        }

        own_b = (coeff_t*)malloc(nbytes + 1);

        if (own_b == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }

        st = oarrss_kernel_expand(B, pos_b, nu, trc_b, own_b);

        if (st != OTI_OK){
            goto cleanup;
        }

        Eb = own_b;

    }

    st = ssoti_create_empty_to(p_u, nu, trc, &tmp);

    if (st != OTI_OK){
        goto cleanup;
    }

    s = 0.0;

    for (e = 0; e < m; e++){
        s += Ea[e] * Eb[e];
    }

    tmp.re = s;

    for (p = 0; p <= atop; p++){

        ndir_t Np = sshelp_ndir_order(nu, p), i, j;

        for (q = 0; q <= btop && p + q <= trc; q++){

            ndir_t Nq = sshelp_ndir_order(nu, q);
            uint64_t bp, bq;
            coeff_t* Rq;
            oarrss_pairsrc_t src;

            if (p + q == 0){
                continue;
            }

            st = oarrss_pairsrc_init(nu, p, q, dhl, &src);

            if (st != OTI_OK){
                goto cleanup;
            }

            Rq = tmp.p_im + sshelp_order_offset(nu, (ord_t)(p + q));
            bp = oarrss_block_index(nu, p, 0);
            bq = oarrss_block_index(nu, q, 0);

            for (i = 0; i < Np; i++){

                const coeff_t* Ai = Ea + (bp + i) * m;

                if (oarrss_util_zero(Ai, m)){
                    continue;
                }

                for (j = 0; j < Nq; j++){

                    const coeff_t* Bj = Eb + (bq + j) * m;

                    s = 0.0;

                    for (e = 0; e < m; e++){
                        s += Ai[e] * Bj[e];
                    }

                    Rq[oarrss_pairsrc_idx(&src, i, j)] += s;

                }

            }

            oarrss_pairsrc_free(&src);

        }

    }

    tmp.act_order = ((unsigned)atop + btop < trc) ? (ord_t)(atop + btop) : trc;
    st = ssoti_copy_to(&tmp, res);

cleanup:

    ssoti_free(&tmp);
    free(own_a);
    free(own_b);
    free(p_u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ROM EVALUATION     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarrss_rom_eval_to(const oarrss_t* arr, const coeff_t* deltas, oarrss_t* res){

    bases_t k = oarrss_nbases(arr), u[256];
    uint64_t m = oarrss_size(arr), nr = oarrss_nrows(arr), nc = oarrss_ncols(arr), e;
    ord_t trc = oarrss_trc_order(arr), act = oarrss_act_order(arr);
    ord_t top = (act < trc) ? act : trc, p, i;
    const coeff_t* ad = oarrss_data(arr);
    coeff_t* val;
    int st;

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    val = (coeff_t*)malloc((size_t)m * sizeof(coeff_t) + 1);

    if (val == NULL){
        return OTI_ERR_MEMORY;
    }

    if (m > 0){
        memcpy(val, ad, (size_t)m * sizeof(coeff_t));
    }

    for (p = 1; p <= top; p++){

        ndir_t Np = sshelp_ndir_order(k, p), j;

        for (i = 0; i < p; i++){
            u[i] = 0;
        }

        for (j = 0; j < Np; j++){

            const coeff_t* blk = ad + oarrss_block_index(k, p, j) * m;
            coeff_t mono = 1.0;

            for (i = 0; i < p; i++){
                mono *= deltas[u[i]];
            }

            if (mono != 0.0){

                for (e = 0; e < m; e++){
                    val[e] += blk[e] * mono;
                }

            }

            sshelp_next_dir(u, p, k);

        }

    }

    st = oarrss_util_setup(res, NULL, 0, nr, nc, 0);

    if (st == OTI_OK && m > 0){
        memcpy(oarrss_data(res), val, (size_t)m * sizeof(coeff_t));
    }

    free(val);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     GLOBAL LAYOUTS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Copies a column-major nrows x ncols block into a row-major one (scaled).
static void oarrss_util_block_to_rowmajor(const coeff_t* blk, uint64_t nrows, uint64_t ncols,
                                          coeff_t f, coeff_t* out, uint64_t ldo){

    uint64_t r, c;

    for (r = 0; r < nrows; r++){

        for (c = 0; c < ncols; c++){
            out[r * ldo + c] = f * blk[r + c * nrows];
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_get_all_ims_to(const oarrss_t* arr, bases_t nbasis, ord_t order, int derivs,
                          coeff_t* out){

    bases_t k, u[256], g[256];
    const bases_t* ab;
    uint64_t m, nr, nc;
    ord_t trc, act, top, p, i;
    const coeff_t* ad;
    ndir_t ntot = 0;
    int st;

    if (arr == NULL || out == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    // Ranks above 2, C-order 2-D, or strided views: pack into C order and relabel as a 1-D vector
    // so oarrss_util_block_to_rowmajor() writes C-ordered (ndir, *shape) directly.
    if (oarrss_ndim(arr) > 2 || !oarrss_canon(arr)){

        oarrss_t t;
        oarrss_shape_t S = oarrss_shape_of(arr), V;

        oarrss_init_empty(&t);
        S.layout = ND_LAYOUT_C;
        V.sdim   = 1;
        V.layout = ND_LAYOUT_F;
        V.ext[0] = oarrss_size(arr);
        st       = oarrss_pack(arr, &S, &t);

        if (st == OTI_OK){
            oarrss_set_layout_s(&t, (uint64_t)t.blocks.shape[0], &V);
            st = oarrss_get_all_ims_to(&t, nbasis, order, derivs, out);
        }

        oarrss_free(&t);
        return st;

    }

    st = ssoti_nimag_checked(nbasis, order, &ntot);

    if (st != OTI_OK){
        return st;
    }

    k   = oarrss_nbases(arr);
    ab  = oarrss_bases(arr);
    m   = oarrss_size(arr);
    nr  = oarrss_nrows(arr);
    nc  = oarrss_ncols(arr);
    trc = oarrss_trc_order(arr);
    act = oarrss_act_order(arr);
    top = (act < trc) ? act : trc;
    ad  = oarrss_data(arr);

    if (m != 0 && (1 + (uint64_t)ntot) > SIZE_MAX / sizeof(coeff_t) / m){
        return OTI_ERR_MEMORY;
    }

    memset(out, 0, (size_t)((1 + (uint64_t)ntot) * m) * sizeof(coeff_t));

    if (m == 0){
        return OTI_OK;
    }

    oarrss_util_block_to_rowmajor(ad, nr, nc, 1.0, out, nc);

    if (order < top){
        top = order;
    }

    for (p = 1; p <= top; p++){

        ndir_t Np = sshelp_ndir_order(k, p), j;
        uint64_t base = 1 + (uint64_t)sshelp_order_offset(nbasis, p);

        for (i = 0; i < p; i++){
            u[i] = 0;
        }

        for (j = 0; j < Np; j++){

            for (i = 0; i < p; i++){
                g[i] = ab[u[i]];
            }

            if (g[p - 1] <= nbasis){

                coeff_t f = derivs ? ssutil_tuple_factor(u, p) : 1.0;
                uint64_t d = base + sshelp_global_rank(g, p);

                oarrss_util_block_to_rowmajor(ad + oarrss_block_index(k, p, j) * m, nr, nc,
                                              f, out + d * m, nc);

            }

            sshelp_next_dir(u, p, k);

        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
bases_t oarrss_order_max_base(ord_t p, const oarrss_t* arr){

    bases_t k, u[256];
    const bases_t* ab;
    uint64_t m;
    const coeff_t* ad;
    ndir_t Np, j;

    if (arr == NULL){
        return 0;
    }

    if (p == 0 || p > oarrss_act_order(arr) || p > oarrss_trc_order(arr) || oarrss_nbases(arr) == 0){
        return 0;
    }

    if (oarrss_compact_layout(arr) == OARRSS_LAYOUT_NONE){

        oarrss_t t;
        oarrss_shape_t S = oarrss_shape_f(arr);
        bases_t b = 0;

        oarrss_init_empty(&t);

        if (oarrss_pack(arr, &S, &t) == OTI_OK){
            b = oarrss_order_max_base(p, &t);
        }

        oarrss_free(&t);
        return b;

    }

    k  = oarrss_nbases(arr);
    ab = oarrss_bases(arr);
    m  = oarrss_size(arr);
    ad = oarrss_data(arr);
    Np = sshelp_ndir_order(k, p);

    // Colex order: the last nonzero direction has the largest last (= largest) base.
    for (j = Np; j > 0; j--){

        if (!oarrss_util_zero(ad + oarrss_block_index(k, p, j - 1) * m, m)){

            sshelp_unrank(j - 1, p, u);
            return ab[u[p - 1]];

        }

    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_get_order_im_array_to(ord_t p, const oarrss_t* arr, ndir_t width, coeff_t* out){

    bases_t k, u[256], g[256];
    const bases_t* ab;
    uint64_t m, nr, nc, ldo;
    const coeff_t* ad;
    ord_t i;
    ndir_t Np, j;

    if (arr == NULL || out == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_ndim(arr) > 2){
        return OTI_ERR_SHAPE;
    }

    if (!oarrss_canon(arr)){

        oarrss_t t;
        oarrss_shape_t S = oarrss_shape_f(arr);
        int st;

        oarrss_init_empty(&t);
        st = oarrss_pack(arr, &S, &t);

        if (st == OTI_OK){
            st = oarrss_get_order_im_array_to(p, &t, width, out);
        }

        oarrss_free(&t);
        return st;

    }

    k   = oarrss_nbases(arr);
    ab  = oarrss_bases(arr);
    m   = oarrss_size(arr);
    nr  = oarrss_nrows(arr);
    nc  = oarrss_ncols(arr);
    ldo = nc * width;
    ad  = oarrss_data(arr);

    if (width != 0 && (ldo / width != nc || m > SIZE_MAX / sizeof(coeff_t) / width)){
        return OTI_ERR_MEMORY;
    }

    memset(out, 0, (size_t)m * width * sizeof(coeff_t));

    if (width == 0 || m == 0){
        return OTI_OK;
    }

    if (p == 0){

        oarrss_util_block_to_rowmajor(ad, nr, nc, 1.0, out, ldo);
        return OTI_OK;

    }

    if (p > oarrss_act_order(arr) || p > oarrss_trc_order(arr) || k == 0){
        return OTI_OK;
    }

    Np = sshelp_ndir_order(k, p);

    for (i = 0; i < p; i++){
        u[i] = 0;
    }

    for (j = 0; j < Np; j++){

        imdir_t gidx;

        for (i = 0; i < p; i++){
            g[i] = ab[u[i]];
        }

        gidx = sshelp_global_rank(g, p);

        if (gidx < width){
            oarrss_util_block_to_rowmajor(ad + oarrss_block_index(k, p, j) * m, nr, nc,
                                          1.0, out + nc * (uint64_t)gidx, ldo);
        }

        sshelp_next_dir(u, p, k);

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_add_order_im_array(ord_t p, const coeff_t* in, ndir_t width, oarrss_t* arr){

    uint64_t nr, nc, ldi, r, c;
    int64_t sb, s1, s2;
    uint8_t *nz = NULL, *mark = NULL;
    bases_t *newb = NULL, nnew;
    ndir_t gidx;
    uint32_t b;
    int any = 0, st = OTI_OK;

    if (arr == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_ndim(arr) > 2){
        return OTI_ERR_SHAPE;
    }

    if (!oarrss_res_writeable(arr)){
        return OTI_ERR_READONLY;
    }

    if (width == 0 || oarrss_size(arr) == 0){
        return OTI_OK;
    }

    if (in == NULL){
        return OTI_ERR_ARGUMENT;
    }

    nr  = oarrss_nrows(arr);
    nc  = oarrss_ncols(arr);
    ldi = nc * width;
    s1  = (oarrss_ndim(arr) >= 1) ? arr->blocks.strides[1] : 0;
    s2  = (oarrss_ndim(arr) >= 2) ? arr->blocks.strides[2] : 0;

    if (p == 0){

        coeff_t* ad = oarrss_data(arr);

        for (r = 0; r < nr; r++){

            for (c = 0; c < nc; c++){
                ad[(int64_t)r * s1 + (int64_t)c * s2] += in[r * ldi + c];
            }

        }

        return OTI_OK;

    }

    nz   = (uint8_t*)calloc((size_t)width + 1, 1);
    mark = (uint8_t*)calloc(65536, 1);

    if (nz == NULL || mark == NULL){
        free(nz);
        free(mark);
        return OTI_ERR_MEMORY;
    }

    for (r = 0; r < nr; r++){

        const coeff_t* row = in + r * ldi;

        for (gidx = 0; gidx < width; gidx++){

            const coeff_t* seg = row + nc * (uint64_t)gidx;

            if (!nz[gidx] && !oarrss_util_zero(seg, nc)){

                nz[gidx] = 1;
                any      = 1;

            }

        }

    }

    if (!any){

        free(nz);
        free(mark);
        return OTI_OK;

    }

    nnew = ssutil_mark_global_bases(p, nz, width, mark);
    newb = (bases_t*)malloc((size_t)nnew * sizeof(bases_t) + 1);

    if (newb == NULL){
        free(nz);
        free(mark);
        return OTI_ERR_MEMORY;
    }

    nnew = 0;

    for (b = 1; b < 65536; b++){

        if (mark[b]){
            newb[nnew++] = (bases_t)b;
        }

    }

    // Grow in place (preserving 0-D/1-D/2-D shape; fails OTI_ERR_BUSY on views or shared roots).
    st = oarrss_grow_layout(arr, newb, nnew, (p > oarrss_trc_order(arr)) ? p : oarrss_trc_order(arr));

    if (st == OTI_OK){

        sb = arr->blocks.strides[0];
        s1 = (oarrss_ndim(arr) >= 1) ? arr->blocks.strides[1] : 0;
        s2 = (oarrss_ndim(arr) >= 2) ? arr->blocks.strides[2] : 0;

        for (gidx = 0; gidx < width; gidx++){

            bases_t k = oarrss_nbases(arr);
            ndir_t l;
            coeff_t* blk;

            if (!nz[gidx]){
                continue;
            }

            if (sshelp_global_to_local((imdir_t)gidx, p, oarrss_bases(arr), k, &l) != 1){
                continue;
            }

            blk = oarrss_data(arr) + (int64_t)oarrss_block_index(k, p, l) * sb;

            for (r = 0; r < nr; r++){

                for (c = 0; c < nc; c++){
                    blk[(int64_t)r * s1 + (int64_t)c * s2] +=
                        in[r * ldi + c + nc * (uint64_t)gidx];
                }

            }

        }

        if (oarrss_act_order(arr) < p){
            oarrss_set_act_order(arr, p);
        }

    }

    free(newb);
    free(nz);
    free(mark);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FILTERS AND INTERPOLATION     -----------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarrss_moving_average_to(const oarrss_t* arr, uint64_t size, oarrss_t* res){

    uint64_t n = oarrss_size(arr), k, j, b, nblocks;
    bases_t ka = oarrss_nbases(arr);
    ord_t trc = oarrss_trc_order(arr), act = oarrss_act_order(arr);
    int64_t left, right;
    ord_t top = (act < trc) ? act : trc;
    const coeff_t* ad = oarrss_data(arr);
    coeff_t* rd;
    coeff_t factor;
    int st;

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (size == 0){
        return OTI_LINALG_ERR_SIZE;
    }

    factor  = 1.0 / (coeff_t)size;
    left    = (int64_t)size - (int64_t)(size / 2) - 1;
    right   = (int64_t)size - left;
    nblocks = 1 + sshelp_ndir_total(ka, top);

    st = oarrss_util_setup(res, oarrss_bases(arr), ka, n, 1, trc);

    if (st != OTI_OK){
        return st;
    }

    rd = oarrss_data(res);

    // Same operation order as the sparse filter, so every coefficient matches it exactly.
    for (b = 0; b < nblocks; b++){

        const coeff_t* src = ad + b * n;
        coeff_t* dst = rd + b * n;

        for (k = 0; k < n; k++){

            int64_t lo = (int64_t)k - left, hi = (int64_t)k + right;
            uint64_t startj = (lo > 0) ? (uint64_t)lo : 0;
            uint64_t endj = (hi < (int64_t)n) ? (uint64_t)hi : n;
            int64_t nmis_s = (lo < 0) ? -lo : 0;
            int64_t nmis_e = (hi > (int64_t)n) ? hi - (int64_t)n : 0;
            coeff_t value = 0.0;

            if (nmis_s > 0){
                value = factor * (src[startj] * (coeff_t)nmis_s);
            }

            if (nmis_e > 0){
                value = value + factor * (src[endj - 1] * (coeff_t)nmis_e);
            }

            for (j = startj; j < endj; j++){
                value += src[j] * factor;
            }

            dst[k] = value;

        }

    }

    oarrss_set_act_order(res, act);

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_interp1d_o_to(const oarrss_t* xvals, const oarrss_t* yvals, const ssotinum_t* x,
                         ssotinum_t* res, dhelpl_t dhl){

    uint64_t n = oarrss_nrows(xvals), start, finish, mid, rang;
    const coeff_t* xr = oarrss_data(xvals);
    coeff_t xv = x->re;
    ssotinum_t y0 = ssoti_init(), y1 = ssoti_init(), x0 = ssoti_init(), x1 = ssoti_init();
    ssotinum_t dy = ssoti_init(), dx = ssoti_init(), slope = ssoti_init(), t = ssoti_init();
    int st;

    if (n == 0 || oarrss_size(xvals) == 0 || oarrss_nrows(yvals) < n || oarrss_ncols(yvals) == 0){
        return OTI_LINALG_ERR_SIZE;
    }

    if (xv < xr[0] || n == 1){
        return oarrss_get_item_to(0, 0, yvals, res);
    }

    if (xv > xr[n - 1]){
        return oarrss_get_item_to(n - 1, 0, yvals, res);
    }

    // Bisection of the sparse interp1d(), 1-based: x[mid-1] <= x.re <= x[mid] at the end.
    start  = 1;
    finish = n;
    rang   = finish - start;
    mid    = (finish + start) / 2;

    while (rang > 1){

        if (xv > xr[mid - 1]){
            start = mid;
        } else {
            finish = mid;
        }

        rang = finish - start;
        mid  = (finish + start) / 2;

    }

    st = oarrss_get_item_to(mid - 1, 0, yvals, &y0);
    if (st == OTI_OK){ st = oarrss_get_item_to(mid, 0, yvals, &y1); }
    if (st == OTI_OK){ st = oarrss_get_item_to(mid - 1, 0, xvals, &x0); }
    if (st == OTI_OK){ st = oarrss_get_item_to(mid, 0, xvals, &x1); }
    if (st == OTI_OK){ st = ssoti_sub_oo_to(&y1, &y0, &dy, dhl); }
    if (st == OTI_OK){ st = ssoti_sub_oo_to(&x1, &x0, &dx, dhl); }
    if (st == OTI_OK){ st = ssoti_div_oo_to(&dy, &dx, &slope, dhl); }
    if (st == OTI_OK){ st = ssoti_sub_oo_to(x, &x0, &t, dhl); }
    if (st == OTI_OK){ st = ssoti_mul_oo_to(&slope, &t, &dy, dhl); }
    if (st == OTI_OK){ st = ssoti_sum_oo_to(&dy, &y0, res, dhl); }

    ssoti_free(&y0);
    ssoti_free(&y1);
    ssoti_free(&x0);
    ssoti_free(&x1);
    ssoti_free(&dy);
    ssoti_free(&dx);
    ssoti_free(&slope);
    ssoti_free(&t);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_interp1d_O_to(const oarrss_t* xvals, const oarrss_t* yvals, const oarrss_t* X,
                         oarrss_t* res, dhelpl_t dhl){

    ord_t trc = oarrss_trc_order(X), xt = oarrss_trc_order(xvals), yt = oarrss_trc_order(yvals);
    uint64_t nr = oarrss_nrows(X), nc = oarrss_ncols(X);
    ssotinum_t xe = ssoti_init(), ye = ssoti_init();
    uint64_t i, j;
    int status;

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (xt > trc){
        trc = xt;
    }

    if (yt > trc){
        trc = yt;
    }

    status = oarrss_util_setup(res, NULL, 0, nr, nc, trc);

    for (j = 0; j < nc && status == 0; j++){

        for (i = 0; i < nr && status == 0; i++){

            status = oarrss_get_item_to(i, j, X, &xe);

            if (status == OTI_OK){
                status = oarrss_interp1d_o_to(xvals, yvals, &xe, &ye, dhl);
            }

            if (status == OTI_OK){
                status = oarrss_set_item(&ye, i, j, res);
            }

        }

    }

    ssoti_free(&xe);
    ssoti_free(&ye);

    return status;

}
// -------------------------------------------------------------------------------------------------------
