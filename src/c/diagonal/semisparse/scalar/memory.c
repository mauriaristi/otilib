// Diagonal semi-sparse scalar: TLS workspace, lifecycle, reserve, and basis insertion.
// Unity-included from src/c/diagonal.c; file-static prefix: dgsm_.

static _Thread_local sshelp_ws_t* dgsm_tls_wsp;
static _Thread_local sshelp_ws_t  dgsm_tls_ws;
static pthread_once_t             dgsm_ws_once = PTHREAD_ONCE_INIT;
static pthread_key_t              dgsm_ws_key;
static int                        dgsm_ws_key_ok;


// *******************************************************************************************************
static void dgsm_ws_destroy(void* p_ws){
    sshelp_ws_free((sshelp_ws_t*)p_ws);
    free(p_ws);
}

static void dgsm_ws_key_create(void){
    dgsm_ws_key_ok = (pthread_key_create(&dgsm_ws_key, dgsm_ws_destroy) == 0);
}

static sshelp_ws_t* dgsm_ws_register(void){
    sshelp_ws_t* p_ws = (sshelp_ws_t*)calloc(1, sizeof(sshelp_ws_t));

    (void)pthread_once(&dgsm_ws_once, dgsm_ws_key_create);

    if (p_ws == NULL || !dgsm_ws_key_ok || pthread_setspecific(dgsm_ws_key, p_ws) != 0){
        free(p_ws);
        p_ws = &dgsm_tls_ws;
    }

    dgsm_tls_wsp = p_ws;
    return p_ws;
}

static int dgsm_ws_need(sshelp_ws_t* ws, size_t ncoef, size_t nmap, size_t nbases){
    if (sshelp_ws_reserve(ws, ncoef, nmap, nbases) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }
    return OTI_OK;
}

static dssotinum_t dgsm_nan(void){
    dssotinum_t num = dssoti_init();
    num.re = NAN;
    return num;
}

static int dgsm_check_sorted_bases(const bases_t* bases, bases_t k){
    bases_t i;

    if (k == 0){
        return OTI_OK;
    }
    if (bases == NULL || bases[0] == 0){
        return OTI_ERR_ARGUMENT;
    }
    for (i = 1; i < k; i++){
        if (bases[i] <= bases[i - 1]){
            return OTI_ERR_ARGUMENT;
        }
    }
    return OTI_OK;
}

static void dgsm_trim_act_order(dssotinum_t* num){
    ord_t p;
    bases_t k = num->nbases;

    if (k == 0 || num->act_order == 0){
        num->act_order = 0;
        return;
    }
    if (num->act_order > num->trc_order){
        num->act_order = num->trc_order;
    }
    for (p = num->act_order; p >= 1; p--){
        const coeff_t* row = num->p_im + (size_t)(p - 1u) * (size_t)k;
        bases_t u;
        for (u = 0; u < k; u++){
            if (row[u] != 0.0){
                num->act_order = p;
                return;
            }
        }
    }
    num->act_order = 0;
}

// Re-indexes order-major p_im from (k_old) to (k_new) in place when p_pos[u] is the new column
// for old column u (works backward from order trc down to 1 so source never gets overwritten).
static void dgsm_expand_in_place(coeff_t* p_im, bases_t k_old, bases_t k_new, ord_t act,
                                 const bases_t* p_pos){
    ord_t p;

    for (p = act; p >= 1; p--){
        coeff_t* dst = p_im + (size_t)(p - 1u) * (size_t)k_new;
        const coeff_t* src = p_im + (size_t)(p - 1u) * (size_t)k_old;
        bases_t u;

        if (sshelp_is_leading(p_pos, k_old)){
            if (k_old > 0){
                memmove(dst, src, (size_t)k_old * sizeof(coeff_t));
            }
            memset(dst + k_old, 0, (size_t)(k_new - k_old) * sizeof(coeff_t));
        } else {
            bases_t write_pos = k_new;
            for (u = k_old; u > 0; u--){
                bases_t tgt = p_pos[u - 1u];
                while (write_pos > tgt + 1u){
                    dst[--write_pos] = 0.0;
                }
                dst[tgt] = src[u - 1u];
                write_pos = tgt;
            }
            while (write_pos > 0){
                dst[--write_pos] = 0.0;
            }
        }
    }
}

static int dgsm_set_layout(dssotinum_t* res, const bases_t* bases, bases_t k, ord_t trc){
    int st;
    size_t nimag = 0;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    st = dgsm_check_sorted_bases(bases, k);
    if (st != OTI_OK){
        return st;
    }
    st = dssoti_nimag_checked(k, trc, &nimag);
    if (st != OTI_OK){
        return st;
    }

    if (res->flag == 0){
        return OTI_ERR_BUSY;
    }
    if (k > res->cap_bases || trc > res->trc_order){
        st = dssoti_reserve(res, k, trc);
        if (st != OTI_OK){
            return st;
        }
    }
    if (k > 0 && bases != res->p_bases){
        memmove(res->p_bases, bases, (size_t)k * sizeof(bases_t));
    }
    res->nbases    = k;
    res->trc_order = trc;
    return OTI_OK;
}

