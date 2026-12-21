// Diagonal semi-sparse scalar elementary functions (table-free, zero dhelpl_t).
// Implements the Phase 0b hybrid dispatch rule:
//   - act_order == 1: Method B (1-D Taylor ODE recurrence + O(k*m) power chain).
//   - act_order >= 2, 1- & 2-step ODEs: Method A (Order-Major direct ODE with act_order clipping).
//   - act_order >= 2, 3-step ODEs (asin, acos, asinh, acosh): Method B if act==2 || trc<=6, else A.
//   - erf: 1-D Taylor recurrence + feval_taylor (valid up to _MAXORDER_OTI).
// Unity-included from src/c/diagonal.c; file-static prefix: dgsf_.

#define DGSF_LN10        2.302585092994045684017991454684364208
#define DGSF_INV_LN10    0.434294481903251827651128918916605082
#define DGSF_TWO_SQRT_PI 1.128379167095512573896158903121545172 /* 2 / sqrt(pi) */

// -------------------------------------------------------------------------------------------------------
// -------------------------     1-D TAYLOR COEFFICIENT GENERATORS     -----------------------------------
// ---------------------   c[p] = f^(p)(x0) / p!, valid for 0 <= p <= _MAXORDER_OTI   --------------------
// -------------------------------------------------------------------------------------------------------

static void dgsf_taylor1d_exp(coeff_t x0, ord_t m, coeff_t* c){
    coeff_t v = exp(x0);
    ord_t p;
    c[0] = v;
    for (p = 1; p <= m; p++){
        v /= (coeff_t)p;
        c[p] = v;
    }
}

static void dgsf_taylor1d_log(coeff_t x0, ord_t m, coeff_t* c){
    coeff_t inv, pw;
    ord_t p;
    c[0] = log(x0);
    if (m == 0){ return; }
    inv = 1.0 / x0;
    pw  = inv;
    for (p = 1; p <= m; p++){
        c[p] = ((p & 1u) ? 1.0 : -1.0) * pw / (coeff_t)p;
        pw *= inv;
    }
}

static void dgsf_taylor1d_sqrt(coeff_t x0, ord_t m, coeff_t* c){
    coeff_t r0 = sqrt(x0), inv_2r0;
    ord_t p, j;
    c[0] = r0;
    if (m == 0){ return; }
    inv_2r0 = 0.5 / r0;
    c[1] = inv_2r0;
    for (p = 2; p <= m; p++){
        coeff_t s = 0.0;
        for (j = 1; j < p; j++){ s += c[j] * c[p - j]; }
        c[p] = -s * inv_2r0;
    }
}

static void dgsf_taylor1d_cbrt(coeff_t x0, ord_t m, coeff_t* c){
    coeff_t s[_MAXORDER_OTI + 1];
    coeff_t r0 = cbrt(x0), s0 = r0 * r0, inv_3s0;
    ord_t p, j;
    c[0] = r0;
    s[0] = s0;
    if (m == 0){ return; }
    inv_3s0 = 1.0 / (3.0 * s0);
    c[1] = inv_3s0;
    s[1] = 2.0 * r0 * c[1];
    for (p = 2; p <= m; p++){
        coeff_t acc = 0.0;
        for (j = 1; j < p; j++){ acc += (coeff_t)j * c[j] * s[p - j]; }
        c[p] = -(acc / (coeff_t)p) / s0;
        if (p < m){
            coeff_t sq = 0.0;
            for (j = 0; j <= p; j++){ sq += c[j] * c[p - j]; }
            s[p] = sq;
        }
    }
}

static void dgsf_taylor1d_pow(coeff_t x0, coeff_t e, ord_t m, coeff_t* c){
    if (x0 == 0.0 && e >= 0.0 && floor(e) == e){
        ord_t p;
        for (p = 0; p <= m; p++){ c[p] = 0.0; }
        if (e <= (coeff_t)m){ c[(ord_t)e] = 1.0; }
        return;
    }
    coeff_t v = pow(x0, e), inv_x0 = 1.0 / x0, alpha = e;
    ord_t p;
    c[0] = v;
    for (p = 1; p <= m; p++){
        v *= alpha * inv_x0 / (coeff_t)p;
        c[p] = v;
        alpha -= 1.0;
    }
}

static void dgsf_taylor1d_sincos(coeff_t x0, ord_t m, coeff_t* cs, coeff_t* cc){
    coeff_t s = sin(x0), c = cos(x0), invf = 1.0;
    coeff_t ps[4], pc[4];
    ord_t p;
    ps[0] = s;  ps[1] = c;  ps[2] = -s; ps[3] = -c;
    pc[0] = c;  pc[1] = -s; pc[2] = -c; pc[3] = s;
    for (p = 0; p <= m; p++){
        if (p > 0){ invf /= (coeff_t)p; }
        if (cs != NULL){ cs[p] = ps[p & 3u] * invf; }
        if (cc != NULL){ cc[p] = pc[p & 3u] * invf; }
    }
}

static void dgsf_taylor1d_sinhcosh(coeff_t x0, ord_t m, coeff_t* cs, coeff_t* cc){
    coeff_t s = sinh(x0), c = cosh(x0), invf = 1.0;
    ord_t p;
    for (p = 0; p <= m; p++){
        if (p > 0){ invf /= (coeff_t)p; }
        if (cs != NULL){ cs[p] = ((p & 1u) ? c : s) * invf; }
        if (cc != NULL){ cc[p] = ((p & 1u) ? s : c) * invf; }
    }
}

