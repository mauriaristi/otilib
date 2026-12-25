// Binary I/O ('OTG' v1, DGIO_SUB_DENSE, 0 label bytes) for diagonal dense scalars and arrays.
// Reuses dssoti_save/read and oarrdss_save/read directly via zero-copy view / OTI_META_DIAG_DENSE.
// Unity-included from src/c/diagonal/dense.c; static prefix: dgdi_.

static inline void dgdi_as_dss_view(const dotinum_t* src, dssotinum_t* v){
    v->re        = src->re;
    v->p_im      = src->p_im;
    v->p_bases   = NULL;
    v->nbases    = src->nact;
    v->cap_bases = src->cap_nact;
    v->act_order = src->act_order;
    v->trc_order = src->trc_order;
    v->flag      = 0;
}

int doti_save(const char* filename, const dotinum_t* num){
    dssotinum_t v;
    if (num == NULL){ return DGIO_ERR_ARGUMENT; }
    dgdi_as_dss_view(num, &v);
    return dssoti_save(filename, &v);
}

int doti_read(const char* filename, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st;
    if (res == NULL){ return DGIO_ERR_ARGUMENT; }
    *res = doti_init();
    st = dssoti_read(filename, &tmp);
    if (st == DGIO_OK){
        st = (doti_from_dssoti_to(&tmp, res) == OTI_OK) ? DGIO_OK : DGIO_ERR_IO;
    }
    dssoti_free(&tmp);
    return st;
}

int oarrd_save(const char* filename, const oarrd_t* src){
    return oarrdss_save(filename, src);
}

int oarrd_read(const char* filename, oarrd_t* res){
    oarrdss_t tmp;
    int st;
    if (res == NULL){ return DGIO_ERR_ARGUMENT; }
    oarrdss_init_empty(res);
    oarrdss_init_empty(&tmp);
    st = oarrdss_read(filename, &tmp);
    if (st == DGIO_OK){
        if (oarrdss_is_dense(&tmp)){
            *res = tmp;
            return DGIO_OK;
        }
        st = (oarrd_from_oarrdss_to(&tmp, res) == OTI_OK) ? DGIO_OK : DGIO_ERR_IO;
    }
    oarrdss_free(&tmp);
    return st;
}

int arrdo_save(const char* filename, const arrdo_t* src){
    arrdss_t tmp;
    uint64_t i, sz;
    int st;
    if (src == NULL){ return DGIO_ERR_ARGUMENT; }
    arrdss_init_empty(&tmp);
    st = arrdss_zeros_nd_to(src->elems.ndim, src->elems.shape, 0, &tmp);
    if (st != OTI_OK){ return DGIO_ERR_IO; }
    sz = arrdo_size(src);
    {
        const dotinum_t* sd = arrdo_data(src);
        dssotinum_t* td = arrdss_data(&tmp);
        for (i = 0; i < sz; i++){
            dgdi_as_dss_view(&sd[i], &td[i]);
        }
    }
    st = arrdss_save(filename, &tmp);
    arrdss_free(&tmp);
    return st;
}

int arrdo_read(const char* filename, arrdo_t* res){
    arrdss_t tmp;
    arrdo_t out;
    uint64_t i, sz;
    int st;
    if (res == NULL){ return DGIO_ERR_ARGUMENT; }
    arrdo_init_empty(res);
    arrdss_init_empty(&tmp);
    st = arrdss_read(filename, &tmp);
    if (st != DGIO_OK){
        return st;
    }
    out = arrdo_init();
    if (dgdaos_alloc_nd(tmp.elems.ndim, tmp.elems.shape, 0, &out) != OTI_OK){
        arrdss_free(&tmp);
        return DGIO_ERR_IO;
    }
    sz = arrdss_size(&tmp);
    {
        const dssotinum_t* td = arrdss_data(&tmp);
        dotinum_t* od = arrdo_data(&out);
        for (i = 0; i < sz; i++){
            if (doti_from_dssoti_to(&td[i], &od[i]) != OTI_OK){
                arrdo_free(&out);
                arrdss_free(&tmp);
                return DGIO_ERR_IO;
            }
        }
    }
    arrdss_free(&tmp);
    *res = out;
    return DGIO_OK;
}
