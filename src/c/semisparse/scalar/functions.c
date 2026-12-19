// Semi-sparse scalar: Taylor series evaluation and elementary functions.


// *******************************************************************************************************
int ssoti_feval_to(const coeff_t* derivs, const ssotinum_t* num, ssotinum_t* res, dhelpl_t dhl){

    sshelp_ws_t* ws = ssoti_ws();
    bases_t k = num->nbases;
    ord_t trc = num->trc_order, act = num->act_order, i, lo, hi;
    ndir_t n, nimag = 0;
    coeff_t *P, *Q, *R, *tmp, factor = 1.0, c;
    int st = ssoti_nimag_checked(k, trc, &nimag);

    if (st != OTI_OK){
        return st;
    }

    // No imaginary part: f(num) is real.
    if (k == 0 || act == 0 || trc == 0){

        st = ssoti_copy_to(num, res);

        if (st != OTI_OK){
            return st;
        }

        res->re        = derivs[0];
        res->act_order = 0;

        if (res->nbases > 0){
            memset(res->p_im, 0, nimag * sizeof(coeff_t));
        }

        return OTI_OK;

    }

    st = ssoti_ws_need(ws, 3 * (size_t)nimag, 0, 0);

    if (st != OTI_OK){
        return st;
    }

    R = ws->p_coef;
    P = R + nimag;
    Q = P + nimag;

    for (n = 0; n < nimag; n++){

        P[n] = num->p_im[n];
        R[n] = derivs[1] * P[n];

    }

    for (i = 2; i <= trc; i++){

        factor *= i;
        c       = derivs[i] / factor;
        lo      = i - 1;
        hi      = ((unsigned)(i - 1) * act < trc) ? (ord_t)((i - 1) * act) : trc;

        memset(Q, 0, nimag * sizeof(coeff_t));
        st = ssoti_kernel_mul_acc(P, lo, hi, num->p_im, 1, act, k, trc, Q, dhl);

        if (st != OTI_OK){
            return st;
        }

        for (n = sshelp_order_offset(k, i); n < nimag; n++){
            R[n] += c * Q[n];
        }

        tmp = P;
        P   = Q;
        Q   = tmp;

    }

    st = ssoti_reserve(res, k, trc);

    if (st != OTI_OK){
        return st;
    }

    if (res != num){
        memcpy(res->p_bases, num->p_bases, (size_t)k * sizeof(bases_t));
    }

    memcpy(res->p_im, R, nimag * sizeof(coeff_t));

    res->re        = derivs[0];
    res->nbases    = k;
    res->trc_order = trc;
    res->act_order = trc;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
ssotinum_t ssoti_feval(const coeff_t* derivs, const ssotinum_t* num, dhelpl_t dhl){
    ssotinum_t res = ssoti_init();
    if (ssoti_feval_to(derivs, num, &res, dhl) != OTI_OK){ ssoti_free(&res); return ssoti_nan(); }
    return res;
}

#define SSOTI_DEF_UNARY(name)                                                                            \
ssotinum_t ssoti_##name(const ssotinum_t* num, dhelpl_t dhl){                                            \
    ssotinum_t res = ssoti_init();                                                                       \
    if (ssoti_##name##_to(num, &res, dhl) != OTI_OK){ ssoti_free(&res); return ssoti_nan(); }            \
    return res;                                                                                          \
}                                                                                                        \
int ssoti_##name##_to(const ssotinum_t* num, ssotinum_t* res, dhelpl_t dhl){                             \
    coeff_t derivs[_MAXORDER_OTI + 1];                                                                   \
    der_r_##name(num->re, num->trc_order, derivs);                                                       \
    return ssoti_feval_to(derivs, num, res, dhl);                                                        \
}

SSOTI_DEF_UNARY(exp)
SSOTI_DEF_UNARY(log)
SSOTI_DEF_UNARY(log10)
SSOTI_DEF_UNARY(sqrt)
SSOTI_DEF_UNARY(sin)
SSOTI_DEF_UNARY(cos)
SSOTI_DEF_UNARY(tan)
SSOTI_DEF_UNARY(asin)
SSOTI_DEF_UNARY(acos)
SSOTI_DEF_UNARY(atan)
SSOTI_DEF_UNARY(sinh)
SSOTI_DEF_UNARY(cosh)
SSOTI_DEF_UNARY(tanh)
SSOTI_DEF_UNARY(asinh)
SSOTI_DEF_UNARY(acosh)
SSOTI_DEF_UNARY(atanh)
SSOTI_DEF_UNARY(erf)

#undef SSOTI_DEF_UNARY

ssotinum_t ssoti_cbrt(const ssotinum_t* num, dhelpl_t dhl){
    ssotinum_t res = ssoti_init();
    if (ssoti_cbrt_to(num, &res, dhl) != OTI_OK){ ssoti_free(&res); return ssoti_nan(); }
    return res;
}
int ssoti_cbrt_to(const ssotinum_t* num, ssotinum_t* res, dhelpl_t dhl){
    return ssoti_pow_to(num, 1.0 / 3.0, res, dhl);
}
ssotinum_t ssoti_pow(const ssotinum_t* num, coeff_t e, dhelpl_t dhl){
    ssotinum_t res = ssoti_init();
    if (ssoti_pow_to(num, e, &res, dhl) != OTI_OK){ ssoti_free(&res); return ssoti_nan(); }
    return res;
}
int ssoti_pow_to(const ssotinum_t* num, coeff_t e, ssotinum_t* res, dhelpl_t dhl){
    coeff_t derivs[_MAXORDER_OTI + 1];
    der_r_pow(num->re, e, num->trc_order, derivs);
    return ssoti_feval_to(derivs, num, res, dhl);
}
ssotinum_t ssoti_logb(const ssotinum_t* num, coeff_t base, dhelpl_t dhl){
    ssotinum_t res = ssoti_init();
    if (ssoti_logb_to(num, base, &res, dhl) != OTI_OK){ ssoti_free(&res); return ssoti_nan(); }
    return res;
}
int ssoti_logb_to(const ssotinum_t* num, coeff_t base, ssotinum_t* res, dhelpl_t dhl){
    coeff_t derivs[_MAXORDER_OTI + 1];
    der_r_logb(num->re, base, num->trc_order, derivs);
    return ssoti_feval_to(derivs, num, res, dhl);
}