static void dgsf_taylor1d_tan_tanh(coeff_t x0, ord_t m, int hyp, coeff_t* c){
    coeff_t w[_MAXORDER_OTI + 1];
    coeff_t q0 = hyp ? tanh(x0) : tan(x0);
    coeff_t sgn = hyp ? -1.0 : 1.0;
    ord_t p, j;
    c[0] = q0;
    w[0] = 1.0 + sgn * q0 * q0;
    for (p = 1; p <= m; p++){
        c[p] = w[p - 1] / (coeff_t)p;
        if (p < m){
            coeff_t acc = 0.0;
            for (j = 0; j <= p; j++){ acc += c[j] * c[p - j]; }
            w[p] = sgn * acc;
        }
    }
}

static void dgsf_taylor1d_atan_atanh(coeff_t x0, ord_t m, int hyp, coeff_t* c){
    coeff_t g[_MAXORDER_OTI + 1];
    coeff_t sgn = hyp ? -1.0 : 1.0;
    coeff_t g0 = 1.0 + sgn * x0 * x0;
    coeff_t inv_g0;
    ord_t p, j;
    c[0] = hyp ? atanh(x0) : atan(x0);
    if (m == 0){ return; }
    g[0] = g0;
    inv_g0 = 1.0 / g0;
    c[1] = inv_g0;
    if (m >= 1){ g[1] = 2.0 * sgn * x0; }
    if (m >= 2){ g[2] = sgn; }
    for (p = 3; p <= m; p++){ g[p] = 0.0; }
    for (p = 2; p <= m; p++){
        coeff_t acc = 0.0;
        for (j = 1; j < p; j++){ acc += (coeff_t)j * c[j] * g[p - j]; }
        c[p] = -(acc / (coeff_t)p) * inv_g0;
    }
}

// Unified 1-D Taylor generator for asin(0), acos(1), asinh(2), acosh(3).
static void dgsf_taylor1d_inv_sc(coeff_t x0, ord_t m, int kind, coeff_t* c){
    coeff_t g[_MAXORDER_OTI + 1];
    coeff_t sgn_v, sgn_r, v0, g0, inv_2g0, inv_g0;
    ord_t p, j;

    if (kind == 0){      /* asin:  g = sqrt(1 - x^2),  r' = +1/g */
        sgn_v = -1.0; sgn_r =  1.0; v0 = 1.0 - x0 * x0; c[0] = asin(x0);
    } else if (kind == 1){ /* acos:  g = sqrt(1 - x^2),  r' = -1/g */
        sgn_v = -1.0; sgn_r = -1.0; v0 = 1.0 - x0 * x0; c[0] = acos(x0);
    } else if (kind == 2){ /* asinh: g = sqrt(1 + x^2),  r' = +1/g */
        sgn_v =  1.0; sgn_r =  1.0; v0 = 1.0 + x0 * x0; c[0] = asinh(x0);
    } else {               /* acosh: g = sqrt(x^2 - 1),  r' = +1/g */
        sgn_v =  1.0; sgn_r =  1.0; v0 = x0 * x0 - 1.0; c[0] = acosh(x0);
    }
    if (m == 0){ return; }

    g0 = sqrt(v0);
    inv_2g0 = 0.5 / g0;
    inv_g0  = 1.0 / g0;
    g[0] = g0;
    for (p = 1; p <= m; p++){
        coeff_t vp = (p == 1u) ? (2.0 * sgn_v * x0) : (p == 2u) ? sgn_v : 0.0;
        coeff_t acc = 0.0;
        for (j = 1; j < p; j++){ acc += g[j] * g[p - j]; }
        g[p] = (vp - acc) * inv_2g0;
    }
    c[1] = sgn_r * inv_g0;
    for (p = 2; p <= m; p++){
        coeff_t acc = 0.0;
        for (j = 1; j < p; j++){ acc += (coeff_t)j * c[j] * g[p - j]; }
        c[p] = -(acc / (coeff_t)p) * inv_g0;
    }
}

// erf'(x) = (2/sqrt(pi)) * exp(-x^2): let e(t) = exp(-(x0 + t)^2).
// e'(t) = (-2*x0 - 2*t) * e(t) => p * e[p] = -2*x0*e[p-1] - 2*e[p-2].
static void dgsf_taylor1d_erf(coeff_t x0, ord_t m, coeff_t* c){
    coeff_t e0 = DGSF_TWO_SQRT_PI * exp(-x0 * x0);
    coeff_t e_prev2 = 0.0, e_prev1 = e0;
    ord_t p;

    c[0] = erf(x0);
    if (m == 0){ return; }
    c[1] = e0;
    for (p = 2; p <= m; p++){
        coeff_t ep = (-2.0 * x0 * e_prev1 - 2.0 * e_prev2) / (coeff_t)(p - 1u);
        c[p] = ep / (coeff_t)p;
        e_prev2 = e_prev1;
        e_prev1 = ep;
    }
}

// -------------------------------------------------------------------------------------------------------
// -------------------------     METHOD B: TRUNCATED-POWER feval_taylor     ------------------------------
// -------------------------------------------------------------------------------------------------------