// -------------------------------------------------------------------------------------------------------
// -------------------------------------     PUBLIC FUNCTIONS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

sshelp_ws_t* dssoti_ws(void){
    return (dgsm_tls_wsp != NULL) ? dgsm_tls_wsp : dgsm_ws_register();
}

void dssoti_ws_release(void){
    sshelp_ws_free((dgsm_tls_wsp != NULL) ? dgsm_tls_wsp : &dgsm_tls_ws);
}

dssotinum_t dssoti_init(void){
    dssotinum_t num;

    num.re        = 0.0;
    num.p_im      = NULL;
    num.p_bases   = NULL;
    num.nbases    = 0;
    num.cap_bases = 0;
    num.act_order = 0;
    num.trc_order = 0;
    num.flag      = 1;

    return num;
}

int dssoti_create_empty_to(const bases_t* bases, bases_t k, ord_t trc_order, dssotinum_t* res){
    dssotinum_t num = dssoti_init();
    size_t nimag = 0;
    int st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    st = dgsm_check_sorted_bases(bases, k);
    if (st != OTI_OK){
        return st;
    }
    st = dssoti_nimag_checked(k, trc_order, &nimag);
    if (st != OTI_OK){
        return st;
    }

    num.trc_order = trc_order;
    if (k > 0){
        num.p_bases = (bases_t*)malloc((size_t)k * sizeof(bases_t));
        num.p_im    = (nimag > 0) ? (coeff_t*)calloc(nimag, sizeof(coeff_t)) : NULL;
        if (num.p_bases == NULL || (nimag > 0 && num.p_im == NULL)){
            free(num.p_bases);
            free(num.p_im);
            return OTI_ERR_MEMORY;
        }
        memcpy(num.p_bases, bases, (size_t)k * sizeof(bases_t));
        num.nbases    = k;
        num.cap_bases = k;
    }

    if (res->flag == 0){
        dssoti_free(&num);
        return OTI_ERR_BUSY;
    }
    dssoti_free(res);
    *res = num;
    return OTI_OK;
}

dssotinum_t dssoti_create_empty(const bases_t* bases, bases_t k, ord_t trc_order){
    dssotinum_t num = dssoti_init();
    if (dssoti_create_empty_to(bases, k, trc_order, &num) != OTI_OK){
        return dgsm_nan();
    }
    return num;
}

dssotinum_t dssoti_create_r(coeff_t re, ord_t trc_order){
    dssotinum_t num;

    if (trc_order > _MAXORDER_OTI){
        return dgsm_nan();
    }
    num           = dssoti_init();
    num.re        = re;
    num.trc_order = trc_order;
    return num;
}

