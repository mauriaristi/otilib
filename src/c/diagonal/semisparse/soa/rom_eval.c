// Diagonal semi-sparse SoA unified rom_eval (PLAN-diagonal.md Phase 2).
// Unity-included from src/c/diagonal.c; static prefix: dgor_.
//
// Paths:
//   - Single real point: per-basis univariate Horner (O(k_eff * act) per element, zero monomial buf).
//   - Multi-point real (OTI_ROM_OUTER): deterministic point tiles (DGOR_BP = 64), order-major
//     monomial power chain Phi (T_b x k_eff*act), single BLAS-3 oti_dgemm Y = F0 + Phi * F_im.
//   - Multi-point real (OTI_ROM_ELEMENTWISE): per-element tiled Horner across deterministic chunks.
//   - Diagonal-OTI deltas: per-basis power chain in diagonal SoA arithmetic.
// Zero precomputed multiplication tables; zero dhelpl_t; zero #pragma omp critical.

#define DGOR_BP 64u

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BASIS MATCHING HELPERS     --------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgor_validate_bases(const bases_t* bases, bases_t nb){
    bases_t i, j;
    if (nb == 0){
        return OTI_OK;
    }
    if (bases == NULL){
        return OTI_ERR_ARGUMENT;
    }
    for (i = 0; i < nb; i++){
        if (bases[i] == 0){
            return OTI_ERR_ARGUMENT;
        }
        for (j = i + 1; j < nb; j++){
            if (bases[j] == bases[i]){
                return OTI_ERR_ARGUMENT;
            }
        }
    }
    return OTI_OK;
}

// Matches caller-supplied bases[0..nb-1] (may be unsorted) against sorted F bases.
// Writes matched (u_F, idx_in) pairs; returns k_eff.
static bases_t dgor_match_bases(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                                bases_t* u_f, bases_t* idx_in){
    bases_t k_eff = 0, i;
    for (i = 0; i < nb; i++){
        int32_t u = dgob_find_base(arr, bases[i]);
        if (u >= 0){
            u_f[k_eff]    = (bases_t)u;
            idx_in[k_eff] = i;
            k_eff++;
        }
    }
    return k_eff;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     REAL 1-POINT HORNER     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

typedef struct {
    const coeff_t* F;
    const bases_t* u_f;
    const coeff_t* d_eff;
    coeff_t*       Y;
    bases_t        k_F;
    bases_t        k_eff;
    ord_t          act;
    uint64_t       N;
} dgor_1pt_arg_t;

static int dgor_1pt_chunk(void* varg, int64_t chunk, int32_t worker){
    dgor_1pt_arg_t* g = (dgor_1pt_arg_t*)varg;
    uint64_t e0, e1, t0, t1, n, e;
    bases_t j;
    ord_t p;
    coeff_t acc[DGOK_TILE_ELEMS];
    (void)worker;

    dgoa_chunk_bounds(chunk, g->N, &e0, &e1);
    for (t0 = e0; t0 < e1; t0 += DGOK_TILE_ELEMS){
        t1 = t0 + DGOK_TILE_ELEMS;
        if (t1 > e1){ t1 = e1; }
        n = t1 - t0;
        memcpy(g->Y + t0, g->F + t0, (size_t)n * sizeof(coeff_t));

        for (j = 0; j < g->k_eff; j++){
            coeff_t d = g->d_eff[j];
            bases_t u = g->u_f[j];
            if (d == 0.0){ continue; }
            memcpy(acc, g->F + oarrdss_block_index(g->k_F, g->act, u) * g->N + t0,
                   (size_t)n * sizeof(coeff_t));
            for (p = (ord_t)(g->act - 1u); p >= 1; p--){
                const coeff_t* Fp = g->F + oarrdss_block_index(g->k_F, p, u) * g->N + t0;
                for (e = 0; e < n; e++){
                    acc[e] = acc[e] * d + Fp[e];
                }
            }
            for (e = 0; e < n; e++){
                g->Y[t0 + e] += d * acc[e];
            }
        }
    }
    return OTI_OK;
}

int oarrdss_rom_eval_real_1pt_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                                 const coeff_t* deltas, ndarr_t* res){
    oarrdss_t packed;
    const oarrdss_t* a = arr;
    int64_t sh[DGOB_MAX_SDIM];
    int32_t ndim, d;
    bases_t u_stk[128], idx_stk[128], *u_f = u_stk, *idx_in = idx_stk, k_eff, j;
    coeff_t d_stk[128], *d_eff = d_stk;
    ord_t act;
    uint64_t N;
    dgor_1pt_arg_t arg;
    int st;

    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (nb > 0 && deltas == NULL){
        return OTI_ERR_ARGUMENT;
    }
    st = dgor_validate_bases(bases, nb);
    if (st != OTI_OK){
        return st;
    }

    oarrdss_init_empty(&packed);
    if (!dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_f(arr);
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){ return st; }
        a = &packed;
    }

    ndim = oarrdss_ndim(a);
    for (d = 0; d < ndim; d++){
        sh[d] = oarrdss_shape(a, d);
    }

    nd_init_empty(res);
    st = nd_alloc(NULL, OTI_F64, ndim, sh, ND_LAYOUT_F, 0, res);
    if (st != OTI_OK){
        oarrdss_free(&packed);
        return st;
    }

    N   = oarrdss_size(a);
    act = dgoa_clip_act(a, oarrdss_trc_order(a));
    if (N == 0){
        oarrdss_free(&packed);
        return OTI_OK;
    }
    if (act == 0 || oarrdss_nbases(a) == 0 || nb == 0){
        memcpy(res->data, oarrdss_data(a), (size_t)N * sizeof(coeff_t));
        oarrdss_free(&packed);
        return OTI_OK;
    }

    if (nb > 128){
        u_f    = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        idx_in = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_eff  = (coeff_t*)malloc((size_t)nb * sizeof(coeff_t));
        if (u_f == NULL || idx_in == NULL || d_eff == NULL){
            free(u_f); free(idx_in); free(d_eff);
            nd_release(res);
            oarrdss_free(&packed);
            return OTI_ERR_MEMORY;
        }
    }

    k_eff = dgor_match_bases(a, bases, nb, u_f, idx_in);
    for (j = 0; j < k_eff; j++){
        d_eff[j] = deltas[idx_in[j]];
    }

    arg.F     = oarrdss_data(a);
    arg.u_f   = u_f;
    arg.d_eff = d_eff;
    arg.Y     = (coeff_t*)res->data;
    arg.k_F   = oarrdss_nbases(a);
    arg.k_eff = k_eff;
    arg.act   = act;
    arg.N     = N;

    dgoa_par_for(N, (double)(1u + (uint64_t)k_eff * (uint64_t)act) * 0.6, dgor_1pt_chunk, &arg);

    if (u_f != u_stk){
        free(u_f); free(idx_in); free(d_eff);
    }
    oarrdss_free(&packed);
    return OTI_OK;
}

