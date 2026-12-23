// Diagonal semi-sparse SoA utilities: extraction, truncated products, dot product, global layouts,
// moving_average, and interp1d (PLAN-diagonal.md Phase 2).
// Unity-included from src/c/diagonal.c; static prefix: dgou_.
//
// Zero precomputed multiplication tables; zero dhelpl_t; zero #pragma omp critical.

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     EXTRACTION     --------------------------------------------------
// -------------------------------------------------------------------------------------------------------

static int dgou_extract_impl(imdir_t idx, ord_t order, int deriv, const oarrdss_t* arr,
                             oarrdss_t* res){
    oarrdss_t packed, local;
    const oarrdss_t* a = arr;
    dgob_shape_t s;
    bases_t k, base = 0;
    int32_t u = -1;
    ord_t trc, act, trc_out, p;
    uint64_t sz;
    int st;

    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }
    if (order == 0){
        return oarrdss_copy_to(arr, res);
    }

    oarrdss_init_empty(&packed);
    oarrdss_init_empty(&local);

    if (!dgob_canon(arr)){
        s = dgob_shape_f(arr);
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){ return st; }
        a = &packed;
    }

    s   = dgob_shape_f(a);
    k   = oarrdss_nbases(a);
    trc = oarrdss_trc_order(a);
    act = dgoa_clip_act(a, trc);
    trc_out = (order <= trc) ? (ord_t)(trc - order) : 0;

    st = dgob_result_shape_kind(&local, dgob_kind_of(a), oarrdss_bases(a), k, &s, trc_out, NULL);
    if (st != OTI_OK){
        oarrdss_free(&packed);
        return st;
    }

    sz = oarrdss_size(&local);
    if (sz > 0){
        coeff_t* dst = oarrdss_data(&local);
        memset(dst, 0, (size_t)local.blocks.shape[0] * (size_t)sz * sizeof(coeff_t));

        if (order <= act && dssoti_global_to_pure_base(idx, order, &base)){
            u = dgob_find_base(a, base);
        }
        if (u >= 0){
            const coeff_t* src = oarrdss_data(a);
            coeff_t fact_q = 1.0;
            uint64_t e;
            if (deriv){
                for (p = 2; p <= order; p++){ fact_q *= (coeff_t)p; }
            }
            // Real block of result is the order-`order` coefficient (times q! if deriv).
            {
                const coeff_t* s0 = src + oarrdss_block_index(k, order, (bases_t)u) * sz;
                for (e = 0; e < sz; e++){
                    dst[e] = deriv ? (s0[e] * fact_q) : s0[e];
                }
            }
            // Remaining pure orders along the same base b (since e_b * e_c = 0 for b != c).
            {
                coeff_t scale = fact_q;
                for (p = 1; p <= trc_out && (ord_t)(order + p) <= act; p++){
                    const coeff_t* sp = src + oarrdss_block_index(k, (ord_t)(order + p), (bases_t)u) * sz;
                    coeff_t* dp       = dst + oarrdss_block_index(k, p, (bases_t)u) * sz;
                    if (deriv){
                        scale *= (coeff_t)(order + p) / (coeff_t)p;
                    }
                    for (e = 0; e < sz; e++){
                        dp[e] = deriv ? (sp[e] * scale) : sp[e];
                    }
                }
                oarrdss_set_act_order(&local, (act > order) ? (ord_t)(act - order) : 0);
            }
        } else {
            oarrdss_set_act_order(&local, 0);
        }
    } else {
        oarrdss_set_act_order(&local, 0);
    }

    oarrdss_free(&packed);
    return dgob_store(&local, res);
}

int oarrdss_extract_im_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res){
    return dgou_extract_impl(idx, order, 0, arr, res);
}

