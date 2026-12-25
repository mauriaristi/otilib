// Diagonal dense LIL triplet builder of dotinum_t -> OTI_META_DIAG_DENSE csrd_t.
// Unity-included from src/c/diagonal/dense.c; static prefix: dgdc_.

static inline uint64_t dgdc_hash(uint64_t r, uint64_t c){
    uint64_t h = r * 11400714819323198485ULL ^ (c * 14029467366897019727ULL);
    h ^= h >> 30;
    h *= 0xbf58476d1ce4e5b9ULL;
    h ^= h >> 27;
    h *= 0x94d049bb133111ebULL;
    return h ^ (h >> 31);
}

static int dgdc_rehash(lild_t* lil, uint64_t new_nslot){
    uint64_t* tab = (uint64_t*)calloc((size_t)new_nslot, sizeof(uint64_t));
    uint64_t e, mask = new_nslot - 1u;
    if (tab == NULL){ return OTI_ERR_MEMORY; }
    for (e = 0; e < lil->nnz; e++){
        uint64_t s = dgdc_hash(lil->p_row[e], lil->p_col[e]) & mask;
        while (tab[s] != 0){ s = (s + 1u) & mask; }
        tab[s] = e + 1u;
    }
    free(lil->p_slot);
    lil->p_slot = tab;
    lil->nslot  = new_nslot;
    return CSRDSS_OK;
}

static uint64_t dgdc_find(const lild_t* lil, uint64_t r, uint64_t c){
    uint64_t mask, s;
    if (lil->nslot == 0){ return 0; }
    mask = lil->nslot - 1u;
    s = dgdc_hash(r, c) & mask;
    while (lil->p_slot[s] != 0){
        uint64_t idx = lil->p_slot[s] - 1u;
        if (lil->p_row[idx] == r && lil->p_col[idx] == c){
            return lil->p_slot[s];
        }
        s = (s + 1u) & mask;
    }
    return 0;
}

static int dgdc_insert(lild_t* lil, uint64_t r, uint64_t c, uint64_t* out_idx){
    uint64_t slot = dgdc_find(lil, r, c);
    if (slot != 0){
        *out_idx = slot - 1u;
        return 0;
    }
    if (lil->nnz >= lil->cap){
        uint64_t ncap = (lil->cap == 0) ? 16u : lil->cap * 2u;
        dotinum_t* nv = (dotinum_t*)realloc(lil->p_val, (size_t)ncap * sizeof(dotinum_t));
        uint64_t*  nr = (uint64_t*)realloc(lil->p_row, (size_t)ncap * sizeof(uint64_t));
        uint64_t*  nc = (uint64_t*)realloc(lil->p_col, (size_t)ncap * sizeof(uint64_t));
        if (nv == NULL || nr == NULL || nc == NULL){
            if (nv != NULL){ lil->p_val = nv; }
            if (nr != NULL){ lil->p_row = nr; }
            if (nc != NULL){ lil->p_col = nc; }
            return OTI_ERR_MEMORY;
        }
        lil->p_val = nv;
        lil->p_row = nr;
        lil->p_col = nc;
        lil->cap   = ncap;
    }
    if (lil->nslot == 0 || (lil->nnz + 1u) * 10u >= lil->nslot * 7u){
        uint64_t ns = (lil->nslot == 0) ? 32u : lil->nslot * 2u;
        int st = dgdc_rehash(lil, ns);
        if (st != CSRDSS_OK){ return st; }
    }
    {
        uint64_t idx = lil->nnz++;
        uint64_t mask = lil->nslot - 1u;
        uint64_t s = dgdc_hash(r, c) & mask;
        while (lil->p_slot[s] != 0){ s = (s + 1u) & mask; }
        lil->p_slot[s] = idx + 1u;
        lil->p_row[idx] = r;
        lil->p_col[idx] = c;
        lil->p_val[idx] = doti_init();
        *out_idx = idx;
    }
    return 1;
}

lild_t lild_init(uint64_t nrows, uint64_t ncols){
    lild_t l;
    memset(&l, 0, sizeof(l));
    l.nrows = nrows;
    l.ncols = ncols;
    return l;
}

