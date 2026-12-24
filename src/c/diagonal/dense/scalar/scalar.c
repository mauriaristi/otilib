// Diagonal dense scalar dotinum_t: compact struct (no p_bases), zero-merge arithmetic,
// Phase 0b hybrid elementary functions, rom_eval, and conversions.
// Unity-included from src/c/diagonal/dense.c; static prefix: dgdm_.

static inline int dgdm_make_dss_view(const dotinum_t* src, bases_t* stk, bases_t** heap,
                                     dssotinum_t* v){
    bases_t u, *pb = NULL;
    *heap = NULL;
    if (src->nact > 0){
        if (src->nact <= 128){
            pb = stk;
        } else {
            pb = (bases_t*)malloc((size_t)src->nact * sizeof(bases_t));
            if (pb == NULL){ return OTI_ERR_MEMORY; }
            *heap = pb;
        }
        for (u = 0; u < src->nact; u++){ pb[u] = (bases_t)(u + 1u); }
    }
    v->re        = src->re;
    v->p_im      = src->p_im;
    v->p_bases   = pb;
    v->nbases    = src->nact;
    v->cap_bases = src->cap_nact;
    v->act_order = src->act_order;
    v->trc_order = src->trc_order;
    v->flag      = 0;
    return OTI_OK;
}

static void dgdm_trim_act_order(dotinum_t* num){
    ord_t p;
    if (num->nact == 0 || num->p_im == NULL){
        num->act_order = 0;
        return;
    }
    if (num->act_order > num->trc_order){
        num->act_order = num->trc_order;
    }
    for (p = num->act_order; p >= 1; p--){
        const coeff_t* row = num->p_im + (size_t)(p - 1u) * (size_t)num->nact;
        bases_t u;
        for (u = 0; u < num->nact; u++){
            if (row[u] != 0.0){
                num->act_order = p;
                return;
            }
        }
    }
    num->act_order = 0;
}

dotinum_t doti_init(void){
    dotinum_t z;
    z.re        = 0.0;
    z.p_im      = NULL;
    z.nact      = 0;
    z.cap_nact  = 0;
    z.act_order = 0;
    z.trc_order = 0;
    z.flag      = 1;
    return z;
}

void doti_free(dotinum_t* num){
    if (num == NULL){
        return;
    }
    if (num->flag != 0 && num->p_im != NULL){
        free(num->p_im);
    }
    num->re        = 0.0;
    num->p_im      = NULL;
    num->nact      = 0;
    num->cap_nact  = 0;
    num->act_order = 0;
    num->trc_order = 0;
    num->flag      = 1;
}

int doti_reserve(dotinum_t* num, bases_t cap, ord_t trc_order){
    size_t need = 0;
    coeff_t* np;
    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (cap < num->nact){
        cap = num->nact;
    }
    if (trc_order == num->trc_order && cap <= num->cap_nact){
        return OTI_OK;
    }
    if (doti_nimag_checked(cap, trc_order, &need) != OTI_OK){
        return OTI_ERR_MEMORY;
    }
    if (need == 0){
        if (num->flag != 0 && num->p_im != NULL){
            free(num->p_im);
        }
        num->p_im      = NULL;
        num->cap_nact  = cap;
        num->trc_order = trc_order;
        num->flag      = 1;
        if (num->act_order > trc_order){
            num->act_order = trc_order;
        }
        return OTI_OK;
    }

    np = (coeff_t*)calloc(need, sizeof(coeff_t));
    if (np == NULL){
        return OTI_ERR_MEMORY;
    }
    if (num->nact > 0 && num->p_im != NULL){
        ord_t top = (num->act_order < trc_order) ? num->act_order : trc_order;
        if (top > num->trc_order){ top = num->trc_order; }
        if (top > 0){
            memcpy(np, num->p_im, (size_t)top * (size_t)num->nact * sizeof(coeff_t));
        }
    }
    if (num->flag != 0 && num->p_im != NULL){
        free(num->p_im);
    }
    num->p_im      = np;
    num->cap_nact  = cap;
    num->trc_order = trc_order;
    num->flag      = 1;
    if (num->act_order > trc_order){
        num->act_order = trc_order;
    }
    return OTI_OK;
}

static int dgdm_set_layout(dotinum_t* res, bases_t nact, ord_t trc_order){
    size_t need = 0;
    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (doti_nimag_checked(nact, trc_order, &need) != OTI_OK){
        return OTI_ERR_MEMORY;
    }
    if (res->flag == 0 || need > (size_t)res->cap_nact * (size_t)res->trc_order){
        coeff_t* np = (need > 0) ? (coeff_t*)malloc(need * sizeof(coeff_t)) : NULL;
        if (need > 0 && np == NULL){
            return OTI_ERR_MEMORY;
        }
        if (res->flag != 0 && res->p_im != NULL){
            free(res->p_im);
        }
        res->p_im     = np;
        res->cap_nact = nact;
        res->flag     = 1;
    }
    res->nact      = nact;
    res->trc_order = trc_order;
    res->act_order = 0;
    return OTI_OK;
}

int doti_create_empty_to(bases_t nact, ord_t trc_order, dotinum_t* res){
    size_t need = 0;
    int st;
    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    doti_free(res);
    st = dgdm_set_layout(res, nact, trc_order);
    if (st != OTI_OK){
        return st;
    }
    if (doti_nimag_checked(nact, trc_order, &need) == OTI_OK && need > 0){
        memset(res->p_im, 0, need * sizeof(coeff_t));
    }
    res->re        = 0.0;
    res->act_order = 0;
    return OTI_OK;
}

dotinum_t doti_create_empty(bases_t nact, ord_t trc_order){
    dotinum_t r = doti_init();
    if (doti_create_empty_to(nact, trc_order, &r) != OTI_OK){
        doti_free(&r);
    }
    return r;
}