int oarrdss_extract_deriv_to(imdir_t idx, ord_t order, const oarrdss_t* arr, oarrdss_t* res){
    return dgou_extract_impl(idx, order, 1, arr, res);
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     TRUNCATED ALGEBRA     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_trunc_matmul_OO_to(ord_t orda, const oarrdss_t* A, ord_t ordb, const oarrdss_t* B,
                               oarrdss_t* res){
    oarrdss_t pa, pb, local;
    const oarrdss_t *ua = A, *ub = B;
    dgok_pair_plan_t plan;
    uint64_t m, kin, n, sa, sb, sr;
    ord_t trc, ord_r;
    dgob_shape_t S;
    int st;

    if (A == NULL || B == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(B) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&pa);
    oarrdss_init_empty(&pb);
    oarrdss_init_empty(&local);

    if (!dgob_canon(A)){
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &pa);
        if (st != OTI_OK){ return st; }
        ua = &pa;
    }
    if (!dgob_canon(B)){
        dgob_shape_t Sb = dgob_shape_f(B);
        st = dgob_pack(B, &Sb, &pb);
        if (st != OTI_OK){ oarrdss_free(&pa); return st; }
        ub = &pb;
    }

    m   = oarrdss_nrows(ua);
    kin = oarrdss_ncols(ua);
    n   = oarrdss_ncols(ub);
    if (kin != oarrdss_nrows(ub) || !oti_lapack_fits(m) || !oti_lapack_fits(kin)
        || !oti_lapack_fits(n)){
        oarrdss_free(&pa);
        oarrdss_free(&pb);
        return OTI_ERR_SIZE;
    }

    trc = (oarrdss_trc_order(ua) > oarrdss_trc_order(ub))
          ? oarrdss_trc_order(ua) : oarrdss_trc_order(ub);
    ord_r = (ord_t)(orda + ordb);

    st = dgok_pair_init(ua, ub, &plan);
    if (st != OTI_OK){
        oarrdss_free(&pa);
        oarrdss_free(&pb);
        return st;
    }

    S = dgob_shape2(m, n, ND_LAYOUT_F);
    {
        const bases_t* ub_ptr = plan.path0 ? oarrdss_bases(ua)
                                : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        st = dgob_result_shape_kind(&local, plan.kind, ub_ptr, plan.nu, &S, trc, NULL);
    }
    if (st == OTI_OK){
        sa = m * kin;
        sb = kin * n;
        sr = m * n;
        if (sr > 0){
            coeff_t* R = oarrdss_data(&local);
            memset(R, 0, (size_t)local.blocks.shape[0] * (size_t)sr * sizeof(coeff_t));
            if (m > 0 && kin > 0 && n > 0 && ord_r <= trc
                && orda <= oarrdss_act_order(ua) && ordb <= oarrdss_act_order(ub)){
                const coeff_t* Ad = oarrdss_data(ua);
                const coeff_t* Bd = oarrdss_data(ub);
                bases_t ka = oarrdss_nbases(ua), kb = oarrdss_nbases(ub), u;
                if (orda == 0 && ordb == 0){
                    oti_dgemm('N', 'N', (int)m, (int)n, (int)kin,
                              1.0, Ad, (int)m, Bd, (int)kin, 0.0, R, (int)m);
                } else if (orda == 0){
                    for (u = 0; u < plan.nu; u++){
                        int32_t ib = plan.path0 ? (int32_t)u : plan.ib[u];
                        if (ib >= 0){
                            oti_dgemm('N', 'N', (int)m, (int)n, (int)kin, 1.0,
                                      Ad, (int)m,
                                      Bd + oarrdss_block_index(kb, ordb, (bases_t)ib) * sb, (int)kin,
                                      1.0, R + oarrdss_block_index(plan.nu, ord_r, u) * sr, (int)m);
                        }
                    }
                } else if (ordb == 0){
                    for (u = 0; u < plan.nu; u++){
                        int32_t ia = plan.path0 ? (int32_t)u : plan.ia[u];
                        if (ia >= 0){
                            oti_dgemm('N', 'N', (int)m, (int)n, (int)kin, 1.0,
                                      Ad + oarrdss_block_index(ka, orda, (bases_t)ia) * sa, (int)m,
                                      Bd, (int)kin,
                                      1.0, R + oarrdss_block_index(plan.nu, ord_r, u) * sr, (int)m);
                        }
                    }
                } else {
                    for (u = 0; u < plan.nu; u++){
                        int32_t ia = plan.path0 ? (int32_t)u : plan.ia[u];
                        int32_t ib = plan.path0 ? (int32_t)u : plan.ib[u];
                        if (ia >= 0 && ib >= 0){
                            oti_dgemm('N', 'N', (int)m, (int)n, (int)kin, 1.0,
                                      Ad + oarrdss_block_index(ka, orda, (bases_t)ia) * sa, (int)m,
                                      Bd + oarrdss_block_index(kb, ordb, (bases_t)ib) * sb, (int)kin,
                                      1.0, R + oarrdss_block_index(plan.nu, ord_r, u) * sr, (int)m);
                        }
                    }
                }
                oarrdss_set_act_order(&local, ord_r);
            } else {
                oarrdss_set_act_order(&local, 0);
            }
        }
    }

    dgok_pair_free(&plan);
    oarrdss_free(&pa);
    oarrdss_free(&pb);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

int oarrdss_trunc_sub_OO_to(ord_t order, const oarrdss_t* A, const oarrdss_t* B, oarrdss_t* res){
    oarrdss_t tmp;
    int st;
    if (A == NULL || B == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(B) != OTI_OK
        || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!dgob_same_shape(A, B)){
        return OTI_ERR_SIZE;
    }
    oarrdss_init_empty(&tmp);
    st = oarrdss_sub_OO_to(A, B, &tmp);
    if (st == OTI_OK){
        st = oarrdss_get_order_im_to(order, &tmp, res);
    }
    oarrdss_free(&tmp);
    return st;
}

int oarrdss_dot_product_OO_to(const oarrdss_t* A, const oarrdss_t* B, dssotinum_t* res){
    oarrdss_t pa, pb;
    const oarrdss_t *ua = A, *ub = B;
    dgok_pair_plan_t plan;
    uint64_t sz;
    bases_t ka, kb, u;
    ord_t trc, aa, ab, p, s;
    int st;

    if (A == NULL || B == NULL || res == NULL
        || dgob_check_kind(A) != OTI_OK || dgob_check_kind(B) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    sz = oarrdss_size(A);
    if (sz != oarrdss_size(B)){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&pa);
    oarrdss_init_empty(&pb);
    if (!dgob_canon(A)){
        dgob_shape_t Sa = dgob_shape_f(A);
        st = dgob_pack(A, &Sa, &pa);
        if (st != OTI_OK){ return st; }
        ua = &pa;
    }
    if (!dgob_canon(B)){
        dgob_shape_t Sb = dgob_shape_f(B);
        st = dgob_pack(B, &Sb, &pb);
        if (st != OTI_OK){ oarrdss_free(&pa); return st; }
        ub = &pb;
    }

    trc = (oarrdss_trc_order(ua) > oarrdss_trc_order(ub))
          ? oarrdss_trc_order(ua) : oarrdss_trc_order(ub);
    aa = dgoa_clip_act(ua, trc);
    ab = dgoa_clip_act(ub, trc);
    ka = oarrdss_nbases(ua);
    kb = oarrdss_nbases(ub);

    st = dgok_pair_init(ua, ub, &plan);
    if (st != OTI_OK){
        oarrdss_free(&pa);
        oarrdss_free(&pb);
        return st;
    }

    {
        bases_t stk[128], *heap = NULL;
        const bases_t* ub_ptr = plan.path0 ? oarrdss_bases(ua)
                                : ((plan.kind == OTI_META_DIAG_DENSE) ? NULL : plan.u);
        if (plan.nu > 0 && ub_ptr == NULL && plan.kind == OTI_META_DIAG_DENSE){
            bases_t bu, *buf = stk;
            if (plan.nu > 128){
                buf = (bases_t*)malloc((size_t)plan.nu * sizeof(bases_t));
                if (buf == NULL){
                    dgok_pair_free(&plan);
                    oarrdss_free(&pa);
                    oarrdss_free(&pb);
                    return OTI_ERR_MEMORY;
                }
                heap = buf;
            }
            for (bu = 0; bu < plan.nu; bu++){ buf[bu] = (bases_t)(bu + 1u); }
            ub_ptr = buf;
        }
        st = dssoti_create_empty_to(ub_ptr, plan.nu, trc, res);
        free(heap);
    }
    if (st == OTI_OK && sz > 0){
        const coeff_t* Ad = oarrdss_data(ua);
        const coeff_t* Bd = oarrdss_data(ub);
        uint64_t e;
        double re = 0.0;
        for (e = 0; e < sz; e++){ re += Ad[e] * Bd[e]; }
        res->re = re;
        ord_t act = (ord_t)(aa + ab);
        if (act > trc){ act = trc; }
        for (u = 0; u < plan.nu; u++){
            int32_t ia = plan.path0 ? (int32_t)u : plan.ia[u];
            int32_t ib = plan.path0 ? (int32_t)u : plan.ib[u];
            for (p = 1; p <= act; p++){
                double acc = 0.0;
                ord_t slo = (p > ab) ? (ord_t)(p - ab) : 0;
                ord_t shi = (p < aa) ? p : aa;
                for (s = slo; s <= shi; s++){
                    ord_t t = (ord_t)(p - s);
                    if (s > 0 && ia < 0){ continue; }
                    if (t > 0 && ib < 0){ continue; }
                    const coeff_t* Ap = (s == 0) ? Ad : (Ad + oarrdss_block_index(ka, s, (bases_t)ia) * sz);
                    const coeff_t* Bp = (t == 0) ? Bd : (Bd + oarrdss_block_index(kb, t, (bases_t)ib) * sz);
                    for (e = 0; e < sz; e++){ acc += Ap[e] * Bp[e]; }
                }
                res->p_im[dssoti_im_index(plan.nu, p, u)] = acc;
            }
        }
        res->act_order = act;
    }

    dgok_pair_free(&plan);
    oarrdss_free(&pa);
    oarrdss_free(&pb);
    return st;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     GLOBAL LAYOUTS     ----------------------------------------------
// -------------------------------------------------------------------------------------------------------

static void dgou_block_to_rowmajor(const coeff_t* blk, uint64_t nrows, uint64_t ncols,
                                   coeff_t f, coeff_t* out){
    uint64_t r, c;
    for (r = 0; r < nrows; r++){
        for (c = 0; c < ncols; c++){
            out[r * ncols + c] = f * blk[r + c * nrows];
        }
    }
}

int oarrdss_get_all_ims_to(const oarrdss_t* arr, bases_t nbasis, ord_t order, int derivs,
                           coeff_t* out){
    oarrdss_t packed;
    const oarrdss_t* a = arr;
    uint64_t sz, nr, nc, ndirs;
    bases_t k, u;
    ord_t trc, act, p;
    coeff_t fact = 1.0;
    int st;

    if (arr == NULL || out == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (sshelp_ndir_total_checked(nbasis, order, &ndirs) != SSHELP_OK){
        return OTI_ERR_SIZE;
    }
    sz = oarrdss_size(arr);
    memset(out, 0, (size_t)(1u + ndirs) * (size_t)sz * sizeof(coeff_t));
    if (sz == 0){
        return OTI_OK;
    }

    oarrdss_init_empty(&packed);
    if (oarrdss_ndim(arr) > 2 || !dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_of(arr);
        s.layout = ND_LAYOUT_C;
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){ return st; }
        /* Relabel packed C-order array as 1-D so nr=sz, nc=1 copies row-major directly. */
        packed.blocks.ndim       = 2;
        packed.blocks.shape[1]   = (int64_t)sz;
        packed.blocks.strides[1] = 1;
        nd_update_flags(&packed.blocks);
        a = &packed;
    }

    nr  = oarrdss_nrows(a);
    nc  = oarrdss_ncols(a);
    k   = oarrdss_nbases(a);
    trc = oarrdss_trc_order(a);
    act = dgoa_clip_act(a, (order < trc) ? order : trc);
    dgou_block_to_rowmajor(oarrdss_data(a), nr, nc, 1.0, out);

    for (p = 1; p <= act && k > 0; p++){
        fact *= (coeff_t)p;
        for (u = 0; u < k; u++){
            bases_t b = oarrdss_is_dense(a) ? (bases_t)(u + 1u) : oarrdss_bases(a)[u];
            imdir_t g = 0;
            uint64_t pos;
            if (b > nbasis){ continue; }
            if (dssoti_pure_global_index(b, p, &g) != OTI_OK){ continue; }
            pos = 1u + (uint64_t)sshelp_order_offset(nbasis, p) + (uint64_t)g;
            dgou_block_to_rowmajor(oarrdss_data(a) + oarrdss_block_index(k, p, u) * sz,
                                   nr, nc, derivs ? fact : 1.0, out + pos * sz);
        }
    }

    oarrdss_free(&packed);
    return OTI_OK;
}

bases_t oarrdss_order_max_base(ord_t p, const oarrdss_t* arr){
    bases_t k, u;
    uint64_t sz;
    oarrdss_t packed;
    const oarrdss_t* a = arr;

    if (arr == NULL || p == 0 || p > oarrdss_act_order(arr) || p > oarrdss_trc_order(arr)
        || dgob_check_kind(arr) != OTI_OK){
        return 0;
    }
    k  = oarrdss_nbases(arr);
    sz = oarrdss_size(arr);
    if (k == 0 || sz == 0){ return 0; }

    oarrdss_init_empty(&packed);
    if (!dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_f(arr);
        if (dgob_pack(arr, &s, &packed) != OTI_OK){ return 0; }
        a = &packed;
    }

    for (u = k; u > 0; u--){
        bases_t idx = (bases_t)(u - 1u);
        const coeff_t* blk = oarrdss_data(a) + oarrdss_block_index(k, p, idx) * sz;
        uint64_t e;
        for (e = 0; e < sz; e++){
            if (blk[e] != 0.0){
                bases_t b = oarrdss_is_dense(a) ? (bases_t)(idx + 1u) : oarrdss_bases(a)[idx];
                oarrdss_free(&packed);
                return b;
            }
        }
    }

    oarrdss_free(&packed);
    return 0;
}

int oarrdss_get_order_im_array_to(ord_t p, const oarrdss_t* arr, ndir_t width, coeff_t* out){
    oarrdss_t packed;
    const oarrdss_t* a = arr;
    uint64_t nr, nc, sz, r, c;
    bases_t k, u;
    int st;

    if (arr == NULL || out == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_ndim(arr) > 2){
        return OTI_ERR_SHAPE;
    }
    nr = oarrdss_nrows(arr);
    nc = oarrdss_ncols(arr);
    sz = nr * nc;
    memset(out, 0, (size_t)sz * (size_t)width * sizeof(coeff_t));
    if (sz == 0 || width == 0){
        return OTI_OK;
    }

    oarrdss_init_empty(&packed);
    if (!dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_f(arr);
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){ return st; }
        a = &packed;
    }

    if (p == 0){
        const coeff_t* sd = oarrdss_data(a);
        for (r = 0; r < nr; r++){
            for (c = 0; c < nc; c++){
                out[r * (nc * width) + c] = sd[r + c * nr];
            }
        }
    } else if (p <= oarrdss_act_order(a) && p <= oarrdss_trc_order(a)){
        k = oarrdss_nbases(a);
        for (u = 0; u < k; u++){
            bases_t b = oarrdss_is_dense(a) ? (bases_t)(u + 1u) : oarrdss_bases(a)[u];
            imdir_t g = 0;
            const coeff_t* sd;
            if (dssoti_pure_global_index(b, p, &g) != OTI_OK || g >= width){
                continue;
            }
            sd = oarrdss_data(a) + oarrdss_block_index(k, p, u) * sz;
            for (r = 0; r < nr; r++){
                for (c = 0; c < nc; c++){
                    out[r * (nc * width) + c + nc * (uint64_t)g] = sd[r + c * nr];
                }
            }
        }
    }

    oarrdss_free(&packed);
    return OTI_OK;
}

int oarrdss_add_order_im_array(ord_t p, const coeff_t* in, ndir_t width, oarrdss_t* arr){
    uint64_t nr, nc, sz, r, c;
    ndir_t g;
    int st;

    if (in == NULL || arr == NULL || dgob_check_kind(arr) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (!(arr->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }
    if (oarrdss_ndim(arr) > 2){
        return OTI_ERR_SHAPE;
    }
    nr = oarrdss_nrows(arr);
    nc = oarrdss_ncols(arr);
    sz = nr * nc;
    if (sz == 0 || width == 0){
        return OTI_OK;
    }

    if (p == 0){
        coeff_t* d = oarrdss_data(arr);
        for (r = 0; r < nr; r++){
            for (c = 0; c < nc; c++){
                d[r * arr->blocks.strides[1] + c * (oarrdss_ndim(arr) == 2 ? arr->blocks.strides[2] : 0)]
                    += in[r * (nc * width) + c];
            }
        }
        return OTI_OK;
    }

    // Collect nonzero pure directions and grow layout once.
    {
        bases_t *add_b = NULL;
        bases_t nadd = 0, cap = 0;
        for (g = 0; g < width; g++){
            bases_t b = 0;
            int nz = 0;
            if (!dssoti_global_to_pure_base(g, p, &b)){
                continue;
            }
            for (r = 0; r < nr && !nz; r++){
                for (c = 0; c < nc; c++){
                    if (in[r * (nc * width) + c + nc * (uint64_t)g] != 0.0){
                        nz = 1;
                        break;
                    }
                }
            }
            if (nz){
                st = dgob_bases_insert_sorted(&add_b, &nadd, &cap, b);
                if (st != OTI_OK){ free(add_b); return st; }
            }
        }
        if (nadd == 0){
            free(add_b);
            return OTI_OK;
        }
        st = oarrdss_grow_layout(arr, add_b, nadd, p);
        free(add_b);
        if (st != OTI_OK){ return st; }
    }

    {
        bases_t k = oarrdss_nbases(arr), u;
        int64_t bs = oarrdss_bstride(arr);
        int64_t s1 = (oarrdss_ndim(arr) >= 1) ? arr->blocks.strides[1] : 0;
        int64_t s2 = (oarrdss_ndim(arr) == 2) ? arr->blocks.strides[2] : 0;
        for (u = 0; u < k; u++){
            bases_t b = oarrdss_is_dense(arr) ? (bases_t)(u + 1u) : oarrdss_bases(arr)[u];
            imdir_t gi = 0;
            coeff_t* d;
            if (dssoti_pure_global_index(b, p, &gi) != OTI_OK || gi >= width){
                continue;
            }
            d = oarrdss_data(arr) + (int64_t)oarrdss_block_index(k, p, u) * bs;
            for (r = 0; r < nr; r++){
                for (c = 0; c < nc; c++){
                    d[(int64_t)r * s1 + (int64_t)c * s2]
                        += in[r * (nc * width) + c + nc * (uint64_t)gi];
                }
            }
        }
        oarrdss_raise_act(arr, p);
    }
    return OTI_OK;
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     FILTERS & INTERPOLATION     -------------------------------------
// -------------------------------------------------------------------------------------------------------

int oarrdss_moving_average_to(const oarrdss_t* arr, uint64_t size, oarrdss_t* res){
    oarrdss_t packed, local;
    const oarrdss_t* a = arr;
    uint64_t n, l, r, b, nb, i, j;
    dgob_shape_t S;
    int st;

    if (arr == NULL || res == NULL
        || dgob_check_kind(arr) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (size == 0){
        return OTI_ERR_SIZE;
    }
    if (!dgob_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    oarrdss_init_empty(&packed);
    oarrdss_init_empty(&local);

    if (!dgob_canon(arr)){
        dgob_shape_t s = dgob_shape_f(arr);
        st = dgob_pack(arr, &s, &packed);
        if (st != OTI_OK){ return st; }
        a = &packed;
    }

    n = oarrdss_size(a);
    S = dgob_shape2(n, 1u, ND_LAYOUT_F);
    st = dgob_result_shape_kind(&local, dgob_kind_of(a), oarrdss_bases(a), oarrdss_nbases(a),
                                &S, oarrdss_trc_order(a), NULL);
    if (st == OTI_OK && n > 0){
        nb = (uint64_t)local.blocks.shape[0];
        l  = size - size / 2u - 1u;
        r  = size - l;
        double inv_sz = 1.0 / (double)size;
        for (b = 0; b < nb; b++){
            const coeff_t* src = oarrdss_data(a) + b * n;
            coeff_t* dst       = oarrdss_data(&local) + b * n;
            for (i = 0; i < n; i++){
                double sum = 0.0;
                for (j = 0; j < size; j++){
                    int64_t idx = (int64_t)i - (int64_t)l + (int64_t)j;
                    if (idx < 0){ idx = 0; }
                    else if ((uint64_t)idx >= n){ idx = (int64_t)(n - 1u); }
                    sum += src[idx];
                }
                dst[i] = sum * inv_sz;
            }
        }
        (void)r;
        oarrdss_set_act_order(&local, oarrdss_act_order(a));
    }

    oarrdss_free(&packed);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}

int oarrdss_interp1d_o_to(const oarrdss_t* xvals, const oarrdss_t* yvals, const dssotinum_t* x,
                          dssotinum_t* res){
    uint64_t n, i;
    dssotinum_t xi = dssoti_init(), xi1 = dssoti_init();
    dssotinum_t yi = dssoti_init(), yi1 = dssoti_init();
    dssotinum_t dy = dssoti_init(), dx = dssoti_init(), slope = dssoti_init();
    dssotinum_t dxx = dssoti_init(), prod = dssoti_init();
    int st;

    if (xvals == NULL || yvals == NULL || x == NULL || res == NULL
        || dgob_check_kind(xvals) != OTI_OK || dgob_check_kind(yvals) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    n = oarrdss_nrows(xvals);
    if (n == 0 || oarrdss_nrows(yvals) < n){
        return OTI_ERR_SIZE;
    }
    if (n == 1){
        return oarrdss_get_item_to(0, 0, yvals, res);
    }

    // Clamp outside [x0.re, x_{n-1}.re].
    {
        coeff_t x0 = oarrdss_data(xvals)[0];
        coeff_t xn = oarrdss_data(xvals)[(int64_t)(n - 1u) * xvals->blocks.strides[1]];
        if (x->re <= x0){
            return oarrdss_get_item_to(0, 0, yvals, res);
        }
        if (x->re >= xn){
            return oarrdss_get_item_to(n - 1u, 0, yvals, res);
        }
    }

    for (i = 0; i + 1 < n; i++){
        coeff_t xr1 = oarrdss_data(xvals)[(int64_t)(i + 1u) * xvals->blocks.strides[1]];
        if (x->re <= xr1){
            break;
        }
    }
    st = oarrdss_get_item_to(i, 0, xvals, &xi);
    if (st == OTI_OK){ st = oarrdss_get_item_to(i + 1u, 0, xvals, &xi1); }
    if (st == OTI_OK){ st = oarrdss_get_item_to(i, 0, yvals, &yi); }
    if (st == OTI_OK){ st = oarrdss_get_item_to(i + 1u, 0, yvals, &yi1); }
    if (st == OTI_OK){ st = dssoti_sub_oo_to(&yi1, &yi, &dy); }
    if (st == OTI_OK){ st = dssoti_sub_oo_to(&xi1, &xi, &dx); }
    if (st == OTI_OK){ st = dssoti_div_oo_to(&dy, &dx, &slope); }
    if (st == OTI_OK){ st = dssoti_sub_oo_to(x, &xi, &dxx); }
    if (st == OTI_OK){ st = dssoti_mul_oo_to(&slope, &dxx, &prod); }
    if (st == OTI_OK){ st = dssoti_sum_oo_to(&prod, &yi, res); }

    dssoti_free(&xi); dssoti_free(&xi1);
    dssoti_free(&yi); dssoti_free(&yi1);
    dssoti_free(&dy); dssoti_free(&dx); dssoti_free(&slope);
    dssoti_free(&dxx); dssoti_free(&prod);
    return st;
}

int oarrdss_interp1d_O_to(const oarrdss_t* xvals, const oarrdss_t* yvals, const oarrdss_t* X,
                          oarrdss_t* res){
    oarrdss_t pX, local;
    const oarrdss_t* uX = X;
    uint64_t sz, e;
    int st;

    if (xvals == NULL || yvals == NULL || X == NULL || res == NULL
        || dgob_check_kind(xvals) != OTI_OK || dgob_check_kind(yvals) != OTI_OK
        || dgob_check_kind(X) != OTI_OK || dgob_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrdss_nrows(xvals) == 0 || oarrdss_nrows(yvals) < oarrdss_nrows(xvals)){
        return OTI_ERR_SIZE;
    }

    oarrdss_init_empty(&pX);
    oarrdss_init_empty(&local);
    if (!dgob_canon(X)){
        dgob_shape_t s = dgob_shape_f(X);
        st = dgob_pack(X, &s, &pX);
        if (st != OTI_OK){ return st; }
        uX = &pX;
    }

    {
        dgob_shape_t s = dgob_shape_f(uX);
        bases_t k = oarrdss_nbases(uX);
        ord_t trc = oarrdss_trc_order(uX);
        st = dgob_result_shape_kind(&local, dgob_kind_of(uX), oarrdss_bases(uX), k, &s, trc, NULL);
        if (st == OTI_OK){
            sz = oarrdss_size(&local);
            if (sz > 0){
                memset(oarrdss_data(&local), 0,
                       (size_t)local.blocks.shape[0] * (size_t)sz * sizeof(coeff_t));
                for (e = 0; e < sz; e++){
                    dssotinum_t xv = dssoti_init(), yv = dssoti_init();
                    st = dgob_get_elem_offset(uX, (int64_t)e, &xv);
                    if (st == OTI_OK){ st = oarrdss_interp1d_o_to(xvals, yvals, &xv, &yv); }
                    if (st == OTI_OK && yv.nbases > 0 && yv.p_bases != NULL){
                        st = oarrdss_grow_layout(&local, yv.p_bases, yv.nbases, yv.trc_order);
                    }
                    if (st == OTI_OK){
                        st = dgob_put_elem(&local, (int64_t)e, &yv);
                    }
                    dssoti_free(&xv);
                    dssoti_free(&yv);
                    if (st != OTI_OK){ break; }
                }
            }
        }
    }

    oarrdss_free(&pX);
    return (st == OTI_OK) ? dgob_store(&local, res) : (oarrdss_free(&local), st);
}
