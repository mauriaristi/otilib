// Diagonal semi-sparse OTI sparse matrices: SoA CSR, triplet (lil) builder, solve
// (PLAN-diagonal.md Phase 3).
// Unity-included from src/c/diagonal.c; static prefix: dgcs_.
// Zero precomputed multiplication tables; zero dhelpl_t; zero exit().

static inline uint64_t dgcs_hash(uint64_t i, uint64_t j){
    uint64_t h = i * 0x9E3779B97F4A7C15ULL ^ (j + 0x632BE59BD9B4E019ULL);
    h ^= h >> 30;
    h *= 0xBF58476D1CE4E5B9ULL;
    h ^= h >> 27;
    h *= 0x94D049BB133111EBULL;
    h ^= h >> 31;
    return h;
}

static inline uint64_t dgcs_slot(const lildss_t* lil, uint64_t i, uint64_t j){
    uint64_t mask = lil->nslot - 1u;
    uint64_t s = dgcs_hash(i, j) & mask;
    for (;;){
        uint64_t e = lil->p_slot[s];
        if (e == 0){
            return s;
        }
        if (lil->p_row[e - 1u] == i && lil->p_col[e - 1u] == j){
            return s;
        }
        s = (s + 1u) & mask;
    }
}

static int dgcs_rehash(lildss_t* lil, uint64_t nslot){
    uint64_t e;
    uint64_t* p_slot;

    if (nslot > SIZE_MAX / sizeof(uint64_t) - 1){
        return OTI_ERR_MEMORY;
    }
    p_slot = (uint64_t*)calloc(1, (size_t)nslot * sizeof(uint64_t) + 1);
    if (p_slot == NULL){
        return OTI_ERR_MEMORY;
    }
    free(lil->p_slot);
    lil->nslot  = nslot;
    lil->p_slot = p_slot;
    for (e = 0; e < lil->nnz; e++){
        lil->p_slot[dgcs_slot(lil, lil->p_row[e], lil->p_col[e])] = e + 1u;
    }
    return CSRDSS_OK;
}

static int dgcs_entry(lildss_t* lil, uint64_t i, uint64_t j, int* created, uint64_t* out,
                      uint64_t* out_slot){
    uint64_t s, e;

    if (2u * (lil->nnz + 1u) > lil->nslot){
        int st = dgcs_rehash(lil, (lil->nslot == 0) ? 64u : 2u * lil->nslot);
        if (st != CSRDSS_OK){
            return st;
        }
    }

    s = dgcs_slot(lil, i, j);
    if (lil->p_slot[s] != 0){
        *created  = 0;
        *out      = lil->p_slot[s] - 1u;
        *out_slot = s;
        return CSRDSS_OK;
    }

    if (lil->nnz == lil->cap){
        uint64_t cap = (lil->cap == 0) ? 64u : 2u * lil->cap;
        dssotinum_t* p_val;
        uint64_t *p_row, *p_col;

        if (cap > SIZE_MAX / sizeof(dssotinum_t)){
            return OTI_ERR_MEMORY;
        }
        p_val = (dssotinum_t*)realloc(lil->p_val, (size_t)cap * sizeof(dssotinum_t));
        if (p_val == NULL){
            return OTI_ERR_MEMORY;
        }
        lil->p_val = p_val;
        p_row = (uint64_t*)realloc(lil->p_row, (size_t)cap * sizeof(uint64_t));
        if (p_row == NULL){
            return OTI_ERR_MEMORY;
        }
        lil->p_row = p_row;
        p_col = (uint64_t*)realloc(lil->p_col, (size_t)cap * sizeof(uint64_t));
        if (p_col == NULL){
            return OTI_ERR_MEMORY;
        }
        lil->p_col = p_col;
        lil->cap   = cap;
    }

    e = lil->nnz++;
    lil->p_row[e]  = i;
    lil->p_col[e]  = j;
    lil->p_val[e]  = dssoti_init();
    lil->p_slot[s] = e + 1u;
    *created  = 1;
    *out      = e;
    *out_slot = s;
    return CSRDSS_OK;
}

