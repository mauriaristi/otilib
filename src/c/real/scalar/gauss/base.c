// Real Gauss scalar (fednum_t) backed by ndarr_t with shape (nip,), OTI_F64, contiguous.

// ****************************************************************************************************
static inline int rfns_same_nip(const fednum_t* a, const fednum_t* b){

    return (a != NULL && b != NULL && fednum_nip(a) == fednum_nip(b));

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
static inline int rfns_writable(const fednum_t* a){

    return (a != NULL && (a->nd.flags & ND_WRITEABLE) != 0);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fednum_init(void){

    fednum_t res;

    nd_init_empty(&res.nd);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_free(fednum_t* num){

    if (num != NULL){

        nd_release(&num->nd);

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fednum_createEmpty(uint64_t nip){

    fednum_t res;
    int64_t  shape[1];

    nd_init_empty(&res.nd);

    if (nip == 0 || nip > (uint64_t)INT64_MAX){

        return res;

    }

    shape[0] = (int64_t)nip;

    if (nd_alloc(NULL, OTI_F64, 1, shape, ND_LAYOUT_F, 0, &res.nd) != OTI_OK){

        nd_init_empty(&res.nd);

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fednum_zeros(uint64_t nip){

    fednum_t res;
    int64_t  shape[1];

    nd_init_empty(&res.nd);

    if (nip == 0 || nip > (uint64_t)INT64_MAX){

        return res;

    }

    shape[0] = (int64_t)nip;

    if (nd_alloc(NULL, OTI_F64, 1, shape, ND_LAYOUT_F, ND_ALLOC_ZERO, &res.nd) != OTI_OK){

        nd_init_empty(&res.nd);

    }

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fednum_empty_like(fednum_t* src){

    if (src == NULL){

        return fednum_init();

    }

    return fednum_createEmpty(fednum_nip(src));

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
fednum_t fednum_copy(fednum_t* src){

    fednum_t res = fednum_init();

    if (src == NULL){

        return res;

    }

    res = fednum_createEmpty(fednum_nip(src));
    fednum_copy_to(src, &res);

    return res;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_copy_to(fednum_t* src, fednum_t* dst){

    int64_t        nip, i, ss, ds;
    const coeff_t* sd;
    coeff_t*       dd;
    int            share;

    if (!rfns_same_nip(src, dst) || !rfns_writable(dst) || src == dst){

        return;

    }

    nip = (int64_t)fednum_nip(src);

    if (nip == 0){

        return;

    }

    sd = fednum_data(src);
    dd = fednum_data(dst);

    if (sd == NULL || dd == NULL){

        return;

    }

    ss = src->nd.strides[0];
    ds = dst->nd.strides[0];

    if (ss == 1 && ds == 1){

        memmove(dd, sd, (size_t)nip * sizeof(coeff_t));
        return;

    }

    share = nd_may_share_memory(&src->nd, &dst->nd);

    if (share == ND_SHARE_EXACT){

        return;

    }

    if (share == ND_SHARE_MAYBE){

        fednum_t tmp = fednum_createEmpty((uint64_t)nip);

        if (fednum_data(&tmp) != NULL){

            fednum_copy_to(src, &tmp);
            fednum_copy_to(&tmp, dst);

        }

        fednum_free(&tmp);
        return;

    }

    for (i = 0; i < nip; i++){

        dd[i * ds] = sd[i * ss];

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_set_f(fednum_t* num, fednum_t* res){

    fednum_copy_to(num, res);

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_set_r(coeff_t num, fednum_t* res){

    int64_t  nip, i, rs;
    coeff_t* rd;

    if (!rfns_writable(res)){

        return;

    }

    nip = (int64_t)fednum_nip(res);

    if (nip == 0){

        return;

    }

    rd = fednum_data(res);

    if (rd == NULL){

        return;

    }

    rs = res->nd.strides[0];

    for (i = 0; i < nip; i++){

        rd[i * rs] = num;

    }

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_set_item_k_r(coeff_t num, uint64_t k, fednum_t* res){

    coeff_t* rd;

    if (!rfns_writable(res) || k >= fednum_nip(res)){

        return;

    }

    rd = fednum_data(res);

    if (rd == NULL){

        return;

    }

    rd[(int64_t)k * res->nd.strides[0]] = num;

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
coeff_t fednum_get_item_k(fednum_t* num, uint64_t k){

    const coeff_t* nd;

    if (num == NULL || k >= fednum_nip(num)){

        return NAN;

    }

    nd = fednum_data(num);

    if (nd == NULL){

        return NAN;

    }

    return nd[(int64_t)k * num->nd.strides[0]];

}
// ----------------------------------------------------------------------------------------------------

// ****************************************************************************************************
void fednum_get_item_k_to(fednum_t* num, uint64_t k, coeff_t* res){

    const coeff_t* nd;

    if (res == NULL){

        return;

    }

    if (num == NULL || k >= fednum_nip(num)){

        *res = NAN;
        return;

    }

    nd = fednum_data(num);

    if (nd == NULL){

        *res = NAN;
        return;

    }

    *res = nd[(int64_t)k * num->nd.strides[0]];

}
// ----------------------------------------------------------------------------------------------------
