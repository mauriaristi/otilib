// Real Gauss scalar (fednum_t) math functions and integration over ndarr_t.

#define RFNS_DEF_UNARY(name, expr)                                                                  \
    fednum_t fednum_##name(fednum_t* num){                                                          \
        fednum_t res = fednum_empty_like(num);                                                      \
        fednum_##name##_to(num, &res);                                                              \
        return res;                                                                                 \
    }                                                                                               \
    void fednum_##name##_to(fednum_t* num, fednum_t* res){                                          \
        int64_t        nip, i, xs, rs;                                                              \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfns_same_nip(num, res) || !rfns_writable(res)){ return; }                             \
        nip = (int64_t)fednum_nip(res);                                                             \
        if (nip == 0){ return; }                                                                    \
        if (nd_may_share_memory(&num->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fednum_t tmp = fednum_createEmpty((uint64_t)nip);                                       \
            if (fednum_data(&tmp) != NULL){                                                         \
                fednum_##name##_to(num, &tmp);                                                      \
                fednum_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fednum_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        xd = fednum_data(num);                                                                      \
        rd = fednum_data(res);                                                                      \
        if (xd == NULL || rd == NULL){ return; }                                                    \
        xs = num->nd.strides[0];                                                                    \
        rs = res->nd.strides[0];                                                                    \
        for (i = 0; i < nip; i++){                                                                  \
            coeff_t x = xd[i * xs];                                                                 \
            rd[i * rs] = (expr);                                                                    \
        }                                                                                           \
    }

RFNS_DEF_UNARY(erf,   erf(x))
RFNS_DEF_UNARY(atanh, atanh(x))
RFNS_DEF_UNARY(asinh, asinh(x))
RFNS_DEF_UNARY(acosh, acosh(x))
RFNS_DEF_UNARY(tanh,  tanh(x))
RFNS_DEF_UNARY(cosh,  cosh(x))
RFNS_DEF_UNARY(sinh,  sinh(x))
RFNS_DEF_UNARY(asin,  asin(x))
RFNS_DEF_UNARY(acos,  acos(x))
RFNS_DEF_UNARY(atan,  atan(x))
RFNS_DEF_UNARY(tan,   tan(x))
RFNS_DEF_UNARY(cos,   cos(x))
RFNS_DEF_UNARY(sin,   sin(x))
RFNS_DEF_UNARY(log,   log(x))
RFNS_DEF_UNARY(exp,   exp(x))
RFNS_DEF_UNARY(cbrt,  cbrt(x))
RFNS_DEF_UNARY(sqrt,  sqrt(x))

#undef RFNS_DEF_UNARY

// ****************************************************************************************************
fednum_t fednum_logb(fednum_t* num, double base){

    fednum_t res = fednum_empty_like(num);

    fednum_logb_to(num, base, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_logb_to(fednum_t* num, double base, fednum_t* res){

    int64_t        nip, i, xs, rs;
    const coeff_t* xd;
    coeff_t*       rd;
    coeff_t        lbase = log(base);

    if (!rfns_same_nip(num, res) || !rfns_writable(res)){
        return;
    }

    nip = (int64_t)fednum_nip(res);
    if (nip == 0){
        return;
    }

    if (nd_may_share_memory(&num->nd, &res->nd) == ND_SHARE_MAYBE){
        fednum_t tmp = fednum_createEmpty((uint64_t)nip);
        if (fednum_data(&tmp) != NULL){
            fednum_logb_to(num, base, &tmp);
            fednum_copy_to(&tmp, res);
        }
        fednum_free(&tmp);
        return;
    }

    xd = fednum_data(num);
    rd = fednum_data(res);
    if (xd == NULL || rd == NULL){
        return;
    }

    xs = num->nd.strides[0];
    rs = res->nd.strides[0];

    for (i = 0; i < nip; i++){

        rd[i * rs] = log(xd[i * xs]) / lbase;

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fednum_log10(fednum_t* num){

    fednum_t res = fednum_empty_like(num);

    fednum_log10_to(num, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_log10_to(fednum_t* num, fednum_t* res){

    int64_t        nip, i, xs, rs;
    const coeff_t* xd;
    coeff_t*       rd;
    coeff_t        lbase = log(10.0);

    if (!rfns_same_nip(num, res) || !rfns_writable(res)){
        return;
    }

    nip = (int64_t)fednum_nip(res);
    if (nip == 0){
        return;
    }

    if (nd_may_share_memory(&num->nd, &res->nd) == ND_SHARE_MAYBE){
        fednum_t tmp = fednum_createEmpty((uint64_t)nip);
        if (fednum_data(&tmp) != NULL){
            fednum_log10_to(num, &tmp);
            fednum_copy_to(&tmp, res);
        }
        fednum_free(&tmp);
        return;
    }

    xd = fednum_data(num);
    rd = fednum_data(res);
    if (xd == NULL || rd == NULL){
        return;
    }

    xs = num->nd.strides[0];
    rs = res->nd.strides[0];

    for (i = 0; i < nip; i++){

        rd[i * rs] = log(xd[i * xs]) / lbase;

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fednum_pow(fednum_t* num, double e){

    fednum_t res = fednum_empty_like(num);

    fednum_pow_to(num, e, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_pow_to(fednum_t* num, double e, fednum_t* res){

    int64_t        nip, i, xs, rs;
    const coeff_t* xd;
    coeff_t*       rd;

    if (!rfns_same_nip(num, res) || !rfns_writable(res)){
        return;
    }

    nip = (int64_t)fednum_nip(res);
    if (nip == 0){
        return;
    }

    if (nd_may_share_memory(&num->nd, &res->nd) == ND_SHARE_MAYBE){
        fednum_t tmp = fednum_createEmpty((uint64_t)nip);
        if (fednum_data(&tmp) != NULL){
            fednum_pow_to(num, e, &tmp);
            fednum_copy_to(&tmp, res);
        }
        fednum_free(&tmp);
        return;
    }

    xd = fednum_data(num);
    rd = fednum_data(res);
    if (xd == NULL || rd == NULL){
        return;
    }

    xs = num->nd.strides[0];
    rs = res->nd.strides[0];

    for (i = 0; i < nip; i++){

        rd[i * rs] = pow(xd[i * xs], e);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
coeff_t fednum_integrate_r(coeff_t num, fednum_t* w){

    coeff_t res = 0.0;

    fednum_integrate_r_to(num, w, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_integrate_r_to(coeff_t num, fednum_t* w, coeff_t* res){

    int64_t        nip, i, ws;
    const coeff_t* wd;
    coeff_t        tmp = 0.0;

    if (res == NULL){
        return;
    }

    if (w == NULL){
        *res = 0.0;
        return;
    }

    nip = (int64_t)fednum_nip(w);
    if (nip == 0){
        *res = 0.0;
        return;
    }

    wd = fednum_data(w);
    if (wd == NULL){
        *res = 0.0;
        return;
    }

    ws = w->nd.strides[0];

    for (i = 0; i < nip; i++){

        tmp += wd[i * ws];

    }

    *res = num * tmp;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
coeff_t fednum_integrate_f(fednum_t* num, fednum_t* w){

    coeff_t res = 0.0;

    fednum_integrate_to(num, w, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_integrate_f_to(fednum_t* num, fednum_t* w, coeff_t* res){

    fednum_integrate_to(num, w, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
coeff_t fednum_integrate(fednum_t* num, fednum_t* w){

    coeff_t res = 0.0;

    fednum_integrate_to(num, w, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_integrate_to(fednum_t* num, fednum_t* w, coeff_t* res){

    int64_t        nip, i, ns, ws;
    const coeff_t* nd;
    const coeff_t* wd;
    coeff_t        tmp = 0.0;

    if (res == NULL){
        return;
    }

    if (!rfns_same_nip(num, w)){
        *res = NAN;
        return;
    }

    nip = (int64_t)fednum_nip(num);
    if (nip == 0){
        *res = 0.0;
        return;
    }

    nd = fednum_data(num);
    wd = fednum_data(w);
    if (nd == NULL || wd == NULL){
        *res = 0.0;
        return;
    }

    ns = num->nd.strides[0];
    ws = w->nd.strides[0];

    for (i = 0; i < nip; i++){

        tmp += wd[i * ws] * nd[i * ns];

    }

    *res = tmp;

}
// ----------------------------------------------------------------------------------------------------
