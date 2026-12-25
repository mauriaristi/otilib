// Semi-sparse scalars: order and derivative extraction, truncated products, rom_eval (PLAN-semisparse-
// sparse-leveling.md, Phase 2).
// Declarations in include/oti/semisparse/scalar/utils.h.


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     HELPERS     -----------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int ssutil_global_to_tuple(imdir_t idx, ord_t order, const bases_t* bases, bases_t k, bases_t* u){

    bases_t g[256];
    ord_t i;

    if (order == 0){
        return 1;
    }

    if (sshelp_global_unrank(idx, order, g) != SSHELP_OK){
        return 0;
    }

    // The map from global to local bases is increasing, so the local tuple stays sorted.
    for (i = 0; i < order; i++){

        if (!ssutil_base_search(g[i], bases, k, &u[i])){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssutil_expand_order_acc(const coeff_t* src, bases_t k, const bases_t* pos, bases_t ku, ord_t p,
                            uint64_t m, coeff_t alpha, coeff_t* dst){

    ndir_t Ns = sshelp_ndir_order(k, p), j;
    uint64_t e;
    bases_t u[256], v[256];
    ord_t i;
    sshelp_rank_tab_t tab;

    if (Ns == 0 || m == 0){
        return OTI_OK;
    }

    // Leading set: every direction keeps its local index (prefix property).
    if (sshelp_is_leading(pos, k)){

        uint64_t n = (uint64_t)Ns * m;

        for (e = 0; e < n; e++){
            dst[e] += alpha * src[e];
        }

        return OTI_OK;

    }

    if (sshelp_rank_tab_init(&tab, ku, p) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }

    for (i = 0; i < p; i++){
        u[i] = 0;
    }

    for (j = 0; j < Ns; j++){

        const coeff_t* S = src + (uint64_t)j * m;
        coeff_t* D;

        for (i = 0; i < p; i++){
            v[i] = pos[u[i]];
        }

        D = dst + (uint64_t)sshelp_rank(v, p, &tab) * m;

        for (e = 0; e < m; e++){
            D[e] += alpha * S[e];
        }

        sshelp_next_dir(u, p, k);

    }

    sshelp_rank_tab_free(&tab);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
bases_t ssutil_mark_global_bases(ord_t p, const uint8_t* nz, ndir_t nvals, uint8_t* mark){

    bases_t g[256], count = 0;
    ndir_t d;
    ord_t i;

    for (d = 0; d < nvals; d++){

        if (!nz[d]){
            continue;
        }

        if (sshelp_global_unrank((imdir_t)d, p, g) != SSHELP_OK){
            continue;
        }

        for (i = 0; i < p; i++){

            if (!mark[g[i]]){

                mark[g[i]] = 1;
                count++;

            }

        }

    }

    return count;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     EXTRACTION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Shared body of ssoti_extract_im_to() and ssoti_extract_deriv_to().
static int ssoti_extract_common(imdir_t idx, ord_t order, const ssotinum_t* num, int deriv,
                                ssotinum_t* res){

    bases_t k = num->nbases, gl[256], r[256], d[256];
    ord_t trc_r, act_r, s, i;
    ssotinum_t tmp = ssoti_init();
    sshelp_rank_tab_t tab;
    int st;

    if (order == 0){
        return ssoti_copy_to(num, res);
    }

    // As soti_extract_im_to(): a direction above act_order gives a real zero.
    if (order > num->act_order || order > num->trc_order){

        ssoti_set_r(0.0, res);
        return OTI_OK;

    }

    trc_r = (ord_t)(num->trc_order - order);
    act_r = (ord_t)(num->act_order - order);
    st    = ssoti_create_empty_to(num->p_bases, k, trc_r, &tmp);

    if (st != OTI_OK){
        return st;
    }

    if (ssutil_global_to_tuple(idx, order, num->p_bases, k, gl)){

        coeff_t fg = deriv ? ssutil_tuple_factor(gl, order) : 1.0;

        if (sshelp_rank_tab_init(&tab, k, num->trc_order) != SSHELP_OK){
            ssoti_free(&tmp);
            return OTI_ERR_MEMORY;
        }

        tmp.re = num->p_im[sshelp_order_offset(k, order) + sshelp_rank(gl, order, &tab)] * fg;

        for (s = 1; s <= act_r; s++){

            ndir_t Ns = sshelp_ndir_order(k, s), j;
            ndir_t off_src = sshelp_order_offset(k, (ord_t)(s + order));
            ndir_t off_dst = sshelp_order_offset(k, s);

            for (i = 0; i < s; i++){
                r[i] = 0;
            }

            for (j = 0; j < Ns; j++){

                coeff_t val;

                ssutil_merge_tuples(r, s, gl, order, d);
                val = num->p_im[off_src + sshelp_rank(d, (ord_t)(s + order), &tab)];

                if (deriv){
                    val *= ssutil_tuple_factor(d, (ord_t)(s + order)) / ssutil_tuple_factor(r, s);
                }

                tmp.p_im[off_dst + j] = val;
                sshelp_next_dir(r, s, k);

            }

        }

        sshelp_rank_tab_free(&tab);
        tmp.act_order = act_r;

    }

    st = ssoti_copy_to(&tmp, res);
    ssoti_free(&tmp);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
ssotinum_t ssoti_extract_im(imdir_t idx, ord_t order, const ssotinum_t* num){

    ssotinum_t res = ssoti_init();

    if (ssoti_extract_common(idx, order, num, 0, &res) != OTI_OK){
        ssoti_free(&res);
        return ssoti_nan();
    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssoti_extract_im_to(imdir_t idx, ord_t order, const ssotinum_t* num, ssotinum_t* res){

    return ssoti_extract_common(idx, order, num, 0, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
ssotinum_t ssoti_extract_deriv(imdir_t idx, ord_t order, const ssotinum_t* num){

    ssotinum_t res = ssoti_init();

    if (ssoti_extract_common(idx, order, num, 1, &res) != OTI_OK){
        ssoti_free(&res);
        return ssoti_nan();
    }

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssoti_extract_deriv_to(imdir_t idx, ord_t order, const ssotinum_t* num, ssotinum_t* res){

    return ssoti_extract_common(idx, order, num, 1, res);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TRUNCATED ALGEBRA     -------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int ssoti_trunc_sub_to(ord_t order, const ssotinum_t* num1, const ssotinum_t* num2,
                       ssotinum_t* res){

    bases_t *p_u, *pos1, *pos2, nu;
    size_t nbuf = (size_t)num1->nbases + num2->nbases + 1;
    ord_t trc = (num1->trc_order > num2->trc_order) ? num1->trc_order : num2->trc_order;
    ssotinum_t tmp = ssoti_init();
    int st;

    p_u = (bases_t*)malloc(3 * nbuf * sizeof(bases_t));

    if (p_u == NULL){
        return OTI_ERR_MEMORY;
    }

    pos1 = p_u + nbuf;
    pos2 = pos1 + nbuf;
    nu   = sshelp_union_bases(num1->p_bases, num1->nbases, num2->p_bases, num2->nbases, p_u, pos1,
                              pos2);
    st   = ssoti_create_empty_to(p_u, nu, trc, &tmp);

    if (st != OTI_OK){
        free(p_u);
        return st;
    }

    if (order == 0){

        tmp.re = num1->re - num2->re;

    } else if (order <= trc){

        coeff_t* dst = tmp.p_im + sshelp_order_offset(nu, order);

        if (order <= num1->act_order && order <= num1->trc_order){
            st = ssutil_expand_order_acc(num1->p_im + sshelp_order_offset(num1->nbases, order),
                                         num1->nbases, pos1, nu, order, 1, 1.0, dst);
        }

        if (st == OTI_OK && order <= num2->act_order && order <= num2->trc_order){
            st = ssutil_expand_order_acc(num2->p_im + sshelp_order_offset(num2->nbases, order),
                                         num2->nbases, pos2, nu, order, 1, -1.0, dst);
        }

        tmp.act_order = order;

    }

    if (st == OTI_OK){
        st = ssoti_copy_to(&tmp, res);
    }

    ssoti_free(&tmp);
    free(p_u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ROM EVALUATION     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int ssutil_rom_prune(const bases_t* F_bases, bases_t k_F, const bases_t* bases, bases_t nb,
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
        bases_t loc = 0;
        if (k_F > 0 && F_bases != NULL && ssutil_base_search(bases[i], F_bases, k_F, &loc)){
            // Insertion-sort by ascending local position in F_bases.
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
coeff_t ssoti_rom_eval(const ssotinum_t* num, const coeff_t* deltas){

    ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;

    return oti_rom_eval_scalar_real_1pt_core(num->re, num->p_im, NULL, num->nbases, top, deltas);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssoti_rom_eval_points(const ssotinum_t* num, const coeff_t* deltas, uint64_t npts,
                          coeff_t* out){

    ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    const coeff_t* d_stk[64];
    const coeff_t** D_ptrs = d_stk;
    bases_t k = num->nbases, v;
    int st;

    if (npts == 0 || top == 0 || k == 0){
        uint64_t t;
        for (t = 0; t < npts; t++){
            out[t] = num->re;
        }
        return 0;
    }

    if (k > 64){
        D_ptrs = (const coeff_t**)malloc((size_t)k * sizeof(const coeff_t*));
        if (D_ptrs == NULL){
            return OTI_OutOfMemory;
        }
    }

    for (v = 0; v < k; v++){
        D_ptrs[v] = deltas + (uint64_t)v * npts;
    }

    st = oti_rom_eval_scalar_real_pts_core(num->re, num->p_im, NULL, k, top, D_ptrs, npts, out);

    if (D_ptrs != d_stk){
        free(D_ptrs);
    }

    return (st == OTI_OK) ? 0 : OTI_OutOfMemory;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssoti_rom_eval_bases(const ssotinum_t* num, const bases_t* bases, bases_t nb,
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

    st = ssutil_rom_prune(num->p_bases, num->nbases, bases, nb, pos_eff, src_idx, &k_eff);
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

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    if (top == 0 || k_eff == 0){
        *out = num->re;
        goto cleanup;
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
int ssoti_rom_eval_points_v2(const ssotinum_t* num, const bases_t* bases, bases_t nb,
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

    st = ssutil_rom_prune(num->p_bases, num->nbases, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    if (npts == 0){
        goto cleanup;
    }

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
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
static int ssutil_nd_same_shape(const ndarr_t* a, int32_t ndim, const int64_t* shape){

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
int ssoti_rom_eval_real_to(const ssotinum_t* num, const bases_t* bases, bases_t nb,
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

    st = ssutil_rom_prune(num->p_bases, num->nbases, bases, nb, pos_eff, src_idx, &k_eff);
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

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    if (top == 0 || k_eff == 0){
        coeff_t* out = nd_f64(res);
        uint64_t t;
        for (t = 0; t < P; t++){
            out[t] = num->re;
        }
        goto cleanup;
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
int ssoti_rom_eval_oti_scalar_to(const ssotinum_t* num, const bases_t* bases, bases_t nb,
                                 const ssotinum_t* const* deltas, ord_t trc_out,
                                 ssotinum_t* res, dhelpl_t dhl){

    bases_t pos_stk[64], src_stk[64], ku = 0, k_eff = 0, w_eff = 0, v;
    ord_t dact_stk[64];
    const coeff_t* dp_stk[64];
    uint64_t map_stk[512];
    coeff_t dbuf_stk[1024];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    bases_t *u_bases = NULL, *u_tmp = NULL, *p_a = NULL, *p_b = NULL;
    ord_t* d_act = dact_stk;
    const coeff_t** D_ptrs = dp_stk;
    uint64_t* im_map = NULL;
    coeff_t* d_buf = NULL;
    ndir_t nimag_out = 0;
    uint64_t N_out;
    ord_t top, out_act = 0;
    ssotinum_t tmp = ssoti_init();
    size_t u_cap = 0;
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

    st = ssutil_rom_prune(num->p_bases, num->nbases, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    // Prune exact scalar zeros.
    for (v = 0; v < k_eff; v++){
        const ssotinum_t* dv = deltas[src_idx[v]];
        if (!(dv->act_order == 0 && dv->re == 0.0)){
            pos_eff[w_eff] = pos_eff[v];
            src_idx[w_eff] = src_idx[v];
            w_eff++;
        }
    }
    k_eff = w_eff;

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    if (top == 0 || k_eff == 0){
        st = ssoti_create_empty_to(NULL, 0, trc_out, &tmp);
        if (st == OTI_OK){
            tmp.re = num->re;
            tmp.act_order = 0;
            st = ssoti_copy_to(&tmp, res);
        }
        goto cleanup;
    }

    // Union of active bases across surviving deltas.
    for (v = 0; v < k_eff; v++){
        const ssotinum_t* dv = deltas[src_idx[v]];
        ord_t dt = (dv->act_order < dv->trc_order) ? dv->act_order : dv->trc_order;
        if (dt > trc_out){ dt = trc_out; }
        if (dt > 0){
            u_cap += (size_t)dv->nbases;
        }
    }

    if (u_cap > 0){
        u_bases = (bases_t*)malloc(u_cap * sizeof(bases_t));
        u_tmp   = (bases_t*)malloc(u_cap * sizeof(bases_t));
        p_a     = (bases_t*)malloc(u_cap * sizeof(bases_t));
        p_b     = (bases_t*)malloc(u_cap * sizeof(bases_t));
        if (u_bases == NULL || u_tmp == NULL || p_a == NULL || p_b == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        for (v = 0; v < k_eff; v++){
            const ssotinum_t* dv = deltas[src_idx[v]];
            ord_t dt = (dv->act_order < dv->trc_order) ? dv->act_order : dv->trc_order;
            if (dt > trc_out){ dt = trc_out; }
            if (dt > 0 && dv->nbases > 0){
                ku = sshelp_union_bases(u_bases, ku, dv->p_bases, dv->nbases, u_tmp, p_a, p_b);
                memcpy(u_bases, u_tmp, (size_t)ku * sizeof(bases_t));
            }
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

    // Expand each surviving delta into (u_bases, ku, trc_out).
    for (v = 0; v < k_eff; v++){
        const ssotinum_t* dv = deltas[src_idx[v]];
        ord_t dt = (dv->act_order < dv->trc_order) ? dv->act_order : dv->trc_order;
        coeff_t* dst = d_buf + (uint64_t)v * N_out;
        if (dt > trc_out){ dt = trc_out; }
        d_act[v] = dt;
        D_ptrs[v] = dst;
        dst[0] = dv->re;

        if (dt > 0 && dv->nbases > 0){
            ord_t p;
            bases_t bpos_stk[64];
            bases_t* bpos = (dv->nbases <= 64) ? bpos_stk
                          : (bases_t*)malloc((size_t)dv->nbases * sizeof(bases_t));
            if (bpos == NULL){
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }
            for (bases_t u = 0; u < dv->nbases; u++){
                ssutil_base_search(dv->p_bases[u], u_bases, ku, &bpos[u]);
            }
            for (p = 1; p <= dt; p++){
                st = ssutil_expand_order_acc(
                    dv->p_im + sshelp_order_offset(dv->nbases, p),
                    dv->nbases, bpos, ku, p, 1u, 1.0,
                    dst + 1u + sshelp_order_offset(ku, p));
                if (st != OTI_OK){
                    if (bpos != bpos_stk){ free(bpos); }
                    goto cleanup;
                }
            }
            if (bpos != bpos_stk){ free(bpos); }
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

    st = ssoti_create_empty_to(u_bases, ku, trc_out, &tmp);
    if (st != OTI_OK){
        goto cleanup;
    }

    {
        coeff_t* out_stk_ptr;
        coeff_t out_stk[128];
        coeff_t* out_buf = (N_out <= 128u) ? out_stk
                         : (coeff_t*)malloc((size_t)N_out * sizeof(coeff_t));
        if (out_buf == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        out_stk_ptr = out_buf;
        st = oti_rom_eval_oti_outer_core(&num->re, num->p_im, im_map, 1u, k_eff, top,
                                         D_ptrs, d_act, 1u, ku, trc_out, out_buf, &out_act, dhl);
        if (st == OTI_OK){
            tmp.re = out_buf[0];
            if (N_out > 1u){
                memcpy(tmp.p_im, out_buf + 1u, (size_t)(N_out - 1u) * sizeof(coeff_t));
            }
            tmp.act_order = out_act;
        }
        if (out_stk_ptr != out_stk){
            free(out_stk_ptr);
        }
    }

    if (st == OTI_OK){
        st = ssoti_copy_to(&tmp, res);
    }

cleanup:
    ssoti_free(&tmp);
    if (d_buf != NULL && d_buf != dbuf_stk){ free(d_buf); }
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    free(u_bases);
    free(u_tmp);
    free(p_a);
    free(p_b);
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
void ssoti_get_all_ims_to(const ssotinum_t* num, bases_t nbasis, ord_t order, int derivs,
                          coeff_t* out, uint64_t stride){

    bases_t k = num->nbases, u[256], g[256];
    ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order, p, i;

    out[0] = num->re;

    if (order < top){
        top = order;
    }

    for (p = 1; p <= top; p++){

        ndir_t Np = sshelp_ndir_order(k, p), j;
        const coeff_t* C = num->p_im + sshelp_order_offset(k, p);
        uint64_t base = 1 + (uint64_t)sshelp_order_offset(nbasis, p);

        for (i = 0; i < p; i++){
            u[i] = 0;
        }

        for (j = 0; j < Np; j++){

            for (i = 0; i < p; i++){
                g[i] = num->p_bases[u[i]];
            }

            // The largest base is the last one; directions past nbasis are not in the layout.
            if (g[p - 1] <= nbasis){

                coeff_t val = C[j];

                if (derivs){
                    val *= ssutil_tuple_factor(u, p);
                }

                out[(base + sshelp_global_rank(g, p)) * stride] = val;

            }

            sshelp_next_dir(u, p, k);

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
bases_t ssoti_order_max_base(ord_t p, const ssotinum_t* num){

    bases_t k = num->nbases, u[256];
    ndir_t Np, j;
    const coeff_t* C;

    if (p == 0 || p > num->act_order || p > num->trc_order || k == 0){
        return 0;
    }

    Np = sshelp_ndir_order(k, p);
    C  = num->p_im + sshelp_order_offset(k, p);

    // Colex order: the last nonzero direction has the largest last (= largest) base.
    for (j = Np; j > 0; j--){

        if (C[j - 1] != 0.0){

            sshelp_unrank(j - 1, p, u);
            return num->p_bases[u[p - 1]];

        }

    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void ssoti_scatter_order_im(ord_t p, const ssotinum_t* num, ndir_t width, coeff_t* out,
                            uint64_t stride){

    bases_t k = num->nbases, u[256], g[256];
    ndir_t Np, j;
    const coeff_t* C;
    ord_t i;

    if (p == 0){

        out[0] = num->re;
        return;

    }

    if (p > num->act_order || p > num->trc_order || k == 0){
        return;
    }

    Np = sshelp_ndir_order(k, p);
    C  = num->p_im + sshelp_order_offset(k, p);

    for (i = 0; i < p; i++){
        u[i] = 0;
    }

    for (j = 0; j < Np; j++){

        if (C[j] != 0.0){

            imdir_t gidx;

            for (i = 0; i < p; i++){
                g[i] = num->p_bases[u[i]];
            }

            gidx = sshelp_global_rank(g, p);

            if (gidx < width){
                out[(uint64_t)gidx * stride] = C[j];
            }

        }

        sshelp_next_dir(u, p, k);

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssoti_add_order_im_global(ord_t p, const coeff_t* vals, ndir_t nvals, uint64_t stride,
                              ssotinum_t* num){

    uint8_t *mark, *nz;
    bases_t *newb, nnew = 0;
    ndir_t d;
    int any = 0, st = OTI_OK;
    uint32_t b;

    if (p == 0){

        if (nvals > 0){
            num->re += vals[0];
        }

        return OTI_OK;

    }

    nz   = (uint8_t*)calloc((size_t)nvals + 1, 1);
    mark = (uint8_t*)calloc(65536, 1);

    if (nz == NULL || mark == NULL){
        free(nz);
        free(mark);
        return OTI_ERR_MEMORY;
    }

    for (d = 0; d < nvals; d++){

        if (vals[(uint64_t)d * stride] != 0.0){

            nz[d] = 1;
            any   = 1;

        }

    }

    if (!any){

        free(nz);
        free(mark);
        return OTI_OK;

    }

    nnew = ssutil_mark_global_bases(p, nz, nvals, mark);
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

    // The sparse sum takes the larger truncation order.
    if (num->trc_order < p){
        st = ssoti_reserve(num, num->nbases, p);
    }

    if (st == OTI_OK){
        st = ssoti_add_bases(newb, nnew, num);
    }

    if (st == OTI_OK){

        for (d = 0; d < nvals; d++){

            ndir_t l;

            if (nz[d] && sshelp_global_to_local((imdir_t)d, p, num->p_bases, num->nbases, &l) == 1){
                num->p_im[sshelp_order_offset(num->nbases, p) + l] += vals[(uint64_t)d * stride];
            }

        }

        if (num->act_order < p){
            num->act_order = p;
        }

    }

    free(newb);
    free(nz);
    free(mark);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     SPARSE ROM HELPERS     --------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Lookup global direction factors for sparse (idx, p) without exceeding precomputed dhl bounds.
static inline int ssutil_soti_dir_get(imdir_t idx, ord_t p, bases_t* g_buf, const bases_t** out_g,
                                      dhelpl_t dhl){

    ord_t ordi;

    if (p == 0 || p > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    ordi = (ord_t)(p - 1);
    if (ordi < dhl.ndh && dhl.p_dh[ordi].p_fulldir != NULL && idx < dhl.p_dh[ordi].Ndir){
        *out_g = &dhl.p_dh[ordi].p_fulldir[(size_t)idx * (size_t)p];
        return OTI_OK;
    }

    if (sshelp_global_unrank(idx, p, g_buf) != SSHELP_OK){
        return OTI_ERR_INDEX;
    }

    *out_g = g_buf;
    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Validates unique nonzero bases and builds a dense delta LUT up to max_nz_b.
static int ssutil_soti_build_lut(const bases_t* bases, bases_t nb, const coeff_t* deltas,
                                 coeff_t* lut_stk, coeff_t** out_lut, bases_t* out_max_nz,
                                 int* out_heap){

    bases_t i, j, max_all = 0, max_nz = 0;
    coeff_t* lut = NULL;

    *out_lut    = NULL;
    *out_max_nz = 0;
    *out_heap   = 0;

    if (nb > 0 && (bases == NULL || deltas == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    for (i = 0; i < nb; i++){
        bases_t b = bases[i];
        if (b == 0){
            return OTI_ERR_ARGUMENT;
        }
        if (b > max_all){
            max_all = b;
        }
        if (deltas[i] != 0.0 && b > max_nz){
            max_nz = b;
        }
    }

    if (nb <= 16){
        for (i = 0; i < nb; i++){
            for (j = (bases_t)(i + 1); j < nb; j++){
                if (bases[j] == bases[i]){
                    return OTI_ERR_ARGUMENT;
                }
            }
        }
    } else if (max_all <= 256){
        uint8_t seen[256];
        memset(seen, 0, sizeof(seen));
        for (i = 0; i < nb; i++){
            bases_t b = bases[i];
            if (seen[b - 1]){
                return OTI_ERR_ARGUMENT;
            }
            seen[b - 1] = 1;
        }
    } else if (nb <= 32){
        for (i = 0; i < nb; i++){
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
            if (seen[bases[i]]){
                free(seen);
                return OTI_ERR_ARGUMENT;
            }
            seen[bases[i]] = 1;
        }
        free(seen);
    }

    if (max_nz == 0){
        return OTI_OK;
    }

    if (max_nz <= 256){
        memset(lut_stk, 0, (size_t)max_nz * sizeof(coeff_t));
        lut = lut_stk;
    } else {
        lut = (coeff_t*)calloc((size_t)max_nz, sizeof(coeff_t));
        if (lut == NULL){
            return OTI_ERR_MEMORY;
        }
        *out_heap = 1;
    }

    for (i = 0; i < nb; i++){
        if (deltas[i] != 0.0){
            lut[bases[i] - 1] = deltas[i];
        }
    }

    *out_lut    = lut;
    *out_max_nz = max_nz;
    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Evaluates one sparse scalar against a prebuilt delta LUT[0..max_nz_b-1].
static int ssutil_soti_eval_lut(const sotinum_t* num, const coeff_t* lut, bases_t max_nz_b,
                                coeff_t* out, dhelpl_t dhl){

    coeff_t val = num->re;
    ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    ord_t ordi;
    bases_t g_buf[_MAXORDER_OTI];

    if (max_nz_b == 0 || top == 0){
        *out = val;
        return OTI_OK;
    }

    for (ordi = 0; ordi < top; ordi++){
        ord_t p = (ord_t)(ordi + 1);
        ndir_t nnz = num->p_nnz[ordi], diri;
        const dhelp_t* dh = (ordi < dhl.ndh) ? &dhl.p_dh[ordi] : NULL;
        const bases_t* fulldir = (dh != NULL) ? dh->p_fulldir : NULL;
        ndir_t ndir_tab = (fulldir != NULL) ? dh->Ndir : 0;
        const coeff_t* p_im_o = num->p_im[ordi];
        const imdir_t* p_idx_o = num->p_idx[ordi];

        for (diri = 0; diri < nnz; diri++){
            coeff_t c = p_im_o[diri];
            const bases_t* g = NULL;
            coeff_t prod = 1.0;
            ord_t j;
            imdir_t idx;

            if (c == 0.0){
                continue;
            }

            idx = p_idx_o[diri];
            if (idx < ndir_tab){
                g = &fulldir[(size_t)idx * (size_t)p];
            } else {
                if (p > _MAXORDER_OTI || sshelp_global_unrank(idx, p, g_buf) != SSHELP_OK){
                    return OTI_ERR_INDEX;
                }
                g = g_buf;
            }

            for (j = 0; j < p; j++){
                bases_t b = g[j];
                if (b == 0 || b > max_nz_b){
                    prod = 0.0;
                    break;
                }
                {
                    coeff_t dv = lut[b - 1];
                    if (dv == 0.0){
                        prod = 0.0;
                        break;
                    }
                    prod *= dv;
                }
            }

            if (prod != 0.0){
                val += c * prod;
            }
        }
    }

    *out = val;
    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int soti_rom_eval_bases(const sotinum_t* num, const bases_t* bases, bases_t nb,
                        const coeff_t* deltas, coeff_t* out, dhelpl_t dhl){

    coeff_t lut_stk[256];
    coeff_t* lut = NULL;
    bases_t max_nz = 0;
    int lut_heap = 0, st;

    if (num == NULL || out == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }

    st = ssutil_soti_build_lut(bases, nb, deltas, lut_stk, &lut, &max_nz, &lut_heap);
    if (st != OTI_OK){
        return st;
    }

    if (max_nz == 0 || num->act_order == 0){
        *out = num->re;
        if (lut_heap){ free(lut); }
        return OTI_OK;
    }

    st = ssutil_soti_eval_lut(num, lut, max_nz, out, dhl);

    if (lut_heap){
        free(lut);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Prepares sorted unique keep_bases and an O(1) LUT when max_keep <= 256.
static int ssutil_prep_keep_bases(const bases_t* keep_bases, bases_t nb,
                                  bases_t* sort_stk, bases_t** out_sorted, bases_t* out_nk,
                                  int32_t* lut_stk, int32_t** out_lut, bases_t* out_max_keep,
                                  int* out_sort_heap, int* out_lut_heap){

    bases_t i, nk = 0, max_k = 0;
    bases_t* sorted = NULL;
    int32_t* lut = NULL;

    *out_sorted    = NULL;
    *out_nk        = 0;
    *out_lut       = NULL;
    *out_max_keep  = 0;
    *out_sort_heap = 0;
    *out_lut_heap  = 0;

    if (nb == 0){
        return OTI_OK;
    }

    if (nb <= 64){
        sorted = sort_stk;
    } else {
        sorted = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        if (sorted == NULL){
            return OTI_ERR_MEMORY;
        }
        *out_sort_heap = 1;
    }

    for (i = 0; i < nb; i++){
        if (keep_bases[i] == 0){
            if (*out_sort_heap){ free(sorted); }
            return OTI_ERR_ARGUMENT;
        }
        sorted[i] = keep_bases[i];
    }

    if (nb > 1){
        qsort(sorted, (size_t)nb, sizeof(bases_t), ssoti_base_cmp_bases);
    }

    for (i = 0; i < nb; i++){
        if (nk == 0 || sorted[nk - 1] != sorted[i]){
            sorted[nk++] = sorted[i];
        }
    }

    max_k = sorted[nk - 1];
    if (max_k <= 256){
        for (i = 0; i < max_k; i++){
            lut_stk[i] = -1;
        }
        for (i = 0; i < nk; i++){
            lut_stk[sorted[i] - 1] = (int32_t)i;
        }
        lut = lut_stk;
    } else if (max_k <= 4096){
        lut = (int32_t*)malloc((size_t)max_k * sizeof(int32_t));
        if (lut == NULL){
            if (*out_sort_heap){ free(sorted); }
            return OTI_ERR_MEMORY;
        }
        for (i = 0; i < max_k; i++){
            lut[i] = -1;
        }
        for (i = 0; i < nk; i++){
            lut[sorted[i] - 1] = (int32_t)i;
        }
        *out_lut_heap = 1;
    }

    *out_sorted   = sorted;
    *out_nk       = nk;
    *out_lut      = lut;
    *out_max_keep = max_k;
    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline int ssutil_keep_lookup(bases_t b, const bases_t* sorted, bases_t nk,
                                     const int32_t* lut, bases_t max_k, bases_t* out_pos){

    if (lut != NULL){
        int32_t idx;
        if (b == 0 || b > max_k){
            return 0;
        }
        idx = lut[b - 1];
        if (idx < 0){
            return 0;
        }
        *out_pos = (bases_t)idx;
        return 1;
    }

    return ssutil_base_search(b, sorted, nk, out_pos);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ssutil_soti_collect_bases(const sotinum_t* num, uint8_t* seen_lo, uint8_t** p_seen_hi,
                                     ord_t* p_max_act, dhelpl_t dhl){

    ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    ord_t ordi;
    bases_t g_buf[_MAXORDER_OTI];

    for (ordi = 0; ordi < top; ordi++){
        ord_t p = (ord_t)(ordi + 1);
        ndir_t nnz = num->p_nnz[ordi], diri;

        for (diri = 0; diri < nnz; diri++){
            const bases_t* g = NULL;
            ord_t j;
            int st;

            if (num->p_im[ordi][diri] == 0.0){
                continue;
            }

            if (p > *p_max_act){
                *p_max_act = p;
            }

            st = ssutil_soti_dir_get(num->p_idx[ordi][diri], p, g_buf, &g, dhl);
            if (st != OTI_OK){
                return st;
            }

            for (j = 0; j < p; j++){
                bases_t b = g[j];
                if (b == 0){
                    return OTI_ERR_INDEX;
                }
                if (b <= 256){
                    seen_lo[b - 1] = 1;
                } else {
                    if (*p_seen_hi == NULL){
                        *p_seen_hi = (uint8_t*)calloc(65536, 1);
                        if (*p_seen_hi == NULL){
                            return OTI_ERR_MEMORY;
                        }
                    }
                    (*p_seen_hi)[b] = 1;
                }
            }
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int ssoti_from_soti_pruned(const sotinum_t* num, const bases_t* keep_bases, bases_t nb,
                           ssotinum_t* res, dhelpl_t dhl){

    ssotinum_t out = ssoti_init();
    sshelp_rank_tab_t tab;
    bases_t sort_stk[64], eff_stk[64], u_stk[_MAXORDER_OTI], g_buf[_MAXORDER_OTI];
    int32_t lut_stk[256], remap_stk[64];
    uint8_t used_stk[64], seen_lo[256];
    bases_t *sorted = NULL, *eff_bases = NULL;
    int32_t *keep_lut = NULL, *remap = NULL;
    uint8_t *used = NULL, *seen_hi = NULL;
    int sort_heap = 0, lut_heap = 0, eff_heap = 0, remap_heap = 0, used_heap = 0;
    int tab_init = 0, st = OTI_OK;
    bases_t nk = 0, k_eff = 0, max_k = 0, i;
    ord_t top, trc_out, surv_act = 0, ordi;

    tab.p_c = NULL; tab.k = 0; tab.n = 0;

    if (num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }

    top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;

    if (keep_bases != NULL){
        // Pruned mode: retain only terms whose factors are all in keep_bases[0..nb-1].
        if (nb == 0 || top == 0){
            out = ssoti_create_r(num->re, 0);
            goto done;
        }

        st = ssutil_prep_keep_bases(keep_bases, nb, sort_stk, &sorted, &nk,
                                    lut_stk, &keep_lut, &max_k, &sort_heap, &lut_heap);
        if (st != OTI_OK){
            goto cleanup;
        }

        if (nk <= 64){
            used  = used_stk;
            remap = remap_stk;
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

        // Pass 1: mark bases appearing in surviving terms and find surv_act.
        for (ordi = 0; ordi < top; ordi++){
            ord_t p = (ord_t)(ordi + 1);
            ndir_t nnz = num->p_nnz[ordi], diri;

            for (diri = 0; diri < nnz; diri++){
                const bases_t* g = NULL;
                bases_t pos_buf[_MAXORDER_OTI];
                ord_t j;
                int all_in = 1;

                if (num->p_im[ordi][diri] == 0.0){
                    continue;
                }

                st = ssutil_soti_dir_get(num->p_idx[ordi][diri], p, g_buf, &g, dhl);
                if (st != OTI_OK){
                    goto cleanup;
                }

                for (j = 0; j < p; j++){
                    if (!ssutil_keep_lookup(g[j], sorted, nk, keep_lut, max_k, &pos_buf[j])){
                        all_in = 0;
                        break;
                    }
                }

                if (all_in){
                    if (p > surv_act){
                        surv_act = p;
                    }
                    for (j = 0; j < p; j++){
                        used[pos_buf[j]] = 1;
                    }
                }
            }
        }

        for (i = 0; i < nk; i++){
            if (used[i]){
                remap[i] = (int32_t)k_eff;
                eff_bases[k_eff++] = sorted[i];
            } else {
                remap[i] = -1;
            }
        }

        trc_out = surv_act;
        if (k_eff == 0 || surv_act == 0){
            out = ssoti_create_r(num->re, 0);
            goto done;
        }

        st = ssoti_create_empty_to(eff_bases, k_eff, trc_out, &out);
        if (st != OTI_OK){
            goto cleanup;
        }
        out.re = num->re;
        out.act_order = surv_act;

        if (sshelp_rank_tab_init(&tab, k_eff, surv_act) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        tab_init = 1;

        // Pass 2: scatter surviving terms.
        for (ordi = 0; ordi < surv_act; ordi++){
            ord_t p = (ord_t)(ordi + 1);
            ndir_t nnz = num->p_nnz[ordi], diri;
            ndir_t off = sshelp_order_offset(k_eff, p);

            for (diri = 0; diri < nnz; diri++){
                coeff_t val = num->p_im[ordi][diri];
                const bases_t* g = NULL;
                ord_t j;
                int all_in = 1;

                if (val == 0.0){
                    continue;
                }

                st = ssutil_soti_dir_get(num->p_idx[ordi][diri], p, g_buf, &g, dhl);
                if (st != OTI_OK){
                    goto cleanup;
                }

                for (j = 0; j < p; j++){
                    bases_t pos;
                    if (!ssutil_keep_lookup(g[j], sorted, nk, keep_lut, max_k, &pos) || remap[pos] < 0){
                        all_in = 0;
                        break;
                    }
                    u_stk[j] = (bases_t)remap[pos];
                }

                if (all_in){
                    out.p_im[off + sshelp_rank(u_stk, p, &tab)] = val;
                }
            }
        }
    } else {
        // Unpruned mode: retain all terms and preserve num->trc_order.
        uint32_t b;

        memset(seen_lo, 0, sizeof(seen_lo));
        st = ssutil_soti_collect_bases(num, seen_lo, &seen_hi, &surv_act, dhl);
        if (st != OTI_OK){
            goto cleanup;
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

        trc_out = num->trc_order;
        if (k_eff == 0 || surv_act == 0){
            out = ssoti_create_r(num->re, trc_out);
            goto done;
        }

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

        st = ssoti_create_empty_to(eff_bases, k_eff, trc_out, &out);
        if (st != OTI_OK){
            goto cleanup;
        }
        out.re = num->re;
        out.act_order = surv_act;

        if (sshelp_rank_tab_init(&tab, k_eff, surv_act) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        tab_init = 1;

        for (ordi = 0; ordi < surv_act; ordi++){
            ord_t p = (ord_t)(ordi + 1);
            ndir_t nnz = num->p_nnz[ordi], diri;
            ndir_t off = sshelp_order_offset(k_eff, p);

            for (diri = 0; diri < nnz; diri++){
                coeff_t val = num->p_im[ordi][diri];
                const bases_t* g = NULL;
                ord_t j;

                if (val == 0.0){
                    continue;
                }

                st = ssutil_soti_dir_get(num->p_idx[ordi][diri], p, g_buf, &g, dhl);
                if (st != OTI_OK){
                    goto cleanup;
                }

                for (j = 0; j < p; j++){
                    ssutil_base_search(g[j], eff_bases, k_eff, &u_stk[j]);
                }

                out.p_im[off + sshelp_rank(u_stk, p, &tab)] = val;
            }
        }
    }

done:
    ssoti_free(res);
    *res = out;
    out = ssoti_init();

cleanup:
    ssoti_free(&out);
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