int dssoti_e_base_to(bases_t base, ord_t order, ord_t trc_order, dssotinum_t* res){
    ord_t trc = (trc_order > order) ? trc_order : order;
    size_t nimag = 0;
    int st;

    if (res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (order == 0){
        st = dgsm_set_layout(res, NULL, 0, trc);
        if (st != OTI_OK){
            return st;
        }
        dssoti_set_r(1.0, res);
        res->trc_order = trc;
        return OTI_OK;
    }
    if (base == 0){
        return OTI_ERR_INDEX;
    }

    st = dgsm_set_layout(res, &base, 1, trc);
    if (st != OTI_OK){
        return st;
    }
    st = dssoti_nimag_checked(1, trc, &nimag);
    if (st != OTI_OK){
        return st;
    }
    res->re = 0.0;
    memset(res->p_im, 0, nimag * sizeof(coeff_t));
    res->p_im[dssoti_im_index(1, order, 0)] = 1.0;
    res->act_order = order;
    return OTI_OK;
}

dssotinum_t dssoti_e_base(bases_t base, ord_t order, ord_t trc_order){
    dssotinum_t num = dssoti_init();
    if (dssoti_e_base_to(base, order, trc_order, &num) != OTI_OK){
        return dgsm_nan();
    }
    return num;
}

int dssoti_e_to(imdir_t idx, ord_t order, ord_t trc_order, dssotinum_t* res){
    bases_t base = 0;

    if (order == 0){
        return dssoti_e_base_to(0, 0, trc_order, res);
    }
    if (!dssoti_global_to_pure_base(idx, order, &base)){
        return OTI_ERR_INDEX;
    }
    return dssoti_e_base_to(base, order, trc_order, res);
}

dssotinum_t dssoti_e(imdir_t idx, ord_t order, ord_t trc_order){
    dssotinum_t num = dssoti_init();
    if (dssoti_e_to(idx, order, trc_order, &num) != OTI_OK){
        return dgsm_nan();
    }
    return num;
}

int dssoti_reserve(dssotinum_t* num, bases_t cap, ord_t trc_order){
    bases_t new_cap;
    ord_t new_trc;
    size_t nimag = 0, nused_old = 0, nused_new = 0;
    coeff_t* p_im;
    bases_t* p_bases;
    int st;

    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (cap <= num->cap_bases && trc_order <= num->trc_order){
        return OTI_OK;
    }
    if (num->flag == 0){
        return OTI_ERR_BUSY;
    }

    new_cap = (cap > num->cap_bases) ? cap : num->cap_bases;
    new_trc = (trc_order > num->trc_order) ? trc_order : num->trc_order;
    st = dssoti_nimag_checked(new_cap, new_trc, &nimag);
    if (st != OTI_OK){
        return st;
    }

    if (new_cap > 0){
        p_im = (nimag > 0) ? (coeff_t*)realloc(num->p_im, nimag * sizeof(coeff_t)) : num->p_im;
        if (nimag > 0 && p_im == NULL){
            return OTI_ERR_MEMORY;
        }
        num->p_im = p_im;

        p_bases = (bases_t*)realloc(num->p_bases, (size_t)new_cap * sizeof(bases_t));
        if (p_bases == NULL){
            return OTI_ERR_MEMORY;
        }
        num->p_bases = p_bases;
    }

    nused_old = (size_t)num->nbases * (size_t)num->trc_order;
    nused_new = (size_t)num->nbases * (size_t)new_trc;
    if (nused_new > nused_old){
        memset(num->p_im + nused_old, 0, (nused_new - nused_old) * sizeof(coeff_t));
    }

    num->cap_bases = new_cap;
    num->trc_order = new_trc;
    return OTI_OK;
}

void dssoti_free(dssotinum_t* num){
    if (num == NULL){
        return;
    }
    if (num->flag != 0){
        free(num->p_im);
        free(num->p_bases);
    }
    *num = dssoti_init();
}

int dssoti_copy_to(const dssotinum_t* num, dssotinum_t* res){
    size_t nimag = 0;
    int st;

    if (num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (num == res){
        return OTI_OK;
    }
    st = dssoti_reserve(res, num->nbases, num->trc_order);
    if (st != OTI_OK){
        return st;
    }
    if (num->nbases > 0 && num->trc_order > 0){
        nimag = (size_t)num->nbases * (size_t)num->trc_order;
        memcpy(res->p_im, num->p_im, nimag * sizeof(coeff_t));
    }
    if (num->nbases > 0 && num->p_bases != NULL){
        memcpy(res->p_bases, num->p_bases, (size_t)num->nbases * sizeof(bases_t));
    }
    res->re        = num->re;
    res->nbases    = num->nbases;
    res->act_order = num->act_order;
    res->trc_order = num->trc_order;
    return OTI_OK;
}

dssotinum_t dssoti_copy(const dssotinum_t* num){
    dssotinum_t res = dssoti_init();
    if (dssoti_copy_to(num, &res) != OTI_OK){
        dssoti_free(&res);
        return dgsm_nan();
    }
    return res;
}

int dssoti_add_bases(const bases_t* bases, bases_t k, dssotinum_t* num){
    sshelp_ws_t* ws;
    bases_t *p_union, *p_pos, nu, kold;
    size_t nb, nimag_old, nimag_new;
    int st;

    if (num == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (k == 0){
        return OTI_OK;
    }
    st = dgsm_check_sorted_bases(bases, k);
    if (st != OTI_OK){
        return st;
    }
    if (num->flag == 0){
        return OTI_ERR_BUSY;
    }

    kold = num->nbases;
    nb   = (size_t)kold + (size_t)k;
    ws   = dssoti_ws();
    st   = dgsm_ws_need(ws, 0, 0, 2u * nb);
    if (st != OTI_OK){
        return st;
    }
    p_union = ws->p_bases;
    p_pos   = ws->p_bases + nb;

    nu = sshelp_union_bases(num->p_bases, kold, bases, k, p_union, p_pos, NULL);
    if (nu == kold){
        return OTI_OK;
    }

    st = dssoti_reserve(num, nu, num->trc_order);
    if (st != OTI_OK){
        return st;
    }

    nimag_old = (size_t)kold * (size_t)num->trc_order;
    nimag_new = (size_t)nu   * (size_t)num->trc_order;

    if (num->act_order > 0 && num->trc_order > 0){
        dgsm_expand_in_place(num->p_im, kold, nu, num->act_order, p_pos);
        if ((size_t)num->act_order < (size_t)num->trc_order){
            size_t act_elems = (size_t)nu * (size_t)num->act_order;
            memset(num->p_im + act_elems, 0, (nimag_new - act_elems) * sizeof(coeff_t));
        }
    } else if (nimag_new > nimag_old){
        memset(num->p_im, 0, nimag_new * sizeof(coeff_t));
    }

    memcpy(num->p_bases, p_union, (size_t)nu * sizeof(bases_t));
    num->nbases = nu;
    return OTI_OK;
}

void dssoti_set_r(coeff_t val, dssotinum_t* num){
    if (num == NULL){
        return;
    }
    num->re        = val;
    num->nbases    = 0;
    num->act_order = 0;
}