void lild_free(lild_t* lil){
    uint64_t e;
    if (lil == NULL){ return; }
    for (e = 0; e < lil->nnz; e++){ doti_free(&lil->p_val[e]); }
    free(lil->p_val);
    free(lil->p_row);
    free(lil->p_col);
    free(lil->p_slot);
    memset(lil, 0, sizeof(*lil));
}

const dotinum_t* lild_get(const lild_t* lil, uint64_t i, uint64_t j){
    uint64_t slot;
    if (lil == NULL || i >= lil->nrows || j >= lil->ncols){ return NULL; }
    slot = dgdc_find(lil, i, j);
    return (slot == 0) ? NULL : &lil->p_val[slot - 1u];
}

int lild_set(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val){
    uint64_t idx = 0;
    int rc;
    if (lil == NULL || val == NULL || i >= lil->nrows || j >= lil->ncols){
        return CSRDSS_ERR_INDEX;
    }
    rc = dgdc_insert(lil, i, j, &idx);
    if (rc < 0){ return rc; }
    return doti_copy_to(val, &lil->p_val[idx]);
}

int lild_set_r(lild_t* lil, uint64_t i, uint64_t j, coeff_t val){
    dotinum_t z = doti_create_r(val, 0);
    return lild_set(lil, i, j, &z);
}

int lild_add(lild_t* lil, uint64_t i, uint64_t j, const dotinum_t* val){
    uint64_t idx = 0;
    int rc;
    if (lil == NULL || val == NULL || i >= lil->nrows || j >= lil->ncols){
        return CSRDSS_ERR_INDEX;
    }
    rc = dgdc_insert(lil, i, j, &idx);
    if (rc < 0){ return rc; }
    if (rc == 1){ return doti_copy_to(val, &lil->p_val[idx]); }
    return doti_sum_oo_to(&lil->p_val[idx], val, &lil->p_val[idx]);
}

int lild_add_block(lild_t* lil, const uint64_t* rows, uint64_t nr,
                   const uint64_t* cols, uint64_t nc, const oarrd_t* blk){
    uint64_t i, j;
    dotinum_t item = doti_init();
    int st = CSRDSS_OK;
    if (lil == NULL || blk == NULL){ return OTI_ERR_ARGUMENT; }
    for (i = 0; i < nr; i++){
        for (j = 0; j < nc; j++){
            st = oarrd_get_item_to(i, j, blk, &item);
            if (st == OTI_OK){ st = lild_add(lil, rows[i], cols[j], &item); }
            if (st != OTI_OK){ doti_free(&item); return st; }
        }
    }
    doti_free(&item);
    return CSRDSS_OK;
}

int lild_copy_to(const lild_t* src, lild_t* dst){
    lild_t out;
    uint64_t e;
    int st;
    if (src == NULL || dst == NULL){ return OTI_ERR_ARGUMENT; }
    if (src == dst){ return CSRDSS_OK; }
    out = lild_init(src->nrows, src->ncols);
    if (src->nnz == 0){
        lild_free(dst);
        *dst = out;
        return CSRDSS_OK;
    }
    out.p_val  = (dotinum_t*)calloc((size_t)src->nnz, sizeof(dotinum_t));
    out.p_row  = (uint64_t*)malloc((size_t)src->nnz * sizeof(uint64_t));
    out.p_col  = (uint64_t*)malloc((size_t)src->nnz * sizeof(uint64_t));
    out.p_slot = (uint64_t*)malloc((size_t)src->nslot * sizeof(uint64_t));
    if (out.p_val == NULL || out.p_row == NULL || out.p_col == NULL || out.p_slot == NULL){
        lild_free(&out);
        return OTI_ERR_MEMORY;
    }
    out.cap   = src->nnz;
    out.nnz   = src->nnz;
    out.nslot = src->nslot;
    memcpy(out.p_row, src->p_row, (size_t)src->nnz * sizeof(uint64_t));
    memcpy(out.p_col, src->p_col, (size_t)src->nnz * sizeof(uint64_t));
    memcpy(out.p_slot, src->p_slot, (size_t)src->nslot * sizeof(uint64_t));
    for (e = 0; e < src->nnz; e++){
        out.p_val[e] = doti_init();
        st = doti_copy_to(&src->p_val[e], &out.p_val[e]);
        if (st != OTI_OK){ lild_free(&out); return st; }
    }
    lild_free(dst);
    *dst = out;
    return CSRDSS_OK;
}

