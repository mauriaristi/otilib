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

    bases_t k = oarrss_nbases(arr);
    uint64_t m = oarrss_size(arr);
    oarrss_shape_t S = oarrss_shape_of(arr);
    ord_t trc = oarrss_trc_order(arr), act = oarrss_act_order(arr);
    ord_t top = (act < trc) ? act : trc;
    const coeff_t* dp_stk[64];
    const coeff_t** D_ptrs = dp_stk;
    oarrss_t packed, local;
    const coeff_t* base;
    coeff_t* out_buf = NULL;
    bases_t v;
    int st = OTI_OK;

    oarrss_init_empty(&packed);
    oarrss_init_empty(&local);

    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    if (k > 64){
        D_ptrs = (const coeff_t**)malloc((size_t)k * sizeof(const coeff_t*));
        if (D_ptrs == NULL){
            return OTI_ERR_MEMORY;
        }
    }

    for (v = 0; v < k; v++){
        D_ptrs[v] = deltas + v;
    }

    if (S.layout == OARRSS_LAYOUT_NONE){
        S.layout = ND_LAYOUT_F;
        st = oarrss_pack(arr, &S, &packed);
        if (st != OTI_OK){
            goto cleanup;
        }
        base = oarrss_data(&packed);
    } else {
        base = oarrss_data(arr);
    }

    st = oarrss_new_owned(&local, (size_t)m, 0, NULL, 0, 0, 0);
    if (st != OTI_OK){
        goto cleanup;
    }
    oarrss_set_layout_s(&local, 1u, &S);
    oarrss_set_act_order(&local, 0);
    out_buf = oarrss_data(&local);

    if (m > 0){
        st = oti_rom_eval_real_outer_core(base, base + m, NULL, m, k, top, D_ptrs, 1u, out_buf);
    }

    if (st == OTI_OK){
        st = oarrss_store(&local, res);
    } else {
        oarrss_free(&local);
    }