int dssoti_feval_taylor_to(const coeff_t* taylor, const dssotinum_t* num, dssotinum_t* res){
    bases_t k;
    ord_t trc, act, i, p;
    size_t nimag = 0, nact;
    int alias, st;
    coeff_t *rim = NULL, *P = NULL, *Q = NULL, *tmp, *D = NULL;
    sshelp_ws_t* ws;

    if (taylor == NULL || num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    k   = num->nbases;
    trc = num->trc_order;
    act = (num->act_order < trc) ? num->act_order : trc;

    if (trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    if (k == 0 || act == 0 || trc == 0){
        st = dgsm_set_layout(res, num->p_bases, k, trc);
        if (st != OTI_OK){ return st; }
        st = dssoti_nimag_checked(k, trc, &nimag);
        if (st != OTI_OK){ return st; }
        if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }
        res->re        = taylor[0];
        res->act_order = 0;
        return OTI_OK;
    }

    st = dssoti_nimag_checked(k, trc, &nimag);
    if (st != OTI_OK){ return st; }

    alias = (res == num);
    ws    = dssoti_ws();

    /* Fast path: act_order == 1 -> O(k*m) power chain, zero inner convolution loop. */
    if (act == 1u){
        coeff_t* pw;
        coeff_t c1 = taylor[1];
        bases_t u;

        st = dgsm_ws_need(ws, (size_t)k + (alias ? (size_t)k : 0), 0, 0);
        if (st != OTI_OK){ return st; }
        pw = ws->p_coef;
        if (alias){
            D = pw + k;
            memcpy(D, num->p_im, (size_t)k * sizeof(coeff_t));
            rim = res->p_im;
        } else {
            st = dgsm_set_layout(res, num->p_bases, k, trc);
            if (st != OTI_OK){ return st; }
            D   = num->p_im;
            rim = res->p_im;
        }

        for (u = 0; u < k; u++){
            coeff_t d = D[u];
            pw[u]  = d;
            rim[u] = c1 * d;
        }
        for (p = 2; p <= trc; p++){
            coeff_t cp = taylor[p];
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            for (u = 0; u < k; u++){
                coeff_t v = pw[u] * D[u];
                pw[u] = v;
                rp[u] = cp * v;
            }
        }
        res->re        = taylor[0];
        res->act_order = trc;
        dgsm_trim_act_order(res);
        return OTI_OK;
    }

    /* General act >= 2: P = d^(i-1), Q = d^i with lower & upper truncation bounds. */
    nact = (size_t)k * (size_t)act;
    {
        size_t need = 2u * nimag + (alias ? (nimag + nact) : 0);
        coeff_t c1  = taylor[1];
        size_t idx;

        st = dgsm_ws_need(ws, need, 0, 0);
        if (st != OTI_OK){ return st; }
        P = ws->p_coef;
        Q = P + nimag;
        if (alias){
            rim = Q + nimag;
            D   = rim + nimag;
            memcpy(D, num->p_im, nact * sizeof(coeff_t));
        } else {
            st = dgsm_set_layout(res, num->p_bases, k, trc);
            if (st != OTI_OK){ return st; }
            rim = res->p_im;
            D   = num->p_im;
        }

        for (idx = 0; idx < nact; idx++){
            P[idx]   = D[idx];
            rim[idx] = c1 * D[idx];
        }
        if (nact < nimag){
            memset(rim + nact, 0, (nimag - nact) * sizeof(coeff_t));
        }

        for (i = 2; i <= trc; i++){
            ord_t lo      = (ord_t)(i - 1u);
            ord_t hi_prev = ((unsigned)lo * act < trc) ? (ord_t)(lo * act) : trc;
            ord_t hi_cur  = ((unsigned)i  * act < trc) ? (ord_t)(i  * act) : trc;
            coeff_t ci    = taylor[i];

            for (p = i; p <= hi_cur; p++){
                coeff_t* qp = Q + (size_t)(p - 1u) * (size_t)k;
                coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
                ord_t q_lo  = (p > act) ? (ord_t)(p - act) : lo;
                ord_t q_hi  = ((ord_t)(p - 1u) < hi_prev) ? (ord_t)(p - 1u) : hi_prev;
                ord_t q;
                bases_t u;
                const coeff_t* pq;
                const coeff_t* dq;

                if (q_lo < lo){ q_lo = lo; }
                pq = P + (size_t)(q_lo - 1u) * (size_t)k;
                dq = D + (size_t)(p - q_lo - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ qp[u] = pq[u] * dq[u]; }
                for (q = (ord_t)(q_lo + 1u); q <= q_hi; q++){
                    pq = P + (size_t)(q - 1u) * (size_t)k;
                    dq = D + (size_t)(p - q - 1u) * (size_t)k;
                    for (u = 0; u < k; u++){ qp[u] += pq[u] * dq[u]; }
                }
                for (u = 0; u < k; u++){ rp[u] += ci * qp[u]; }
            }
            tmp = P; P = Q; Q = tmp;
        }

        if (alias){
            memcpy(res->p_im, rim, nimag * sizeof(coeff_t));
        }
        res->re        = taylor[0];
        res->act_order = trc;
        dgsm_trim_act_order(res);
        return OTI_OK;
    }
}

dssotinum_t dssoti_feval_taylor(const coeff_t* taylor, const dssotinum_t* num){
    dssotinum_t r = dssoti_init();
    if (dssoti_feval_taylor_to(taylor, num, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_feval_to(const coeff_t* derivs, const dssotinum_t* num, dssotinum_t* res){
    coeff_t taylor[_MAXORDER_OTI + 1];
    coeff_t fact = 1.0;
    ord_t i;

    if (derivs == NULL || num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (num->trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    taylor[0] = derivs[0];
    for (i = 1; i <= num->trc_order; i++){
        fact *= (coeff_t)i;
        taylor[i] = derivs[i] / fact;
    }
    return dssoti_feval_taylor_to(taylor, num, res);
}

dssotinum_t dssoti_feval(const coeff_t* derivs, const dssotinum_t* num){
    dssotinum_t r = dssoti_init();
    if (dssoti_feval_to(derivs, num, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

// -------------------------------------------------------------------------------------------------------
// -----------------------     METHOD A: ORDER-MAJOR DIRECT ODE RECURRENCES     --------------------------
// -------------------------------------------------------------------------------------------------------

static int dgsf_prepare_ode(const dssotinum_t* num, dssotinum_t* res, size_t extra_ws,
                            coeff_t** out_rim, coeff_t** out_ws, int* out_alias){
    bases_t k = num->nbases;
    ord_t trc = num->trc_order;
    size_t nimag = 0, need;
    int alias = (res == num), st;
    sshelp_ws_t* ws;

    st = dssoti_nimag_checked(k, trc, &nimag);
    if (st != OTI_OK){ return st; }

    need = extra_ws + (alias ? nimag : 0);
    if (need > 0){
        ws = dssoti_ws();
        st = dgsm_ws_need(ws, need, 0, 0);
        if (st != OTI_OK){ return st; }
        *out_ws = ws->p_coef;
    } else {
        *out_ws = NULL;
    }

    if (alias){
        *out_rim = (*out_ws) + extra_ws;
    } else {
        st = dgsm_set_layout(res, num->p_bases, k, trc);
        if (st != OTI_OK){ return st; }
        *out_rim = res->p_im;
    }
    *out_alias = alias;
    return OTI_OK;
}

static int dgsf_finish_ode(dssotinum_t* res, coeff_t r0, const coeff_t* rim,
                           bases_t k, ord_t trc, int alias){
    size_t nimag = (size_t)k * (size_t)trc;
    if (alias && nimag > 0){
        memcpy(res->p_im, rim, nimag * sizeof(coeff_t));
    }
    res->re        = r0;
    res->act_order = trc;
    dgsm_trim_act_order(res);
    return OTI_OK;
}

// Helper for trivial k==0 / act==0 / trc==0 case.
static int dgsf_real_only(const dssotinum_t* num, coeff_t r0, dssotinum_t* res){
    size_t nimag = 0;
    int st = dgsm_set_layout(res, num->p_bases, num->nbases, num->trc_order);
    if (st != OTI_OK){ return st; }
    st = dssoti_nimag_checked(num->nbases, num->trc_order, &nimag);
    if (st != OTI_OK){ return st; }
    if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }
    res->re        = r0;
    res->act_order = 0;
    return OTI_OK;
}

static inline int dgsf_is_trivial(const dssotinum_t* num){
    return num->nbases == 0 || num->act_order == 0 || num->trc_order == 0;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     ELEMENTARY FUNCTIONS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

int dssoti_exp_to(const dssotinum_t* num, dssotinum_t* res){
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, exp(num->re), res); }
    if (num->act_order == 1u){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_exp(num->re, num->trc_order, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        coeff_t r0 = exp(num->re), *rim, *ws;
        int alias, st = dgsf_prepare_ode(num, res, 0, &rim, &ws, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            coeff_t dp = (coeff_t)p, inv_p = 1.0 / dp;
            ord_t jend = (p < act) ? p : act;
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] = dp * ap[u] * r0; }
            } else {
                for (u = 0; u < k; u++){ rp[u] = 0.0; }
            }
            if (jend == p){ jend = (ord_t)(p - 1u); }
            for (j = 1; j <= jend; j++){
                coeff_t dj = (coeff_t)j;
                const coeff_t* aj  = num->p_im + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* rpj = rim + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] += dj * aj[u] * rpj[u]; }
            }
            for (u = 0; u < k; u++){ rp[u] *= inv_p; }
        }
        return dgsf_finish_ode(res, r0, rim, k, trc, alias);
    }
}

int dssoti_log_to(const dssotinum_t* num, dssotinum_t* res){
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, log(num->re), res); }
    if (num->act_order == 1u){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_log(num->re, num->trc_order, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        coeff_t r0 = log(num->re), inv_a0 = 1.0 / num->re, *rim, *ws;
        int alias, st = dgsf_prepare_ode(num, res, 0, &rim, &ws, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            coeff_t inv_p = 1.0 / (coeff_t)p;
            ord_t jlo = (p > act) ? (ord_t)(p - act) : 1;
            for (u = 0; u < k; u++){ rp[u] = 0.0; }
            for (j = jlo; j < p; j++){
                coeff_t dj = (coeff_t)j;
                const coeff_t* rj  = rim + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* apj = num->p_im + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] += dj * rj[u] * apj[u]; }
            }
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] = (ap[u] - rp[u] * inv_p) * inv_a0; }
            } else {
                for (u = 0; u < k; u++){ rp[u] = (-rp[u] * inv_p) * inv_a0; }
            }
        }
        return dgsf_finish_ode(res, r0, rim, k, trc, alias);
    }
}