dotinum_t doti_create_r(coeff_t re, ord_t trc_order){
    dotinum_t r = doti_init();
    if (trc_order <= _MAXORDER_OTI){
        r.re        = re;
        r.trc_order = trc_order;
    }
    return r;
}

int doti_e_base_to(bases_t base, ord_t order, ord_t trc_order, dotinum_t* res){
    int st;
    ord_t trc;
    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (order > _MAXORDER_OTI || trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    trc = (order > trc_order) ? order : trc_order;
    if (order == 0){
        doti_free(res);
        res->re        = 1.0;
        res->trc_order = trc;
        return OTI_OK;
    }
    if (base == 0){
        return OTI_ERR_INDEX;
    }
    st = doti_create_empty_to(base, trc, res);
    if (st != OTI_OK){
        return st;
    }
    res->p_im[doti_im_index(base, order, (bases_t)(base - 1u))] = 1.0;
    res->act_order = order;
    return OTI_OK;
}

dotinum_t doti_e_base(bases_t base, ord_t order, ord_t trc_order){
    dotinum_t r = doti_init();
    if (doti_e_base_to(base, order, trc_order, &r) != OTI_OK){
        doti_free(&r);
    }
    return r;
}

int doti_e_to(imdir_t idx, ord_t order, ord_t trc_order, dotinum_t* res){
    bases_t base = 0;
    if (order == 0){
        if (idx != 0){
            return OTI_ERR_INDEX;
        }
        return doti_e_base_to(0, 0, trc_order, res);
    }
    if (dssoti_global_to_pure_base(idx, order, &base) != 1){
        return OTI_ERR_INDEX;
    }
    return doti_e_base_to(base, order, trc_order, res);
}

dotinum_t doti_e(imdir_t idx, ord_t order, ord_t trc_order){
    dotinum_t r = doti_init();
    if (doti_e_to(idx, order, trc_order, &r) != OTI_OK){
        doti_free(&r);
    }
    return r;
}

int doti_copy_to(const dotinum_t* num, dotinum_t* res){
    size_t nimag = 0;
    int st;
    if (num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (num == res){
        return OTI_OK;
    }
    st = dgdm_set_layout(res, num->nact, num->trc_order);
    if (st != OTI_OK){
        return st;
    }
    if (doti_nimag_checked(num->nact, num->trc_order, &nimag) != OTI_OK){
        return OTI_ERR_MEMORY;
    }
    if (nimag > 0){
        if (num->p_im != NULL){
            ord_t top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
            size_t copy_n = (size_t)num->nact * (size_t)top;
            if (copy_n > 0){
                memcpy(res->p_im, num->p_im, copy_n * sizeof(coeff_t));
            }
            if (nimag > copy_n){
                memset(res->p_im + copy_n, 0, (nimag - copy_n) * sizeof(coeff_t));
            }
        } else {
            memset(res->p_im, 0, nimag * sizeof(coeff_t));
        }
    }
    res->re        = num->re;
    res->act_order = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
    return OTI_OK;
}

dotinum_t doti_copy(const dotinum_t* num){
    dotinum_t r = doti_init();
    if (doti_copy_to(num, &r) != OTI_OK){
        doti_free(&r);
    }
    return r;
}

int doti_add_bases(bases_t nact, dotinum_t* num){
    bases_t kold;
    ord_t top, p;
    size_t need = 0;
    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (nact <= num->nact){
        return OTI_OK;
    }
    kold = num->nact;
    if (doti_nimag_checked(nact, num->trc_order, &need) != OTI_OK){
        return OTI_ERR_MEMORY;
    }
    if (need > 0 && (num->flag == 0 || nact > num->cap_nact)){
        coeff_t* np = (coeff_t*)calloc(need, sizeof(coeff_t));
        if (np == NULL){
            return OTI_ERR_MEMORY;
        }
        top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
        if (kold > 0 && num->p_im != NULL){
            for (p = 1; p <= top; p++){
                memcpy(np + doti_im_index(nact, p, 0),
                       num->p_im + doti_im_index(kold, p, 0),
                       (size_t)kold * sizeof(coeff_t));
            }
        }
        if (num->flag != 0 && num->p_im != NULL){
            free(num->p_im);
        }
        num->p_im     = np;
        num->cap_nact = nact;
        num->flag     = 1;
    } else if (need > 0 && kold > 0 && num->p_im != NULL){
        top = (num->act_order < num->trc_order) ? num->act_order : num->trc_order;
        for (p = top; p >= 1; p--){
            memmove(num->p_im + doti_im_index(nact, p, 0),
                    num->p_im + doti_im_index(kold, p, 0),
                    (size_t)kold * sizeof(coeff_t));
            memset(num->p_im + doti_im_index(nact, p, kold), 0,
                   (size_t)(nact - kold) * sizeof(coeff_t));
        }
    }
    num->nact = nact;
    return OTI_OK;
}

void doti_set_r(coeff_t val, dotinum_t* num){
    if (num != NULL){
        num->re = val;
    }
}

coeff_t doti_get_item_base(bases_t base, ord_t order, const dotinum_t* num){
    if (num == NULL){
        return 0.0;
    }
    if (order == 0){
        return num->re;
    }
    if (base == 0 || base > num->nact || order > num->act_order || order > num->trc_order
        || num->p_im == NULL){
        return 0.0;
    }
    return num->p_im[doti_im_index(num->nact, order, (bases_t)(base - 1u))];
}

int doti_set_item_base(coeff_t val, bases_t base, ord_t order, dotinum_t* num){
    int st;
    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (order == 0){
        num->re = val;
        return OTI_OK;
    }
    if (base == 0 || order > num->trc_order){
        return OTI_ERR_INDEX;
    }
    if (val == 0.0 && base > num->nact){
        return OTI_OK;
    }
    if (base > num->nact){
        st = doti_add_bases(base, num);
        if (st != OTI_OK){
            return st;
        }
    }
    num->p_im[doti_im_index(num->nact, order, (bases_t)(base - 1u))] = val;
    if (val != 0.0 && order > num->act_order){
        num->act_order = order;
    } else if (val == 0.0 && order == num->act_order){
        dgdm_trim_act_order(num);
    }
    return OTI_OK;
}

coeff_t doti_get_deriv_base(bases_t base, ord_t order, const dotinum_t* num){
    coeff_t c = doti_get_item_base(base, order, num);
    ord_t i;
    if (c == 0.0 || order <= 1){
        return c;
    }
    for (i = 2; i <= order; i++){
        c *= (coeff_t)i;
    }
    return c;
}

coeff_t doti_get_item(imdir_t idx, ord_t order, const dotinum_t* num){
    bases_t base = 0;
    if (num == NULL){
        return 0.0;
    }
    if (order == 0){
        return (idx == 0) ? num->re : 0.0;
    }
    if (dssoti_global_to_pure_base(idx, order, &base) != 1){
        return 0.0;
    }
    return doti_get_item_base(base, order, num);
}

int doti_set_item(coeff_t val, imdir_t idx, ord_t order, dotinum_t* num){
    bases_t base = 0;
    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (order == 0){
        if (idx != 0){
            return OTI_ERR_INDEX;
        }
        num->re = val;
        return OTI_OK;
    }
    if (dssoti_global_to_pure_base(idx, order, &base) != 1){
        return (val == 0.0) ? OTI_OK : OTI_ERR_INDEX;
    }
    return doti_set_item_base(val, base, order, num);
}

coeff_t doti_get_deriv(imdir_t idx, ord_t order, const dotinum_t* num){
    coeff_t c = doti_get_item(idx, order, num);
    ord_t i;
    if (c == 0.0 || order <= 1){
        return c;
    }
    for (i = 2; i <= order; i++){
        c *= (coeff_t)i;
    }
    return c;
}

int doti_truncate_order(ord_t new_trc, dotinum_t* num){
    size_t need = 0;
    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (new_trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (new_trc >= num->trc_order){
        return doti_reserve(num, num->cap_nact, new_trc);
    }
    num->trc_order = new_trc;
    if (num->act_order > new_trc){
        num->act_order = new_trc;
    }
    if (doti_nimag_checked(num->nact, new_trc, &need) == OTI_OK && need == 0
        && num->flag != 0 && num->p_im != NULL){
        free(num->p_im);
        num->p_im     = NULL;
        num->cap_nact = 0;
    }
    dgdm_trim_act_order(num);
    return OTI_OK;
}

int doti_compact(dotinum_t* num){
    bases_t max_u = 0, u;
    ord_t max_act = 0, p;
    coeff_t* np;
    size_t need = 0;
    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (num->nact == 0 || num->act_order == 0 || num->p_im == NULL){
        num->nact      = 0;
        num->act_order = 0;
        return OTI_OK;
    }
    for (u = 0; u < num->nact; u++){
        int nz = 0;
        for (p = 1; p <= num->act_order && p <= num->trc_order; p++){
            if (num->p_im[doti_im_index(num->nact, p, u)] != 0.0){
                nz = 1;
                if (p > max_act){ max_act = p; }
            }
        }
        if (nz){ max_u = (bases_t)(u + 1u); }
    }
    if (max_u == num->nact){
        num->act_order = max_act;
        return OTI_OK;
    }
    if (doti_nimag_checked(max_u, num->trc_order, &need) != OTI_OK){
        return OTI_ERR_MEMORY;
    }
    np = (need > 0) ? (coeff_t*)calloc(need, sizeof(coeff_t)) : NULL;
    if (need > 0 && np == NULL){
        return OTI_ERR_MEMORY;
    }
    for (p = 1; p <= max_act; p++){
        memcpy(np + doti_im_index(max_u, p, 0),
               num->p_im + doti_im_index(num->nact, p, 0),
               (size_t)max_u * sizeof(coeff_t));
    }
    if (num->flag != 0 && num->p_im != NULL){
        free(num->p_im);
    }
    num->p_im      = np;
    num->nact      = max_u;
    num->cap_nact  = max_u;
    num->act_order = max_act;
    num->flag      = 1;
    return OTI_OK;
}

int doti_is_equal(const dotinum_t* a, const dotinum_t* b, coeff_t tol){
    bases_t ku, u;
    ord_t top, p;
    if (a == NULL || b == NULL){
        return 0;
    }
    if (fabs(a->re - b->re) > tol){
        return 0;
    }
    ku  = (a->nact > b->nact) ? a->nact : b->nact;
    top = (a->act_order > b->act_order) ? a->act_order : b->act_order;
    for (p = 1; p <= top; p++){
        for (u = 0; u < ku; u++){
            coeff_t va = (u < a->nact && p <= a->act_order && p <= a->trc_order && a->p_im != NULL)
                         ? a->p_im[doti_im_index(a->nact, p, u)] : 0.0;
            coeff_t vb = (u < b->nact && p <= b->act_order && p <= b->trc_order && b->p_im != NULL)
                         ? b->p_im[doti_im_index(b->nact, p, u)] : 0.0;
            if (fabs(va - vb) > tol){
                return 0;
            }
        }
    }
    return 1;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     CONVERSIONS     -------------------------------------------------
// -------------------------------------------------------------------------------------------------------

int doti_from_dssoti_to(const dssotinum_t* src, dotinum_t* res){
    bases_t max_b = 0, u;
    ord_t top, p;
    int st;
    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (src->nbases > 0 && src->p_bases != NULL){
        max_b = src->p_bases[src->nbases - 1u];
    } else {
        max_b = src->nbases;
    }
    st = doti_create_empty_to(max_b, src->trc_order, res);
    if (st != OTI_OK){
        return st;
    }
    res->re = src->re;
    top = (src->act_order < src->trc_order) ? src->act_order : src->trc_order;
    if (top > 0 && src->nbases > 0 && src->p_im != NULL){
        if (src->p_bases == NULL){
            memcpy(res->p_im, src->p_im, (size_t)top * (size_t)src->nbases * sizeof(coeff_t));
        } else {
            for (p = 1; p <= top; p++){
                for (u = 0; u < src->nbases; u++){
                    bases_t b = src->p_bases[u];
                    res->p_im[doti_im_index(max_b, p, (bases_t)(b - 1u))] =
                        src->p_im[dssoti_im_index(src->nbases, p, u)];
                }
            }
        }
        res->act_order = top;
    }
    return OTI_OK;
}
dotinum_t doti_from_dssoti(const dssotinum_t* src){
    dotinum_t r = doti_init();
    if (doti_from_dssoti_to(src, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_to_dssoti_to(const dotinum_t* src, dssotinum_t* res){
    bases_t k, u;
    ord_t top, p;
    bases_t stk[128], *pb = stk;
    int st;
    if (src == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    k = src->nact;
    if (k > 128){
        pb = (bases_t*)malloc((size_t)k * sizeof(bases_t));
        if (pb == NULL){ return OTI_ERR_MEMORY; }
    }
    for (u = 0; u < k; u++){ pb[u] = (bases_t)(u + 1u); }
    st = dssoti_create_empty_to((k > 0) ? pb : NULL, k, src->trc_order, res);
    if (pb != stk){ free(pb); }
    if (st != OTI_OK){ return st; }
    res->re = src->re;
    top = (src->act_order < src->trc_order) ? src->act_order : src->trc_order;
    if (top > 0 && k > 0 && src->p_im != NULL){
        for (p = 1; p <= top; p++){
            memcpy(res->p_im + dssoti_im_index(k, p, 0),
                   src->p_im + doti_im_index(k, p, 0),
                   (size_t)k * sizeof(coeff_t));
        }
        res->act_order = top;
    }
    return OTI_OK;
}
dssotinum_t doti_to_dssoti(const dotinum_t* src){
    dssotinum_t r = dssoti_init();
    if (doti_to_dssoti_to(src, &r) != OTI_OK){ dssoti_free(&r); }
    return r;
}

int doti_from_oti_to(const otinum_t* src, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st = dssoti_from_oti_to(src, &tmp);
    if (st == OTI_OK){ st = doti_from_dssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}
dotinum_t doti_from_oti(const otinum_t* src){
    dotinum_t r = doti_init();
    if (doti_from_oti_to(src, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_to_oti_to(const dotinum_t* src, otinum_t* res){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v;
    int st;
    if (src == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(src, stk, &heap, &v);
    if (st == OTI_OK){ st = dssoti_to_oti_to(&v, res); }
    free(heap);
    return st;
}
otinum_t doti_to_oti(const dotinum_t* src){
    otinum_t r = oti_init();
    if (doti_to_oti_to(src, &r) != OTI_OK){ oti_free(&r); }
    return r;
}

int doti_from_ssoti_to(const ssotinum_t* src, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st = dssoti_from_ssoti_to(src, &tmp);
    if (st == OTI_OK){ st = doti_from_dssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}
dotinum_t doti_from_ssoti(const ssotinum_t* src){
    dotinum_t r = doti_init();
    if (doti_from_ssoti_to(src, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_to_ssoti_to(const dotinum_t* src, ssotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st;
    if (src == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = doti_to_dssoti_to(src, &tmp);
    if (st == OTI_OK){ st = dssoti_to_ssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}
ssotinum_t doti_to_ssoti(const dotinum_t* src){
    ssotinum_t r = ssoti_init();
    if (doti_to_ssoti_to(src, &r) != OTI_OK){ ssoti_free(&r); }
    return r;
}

int doti_from_soti_to(const sotinum_t* src, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st = dssoti_from_soti_to(src, &tmp);
    if (st == OTI_OK){ st = doti_from_dssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}
dotinum_t doti_from_soti(const sotinum_t* src){
    dotinum_t r = doti_init();
    if (doti_from_soti_to(src, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_to_soti_to(const dotinum_t* src, sotinum_t* res, dhelpl_t dhl){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v;
    int st;
    if (src == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(src, stk, &heap, &v);
    if (st == OTI_OK){ st = dssoti_to_soti_to(&v, res, dhl); }
    free(heap);
    return st;
}
sotinum_t doti_to_soti(const dotinum_t* src, dhelpl_t dhl){
    sotinum_t r = soti_init();
    if (doti_to_soti_to(src, &r, dhl) != OTI_OK){ soti_free(&r); }
    return r;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     DIRECT ALGEBRA     ----------------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgdm_add_sub(const dotinum_t* a, const dotinum_t* b, coeff_t sgn, dotinum_t* res){
    bases_t ku, u;
    ord_t trc, top, p;
    dotinum_t local = doti_init();
    dotinum_t* out = (res == a || res == b) ? &local : res;
    int st;
    if (a == NULL || b == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    ku  = (a->nact > b->nact) ? a->nact : b->nact;
    trc = (a->trc_order > b->trc_order) ? a->trc_order : b->trc_order;
    top = (a->act_order > b->act_order) ? a->act_order : b->act_order;
    if (top > trc){ top = trc; }
    st = doti_create_empty_to(ku, trc, out);
    if (st != OTI_OK){ doti_free(&local); return st; }
    out->re = a->re + sgn * b->re;
    for (p = 1; p <= top; p++){
        coeff_t* rp = out->p_im + doti_im_index(ku, p, 0);
        if (p <= a->act_order && p <= a->trc_order && a->p_im != NULL){
            memcpy(rp, a->p_im + doti_im_index(a->nact, p, 0), (size_t)a->nact * sizeof(coeff_t));
        }
        if (p <= b->act_order && p <= b->trc_order && b->p_im != NULL){
            const coeff_t* bp = b->p_im + doti_im_index(b->nact, p, 0);
            for (u = 0; u < b->nact; u++){
                rp[u] += sgn * bp[u];
            }
        }
    }
    out->act_order = top;
    dgdm_trim_act_order(out);
    if (out == &local){
        doti_free(res);
        *res = local;
    }
    return OTI_OK;
}

int doti_sum_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res){
    return dgdm_add_sub(a, b, 1.0, res);
}
dotinum_t doti_sum_oo(const dotinum_t* a, const dotinum_t* b){
    dotinum_t r = doti_init();
    if (doti_sum_oo_to(a, b, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_sub_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res){
    return dgdm_add_sub(a, b, -1.0, res);
}
dotinum_t doti_sub_oo(const dotinum_t* a, const dotinum_t* b){
    dotinum_t r = doti_init();
    if (doti_sub_oo_to(a, b, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_sum_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res){
    int st = doti_copy_to(a, res);
    if (st == OTI_OK){ res->re += val; }
    return st;
}
dotinum_t doti_sum_or(const dotinum_t* a, coeff_t val){
    dotinum_t r = doti_init();
    if (doti_sum_or_to(a, val, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_sub_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res){
    int st = doti_copy_to(a, res);
    if (st == OTI_OK){ res->re -= val; }
    return st;
}
dotinum_t doti_sub_or(const dotinum_t* a, coeff_t val){
    dotinum_t r = doti_init();
    if (doti_sub_or_to(a, val, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_neg_to(const dotinum_t* a, dotinum_t* res){
    int st = doti_copy_to(a, res);
    if (st == OTI_OK){
        size_t i, n = (size_t)res->act_order * (size_t)res->nact;
        res->re = -res->re;
        for (i = 0; i < n; i++){ res->p_im[i] = -res->p_im[i]; }
    }
    return st;
}
dotinum_t doti_neg(const dotinum_t* a){
    dotinum_t r = doti_init();
    if (doti_neg_to(a, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_sub_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res){
    int st = doti_neg_to(a, res);
    if (st == OTI_OK){ res->re += val; }
    return st;
}
dotinum_t doti_sub_ro(coeff_t val, const dotinum_t* a){
    dotinum_t r = doti_init();
    if (doti_sub_ro_to(val, a, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_mul_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res){
    int st = doti_copy_to(a, res);
    if (st == OTI_OK){
        size_t i, n = (size_t)res->act_order * (size_t)res->nact;
        res->re *= val;
        for (i = 0; i < n; i++){ res->p_im[i] *= val; }
        dgdm_trim_act_order(res);
    }
    return st;
}
dotinum_t doti_mul_or(const dotinum_t* a, coeff_t val){
    dotinum_t r = doti_init();
    if (doti_mul_or_to(a, val, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_div_or_to(const dotinum_t* a, coeff_t val, dotinum_t* res){
    // A real division, as in the arrays: a * (1 / val) can differ in the last digit.
    int st = doti_copy_to(a, res);
    if (st == OTI_OK){
        size_t i, n = (size_t)res->act_order * (size_t)res->nact;
        res->re /= val;
        for (i = 0; i < n; i++){ res->p_im[i] /= val; }
        dgdm_trim_act_order(res);
    }
    return st;
}
dotinum_t doti_div_or(const dotinum_t* a, coeff_t val){
    dotinum_t r = doti_init();
    if (doti_div_or_to(a, val, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_trunc_mul_oo_to(const dotinum_t* a, const dotinum_t* b, ord_t trc_out, dotinum_t* res){
    bases_t ku, u, kmin;
    ord_t top, p, q, ahi, bhi;
    dotinum_t local = doti_init();
    dotinum_t* out = (res == a || res == b) ? &local : res;
    int st;
    if (a == NULL || b == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (trc_out > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    ku   = (a->nact > b->nact) ? a->nact : b->nact;
    kmin = (a->nact < b->nact) ? a->nact : b->nact;
    ahi  = (a->act_order < a->trc_order) ? a->act_order : a->trc_order;
    bhi  = (b->act_order < b->trc_order) ? b->act_order : b->trc_order;
    if (ahi > trc_out){ ahi = trc_out; }
    if (bhi > trc_out){ bhi = trc_out; }
    top = (ord_t)((ahi + bhi < trc_out) ? (ahi + bhi) : trc_out);

    st = doti_create_empty_to(ku, trc_out, out);
    if (st != OTI_OK){ doti_free(&local); return st; }
    out->re = a->re * b->re;
    if (ku > 0 && top > 0){
        for (p = 1; p <= top; p++){
            coeff_t* rp = out->p_im + doti_im_index(ku, p, 0);
            if (p <= ahi && a->p_im != NULL){
                const coeff_t* ap = a->p_im + doti_im_index(a->nact, p, 0);
                for (u = 0; u < a->nact; u++){ rp[u] += ap[u] * b->re; }
            }
            if (p <= bhi && b->p_im != NULL){
                const coeff_t* bp = b->p_im + doti_im_index(b->nact, p, 0);
                for (u = 0; u < b->nact; u++){ rp[u] += a->re * bp[u]; }
            }
        }
        if (kmin > 0 && a->p_im != NULL && b->p_im != NULL){
            for (p = 1; p <= ahi; p++){
                const coeff_t* ap = a->p_im + doti_im_index(a->nact, p, 0);
                ord_t qmax = (ord_t)((bhi < trc_out - p) ? bhi : (trc_out - p));
                for (q = 1; q <= qmax; q++){
                    const coeff_t* bq = b->p_im + doti_im_index(b->nact, q, 0);
                    coeff_t* rp = out->p_im + doti_im_index(ku, (ord_t)(p + q), 0);
                    for (u = 0; u < kmin; u++){
                        rp[u] += ap[u] * bq[u];
                    }
                }
            }
        }
        out->act_order = top;
        dgdm_trim_act_order(out);
    }
    if (out == &local){
        doti_free(res);
        *res = local;
    }
    return OTI_OK;
}

int doti_mul_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res){
    ord_t trc;
    if (a == NULL || b == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    trc = (a->trc_order > b->trc_order) ? a->trc_order : b->trc_order;
    return doti_trunc_mul_oo_to(a, b, trc, res);
}
dotinum_t doti_mul_oo(const dotinum_t* a, const dotinum_t* b){
    dotinum_t r = doti_init();
    if (doti_mul_oo_to(a, b, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

// Wrap zero-copy dssotinum_t views for inv/div/abs/pow_oo/functions/rom_eval (zero p_bases copy).
static int dgdm_unary_via_dss(const dotinum_t* a, dotinum_t* res,
                              int (*fn)(const dssotinum_t*, dssotinum_t*)){
    bases_t stk[128], *heap = NULL;
    dssotinum_t va, vr = dssoti_init();
    int st;
    if (a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(a, stk, &heap, &va);
    if (st == OTI_OK){ st = fn(&va, &vr); }
    if (st == OTI_OK){ st = doti_from_dssoti_to(&vr, res); }
    dssoti_free(&vr);
    free(heap);
    return st;
}

static int dgdm_unary_via_dss_param(const dotinum_t* a, coeff_t param, dotinum_t* res,
                                    int (*fn)(const dssotinum_t*, coeff_t, dssotinum_t*)){
    bases_t stk[128], *heap = NULL;
    dssotinum_t va, vr = dssoti_init();
    int st;
    if (a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(a, stk, &heap, &va);
    if (st == OTI_OK){ st = fn(&va, param, &vr); }
    if (st == OTI_OK){ st = doti_from_dssoti_to(&vr, res); }
    dssoti_free(&vr);
    free(heap);
    return st;
}

int doti_inv_to(const dotinum_t* a, dotinum_t* res){
    return dgdm_unary_via_dss(a, res, dssoti_inv_to);
}
dotinum_t doti_inv(const dotinum_t* a){
    dotinum_t r = doti_init();
    if (doti_inv_to(a, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_abs_to(const dotinum_t* a, dotinum_t* res){
    return dgdm_unary_via_dss(a, res, dssoti_abs_to);
}
dotinum_t doti_abs(const dotinum_t* a){
    dotinum_t r = doti_init();
    if (doti_abs_to(a, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_div_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res){
    bases_t stka[128], stkb[128], *ha = NULL, *hb = NULL;
    dssotinum_t va, vb, vr = dssoti_init();
    int st;
    if (a == NULL || b == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(a, stka, &ha, &va);
    if (st == OTI_OK){ st = dgdm_make_dss_view(b, stkb, &hb, &vb); }
    if (st == OTI_OK){ st = dssoti_div_oo_to(&va, &vb, &vr); }
    if (st == OTI_OK){ st = doti_from_dssoti_to(&vr, res); }
    dssoti_free(&vr);
    free(ha); free(hb);
    return st;
}
dotinum_t doti_div_oo(const dotinum_t* a, const dotinum_t* b){
    dotinum_t r = doti_init();
    if (doti_div_oo_to(a, b, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_div_ro_to(coeff_t val, const dotinum_t* a, dotinum_t* res){
    int st = doti_inv_to(a, res);
    if (st == OTI_OK){ st = doti_mul_or_to(res, val, res); }
    return st;
}
dotinum_t doti_div_ro(coeff_t val, const dotinum_t* a){
    dotinum_t r = doti_init();
    if (doti_div_ro_to(val, a, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_pow_oo_to(const dotinum_t* a, const dotinum_t* b, dotinum_t* res){
    bases_t stka[128], stkb[128], *ha = NULL, *hb = NULL;
    dssotinum_t va, vb, vr = dssoti_init();
    int st;
    if (a == NULL || b == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(a, stka, &ha, &va);
    if (st == OTI_OK){ st = dgdm_make_dss_view(b, stkb, &hb, &vb); }
    if (st == OTI_OK){ st = dssoti_pow_oo_to(&va, &vb, &vr); }
    if (st == OTI_OK){ st = doti_from_dssoti_to(&vr, res); }
    dssoti_free(&vr);
    free(ha); free(hb);
    return st;
}
dotinum_t doti_pow_oo(const dotinum_t* a, const dotinum_t* b){
    dotinum_t r = doti_init();
    if (doti_pow_oo_to(a, b, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     ELEMENTARY FUNCTIONS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

int doti_feval_taylor_to(const coeff_t* taylor, const dotinum_t* num, dotinum_t* res){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v, vr = dssoti_init();
    int st;
    if (taylor == NULL || num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(num, stk, &heap, &v);
    if (st == OTI_OK){ st = dssoti_feval_taylor_to(taylor, &v, &vr); }
    if (st == OTI_OK){ st = doti_from_dssoti_to(&vr, res); }
    dssoti_free(&vr);
    free(heap);
    return st;
}
dotinum_t doti_feval_taylor(const coeff_t* taylor, const dotinum_t* num){
    dotinum_t r = doti_init();
    if (doti_feval_taylor_to(taylor, num, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_feval_to(const coeff_t* derivs, const dotinum_t* num, dotinum_t* res){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v, vr = dssoti_init();
    int st;
    if (derivs == NULL || num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(num, stk, &heap, &v);
    if (st == OTI_OK){ st = dssoti_feval_to(derivs, &v, &vr); }
    if (st == OTI_OK){ st = doti_from_dssoti_to(&vr, res); }
    dssoti_free(&vr);
    free(heap);
    return st;
}
dotinum_t doti_feval(const coeff_t* derivs, const dotinum_t* num){
    dotinum_t r = doti_init();
    if (doti_feval_to(derivs, num, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

#define DGDM_DEF_UNARY(name)                                                                     \
    int doti_##name##_to(const dotinum_t* num, dotinum_t* res){                                  \
        return dgdm_unary_via_dss(num, res, dssoti_##name##_to);                                 \
    }                                                                                            \
    dotinum_t doti_##name(const dotinum_t* num){                                                 \
        dotinum_t r = doti_init();                                                               \
        if (doti_##name##_to(num, &r) != OTI_OK){ doti_free(&r); }                               \
        return r;                                                                                \
    }

DGDM_DEF_UNARY(exp)
DGDM_DEF_UNARY(log)
DGDM_DEF_UNARY(log10)
DGDM_DEF_UNARY(sqrt)
DGDM_DEF_UNARY(cbrt)
DGDM_DEF_UNARY(sin)
DGDM_DEF_UNARY(cos)
DGDM_DEF_UNARY(tan)
DGDM_DEF_UNARY(asin)
DGDM_DEF_UNARY(acos)
DGDM_DEF_UNARY(atan)
DGDM_DEF_UNARY(sinh)
DGDM_DEF_UNARY(cosh)
DGDM_DEF_UNARY(tanh)
DGDM_DEF_UNARY(asinh)
DGDM_DEF_UNARY(acosh)
DGDM_DEF_UNARY(atanh)
DGDM_DEF_UNARY(erf)
#undef DGDM_DEF_UNARY

int doti_sincos_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v, vs = dssoti_init(), vc = dssoti_init();
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(num, stk, &heap, &v);
    if (st == OTI_OK){
        st = dssoti_sincos_to(&v, (s_res != NULL) ? &vs : NULL, (c_res != NULL) ? &vc : NULL);
    }
    if (st == OTI_OK && s_res != NULL){ st = doti_from_dssoti_to(&vs, s_res); }
    if (st == OTI_OK && c_res != NULL){ st = doti_from_dssoti_to(&vc, c_res); }
    dssoti_free(&vs);
    dssoti_free(&vc);
    free(heap);
    return st;
}

int doti_sinhcosh_to(const dotinum_t* num, dotinum_t* s_res, dotinum_t* c_res){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v, vs = dssoti_init(), vc = dssoti_init();
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdm_make_dss_view(num, stk, &heap, &v);
    if (st == OTI_OK){
        st = dssoti_sinhcosh_to(&v, (s_res != NULL) ? &vs : NULL, (c_res != NULL) ? &vc : NULL);
    }
    if (st == OTI_OK && s_res != NULL){ st = doti_from_dssoti_to(&vs, s_res); }
    if (st == OTI_OK && c_res != NULL){ st = doti_from_dssoti_to(&vc, c_res); }
    dssoti_free(&vs);
    dssoti_free(&vc);
    free(heap);
    return st;
}

int doti_pow_to(const dotinum_t* num, coeff_t e, dotinum_t* res){
    return dgdm_unary_via_dss_param(num, e, res, dssoti_pow_to);
}
dotinum_t doti_pow(const dotinum_t* num, coeff_t e){
    dotinum_t r = doti_init();
    if (doti_pow_to(num, e, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int doti_logb_to(const dotinum_t* num, coeff_t base, dotinum_t* res){
    return dgdm_unary_via_dss_param(num, base, res, dssoti_logb_to);
}
dotinum_t doti_logb(const dotinum_t* num, coeff_t base){
    dotinum_t r = doti_init();
    if (doti_logb_to(num, base, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SCALAR UTILITIES & ROM_EVAL     ---------------------------------
// -------------------------------------------------------------------------------------------------------

int doti_get_order_im(const dotinum_t* num, ord_t p, coeff_t* out){
    if (num == NULL || out == NULL){ return OTI_ERR_ARGUMENT; }
    if (p == 0){ out[0] = num->re; return OTI_OK; }
    if (num->nact == 0){ return OTI_OK; }
    if (p > num->act_order || p > num->trc_order || num->p_im == NULL){
        memset(out, 0, (size_t)num->nact * sizeof(coeff_t));
        return OTI_OK;
    }
    memcpy(out, num->p_im + doti_im_index(num->nact, p, 0), (size_t)num->nact * sizeof(coeff_t));
    return OTI_OK;
}

int doti_get_order_deriv(const dotinum_t* num, ord_t p, coeff_t* out){
    int st = doti_get_order_im(num, p, out);
    if (st == OTI_OK && p >= 2 && num->nact > 0 && p <= num->act_order){
        coeff_t fact = 1.0;
        ord_t i;
        bases_t u;
        for (i = 2; i <= p; i++){ fact *= (coeff_t)i; }
        for (u = 0; u < num->nact; u++){ out[u] *= fact; }
    }
    return st;
}

int doti_extract_im_to(const dotinum_t* num, ord_t p, dotinum_t* res){
    size_t nimag = 0;
    int st;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (p == 0){
        st = doti_create_empty_to(num->nact, num->trc_order, res);
        if (st == OTI_OK){ res->re = num->re; }
        return st;
    }
    st = doti_copy_to(num, res);
    if (st != OTI_OK){ return st; }
    res->re = 0.0;
    if (doti_nimag_checked(res->nact, res->trc_order, &nimag) != OTI_OK){ return OTI_ERR_MEMORY; }
    if (res->nact == 0 || p > res->act_order || p > res->trc_order){
        if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }
        res->act_order = 0;
        return OTI_OK;
    }
    {
        size_t keep_off = (size_t)(p - 1u) * (size_t)res->nact;
        size_t keep_end = keep_off + (size_t)res->nact;
        if (keep_off > 0){ memset(res->p_im, 0, keep_off * sizeof(coeff_t)); }
        if (nimag > keep_end){ memset(res->p_im + keep_end, 0, (nimag - keep_end) * sizeof(coeff_t)); }
        res->act_order = p;
        dgdm_trim_act_order(res);
    }
    return OTI_OK;
}

int doti_extract_deriv_to(const dotinum_t* num, ord_t p, dotinum_t* res){
    int st = doti_extract_im_to(num, p, res);
    if (st == OTI_OK && p >= 2 && res->act_order == p && res->nact > 0){
        coeff_t fact = 1.0;
        ord_t i;
        bases_t u;
        coeff_t* row = res->p_im + doti_im_index(res->nact, p, 0);
        for (i = 2; i <= p; i++){ fact *= (coeff_t)i; }
        for (u = 0; u < res->nact; u++){ row[u] *= fact; }
    }
    return st;
}

int doti_truncate_im_to(const dotinum_t* num, ord_t max_ord, dotinum_t* res){
    int st;
    size_t nimag = 0, keep;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = doti_copy_to(num, res);
    if (st != OTI_OK || max_ord >= res->act_order){ return st; }
    if (doti_nimag_checked(res->nact, res->trc_order, &nimag) != OTI_OK){ return OTI_ERR_MEMORY; }
    keep = (size_t)res->nact * (size_t)max_ord;
    if (nimag > keep){ memset(res->p_im + keep, 0, (nimag - keep) * sizeof(coeff_t)); }
    res->act_order = max_ord;
    dgdm_trim_act_order(res);
    return OTI_OK;
}

int doti_rom_eval_real(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                       bases_t kb, coeff_t* out){
    coeff_t acc;
    bases_t j, kf;
    ord_t act, p;
    if (f == NULL || out == NULL){ return OTI_ERR_ARGUMENT; }
    if (kb > 0 && (bases == NULL || deltas == NULL)){ return OTI_ERR_ARGUMENT; }
    acc = f->re;
    kf  = f->nact;
    act = (f->act_order < f->trc_order) ? f->act_order : f->trc_order;
    if (kf == 0 || kb == 0 || act == 0 || f->p_im == NULL){
        *out = acc;
        return OTI_OK;
    }
    for (j = 0; j < kb; j++){
        bases_t b = bases[j];
        coeff_t d = deltas[j];
        if (b >= 1 && b <= kf && d != 0.0){
            bases_t u = (bases_t)(b - 1u);
            coeff_t h = f->p_im[doti_im_index(kf, act, u)];
            for (p = (ord_t)(act - 1u); p >= 1; p--){
                h = h * d + f->p_im[doti_im_index(kf, p, u)];
            }
            acc += d * h;
        }
    }
    *out = acc;
    return OTI_OK;
}

int doti_rom_eval_real_batch(const dotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                             bases_t kb, uint64_t npts, coeff_t* out){
    uint64_t t;
    if (f == NULL || out == NULL){ return OTI_ERR_ARGUMENT; }
    if (npts == 0){ return OTI_OK; }
    if (kb > 0 && (bases == NULL || deltas == NULL)){ return OTI_ERR_ARGUMENT; }
    for (t = 0; t < npts; t++){
        int st = doti_rom_eval_real(f, bases, deltas + t * (uint64_t)kb, kb, &out[t]);
        if (st != OTI_OK){ return st; }
    }
    return OTI_OK;
}

int doti_rom_eval_doti_to(const dotinum_t* f, const bases_t* bases, const dotinum_t* deltas,
                          bases_t kb, dotinum_t* res){
    bases_t j, kf;
    ord_t act, trc_out = 0, p;
    dotinum_t acc = doti_init(), pwr = doti_init(), term = doti_init();
    int st = OTI_OK;
    if (f == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (kb > 0 && (bases == NULL || deltas == NULL)){ return OTI_ERR_ARGUMENT; }
    kf  = f->nact;
    act = (f->act_order < f->trc_order) ? f->act_order : f->trc_order;
    for (j = 0; j < kb; j++){
        if (deltas[j].trc_order > trc_out){ trc_out = deltas[j].trc_order; }
    }
    st = doti_create_empty_to(0, trc_out, &acc);
    if (st != OTI_OK){ return st; }
    acc.re = f->re;
    if (kf == 0 || kb == 0 || act == 0 || f->p_im == NULL){
        st = doti_copy_to(&acc, res);
        doti_free(&acc);
        return st;
    }
    for (j = 0; j < kb; j++){
        bases_t b = bases[j];
        if (b >= 1 && b <= kf){
            bases_t u = (bases_t)(b - 1u);
            const dotinum_t* du = &deltas[j];
            coeff_t fp = f->p_im[doti_im_index(kf, 1, u)];
            int any_nz = (fp != 0.0);
            for (p = 2; p <= act && !any_nz; p++){
                if (f->p_im[doti_im_index(kf, p, u)] != 0.0){ any_nz = 1; }
            }
            if (any_nz){
                st = doti_copy_to(du, &pwr);
                if (st == OTI_OK && pwr.trc_order < trc_out){
                    st = doti_reserve(&pwr, pwr.nact, trc_out);
                }
                if (st != OTI_OK){ goto cleanup; }
                if (fp != 0.0){
                    st = doti_mul_or_to(&pwr, fp, &term);
                    if (st == OTI_OK){ st = doti_sum_oo_to(&acc, &term, &acc); }
                    if (st != OTI_OK){ goto cleanup; }
                }
                for (p = 2; p <= act; p++){
                    st = doti_trunc_mul_oo_to(&pwr, du, trc_out, &pwr);
                    if (st != OTI_OK){ goto cleanup; }
                    fp = f->p_im[doti_im_index(kf, p, u)];
                    if (fp != 0.0){
                        st = doti_mul_or_to(&pwr, fp, &term);
                        if (st == OTI_OK){ st = doti_sum_oo_to(&acc, &term, &acc); }
                        if (st != OTI_OK){ goto cleanup; }
                    }
                }
            }
        }
    }
    st = doti_copy_to(&acc, res);
cleanup:
    doti_free(&acc);
    doti_free(&pwr);
    doti_free(&term);
    return st;
}
