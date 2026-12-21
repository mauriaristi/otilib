// Diagonal semi-sparse scalar utilities: order/deriv extraction, truncated mul.
// Unity-included from src/c/diagonal.c; file-static prefix: dgsu_.

int dssoti_get_order_im(const dssotinum_t* num, ord_t p, coeff_t* out){
    if (num == NULL || out == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (p == 0){
        out[0] = num->re;
        return OTI_OK;
    }
    if (num->nbases == 0){
        return OTI_OK;
    }
    if (p > num->act_order || p > num->trc_order){
        memset(out, 0, (size_t)num->nbases * sizeof(coeff_t));
        return OTI_OK;
    }
    memcpy(out, num->p_im + (size_t)(p - 1u) * (size_t)num->nbases,
           (size_t)num->nbases * sizeof(coeff_t));
    return OTI_OK;
}

int dssoti_get_order_deriv(const dssotinum_t* num, ord_t p, coeff_t* out){
    int st = dssoti_get_order_im(num, p, out);
    if (st != OTI_OK){
        return st;
    }
    if (p >= 2 && num->nbases > 0 && p <= num->act_order){
        coeff_t fact = 1.0;
        ord_t i;
        bases_t u;
        for (i = 2; i <= p; i++){ fact *= (coeff_t)i; }
        for (u = 0; u < num->nbases; u++){ out[u] *= fact; }
    }
    return OTI_OK;
}

int dssoti_extract_im_to(const dssotinum_t* num, ord_t p, dssotinum_t* res){
    size_t nimag = 0;
    int st;

    if (num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (p == 0){
        st = dgsm_set_layout(res, num->p_bases, num->nbases, num->trc_order);
        if (st != OTI_OK){ return st; }
        st = dssoti_nimag_checked(num->nbases, num->trc_order, &nimag);
        if (st != OTI_OK){ return st; }
        if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }
        res->re        = num->re;
        res->act_order = 0;
        return OTI_OK;
    }
    st = dssoti_copy_to(num, res);
    if (st != OTI_OK){ return st; }
    st = dssoti_nimag_checked(res->nbases, res->trc_order, &nimag);
    if (st != OTI_OK){ return st; }
    res->re = 0.0;
    if (res->nbases == 0 || p > res->act_order || p > res->trc_order){
        if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }
        res->act_order = 0;
        return OTI_OK;
    }
    {
        size_t keep_off = (size_t)(p - 1u) * (size_t)res->nbases;
        size_t keep_end = keep_off + (size_t)res->nbases;
        if (keep_off > 0){
            memset(res->p_im, 0, keep_off * sizeof(coeff_t));
        }
        if (nimag > keep_end){
            memset(res->p_im + keep_end, 0, (nimag - keep_end) * sizeof(coeff_t));
        }
        res->act_order = p;
        dgsm_trim_act_order(res);
    }
    return OTI_OK;
}

int dssoti_extract_deriv_to(const dssotinum_t* num, ord_t p, dssotinum_t* res){
    int st = dssoti_extract_im_to(num, p, res);
    if (st != OTI_OK){
        return st;
    }
    if (p >= 2 && res->act_order == p && res->nbases > 0){
        coeff_t fact = 1.0;
        ord_t i;
        bases_t u;
        coeff_t* row = res->p_im + (size_t)(p - 1u) * (size_t)res->nbases;
        for (i = 2; i <= p; i++){ fact *= (coeff_t)i; }
        for (u = 0; u < res->nbases; u++){ row[u] *= fact; }
    }
    return OTI_OK;
}

int dssoti_truncate_im_to(const dssotinum_t* num, ord_t max_ord, dssotinum_t* res){
    int st;
    size_t nimag = 0, keep;

    if (num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    st = dssoti_copy_to(num, res);
    if (st != OTI_OK){ return st; }
    if (max_ord >= res->act_order){
        return OTI_OK;
    }
    st = dssoti_nimag_checked(res->nbases, res->trc_order, &nimag);
    if (st != OTI_OK){ return st; }
    keep = (size_t)res->nbases * (size_t)max_ord;
    if (nimag > keep){
        memset(res->p_im + keep, 0, (nimag - keep) * sizeof(coeff_t));
    }
    res->act_order = max_ord;
    dgsm_trim_act_order(res);
    return OTI_OK;
}

int dssoti_trunc_mul_oo_to(const dssotinum_t* a, const dssotinum_t* b, ord_t trc_out,
                           dssotinum_t* res){
    return dgsa_mul_oo_trunc_to(a, b, trc_out, res);
}