int dssoti_logb_to(const dssotinum_t* num, coeff_t base, dssotinum_t* res){
    int st = dssoti_log_to(num, res);
    if (st == OTI_OK){
        st = dssoti_mul_or_to(res, 1.0 / log(base), res);
    }
    return st;
}

int dssoti_log10_to(const dssotinum_t* num, dssotinum_t* res){
    int st = dssoti_log_to(num, res);
    if (st == OTI_OK){
        st = dssoti_mul_or_to(res, DGSF_INV_LN10, res);
    }
    return st;
}

int dssoti_sqrt_to(const dssotinum_t* num, dssotinum_t* res){
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, sqrt(num->re), res); }
    if (num->act_order == 1u){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_sqrt(num->re, num->trc_order, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        coeff_t r0 = sqrt(num->re), inv_2r0 = 0.5 / r0, *rim, *ws;
        int alias, st = dgsf_prepare_ode(num, res, 0, &rim, &ws, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] = ap[u]; }
            } else {
                for (u = 0; u < k; u++){ rp[u] = 0.0; }
            }
            for (j = 1; j < p; j++){
                const coeff_t* rj  = rim + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* rpj = rim + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] -= rj[u] * rpj[u]; }
            }
            for (u = 0; u < k; u++){ rp[u] *= inv_2r0; }
        }
        return dgsf_finish_ode(res, r0, rim, k, trc, alias);
    }
}

