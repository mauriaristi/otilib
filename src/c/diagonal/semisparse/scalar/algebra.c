// Diagonal semi-sparse scalar algebra (table-free, zero dhelpl_t).
// Implements Phase 0 locked-in dispatch:
//   - Path 0: identical bases -> Order-Major direct SIMD (outer p, inner u).
//   - Path 2: stack pair-list (ku <= 256, heap fallback) -> O(m) disjoint-basis shortcut,
//             Order-Major inner-ir loop for non-identical ops.
// Unity-included from src/c/diagonal.c; file-static prefix: dgsa_.

#define DGSA_STACK_K 256u

typedef struct {
    int32_t ia;
    int32_t ib;
} dgsa_pair_t;

static bases_t dgsa_build_pairs(const bases_t* ba, bases_t ka,
                                const bases_t* bb, bases_t kb,
                                bases_t* out_bases, dgsa_pair_t* pairs){
    bases_t ia = 0, ib = 0, ir = 0;

    while (ia < ka && ib < kb){
        if (ba[ia] < bb[ib]){
            out_bases[ir] = ba[ia];
            pairs[ir].ia  = (int32_t)ia;
            pairs[ir].ib  = -1;
            ia++; ir++;
        } else if (ba[ia] > bb[ib]){
            out_bases[ir] = bb[ib];
            pairs[ir].ia  = -1;
            pairs[ir].ib  = (int32_t)ib;
            ib++; ir++;
        } else {
            out_bases[ir] = ba[ia];
            pairs[ir].ia  = (int32_t)ia;
            pairs[ir].ib  = (int32_t)ib;
            ia++; ib++; ir++;
        }
    }
    while (ia < ka){
        out_bases[ir] = ba[ia];
        pairs[ir].ia  = (int32_t)ia++;
        pairs[ir].ib  = -1;
        ir++;
    }
    while (ib < kb){
        out_bases[ir] = bb[ib];
        pairs[ir].ia  = -1;
        pairs[ir].ib  = (int32_t)ib++;
        ir++;
    }
    return ir;
}

static int dgsa_same_bases(const dssotinum_t* a, const dssotinum_t* b){
    if (a->nbases != b->nbases){
        return 0;
    }
    if (a->nbases == 0){
        return 1;
    }
    if (a->p_bases == b->p_bases){
        return 1;
    }
    if (a->p_bases == NULL || b->p_bases == NULL){
        return 0;
    }
    return memcmp(a->p_bases, b->p_bases, (size_t)a->nbases * sizeof(bases_t)) == 0;
}

// Helper for Path 2 binary ops: copies result into res safely when res aliases a or b.
static int dgsa_commit_result(dssotinum_t* res, const bases_t* u_bases, bases_t ku,
                              ord_t trc, ord_t act, coeff_t re, const coeff_t* p_im, int alias){
    size_t nimag = 0;
    int st;

    st = dssoti_nimag_checked(ku, trc, &nimag);
    if (st != OTI_OK){
        return st;
    }
    if (alias){
        st = dgsm_set_layout(res, u_bases, ku, trc);
        if (st != OTI_OK){
            return st;
        }
        if (nimag > 0){
            memcpy(res->p_im, p_im, nimag * sizeof(coeff_t));
        }
    }
    res->re        = re;
    res->nbases    = ku;
    res->trc_order = trc;
    res->act_order = act;
    dgsm_trim_act_order(res);
    return OTI_OK;
}