static void dgcs_rollback_new(lildss_t* lil, uint64_t e, uint64_t slot){
    dssoti_free(&lil->p_val[e]);
    lil->p_slot[slot] = 0;
    lil->nnz--;
}

static int dgcs_add_soa_inplace(dssotinum_t* v, const oarrdss_t* arr, uint64_t t, int* done){
    bases_t ak = oarrdss_nbases(arr), u;
    ord_t atrc = oarrdss_trc_order(arr), aact = oarrdss_act_order(arr), top;
    const bases_t* ab = oarrdss_bases(arr);
    const coeff_t* ad = oarrdss_data(arr);
    uint64_t asz = oarrdss_size(arr);
    size_t nimag = 0, i;

    *done = 0;
    if (v->nbases != ak || v->trc_order < atrc){
        return CSRDSS_OK;
    }
    if (ak > 0){
        if (oarrdss_is_dense(arr)){
            if (v->p_bases != NULL){
                for (u = 0; u < ak; u++){
                    if (v->p_bases[u] != (bases_t)(u + 1u)){
                        return CSRDSS_OK;
                    }
                }
            }
        } else {
            if (v->p_bases == NULL || memcmp(v->p_bases, ab, (size_t)ak * sizeof(bases_t)) != 0){
                return CSRDSS_OK;
            }
        }
    }

    top = (aact < atrc) ? aact : atrc;
    if (dssoti_nimag_checked(ak, top, &nimag) != OTI_OK){
        return OTI_ERR_SIZE;
    }
    v->re += ad[t];
    for (i = 0; i < nimag; i++){
        v->p_im[i] += ad[(1u + i) * asz + t];
    }
    if (top > v->act_order){
        v->act_order = top;
    }
    *done = 1;
    return CSRDSS_OK;
}

static int dgcs_all_zero(const coeff_t* x, uint64_t n){
    uint64_t e;
    for (e = 0; e < n; e++){
        if (x[e] != 0.0){
            return 0;
        }
    }
    return 1;
}

static inline void dgcs_spmm_block(const csrdss_t* K, const coeff_t* v, const coeff_t* xj,
                                   uint64_t ldx, uint64_t m, coeff_t alpha, coeff_t* rd,
                                   uint64_t ldr){
    uint64_t r, c;
    int64_t t;
    const int64_t* ptr = K->p_indptr;
    const int64_t* idx = K->p_indices;

    for (c = 0; c < m; c++){
        const coeff_t* x = xj + c * ldx;
        coeff_t* y = rd + c * ldr;
        for (r = 0; r < K->nrows; r++){
            coeff_t s = 0.0;
            for (t = ptr[r]; t < ptr[r + 1]; t++){
                s += v[t] * x[idx[t]];
            }
            y[r] += alpha * s;
        }
    }
}

static int dgcs_positions(const oarrdss_t* small, const oarrdss_t* big, int32_t* pos){
    bases_t k = oarrdss_nbases(small), i;
    int ds = oarrdss_is_dense(small);
    const bases_t* bs = oarrdss_bases(small);

    for (i = 0; i < k; i++){
        bases_t lbl = ds ? (bases_t)(i + 1u) : bs[i];
        int32_t u = dgob_find_base(big, lbl);
        if (u < 0){
            return 0;
        }
        pos[i] = u;
    }
    return 1;
}