int dssoti_cbrt_to(const dssotinum_t* num, dssotinum_t* res){
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, cbrt(num->re), res); }
    if (num->act_order == 1u){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_cbrt(num->re, num->trc_order, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        size_t nimag = (size_t)k * (size_t)trc;
        coeff_t r0 = cbrt(num->re), s0 = r0 * r0, inv_3s0 = 1.0 / (3.0 * s0);
        coeff_t *rim, *S;
        int alias, st = dgsf_prepare_ode(num, res, nimag, &rim, &S, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            coeff_t inv_p = 1.0 / (coeff_t)p;
            for (u = 0; u < k; u++){ rp[u] = 0.0; }
            for (j = 1; j < p; j++){
                coeff_t dj = (coeff_t)j;
                const coeff_t* rj  = rim + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* spj = S + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] += dj * rj[u] * spj[u]; }
            }
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] = (ap[u] - 3.0 * rp[u] * inv_p) * inv_3s0; }
            } else {
                for (u = 0; u < k; u++){ rp[u] = (-rp[u] * inv_p) / s0; }
            }
            if (p < trc){
                coeff_t* sp = S + (size_t)(p - 1u) * (size_t)k;
                coeff_t two_r0 = 2.0 * r0;
                for (u = 0; u < k; u++){ sp[u] = two_r0 * rp[u]; }
                for (j = 1; j < p; j++){
                    const coeff_t* rj  = rim + (size_t)(j - 1u) * (size_t)k;
                    const coeff_t* rpj = rim + (size_t)(p - j - 1u) * (size_t)k;
                    for (u = 0; u < k; u++){ sp[u] += rj[u] * rpj[u]; }
                }
            }
        }
        return dgsf_finish_ode(res, r0, rim, k, trc, alias);
    }
}

int dssoti_pow_to(const dssotinum_t* num, coeff_t e, dssotinum_t* res){
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    if (e == 0.0){ return dgsf_real_only(num, 1.0, res); }
    if (e == 1.0){ return dssoti_copy_to(num, res); }
    if (e == 2.0){ return dssoti_mul_oo_to(num, num, res); }
    if (e == -1.0){ return dssoti_inv_to(num, res); }
    if (e == 0.5){ return dssoti_sqrt_to(num, res); }
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, pow(num->re, e), res); }
    if (num->act_order == 1u || num->re == 0.0){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_pow(num->re, e, num->trc_order, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        coeff_t r0 = pow(num->re, e), inv_a0 = 1.0 / num->re, *rim, *ws;
        int alias, st = dgsf_prepare_ode(num, res, 0, &rim, &ws, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            coeff_t dp = (coeff_t)p, scale = inv_a0 / dp;
            ord_t jend = (p < act) ? p : act;
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                coeff_t w_top = e * dp;
                for (u = 0; u < k; u++){ rp[u] = w_top * ap[u] * r0; }
            } else {
                for (u = 0; u < k; u++){ rp[u] = 0.0; }
            }
            if (jend == p){ jend = (ord_t)(p - 1u); }
            for (j = 1; j <= jend; j++){
                coeff_t w = (e + 1.0) * (coeff_t)j - dp;
                const coeff_t* aj  = num->p_im + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* rpj = rim + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] += w * aj[u] * rpj[u]; }
            }
            for (u = 0; u < k; u++){ rp[u] *= scale; }
        }
        return dgsf_finish_ode(res, r0, rim, k, trc, alias);
    }
}