ord_t lild_trc_order(const lild_t* lil){
    ord_t trc = 0;
    uint64_t e;
    for (e = 0; e < lil->nnz; e++){
        if (lil->p_val[e].trc_order > trc){ trc = lil->p_val[e].trc_order; }
    }
    return trc;
}

int lild_sorted(const lild_t* lil, uint64_t* perm, int64_t* indptr){
    uint64_t n = lil->nnz, e, c, r;
    uint64_t* bycol  = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);
    uint64_t* cstart = (uint64_t*)calloc(1, (size_t)(lil->ncols + 1u) * sizeof(uint64_t) + 1);
    if (bycol == NULL || cstart == NULL){ free(bycol); free(cstart); return OTI_ERR_MEMORY; }
    for (e = 0; e < n; e++){ cstart[lil->p_col[e] + 1u]++; }
    for (c = 0; c < lil->ncols; c++){ cstart[c + 1u] += cstart[c]; }
    for (e = 0; e < n; e++){ bycol[cstart[lil->p_col[e]]++] = e; }
    free(cstart);
    for (r = 0; r <= lil->nrows; r++){ indptr[r] = 0; }
    for (e = 0; e < n; e++){ indptr[lil->p_row[e] + 1u]++; }
    for (r = 0; r < lil->nrows; r++){ indptr[r + 1u] += indptr[r]; }
    for (e = 0; e < n; e++){
        uint64_t s = bycol[e];
        perm[indptr[lil->p_row[s]]++] = s;
    }
    for (r = lil->nrows; r > 0; r--){ indptr[r] = indptr[r - 1u]; }
    indptr[0] = 0;
    free(bycol);
    return CSRDSS_OK;
}

int lild_to_csr(const lild_t* lil, oarrd_t* val, int64_t* indices, int64_t* indptr){
    uint64_t n, e;
    uint64_t* perm;
    bases_t nact = 0;
    ord_t trc = 0, max_act = 0;
    int64_t sh[2];
    int st;
    if (lil == NULL || val == NULL || indptr == NULL){ return OTI_ERR_ARGUMENT; }
    n = lil->nnz;
    if (n == 0){
        uint64_t r;
        for (r = 0; r <= lil->nrows; r++){ indptr[r] = 0; }
        sh[0] = 0; sh[1] = 1;
        return oarrd_zeros_nd_to(0, 2, sh, ND_LAYOUT_F, 0, val);
    }
    perm = (uint64_t*)malloc((size_t)n * sizeof(uint64_t));
    if (perm == NULL){ return OTI_ERR_MEMORY; }
    st = lild_sorted(lil, perm, indptr);
    if (st != CSRDSS_OK){ free(perm); return st; }
    for (e = 0; e < n; e++){
        const dotinum_t* v = &lil->p_val[e];
        if (v->nact > nact){ nact = v->nact; }
        if (v->trc_order > trc){ trc = v->trc_order; }
        if (v->act_order > max_act){ max_act = v->act_order; }
    }
    sh[0] = (int64_t)n; sh[1] = 1;
    st = oarrd_zeros_nd_to(nact, 2, sh, ND_LAYOUT_F, trc, val);
    if (st == OTI_OK){
        coeff_t* d = oarrdss_data(val);
        for (e = 0; e < n; e++){
            uint64_t s = perm[e];
            const dotinum_t* v = &lil->p_val[s];
            indices[e] = (int64_t)lil->p_col[s];
            d[e] = v->re;
            if (v->p_im != NULL && v->nact > 0){
                ord_t p;
                bases_t u;
                for (p = 1; p <= v->act_order && p <= v->trc_order; p++){
                    for (u = 0; u < v->nact; u++){
                        d[oarrdss_block_index(nact, p, u) * n + e] =
                            v->p_im[doti_im_index(v->nact, p, u)];
                    }
                }
            }
        }
        oarrdss_set_act_order(val, max_act);
    }
    free(perm);
    return st;
}