// Accumulates R += alpha * [K_p * X_q] directly using diagonal pair plan (zero remaps/tables).
static int dgcs_kernel_acc(const csrdss_t* K, const oarrdss_t* X, const dgok_pair_plan_t* plan,
                           ord_t plo, ord_t phi, ord_t qlo, ord_t qhi, ord_t rlo, ord_t rhi,
                           coeff_t alpha, coeff_t* R){
    const oarrdss_t* V = K->p_val;
    bases_t kK = oarrdss_nbases(V), kX = oarrdss_nbases(X), nu = plan->nu, u;
    ord_t vtrc = oarrdss_trc_order(V), xtrc = oarrdss_trc_order(X), p, q;
    uint64_t nnz = oarrdss_size(V), m = oarrdss_ncols(X), ldx = oarrdss_size(X);
    uint64_t nxb = 1u;
    const coeff_t *Vd = oarrdss_data(V), *Xd = oarrdss_data(X);
    uint8_t* xnz;
    int st = CSRDSS_OK;

    if (phi > vtrc){ phi = vtrc; }
    if (qhi > xtrc){ qhi = xtrc; }

    if (oarrdss_nblocks_checked(kX, qhi, &nxb) != OTI_OK){
        return OTI_ERR_SIZE;
    }
    xnz = (uint8_t*)malloc((size_t)nxb + 1);
    if (xnz == NULL){
        return OTI_ERR_MEMORY;
    }
    xnz[0] = (uint8_t)!dgcs_all_zero(Xd, ldx);
    for (u = 0; u < kX; u++){
        for (q = 1; q <= qhi; q++){
            uint64_t bx = oarrdss_block_index(kX, q, u);
            xnz[bx] = (uint8_t)!dgcs_all_zero(Xd + bx * ldx, ldx);
        }
    }

    // Order 0 (real x real).
    if (plo == 0 && qlo == 0 && rlo == 0 && xnz[0] && !dgcs_all_zero(Vd, nnz)){
        dgcs_spmm_block(K, Vd, Xd, K->ncols, m, alpha, R, K->nrows);
    }

    // Orders 1..rhi, one independent basis at a time (zero cross-terms).
    {
        ord_t r0 = (rlo < 1) ? 1 : rlo;
        for (u = 0; u < nu; u++){
            int32_t uK = plan->path0 ? (int32_t)u : plan->ia[u];
            int32_t uX = plan->path0 ? (int32_t)u : plan->ib[u];

            for (p = plo; p <= phi; p++){
                uint64_t bK;
                const coeff_t* Ki;

                if (p > 0 && uK < 0){
                    continue;
                }
                bK = (p == 0) ? 0u : oarrdss_block_index(kK, p, (bases_t)uK);
                Ki = Vd + bK * nnz;
                if (dgcs_all_zero(Ki, nnz)){
                    continue;
                }

                for (q = qlo; q <= qhi; q++){
                    ord_t pq = (ord_t)(p + q);
                    uint64_t bX, bR;

                    if (pq < r0 || pq > rhi){
                        continue;
                    }
                    if (q > 0 && uX < 0){
                        continue;
                    }
                    bX = (q == 0) ? 0u : oarrdss_block_index(kX, q, (bases_t)uX);
                    if (!xnz[bX]){
                        continue;
                    }
                    bR = oarrdss_block_index(nu, pq, u);
                    dgcs_spmm_block(K, Ki, Xd + bX * ldx, K->ncols, m, alpha,
                                    R + bR * (K->nrows * m), K->nrows);
                }
            }
        }
    }

    free(xnz);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------    TRIPLET BUILDER   ------------------------------------------
// -------------------------------------------------------------------------------------------------------

lildss_t lildss_init(uint64_t nrows, uint64_t ncols){
    lildss_t lil;
    lil.p_val  = NULL;
    lil.p_row  = NULL;
    lil.p_col  = NULL;
    lil.p_slot = NULL;
    lil.nnz    = 0;
    lil.cap    = 0;
    lil.nslot  = 0;
    lil.nrows  = nrows;
    lil.ncols  = ncols;
    return lil;
}

void lildss_free(lildss_t* lil){
    uint64_t e;
    for (e = 0; e < lil->nnz; e++){
        dssoti_free(&lil->p_val[e]);
    }
    free(lil->p_val);
    free(lil->p_row);
    free(lil->p_col);
    free(lil->p_slot);
    *lil = lildss_init(lil->nrows, lil->ncols);
}

const dssotinum_t* lildss_get(const lildss_t* lil, uint64_t i, uint64_t j){
    uint64_t e;
    if (lil->nnz == 0){
        return NULL;
    }
    e = lil->p_slot[dgcs_slot(lil, i, j)];
    return (e == 0) ? NULL : &lil->p_val[e - 1u];
}

int lildss_set(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val){
    int created = 0, st;
    uint64_t e = 0, slot = 0;

    st = dgcs_entry(lil, i, j, &created, &e, &slot);
    if (st != CSRDSS_OK){
        return st;
    }
    st = dssoti_copy_to(val, &lil->p_val[e]);
    if (st != OTI_OK && created){
        dgcs_rollback_new(lil, e, slot);
    }
    return st;
}

int lildss_set_r(lildss_t* lil, uint64_t i, uint64_t j, coeff_t val){
    int created = 0, st;
    uint64_t e = 0, slot = 0;

    st = dgcs_entry(lil, i, j, &created, &e, &slot);
    if (st != CSRDSS_OK){
        return st;
    }
    if (!created){
        dssoti_free(&lil->p_val[e]);
    }
    lil->p_val[e] = dssoti_create_r(val, 0);
    return CSRDSS_OK;
}

int lildss_add(lildss_t* lil, uint64_t i, uint64_t j, const dssotinum_t* val){
    int created = 0, st;
    uint64_t e = 0, slot = 0;

    st = dgcs_entry(lil, i, j, &created, &e, &slot);
    if (st != CSRDSS_OK){
        return st;
    }
    if (created){
        st = dssoti_copy_to(val, &lil->p_val[e]);
        if (st != OTI_OK){
            dgcs_rollback_new(lil, e, slot);
        }
    } else {
        st = dssoti_sum_oo_to(&lil->p_val[e], val, &lil->p_val[e]);
    }
    return st;
}

int lildss_add_block(lildss_t* lil, const uint64_t* rows, uint64_t nr, const uint64_t* cols,
                     uint64_t nc, const oarrdss_t* blk){
    dssotinum_t v;
    oarrdss_t bpack;
    const oarrdss_t* buse = blk;
    uint64_t a, b;
    int st = CSRDSS_OK;

    if (lil == NULL || blk == NULL || dgob_check_kind(blk) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_nrows(blk) != nr || oarrdss_ncols(blk) != nc){
        return CSRDSS_ERR_SIZE;
    }
    for (a = 0; a < nr; a++){
        if (rows[a] >= lil->nrows){
            return CSRDSS_ERR_INDEX;
        }
    }
    for (b = 0; b < nc; b++){
        if (cols[b] >= lil->ncols){
            return CSRDSS_ERR_INDEX;
        }
    }

    oarrdss_init_empty(&bpack);
    if (!dgob_canon(blk)){
        dgob_shape_t Sb = dgob_shape_f(blk);
        st = dgob_pack(blk, &Sb, &bpack);
        if (st != OTI_OK){
            return st;
        }
        buse = &bpack;
    }

    v = dssoti_init();
    for (b = 0; b < nc && st == CSRDSS_OK; b++){
        for (a = 0; a < nr && st == CSRDSS_OK; a++){
            int created = 0, done = 0;
            uint64_t e = 0, slot = 0;

            st = dgcs_entry(lil, rows[a], cols[b], &created, &e, &slot);
            if (st != CSRDSS_OK){
                break;
            }
            if (created){
                st = oarrdss_get_item_to(a, b, buse, &lil->p_val[e]);
                if (st != OTI_OK){
                    dgcs_rollback_new(lil, e, slot);
                }
            } else {
                st = dgcs_add_soa_inplace(&lil->p_val[e], buse, a + b * nr, &done);
                if (st == CSRDSS_OK && !done){
                    st = oarrdss_get_item_to(a, b, buse, &v);
                    if (st == OTI_OK){
                        st = dssoti_sum_oo_to(&lil->p_val[e], &v, &lil->p_val[e]);
                    }
                }
            }
        }
    }
    dssoti_free(&v);
    oarrdss_free(&bpack);
    return st;
}

int lildss_copy_to(const lildss_t* src, lildss_t* dst){
    uint64_t e;
    lildss_t out;
    int st;

    if (src == dst){
        return CSRDSS_OK;
    }
    out = lildss_init(src->nrows, src->ncols);
    if (src->nnz == 0){
        lildss_free(dst);
        *dst = out;
        return CSRDSS_OK;
    }

    out.p_val  = (dssotinum_t*)calloc((size_t)src->nnz, sizeof(dssotinum_t));
    out.p_row  = (uint64_t*)malloc((size_t)src->nnz * sizeof(uint64_t) + 1);
    out.p_col  = (uint64_t*)malloc((size_t)src->nnz * sizeof(uint64_t) + 1);
    out.p_slot = (uint64_t*)malloc((size_t)src->nslot * sizeof(uint64_t) + 1);
    if (out.p_val == NULL || out.p_row == NULL || out.p_col == NULL || out.p_slot == NULL){
        free(out.p_val);
        free(out.p_row);
        free(out.p_col);
        free(out.p_slot);
        return OTI_ERR_MEMORY;
    }

    out.cap   = src->nnz;
    out.nnz   = src->nnz;
    out.nslot = src->nslot;
    memcpy(out.p_row, src->p_row, (size_t)src->nnz * sizeof(uint64_t));
    memcpy(out.p_col, src->p_col, (size_t)src->nnz * sizeof(uint64_t));
    memcpy(out.p_slot, src->p_slot, (size_t)src->nslot * sizeof(uint64_t));

    for (e = 0; e < src->nnz; e++){
        out.p_val[e] = dssoti_init();
        st = dssoti_copy_to(&src->p_val[e], &out.p_val[e]);
        if (st != OTI_OK){
            lildss_free(&out);
            return st;
        }
    }
    lildss_free(dst);
    *dst = out;
    return CSRDSS_OK;
}

ord_t lildss_trc_order(const lildss_t* lil){
    ord_t trc = 0;
    uint64_t e;
    for (e = 0; e < lil->nnz; e++){
        if (lil->p_val[e].trc_order > trc){
            trc = lil->p_val[e].trc_order;
        }
    }
    return trc;
}

int lildss_sorted(const lildss_t* lil, uint64_t* perm, int64_t* indptr){
    uint64_t n = lil->nnz, e, c, r;
    uint64_t* bycol  = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);
    uint64_t* cstart = (uint64_t*)calloc(1, (size_t)(lil->ncols + 1u) * sizeof(uint64_t) + 1);

    if (bycol == NULL || cstart == NULL){
        free(bycol);
        free(cstart);
        return OTI_ERR_MEMORY;
    }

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

int lildss_to_csr(const lildss_t* lil, oarrdss_t* val, int64_t* indices, int64_t* indptr){
    uint64_t n = lil->nnz, t, e;
    uint8_t* used   = (uint8_t*)calloc(1, 65536);
    bases_t* upos   = (bases_t*)malloc(65536 * sizeof(bases_t));
    bases_t* ubases = (bases_t*)malloc(65536 * sizeof(bases_t));
    uint64_t* perm  = (uint64_t*)malloc((size_t)n * sizeof(uint64_t) + 1);
    oarrdss_t out;
    ord_t trc = 0, act = 0, p;
    bases_t ku = 0;
    uint32_t label;
    int st = CSRDSS_OK;

    if (lil == NULL || val == NULL || dgob_check_kind(val) != OTI_OK){
        free(used); free(upos); free(ubases); free(perm);
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(val)){
        free(used); free(upos); free(ubases); free(perm);
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&out);
    if (used == NULL || upos == NULL || ubases == NULL || perm == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }

    for (e = 0; e < n; e++){
        const dssotinum_t* v = &lil->p_val[e];
        bases_t u;
        for (u = 0; u < v->nbases; u++){
            bases_t b = (v->p_bases != NULL) ? v->p_bases[u] : (bases_t)(u + 1u);
            used[b] = 1;
        }
        if (v->trc_order > trc){ trc = v->trc_order; }
        if (v->act_order > act){ act = v->act_order; }
    }
    for (label = 0; label < 65536; label++){
        if (used[label]){
            upos[label]  = ku;
            ubases[ku++] = (bases_t)label;
        }
    }
    free(used);
    used = NULL;

    if (act > trc){ act = trc; }
    out = oarrdss_zeros(ubases, ku, n, 1, trc);
    if (n > 0 && oarrdss_data(&out) == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }
    oarrdss_set_act_order(&out, act);

    st = lildss_sorted(lil, perm, indptr);
    if (st != CSRDSS_OK){
        goto cleanup;
    }

    for (t = 0; t < n; t++){
        const dssotinum_t* v = &lil->p_val[perm[t]];
        ord_t top = (v->act_order < trc) ? v->act_order : trc;
        coeff_t* vd = oarrdss_data(&out);
        bases_t u;

        indices[t] = (int64_t)lil->p_col[perm[t]];
        vd[t] = v->re;
        if (v->nbases == 0 || top == 0 || v->p_im == NULL){
            continue;
        }
        for (p = 1; p <= top; p++){
            const coeff_t* src_p = v->p_im + (size_t)(p - 1u) * (size_t)v->nbases;
            for (u = 0; u < v->nbases; u++){
                bases_t b = (v->p_bases != NULL) ? v->p_bases[u] : (bases_t)(u + 1u);
                vd[oarrdss_block_index(ku, p, upos[b]) * n + t] = src_p[u];
            }
        }
    }

    st = dgob_store(&out, val);

cleanup:
    oarrdss_free(&out);
    free(used);
    free(upos);
    free(ubases);
    free(perm);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------------          CSR         ------------------------------------------
// -------------------------------------------------------------------------------------------------------

int csrdss_check(const csrdss_t* K){
    const oarrdss_t* V;
    uint64_t nnz, r;
    int64_t t;

    if (K == NULL || K->p_val == NULL || K->p_indptr == NULL || dgob_check_kind(K->p_val) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    V   = K->p_val;
    nnz = oarrdss_size(V);
    if (oarrdss_ncols(V) != 1 && nnz > 0){
        return CSRDSS_ERR_SIZE;
    }
    if (K->p_indptr[0] != 0 || (uint64_t)K->p_indptr[K->nrows] != nnz){
        return CSRDSS_ERR_INDEX;
    }
    for (r = 0; r < K->nrows; r++){
        if (K->p_indptr[r + 1] < K->p_indptr[r]){
            return CSRDSS_ERR_INDEX;
        }
        for (t = K->p_indptr[r]; t < K->p_indptr[r + 1]; t++){
            if (K->p_indices[t] < 0 || (uint64_t)K->p_indices[t] >= K->ncols){
                return CSRDSS_ERR_INDEX;
            }
        }
    }
    return CSRDSS_OK;
}

int csrdss_to_dense(const csrdss_t* K, oarrdss_t* res){
    const oarrdss_t* V;
    bases_t kV;
    ord_t trcV;
    uint64_t nnz, nb = 1, b, r, size = 0;
    const coeff_t* vd;
    coeff_t* od;
    oarrdss_t out;
    dgob_shape_t S;
    size_t reals = 0;
    int st;

    if (K == NULL || K->p_val == NULL || res == NULL
        || dgob_check_kind(K->p_val) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    V    = K->p_val;
    kV   = oarrdss_nbases(V);
    trcV = oarrdss_trc_order(V);
    nnz  = oarrdss_size(V);
    if (oarrdss_nblocks_checked(kV, trcV, &nb) != OTI_OK){
        return OTI_ERR_SIZE;
    }

    S = dgob_shape2(K->nrows, K->ncols, ND_LAYOUT_F);
    oarrdss_init_empty(&out);
    st = dgob_result_shape_kind(&out, dgob_kind_of(V), oarrdss_bases(V), kV, &S, trcV, &reals);
    if (st != OTI_OK){
        return st;
    }
    if (reals > 0){
        memset(oarrdss_data(&out), 0, reals * sizeof(coeff_t));
    }

    size = oarrdss_size(&out);
    vd   = oarrdss_data(V);
    od   = oarrdss_data(&out);
    for (b = 0; b < nb; b++){
        const coeff_t* src = vd + b * nnz;
        coeff_t* dst = od + b * size;
        for (r = 0; r < K->nrows; r++){
            int64_t t;
            for (t = K->p_indptr[r]; t < K->p_indptr[r + 1]; t++){
                dst[r + (uint64_t)K->p_indices[t] * K->nrows] += src[t];
            }
        }
    }
    oarrdss_set_act_order(&out, oarrdss_act_order(V));
    return dgob_store(&out, res);
}

int csrdss_matmul_to(const csrdss_t* K, const oarrdss_t* x, oarrdss_t* res){
    const oarrdss_t* V;
    oarrdss_t xpack, out;
    const oarrdss_t* xuse = x;
    dgok_pair_plan_t plan;
    dgob_shape_t S;
    ord_t vtrc, xtrc, trc, aK, ax, act;
    size_t reals = 0;
    int st;

    if (K == NULL || K->p_val == NULL || x == NULL || res == NULL
        || dgob_check_kind(K->p_val) != OTI_OK || dgob_check_kind(x) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    if (K->ncols != oarrdss_nrows(x)){
        return CSRDSS_ERR_SIZE;
    }

    oarrdss_init_empty(&xpack);
    oarrdss_init_empty(&out);
    if (!dgob_canon(x)){
        dgob_shape_t Sx = dgob_shape_f(x);
        st = dgob_pack(x, &Sx, &xpack);
        if (st != OTI_OK){
            return st;
        }
        xuse = &xpack;
    }

    V    = K->p_val;
    vtrc = oarrdss_trc_order(V);
    xtrc = oarrdss_trc_order(xuse);
    trc  = (vtrc > xtrc) ? vtrc : xtrc;
    aK   = (oarrdss_act_order(V) < vtrc) ? oarrdss_act_order(V) : vtrc;
    ax   = (oarrdss_act_order(xuse) < xtrc) ? oarrdss_act_order(xuse) : xtrc;
    act  = ((unsigned)aK + (unsigned)ax > (unsigned)trc) ? trc : (ord_t)(aK + ax);

    st = dgok_pair_init(V, xuse, &plan);
    if (st != OTI_OK){
        oarrdss_free(&xpack);
        return st;
    }

    S = dgob_shape2(K->nrows, oarrdss_ncols(xuse), ND_LAYOUT_F);
    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(V)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&out, plan.kind, ub, plan.nu, &S, trc, &reals);
    }
    if (st == OTI_OK && reals > 0){
        memset(oarrdss_data(&out), 0, reals * sizeof(coeff_t));
    }
    if (st == OTI_OK && oarrdss_size(&out) > 0 && oarrdss_size(V) > 0){
        st = dgcs_kernel_acc(K, xuse, &plan, 0, aK, 0, ax, 0, trc, 1.0, oarrdss_data(&out));
    }
    if (st == OTI_OK){
        oarrdss_set_act_order(&out, act);
        st = dgob_store(&out, res);
    }

    oarrdss_free(&out);
    dgok_pair_free(&plan);
    oarrdss_free(&xpack);
    return st;
}

int csrdss_solve_init(const csrdss_t* K, const oarrdss_t* b, oarrdss_t* u){
    const oarrdss_t* V;
    oarrdss_t bpack, out;
    const oarrdss_t* buse = b;
    dgok_pair_plan_t plan;
    dgob_shape_t S;
    bases_t kb, nu, j;
    ord_t vtrc, btrc, trc, bact, p;
    size_t reals = 0;
    int st;

    if (K == NULL || K->p_val == NULL || b == NULL || u == NULL
        || dgob_check_kind(K->p_val) != OTI_OK || dgob_check_kind(b) != OTI_OK
        || dgob_check_kind(u) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(u)){
        return OTI_ERR_READONLY;
    }
    if (K->nrows != K->ncols || K->nrows != oarrdss_nrows(b)){
        return CSRDSS_ERR_SIZE;
    }

    oarrdss_init_empty(&bpack);
    oarrdss_init_empty(&out);
    if (!dgob_canon(b)){
        dgob_shape_t Sb = dgob_shape_f(b);
        st = dgob_pack(b, &Sb, &bpack);
        if (st != OTI_OK){
            return st;
        }
        buse = &bpack;
    }

    V    = K->p_val;
    kb   = oarrdss_nbases(buse);
    vtrc = oarrdss_trc_order(V);
    btrc = oarrdss_trc_order(buse);
    trc  = (vtrc > btrc) ? vtrc : btrc;
    bact = (oarrdss_act_order(buse) < btrc) ? oarrdss_act_order(buse) : btrc;

    st = dgok_pair_init(V, buse, &plan);
    if (st != OTI_OK){
        oarrdss_free(&bpack);
        return st;
    }
    nu = plan.nu;

    S = dgob_shape2(oarrdss_nrows(buse), oarrdss_ncols(buse), ND_LAYOUT_F);
    {
        const bases_t* ub = plan.path0 ? oarrdss_bases(V)
                            : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&out, plan.kind, ub, nu, &S, trc, &reals);
    }
    if (st == OTI_OK && reals > 0){
        uint64_t sz = oarrdss_size(&out);
        const coeff_t* bd = oarrdss_data(buse);
        coeff_t* od = oarrdss_data(&out);

        memset(od, 0, reals * sizeof(coeff_t));
        memcpy(od, bd, (size_t)sz * sizeof(coeff_t));
        for (j = 0; j < nu; j++){
            int32_t ub_idx = plan.path0 ? (int32_t)j : plan.ib[j];
            if (ub_idx < 0){
                continue;
            }
            for (p = 1; p <= bact; p++){
                memcpy(od + oarrdss_block_index(nu, p, j) * sz,
                       bd + oarrdss_block_index(kb, p, (bases_t)ub_idx) * sz,
                       (size_t)sz * sizeof(coeff_t));
            }
        }
    }
    if (st == OTI_OK){
        oarrdss_set_act_order(&out, bact);
        st = dgob_store(&out, u);
    }

    oarrdss_free(&out);
    dgok_pair_free(&plan);
    oarrdss_free(&bpack);
    return st;
}

int csrdss_solve_rhs(const csrdss_t* K, oarrdss_t* u, ord_t n){
    const oarrdss_t* V;
    bases_t kK, ku, uK;
    ord_t vtrc, vact, utrc, aK, phi, p;
    int32_t pos_stk[256];
    int32_t* posK = pos_stk;
    int heap = 0, st = CSRDSS_OK;

    if (K == NULL || K->p_val == NULL || u == NULL
        || dgob_check_kind(K->p_val) != OTI_OK || dgob_check_kind(u) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (K->nrows != K->ncols || K->ncols != oarrdss_nrows(u) || oarrdss_ndim(u) != 2){
        return CSRDSS_ERR_SIZE;
    }
    if (!(u->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (!dgob_canon(u)){
        return OTI_ERR_LAYOUT;
    }

    V    = K->p_val;
    kK   = oarrdss_nbases(V);
    ku   = oarrdss_nbases(u);
    vtrc = oarrdss_trc_order(V);
    vact = oarrdss_act_order(V);
    utrc = oarrdss_trc_order(u);
    aK   = (vact < vtrc) ? vact : vtrc;
    phi  = (aK < n) ? aK : n;

    if (n == 0 || n > utrc){
        return CSRDSS_ERR_ORDER;
    }

    if (kK > 256u){
        posK = (int32_t*)malloc((size_t)kK * sizeof(int32_t));
        if (posK == NULL){
            return OTI_ERR_MEMORY;
        }
        heap = 1;
    }
    if (!dgcs_positions(V, u, posK)){
        if (heap){ free(posK); }
        return CSRDSS_ERR_SET;
    }

    if (phi >= 1 && oarrdss_size(u) > 0 && oarrdss_size(V) > 0){
        const coeff_t* Vd = oarrdss_data(V);
        coeff_t* Ud = oarrdss_data(u);
        uint64_t nnz = oarrdss_size(V), m = oarrdss_ncols(u), ldu = oarrdss_size(u);

        // Reads orders 0 .. n-1 of u, writes order n only (no overlap).
        for (p = 1; p <= phi; p++){
            ord_t q = (ord_t)(n - p);
            for (uK = 0; uK < kK; uK++){
                const coeff_t* Ki = Vd + oarrdss_block_index(kK, p, uK) * nnz;
                uint64_t uu = (uint64_t)posK[uK];
                uint64_t bU;
                if (dgcs_all_zero(Ki, nnz)){
                    continue;
                }
                bU = (q == 0) ? 0u : oarrdss_block_index(ku, q, (bases_t)uu);
                if (dgcs_all_zero(Ud + bU * ldu, ldu)){
                    continue;
                }
                dgcs_spmm_block(K, Ki, Ud + bU * ldu, K->ncols, m, -1.0,
                                Ud + oarrdss_block_index(ku, n, (bases_t)uu) * ldu, K->nrows);
            }
        }
        if (oarrdss_act_order(u) < n){
            oarrdss_set_act_order(u, n);
        }
    }

    if (heap){ free(posK); }
    return st;
}
