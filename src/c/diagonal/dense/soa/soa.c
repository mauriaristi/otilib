// Diagonal dense SoA wrappers (oarrd_t): zero duplicated kernels, OTI_META_DIAG_DENSE.
// Unity-included from src/c/diagonal/dense.c; static prefix: dgdo_.

static inline int dgdo_make_dss_view(const dotinum_t* src, bases_t* stk, bases_t** heap,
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

oarrd_t oarrd_init(void){
    oarrd_t a;
    oarrdss_init_empty(&a);
    return a;
}

int oarrd_zeros_nd_to(bases_t nact, int32_t ndim, const int64_t* shape, int32_t layout,
                      ord_t trc_order, oarrd_t* res){
    return oarrdss_zeros_nd_kind_to(OTI_META_DIAG_DENSE, NULL, nact, ndim, shape, layout,
                                    trc_order, res);
}

oarrd_t oarrd_zeros(bases_t nact, uint64_t nrows, uint64_t ncols, ord_t trc_order){
    oarrd_t a;
    int64_t sh[2];
    oarrdss_init_empty(&a);
    if (nrows > (uint64_t)INT64_MAX || ncols > (uint64_t)INT64_MAX){
        return a;
    }
    sh[0] = (int64_t)nrows;
    sh[1] = (int64_t)ncols;
    if (oarrd_zeros_nd_to(nact, 2, sh, ND_LAYOUT_F, trc_order, &a) != OTI_OK){
        oarrdss_free(&a);
    }
    return a;
}

int oarrd_from_real_nd_to(const ndarr_t* data, ord_t trc_order, int32_t layout, oarrd_t* res){
    return oarrdss_from_real_nd_kind_to(data, OTI_META_DIAG_DENSE, trc_order, layout, res);
}

oarrd_t oarrd_from_real(const coeff_t* data, uint64_t nrows, uint64_t ncols, ord_t trc_order){
    oarrd_t a = oarrd_zeros(0, nrows, ncols, trc_order);
    if (data != NULL && oarrdss_size(&a) > 0 && oarrdss_data(&a) != NULL){
        memcpy(oarrdss_data(&a), data, (size_t)oarrdss_size(&a) * sizeof(coeff_t));
    }
    return a;
}

oarrd_t oarrd_eye(uint64_t n, ord_t trc_order){
    oarrd_t a = oarrd_zeros(0, n, n, trc_order);
    coeff_t* d = oarrdss_data(&a);
    uint64_t i;
    if (d != NULL && oarrdss_size(&a) > 0){
        for (i = 0; i < n; i++){ d[i + i * n] = 1.0; }
    }
    return a;
}

int oarrd_reserve(oarrd_t* arr, bases_t cap, uint64_t nrows, uint64_t ncols, ord_t trc_order){
    return oarrdss_reserve_kind(arr, OTI_META_DIAG_DENSE, cap, nrows, ncols, trc_order);
}

int oarrd_add_bases(bases_t nact, oarrd_t* arr){
    bases_t stk[128], *pb = stk, u;
    int st;
    if (arr == NULL){ return OTI_ERR_ARGUMENT; }
    if (nact <= oarrdss_nbases(arr)){ return OTI_OK; }
    if (nact > 128){
        pb = (bases_t*)malloc((size_t)nact * sizeof(bases_t));
        if (pb == NULL){ return OTI_ERR_MEMORY; }
    }
    for (u = 0; u < nact; u++){ pb[u] = (bases_t)(u + 1u); }
    st = oarrdss_add_bases(pb, nact, arr);
    if (pb != stk){ free(pb); }
    return st;
}

int oarrd_from_doti_to(const dotinum_t* num, oarrd_t* res){
    int st;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    st = oarrd_zeros_nd_to(num->nact, 0, NULL, ND_LAYOUT_F, num->trc_order, res);
    if (st == OTI_OK){
        coeff_t* d = oarrdss_data(res);
        d[0] = num->re;
        if (num->nact > 0 && num->p_im != NULL && num->act_order > 0){
            ord_t act = (num->act_order <= num->trc_order) ? num->act_order : num->trc_order;
            memcpy(d + 1, num->p_im, (size_t)act * (size_t)num->nact * sizeof(coeff_t));
            oarrdss_set_act_order(res, act);
        }
    }
    return st;
}

int oarrd_get_item_to(uint64_t i, uint64_t j, const oarrd_t* arr, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st = oarrdss_get_item_to(i, j, arr, &tmp);
    if (st == OTI_OK){ st = doti_from_dssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}
dotinum_t oarrd_get_item(uint64_t i, uint64_t j, const oarrd_t* arr){
    dotinum_t r = doti_init();
    if (oarrd_get_item_to(i, j, arr, &r) != OTI_OK){ doti_free(&r); }
    return r;
}

int oarrd_get_elem_to(const oarrd_t* arr, int32_t n, const int64_t* index, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st = oarrdss_get_elem_to(arr, n, index, &tmp);
    if (st == OTI_OK){ st = doti_from_dssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}

int oarrd_set_item(const dotinum_t* num, uint64_t i, uint64_t j, oarrd_t* arr){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdo_make_dss_view(num, stk, &heap, &v);
    if (st == OTI_OK){ st = oarrdss_set_item(&v, i, j, arr); }
    free(heap);
    return st;
}

int oarrd_index_set_o(oarrd_t* dst, int32_t nidx, const nd_index_t* idx, const dotinum_t* num){
    bases_t stk[128], *heap = NULL;
    dssotinum_t v;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdo_make_dss_view(num, stk, &heap, &v);
    if (st == OTI_OK){ st = oarrdss_index_set_o(dst, nidx, idx, &v); }
    free(heap);
    return st;
}

int oarrd_sum_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sum_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrd_sub_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sub_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrd_sub_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_sub_OO_to(arr1, &sc, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrd_mul_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_mul_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrd_div_oO_to(const dotinum_t* num, const oarrd_t* arr1, oarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_div_OO_to(&sc, arr1, res); }
    oarrdss_free(&sc);
    return st;
}
int oarrd_div_Oo_to(const oarrd_t* arr1, const dotinum_t* num, oarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){ st = oarrdss_div_OO_to(arr1, &sc, res); }
    oarrdss_free(&sc);
    return st;
}

int oarrd_det_ex_to(const oarrd_t* A, int32_t singular, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st = oarrdss_det_ex_to(A, singular, &tmp);
    if (st == OTI_OK){ st = doti_from_dssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}
int oarrd_det_to(const oarrd_t* A, dotinum_t* res){
    return oarrd_det_ex_to(A, OARR_DET_ERROR, res);
}

int oarrd_dot_product_OO_to(const oarrd_t* A, const oarrd_t* B, dotinum_t* res){
    dssotinum_t tmp = dssoti_init();
    int st = oarrdss_dot_product_OO_to(A, B, &tmp);
    if (st == OTI_OK){ st = doti_from_dssoti_to(&tmp, res); }
    dssoti_free(&tmp);
    return st;
}

int oarrd_interp1d_o_to(const oarrd_t* xvals, const oarrd_t* yvals, const dotinum_t* x,
                        dotinum_t* res){
    bases_t stk[128], *heap = NULL;
    dssotinum_t vx, vr = dssoti_init();
    int st;
    if (x == NULL){ return OTI_ERR_ARGUMENT; }
    st = dgdo_make_dss_view(x, stk, &heap, &vx);
    if (st == OTI_OK){ st = oarrdss_interp1d_o_to(xvals, yvals, &vx, &vr); }
    if (st == OTI_OK){ st = doti_from_dssoti_to(&vr, res); }
    dssoti_free(&vr);
    free(heap);
    return st;
}

int doti_rom_eval_oti_to(const dotinum_t* num, const bases_t* bases, bases_t nb,
                         const oarrd_t* const* deltas, ord_t trc_out, oarrd_t* res){
    oarrd_t sc;
    int st;
    if (num == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    oarrdss_init_empty(&sc);
    st = oarrd_from_doti_to(num, &sc);
    if (st == OTI_OK){
        st = oarrdss_rom_eval_oti_to(&sc, bases, nb, deltas, trc_out, OTI_ROM_OUTER, res);
    }
    oarrdss_free(&sc);
    return st;
}

// Conversions producing OTI_META_DIAG_DENSE oarrd_t.
int oarrd_from_oarrdss_to(const oarrdss_t* src, oarrd_t* res){
    oarrdss_t packed;
    const oarrdss_t* a = src;
    int64_t sh[OTI_ND_MAXDIM];
    int32_t d, nd;
    bases_t k, nact = 0, u;
    ord_t trc, act, p;
    uint64_t sz;
    int st;

    if (src == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (oarrdss_is_dense(src)){ return oarrdss_copy_to(src, res); }

    oarrdss_init_empty(&packed);
    if (!oarrdss_owns(src) || (src->flags & OARR_CANON) == 0){
        st = oarrdss_copy_to(src, &packed);
        if (st != OTI_OK){ return st; }
        a = &packed;
    }

    nd  = oarrdss_ndim(a);
    k   = oarrdss_nbases(a);
    trc = oarrdss_trc_order(a);
    act = oarrdss_act_order(a);
    if (act > trc){ act = trc; }
    sz  = oarrdss_size(a);
    if (k > 0){ nact = oarrdss_bases(a)[k - 1u]; }
    for (d = 0; d < nd; d++){ sh[d] = oarrdss_shape(a, d); }

    st = oarrd_zeros_nd_to(nact, nd, sh, ND_LAYOUT_F, trc, res);
    if (st == OTI_OK && sz > 0){
        const coeff_t* sd = oarrdss_data(a);
        coeff_t* rd = oarrdss_data(res);
        memcpy(rd, sd, (size_t)sz * sizeof(coeff_t));
        for (p = 1; p <= act; p++){
            for (u = 0; u < k; u++){
                bases_t b = oarrdss_bases(a)[u];
                memcpy(rd + oarrdss_block_index(nact, p, (bases_t)(b - 1u)) * sz,
                       sd + oarrdss_block_index(k, p, u) * sz,
                       (size_t)sz * sizeof(coeff_t));
            }
        }
        oarrdss_set_act_order(res, act);
    }
    oarrdss_free(&packed);
    return st;
}

int oarrd_to_oarrdss_to(const oarrd_t* src, oarrdss_t* res){
    int64_t sh[OTI_ND_MAXDIM];
    bases_t stk[128], *pb = stk, k, u;
    int32_t d, nd;
    ord_t trc, act;
    uint64_t sz;
    int st;
    if (src == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    if (!oarrdss_is_dense(src)){ return oarrdss_copy_to(src, res); }
    nd  = oarrdss_ndim(src);
    k   = oarrdss_nbases(src);
    trc = oarrdss_trc_order(src);
    act = oarrdss_act_order(src);
    sz  = oarrdss_size(src);
    for (d = 0; d < nd; d++){ sh[d] = oarrdss_shape(src, d); }
    if (k > 128){
        pb = (bases_t*)malloc((size_t)k * sizeof(bases_t));
        if (pb == NULL){ return OTI_ERR_MEMORY; }
    }
    for (u = 0; u < k; u++){ pb[u] = (bases_t)(u + 1u); }
    st = oarrdss_zeros_nd_to((k > 0) ? pb : NULL, k, nd, sh, ND_LAYOUT_F, trc, res);
    if (pb != stk){ free(pb); }
    if (st == OTI_OK && sz > 0){
        size_t nblk = (size_t)(1u + (uint64_t)k * (uint64_t)trc);
        memcpy(oarrdss_data(res), oarrdss_data(src), nblk * (size_t)sz * sizeof(coeff_t));
        oarrdss_set_act_order(res, act);
    }
    return st;
}

int oarrd_from_oarr_to(const oarr_t* src, oarrd_t* res){
    oarrdss_t tmp;
    int st;
    oarrdss_init_empty(&tmp);
    st = oarrdss_from_oarr_to(src, &tmp);
    if (st == OTI_OK){ st = oarrd_from_oarrdss_to(&tmp, res); }
    oarrdss_free(&tmp);
    return st;
}

int oarrd_from_oarrss_to(const oarrss_t* src, oarrd_t* res){
    oarrdss_t tmp;
    int st;
    oarrdss_init_empty(&tmp);
    st = oarrdss_from_oarrss_to(src, &tmp);
    if (st == OTI_OK){ st = oarrd_from_oarrdss_to(&tmp, res); }
    oarrdss_free(&tmp);
    return st;
}

int oarrd_from_arrso_to(const arrso_t* src, oarrd_t* res){
    oarrdss_t tmp;
    int st;
    oarrdss_init_empty(&tmp);
    st = oarrdss_from_arrso_to(src, &tmp);
    if (st == OTI_OK){ st = oarrd_from_oarrdss_to(&tmp, res); }
    oarrdss_free(&tmp);
    return st;
}

oarrd_t oarrd_from_arrso(const arrso_t* src){
    oarrd_t a;
    oarrdss_init_empty(&a);
    if (oarrd_from_arrso_to(src, &a) != OTI_OK){ oarrdss_free(&a); }
    return a;
}

int oarrd_from_arrso_pruned(const arrso_t* arr, int32_t lk, bases_t nact, oarrd_t* res){
    bases_t stk[128], *pb = stk, u;
    oarrdss_t tmp;
    int st;
    if (nact > 128){
        pb = (bases_t*)malloc((size_t)nact * sizeof(bases_t));
        if (pb == NULL){ return OTI_ERR_MEMORY; }
    }
    for (u = 0; u < nact; u++){ pb[u] = (bases_t)(u + 1u); }
    oarrdss_init_empty(&tmp);
    st = oarrdss_from_arrso_pruned(arr, lk, (nact > 0) ? pb : NULL, nact, &tmp);
    if (pb != stk){ free(pb); }
    if (st == OTI_OK){ st = oarrd_from_oarrdss_to(&tmp, res); }
    oarrdss_free(&tmp);
    return st;
}
