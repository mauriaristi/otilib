// Diagonal semi-sparse scalar: element/base access, truncation, compaction, equality, and
// closed-form full <-> diagonal conversions (hockey-stick identity, zero dhelp table in math).
// Unity-included from src/c/diagonal.c; file-static prefix: dgsb_.

static int dgsb_find_base(bases_t base, const bases_t* bases, bases_t k, bases_t* pos){
    bases_t lo = 0, hi = k;
    while (lo < hi){
        bases_t mid = (bases_t)(lo + (hi - lo) / 2u);
        if (bases[mid] == base){
            *pos = mid;
            return 1;
        }
        if (bases[mid] < base){
            lo = (bases_t)(mid + 1u);
        } else {
            hi = mid;
        }
    }
    return 0;
}

static int dgsb_cmp_bases(const void* a, const void* b){
    bases_t ba = *(const bases_t*)a, bb = *(const bases_t*)b;
    return (ba < bb) ? -1 : (ba > bb) ? 1 : 0;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ACCESS     ------------------------------------------------
// -------------------------------------------------------------------------------------------------------

coeff_t dssoti_get_item_base(bases_t base, ord_t order, const dssotinum_t* num){
    bases_t pos = 0;

    if (num == NULL){
        return 0.0;
    }
    if (order == 0){
        return num->re;
    }
    if (base == 0 || order > num->act_order || order > num->trc_order || num->nbases == 0){
        return 0.0;
    }
    if (!dgsb_find_base(base, num->p_bases, num->nbases, &pos)){
        return 0.0;
    }
    return num->p_im[dssoti_im_index(num->nbases, order, pos)];
}

int dssoti_set_item_base(coeff_t val, bases_t base, ord_t order, dssotinum_t* num){
    bases_t pos = 0;
    int st;

    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (order == 0){
        num->re = val;
        return OTI_OK;
    }
    if (base == 0 || order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (order > num->trc_order){
        return OTI_OK; /* Above truncation order: dropped cleanly (matches ssoti_set_item). */
    }
    if (num->nbases == 0 || !dgsb_find_base(base, num->p_bases, num->nbases, &pos)){
        if (val == 0.0){
            return OTI_OK;
        }
        st = dssoti_add_bases(&base, 1, num);
        if (st != OTI_OK){
            return st;
        }
        (void)dgsb_find_base(base, num->p_bases, num->nbases, &pos);
    }

    num->p_im[dssoti_im_index(num->nbases, order, pos)] = val;
    if (val != 0.0 && order > num->act_order){
        num->act_order = order;
    } else if (val == 0.0 && order == num->act_order){
        dgsm_trim_act_order(num);
    }
    return OTI_OK;
}

coeff_t dssoti_get_deriv_base(bases_t base, ord_t order, const dssotinum_t* num){
    coeff_t v = dssoti_get_item_base(base, order, num);
    if (order >= 2 && v != 0.0){
        coeff_t fact = 1.0;
        ord_t i;
        for (i = 2; i <= order; i++){ fact *= (coeff_t)i; }
        v *= fact;
    }
    return v;
}

coeff_t dssoti_get_item(imdir_t idx, ord_t order, const dssotinum_t* num){
    bases_t base = 0;
    if (order == 0){
        return (num != NULL) ? num->re : 0.0;
    }
    if (!dssoti_global_to_pure_base(idx, order, &base)){
        return 0.0;
    }
    return dssoti_get_item_base(base, order, num);
}

int dssoti_set_item(coeff_t val, imdir_t idx, ord_t order, dssotinum_t* num){
    bases_t base = 0;
    if (order == 0){
        return dssoti_set_item_base(val, 0, 0, num);
    }
    if (!dssoti_global_to_pure_base(idx, order, &base)){
        return OTI_ERR_INDEX;
    }
    return dssoti_set_item_base(val, base, order, num);
}

coeff_t dssoti_get_deriv(imdir_t idx, ord_t order, const dssotinum_t* num){
    bases_t base = 0;
    if (order == 0){
        return (num != NULL) ? num->re : 0.0;
    }
    if (!dssoti_global_to_pure_base(idx, order, &base)){
        return 0.0;
    }
    return dssoti_get_deriv_base(base, order, num);
}

// -------------------------------------------------------------------------------------------------------
// -----------------------------------     TRUNCATION & COMPACTION     -----------------------------------
// -------------------------------------------------------------------------------------------------------

int dssoti_truncate_order(ord_t new_trc, dssotinum_t* num){
    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (new_trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (new_trc >= num->trc_order){
        if (new_trc > num->trc_order){
            return dssoti_reserve(num, num->nbases, new_trc);
        }
        return OTI_OK;
    }
    if (num->flag == 0){
        return OTI_ERR_BUSY;
    }
    num->trc_order = new_trc;
    if (num->act_order > new_trc){
        num->act_order = new_trc;
    }
    dgsm_trim_act_order(num);
    return OTI_OK;
}

int dssoti_compact(dssotinum_t* num){
    bases_t k, u, kn = 0;
    ord_t p;

    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (num->flag == 0){
        return OTI_ERR_BUSY;
    }

    dgsm_trim_act_order(num);
    k = num->nbases;
    if (k == 0){
        return OTI_OK;
    }
    if (num->act_order == 0){
        num->nbases = 0;
        return OTI_OK;
    }

    /* Find bases with at least one nonzero coefficient in orders 1..act_order. */
    for (u = 0; u < k; u++){
        int keep = 0;
        for (p = 1; p <= num->act_order; p++){
            if (num->p_im[dssoti_im_index(k, p, u)] != 0.0){
                keep = 1;
                break;
            }
        }
        if (keep){
            num->p_bases[kn++] = num->p_bases[u];
        }
    }

    if (kn == k){
        return OTI_OK;
    }
    if (kn == 0){
        num->nbases    = 0;
        num->act_order = 0;
        return OTI_OK;
    }

    /* Compact order-major rows in place, lowest order first (destination index <= source index). */
    {
        bases_t w = 0;
        /* Re-scan via original indices using a small temporary keep mask. */
        uint8_t stack_keep[256];
        uint8_t* keep = (k <= 256) ? stack_keep : (uint8_t*)malloc((size_t)k);
        if (keep == NULL){
            return OTI_ERR_MEMORY;
        }
        for (u = 0; u < k; u++){
            uint8_t any = 0;
            for (p = 1; p <= num->act_order; p++){
                if (num->p_im[dssoti_im_index(k, p, u)] != 0.0){
                    any = 1;
                    break;
                }
            }
            keep[u] = any;
        }
        for (p = 1; p <= num->act_order; p++){
            const coeff_t* src = num->p_im + (size_t)(p - 1u) * (size_t)k;
            coeff_t* dst       = num->p_im + (size_t)(p - 1u) * (size_t)kn;
            w = 0;
            for (u = 0; u < k; u++){
                if (keep[u]){
                    dst[w++] = src[u];
                }
            }
        }
        if (kn * (size_t)num->act_order < (size_t)kn * (size_t)num->trc_order){
            memset(num->p_im + (size_t)kn * (size_t)num->act_order, 0,
                   (size_t)kn * (size_t)(num->trc_order - num->act_order) * sizeof(coeff_t));
        }
        if (keep != stack_keep){
            free(keep);
        }
    }

    num->nbases = kn;
    return OTI_OK;
}

int dssoti_is_equal(const dssotinum_t* a, const dssotinum_t* b, coeff_t tol){
    bases_t ia = 0, ib = 0;
    ord_t p, pmax;

    if (a == NULL || b == NULL){
        return 0;
    }
    if (fabs(a->re - b->re) > tol){
        return 0;
    }
    pmax = (a->act_order > b->act_order) ? a->act_order : b->act_order;
    while (ia < a->nbases && ib < b->nbases){
        if (a->p_bases[ia] < b->p_bases[ib]){
            for (p = 1; p <= a->act_order; p++){
                if (fabs(a->p_im[dssoti_im_index(a->nbases, p, ia)]) > tol){ return 0; }
            }
            ia++;
        } else if (a->p_bases[ia] > b->p_bases[ib]){
            for (p = 1; p <= b->act_order; p++){
                if (fabs(b->p_im[dssoti_im_index(b->nbases, p, ib)]) > tol){ return 0; }
            }
            ib++;
        } else {
            for (p = 1; p <= pmax; p++){
                coeff_t va = (p <= a->act_order) ? a->p_im[dssoti_im_index(a->nbases, p, ia)] : 0.0;
                coeff_t vb = (p <= b->act_order) ? b->p_im[dssoti_im_index(b->nbases, p, ib)] : 0.0;
                if (fabs(va - vb) > tol){ return 0; }
            }
            ia++;
            ib++;
        }
    }
    while (ia < a->nbases){
        for (p = 1; p <= a->act_order; p++){
            if (fabs(a->p_im[dssoti_im_index(a->nbases, p, ia)]) > tol){ return 0; }
        }
        ia++;
    }
    while (ib < b->nbases){
        for (p = 1; p <= b->act_order; p++){
            if (fabs(b->p_im[dssoti_im_index(b->nbases, p, ib)]) > tol){ return 0; }
        }
        ib++;
    }
    return 1;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     FULL <-> DIAGONAL CONVERSIONS     -------------------------------
// -------------------------------------------------------------------------------------------------------

int dssoti_from_ssoti_to(const ssotinum_t* src, dssotinum_t* res){
    bases_t k, u;
    ord_t trc, act, p;
    size_t nimag = 0;
    int st;

    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    k   = src->nbases;
    trc = src->trc_order;
    act = (src->act_order < trc) ? src->act_order : trc;

    st = dgsm_set_layout(res, src->p_bases, k, trc);
    if (st != OTI_OK){ return st; }
    st = dssoti_nimag_checked(k, trc, &nimag);
    if (st != OTI_OK){ return st; }
    if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }

    res->re = src->re;
    for (p = 1; p <= act; p++){
        ndir_t off_s = sshelp_order_offset(k, p);
        coeff_t* dst = res->p_im + (size_t)(p - 1u) * (size_t)k;
        for (u = 0; u < k; u++){
            uint64_t pure = sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p) - 1u;
            dst[u] = src->p_im[off_s + pure];
        }
    }
    res->act_order = act;
    dgsm_trim_act_order(res);
    return OTI_OK;
}

dssotinum_t dssoti_from_ssoti(const ssotinum_t* src){
    dssotinum_t r = dssoti_init();
    if (dssoti_from_ssoti_to(src, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_to_ssoti_to(const dssotinum_t* src, ssotinum_t* res){
    bases_t k, u;
    ord_t trc, act, p;
    ndir_t nimag = 0;
    int st;

    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (res->flag == 0){
        return OTI_ERR_BUSY;
    }
    k   = src->nbases;
    trc = src->trc_order;
    act = (src->act_order < trc) ? src->act_order : trc;

    if (sshelp_ndir_total_checked(k, trc, &nimag) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }
    st = ssoti_reserve(res, k, trc);
    if (st != OTI_OK){ return st; }

    if (k > 0 && src->p_bases != NULL){
        memcpy(res->p_bases, src->p_bases, (size_t)k * sizeof(bases_t));
    }
    if (nimag > 0){
        memset(res->p_im, 0, nimag * sizeof(coeff_t));
    }
    res->re        = src->re;
    res->nbases    = k;
    res->trc_order = trc;

    for (p = 1; p <= act; p++){
        ndir_t off_s = sshelp_order_offset(k, p);
        const coeff_t* sp = src->p_im + (size_t)(p - 1u) * (size_t)k;
        for (u = 0; u < k; u++){
            uint64_t pure = sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p) - 1u;
            res->p_im[off_s + pure] = sp[u];
        }
    }
    res->act_order = act;
    return OTI_OK;
}

ssotinum_t dssoti_to_ssoti(const dssotinum_t* src){
    ssotinum_t r = ssoti_init();
    if (dssoti_to_ssoti_to(src, &r) != OTI_OK){ ssoti_free(&r); r.re = NAN; }
    return r;
}

int dssoti_from_oti_to(const otinum_t* src, dssotinum_t* res){
    bases_t k, u;
    ord_t trc, act, p;
    size_t nimag = 0;
    bases_t stack_b[256];
    bases_t* bases;
    int st;

    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    k   = src->nact;
    trc = src->trc_order;
    act = (src->act_order < trc) ? src->act_order : trc;

    bases = (k <= 256) ? stack_b : (bases_t*)malloc((size_t)k * sizeof(bases_t));
    if (k > 0 && bases == NULL){
        return OTI_ERR_MEMORY;
    }
    for (u = 0; u < k; u++){ bases[u] = (bases_t)(u + 1u); }

    st = dgsm_set_layout(res, bases, k, trc);
    if (bases != stack_b){ free(bases); }
    if (st != OTI_OK){ return st; }

    st = dssoti_nimag_checked(k, trc, &nimag);
    if (st != OTI_OK){ return st; }
    if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }

    res->re = src->re;
    for (p = 1; p <= act; p++){
        ndir_t off_d = sshelp_order_offset(k, p);
        coeff_t* dst = res->p_im + (size_t)(p - 1u) * (size_t)k;
        for (u = 0; u < k; u++){
            uint64_t pure = sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p) - 1u;
            dst[u] = src->p_im[off_d + pure];
        }
    }
    res->act_order = act;
    dgsm_trim_act_order(res);
    return OTI_OK;
}

dssotinum_t dssoti_from_oti(const otinum_t* src){
    dssotinum_t r = dssoti_init();
    if (dssoti_from_oti_to(src, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_to_oti_to(const dssotinum_t* src, otinum_t* res){
    bases_t k, u, nact = 0;
    ord_t trc, act, p;
    ndir_t nimag = 0;
    int st;

    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    k   = src->nbases;
    trc = src->trc_order;
    act = (src->act_order < trc) ? src->act_order : trc;
    if (k > 0){
        nact = src->p_bases[k - 1u];
    }

    if (sshelp_ndir_total_checked(nact, trc, &nimag) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }
    st = oti_create_empty_to(nact, trc, res);
    if (st != OTI_OK){ return st; }

    res->re = src->re;
    for (p = 1; p <= act; p++){
        ndir_t off_d = sshelp_order_offset(nact, p);
        const coeff_t* sp = src->p_im + (size_t)(p - 1u) * (size_t)k;
        for (u = 0; u < k; u++){
            uint64_t gu   = (uint64_t)(src->p_bases[u] - 1u);
            uint64_t pure = sshelp_comb(gu + (uint64_t)p, (uint64_t)p) - 1u;
            res->p_im[off_d + pure] = sp[u];
        }
    }
    res->act_order = act;
    return OTI_OK;
}

otinum_t dssoti_to_oti(const dssotinum_t* src){
    otinum_t r = oti_init();
    if (dssoti_to_oti_to(src, &r) != OTI_OK){ oti_free(&r); r.re = NAN; }
    return r;
}

int dssoti_from_soti_to(const sotinum_t* src, dssotinum_t* res){
    ord_t trc, act, p;
    ndir_t i, nnz;
    size_t cap = 0, nraw = 0, w = 0;
    bases_t *raw = NULL, *uniq = NULL, k = 0;
    int st = OTI_OK;

    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    trc = src->trc_order;
    act = (src->act_order < trc) ? src->act_order : trc;

    /* Pass 1: count pure-direction entries across orders 1..act to collect active bases. */
    for (p = 1; p <= act; p++){
        nnz = src->p_nnz[p - 1u];
        for (i = 0; i < nnz; i++){
            bases_t b = 0;
            if (dssoti_global_to_pure_base(src->p_idx[p - 1u][i], p, &b)){
                nraw++;
            }
        }
    }

    if (nraw == 0){
        st = dgsm_set_layout(res, NULL, 0, trc);
        if (st != OTI_OK){ return st; }
        res->re        = src->re;
        res->act_order = 0;
        return OTI_OK;
    }

    raw = (bases_t*)malloc(nraw * sizeof(bases_t));
    if (raw == NULL){ return OTI_ERR_MEMORY; }
    for (p = 1; p <= act; p++){
        nnz = src->p_nnz[p - 1u];
        for (i = 0; i < nnz; i++){
            bases_t b = 0;
            if (dssoti_global_to_pure_base(src->p_idx[p - 1u][i], p, &b)){
                raw[w++] = b;
            }
        }
    }

    qsort(raw, nraw, sizeof(bases_t), dgsb_cmp_bases);
    uniq = raw;
    for (w = 0; w < nraw; w++){
        if (k == 0 || uniq[k - 1u] != raw[w]){
            if (k == 65535u){
                free(raw);
                return OTI_ERR_SIZE;
            }
            uniq[k++] = raw[w];
        }
    }

    st = dgsm_set_layout(res, uniq, k, trc);
    if (st != OTI_OK){
        free(raw);
        return st;
    }
    st = dssoti_nimag_checked(k, trc, &cap);
    if (st != OTI_OK){
        free(raw);
        return st;
    }
    if (cap > 0){ memset(res->p_im, 0, cap * sizeof(coeff_t)); }

    /* Pass 2: monotone two-pointer scan per order (both p_bases and p_idx are sorted ascending). */
    for (p = 1; p <= act; p++){
        bases_t u = 0;
        coeff_t* dst = res->p_im + (size_t)(p - 1u) * (size_t)k;
        nnz = src->p_nnz[p - 1u];
        i   = 0;
        while (u < k && i < nnz){
            imdir_t gpure = 0;
            imdir_t gsrc  = src->p_idx[p - 1u][i];
            if (dssoti_pure_global_index(uniq[u], p, &gpure) != OTI_OK){
                break;
            }
            if (gsrc < gpure){
                i++;
            } else if (gsrc > gpure){
                u++;
            } else {
                dst[u] = src->p_im[p - 1u][i];
                u++;
                i++;
            }
        }
    }

    free(raw);
    res->re        = src->re;
    res->act_order = act;
    dgsm_trim_act_order(res);
    return OTI_OK;
}

dssotinum_t dssoti_from_soti(const sotinum_t* src){
    dssotinum_t r = dssoti_init();
    if (dssoti_from_soti_to(src, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_to_soti_to(const dssotinum_t* src, sotinum_t* res, dhelpl_t dhl){
    ndir_t p_nnz[_MAXORDER_OTI];
    ord_t p, act_order = 0;
    bases_t k, u;
    sotinum_t tmp;

    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (src->trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    k = src->nbases;
    for (p = 1; p <= src->trc_order; p++){
        ndir_t cnt = 0;
        if (p <= src->act_order && k > 0){
            const coeff_t* row = src->p_im + (size_t)(p - 1u) * (size_t)k;
            for (u = 0; u < k; u++){
                if (row[u] != 0.0){
                    imdir_t gidx = 0;
                    int st = dssoti_pure_global_index(src->p_bases[u], p, &gidx);
                    if (st != OTI_OK){
                        return st;
                    }
                    cnt++;
                }
            }
        }
        p_nnz[p - 1u] = cnt;
        if (cnt > 0){
            act_order = p;
        }
    }

    tmp = soti_createEmpty_predef(p_nnz, src->trc_order, dhl);
    tmp.re        = src->re;
    tmp.act_order = act_order;

    for (p = 1; p <= act_order; p++){
        const coeff_t* row = src->p_im + (size_t)(p - 1u) * (size_t)k;
        ndir_t pos = 0;
        for (u = 0; u < k; u++){
            coeff_t val = row[u];
            if (val != 0.0){
                imdir_t gidx = 0;
                int st = dssoti_pure_global_index(src->p_bases[u], p, &gidx);
                if (st != OTI_OK){
                    soti_free(&tmp);
                    return st;
                }
                tmp.p_im[p - 1u][pos]  = val;
                tmp.p_idx[p - 1u][pos] = gidx;
                pos++;
            }
        }
        tmp.p_nnz[p - 1u] = pos;
    }

    soti_free(res);
    *res = tmp;
    return OTI_OK;
}

sotinum_t dssoti_to_soti(const dssotinum_t* src, dhelpl_t dhl){
    sotinum_t r = soti_init();
    if (dssoti_to_soti_to(src, &r, dhl) != OTI_OK){ soti_free(&r); r.re = NAN; }
    return r;
}
