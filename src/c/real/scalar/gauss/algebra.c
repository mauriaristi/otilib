// Real Gauss scalar (fednum_t) elementwise algebra over ndarr_t.

// 1. Elementwise operations.
// 1.1. Negation.
// ****************************************************************************************************
fednum_t fednum_neg(fednum_t* num){

    fednum_t res = fednum_empty_like(num);

    fednum_neg_to(num, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_neg_to(fednum_t* num, fednum_t* res){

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
            fednum_neg_to(num, &tmp);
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

        rd[i * rs] = -xd[i * xs];

    }

}
// ----------------------------------------------------------------------------------------------------

#define RFNS_DEF_EW_ff(name, op)                                                                    \
    fednum_t fednum_##name##_ff(fednum_t* lhs, fednum_t* rhs){                                      \
        fednum_t res = fednum_empty_like(lhs);                                                      \
        fednum_##name##_ff_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fednum_##name##_ff_to(fednum_t* lhs, fednum_t* rhs, fednum_t* res){                        \
        int64_t        nip, i, ls, xs, rs;                                                          \
        const coeff_t* ld;                                                                          \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfns_same_nip(lhs, rhs) || !rfns_same_nip(rhs, res) || !rfns_writable(res)){ return; } \
        nip = (int64_t)fednum_nip(res);                                                             \
        if (nip == 0){ return; }                                                                    \
        if (nd_may_share_memory(&lhs->nd, &res->nd) == ND_SHARE_MAYBE ||                            \
            nd_may_share_memory(&rhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fednum_t tmp = fednum_createEmpty((uint64_t)nip);                                       \
            if (fednum_data(&tmp) != NULL){                                                         \
                fednum_##name##_ff_to(lhs, rhs, &tmp);                                              \
                fednum_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fednum_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        ld = fednum_data(lhs); xd = fednum_data(rhs); rd = fednum_data(res);                        \
        if (ld == NULL || xd == NULL || rd == NULL){ return; }                                      \
        ls = lhs->nd.strides[0]; xs = rhs->nd.strides[0]; rs = res->nd.strides[0];                  \
        for (i = 0; i < nip; i++){ rd[i * rs] = (ld[i * ls] op xd[i * xs]); }                       \
    }

#define RFNS_DEF_EW_rf(name, op)                                                                    \
    fednum_t fednum_##name##_rf(coeff_t lhs, fednum_t* rhs){                                        \
        fednum_t res = fednum_empty_like(rhs);                                                      \
        fednum_##name##_rf_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fednum_##name##_rf_to(coeff_t lhs, fednum_t* rhs, fednum_t* res){                          \
        int64_t        nip, i, xs, rs;                                                              \
        const coeff_t* xd;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfns_same_nip(rhs, res) || !rfns_writable(res)){ return; }                             \
        nip = (int64_t)fednum_nip(res);                                                             \
        if (nip == 0){ return; }                                                                    \
        if (nd_may_share_memory(&rhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fednum_t tmp = fednum_createEmpty((uint64_t)nip);                                       \
            if (fednum_data(&tmp) != NULL){                                                         \
                fednum_##name##_rf_to(lhs, rhs, &tmp);                                              \
                fednum_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fednum_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        xd = fednum_data(rhs); rd = fednum_data(res);                                               \
        if (xd == NULL || rd == NULL){ return; }                                                    \
        xs = rhs->nd.strides[0]; rs = res->nd.strides[0];                                           \
        for (i = 0; i < nip; i++){ rd[i * rs] = (lhs op xd[i * xs]); }                              \
    }

#define RFNS_DEF_EW_fr(name, op)                                                                    \
    fednum_t fednum_##name##_fr(fednum_t* lhs, coeff_t rhs){                                        \
        fednum_t res = fednum_empty_like(lhs);                                                      \
        fednum_##name##_fr_to(lhs, rhs, &res);                                                      \
        return res;                                                                                 \
    }                                                                                               \
    void fednum_##name##_fr_to(fednum_t* lhs, coeff_t rhs, fednum_t* res){                          \
        int64_t        nip, i, ls, rs;                                                              \
        const coeff_t* ld;                                                                          \
        coeff_t*       rd;                                                                          \
        if (!rfns_same_nip(lhs, res) || !rfns_writable(res)){ return; }                             \
        nip = (int64_t)fednum_nip(res);                                                             \
        if (nip == 0){ return; }                                                                    \
        if (nd_may_share_memory(&lhs->nd, &res->nd) == ND_SHARE_MAYBE){                             \
            fednum_t tmp = fednum_createEmpty((uint64_t)nip);                                       \
            if (fednum_data(&tmp) != NULL){                                                         \
                fednum_##name##_fr_to(lhs, rhs, &tmp);                                              \
                fednum_copy_to(&tmp, res);                                                          \
            }                                                                                       \
            fednum_free(&tmp);                                                                      \
            return;                                                                                 \
        }                                                                                           \
        ld = fednum_data(lhs); rd = fednum_data(res);                                               \
        if (ld == NULL || rd == NULL){ return; }                                                    \
        ls = lhs->nd.strides[0]; rs = res->nd.strides[0];                                           \
        for (i = 0; i < nip; i++){ rd[i * rs] = (ld[i * ls] op rhs); }                              \
    }

// 1.2. Addition.
RFNS_DEF_EW_ff(sum, +)
RFNS_DEF_EW_rf(sum, +)

// 1.3. Subtraction.
RFNS_DEF_EW_ff(sub, -)
RFNS_DEF_EW_rf(sub, -)
RFNS_DEF_EW_fr(sub, -)

// 1.4. Multiplication.
RFNS_DEF_EW_ff(mul, *)
RFNS_DEF_EW_rf(mul, *)

// 1.5. Division.
RFNS_DEF_EW_ff(div, /)
RFNS_DEF_EW_rf(div, /)
RFNS_DEF_EW_fr(div, /)

#undef RFNS_DEF_EW_ff
#undef RFNS_DEF_EW_rf
#undef RFNS_DEF_EW_fr