static int dgsa_addsub_oo_to(const dssotinum_t* a, const dssotinum_t* b, coeff_t sb,
                             dssotinum_t* res){
    ord_t trc, act, aa, ab, p;
    bases_t ka, kb, ku;
    size_t nimag = 0;
    int st;

    if (a == NULL || b == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    trc = (a->trc_order > b->trc_order) ? a->trc_order : b->trc_order;
    aa  = (a->act_order < trc) ? a->act_order : trc;
    ab  = (b->act_order < trc) ? b->act_order : trc;
    act = (aa > ab) ? aa : ab;
    ka  = a->nbases;
    kb  = b->nbases;

    if (ka == 0 && kb == 0){
        st = dgsm_set_layout(res, NULL, 0, trc);
        if (st != OTI_OK){ return st; }
        res->re        = a->re + sb * b->re;
        res->act_order = 0;
        return OTI_OK;
    }

    if (dgsa_same_bases(a, b)){
        coeff_t re = a->re + sb * b->re;
        coeff_t* rim;
        st = dgsm_set_layout(res, a->p_bases, ka, trc);
        if (st != OTI_OK){ return st; }
        st = dssoti_nimag_checked(ka, trc, &nimag);
        if (st != OTI_OK){ return st; }
        rim = res->p_im;
        for (p = 1; p <= act; p++){
            size_t off = (size_t)(p - 1u) * (size_t)ka;
            bases_t u;
            if (p <= aa && p <= ab){
                for (u = 0; u < ka; u++){
                    rim[off + u] = a->p_im[off + u] + sb * b->p_im[off + u];
                }
            } else if (p <= aa){
                if (res != a){
                    memcpy(rim + off, a->p_im + off, (size_t)ka * sizeof(coeff_t));
                }
            } else {
                for (u = 0; u < ka; u++){
                    rim[off + u] = sb * b->p_im[off + u];
                }
            }
        }
        if (act < trc){
            memset(rim + (size_t)act * (size_t)ka, 0, (nimag - (size_t)act * (size_t)ka) * sizeof(coeff_t));
        }
        res->re        = re;
        res->act_order = act;
        dgsm_trim_act_order(res);
        return OTI_OK;
    }

    {
        bases_t stack_u[DGSA_STACK_K];
        dgsa_pair_t stack_p[DGSA_STACK_K];
        size_t sum_k = (size_t)ka + (size_t)kb;
        bases_t* u_bases = (sum_k <= DGSA_STACK_K) ? stack_u : (bases_t*)malloc(sum_k * sizeof(bases_t));
        dgsa_pair_t* pairs = (sum_k <= DGSA_STACK_K) ? stack_p : (dgsa_pair_t*)malloc(sum_k * sizeof(dgsa_pair_t));
        int alias = (res == a || res == b);
        coeff_t* rim = NULL;
        coeff_t re = a->re + sb * b->re;

        if (u_bases == NULL || pairs == NULL){
            if (u_bases != stack_u) free(u_bases);
            if (pairs != stack_p) free(pairs);
            return OTI_ERR_MEMORY;
        }
        ku = dgsa_build_pairs(a->p_bases, ka, b->p_bases, kb, u_bases, pairs);
        st = dssoti_nimag_checked(ku, trc, &nimag);
        if (st != OTI_OK){
            if (u_bases != stack_u) free(u_bases);
            if (pairs != stack_p) free(pairs);
            return st;
        }
        if (alias){
            sshelp_ws_t* ws = dssoti_ws();
            st = dgsm_ws_need(ws, nimag, 0, 0);
            if (st != OTI_OK){
                if (u_bases != stack_u) free(u_bases);
                if (pairs != stack_p) free(pairs);
                return st;
            }
            rim = ws->p_coef;
        } else {
            st = dgsm_set_layout(res, u_bases, ku, trc);
            if (st != OTI_OK){
                if (u_bases != stack_u) free(u_bases);
                if (pairs != stack_p) free(pairs);
                return st;
            }
            rim = res->p_im;
        }

        for (p = 1; p <= act; p++){
            size_t roff = (size_t)(p - 1u) * (size_t)ku;
            size_t aoff = (size_t)(p - 1u) * (size_t)ka;
            size_t boff = (size_t)(p - 1u) * (size_t)kb;
            bases_t ir;
            int has_a = (p <= aa);
            int has_b = (p <= ab);
            for (ir = 0; ir < ku; ir++){
                int32_t ia = pairs[ir].ia, ib = pairs[ir].ib;
                coeff_t va = (has_a && ia >= 0) ? a->p_im[aoff + (size_t)ia] : 0.0;
                coeff_t vb = (has_b && ib >= 0) ? b->p_im[boff + (size_t)ib] : 0.0;
                rim[roff + ir] = va + sb * vb;
            }
        }
        if (act < trc && nimag > (size_t)act * (size_t)ku){
            memset(rim + (size_t)act * (size_t)ku, 0, (nimag - (size_t)act * (size_t)ku) * sizeof(coeff_t));
        }

        st = dgsa_commit_result(res, u_bases, ku, trc, act, re, rim, alias);
        if (u_bases != stack_u) free(u_bases);
        if (pairs != stack_p) free(pairs);
        return st;
    }
}

int dssoti_sum_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res){
    return dgsa_addsub_oo_to(a, b, 1.0, res);
}