static int dgsf_sincos_impl(const dssotinum_t* num, int hyp,
                            dssotinum_t* s_res, dssotinum_t* c_res){
    bases_t k;
    ord_t trc, act, p, j;
    size_t nimag = 0;
    coeff_t s0, c0, sgn;
    dssotinum_t *primary;
    int st, need_s = (s_res != NULL), need_c = (c_res != NULL);

    if (num == NULL || (!need_s && !need_c)){
        return OTI_ERR_ARGUMENT;
    }
    if (num->trc_order > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    s0  = hyp ? sinh(num->re) : sin(num->re);
    c0  = hyp ? cosh(num->re) : cos(num->re);
    sgn = hyp ? 1.0 : -1.0;

    if (dgsf_is_trivial(num)){
        if (need_s){ st = dgsf_real_only(num, s0, s_res); if (st != OTI_OK) return st; }
        if (need_c){ st = dgsf_real_only(num, c0, c_res); if (st != OTI_OK) return st; }
        return OTI_OK;
    }

    if (num->act_order == 1u){
        coeff_t cs[_MAXORDER_OTI + 1], cc[_MAXORDER_OTI + 1];
        if (hyp) dgsf_taylor1d_sinhcosh(num->re, num->trc_order, need_s ? cs : NULL, need_c ? cc : NULL);
        else     dgsf_taylor1d_sincos(num->re, num->trc_order, need_s ? cs : NULL, need_c ? cc : NULL);
        if (need_s && need_c && s_res == c_res){
            return dssoti_feval_taylor_to(cc, num, c_res);
        }
        if (need_s){
            st = dssoti_feval_taylor_to(cs, num, s_res);
            if (st != OTI_OK){ return st; }
        }
        if (need_c){
            st = dssoti_feval_taylor_to(cc, num, c_res);
            if (st != OTI_OK){ return st; }
        }
        return OTI_OK;
    }

    k   = num->nbases;
    trc = num->trc_order;
    act = (num->act_order < trc) ? num->act_order : trc;
    st  = dssoti_nimag_checked(k, trc, &nimag);
    if (st != OTI_OK){ return st; }

    /* Compute both coupled jets in workspace if aliasing or single output requested. */
    {
        sshelp_ws_t* ws = dssoti_ws();
        coeff_t *S, *C;
        bases_t u;
        int s_alias = (s_res == num), c_alias = (c_res == num);

        st = dgsm_ws_need(ws, 2u * nimag, 0, 0);
        if (st != OTI_OK){ return st; }
        S = ws->p_coef;
        C = S + nimag;

        for (p = 1; p <= trc; p++){
            coeff_t* sp = S + (size_t)(p - 1u) * (size_t)k;
            coeff_t* cp = C + (size_t)(p - 1u) * (size_t)k;
            coeff_t dp = (coeff_t)p, inv_p = 1.0 / dp;
            ord_t jend = (p < act) ? p : act;

            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){
                    coeff_t t = dp * ap[u];
                    sp[u] = t * c0;
                    cp[u] = sgn * t * s0;
                }
            } else {
                for (u = 0; u < k; u++){ sp[u] = 0.0; cp[u] = 0.0; }
            }
            if (jend == p){ jend = (ord_t)(p - 1u); }
            for (j = 1; j <= jend; j++){
                coeff_t dj = (coeff_t)j;
                const coeff_t* aj  = num->p_im + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* spj = S + (size_t)(p - j - 1u) * (size_t)k;
                const coeff_t* cpj = C + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){
                    coeff_t t = dj * aj[u];
                    sp[u] += t * cpj[u];
                    cp[u] += sgn * t * spj[u];
                }
            }
            for (u = 0; u < k; u++){
                sp[u] *= inv_p;
                cp[u] *= inv_p;
            }
        }

        primary = need_s ? s_res : c_res;
        (void)primary;
        if (need_s){
            if (!s_alias){
                st = dgsm_set_layout(s_res, num->p_bases, k, trc);
                if (st != OTI_OK){ return st; }
            }
            memcpy(s_res->p_im, S, nimag * sizeof(coeff_t));
            s_res->re        = s0;
            s_res->act_order = trc;
            dgsm_trim_act_order(s_res);
        }
        if (need_c){
            if (!c_alias){
                st = dgsm_set_layout(c_res, num->p_bases, k, trc);
                if (st != OTI_OK){ return st; }
            }
            memcpy(c_res->p_im, C, nimag * sizeof(coeff_t));
            c_res->re        = c0;
            c_res->act_order = trc;
            dgsm_trim_act_order(c_res);
        }
        return OTI_OK;
    }
}

int dssoti_sincos_to(const dssotinum_t* num, dssotinum_t* s_res, dssotinum_t* c_res){
    return dgsf_sincos_impl(num, 0, s_res, c_res);
}
int dssoti_sin_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_sincos_impl(num, 0, res, NULL);
}
int dssoti_cos_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_sincos_impl(num, 0, NULL, res);
}
int dssoti_sinhcosh_to(const dssotinum_t* num, dssotinum_t* s_res, dssotinum_t* c_res){
    return dgsf_sincos_impl(num, 1, s_res, c_res);
}
int dssoti_sinh_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_sincos_impl(num, 1, res, NULL);
}
int dssoti_cosh_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_sincos_impl(num, 1, NULL, res);
}

