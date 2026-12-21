// Diagonal dense Gauss-point wrappers (feoarrd_t): shares feoarrdss_* with OTI_META_DIAG_DENSE.
// Unity-included from src/c/diagonal/dense.c; static prefix: dgdg_.

static inline int dgdg_make_dss_view(const dotinum_t* src, bases_t* stk, bases_t** heap,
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

int feoarrd_zeros_to(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip,
                     ord_t trc_order, feoarrd_t* res){
    return feoarrdss_zeros_kind_to(OTI_META_DIAG_DENSE, NULL, nact, nrows, ncols, nip,
                                   trc_order, res);
}

feoarrd_t feoarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, uint64_t nip,
                        ord_t trc_order){
    feoarrd_t fe = feoarrdss_init();
    if (feoarrd_zeros_to(nact, nrows, ncols, nip, trc_order, &fe) != OTI_OK){
        feoarrdss_free(&fe);
    }
    return fe;
}

int feoarrd_grow(bases_t nact, ord_t trc_order, feoarrd_t* fe){
    bases_t stk[128], *pb = stk, u;
    int st;
    if (fe == NULL){ return OTI_ERR_ARGUMENT; }
    if (nact > 128){
        pb = (bases_t*)malloc((size_t)nact * sizeof(bases_t));
        if (pb == NULL){ return OTI_ERR_MEMORY; }
    }
    for (u = 0; u < nact; u++){ pb[u] = (bases_t)(u + 1u); }
    st = feoarrdss_grow((nact > 0) ? pb : NULL, nact, trc_order, fe);
    if (pb != stk){ free(pb); }
    return st;
}

int feoarrd_set_ijk_o(const dotinum_t* num, uint64_t i, uint64_t j, uint64_t ip, feoarrd_t* fe){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdg_make_dss_view(num, stk, &heap, &v);
    if (st == OTI_OK){ st = feoarrdss_set_ijk_o(&v, i, j, ip, fe); }
    free(heap);
    return st;
}

int feoarrd_from_doti_to(const dotinum_t* num, uint64_t nip, feoarrd_t* res){
    oarrd_t sc = oarrd_init();
    int st;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = feoarrdss_from_oarrdss_to(&sc, nip, res); }
    oarrdss_free(&sc);
    return st;
}

int feoarrd_sum_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL || a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sum_OO_to(&sc, &a->arr, &res->arr); }
    oarrdss_free(&sc);
    return st;
}
int feoarrd_sub_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL || a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sub_OO_to(&sc, &a->arr, &res->arr); }
    oarrdss_free(&sc);
    return st;
}
int feoarrd_sub_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL || a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sub_OO_to(&a->arr, &sc, &res->arr); }
    oarrdss_free(&sc);
    return st;
}
int feoarrd_mul_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL || a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_mul_OO_to(&sc, &a->arr, &res->arr); }
    oarrdss_free(&sc);
    return st;
}
int feoarrd_div_oO_to(const dotinum_t* num, const feoarrd_t* a, feoarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL || a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_div_OO_to(&sc, &a->arr, &res->arr); }
    oarrdss_free(&sc);
    return st;
}
int feoarrd_div_Oo_to(const feoarrd_t* a, const dotinum_t* num, feoarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL || a == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_div_OO_to(&a->arr, &sc, &res->arr); }
    oarrdss_free(&sc);
    return st;
}