dssotinum_t dssoti_sum_oo(const dssotinum_t* a, const dssotinum_t* b){
    dssotinum_t r = dssoti_init();
    if (dssoti_sum_oo_to(a, b, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_sub_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res){
    return dgsa_addsub_oo_to(a, b, -1.0, res);
}

dssotinum_t dssoti_sub_oo(const dssotinum_t* a, const dssotinum_t* b){
    dssotinum_t r = dssoti_init();
    if (dssoti_sub_oo_to(a, b, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_sum_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res){
    int st;
    if (a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dssoti_copy_to(a, res);
    if (st != OTI_OK){ return st; }
    res->re += val;
    return OTI_OK;
}

dssotinum_t dssoti_sum_or(const dssotinum_t* a, coeff_t val){
    dssotinum_t r = dssoti_init();
    if (dssoti_sum_or_to(a, val, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_sub_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res){
    return dssoti_sum_or_to(a, -val, res);
}

dssotinum_t dssoti_sub_or(const dssotinum_t* a, coeff_t val){
    return dssoti_sum_or(a, -val);
}

int dssoti_sub_ro_to(coeff_t val, const dssotinum_t* a, dssotinum_t* res){
    int st;
    size_t i, n;
    if (a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dssoti_copy_to(a, res);
    if (st != OTI_OK){ return st; }
    res->re = val - res->re;
    n = (size_t)res->nbases * (size_t)res->act_order;
    for (i = 0; i < n; i++){
        res->p_im[i] = -res->p_im[i];
    }
    return OTI_OK;
}

dssotinum_t dssoti_sub_ro(coeff_t val, const dssotinum_t* a){
    dssotinum_t r = dssoti_init();
    if (dssoti_sub_ro_to(val, a, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_neg_to(const dssotinum_t* a, dssotinum_t* res){
    return dssoti_sub_ro_to(0.0, a, res);
}

dssotinum_t dssoti_neg(const dssotinum_t* a){
    return dssoti_sub_ro(0.0, a);
}

int dssoti_mul_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res){
    int st;
    size_t i, n;
    if (a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dssoti_copy_to(a, res);
    if (st != OTI_OK){ return st; }
    res->re *= val;
    n = (size_t)res->nbases * (size_t)res->act_order;
    for (i = 0; i < n; i++){
        res->p_im[i] *= val;
    }
    dgsm_trim_act_order(res);
    return OTI_OK;
}

dssotinum_t dssoti_mul_or(const dssotinum_t* a, coeff_t val){
    dssotinum_t r = dssoti_init();
    if (dssoti_mul_or_to(a, val, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

// Core truncated diagonal multiplication kernel (result order capped at trc_out).
static int dgsa_mul_oo_trunc_to(const dssotinum_t* a, const dssotinum_t* b, ord_t trc_out,
                                dssotinum_t* res){
    ord_t aa, ab, act, p;
    bases_t ka, kb, ku;
    size_t nimag = 0;
    coeff_t a0, b0;
    int st;

    if (a == NULL || b == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_out > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    a0 = a->re;
    b0 = b->re;
    aa = (a->act_order < trc_out) ? a->act_order : trc_out;
    ab = (b->act_order < trc_out) ? b->act_order : trc_out;
    act = ((unsigned)aa + (unsigned)ab < (unsigned)trc_out) ? (ord_t)(aa + ab) : trc_out;
    ka = a->nbases;
    kb = b->nbases;

    if ((ka == 0 && kb == 0) || (aa == 0 && ab == 0) || trc_out == 0){
        bases_t k_out = dgsa_same_bases(a, b) ? ka : 0;
        const bases_t* b_out = (k_out > 0) ? a->p_bases : NULL;
        st = dgsm_set_layout(res, b_out, k_out, trc_out);
        if (st != OTI_OK){ return st; }
        st = dssoti_nimag_checked(k_out, trc_out, &nimag);
        if (st != OTI_OK){ return st; }
        if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }
        res->re        = a0 * b0;
        res->act_order = 0;
        return OTI_OK;
    }

    if (dgsa_same_bases(a, b)){
        int alias = (res == a || res == b);
        coeff_t* rim = NULL;
        st = dssoti_nimag_checked(ka, trc_out, &nimag);
        if (st != OTI_OK){ return st; }
        if (alias){
            sshelp_ws_t* ws = dssoti_ws();
            st = dgsm_ws_need(ws, nimag, 0, 0);
            if (st != OTI_OK){ return st; }
            rim = ws->p_coef;
        } else {
            st = dgsm_set_layout(res, a->p_bases, ka, trc_out);
            if (st != OTI_OK){ return st; }
            rim = res->p_im;
        }

        /* Path 0: Order-Major direct SIMD (outer p, inner u) */
        for (p = 1; p <= act; p++){
            size_t roff = (size_t)(p - 1u) * (size_t)ka;
            coeff_t* rp = rim + roff;
            bases_t u;
            ord_t q, qlo, qhi;

            if (p <= aa && p <= ab){
                const coeff_t* ap = a->p_im + roff;
                const coeff_t* bp = b->p_im + roff;
                for (u = 0; u < ka; u++){
                    rp[u] = a0 * bp[u] + b0 * ap[u];
                }
            } else if (p <= aa){
                const coeff_t* ap = a->p_im + roff;
                for (u = 0; u < ka; u++){
                    rp[u] = b0 * ap[u];
                }
            } else if (p <= ab){
                const coeff_t* bp = b->p_im + roff;
                for (u = 0; u < ka; u++){
                    rp[u] = a0 * bp[u];
                }
            } else {
                for (u = 0; u < ka; u++){
                    rp[u] = 0.0;
                }
            }

            qlo = (p > ab) ? (ord_t)(p - ab) : 1;
            qhi = (p - 1u < aa) ? (ord_t)(p - 1u) : aa;
            for (q = qlo; q <= qhi; q++){
                const coeff_t* aq = a->p_im + (size_t)(q - 1u) * (size_t)ka;
                const coeff_t* bq = b->p_im + (size_t)(p - q - 1u) * (size_t)ka;
                for (u = 0; u < ka; u++){
                    rp[u] += aq[u] * bq[u];
                }
            }
        }
        if (act < trc_out && nimag > (size_t)act * (size_t)ka){
            memset(rim + (size_t)act * (size_t)ka, 0,
                   (nimag - (size_t)act * (size_t)ka) * sizeof(coeff_t));
        }

        return dgsa_commit_result(res, a->p_bases, ka, trc_out, act, a0 * b0, rim, alias);
    }

    {
        /* Path 2: stack pair-list (heap fallback), O(m) disjoint shortcut, OM inner ir */
        bases_t stack_u[DGSA_STACK_K];
        dgsa_pair_t stack_p[DGSA_STACK_K];
        size_t sum_k = (size_t)ka + (size_t)kb;
        bases_t* u_bases = (sum_k <= DGSA_STACK_K) ? stack_u : (bases_t*)malloc(sum_k * sizeof(bases_t));
        dgsa_pair_t* pairs = (sum_k <= DGSA_STACK_K) ? stack_p : (dgsa_pair_t*)malloc(sum_k * sizeof(dgsa_pair_t));
        int alias = (res == a || res == b);
        coeff_t* rim = NULL;

        if (u_bases == NULL || pairs == NULL){
            if (u_bases != stack_u) free(u_bases);
            if (pairs != stack_p) free(pairs);
            return OTI_ERR_MEMORY;
        }
        ku = dgsa_build_pairs(a->p_bases, ka, b->p_bases, kb, u_bases, pairs);
        st = dssoti_nimag_checked(ku, trc_out, &nimag);
        if (st != OTI_OK){
            if (u_bases != stack_u) free(u_bases);
            if (pairs != stack_p) free(pairs);
            return st;
        }
        if (alias){
            sshelp_ws_t* ws = dssoti_ws();
            st = dgsm_ws_need(ws, nimag, 0, 0);
            if (st != OTI_OK){
                if (u_bases != stack_u) free(u_bases);
                if (pairs != stack_p) free(pairs);
                return st;
            }
            rim = ws->p_coef;
        } else {
            st = dgsm_set_layout(res, u_bases, ku, trc_out);
            if (st != OTI_OK){
                if (u_bases != stack_u) free(u_bases);
                if (pairs != stack_p) free(pairs);
                return st;
            }
            rim = res->p_im;
        }

        for (p = 1; p <= act; p++){
            size_t roff = (size_t)(p - 1u) * (size_t)ku;
            size_t aoff = (size_t)(p - 1u) * (size_t)ka;
            size_t boff = (size_t)(p - 1u) * (size_t)kb;
            coeff_t* rp = rim + roff;
            ord_t qlo = (p > ab) ? (ord_t)(p - ab) : 1;
            ord_t qhi = (p - 1u < aa) ? (ord_t)(p - 1u) : aa;
            bases_t ir;

            for (ir = 0; ir < ku; ir++){
                int32_t ia = pairs[ir].ia, ib = pairs[ir].ib;
                if (ib < 0){
                    rp[ir] = (p <= aa) ? a->p_im[aoff + (size_t)ia] * b0 : 0.0;
                } else if (ia < 0){
                    rp[ir] = (p <= ab) ? a0 * b->p_im[boff + (size_t)ib] : 0.0;
                } else {
                    coeff_t s = 0.0;
                    ord_t q;
                    if (p <= aa){ s += b0 * a->p_im[aoff + (size_t)ia]; }
                    if (p <= ab){ s += a0 * b->p_im[boff + (size_t)ib]; }
                    for (q = qlo; q <= qhi; q++){
                        s += a->p_im[(size_t)(q - 1u) * (size_t)ka + (size_t)ia]
                           * b->p_im[(size_t)(p - q - 1u) * (size_t)kb + (size_t)ib];
                    }
                    rp[ir] = s;
                }
            }
        }
        if (act < trc_out && nimag > (size_t)act * (size_t)ku){
            memset(rim + (size_t)act * (size_t)ku, 0,
                   (nimag - (size_t)act * (size_t)ku) * sizeof(coeff_t));
        }

        st = dgsa_commit_result(res, u_bases, ku, trc_out, act, a0 * b0, rim, alias);
        if (u_bases != stack_u) free(u_bases);
        if (pairs != stack_p) free(pairs);
        return st;
    }
}

int dssoti_mul_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res){
    ord_t trc;
    if (a == NULL || b == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    trc = (a->trc_order > b->trc_order) ? a->trc_order : b->trc_order;
    return dgsa_mul_oo_trunc_to(a, b, trc, res);
}

dssotinum_t dssoti_mul_oo(const dssotinum_t* a, const dssotinum_t* b){
    dssotinum_t r = dssoti_init();
    if (dssoti_mul_oo_to(a, b, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_div_or_to(const dssotinum_t* a, coeff_t val, dssotinum_t* res){
    // A real division, as in the arrays: a * (1 / val) can differ in the last digit.
    int st;
    size_t i, n;
    if (a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = dssoti_copy_to(a, res);
    if (st != OTI_OK){ return st; }
    res->re /= val;
    n = (size_t)res->nbases * (size_t)res->act_order;
    for (i = 0; i < n; i++){
        res->p_im[i] /= val;
    }
    dgsm_trim_act_order(res);
    return OTI_OK;
}

dssotinum_t dssoti_div_or(const dssotinum_t* a, coeff_t val){
    dssotinum_t r = dssoti_init();
    if (dssoti_div_or_to(a, val, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

// Direct Order-Major Cauchy recurrence for r = 1 / b (or val / b).
static int dgsa_div_ro_impl(coeff_t val, const dssotinum_t* b, dssotinum_t* res){
    bases_t kb;
    ord_t trc, ab, p;
    coeff_t b0, inv_b0, r0;
    size_t nimag = 0;
    int alias, st;
    coeff_t* rim = NULL;

    if (b == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    kb  = b->nbases;
    trc = b->trc_order;
    ab  = (b->act_order < trc) ? b->act_order : trc;
    b0  = b->re;
    r0  = val / b0;

    if (kb == 0 || ab == 0 || trc == 0){
        st = dgsm_set_layout(res, b->p_bases, kb, trc);
        if (st != OTI_OK){ return st; }
        st = dssoti_nimag_checked(kb, trc, &nimag);
        if (st != OTI_OK){ return st; }
        if (nimag > 0){ memset(res->p_im, 0, nimag * sizeof(coeff_t)); }
        res->re        = r0;
        res->act_order = 0;
        return OTI_OK;
    }

    inv_b0 = 1.0 / b0;
    alias  = (res == b);
    st = dssoti_nimag_checked(kb, trc, &nimag);
    if (st != OTI_OK){ return st; }
    if (alias){
        sshelp_ws_t* ws = dssoti_ws();
        st = dgsm_ws_need(ws, nimag, 0, 0);
        if (st != OTI_OK){ return st; }
        rim = ws->p_coef;
    } else {
        st = dgsm_set_layout(res, b->p_bases, kb, trc);
        if (st != OTI_OK){ return st; }
        rim = res->p_im;
    }

    for (p = 1; p <= trc; p++){
        coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)kb;
        bases_t u;
        ord_t j, jhi = (p < ab) ? p : ab;

        if (p <= ab){
            const coeff_t* bp = b->p_im + (size_t)(p - 1u) * (size_t)kb;
            for (u = 0; u < kb; u++){ rp[u] = bp[u] * r0; }
        } else {
            for (u = 0; u < kb; u++){ rp[u] = 0.0; }
        }
        {
            ord_t jend = (jhi == p) ? (ord_t)(p - 1u) : jhi;
            for (j = 1; j <= jend; j++){
                const coeff_t* bj = b->p_im + (size_t)(j - 1u) * (size_t)kb;
                const coeff_t* rpj = rim + (size_t)(p - j - 1u) * (size_t)kb;
                for (u = 0; u < kb; u++){ rp[u] += bj[u] * rpj[u]; }
            }
        }
        for (u = 0; u < kb; u++){ rp[u] = -rp[u] * inv_b0; }
    }

    return dgsa_commit_result(res, b->p_bases, kb, trc, trc, r0, rim, alias);
}

int dssoti_inv_to(const dssotinum_t* a, dssotinum_t* res){
    return dgsa_div_ro_impl(1.0, a, res);
}

dssotinum_t dssoti_inv(const dssotinum_t* a){
    dssotinum_t r = dssoti_init();
    if (dssoti_inv_to(a, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_div_ro_to(coeff_t val, const dssotinum_t* a, dssotinum_t* res){
    return dgsa_div_ro_impl(val, a, res);
}

dssotinum_t dssoti_div_ro(coeff_t val, const dssotinum_t* a){
    dssotinum_t r = dssoti_init();
    if (dssoti_div_ro_to(val, a, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_div_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res){
    ord_t trc, aa, ab, p;
    bases_t ka, kb, ku;
    coeff_t a0, b0, r0, inv_b0;
    size_t nimag = 0;
    int st;

    if (a == NULL || b == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    trc = (a->trc_order > b->trc_order) ? a->trc_order : b->trc_order;
    aa  = (a->act_order < trc) ? a->act_order : trc;
    ab  = (b->act_order < trc) ? b->act_order : trc;
    ka  = a->nbases;
    kb  = b->nbases;
    a0  = a->re;
    b0  = b->re;
    r0  = a0 / b0;
    inv_b0 = 1.0 / b0;

    if (ab == 0 || kb == 0){
        return dssoti_div_or_to(a, b0, res);
    }

    if (dgsa_same_bases(a, b)){
        int alias = (res == a || res == b);
        coeff_t* rim = NULL;
        st = dssoti_nimag_checked(ka, trc, &nimag);
        if (st != OTI_OK){ return st; }
        if (alias){
            sshelp_ws_t* ws = dssoti_ws();
            st = dgsm_ws_need(ws, nimag, 0, 0);
            if (st != OTI_OK){ return st; }
            rim = ws->p_coef;
        } else {
            st = dgsm_set_layout(res, a->p_bases, ka, trc);
            if (st != OTI_OK){ return st; }
            rim = res->p_im;
        }

        /* Path 0: Direct Order-Major recurrence r_p = (a_p - sum_{j=1}^p b_j r_{p-j}) / b0 */
        for (p = 1; p <= trc; p++){
            coeff_t* rp = rim + (size_t)(p - 1u) * (size_t)ka;
            bases_t u;
            ord_t j, jhi = (p < ab) ? p : ab;
            ord_t jend = (jhi == p) ? (ord_t)(p - 1u) : jhi;

            if (p <= aa){
                const coeff_t* ap = a->p_im + (size_t)(p - 1u) * (size_t)ka;
                for (u = 0; u < ka; u++){ rp[u] = ap[u]; }
            } else {
                for (u = 0; u < ka; u++){ rp[u] = 0.0; }
            }
            if (p <= ab){
                const coeff_t* bp = b->p_im + (size_t)(p - 1u) * (size_t)ka;
                for (u = 0; u < ka; u++){ rp[u] -= bp[u] * r0; }
            }
            for (j = 1; j <= jend; j++){
                const coeff_t* bj = b->p_im + (size_t)(j - 1u) * (size_t)ka;
                const coeff_t* rpj = rim + (size_t)(p - j - 1u) * (size_t)ka;
                for (u = 0; u < ka; u++){ rp[u] -= bj[u] * rpj[u]; }
            }
            for (u = 0; u < ka; u++){ rp[u] *= inv_b0; }
        }
        return dgsa_commit_result(res, a->p_bases, ka, trc, trc, r0, rim, alias);
    }

    {
        /* Non-identical bases: compute inv(b) over trc, then mul(a, inv(b)). */
        dssotinum_t b_pad = dssoti_init();
        dssotinum_t invb  = dssoti_init();
        st = dssoti_copy_to(b, &b_pad);
        if (st == OTI_OK && trc > b_pad.trc_order){
            st = dssoti_reserve(&b_pad, b_pad.nbases, trc);
        }
        if (st == OTI_OK){
            st = dgsa_div_ro_impl(1.0, &b_pad, &invb);
        }
        dssoti_free(&b_pad);
        if (st == OTI_OK){
            ku = res->nbases;
            (void)ku;
            st = dgsa_mul_oo_trunc_to(a, &invb, trc, res);
        }
        dssoti_free(&invb);
        return st;
    }
}

dssotinum_t dssoti_div_oo(const dssotinum_t* a, const dssotinum_t* b){
    dssotinum_t r = dssoti_init();
    if (dssoti_div_oo_to(a, b, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_abs_to(const dssotinum_t* a, dssotinum_t* res){
    int st;
    if (a == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (a->re > 0.0){
        return dssoti_copy_to(a, res);
    }
    if (a->re < 0.0){
        return dssoti_neg_to(a, res);
    }
    /* a->re == 0.0: branch independently per basis on its first nonzero order. */
    st = dssoti_copy_to(a, res);
    if (st != OTI_OK){
        return st;
    }
    if (res->nbases > 0 && res->act_order > 0){
        bases_t u, k = res->nbases;
        ord_t p;
        for (u = 0; u < k; u++){
            int neg = 0;
            for (p = 1; p <= res->act_order; p++){
                coeff_t v = res->p_im[dssoti_im_index(k, p, u)];
                if (v != 0.0){
                    neg = (v < 0.0);
                    break;
                }
            }
            if (neg){
                for (p = 1; p <= res->act_order; p++){
                    res->p_im[dssoti_im_index(k, p, u)] = -res->p_im[dssoti_im_index(k, p, u)];
                }
            }
        }
    }
    res->re = fabs(a->re);
    return OTI_OK;
}

dssotinum_t dssoti_abs(const dssotinum_t* a){
    dssotinum_t r = dssoti_init();
    if (dssoti_abs_to(a, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}

int dssoti_pow_oo_to(const dssotinum_t* a, const dssotinum_t* b, dssotinum_t* res){
    dssotinum_t lna = dssoti_init();
    dssotinum_t prod = dssoti_init();
    ord_t trc;
    int st;

    if (a == NULL || b == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (b->nbases == 0 || b->act_order == 0){
        return dssoti_pow_to(a, b->re, res);
    }
    trc = (a->trc_order > b->trc_order) ? a->trc_order : b->trc_order;
    st = dssoti_log_to(a, &lna);
    if (st == OTI_OK && lna.trc_order < trc){
        st = dssoti_reserve(&lna, lna.nbases, trc);
    }
    if (st == OTI_OK){
        st = dgsa_mul_oo_trunc_to(&lna, b, trc, &prod);
    }
    dssoti_free(&lna);
    if (st == OTI_OK){
        st = dssoti_exp_to(&prod, res);
    }
    dssoti_free(&prod);
    return st;
}

dssotinum_t dssoti_pow_oo(const dssotinum_t* a, const dssotinum_t* b){
    dssotinum_t r = dssoti_init();
    if (dssoti_pow_oo_to(a, b, &r) != OTI_OK){ dssoti_free(&r); return dgsm_nan(); }
    return r;
}