static int dgsf_tan_tanh_impl(const dssotinum_t* num, int hyp, dssotinum_t* res){
    coeff_t q0, sgn;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    q0 = hyp ? tanh(num->re) : tan(num->re);
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, q0, res); }
    if (num->act_order == 1u){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_tan_tanh(num->re, num->trc_order, hyp, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    sgn = hyp ? -1.0 : 1.0;
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        size_t nimag = (size_t)k * (size_t)trc;
        coeff_t w0 = 1.0 + sgn * q0 * q0, *rim, *W;
        int alias, st = dgsf_prepare_ode(num, res, nimag, &rim, &W, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* qp = rim + (size_t)(p - 1u) * (size_t)k;
            coeff_t dp = (coeff_t)p, inv_p = 1.0 / dp;
            ord_t jend = (p < act) ? p : act;
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ qp[u] = dp * ap[u] * w0; }
            } else {
                for (u = 0; u < k; u++){ qp[u] = 0.0; }
            }
            if (jend == p){ jend = (ord_t)(p - 1u); }
            for (j = 1; j <= jend; j++){
                coeff_t dj = (coeff_t)j;
                const coeff_t* aj  = num->p_im + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* wpj = W + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ qp[u] += dj * aj[u] * wpj[u]; }
            }
            for (u = 0; u < k; u++){ qp[u] *= inv_p; }
            if (p < trc){
                coeff_t* wp = W + (size_t)(p - 1u) * (size_t)k;
                coeff_t two_q0 = 2.0 * sgn * q0;
                for (u = 0; u < k; u++){ wp[u] = two_q0 * qp[u]; }
                for (j = 1; j < p; j++){
                    const coeff_t* qj  = rim + (size_t)(j - 1u) * (size_t)k;
                    const coeff_t* qpj = rim + (size_t)(p - j - 1u) * (size_t)k;
                    for (u = 0; u < k; u++){ wp[u] += sgn * qj[u] * qpj[u]; }
                }
            }
        }
        return dgsf_finish_ode(res, q0, rim, k, trc, alias);
    }
}

int dssoti_tan_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_tan_tanh_impl(num, 0, res);
}
int dssoti_tanh_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_tan_tanh_impl(num, 1, res);
}

static int dgsf_atan_atanh_impl(const dssotinum_t* num, int hyp, dssotinum_t* res){
    coeff_t r0, sgn;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    r0 = hyp ? atanh(num->re) : atan(num->re);
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, r0, res); }
    if (num->act_order == 1u){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_atan_atanh(num->re, num->trc_order, hyp, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    sgn = hyp ? -1.0 : 1.0;
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        size_t nimag = (size_t)k * (size_t)trc;
        coeff_t a0 = num->re, g0 = 1.0 + sgn * a0 * a0, inv_g0 = 1.0 / g0;
        coeff_t *rim, *G;
        int alias, st = dgsf_prepare_ode(num, res, nimag, &rim, &G, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* gp = G + (size_t)(p - 1u) * (size_t)k;
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            coeff_t inv_p = 1.0 / (coeff_t)p;
            ord_t jlo = (p > act) ? (ord_t)(p - act) : 1;
            ord_t jhi = ((ord_t)(p - 1u) < act) ? (ord_t)(p - 1u) : act;
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                coeff_t c0 = 2.0 * sgn * a0;
                for (u = 0; u < k; u++){ gp[u] = c0 * ap[u]; }
            } else {
                for (u = 0; u < k; u++){ gp[u] = 0.0; }
            }
            for (j = jlo; j <= jhi; j++){
                const coeff_t* aj  = num->p_im + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* apj = num->p_im + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ gp[u] += sgn * aj[u] * apj[u]; }
            }
            for (u = 0; u < k; u++){ rp[u] = 0.0; }
            for (j = 1; j < p; j++){
                coeff_t dj = (coeff_t)j;
                const coeff_t* rj  = rim + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* gpj = G + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] += dj * rj[u] * gpj[u]; }
            }
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] = (ap[u] - rp[u] * inv_p) * inv_g0; }
            } else {
                for (u = 0; u < k; u++){ rp[u] = (-rp[u] * inv_p) * inv_g0; }
            }
        }
        return dgsf_finish_ode(res, r0, rim, k, trc, alias);
    }
}

int dssoti_atan_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_atan_atanh_impl(num, 0, res);
}
int dssoti_atanh_to(const dssotinum_t* num, dssotinum_t* res){
    return dgsf_atan_atanh_impl(num, 1, res);
}