cleanup:
    oarrss_free(&packed);
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Computes element-axis broadcast of nb oarrss_t arrays into (ndim_pts, shape_pts).
static int oarrss_rom_bcast_deltas(bases_t nb, const oarrss_t* const* deltas,
                                   int32_t* p_ndim, int64_t* shape_pts){

    ndarr_t d_stk[64];
    const ndarr_t* p_stk[64];
    ndarr_t* desc = d_stk;
    const ndarr_t** ptrs = p_stk;
    bases_t i;
    int st;

    if (nb == 0){
        *p_ndim = 0;
        return OTI_OK;
    }

    if (nb > 64){
        desc = (ndarr_t*)malloc((size_t)nb * sizeof(ndarr_t));
        ptrs = (const ndarr_t**)malloc((size_t)nb * sizeof(const ndarr_t*));
        if (desc == NULL || ptrs == NULL){
            free(desc);
            free(ptrs);
            return OTI_ERR_MEMORY;
        }
    }

    for (i = 0; i < nb; i++){
        int32_t nd = oarrss_ndim(deltas[i]);
        int32_t ax;
        nd_init_empty(&desc[i]);
        desc[i].ndim  = nd;
        desc[i].dtype = OTI_F64;
        for (ax = 0; ax < nd; ax++){
            desc[i].shape[ax]   = deltas[i]->blocks.shape[ax + 1];
            desc[i].strides[ax] = deltas[i]->blocks.strides[ax + 1];
        }
        ptrs[i] = &desc[i];
    }

    st = nd_broadcast_shapes((int32_t)nb, ptrs, p_ndim, shape_pts);

    if (desc != d_stk){ free(desc); }
    if (ptrs != p_stk){ free(ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Computes union basis list U_D across k_eff oarrss_t deltas (only active bases up to trc_out).
static int oarrss_rom_union_oti(bases_t k_eff, const bases_t* src_idx,
                                const oarrss_t* const* deltas, ord_t trc_out,
                                bases_t** pp_u, bases_t* p_ku){

    size_t u_cap = 0;
    bases_t *u = NULL, *tmp = NULL, *pa = NULL, *pb = NULL;
    bases_t ku = 0, v;

    *pp_u = NULL;
    *p_ku = 0;

    for (v = 0; v < k_eff; v++){
        const oarrss_t* dv = deltas[src_idx[v]];
        ord_t dt = (oarrss_act_order(dv) < oarrss_trc_order(dv))
                 ? oarrss_act_order(dv) : oarrss_trc_order(dv);
        if (dt > trc_out){ dt = trc_out; }
        if (dt > 0){
            u_cap += (size_t)oarrss_nbases(dv);
        }
    }

    if (u_cap == 0){
        return OTI_OK;
    }

    u   = (bases_t*)malloc(u_cap * sizeof(bases_t));
    tmp = (bases_t*)malloc(u_cap * sizeof(bases_t));
    pa  = (bases_t*)malloc(u_cap * sizeof(bases_t));
    pb  = (bases_t*)malloc(u_cap * sizeof(bases_t));
    if (u == NULL || tmp == NULL || pa == NULL || pb == NULL){
        free(u); free(tmp); free(pa); free(pb);
        return OTI_ERR_MEMORY;
    }

    for (v = 0; v < k_eff; v++){
        const oarrss_t* dv = deltas[src_idx[v]];
        ord_t dt = (oarrss_act_order(dv) < oarrss_trc_order(dv))
                 ? oarrss_act_order(dv) : oarrss_trc_order(dv);
        if (dt > trc_out){ dt = trc_out; }
        if (dt > 0 && oarrss_nbases(dv) > 0){
            ku = sshelp_union_bases(u, ku, oarrss_bases(dv), oarrss_nbases(dv), tmp, pa, pb);
            memcpy(u, tmp, (size_t)ku * sizeof(bases_t));
        }
    }

    free(tmp);
    free(pa);
    free(pb);
    *pp_u = u;
    *p_ku = ku;
    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Expands an oarrss_t delta into compact C-order over (u_bases, ku, trc_out) with target shape
// shape_pts (or returns zero-copy pointer if already matching).
static int oarrss_rom_expand_delta_outer(const oarrss_t* dv, const bases_t* u_bases, bases_t ku,
                                         ord_t trc_out, int32_t ndim_pts,
                                         const int64_t* shape_pts, uint64_t P,
                                         const coeff_t** out_ptr, oarrss_t* owned){

    bases_t kd = oarrss_nbases(dv);
    ord_t trc_d = oarrss_trc_order(dv), act_d = oarrss_act_order(dv);
    ord_t dt = (act_d < trc_d) ? act_d : trc_d;
    int same_bases = (kd == ku) && (ku == 0 || memcmp(oarrss_bases(dv), u_bases,
                                                      (size_t)ku * sizeof(bases_t)) == 0);
    int same_shape = (oarrss_ndim(dv) == ndim_pts);
    int32_t ax;
    oarrss_shape_t S_d, S_pts;
    oarrss_t tmp_d;
    uint64_t nblocks, sz_out = 0;
    size_t need = 0;
    int st = OTI_OK;

    oarrss_init_empty(owned);
    oarrss_init_empty(&tmp_d);

    if (dt > trc_out){ dt = trc_out; }

    for (ax = 0; same_shape && ax < ndim_pts; ax++){
        if (dv->blocks.shape[ax + 1] != shape_pts[ax]){
            same_shape = 0;
        }
    }

    if (same_shape && oarrss_elems_compact(dv, ND_LAYOUT_C)
        && (dt == 0 || (same_bases && trc_d >= trc_out))){
        *out_ptr = oarrss_data(dv);
        return OTI_OK;
    }

    // Build broadcast C-order packed copy over S_pts.
    S_d.sdim = oarrss_ndim(dv);
    S_d.layout = ND_LAYOUT_C;
    for (ax = 0; ax < S_d.sdim; ax++){
        S_d.ext[ax] = (uint64_t)dv->blocks.shape[ax + 1];
    }

    S_pts.sdim = ndim_pts;
    S_pts.layout = ND_LAYOUT_C;
    for (ax = 0; ax < ndim_pts; ax++){
        S_pts.ext[ax] = (uint64_t)shape_pts[ax];
    }

    st = oarrss_layout_size(ku, trc_out, &S_pts, 1, &nblocks, &sz_out, &need);
    if (st == OTI_OK){
        st = oarrss_new_owned(owned, need, ku, u_bases, ku, trc_out, 0);
    }
    if (st != OTI_OK){
        return st;
    }
    oarrss_set_layout_s(owned, nblocks, &S_pts);
    if (need > 0){
        memset(oarrss_data(owned), 0, need * sizeof(coeff_t));
    }

    if (P > 0){
        // Wrap real + active orders of dv, broadcast each block to shape_pts.
        ndarr_t src_desc, bview, dst_desc;
        bases_t bpos_stk[64];
        bases_t* bpos = NULL;
        ord_t p;

        nd_init_empty(&src_desc);
        src_desc.ndim  = oarrss_ndim(dv);
        src_desc.dtype = OTI_F64;
        for (ax = 0; ax < src_desc.ndim; ax++){
            src_desc.shape[ax]   = dv->blocks.shape[ax + 1];
            src_desc.strides[ax] = dv->blocks.strides[ax + 1];
        }

        // Order 0 (real block).
        src_desc.data = oarrss_data(dv);
        nd_init_empty(&bview);
        st = nd_view_broadcast_to(&src_desc, ndim_pts, shape_pts, &bview);
        if (st == OTI_OK){
            nd_init_empty(&dst_desc);
            dst_desc.ndim = ndim_pts;
            dst_desc.dtype = OTI_F64;
            dst_desc.data = oarrss_data(owned);
            dst_desc.flags = ND_C_CONTIG | ND_WRITEABLE;
            if (ndim_pts > 0){
                int64_t stride = 1;
                for (ax = ndim_pts - 1; ax >= 0; ax--){
                    dst_desc.shape[ax]   = shape_pts[ax];
                    dst_desc.strides[ax] = stride;
                    stride *= shape_pts[ax];
                }
            }
            nd_update_flags(&dst_desc);
dst_desc.flags |= ND_WRITEABLE;
st = nd_assign(NULL, &bview, &dst_desc);
        }

        if (st == OTI_OK && dt > 0 && kd > 0){
            bpos = (kd <= 64) ? bpos_stk : (bases_t*)malloc((size_t)kd * sizeof(bases_t));
            if (bpos == NULL){
                st = OTI_ERR_MEMORY;
            } else {
                for (bases_t u = 0; u < kd; u++){
                    ssutil_base_search(oarrss_bases(dv)[u], u_bases, ku, &bpos[u]);
                }
                for (p = 1; p <= dt && st == OTI_OK; p++){
                    ndir_t np = sshelp_ndir_order(kd, p), d;
                    uint64_t os = oarrss_block_index(kd, p, 0);
                    uint64_t od = oarrss_block_index(ku, p, 0);
                    int identity = sshelp_is_leading(bpos, kd);
                    ndir_t* map = NULL;
                    size_t mlen = 0;
                    if (!identity){
                        st = oti_soa_basis_map_size(kd, p, &mlen);
                        if (st == OTI_OK){
                            map = (ndir_t*)malloc(mlen * sizeof(ndir_t));
                            if (map == NULL){ st = OTI_ERR_MEMORY; }
                        }
                        if (st == OTI_OK){
                            st = oti_soa_fill_basis_map(bpos, kd, ku, p, map);
                        }
                    }
                    for (d = 0; d < np && st == OTI_OK; d++){
                        uint64_t dst_blk = od + (identity ? d : map[1u + sshelp_order_offset(kd, p) + d]);
                        src_desc.data = oarrss_data(dv) + (int64_t)(os + d) * oarrss_bstride(dv);
                        nd_init_empty(&bview);
                        st = nd_view_broadcast_to(&src_desc, ndim_pts, shape_pts, &bview);
                        if (st == OTI_OK){
                            dst_desc.data = oarrss_data(owned) + dst_blk * P;
                            nd_update_flags(&dst_desc);
dst_desc.flags |= ND_WRITEABLE;
st = nd_assign(NULL, &bview, &dst_desc);
                        }
                    }
                    free(map);
                }
                if (bpos != bpos_stk){ free(bpos); }
            }
        }
    }

    if (st == OTI_OK){
        oarrss_set_act_order(owned, dt);
        *out_ptr = oarrss_data(owned);
    } else {
        oarrss_free(owned);
    }
    oarrss_free(&tmp_d);
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssoti_rom_eval_oti_to(const ssotinum_t* num, const bases_t* bases, bases_t nb,
                          const oarrss_t* const* deltas, ord_t trc_out, oarrss_t* res,
                          dhelpl_t dhl){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, v;
    ord_t dact_stk[64];
    const coeff_t* dp_stk[64];
    uint64_t map_stk[512];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk, *u_bases = NULL, ku = 0;
    ord_t* d_act = dact_stk;
    const coeff_t** D_ptrs = dp_stk;
    oarrss_t* D_own = NULL;
    uint64_t* im_map = NULL;
    int32_t ndim_pts = 0, ax;
    int64_t shape_pts[OTI_ND_MAXDIM];
    oarrss_shape_t S_pts;
    oarrss_t local;
    uint64_t nblocks = 0, P = 0;
    size_t need = 0;
    ord_t top, out_act = 0;
    int st = OTI_OK;

    oarrss_init_empty(&local);

    if (num == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_out > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    for (v = 0; v < nb; v++){
        if (deltas[v] == NULL){
            return OTI_ERR_ARGUMENT;
        }
    }

    st = oarrss_rom_bcast_deltas(nb, deltas, &ndim_pts, shape_pts);
    if (st != OTI_OK){
        return st;
    }
    if (ndim_pts > OARRSS_MAX_SDIM){
        return OTI_ERR_SIZE;
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_act   = (ord_t*)malloc((size_t)nb * sizeof(ord_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        if (pos_eff == NULL || src_idx == NULL || d_act == NULL || D_ptrs == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = ssutil_rom_prune(num->p_bases, num->nbases, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    if (top > 0 && k_eff > 0){
        st = oarrss_rom_union_oti(k_eff, src_idx, deltas, trc_out, &u_bases, &ku);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    S_pts.sdim = ndim_pts;
    S_pts.layout = ND_LAYOUT_C;
    for (ax = 0; ax < ndim_pts; ax++){
        S_pts.ext[ax] = (uint64_t)shape_pts[ax];
    }

    st = oarrss_layout_size(ku, trc_out, &S_pts, 1, &nblocks, &P, &need);
    if (st == OTI_OK){
        st = oarrss_new_owned(&local, need, ku, u_bases, ku, trc_out, 0);
    }
    if (st != OTI_OK){
        goto cleanup;
    }
    oarrss_set_layout_s(&local, nblocks, &S_pts);

    if (P == 0 || top == 0 || k_eff == 0){
        if (P > 0){
            coeff_t* out = oarrss_data(&local);
            uint64_t t;
            for (t = 0; t < P; t++){
                out[t] = num->re;
            }
            if (nblocks > 1u){
                memset(out + P, 0, (size_t)(nblocks - 1u) * (size_t)P * sizeof(coeff_t));
            }
        }
        oarrss_set_act_order(&local, 0);
        st = oarrss_store(&local, res);
        goto cleanup;
    }

    D_own = (oarrss_t*)malloc((size_t)k_eff * sizeof(oarrss_t));
    if (D_own == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }
    for (v = 0; v < k_eff; v++){
        oarrss_init_empty(&D_own[v]);
    }

    for (v = 0; v < k_eff; v++){
        const oarrss_t* dv = deltas[src_idx[v]];
        ord_t dt = (oarrss_act_order(dv) < oarrss_trc_order(dv))
                 ? oarrss_act_order(dv) : oarrss_trc_order(dv);
        d_act[v] = (dt < trc_out) ? dt : trc_out;
        st = oarrss_rom_expand_delta_outer(dv, u_bases, ku, trc_out, ndim_pts, shape_pts, P,
                                           &D_ptrs[v], &D_own[v]);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    if (k_eff < num->nbases){
        ndir_t n_im = 0;
        if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        im_map = (n_im <= 512) ? map_stk : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
        if (im_map == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        st = oti_rom_build_im_map(pos_eff, k_eff, num->nbases, top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    st = oti_rom_eval_oti_outer_core(&num->re, num->p_im, im_map, 1u, k_eff, top,
                                     D_ptrs, d_act, P, ku, trc_out,
                                     oarrss_data(&local), &out_act, dhl);
    if (st == OTI_OK){
        oarrss_set_act_order(&local, out_act);
        st = oarrss_store(&local, res);
    }

cleanup:
    if (D_own != NULL){
        for (v = 0; v < k_eff; v++){
            oarrss_free(&D_own[v]);
        }
        free(D_own);
    }
    oarrss_free(&local);
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    free(u_bases);
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (d_act != dact_stk){ free(d_act); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Prepares compact (C_re, C_im) over k_eff surviving directions in target_layout.
// When k_eff == k_F and arr is already compact in target_layout, returns zero-copy pointers.
static int oarrss_rom_pack_F(const oarrss_t* arr, const bases_t* pos_eff, bases_t k_eff,
                               ord_t top, int32_t target_layout,
                               const coeff_t** p_Cre, const coeff_t** p_Cim,
                               oarrss_t* packed_out, coeff_t** owned_out){

    bases_t k_F = oarrss_nbases(arr);
    uint64_t M = oarrss_size(arr);
    ndir_t n_im_eff = 0;
    uint64_t map_stk[512];
    uint64_t* im_map = NULL;
    oarrss_shape_t St;
    const coeff_t* src_base;
    int64_t src_bs;
    int st = OTI_OK;

    oarrss_init_empty(packed_out);
    *owned_out = NULL;
    *p_Cre = NULL;
    *p_Cim = NULL;

    if (top > 0 && k_eff > 0){
        if (sshelp_ndir_total_checked(k_eff, top, &n_im_eff) != SSHELP_OK){
            return OTI_ERR_MEMORY;
        }
    }

    if (oarrss_elems_compact(arr, target_layout)){
        src_base = oarrss_data(arr);
        src_bs   = oarrss_bstride(arr);
        if (k_eff == k_F){
            *p_Cre = src_base;
            *p_Cim = (n_im_eff > 0) ? (src_base + src_bs) : NULL;
            return OTI_OK;
        }
    } else {
        St = oarrss_shape_of(arr);
        St.layout = target_layout;
        st = oarrss_pack(arr, &St, packed_out);
        if (st != OTI_OK){
            return st;
        }
        src_base = oarrss_data(packed_out);
        src_bs   = oarrss_bstride(packed_out);
        if (k_eff == k_F){
            *p_Cre = src_base;
            *p_Cim = (n_im_eff > 0) ? (src_base + src_bs) : NULL;
            return OTI_OK;
        }
    }

    // Pruned compact copy of only block 0 + surviving n_im_eff blocks.
    {
        size_t n_blk = 1u + (size_t)n_im_eff;
        coeff_t* buf;
        uint64_t d;

        if (M > 0 && (n_blk > SIZE_MAX / (size_t)M || (n_blk * (size_t)M) > SIZE_MAX / sizeof(coeff_t))){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        buf = (coeff_t*)malloc((M > 0 ? n_blk * (size_t)M : 1u) * sizeof(coeff_t));
        if (buf == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }

        if (M > 0){
            memcpy(buf, src_base, (size_t)M * sizeof(coeff_t));
            if (n_im_eff > 0){
                im_map = (n_im_eff <= 512) ? map_stk
                       : (uint64_t*)malloc((size_t)n_im_eff * sizeof(uint64_t));
                if (im_map == NULL){
                    free(buf);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                st = oti_rom_build_im_map(pos_eff, k_eff, k_F, top, im_map);
                if (st != OTI_OK){
                    free(buf);
                    goto cleanup;
                }
                for (d = 0; d < (uint64_t)n_im_eff; d++){
                    memcpy(buf + (1u + d) * M,
                           src_base + (1 + (int64_t)im_map[d]) * src_bs,
                           (size_t)M * sizeof(coeff_t));
                }
            }
        }

        *owned_out = buf;
        *p_Cre = buf;
        *p_Cim = (n_im_eff > 0) ? (buf + M) : NULL;
    }

cleanup:
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (st != OTI_OK){
        oarrss_free(packed_out);
    }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_rom_eval_real_1pt_to(const oarrss_t* arr, const bases_t* bases, bases_t nb,
                                const coeff_t* deltas, ndarr_t* res){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, w_eff = 0, v;
    coeff_t d_stk[64];
    const coeff_t* dp_stk[64];
    uint64_t map_stk[512];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    coeff_t* d_eff = d_stk;
    const coeff_t** D_ptrs = dp_stk;
    uint64_t* im_map = NULL;
    oarrss_t packed;
    const coeff_t *C_re = NULL, *C_im = NULL;
    int32_t ndim_F, layout, ax;
    int64_t shape_F[OTI_ND_MAXDIM];
    uint64_t M;
    ord_t top;
    int st = OTI_OK;

    oarrss_init_empty(&packed);

    if (arr == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    nd_init_empty(res);

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_eff   = (coeff_t*)malloc((size_t)nb * sizeof(coeff_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        if (pos_eff == NULL || src_idx == NULL || d_eff == NULL || D_ptrs == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = ssutil_rom_prune(oarrss_bases(arr), oarrss_nbases(arr), bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    // Prune exact-zero deltas.
    for (v = 0; v < k_eff; v++){
        coeff_t dv = deltas[src_idx[v]];
        if (dv != 0.0){
            pos_eff[w_eff] = pos_eff[v];
            d_eff[w_eff]   = dv;
            D_ptrs[w_eff]  = &d_eff[w_eff];
            w_eff++;
        }
    }
    k_eff = w_eff;

    ndim_F = oarrss_ndim(arr);
    for (ax = 0; ax < ndim_F; ax++){
        shape_F[ax] = arr->blocks.shape[ax + 1];
    }
    layout = (oarrss_elems_compact(arr, ND_LAYOUT_F) && !oarrss_elems_compact(arr, ND_LAYOUT_C))
           ? ND_LAYOUT_F : ND_LAYOUT_C;

    st = nd_empty(NULL, ndim_F, shape_F, layout, res);
    if (st != OTI_OK){
        goto cleanup;
    }

    M = (uint64_t)nd_size(res);
    if (M == 0){
        goto cleanup;
    }

    if (oarrss_elems_compact(arr, layout)){
        C_re = oarrss_data(arr);
        C_im = C_re + oarrss_bstride(arr);
    } else {
        oarrss_shape_t St = oarrss_shape_of(arr);
        St.layout = layout;
        st = oarrss_pack(arr, &St, &packed);
        if (st != OTI_OK){
            goto cleanup;
        }
        C_re = oarrss_data(&packed);
        C_im = C_re + oarrss_bstride(&packed);
    }

    top = (oarrss_act_order(arr) < oarrss_trc_order(arr))
        ? oarrss_act_order(arr) : oarrss_trc_order(arr);

    if (top > 0 && k_eff > 0 && k_eff < oarrss_nbases(arr)){
        ndir_t n_im = 0;
        if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        im_map = (n_im <= 512) ? map_stk : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
        if (im_map == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        st = oti_rom_build_im_map(pos_eff, k_eff, oarrss_nbases(arr), top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    // Zero-copy pruned P == 1 requires contiguous C_im (bstride == M).
    if (top > 0 && k_eff > 0 && (oarrss_elems_compact(arr, layout) || oarrss_data(&packed) != NULL)){
        int64_t bs = (oarrss_data(&packed) != NULL) ? oarrss_bstride(&packed) : oarrss_bstride(arr);
        if ((uint64_t)bs != M){
            // Rare strided block axis: pack C_re/C_im contiguously.
            coeff_t* owned = NULL;
            oarrss_free(&packed);
            st = oarrss_rom_pack_F(arr, pos_eff, k_eff, top, layout, &C_re, &C_im, &packed, &owned);
            if (st == OTI_OK){
                st = oti_rom_eval_real_outer_core(C_re, C_im, (owned == NULL && k_eff < oarrss_nbases(arr)) ? im_map : NULL,
                                                  M, k_eff, top, D_ptrs, 1u, nd_f64(res));
            }
            free(owned);
            goto cleanup;
        }
    }

    st = oti_rom_eval_real_outer_core(C_re, C_im, im_map, M, k_eff, top, D_ptrs, 1u, nd_f64(res));

cleanup:
    oarrss_free(&packed);
    if (st != OTI_OK){
        nd_release(res);
    }
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (d_eff != d_stk){ free(d_eff); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_rom_eval_real_to(const oarrss_t* arr, const bases_t* bases, bases_t nb,
                            const ndarr_t* const* deltas, int32_t mode, ndarr_t* res){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, v;
    const coeff_t* dp_stk[64];
    ndarr_t own_stk[64];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    const coeff_t** D_ptrs = dp_stk;
    ndarr_t* D_own = own_stk;
    int32_t ndim_pts = 0, ndim_F, ndim_out, ax;
    int64_t shape_pts[OTI_ND_MAXDIM], shape_F[OTI_ND_MAXDIM], shape_out[OTI_ND_MAXDIM];
    ord_t top;
    int st = OTI_OK;

    if (arr == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (mode != OTI_ROM_OUTER && mode != OTI_ROM_ELEMENTWISE){
        return OTI_ERR_ARGUMENT;
    }
    nd_init_empty(res);

    for (v = 0; v < nb; v++){
        if (deltas[v] == NULL){
            return OTI_ERR_ARGUMENT;
        }
        if (deltas[v]->dtype != OTI_F64){
            return OTI_ERR_DTYPE;
        }
    }

    if (nb > 0){
        st = nd_broadcast_shapes((int32_t)nb, deltas, &ndim_pts, shape_pts);
        if (st != OTI_OK){
            return st;
        }
    }

    ndim_F = oarrss_ndim(arr);
    for (ax = 0; ax < ndim_F; ax++){
        shape_F[ax] = arr->blocks.shape[ax + 1];
    }

    if (mode == OTI_ROM_OUTER && ndim_pts == 0){
        coeff_t d1_stk[64];
        coeff_t* d1 = (nb <= 64) ? d1_stk : (coeff_t*)malloc((size_t)nb * sizeof(coeff_t));
        if (nb > 0 && d1 == NULL){
            return OTI_ERR_MEMORY;
        }
        for (v = 0; v < nb; v++){
            d1[v] = nd_f64(deltas[v])[0];
        }
        st = oarrss_rom_eval_real_1pt_to(arr, bases, nb, d1, res);
        if (d1 != d1_stk){ free(d1); }
        return st;
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        D_own   = (ndarr_t*)malloc((size_t)nb * sizeof(ndarr_t));
        if (pos_eff == NULL || src_idx == NULL || D_ptrs == NULL || D_own == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }
    for (v = 0; v < nb; v++){
        nd_init_empty(&D_own[v]);
    }

    st = ssutil_rom_prune(oarrss_bases(arr), oarrss_nbases(arr), bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    top = (oarrss_act_order(arr) < oarrss_trc_order(arr))
        ? oarrss_act_order(arr) : oarrss_trc_order(arr);

    if (mode == OTI_ROM_OUTER){
        oarrss_t packed;
        coeff_t* c_owned = NULL;
        const coeff_t *C_re = NULL, *C_im = NULL;
        uint64_t P = 1, M = 1;

        oarrss_init_empty(&packed);

        if (ndim_pts + ndim_F > OTI_ND_MAXDIM){
            st = OTI_ERR_SIZE;
            goto cleanup;
        }
        ndim_out = ndim_pts + ndim_F;
        for (ax = 0; ax < ndim_pts; ax++){
            shape_out[ax] = shape_pts[ax];
            P *= (uint64_t)shape_pts[ax];
        }
        for (ax = 0; ax < ndim_F; ax++){
            shape_out[ndim_pts + ax] = shape_F[ax];
            M *= (uint64_t)shape_F[ax];
        }

        st = nd_empty(NULL, ndim_out, shape_out, ND_LAYOUT_C, res);
        if (st != OTI_OK){
            goto cleanup;
        }
        if (P == 0 || M == 0){
            goto cleanup;
        }

        st = oarrss_rom_pack_F(arr, pos_eff, k_eff, top, ND_LAYOUT_C, &C_re, &C_im, &packed, &c_owned);
        if (st != OTI_OK){
            oarrss_free(&packed);
            free(c_owned);
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            for (v = 0; v < k_eff; v++){
                const ndarr_t* src = deltas[src_idx[v]];
                if ((src->flags & ND_C_CONTIG) && ssutil_nd_same_shape(src, ndim_pts, shape_pts)){
                    D_ptrs[v] = nd_f64(src);
                } else {
                    ndarr_t bview;
                    nd_init_empty(&bview);
                    st = nd_view_broadcast_to(src, ndim_pts, shape_pts, &bview);
                    if (st == OTI_OK){
                        st = nd_copy(NULL, &bview, ND_LAYOUT_C, &D_own[v]);
                    }
                    if (st != OTI_OK){
                        oarrss_free(&packed);
                        free(c_owned);
                        goto cleanup;
                    }
                    D_ptrs[v] = nd_f64(&D_own[v]);
                }
            }
        }

        st = oti_rom_eval_real_outer_core(C_re, C_im, NULL, M, k_eff, top, D_ptrs, P, nd_f64(res));
        oarrss_free(&packed);
        free(c_owned);
    } else {
        // OTI_ROM_ELEMENTWISE.
        ndarr_t F_elem, F_bcast;
        const ndarr_t* bops[2];
        int64_t* D_strides = NULL;
        uint64_t map_stk[512];
        uint64_t* im_map = NULL;

        nd_init_empty(&F_elem);
        nd_init_empty(&F_bcast);
        F_elem.ndim  = ndim_F;
        F_elem.dtype = OTI_F64;
        F_elem.data  = oarrss_data(arr);
        for (ax = 0; ax < ndim_F; ax++){
            F_elem.shape[ax]   = arr->blocks.shape[ax + 1];
            F_elem.strides[ax] = arr->blocks.strides[ax + 1];
        }

        if (nb > 0){
            ndarr_t pts_desc;
            nd_init_empty(&pts_desc);
            pts_desc.ndim  = ndim_pts;
            pts_desc.dtype = OTI_F64;
            for (ax = 0; ax < ndim_pts; ax++){
                pts_desc.shape[ax] = shape_pts[ax];
            }
            bops[0] = &F_elem;
            bops[1] = &pts_desc;
            st = nd_broadcast_shapes(2, bops, &ndim_out, shape_out);
            if (st != OTI_OK){
                goto cleanup;
            }
        } else {
            ndim_out = ndim_F;
            for (ax = 0; ax < ndim_F; ax++){
                shape_out[ax] = shape_F[ax];
            }
        }

        st = nd_empty(NULL, ndim_out, shape_out, ND_LAYOUT_C, res);
        if (st != OTI_OK || nd_size(res) == 0){
            goto cleanup;
        }

        st = nd_view_broadcast_to(&F_elem, ndim_out, shape_out, &F_bcast);
        if (st != OTI_OK){
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            if (ndim_out > 0){
                D_strides = (int64_t*)malloc((size_t)k_eff * (size_t)ndim_out * sizeof(int64_t));
                if (D_strides == NULL){
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
            }
            for (v = 0; v < k_eff; v++){
                ndarr_t dv;
                nd_init_empty(&dv);
                st = nd_view_broadcast_to(deltas[src_idx[v]], ndim_out, shape_out, &dv);
                if (st != OTI_OK){
                    free(D_strides);
                    goto cleanup;
                }
                D_ptrs[v] = nd_f64(&dv);
                for (ax = 0; ax < ndim_out; ax++){
                    D_strides[(size_t)v * (size_t)ndim_out + (size_t)ax] = dv.strides[ax];
                }
            }
            if (k_eff < oarrss_nbases(arr)){
                ndir_t n_im = 0;
                if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                im_map = (n_im <= 512) ? map_stk
                       : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
                if (im_map == NULL){
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                st = oti_rom_build_im_map(pos_eff, k_eff, oarrss_nbases(arr), top, im_map);
                if (st != OTI_OK){
                    if (im_map != map_stk){ free(im_map); }
                    free(D_strides);
                    goto cleanup;
                }
            }
        }

        st = oti_rom_eval_real_elem_core(oarrss_data(arr), oarrss_bstride(arr), F_bcast.strides,
                                         im_map, k_eff, top, D_ptrs, D_strides,
                                         ndim_out, shape_out, nd_f64(res));
        if (im_map != NULL && im_map != map_stk){ free(im_map); }
        free(D_strides);
    }

cleanup:
    for (v = 0; v < nb; v++){
        nd_release(&D_own[v]);
    }
    if (st != OTI_OK){
        nd_release(res);
    }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    if (D_own != own_stk){ free(D_own); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_rom_eval_oti_to(const oarrss_t* arr, const bases_t* bases, bases_t nb,
                           const oarrss_t* const* deltas, ord_t trc_out, int32_t mode,
                           oarrss_t* res, dhelpl_t dhl){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, v;
    ord_t dact_stk[64];
    const coeff_t* dp_stk[64];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk, *u_bases = NULL, ku = 0;
    ord_t* d_act = dact_stk;
    const coeff_t** D_ptrs = dp_stk;
    oarrss_t* D_own = NULL;
    oarrss_t local;
    int32_t ndim_pts = 0, ndim_F, ndim_out, ax;
    int64_t shape_pts[OTI_ND_MAXDIM], shape_F[OTI_ND_MAXDIM], shape_out[OTI_ND_MAXDIM];
    oarrss_shape_t S_out;
    uint64_t nblocks = 0, sz_out = 0;
    size_t need = 0;
    ord_t top, out_act = 0;
    int st = OTI_OK;

    oarrss_init_empty(&local);

    if (arr == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_out > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (mode != OTI_ROM_OUTER && mode != OTI_ROM_ELEMENTWISE){
        return OTI_ERR_ARGUMENT;
    }
    if (!oarrss_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    for (v = 0; v < nb; v++){
        if (deltas[v] == NULL){
            return OTI_ERR_ARGUMENT;
        }
    }

    st = oarrss_rom_bcast_deltas(nb, deltas, &ndim_pts, shape_pts);
    if (st != OTI_OK){
        return st;
    }

    ndim_F = oarrss_ndim(arr);
    for (ax = 0; ax < ndim_F; ax++){
        shape_F[ax] = arr->blocks.shape[ax + 1];
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_act   = (ord_t*)malloc((size_t)nb * sizeof(ord_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        if (pos_eff == NULL || src_idx == NULL || d_act == NULL || D_ptrs == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = ssutil_rom_prune(oarrss_bases(arr), oarrss_nbases(arr), bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    top = (oarrss_act_order(arr) < oarrss_trc_order(arr))
        ? oarrss_act_order(arr) : oarrss_trc_order(arr);

    if (top > 0 && k_eff > 0){
        st = oarrss_rom_union_oti(k_eff, src_idx, deltas, trc_out, &u_bases, &ku);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    if (mode == OTI_ROM_OUTER){
        oarrss_t packed;
        coeff_t* c_owned = NULL;
        const coeff_t *C_re = NULL, *C_im = NULL;
        uint64_t P = 1, M = 1;
        int32_t out_layout;

        oarrss_init_empty(&packed);

        if (ndim_pts + ndim_F > OARRSS_MAX_SDIM){
            st = OTI_ERR_SIZE;
            goto cleanup;
        }
        ndim_out = ndim_pts + ndim_F;
        for (ax = 0; ax < ndim_pts; ax++){
            shape_out[ax] = shape_pts[ax];
            P *= (uint64_t)shape_pts[ax];
        }
        for (ax = 0; ax < ndim_F; ax++){
            shape_out[ndim_pts + ax] = shape_F[ax];
            M *= (uint64_t)shape_F[ax];
        }
        out_layout = (ndim_pts > 0) ? ND_LAYOUT_C
                   : ((oarrss_elems_compact(arr, ND_LAYOUT_F)
                       && !oarrss_elems_compact(arr, ND_LAYOUT_C)) ? ND_LAYOUT_F : ND_LAYOUT_C);

        S_out.sdim = ndim_out;
        S_out.layout = out_layout;
        for (ax = 0; ax < ndim_out; ax++){
            S_out.ext[ax] = (uint64_t)shape_out[ax];
        }

        st = oarrss_layout_size(ku, trc_out, &S_out, 1, &nblocks, &sz_out, &need);
        if (st == OTI_OK){
            st = oarrss_new_owned(&local, need, ku, u_bases, ku, trc_out, 0);
        }
        if (st != OTI_OK){
            goto cleanup;
        }
        oarrss_set_layout_s(&local, nblocks, &S_out);

        if (P == 0 || M == 0){
            oarrss_set_act_order(&local, 0);
            st = oarrss_store(&local, res);
            goto cleanup;
        }

        st = oarrss_rom_pack_F(arr, pos_eff, k_eff, top, out_layout, &C_re, &C_im, &packed, &c_owned);
        if (st != OTI_OK){
            oarrss_free(&packed);
            free(c_owned);
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            D_own = (oarrss_t*)malloc((size_t)k_eff * sizeof(oarrss_t));
            if (D_own == NULL){
                oarrss_free(&packed);
                free(c_owned);
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }
            for (v = 0; v < k_eff; v++){
                oarrss_init_empty(&D_own[v]);
            }
            for (v = 0; v < k_eff; v++){
                const oarrss_t* dv = deltas[src_idx[v]];
                ord_t dt = (oarrss_act_order(dv) < oarrss_trc_order(dv))
                         ? oarrss_act_order(dv) : oarrss_trc_order(dv);
                d_act[v] = (dt < trc_out) ? dt : trc_out;
                st = oarrss_rom_expand_delta_outer(dv, u_bases, ku, trc_out, ndim_pts, shape_pts, P,
                                                   &D_ptrs[v], &D_own[v]);
                if (st != OTI_OK){
                    oarrss_free(&packed);
                    free(c_owned);
                    goto cleanup;
                }
            }
        }

        st = oti_rom_eval_oti_outer_core(C_re, C_im, NULL, M, k_eff, top, D_ptrs, d_act,
                                         P, ku, trc_out, oarrss_data(&local), &out_act, dhl);
        oarrss_free(&packed);
        free(c_owned);
    } else {
        // OTI_ROM_ELEMENTWISE.
        ndarr_t F_elem, F_bcast;
        const ndarr_t* bops[2];
        int64_t* D_strides = NULL;
        int64_t* D_bstrides = NULL;
        uint64_t map_stk[512];
        uint64_t* im_map = NULL;

        nd_init_empty(&F_elem);
        nd_init_empty(&F_bcast);
        F_elem.ndim  = ndim_F;
        F_elem.dtype = OTI_F64;
        F_elem.data  = oarrss_data(arr);
        for (ax = 0; ax < ndim_F; ax++){
            F_elem.shape[ax]   = arr->blocks.shape[ax + 1];
            F_elem.strides[ax] = arr->blocks.strides[ax + 1];
        }

        if (nb > 0){
            ndarr_t pts_desc;
            nd_init_empty(&pts_desc);
            pts_desc.ndim  = ndim_pts;
            pts_desc.dtype = OTI_F64;
            for (ax = 0; ax < ndim_pts; ax++){
                pts_desc.shape[ax] = shape_pts[ax];
            }
            bops[0] = &F_elem;
            bops[1] = &pts_desc;
            st = nd_broadcast_shapes(2, bops, &ndim_out, shape_out);
            if (st != OTI_OK){
                goto cleanup;
            }
        } else {
            ndim_out = ndim_F;
            for (ax = 0; ax < ndim_F; ax++){
                shape_out[ax] = shape_F[ax];
            }
        }
        if (ndim_out > OARRSS_MAX_SDIM){
            st = OTI_ERR_SIZE;
            goto cleanup;
        }

        S_out.sdim = ndim_out;
        S_out.layout = ND_LAYOUT_C;
        for (ax = 0; ax < ndim_out; ax++){
            S_out.ext[ax] = (uint64_t)shape_out[ax];
        }

        st = oarrss_layout_size(ku, trc_out, &S_out, 1, &nblocks, &sz_out, &need);
        if (st == OTI_OK){
            st = oarrss_new_owned(&local, need, ku, u_bases, ku, trc_out, 0);
        }
        if (st != OTI_OK){
            goto cleanup;
        }
        oarrss_set_layout_s(&local, nblocks, &S_out);

        if (sz_out == 0){
            oarrss_set_act_order(&local, 0);
            st = oarrss_store(&local, res);
            goto cleanup;
        }

        st = nd_view_broadcast_to(&F_elem, ndim_out, shape_out, &F_bcast);
        if (st != OTI_OK){
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            D_own = (oarrss_t*)malloc((size_t)k_eff * sizeof(oarrss_t));
            D_bstrides = (int64_t*)malloc((size_t)k_eff * sizeof(int64_t));
            if (ndim_out > 0){
                D_strides = (int64_t*)malloc((size_t)k_eff * (size_t)ndim_out * sizeof(int64_t));
            }
            if (D_own == NULL || D_bstrides == NULL || (ndim_out > 0 && D_strides == NULL)){
                free(D_bstrides);
                free(D_strides);
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }
            for (v = 0; v < k_eff; v++){
                oarrss_init_empty(&D_own[v]);
            }

            for (v = 0; v < k_eff; v++){
                const oarrss_t* dv = deltas[src_idx[v]];
                bases_t kd = oarrss_nbases(dv);
                ord_t dt = (oarrss_act_order(dv) < oarrss_trc_order(dv))
                         ? oarrss_act_order(dv) : oarrss_trc_order(dv);
                int same_bases = (kd == ku) && (ku == 0 || memcmp(oarrss_bases(dv), u_bases,
                                                                  (size_t)ku * sizeof(bases_t)) == 0);
                ndarr_t d_elem, d_bcast;
                int32_t d_nd = oarrss_ndim(dv);
                int64_t d_sh[OTI_ND_MAXDIM];
                const coeff_t* d_ptr = NULL;
                int64_t d_bs = 0;

                if (dt > trc_out){ dt = trc_out; }
                d_act[v] = dt;

                for (ax = 0; ax < d_nd; ax++){
                    d_sh[ax] = dv->blocks.shape[ax + 1];
                }

                if (dt == 0 || (same_bases && oarrss_trc_order(dv) >= trc_out)){
                    d_ptr = oarrss_data(dv);
                    d_bs  = oarrss_bstride(dv);
                    nd_init_empty(&d_elem);
                    d_elem.ndim  = d_nd;
                    d_elem.dtype = OTI_F64;
                    d_elem.data  = (void*)d_ptr;
                    for (ax = 0; ax < d_nd; ax++){
                        d_elem.shape[ax]   = dv->blocks.shape[ax + 1];
                        d_elem.strides[ax] = dv->blocks.strides[ax + 1];
                    }
                } else {
                    uint64_t d_P = 1;
                    for (ax = 0; ax < d_nd; ax++){
                        d_P *= (uint64_t)d_sh[ax];
                    }
                    st = oarrss_rom_expand_delta_outer(dv, u_bases, ku, trc_out, d_nd, d_sh, d_P,
                                                       &d_ptr, &D_own[v]);
                    if (st != OTI_OK){
                        free(D_bstrides);
                        free(D_strides);
                        goto cleanup;
                    }
                    d_bs = (int64_t)d_P;
                    nd_init_empty(&d_elem);
                    d_elem.ndim  = d_nd;
                    d_elem.dtype = OTI_F64;
                    d_elem.data  = (void*)d_ptr;
                    if (d_nd > 0){
                        int64_t stride = 1;
                        for (ax = d_nd - 1; ax >= 0; ax--){
                            d_elem.shape[ax]   = d_sh[ax];
                            d_elem.strides[ax] = stride;
                            stride *= d_sh[ax];
                        }
                    }
                }

                nd_init_empty(&d_bcast);
                st = nd_view_broadcast_to(&d_elem, ndim_out, shape_out, &d_bcast);
                if (st != OTI_OK){
                    free(D_bstrides);
                    free(D_strides);
                    goto cleanup;
                }
                D_ptrs[v]     = nd_f64(&d_bcast);
                D_bstrides[v] = d_bs;
                for (ax = 0; ax < ndim_out; ax++){
                    D_strides[(size_t)v * (size_t)ndim_out + (size_t)ax] = d_bcast.strides[ax];
                }
            }

            if (k_eff < oarrss_nbases(arr)){
                ndir_t n_im = 0;
                if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
                    free(D_bstrides);
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                im_map = (n_im <= 512) ? map_stk
                       : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
                if (im_map == NULL){
                    free(D_bstrides);
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                st = oti_rom_build_im_map(pos_eff, k_eff, oarrss_nbases(arr), top, im_map);
                if (st != OTI_OK){
                    if (im_map != map_stk){ free(im_map); }
                    free(D_bstrides);
                    free(D_strides);
                    goto cleanup;
                }
            }
        }

        st = oti_rom_eval_oti_elem_core(oarrss_data(arr), oarrss_bstride(arr), F_bcast.strides,
                                        im_map, k_eff, top, D_ptrs, D_bstrides, D_strides, d_act,
                                        ndim_out, shape_out, ku, trc_out,
                                        oarrss_data(&local), &out_act, dhl);
        if (im_map != NULL && im_map != map_stk){ free(im_map); }
        free(D_bstrides);
        free(D_strides);
    }

    if (st == OTI_OK){
        oarrss_set_act_order(&local, out_act);
        st = oarrss_store(&local, res);
    }

cleanup:
    if (D_own != NULL){
        for (v = 0; v < k_eff; v++){
            oarrss_free(&D_own[v]);
        }
        free(D_own);
    }
    oarrss_free(&local);
    free(u_bases);
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (d_act != dact_stk){ free(d_act); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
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


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     SPARSE ROM HELPERS     ------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int arrso_rom_eval_real_1pt_to(const arrso_t* arr, const bases_t* bases, bases_t nb,
                               const coeff_t* deltas, coeff_t* out, dhelpl_t dhl){

    coeff_t lut_stk[256];
    coeff_t* lut = NULL;
    bases_t max_nz = 0;
    int lut_heap = 0, st;
    uint64_t e;

    if (arr == NULL || (arr->size > 0 && out == NULL) || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }

    st = ssutil_soti_build_lut(bases, nb, deltas, lut_stk, &lut, &max_nz, &lut_heap);
    if (st != OTI_OK){
        return st;
    }

    if (arr->size == 0){
        if (lut_heap){ free(lut); }
        return OTI_OK;
    }

    if (max_nz == 0){
        for (e = 0; e < arr->size; e++){
            out[e] = arr->p_data[e].re;
        }
        if (lut_heap){ free(lut); }
        return OTI_OK;
    }

    for (e = 0; e < arr->size; e++){
        st = ssutil_soti_eval_lut(&arr->p_data[e], lut, max_nz, &out[e], dhl);
        if (st != OTI_OK){
            break;
        }
    }

    if (lut_heap){
        free(lut);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_from_arrso_pruned(const arrso_t* arr, int32_t lk, const bases_t* keep_bases, bases_t nb,
                             oarrss_t* res, dhelpl_t dhl){

    oarrss_t out;
    sshelp_rank_tab_t tab;
    int32_t ndim;
    int64_t shp[2];
    bases_t sort_stk[64], eff_stk[64], u_stk[_MAXORDER_OTI], g_buf[_MAXORDER_OTI];
    int32_t lut_stk[256], remap_stk[64];
    uint8_t used_stk[64], seen_lo[256];
    bases_t *sorted = NULL, *eff_bases = NULL;
    int32_t *keep_lut = NULL, *remap = NULL;
    uint8_t *used = NULL, *seen_hi = NULL;
    int sort_heap = 0, lut_heap = 0, eff_heap = 0, remap_heap = 0, used_heap = 0;
    int tab_init = 0, st = OTI_OK;
    bases_t nk = 0, k_eff = 0, max_k = 0, bi;
    ord_t max_act = 0, max_trc = 0, ordi;
    uint64_t i, j, e, nr, nc, sz;
    coeff_t* dst = NULL;

    oarrss_init_empty(&out);
    tab.p_c = NULL; tab.k = 0; tab.n = 0;

    if (arr == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (lk == 0){
        ndim   = 2;
        shp[0] = (int64_t)arr->nrows;
        shp[1] = (int64_t)arr->ncols;
    } else if (lk == 1){
        ndim   = 1;
        shp[0] = (int64_t)arr->nrows;
    } else if (lk == 2){
        ndim   = 0;
        shp[0] = 0;
    } else {
        return OTI_ERR_ARGUMENT;
    }

    nr = arr->nrows;
    nc = arr->ncols;
    sz = arr->size;

    if (sz == 0){
        st = oarrss_zeros_nd_to(NULL, 0, ndim, (ndim > 0) ? shp : NULL, ND_LAYOUT_F, 0, &out);
        if (st == OTI_OK){
            oarrss_free(res);
            *res = out;
            oarrss_init_empty(&out);
        }
        return st;
    }

    if (keep_bases != NULL){
        // Pruned mode: retain only terms whose factors are all in keep_bases[0..nb-1].
        if (nb > 0){
            st = ssutil_prep_keep_bases(keep_bases, nb, sort_stk, &sorted, &nk,
                                        lut_stk, &keep_lut, &max_k, &sort_heap, &lut_heap);
            if (st != OTI_OK){
                goto cleanup;
            }
        }

        if (nk > 0){
            if (nk <= 64){
                used      = used_stk;
                remap     = remap_stk;
                eff_bases = eff_stk;
            } else {
                used      = (uint8_t*)malloc((size_t)nk);
                remap     = (int32_t*)malloc((size_t)nk * sizeof(int32_t));
                eff_bases = (bases_t*)malloc((size_t)nk * sizeof(bases_t));
                if (used == NULL || remap == NULL || eff_bases == NULL){
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                used_heap = remap_heap = eff_heap = 1;
            }
            memset(used, 0, (size_t)nk);

            // Pass 1: mark surviving bases and find max_act across all elements.
            for (e = 0; e < sz; e++){
                const sotinum_t* num = &arr->p_data[e];
                ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;

                for (ordi = 0; ordi < top; ordi++){
                    ord_t p = (ord_t)(ordi + 1);
                    ndir_t nnz = num->p_nnz[ordi], diri;

                    for (diri = 0; diri < nnz; diri++){
                        const bases_t* g = NULL;
                        bases_t pos_buf[_MAXORDER_OTI];
                        ord_t u;
                        int all_in = 1;

                        if (num->p_im[ordi][diri] == 0.0){
                            continue;
                        }

                        st = ssutil_soti_dir_get(num->p_idx[ordi][diri], p, g_buf, &g, dhl);
                        if (st != OTI_OK){
                            goto cleanup;
                        }

                        for (u = 0; u < p; u++){
                            if (!ssutil_keep_lookup(g[u], sorted, nk, keep_lut, max_k, &pos_buf[u])){
                                all_in = 0;
                                break;
                            }
                        }

                        if (all_in){
                            if (p > max_act){
                                max_act = p;
                            }
                            for (u = 0; u < p; u++){
                                used[pos_buf[u]] = 1;
                            }
                        }
                    }
                }
            }

            for (bi = 0; bi < nk; bi++){
                if (used[bi]){
                    remap[bi] = (int32_t)k_eff;
                    eff_bases[k_eff++] = sorted[bi];
                } else {
                    remap[bi] = -1;
                }
            }
        }

        max_trc = max_act;
        st = oarrss_zeros_nd_to(eff_bases, k_eff, ndim, (ndim > 0) ? shp : NULL, ND_LAYOUT_F,
                                max_trc, &out);
        if (st != OTI_OK){
            goto cleanup;
        }
        oarrss_set_act_order(&out, max_act);
        dst = oarrss_data(&out);

        if (k_eff == 0 || max_act == 0){
            for (i = 0; i < nr; i++){
                for (j = 0; j < nc; j++){
                    dst[i + j * nr] = arr->p_data[j + i * nc].re;
                }
            }
            goto done;
        }

        if (sshelp_rank_tab_init(&tab, k_eff, max_act) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        tab_init = 1;

        for (i = 0; i < nr; i++){
            for (j = 0; j < nc; j++){
                const sotinum_t* num = &arr->p_data[j + i * nc];
                uint64_t e_col = i + j * nr;
                ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;

                dst[e_col] = num->re;
                if (top > max_act){ top = max_act; }

                for (ordi = 0; ordi < top; ordi++){
                    ord_t p = (ord_t)(ordi + 1);
                    ndir_t nnz = num->p_nnz[ordi], diri;
                    ndir_t off = sshelp_order_offset(k_eff, p);

                    for (diri = 0; diri < nnz; diri++){
                        coeff_t val = num->p_im[ordi][diri];
                        const bases_t* g = NULL;
                        ord_t u;
                        int all_in = 1;

                        if (val == 0.0){
                            continue;
                        }

                        st = ssutil_soti_dir_get(num->p_idx[ordi][diri], p, g_buf, &g, dhl);
                        if (st != OTI_OK){
                            goto cleanup;
                        }

                        for (u = 0; u < p; u++){
                            bases_t pos;
                            if (!ssutil_keep_lookup(g[u], sorted, nk, keep_lut, max_k, &pos)
                                || remap[pos] < 0){
                                all_in = 0;
                                break;
                            }
                            u_stk[u] = (bases_t)remap[pos];
                        }

                        if (all_in){
                            dst[(1u + (uint64_t)off + (uint64_t)sshelp_rank(u_stk, p, &tab)) * sz + e_col] = val;
                        }
                    }
                }
            }
        }
    } else {
        // Unpruned mode: retain all terms and preserve max trc_order across all elements.
        uint32_t b;

        memset(seen_lo, 0, sizeof(seen_lo));
        for (e = 0; e < sz; e++){
            const sotinum_t* num = &arr->p_data[e];
            if (num->trc_order > max_trc){
                max_trc = num->trc_order;
            }
            st = ssutil_soti_collect_bases(num, seen_lo, &seen_hi, &max_act, dhl);
            if (st != OTI_OK){
                goto cleanup;
            }
        }

        for (b = 0; b < 256; b++){
            if (seen_lo[b]){
                k_eff++;
            }
        }
        if (seen_hi != NULL){
            for (b = 257; b < 65536; b++){
                if (seen_hi[b]){
                    k_eff++;
                }
            }
        }

        if (k_eff > 0){
            if (k_eff <= 64){
                eff_bases = eff_stk;
            } else {
                eff_bases = (bases_t*)malloc((size_t)k_eff * sizeof(bases_t));
                if (eff_bases == NULL){
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                eff_heap = 1;
            }
            k_eff = 0;
            for (b = 0; b < 256; b++){
                if (seen_lo[b]){
                    eff_bases[k_eff++] = (bases_t)(b + 1);
                }
            }
            if (seen_hi != NULL){
                for (b = 257; b < 65536; b++){
                    if (seen_hi[b]){
                        eff_bases[k_eff++] = (bases_t)b;
                    }
                }
            }
        }

        st = oarrss_zeros_nd_to(eff_bases, k_eff, ndim, (ndim > 0) ? shp : NULL, ND_LAYOUT_F,
                                max_trc, &out);
        if (st != OTI_OK){
            goto cleanup;
        }
        oarrss_set_act_order(&out, max_act);
        dst = oarrss_data(&out);

        if (k_eff == 0 || max_act == 0){
            for (i = 0; i < nr; i++){
                for (j = 0; j < nc; j++){
                    dst[i + j * nr] = arr->p_data[j + i * nc].re;
                }
            }
            goto done;
        }

        if (sshelp_rank_tab_init(&tab, k_eff, max_act) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        tab_init = 1;

        for (i = 0; i < nr; i++){
            for (j = 0; j < nc; j++){
                const sotinum_t* num = &arr->p_data[j + i * nc];
                uint64_t e_col = i + j * nr;
                ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;

                dst[e_col] = num->re;

                for (ordi = 0; ordi < top; ordi++){
                    ord_t p = (ord_t)(ordi + 1);
                    ndir_t nnz = num->p_nnz[ordi], diri;
                    ndir_t off = sshelp_order_offset(k_eff, p);

                    for (diri = 0; diri < nnz; diri++){
                        coeff_t val = num->p_im[ordi][diri];
                        const bases_t* g = NULL;
                        ord_t u;

                        if (val == 0.0){
                            continue;
                        }

                        st = ssutil_soti_dir_get(num->p_idx[ordi][diri], p, g_buf, &g, dhl);
                        if (st != OTI_OK){
                            goto cleanup;
                        }

                        for (u = 0; u < p; u++){
                            ssutil_base_search(g[u], eff_bases, k_eff, &u_stk[u]);
                        }

                        dst[(1u + (uint64_t)off + (uint64_t)sshelp_rank(u_stk, p, &tab)) * sz + e_col] = val;
                    }
                }
            }
        }
    }

done:
    oarrss_free(res);
    *res = out;
    oarrss_init_empty(&out);

cleanup:
    oarrss_free(&out);
    if (tab_init){ sshelp_rank_tab_free(&tab); }
    if (sort_heap){ free(sorted); }
    if (lut_heap){ free(keep_lut); }
    if (eff_heap){ free(eff_bases); }
    if (remap_heap){ free(remap); }
    if (used_heap){ free(used); }
    free(seen_hi);
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_to_arrso_to(const oarrss_t* arr, arrso_t* res, dhelpl_t dhl){

    uint64_t nr, nc, sz, i, j;
    int64_t bs;
    bases_t k;
    ord_t trc, act, ordi;
    ndir_t nimag = 0;
    imdir_t gidx_stk[512];
    imdir_t* gidx = NULL;
    int gidx_heap = 0, st = OTI_OK;
    arrso_t out;
    const coeff_t* data;

    if (arr == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_ndim(arr) > 2){
        return OTI_ERR_SIZE;
    }

    if (!oarrss_canon(arr)){
        arrso_t tmp = oarrss_to_arrso(arr, dhl);
        arrso_free(res);
        *res = tmp;
        return OTI_OK;
    }

    nr = oarrss_nrows(arr);
    nc = oarrss_ncols(arr);
    sz = oarrss_size(arr);
    bs = oarrss_bstride(arr);

    out = arrso_zeros_bases(nr, nc, 0, 0, dhl);
    if (sz == 0){
        arrso_free(res);
        *res = out;
        return OTI_OK;
    }

    k    = oarrss_nbases(arr);
    trc  = oarrss_trc_order(arr);
    act  = oarrss_act_order(arr);
    if (act > trc){ act = trc; }
    data = oarrss_data(arr);

    if (k > 0 && act > 0){
        if (sshelp_ndir_total_checked(k, act, &nimag) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        if (nimag <= 512){
            gidx = gidx_stk;
        } else {
            gidx = (imdir_t*)malloc((size_t)nimag * sizeof(imdir_t));
            if (gidx == NULL){
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }
            gidx_heap = 1;
        }
        for (ordi = 0; ordi < act; ordi++){
            ord_t p = (ord_t)(ordi + 1);
            ndir_t off = sshelp_order_offset(k, p);
            ndir_t np  = sshelp_ndir_order(k, p), li;
            for (li = 0; li < np; li++){
                if (sshelp_local_to_global(li, p, oarrss_bases(arr), k, &gidx[off + li]) != SSHELP_OK){
                    st = OTI_ERR_SIZE;
                    goto cleanup;
                }
            }
        }
    }

    for (i = 0; i < nr; i++){
        for (j = 0; j < nc; j++){
            uint64_t e_col = i + j * nr;
            uint64_t e_row = j + i * nc;
            ndir_t p_nnz[_MAXORDER_OTI];
            ord_t elem_act = 0;

            memset(p_nnz, 0, sizeof(p_nnz));
            if (k > 0 && act > 0){
                for (ordi = 0; ordi < act; ordi++){
                    ord_t p = (ord_t)(ordi + 1);
                    ndir_t off = sshelp_order_offset(k, p);
                    ndir_t np  = sshelp_ndir_order(k, p), li;
                    ndir_t cnt = 0;
                    for (li = 0; li < np; li++){
                        if (data[(1u + (int64_t)(off + li)) * bs + (int64_t)e_col] != 0.0){
                            cnt++;
                        }
                    }
                    p_nnz[ordi] = cnt;
                    if (cnt > 0){
                        elem_act = p;
                    }
                }
            }

            if (elem_act == 0 && trc == 0){
                out.p_data[e_row].re = data[e_col];
            } else {
                sotinum_t elem = soti_createEmpty_predef(p_nnz, trc, dhl);
                elem.re = data[e_col];
                elem.act_order = elem_act;
                for (ordi = 0; ordi < elem_act; ordi++){
                    ord_t p = (ord_t)(ordi + 1);
                    ndir_t off = sshelp_order_offset(k, p);
                    ndir_t np  = sshelp_ndir_order(k, p), li, pos = 0;
                    for (li = 0; li < np; li++){
                        coeff_t val = data[(1u + (int64_t)(off + li)) * bs + (int64_t)e_col];
                        if (val != 0.0){
                            elem.p_im[ordi][pos]  = val;
                            elem.p_idx[ordi][pos] = gidx[off + li];
                            pos++;
                        }
                    }
                    elem.p_nnz[ordi] = pos;
                }
                soti_free(&out.p_data[e_row]);
                out.p_data[e_row] = elem;
            }
        }
    }

    arrso_free(res);
    *res = out;
    out = arrso_init();

cleanup:
    arrso_free(&out);
    if (gidx_heap){ free(gidx); }
    return st;

}
// -------------------------------------------------------------------------------------------------------
