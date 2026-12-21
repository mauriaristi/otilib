// Dense scalars: order and derivative extraction, truncated subtraction, rom_eval, global layouts
// (include/oti/dense/scalar/utils.h).
//
// Unity-included from src/c/dense.c: static helpers here carry the dnsu_ prefix. Global layouts need no
// ranking: the order-p directions over bases 1..n are the global indices 0 .. N_p(n)-1.


// *******************************************************************************************************
// Installs a call-local result into res, releasing res's old buffer.
static void dnsu_install(otinum_t* tmp, otinum_t* res){

    free(res->p_im);
    *res = *tmp;
    *tmp = oti_init();

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     EXTRACTION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Shared body of oti_extract_im_to() and oti_extract_deriv_to().
static int dnsu_extract_common(imdir_t idx, ord_t order, const otinum_t* num, int deriv,
                               otinum_t* res){

    bases_t k = num->nact, gl[256], r[256], d[256];
    ord_t trc_r, act_r, s;
    ndir_t Ns, j, off_src, off_dst;
    otinum_t tmp = oti_init();
    sshelp_rank_tab_t tab;
    coeff_t fg, val;
    int status;

    if (order == 0){
        return oti_copy_to(num, res);
    }

    // Order above trc: a real zero with truncation order 0.
    if (order > num->trc_order){

        status = oti_create_empty_to(0, 0, res);

        return status;

    }

    trc_r = (ord_t)(num->trc_order - order);

    // A direction above act_order, or with a base above nact, gives zero (in the layout (nact, trc_r)).
    if (order > num->act_order || !dnutil_dir_inside(idx, order, k)){

        status = oti_create_empty_to(k, trc_r, &tmp);

        if (status == DN_OK){
            dnsu_install(&tmp, res);
        }

        oti_free(&tmp);

        return status;

    }

    act_r  = (ord_t)(num->act_order - order);
    status = oti_create_empty_to(k, trc_r, &tmp);

    if (status != DN_OK){
        return status;
    }

    if (sshelp_rank_tab_init(&tab, k, num->trc_order) != SSHELP_OK){

        oti_free(&tmp);
        return DN_ERR_MEMORY;

    }

    sshelp_unrank((ndir_t)idx, order, gl);
    fg = deriv ? dnutil_tuple_factor(gl, order) : 1.0;

    tmp.re = num->p_im[sshelp_order_offset(k, order) + idx] * fg;

    // Every quotient direction r of order s maps to the input direction r * g of order s + order.
    for (s = 1; s <= act_r; s++){

        Ns      = sshelp_ndir_order(k, s);
        off_src = sshelp_order_offset(k, (ord_t)(s + order));
        off_dst = sshelp_order_offset(k, s);

        memset(r, 0, (size_t)s * sizeof(bases_t));

        for (j = 0; j < Ns; j++){

            dnutil_merge_tuples(r, s, gl, order, d);
            val = num->p_im[off_src + sshelp_rank(d, (ord_t)(s + order), &tab)];

            if (deriv && val != 0.0){
                val *= dnutil_tuple_factor(d, (ord_t)(s + order)) / dnutil_tuple_factor(r, s);
            }

            tmp.p_im[off_dst + j] = val;
            sshelp_next_dir(r, s, k);

        }

    }

    sshelp_rank_tab_free(&tab);

    tmp.act_order = (k == 0) ? 0 : act_r;
    dnsu_install(&tmp, res);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
otinum_t oti_extract_im(imdir_t idx, ord_t order, const otinum_t* num){
    DN_ASSERT_NN(num);

    otinum_t res = oti_init();

    return dnsm_ret(dnsu_extract_common(idx, order, num, 0, &res), &res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_extract_im_to(imdir_t idx, ord_t order, const otinum_t* num, otinum_t* res){
    DN_ASSERT_NN(num); DN_ASSERT_NN(res);

    return dnsu_extract_common(idx, order, num, 0, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
otinum_t oti_extract_deriv(imdir_t idx, ord_t order, const otinum_t* num){
    DN_ASSERT_NN(num);

    otinum_t res = oti_init();

    return dnsm_ret(dnsu_extract_common(idx, order, num, 1, &res), &res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_extract_deriv_to(imdir_t idx, ord_t order, const otinum_t* num, otinum_t* res){
    DN_ASSERT_NN(num); DN_ASSERT_NN(res);

    return dnsu_extract_common(idx, order, num, 1, res);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TRUNCATED ALGEBRA     -------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oti_trunc_sub_to(ord_t order, const otinum_t* num1, const otinum_t* num2, otinum_t* res){
    DN_ASSERT_NN(num1); DN_ASSERT_NN(num2); DN_ASSERT_NN(res);

    bases_t k = (num1->nact > num2->nact) ? num1->nact : num2->nact;
    ord_t trc = (num1->trc_order > num2->trc_order) ? num1->trc_order : num2->trc_order;
    otinum_t tmp = oti_init();
    otinum_t* dst = (res == num1 || res == num2) ? &tmp : res;
    coeff_t* D;
    const coeff_t* S;
    ndir_t i, n;
    int status = oti_create_empty_to(k, trc, dst);

    if (status != DN_OK){
        return status;
    }

    if (order == 0){

        dst->re = num1->re - num2->re;

    } else if (order <= trc && k > 0){

        D = dst->p_im + sshelp_order_offset(k, order);

        if (order <= num1->act_order && num1->nact > 0){

            n = sshelp_ndir_order(num1->nact, order);
            S = num1->p_im + sshelp_order_offset(num1->nact, order);

            for (i = 0; i < n; i++){
                D[i] += S[i];
            }

        }

        if (order <= num2->act_order && num2->nact > 0){

            n = sshelp_ndir_order(num2->nact, order);
            S = num2->p_im + sshelp_order_offset(num2->nact, order);

            for (i = 0; i < n; i++){
                D[i] -= S[i];
            }

        }

        dst->act_order = order;

    }

    if (dst == &tmp){
        dnsu_install(&tmp, res);
    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ROM EVALUATION     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Validates base labels (1..65535, distinct) and keeps those <= nact, sorted by pos_eff ascending.
static int dnsu_rom_prune(bases_t nact, const bases_t* bases, bases_t nb,
                          bases_t* pos_eff, bases_t* src_idx, bases_t* p_k_eff){

    bases_t i, j, k_eff = 0;

    if (nb > 0 && bases == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (nb > 0 && (pos_eff == NULL || src_idx == NULL || p_k_eff == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    if (nb <= 32){
        for (i = 0; i < nb; i++){
            if (bases[i] == 0){
                return OTI_ERR_ARGUMENT;
            }
            for (j = (bases_t)(i + 1); j < nb; j++){
                if (bases[j] == bases[i]){
                    return OTI_ERR_ARGUMENT;
                }
            }
        }
    } else {
        uint8_t* seen = (uint8_t*)calloc(65536, 1);
        if (seen == NULL){
            return OTI_ERR_MEMORY;
        }
        for (i = 0; i < nb; i++){
            if (bases[i] == 0 || seen[bases[i]]){
                free(seen);
                return OTI_ERR_ARGUMENT;
            }
            seen[bases[i]] = 1;
        }
        free(seen);
    }

    for (i = 0; i < nb; i++){
        if (bases[i] <= nact){
            bases_t loc = (bases_t)(bases[i] - 1);
            bases_t ins = k_eff;
            while (ins > 0 && pos_eff[ins - 1] > loc){
                pos_eff[ins] = pos_eff[ins - 1];
                src_idx[ins] = src_idx[ins - 1];
                ins--;
            }
            pos_eff[ins] = loc;
            src_idx[ins] = i;
            k_eff++;
        }
    }

    if (p_k_eff != NULL){
        *p_k_eff = k_eff;
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnsu_nd_same_shape(const ndarr_t* a, int32_t ndim, const int64_t* shape){

    int32_t d;

    if (a->ndim != ndim){
        return 0;
    }

    for (d = 0; d < ndim; d++){
        if (a->shape[d] != shape[d]){
            return 0;
        }
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
coeff_t oti_rom_eval(const otinum_t* num, const coeff_t* deltas){
    DN_ASSERT_NN(num);

    ord_t top = (num->nact == 0) ? 0 : ((num->act_order < num->trc_order) ? num->act_order : num->trc_order);

    return oti_rom_eval_scalar_real_1pt_core(num->re, num->p_im, NULL, num->nact, top, deltas);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_rom_eval_points(const otinum_t* num, const coeff_t* deltas, uint64_t npts, coeff_t* out){
    DN_ASSERT_NN(num); DN_ASSERT_NN(out);

    ord_t top = (num->nact == 0) ? 0 : ((num->act_order < num->trc_order) ? num->act_order : num->trc_order);
    const coeff_t* d_stk[64];
    const coeff_t** D_ptrs = d_stk;
    bases_t k = num->nact, v;
    int st;

    if (npts == 0 || top == 0 || k == 0){
        uint64_t t;
        for (t = 0; t < npts; t++){
            out[t] = num->re;
        }
        return DN_OK;
    }

    if (k > 64){
        D_ptrs = (const coeff_t**)malloc((size_t)k * sizeof(const coeff_t*));
        if (D_ptrs == NULL){
            return DN_ERR_MEMORY;
        }
    }

    for (v = 0; v < k; v++){
        D_ptrs[v] = deltas + (uint64_t)v * npts;
    }

    st = oti_rom_eval_scalar_real_pts_core(num->re, num->p_im, NULL, k, top, D_ptrs, npts, out);

    if (D_ptrs != d_stk){
        free(D_ptrs);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_rom_eval_bases(const otinum_t* num, const bases_t* bases, bases_t nb,
                       const coeff_t* deltas, coeff_t* out){

    bases_t pos_stk[64], src_stk[64];
    coeff_t d_stk[64];
    uint64_t map_stk[512];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk, k_eff = 0, w_eff = 0, v;
    coeff_t* d_eff = d_stk;
    uint64_t* im_map = NULL;
    ord_t top;
    int st = OTI_OK;

    if (num == NULL || out == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_eff   = (coeff_t*)malloc((size_t)nb * sizeof(coeff_t));
        if (pos_eff == NULL || src_idx == NULL || d_eff == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = dnsu_rom_prune(num->nact, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    // Prune exact-zero deltas.
    for (v = 0; v < k_eff; v++){
        coeff_t dv = deltas[src_idx[v]];
        if (dv != 0.0){
            pos_eff[w_eff] = pos_eff[v];
            d_eff[w_eff]   = dv;
            w_eff++;
        }
    }
    k_eff = w_eff;

    top = (num->nact == 0) ? 0 : ((num->act_order < num->trc_order) ? num->act_order : num->trc_order);
    if (top == 0 || k_eff == 0){
        *out = num->re;
        goto cleanup;
    }

    if (k_eff < num->nact){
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
        st = oti_rom_build_im_map(pos_eff, k_eff, num->nact, top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    *out = oti_rom_eval_scalar_real_1pt_core(num->re, num->p_im, im_map, k_eff, top, d_eff);

cleanup:
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (d_eff != d_stk){ free(d_eff); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_rom_eval_points_v2(const otinum_t* num, const bases_t* bases, bases_t nb,
                           const coeff_t* deltas, uint64_t npts, coeff_t* out){

    bases_t pos_stk[64], src_stk[64];
    const coeff_t* dp_stk[64];
    uint64_t map_stk[512];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk, k_eff = 0, v;
    const coeff_t** D_ptrs = dp_stk;
    uint64_t* im_map = NULL;
    ord_t top;
    int st = OTI_OK;

    if (num == NULL || (npts > 0 && out == NULL) || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        if (pos_eff == NULL || src_idx == NULL || D_ptrs == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = dnsu_rom_prune(num->nact, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    if (npts == 0){
        goto cleanup;
    }

    top = (num->nact == 0) ? 0 : ((num->act_order < num->trc_order) ? num->act_order : num->trc_order);
    if (top == 0 || k_eff == 0){
        uint64_t t;
        for (t = 0; t < npts; t++){
            out[t] = num->re;
        }
        goto cleanup;
    }

    for (v = 0; v < k_eff; v++){
        D_ptrs[v] = deltas + (uint64_t)src_idx[v] * npts;
    }

    if (k_eff < num->nact){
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
        st = oti_rom_build_im_map(pos_eff, k_eff, num->nact, top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    st = oti_rom_eval_scalar_real_pts_core(num->re, num->p_im, im_map, k_eff, top, D_ptrs, npts,
                                           out);

cleanup:
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_rom_eval_real_to(const otinum_t* num, const bases_t* bases, bases_t nb,
                         const ndarr_t* const* deltas, ndarr_t* res){

    bases_t pos_stk[64], src_stk[64];
    const coeff_t* dp_stk[64];
    ndarr_t own_stk[64];
    uint64_t map_stk[512];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk, k_eff = 0, v;
    const coeff_t** D_ptrs = dp_stk;
    ndarr_t* D_own = own_stk;
    uint64_t* im_map = NULL;
    int32_t ndim_pts = 0;
    int64_t shape_pts[OTI_ND_MAXDIM];
    uint64_t P = 1;
    ord_t top;
    int st = OTI_OK;

    if (num == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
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

    st = dnsu_rom_prune(num->nact, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    st = nd_empty(NULL, ndim_pts, shape_pts, ND_LAYOUT_C, res);
    if (st != OTI_OK){
        goto cleanup;
    }

    P = (uint64_t)nd_size(res);
    if (P == 0){
        goto cleanup;
    }

    top = (num->nact == 0) ? 0 : ((num->act_order < num->trc_order) ? num->act_order : num->trc_order);
    if (top == 0 || k_eff == 0){
        coeff_t* out = nd_f64(res);
        uint64_t t;
        for (t = 0; t < P; t++){
            out[t] = num->re;
        }
        goto cleanup;
    }

    if (k_eff < num->nact){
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
        st = oti_rom_build_im_map(pos_eff, k_eff, num->nact, top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    if (ndim_pts == 0){
        coeff_t d1_stk[64];
        coeff_t* d1 = (k_eff <= 64) ? d1_stk : (coeff_t*)malloc((size_t)k_eff * sizeof(coeff_t));
        if (d1 == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        for (v = 0; v < k_eff; v++){
            d1[v] = nd_f64(deltas[src_idx[v]])[0];
        }
        nd_f64(res)[0] = oti_rom_eval_scalar_real_1pt_core(num->re, num->p_im, im_map, k_eff, top,
                                                           d1);
        if (d1 != d1_stk){
            free(d1);
        }
        goto cleanup;
    }

    for (v = 0; v < k_eff; v++){
        const ndarr_t* src = deltas[src_idx[v]];
        if ((src->flags & ND_C_CONTIG) && dnsu_nd_same_shape(src, ndim_pts, shape_pts)){
            D_ptrs[v] = nd_f64(src);
        } else {
            ndarr_t bview;
            nd_init_empty(&bview);
            st = nd_view_broadcast_to(src, ndim_pts, shape_pts, &bview);
            if (st == OTI_OK){
                st = nd_copy(NULL, &bview, ND_LAYOUT_C, &D_own[v]);
            }
            if (st != OTI_OK){
                goto cleanup;
            }
            D_ptrs[v] = nd_f64(&D_own[v]);
        }
    }

    st = oti_rom_eval_scalar_real_pts_core(num->re, num->p_im, im_map, k_eff, top, D_ptrs, P,
                                           nd_f64(res));

cleanup:
    for (v = 0; v < nb; v++){
        nd_release(&D_own[v]);
    }
    if (st != OTI_OK){
        nd_release(res);
    }
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    if (D_own != own_stk){ free(D_own); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_rom_eval_oti_scalar_to(const otinum_t* num, const bases_t* bases, bases_t nb,
                               const otinum_t* const* deltas, ord_t trc_out, otinum_t* res,
                               dhelpl_t dhl){

    bases_t pos_stk[64], src_stk[64], ku = 0, k_eff = 0, w_eff = 0, v;
    ord_t dact_stk[64];
    const coeff_t* dp_stk[64];
    uint64_t map_stk[512];
    coeff_t dbuf_stk[1024];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    ord_t* d_act = dact_stk;
    const coeff_t** D_ptrs = dp_stk;
    uint64_t* im_map = NULL;
    coeff_t* d_buf = NULL;
    ndir_t nimag_out = 0;
    uint64_t N_out;
    ord_t top, out_act = 0;
    otinum_t tmp = oti_init();
    int st = OTI_OK;

    if (num == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_out > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    for (v = 0; v < nb; v++){
        if (deltas[v] == NULL){
            return OTI_ERR_ARGUMENT;
        }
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

    st = dnsu_rom_prune(num->nact, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    // Prune exact scalar zeros.
    for (v = 0; v < k_eff; v++){
        const otinum_t* dv = deltas[src_idx[v]];
        ord_t dt = (dv->nact == 0) ? 0 : ((dv->act_order < dv->trc_order) ? dv->act_order : dv->trc_order);
        if (!(dt == 0 && dv->re == 0.0)){
            pos_eff[w_eff] = pos_eff[v];
            src_idx[w_eff] = src_idx[v];
            w_eff++;
        }
    }
    k_eff = w_eff;

    top = (num->nact == 0) ? 0 : ((num->act_order < num->trc_order) ? num->act_order : num->trc_order);
    if (top == 0 || k_eff == 0){
        st = oti_create_empty_to(0, trc_out, &tmp);
        if (st == OTI_OK){
            tmp.re = num->re;
            tmp.act_order = 0;
            st = oti_copy_to(&tmp, res);
        }
        goto cleanup;
    }

    // Dense union basis count is simply max nact among deltas with active order > 0.
    for (v = 0; v < k_eff; v++){
        const otinum_t* dv = deltas[src_idx[v]];
        ord_t dt = (dv->nact == 0) ? 0 : ((dv->act_order < dv->trc_order) ? dv->act_order : dv->trc_order);
        if (dt > trc_out){ dt = trc_out; }
        if (dt > 0 && dv->nact > ku){
            ku = dv->nact;
        }
    }

    if (sshelp_ndir_total_checked(ku, trc_out, &nimag_out) != SSHELP_OK){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }
    N_out = 1u + (uint64_t)nimag_out;

    if ((uint64_t)k_eff <= 1024u / N_out){
        d_buf = dbuf_stk;
    } else {
        size_t tot = (size_t)k_eff * (size_t)N_out;
        if ((uint64_t)k_eff > SIZE_MAX / (size_t)N_out || tot > SIZE_MAX / sizeof(coeff_t)){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        d_buf = (coeff_t*)malloc(tot * sizeof(coeff_t));
        if (d_buf == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }
    memset(d_buf, 0, (size_t)k_eff * (size_t)N_out * sizeof(coeff_t));

    // Leading-prefix copy of each surviving delta into (ku, trc_out).
    for (v = 0; v < k_eff; v++){
        const otinum_t* dv = deltas[src_idx[v]];
        bases_t kd = dv->nact;
        ord_t dt = (kd == 0) ? 0 : ((dv->act_order < dv->trc_order) ? dv->act_order : dv->trc_order);
        coeff_t* dst = d_buf + (uint64_t)v * N_out;
        if (dt > trc_out){ dt = trc_out; }
        d_act[v] = dt;
        D_ptrs[v] = dst;
        dst[0] = dv->re;
        if (dt > 0 && kd > 0){
            ord_t p;
            for (p = 1; p <= dt; p++){
                ndir_t np = sshelp_ndir_order(kd, p);
                memcpy(dst + 1u + sshelp_order_offset(ku, p),
                       dv->p_im + sshelp_order_offset(kd, p),
                       (size_t)np * sizeof(coeff_t));
            }
        }
    }

    if (k_eff < num->nact){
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
        st = oti_rom_build_im_map(pos_eff, k_eff, num->nact, top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    st = oti_create_empty_to(ku, trc_out, &tmp);
    if (st != OTI_OK){
        goto cleanup;
    }

    {
        coeff_t out_stk[128];
        coeff_t* out_buf = (N_out <= 128u) ? out_stk
                         : (coeff_t*)malloc((size_t)N_out * sizeof(coeff_t));
        if (out_buf == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        st = oti_rom_eval_oti_outer_core(&num->re, num->p_im, im_map, 1u, k_eff, top,
                                         D_ptrs, d_act, 1u, ku, trc_out, out_buf, &out_act, dhl);
        if (st == OTI_OK){
            tmp.re = out_buf[0];
            if (N_out > 1u){
                memcpy(tmp.p_im, out_buf + 1u, (size_t)(N_out - 1u) * sizeof(coeff_t));
            }
            tmp.act_order = out_act;
        }
        if (out_buf != out_stk){
            free(out_buf);
        }
    }

    if (st == OTI_OK){
        st = oti_copy_to(&tmp, res);
    }

cleanup:
    oti_free(&tmp);
    if (d_buf != NULL && d_buf != dbuf_stk){ free(d_buf); }
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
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
void oti_get_all_ims_to(const otinum_t* num, bases_t nbasis, ord_t order, int derivs,
                        coeff_t* out, uint64_t stride){
    DN_ASSERT_NN(num); DN_ASSERT_NN(out);

    bases_t k = (num->nact < nbasis) ? num->nact : nbasis, u[256];
    ord_t top = (num->nact == 0) ? 0 : num->act_order, p;
    ndir_t Np, j;
    const coeff_t* C;
    uint64_t base;

    out[0] = num->re;

    if (order < top){
        top = order;
    }

    // Directions past nbasis are the indices from N_p(nbasis) on: only the first N_p(k) are written.
    for (p = 1; p <= top && k > 0; p++){

        Np   = sshelp_ndir_order(k, p);
        C    = num->p_im + sshelp_order_offset(num->nact, p);
        base = 1 + (uint64_t)sshelp_order_offset(nbasis, p);

        if (!derivs){

            for (j = 0; j < Np; j++){
                out[(base + j) * stride] = C[j];
            }

            continue;

        }

        memset(u, 0, (size_t)p * sizeof(bases_t));

        for (j = 0; j < Np; j++){

            out[(base + j) * stride] = (C[j] == 0.0) ? 0.0 : C[j] * dnutil_tuple_factor(u, p);
            sshelp_next_dir(u, p, k);

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
bases_t oti_order_max_base(ord_t p, const otinum_t* num){
    DN_ASSERT_NN(num);

    bases_t k = num->nact;
    ndir_t Np, j;
    const coeff_t* C;

    if (p == 0 || p > num->act_order || k == 0){
        return 0;
    }

    Np = sshelp_ndir_order(k, p);
    C  = num->p_im + sshelp_order_offset(k, p);

    // Colex order: the last nonzero direction has the largest base.
    for (j = Np; j > 0; j--){

        if (C[j - 1] != 0.0){
            return dnsb_max_base(j - 1, p);
        }

    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oti_scatter_order_im(ord_t p, const otinum_t* num, ndir_t width, coeff_t* out,
                          uint64_t stride){
    DN_ASSERT_NN(num); DN_ASSERT_NN(out);

    ndir_t Np, j;
    const coeff_t* C;

    if (p == 0){

        out[0] = num->re;
        return;

    }

    if (p > num->act_order || num->nact == 0){
        return;
    }

    Np = sshelp_ndir_order(num->nact, p);
    C  = num->p_im + sshelp_order_offset(num->nact, p);

    if (Np > width){
        Np = width;
    }

    for (j = 0; j < Np; j++){

        if (C[j] != 0.0){
            out[(uint64_t)j * stride] = C[j];
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_add_order_im_global(ord_t p, const coeff_t* vals, ndir_t nvals, uint64_t stride,
                            otinum_t* num){
    DN_ASSERT_NN(vals); DN_ASSERT_NN(num);

    bases_t g[256], k;
    ndir_t d, dmax = 0, off;
    int any = 0, status;
    coeff_t* D;

    if (p == 0){

        if (nvals > 0){
            num->re += vals[0];
        }

        return DN_OK;

    }

    for (d = nvals; d > 0; d--){

        if (vals[(uint64_t)(d - 1) * stride] != 0.0){

            dmax = d - 1;
            any  = 1;
            break;

        }

    }

    if (!any){
        return DN_OK;
    }

    // The largest nonzero index has the largest base (colex order).
    if (sshelp_global_unrank((imdir_t)dmax, p, g) != SSHELP_OK){
        return DN_ERR_INDEX;
    }

    k = (g[p - 1] > num->nact) ? g[p - 1] : num->nact;

    // The sparse sum takes the larger truncation order.
    status = dnsa_grow(num, k, (p > num->trc_order) ? p : num->trc_order);

    if (status != DN_OK){
        return status;
    }

    off = sshelp_order_offset(k, p);
    D   = num->p_im + off;

    for (d = 0; d <= dmax; d++){
        D[d] += vals[(uint64_t)d * stride];
    }

    if (num->act_order < p){
        num->act_order = p;
    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------