// 3-step inverse trig/hyperbolic (asin=0, acos=1, asinh=2, acosh=3).
// Phase 0b hybrid rule: Method B when act == 1 || act == 2 || trc <= 6; Method A otherwise.
static int dgsf_inv_sc_impl(const dssotinum_t* num, int kind, dssotinum_t* res){
    coeff_t r0, sgn_v, sgn_r, v0;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }

    if (kind == 0){      sgn_v = -1.0; sgn_r =  1.0; v0 = 1.0 - num->re * num->re; r0 = asin(num->re); }
    else if (kind == 1){ sgn_v = -1.0; sgn_r = -1.0; v0 = 1.0 - num->re * num->re; r0 = acos(num->re); }
    else if (kind == 2){ sgn_v =  1.0; sgn_r =  1.0; v0 = 1.0 + num->re * num->re; r0 = asinh(num->re); }
    else {               sgn_v =  1.0; sgn_r =  1.0; v0 = num->re * num->re - 1.0; r0 = acosh(num->re); }

    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, r0, res); }
    if (num->act_order <= 2u || num->trc_order <= 6u){
        coeff_t c[_MAXORDER_OTI + 1];
        dgsf_taylor1d_inv_sc(num->re, num->trc_order, kind, c);
        return dssoti_feval_taylor_to(c, num, res);
    }
    {
        bases_t k = num->nbases, u;
        ord_t trc = num->trc_order, act = (num->act_order < trc) ? num->act_order : trc, p, j;
        size_t nimag = (size_t)k * (size_t)trc;
        coeff_t g0 = sqrt(v0), inv_2g0 = 0.5 / g0, inv_g0 = 1.0 / g0;
        coeff_t two_sv_a0 = 2.0 * sgn_v * num->re;
        coeff_t *rim, *G;
        int alias, st = dgsf_prepare_ode(num, res, nimag, &rim, &G, &alias);
        if (st != OTI_OK){ return st; }
        for (p = 1; p <= trc; p++){
            coeff_t* gp = G + (size_t)(p - 1u) * (size_t)k;
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)k;
            coeff_t inv_p = 1.0 / (coeff_t)p;
            ord_t jlo = (p > act) ? (ord_t)(p - act) : 1;
            ord_t jhi = ((ord_t)(p - 1u) < act) ? (ord_t)(p - 1u) : act;

            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ gp[u] = two_sv_a0 * ap[u]; }
            } else {
                for (u = 0; u < k; u++){ gp[u] = 0.0; }
            }
            for (j = jlo; j <= jhi; j++){
                const coeff_t* aj  = num->p_im + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* apj = num->p_im + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ gp[u] += sgn_v * aj[u] * apj[u]; }
            }
            for (j = 1; j < p; j++){
                const coeff_t* gj  = G + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* gpj = G + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ gp[u] -= gj[u] * gpj[u]; }
            }
            for (u = 0; u < k; u++){ gp[u] *= inv_2g0; }

            for (u = 0; u < k; u++){ rp[u] = 0.0; }
            for (j = 1; j < p; j++){
                coeff_t dj = (coeff_t)j * inv_p;
                const coeff_t* rj  = rim + (size_t)(j - 1u) * (size_t)k;
                const coeff_t* gpj = G + (size_t)(p - j - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] -= dj * rj[u] * gpj[u]; }
            }
            if (p <= act){
                const coeff_t* ap = num->p_im + (size_t)(p - 1u) * (size_t)k;
                for (u = 0; u < k; u++){ rp[u] = (sgn_r * ap[u] + rp[u]) * inv_g0; }
            } else {
                for (u = 0; u < k; u++){ rp[u] *= inv_g0; }
            }
        }
        return dgsf_finish_ode(res, r0, rim, k, trc, alias);
    }
}

int dssoti_asin_to(const dssotinum_t* num, dssotinum_t* res){ return dgsf_inv_sc_impl(num, 0, res); }
int dssoti_acos_to(const dssotinum_t* num, dssotinum_t* res){ return dgsf_inv_sc_impl(num, 1, res); }
int dssoti_asinh_to(const dssotinum_t* num, dssotinum_t* res){ return dgsf_inv_sc_impl(num, 2, res); }
int dssoti_acosh_to(const dssotinum_t* num, dssotinum_t* res){ return dgsf_inv_sc_impl(num, 3, res); }

int dssoti_erf_to(const dssotinum_t* num, dssotinum_t* res){
    coeff_t c[_MAXORDER_OTI + 1];
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (num->trc_order > _MAXORDER_OTI){ return OTI_ERR_INDEX; }
    if (dgsf_is_trivial(num)){ return dgsf_real_only(num, erf(num->re), res); }
    dgsf_taylor1d_erf(num->re, num->trc_order, c);
    return dssoti_feval_taylor_to(c, num, res);
}

// Allocating convenience wrappers.
#define DGSF_DEF_ALLOC(name)                                                                     \
dssotinum_t dssoti_##name(const dssotinum_t* num){                                               \
    dssotinum_t r = dssoti_init();                                                               \
    if (dssoti_##name##_to(num, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }            \
    return r;                                                                                    \
}

DGSF_DEF_ALLOC(exp)
DGSF_DEF_ALLOC(log)
DGSF_DEF_ALLOC(log10)
DGSF_DEF_ALLOC(sqrt)
DGSF_DEF_ALLOC(cbrt)
DGSF_DEF_ALLOC(sin)
DGSF_DEF_ALLOC(cos)
DGSF_DEF_ALLOC(tan)
DGSF_DEF_ALLOC(asin)
DGSF_DEF_ALLOC(acos)
DGSF_DEF_ALLOC(atan)
DGSF_DEF_ALLOC(sinh)
DGSF_DEF_ALLOC(cosh)
DGSF_DEF_ALLOC(tanh)
DGSF_DEF_ALLOC(asinh)
DGSF_DEF_ALLOC(acosh)
DGSF_DEF_ALLOC(atanh)
DGSF_DEF_ALLOC(erf)

#undef DGSF_DEF_ALLOC

dssotinum_t dssoti_pow(const dssotinum_t* num, coeff_t e){
    dssotinum_t r = dssoti_init();
    if (dssoti_pow_to(num, e, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

dssotinum_t dssoti_logb(const dssotinum_t* num, coeff_t base){
    dssotinum_t r = dssoti_init();
    if (dssoti_logb_to(num, base, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}