int oarrdss_rom_eval_to(const oarrdss_t* arr, const coeff_t* deltas, oarrdss_t* res){
    bases_t k, u, b_stk[128], *pb = NULL;
    ndarr_t r;
    int st;

    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    k = oarrdss_nbases(arr);
    if (k > 0 && deltas == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (k > 0 && oarrdss_is_dense(arr)){
        pb = (k <= 128) ? b_stk : (bases_t*)malloc((size_t)k * sizeof(bases_t));
        if (pb == NULL){ return OTI_ERR_MEMORY; }
        for (u = 0; u < k; u++){ pb[u] = (bases_t)(u + 1u); }
    } else {
        pb = (bases_t*)oarrdss_bases(arr);
    }

    nd_init_empty(&r);
    st = oarrdss_rom_eval_real_1pt_to(arr, pb, k, deltas, &r);
    if (pb != NULL && pb != b_stk && oarrdss_is_dense(arr)){
        free(pb);
    }
    if (st == OTI_OK){
        st = oarrdss_from_real_nd_to(&r, 0, ND_LAYOUT_F, res);
    }
    nd_release(&r);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     REAL MULTI-POINT (BLAS-3 + HORNER)     --------------------------
// -------------------------------------------------------------------------------------------------------

static inline void dgor_unravel_c(int64_t lin, int32_t ndim, const int64_t* shape, int64_t* idx){
    int32_t d;
    for (d = ndim - 1; d >= 0; d--){
        idx[d] = lin % shape[d];
        lin /= shape[d];
    }
}

static inline int64_t dgor_offset_of(int32_t ndim, const int64_t* idx, const int64_t* strides){
    int64_t off = 0;
    int32_t d;
    for (d = 0; d < ndim; d++){ off += idx[d] * strides[d]; }
    return off;
}

typedef struct {
    const coeff_t* F0;      ///< length N
    const coeff_t* Fim;     ///< (k_eff * act) x N, C-order (F-order as N x M with M = k_eff*act)
    const coeff_t* D_flat;  ///< T x k_eff, row-major (point-major)
    coeff_t*       Y;       ///< T x N, row-major (stored C-order as S_pts + S_F or F-order per point)
    uint64_t       T, N, M;
    bases_t        k_eff;
    ord_t          act;
} dgor_outer_arg_t;

// Each chunk handles a fixed tile of DGOR_BP points: builds Phi (Tb x M), calls ONE oti_dgemm!
static int dgor_outer_tile(void* varg, int64_t tile, int32_t worker){
    dgor_outer_arg_t* g = (dgor_outer_arg_t*)varg;
    uint64_t p0 = (uint64_t)tile * DGOR_BP;
    uint64_t p1 = p0 + DGOR_BP;
    uint64_t Tb, t, e, j;
    ord_t p;
    coeff_t* Phi;
    (void)worker;

    if (p1 > g->T){ p1 = g->T; }
    Tb = p1 - p0;

    Phi = (coeff_t*)malloc((size_t)(Tb * g->M) * sizeof(coeff_t));
    if (Phi == NULL){
        return OTI_ERR_MEMORY;
    }

    // Build Phi (Tb x M) in column-major for dgemm: Phi[t + ((p-1)*k_eff + j) * Tb] = d_{t,j}^p.
    for (j = 0; j < g->k_eff; j++){
        for (t = 0; t < Tb; t++){
            coeff_t d = g->D_flat[(p0 + t) * g->k_eff + j];
            coeff_t pw = d;
            Phi[t + j * Tb] = pw;
            for (p = 2; p <= g->act; p++){
                pw *= d;
                Phi[t + ((uint64_t)(p - 1u) * g->k_eff + j) * Tb] = pw;
            }
        }
    }

    // Y_tile is stored as Tb x N in F-order: Y_tile[t + e * Tb] = output(point p0+t, elem e).
    // Seed with F0.
    {
        coeff_t* Yt = g->Y + p0 * g->N;
        for (e = 0; e < g->N; e++){
            coeff_t f0 = g->F0[e];
            for (t = 0; t < Tb; t++){
                Yt[t + e * Tb] = f0;
            }
        }
        // Y_tile(Tb x N) += Phi(Tb x M) * Fim(M x N)  [or Fim^T(N x M)^T].
        // Here Fim is stored column-major as M x N: element (m, e) at Fim[m + e * M].
        oti_dgemm('N', 'N', (int)Tb, (int)g->N, (int)g->M,
                  1.0, Phi, (int)Tb, g->Fim, (int)g->M, 1.0, Yt, (int)Tb);
    }

    free(Phi);
    return OTI_OK;
}

int oarrdss_rom_eval_real_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                             const ndarr_t* const* deltas, int32_t mode, ndarr_t* res){
    oarrdss_t packed;
    const oarrdss_t* a = arr;
    int32_t pdim = 0, fdim, rdim, d;
    int64_t pshape[OTI_ND_MAXDIM], rshape[OTI_ND_MAXDIM];
    bases_t u_stk[128], idx_stk[128], *u_f = u_stk, *idx_in = idx_stk, k_eff, j;
    ord_t act, p;
    uint64_t T = 1, N, M;
    int st;

    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (mode != OTI_ROM_OUTER && mode != OTI_ROM_ELEMENTWISE){
        return OTI_ERR_ARGUMENT;
    }
    if (nb > 0 && deltas == NULL){
        return OTI_ERR_ARGUMENT;
    }
    st = dgor_validate_bases(bases, nb);
    if (st != OTI_OK){ return st; }

    for (j = 0; j < nb; j++){
        if (deltas[j] == NULL){ return OTI_ERR_ARGUMENT; }
        if (deltas[j]->dtype != OTI_F64){ return OTI_ERR_DTYPE; }
    }

    if (nb > 0){
        st = nd_broadcast_shapes((int32_t)nb, deltas, &pdim, pshape);
        if (st != OTI_OK){ return st; }
        for (d = 0; d < pdim; d++){
            if (pshape[d] == 0){ T = 0; }
            else if (T > 0){ T *= (uint64_t)pshape[d]; }
        }
    } else {
        pdim = 0;
        T = 1;
    }

    // Fast 1-point outer path (Horner, zero monomial allocation).
    if (mode == OTI_ROM_OUTER && pdim == 0 && nb > 0){
        coeff_t d_stk[128], *dv = (nb <= 128) ? d_stk : (coeff_t*)malloc((size_t)nb * sizeof(coeff_t));
        if (dv == NULL){ return OTI_ERR_MEMORY; }
        for (j = 0; j < nb; j++){ dv[j] = ((const coeff_t*)deltas[j]->data)[0]; }
        st = oarrdss_rom_eval_real_1pt_to(arr, bases, nb, dv, res);
        if (dv != d_stk){ free(dv); }
        return st;
    }

    oarrdss_init_empty(&packed);
    if (!dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_f(arr);
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){ return st; }
        a = &packed;
    }

    fdim = oarrdss_ndim(a);
    N    = oarrdss_size(a);
    act  = dgoa_clip_act(a, oarrdss_trc_order(a));

    if (mode == OTI_ROM_OUTER){
        rdim = pdim + fdim;
        if (rdim > OTI_ND_MAXDIM){ oarrdss_free(&packed); return OTI_ERR_SIZE; }
        for (d = 0; d < pdim; d++){ rshape[d] = pshape[d]; }
        for (d = 0; d < fdim; d++){ rshape[pdim + d] = oarrdss_shape(a, d); }

        nd_init_empty(res);
        st = nd_alloc(NULL, OTI_F64, rdim, rshape, ND_LAYOUT_F, 0, res);
        if (st != OTI_OK){ oarrdss_free(&packed); return st; }
        if (T == 0 || N == 0){ oarrdss_free(&packed); return OTI_OK; }

        if (nb > 128){
            u_f    = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
            idx_in = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
            if (u_f == NULL || idx_in == NULL){
                free(u_f); free(idx_in);
                nd_release(res); oarrdss_free(&packed);
                return OTI_ERR_MEMORY;
            }
        }
        k_eff = dgor_match_bases(a, bases, nb, u_f, idx_in);

        if (k_eff == 0 || act == 0){
            coeff_t* Y = (coeff_t*)res->data;
            const coeff_t* F0 = oarrdss_data(a);
            uint64_t t, e;
            for (e = 0; e < N; e++){
                for (t = 0; t < T; t++){ Y[t + e * T] = F0[e]; }
            }
            if (u_f != u_stk){ free(u_f); free(idx_in); }
            oarrdss_free(&packed);
            return OTI_OK;
        }

        // Gather D_flat (T x k_eff), Fim (M x N), run tiled BLAS-3 dgemm, scatter if tiles > 1.
        M = (uint64_t)k_eff * (uint64_t)act;
        if (!oti_lapack_fits(N) || !oti_lapack_fits(M)){
            if (u_f != u_stk){ free(u_f); free(idx_in); }
            nd_release(res); oarrdss_free(&packed);
            return OTI_ERR_SIZE;
        }
        {
            coeff_t* D_flat = (coeff_t*)malloc((size_t)(T * k_eff) * sizeof(coeff_t));
            coeff_t* Fim    = (coeff_t*)malloc((size_t)(M * N) * sizeof(coeff_t));
            coeff_t* Ytmp   = (coeff_t*)malloc((size_t)(T * N) * sizeof(coeff_t));
            int64_t coord[OTI_ND_MAXDIM];
            int64_t dstr[OTI_ND_MAXDIM];
            uint64_t t, e;
            bases_t k_F = oarrdss_nbases(a);

            if (D_flat == NULL || Fim == NULL || Ytmp == NULL){
                free(D_flat); free(Fim); free(Ytmp);
                if (u_f != u_stk){ free(u_f); free(idx_in); }
                nd_release(res); oarrdss_free(&packed);
                return OTI_ERR_MEMORY;
            }

            // Pack D_flat in C point order.
            for (j = 0; j < k_eff; j++){
                const ndarr_t* dj = deltas[idx_in[j]];
                int32_t lead = pdim - dj->ndim;
                for (d = 0; d < lead; d++){ dstr[d] = 0; }
                for (d = 0; d < dj->ndim; d++){
                    dstr[lead + d] = (dj->shape[d] == 1) ? 0 : dj->strides[d];
                }
                for (t = 0; t < T; t++){
                    dgor_unravel_c(t, pdim, pshape, coord);
                    D_flat[t * k_eff + j] = ((const coeff_t*)dj->data)[dgor_offset_of(pdim, coord, dstr)];
                }
            }

            // Pack Fim column-major (M x N): Fim[((p-1)*k_eff + j) + e * M].
            for (e = 0; e < N; e++){
                for (p = 1; p <= act; p++){
                    for (j = 0; j < k_eff; j++){
                        Fim[((uint64_t)(p - 1u) * k_eff + j) + e * M]
                            = oarrdss_data(a)[oarrdss_block_index(k_F, p, u_f[j]) * N + e];
                    }
                }
            }

            {
                dgor_outer_arg_t arg;
                int64_t ntiles = (int64_t)((T + DGOR_BP - 1u) / DGOR_BP);
                arg.F0     = oarrdss_data(a);
                arg.Fim    = Fim;
                arg.D_flat = D_flat;
                arg.Y      = Ytmp;
                arg.T      = T;
                arg.N      = N;
                arg.M      = M;
                arg.k_eff  = k_eff;
                arg.act    = act;

                if (ntiles <= 1){
                    st = dgor_outer_tile(&arg, 0, 0);
                } else {
                    st = oti_parallel_for_blas(NULL, ntiles, dgor_outer_tile, &arg);
                }
            }

            // Unpack tile-major Ytmp into F-order res (shape S_pts + S_F).
            if (st == OTI_OK){
                coeff_t* Y = (coeff_t*)res->data;
                int64_t pstr_f[OTI_ND_MAXDIM];
                int64_t st_f = 1;
                for (d = 0; d < pdim; d++){ pstr_f[d] = st_f; st_f *= pshape[d]; }
                for (t = 0; t < T; t += DGOR_BP){
                    uint64_t Tb = ((t + DGOR_BP) <= T) ? DGOR_BP : (T - t);
                    coeff_t* Yt = Ytmp + t * N;
                    uint64_t lt;
                    for (lt = 0; lt < Tb; lt++){
                        int64_t po;
                        dgor_unravel_c((int64_t)(t + lt), pdim, pshape, coord);
                        po = dgor_offset_of(pdim, coord, pstr_f);
                        for (e = 0; e < N; e++){
                            Y[po + (int64_t)e * (int64_t)T] = Yt[lt + e * Tb];
                        }
                    }
                }
            }

            free(D_flat); free(Fim); free(Ytmp);
        }

        if (u_f != u_stk){ free(u_f); free(idx_in); }
        oarrdss_free(&packed);
        if (st != OTI_OK){ nd_release(res); }
        return st;
    }

    // OTI_ROM_ELEMENTWISE: output shape = broadcast(S_F, S_pts), elementwise Horner.
    {
        ndarr_t f_dummy;
        const ndarr_t* ops[2];
        int64_t fshape[OTI_ND_MAXDIM];
        uint64_t R_sz = 1, r;
        int64_t coord[OTI_ND_MAXDIM];

        nd_init_empty(&f_dummy);
        f_dummy.ndim = fdim;
        for (d = 0; d < fdim; d++){
            fshape[d] = oarrdss_shape(a, d);
            f_dummy.shape[d] = fshape[d];
        }
        ops[0] = &f_dummy;
        if (nb > 0){
            ndarr_t p_dummy;
            nd_init_empty(&p_dummy);
            p_dummy.ndim = pdim;
            for (d = 0; d < pdim; d++){ p_dummy.shape[d] = pshape[d]; }
            ops[1] = &p_dummy;
            st = nd_broadcast_shapes(2, ops, &rdim, rshape);
        } else {
            rdim = fdim;
            for (d = 0; d < fdim; d++){ rshape[d] = fshape[d]; }
            st = OTI_OK;
        }
        if (st != OTI_OK){ oarrdss_free(&packed); return st; }

        for (d = 0; d < rdim; d++){
            if (rshape[d] == 0){ R_sz = 0; }
            else if (R_sz > 0){ R_sz *= (uint64_t)rshape[d]; }
        }

        nd_init_empty(res);
        st = nd_alloc(NULL, OTI_F64, rdim, rshape, ND_LAYOUT_F, 0, res);
        if (st != OTI_OK){ oarrdss_free(&packed); return st; }
        if (R_sz == 0){ oarrdss_free(&packed); return OTI_OK; }

        if (nb > 128){
            u_f    = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
            idx_in = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
            if (u_f == NULL || idx_in == NULL){
                free(u_f); free(idx_in);
                nd_release(res); oarrdss_free(&packed);
                return OTI_ERR_MEMORY;
            }
        }
        k_eff = dgor_match_bases(a, bases, nb, u_f, idx_in);

        {
            coeff_t* Y = (coeff_t*)res->data;
            const coeff_t* Fd = oarrdss_data(a);
            bases_t k_F = oarrdss_nbases(a);
            int64_t f_str[OTI_ND_MAXDIM], r_str[OTI_ND_MAXDIM];
            int64_t st_f = 1, st_r = 1;
            int32_t lead_f = rdim - fdim;
            for (d = 0; d < lead_f; d++){ f_str[d] = 0; }
            for (d = 0; d < fdim; d++){
                f_str[lead_f + d] = (fshape[d] == 1) ? 0 : st_f;
                st_f *= fshape[d];
            }
            for (d = 0; d < rdim; d++){ r_str[d] = st_r; st_r *= rshape[d]; }

            for (r = 0; r < R_sz; r++){
                int64_t foff, roff;
                coeff_t yval;
                dgor_unravel_c((int64_t)r, rdim, rshape, coord);
                foff = dgor_offset_of(rdim, coord, f_str);
                roff = dgor_offset_of(rdim, coord, r_str);
                yval = Fd[foff];
                for (j = 0; j < k_eff; j++){
                    const ndarr_t* dj = deltas[idx_in[j]];
                    int32_t lead_d = rdim - dj->ndim;
                    int64_t doff = 0;
                    coeff_t dv, acc;
                    bases_t u = u_f[j];
                    for (d = 0; d < dj->ndim; d++){
                        if (dj->shape[d] != 1){
                            doff += coord[lead_d + d] * dj->strides[d];
                        }
                    }
                    dv = ((const coeff_t*)dj->data)[doff];
                    if (dv == 0.0 || act == 0){ continue; }
                    acc = Fd[oarrdss_block_index(k_F, act, u) * N + foff];
                    for (p = (ord_t)(act - 1u); p >= 1; p--){
                        acc = acc * dv + Fd[oarrdss_block_index(k_F, p, u) * N + foff];
                    }
                    yval += dv * acc;
                }
                Y[roff] = yval;
            }
        }

        if (u_f != u_stk){ free(u_f); free(idx_in); }
        oarrdss_free(&packed);
        return OTI_OK;
    }
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     DIAGONAL-OTI DELTAS     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_rom_eval_oti_to(const oarrdss_t* arr, const bases_t* bases, bases_t nb,
                            const oarrdss_t* const* deltas, ord_t trc_out, int32_t mode,
                            oarrdss_t* res){
    oarrdss_t packed, acc, pw, term, fcoef;
    const oarrdss_t* a = arr;
    bases_t u_stk[128], idx_stk[128], *u_f = u_stk, *idx_in = idx_stk, k_eff, j;
    ord_t act, p;
    int32_t pdim = 0, fdim, rdim, d;
    int64_t pshape[OTI_ND_MAXDIM], rshape[OTI_ND_MAXDIM];
    dgob_shape_t Sr;
    int st;

    if (arr == NULL || res == NULL || dgob_check_kind(arr) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (mode != OTI_ROM_OUTER && mode != OTI_ROM_ELEMENTWISE){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_out > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (nb > 0 && deltas == NULL){
        return OTI_ERR_ARGUMENT;
    }
    st = dgor_validate_bases(bases, nb);
    if (st != OTI_OK){ return st; }

    for (j = 0; j < nb; j++){
        if (deltas[j] == NULL || dgob_check_kind(deltas[j]) != OTI_OK){
            return OTI_ERR_ARGUMENT;
        }
    }

    if (nb > 0){
        ndarr_t tmp_d[128];
        const ndarr_t* ops[128];
        ndarr_t* td = (nb <= 128) ? tmp_d : (ndarr_t*)malloc((size_t)nb * sizeof(ndarr_t));
        const ndarr_t** op = (nb <= 128) ? ops : (const ndarr_t**)malloc((size_t)nb * sizeof(ndarr_t*));
        if (td == NULL || op == NULL){
            free(td == tmp_d ? NULL : td);
            free(op == ops ? NULL : op);
            return OTI_ERR_MEMORY;
        }
        for (j = 0; j < nb; j++){
            nd_init_empty(&td[j]);
            td[j].ndim = oarrdss_ndim(deltas[j]);
            for (d = 0; d < td[j].ndim; d++){ td[j].shape[d] = oarrdss_shape(deltas[j], d); }
            op[j] = &td[j];
        }
        st = nd_broadcast_shapes((int32_t)nb, op, &pdim, pshape);
        if (td != tmp_d){ free(td); }
        if (op != ops){ free(op); }
        if (st != OTI_OK){ return st; }
    }

    oarrdss_init_empty(&packed);
    if (!dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_f(arr);
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){ return st; }
        a = &packed;
    }

    fdim = oarrdss_ndim(a);
    act  = dgoa_clip_act(a, oarrdss_trc_order(a));

    if (mode == OTI_ROM_OUTER){
        rdim = pdim + fdim;
        if (rdim > DGOB_MAX_SDIM){ oarrdss_free(&packed); return OTI_ERR_SIZE; }
        for (d = 0; d < pdim; d++){ rshape[d] = pshape[d]; }
        for (d = 0; d < fdim; d++){ rshape[pdim + d] = oarrdss_shape(a, d); }
    } else {
        ndarr_t fd, pd;
        const ndarr_t* ops[2];
        nd_init_empty(&fd); nd_init_empty(&pd);
        fd.ndim = fdim; for (d = 0; d < fdim; d++){ fd.shape[d] = oarrdss_shape(a, d); }
        pd.ndim = pdim; for (d = 0; d < pdim; d++){ pd.shape[d] = pshape[d]; }
        ops[0] = &fd; ops[1] = &pd;
        st = nd_broadcast_shapes(2, ops, &rdim, rshape);
        if (st != OTI_OK || rdim > DGOB_MAX_SDIM){
            oarrdss_free(&packed);
            return (st != OTI_OK) ? st : OTI_ERR_SIZE;
        }
    }

    Sr.sdim = rdim; Sr.layout = ND_LAYOUT_F;
    for (d = 0; d < rdim; d++){ Sr.ext[d] = (uint64_t)rshape[d]; }

    oarrdss_init_empty(&acc);
    oarrdss_init_empty(&pw);
    oarrdss_init_empty(&term);
    oarrdss_init_empty(&fcoef);

    int32_t out_kind = dgob_kind_of(a);
    {
        bases_t dk;
        for (dk = 0; dk < nb; dk++){
            if (deltas[dk] != NULL && dgob_kind_of(deltas[dk]) == OTI_META_DIAG_BASES){
                out_kind = OTI_META_DIAG_BASES;
                break;
            }
        }
    }

    st = oarrdss_zeros_nd_kind_to(out_kind, NULL, 0, rdim, rshape, ND_LAYOUT_F, trc_out, &acc);
    if (st != OTI_OK){
        oarrdss_free(&packed);
        return st;
    }

    // Seed acc with F0 broadcast to rshape.
    {
        oarrdss_t f0;
        dgob_shape_t sf = dgob_shape_f(a);
        oarrdss_init_empty(&f0);
        st = dgob_result_shape_kind(&f0, out_kind, NULL, 0, &sf, 0, NULL);
        if (st == OTI_OK && oarrdss_size(&f0) > 0){
            memcpy(oarrdss_data(&f0), oarrdss_data(a), (size_t)oarrdss_size(&f0) * sizeof(coeff_t));
        }
        if (st == OTI_OK){
            st = oarrdss_assign_to(&f0, &acc);
        }
        oarrdss_free(&f0);
    }

    if (st == OTI_OK && act > 0 && oarrdss_nbases(a) > 0 && nb > 0 && oarrdss_size(&acc) > 0){
        if (nb > 128){
            u_f    = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
            idx_in = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
            if (u_f == NULL || idx_in == NULL){
                free(u_f); free(idx_in);
                oarrdss_free(&acc); oarrdss_free(&packed);
                return OTI_ERR_MEMORY;
            }
        }
        k_eff = dgor_match_bases(a, bases, nb, u_f, idx_in);

        for (j = 0; j < k_eff && st == OTI_OK; j++){
            const oarrdss_t* dj = deltas[idx_in[j]];
            bases_t u = u_f[j];
            dgob_shape_t sf = dgob_shape_f(a);
            int64_t pd_ext[DGOB_MAX_SDIM];
            int32_t dj_dim = oarrdss_ndim(dj);
            oarrdss_t d_use;
            oarrdss_init_empty(&d_use);

            if (mode == OTI_ROM_OUTER && fdim > 0){
                for (d = 0; d < dj_dim; d++){ pd_ext[d] = oarrdss_shape(dj, d); }
                for (d = 0; d < fdim; d++){ pd_ext[dj_dim + d] = 1; }
                st = oarrdss_reshape_copy_to(dj, dj_dim + fdim, pd_ext, ND_LAYOUT_F, &d_use);
            } else {
                st = oarrdss_copy_to(dj, &d_use);
            }
            if (st != OTI_OK){ oarrdss_free(&d_use); break; }

            // Raise/clip d_use truncation order to trc_out.
            st = oarrdss_copy_to(&d_use, &pw);
            if (st == OTI_OK && oarrdss_trc_order(&pw) != trc_out){
                oarrdss_t pt;
                dgob_shape_t sp = dgob_shape_f(&pw);
                bases_t kp = oarrdss_nbases(&pw);
                ord_t ap = dgoa_clip_act(&pw, trc_out);
                oarrdss_init_empty(&pt);
                st = dgob_result_shape_kind(&pt, dgob_kind_of(&pw), oarrdss_bases(&pw), kp,
                                            &sp, trc_out, NULL);
                if (st == OTI_OK){
                    uint64_t szp = oarrdss_size(&pt);
                    memset(oarrdss_data(&pt), 0, (size_t)pt.blocks.shape[0] * (size_t)szp * sizeof(coeff_t));
                    if (szp > 0){
                        size_t copy_n = (size_t)(1u + (uint64_t)kp * (uint64_t)ap) * (size_t)szp;
                        memcpy(oarrdss_data(&pt), oarrdss_data(&pw), copy_n * sizeof(coeff_t));
                    }
                    oarrdss_set_act_order(&pt, ap);
                    dgob_move(&pt, &pw);
                }
            }
            if (st == OTI_OK){
                st = dgob_result_shape_kind(&fcoef, out_kind, NULL, 0, &sf, 0, NULL);
            }

            for (p = 1; p <= act && st == OTI_OK; p++){
                if (p > 1){
                    st = oarrdss_mul_OO_to(&pw, &d_use, &term);
                    if (st == OTI_OK){
                        dgob_shape_t st_s = dgob_shape_f(&term);
                        bases_t kt = oarrdss_nbases(&term);
                        ord_t at = dgoa_clip_act(&term, trc_out);
                        st = dgob_result_shape_kind(&pw, dgob_kind_of(&term), oarrdss_bases(&term),
                                                    kt, &st_s, trc_out, NULL);
                        if (st == OTI_OK){
                            uint64_t szt = oarrdss_size(&pw);
                            size_t copy_n = (size_t)(1u + (uint64_t)kt * (uint64_t)at) * (size_t)szt;
                            memset(oarrdss_data(&pw), 0, (size_t)pw.blocks.shape[0] * (size_t)szt * sizeof(coeff_t));
                            if (copy_n > 0){
                                memcpy(oarrdss_data(&pw), oarrdss_data(&term), copy_n * sizeof(coeff_t));
                            }
                            oarrdss_set_act_order(&pw, at);
                        }
                    }
                }
                if (st == OTI_OK){
                    uint64_t nf = oarrdss_size(&fcoef);
                    if (nf > 0){
                        memcpy(oarrdss_data(&fcoef),
                               oarrdss_data(a) + oarrdss_block_index(oarrdss_nbases(a), p, u) * nf,
                               (size_t)nf * sizeof(coeff_t));
                    }
                    st = oarrdss_mul_OO_to(&fcoef, &pw, &term);
                }
                if (st == OTI_OK){
                    st = oarrdss_sum_OO_to(&acc, &term, &acc);
                }
            }
            oarrdss_free(&d_use);
        }

        if (u_f != u_stk){ free(u_f); free(idx_in); }
    }

    oarrdss_free(&fcoef);
    oarrdss_free(&term);
    oarrdss_free(&pw);
    oarrdss_free(&packed);
    return (st == OTI_OK) ? dgob_store(&acc, res) : (oarrdss_free(&acc), st);
}

int dssoti_rom_eval_oti_to(const dssotinum_t* num, const bases_t* bases, bases_t nb,
                           const oarrdss_t* const* deltas, ord_t trc_out, oarrdss_t* res){
    oarrdss_t sc;
    int st;
    if (num == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    oarrdss_init_empty(&sc);
    st = oarrdss_from_dssoti_to(num, &sc);
    if (st == OTI_OK){
        st = oarrdss_rom_eval_oti_to(&sc, bases, nb, deltas, trc_out, OTI_ROM_OUTER, res);
    }
    oarrdss_free(&sc);
    return st;
}
