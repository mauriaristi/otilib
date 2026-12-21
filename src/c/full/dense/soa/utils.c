// Dense SoA arrays: order and derivative plumbing, trunc_matmul / trunc_sub / dot_product, rom_eval,
// global layouts, moving_average and interp1d (include/oti/dense/soa/utils.h). Template:
// src/c/semisparse/soa/utils.c.
//
// Unity-included from src/c/dense.c: static helpers carry the dnou_ prefix. A dense array over bases
// 1..nact has local numbering equal to global numbering, so there are no unions, remaps or ranks of
// bases lists: an operand over fewer bases is a prefix of the result layout and is read in place at its
// own block offsets. Temporaries are malloc'd and freed inside each call: no coefficient-sized buffer
// outlives a call.


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     HELPERS     -----------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Tells whether res shares its buffer with arr (then results go through a call-local array).
static int dnou_alias(const oarr_t* res, const oarr_t* arr){

    return dnob_may_alias(res, arr) != ND_SHARE_NONE;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Installs a call-local array into res (in place via oarr_assign_to() when `res` keeps the same
// shape, compact layout and a fitting reservation; else moved, releasing res's old buffer).
static void dnou_install(oarr_t* tmp, oarr_t* res){

    if (oarr_owns(res) && dnob_same_shape(tmp, res) && oarr_nact(res) >= oarr_nact(tmp)
        && oarr_trc_order(res) >= oarr_trc_order(tmp)
        && dnob_block_layout_ok(res, dnob_shape_of(tmp).layout)
        && oarr_assign_to(tmp, res) == DN_OK){
        return;
    }

    dnob_move(tmp, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The array the result is written to: res itself, or the call-local tmp when res is an operand. Makes
// it a zero array of element shape S over at least (nact, trc) (act_order 0), keeping a fitting
// reservation on `res`.
static int dnou_target_s(oarr_t* res, int alias, oarr_t* tmp, bases_t nact, const dnob_shape_t* S,
                         ord_t trc, oarr_t** p_out){

    size_t n;
    bases_t rk;
    ord_t rtrc;
    int status;

    *p_out = alias ? tmp : res;

    // The call-local result replaces the buffer of `res`: not that of a view or a shared array.
    if (alias && !dnob_can_replace(res)){
        return OTI_ERR_BUSY;
    }

    status = alias ? dnob_result_shape_s(*p_out, nact, S, trc, &n)
                   : dnob_out_shape_s(*p_out, nact, S, trc, &rk, &rtrc, &n);

    if (status == DN_OK){

        if (n > 0){
            memset(oarr_data(*p_out), 0, n * sizeof(coeff_t));
        }

        oarr_set_act_order(*p_out, 0);

    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnou_target_s() for the element shape of `like` (elementwise results).
static int dnou_target(oarr_t* res, int alias, oarr_t* tmp, bases_t nact, const oarr_t* like,
                       ord_t trc, oarr_t** p_out){

    dnob_shape_t S = dnob_shape_of(like);

    S.layout = ND_LAYOUT_F;

    return dnou_target_s(res, alias, tmp, nact, &S, trc, p_out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnou_target_s() for the matrix shape nrows x ncols.
static int dnou_target2(oarr_t* res, int alias, oarr_t* tmp, bases_t nact, uint64_t nrows,
                        uint64_t ncols, ord_t trc, oarr_t** p_out){

    dnob_shape_t S = dnob_shape2(nrows, ncols);

    return dnou_target_s(res, alias, tmp, nact, &S, trc, p_out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Finishes a call: when the result was built in the call-local array (alias set), installs it on
// success; releases the call-local array either way.
static int dnou_finish(int status, int alias, oarr_t* tmp, oarr_t* res){

    if (status == DN_OK && alias){
        dnou_install(tmp, res);
    }

    oarr_free(tmp);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether n reals are all zero.
static int dnou_zero(const coeff_t* x, uint64_t n){

    uint64_t e;

    for (e = 0; e < n; e++){

        if (x[e] != 0.0){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Highest order whose blocks can hold nonzeros.
static inline ord_t dnou_top(const oarr_t* arr){

    return (oarr_act_order(arr) < oarr_trc_order(arr)) ? oarr_act_order(arr) : oarr_trc_order(arr);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     EXTRACTION     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Shared body of oarr_extract_im_to() and oarr_extract_deriv_to(): the block version of
// oti_extract_im_to() / oti_extract_deriv_to().
static int dnou_extract_common(imdir_t idx, ord_t order, const oarr_t* arr, int deriv, oarr_t* res){

    bases_t k = oarr_nact(arr), gl[256], r[256], d[256];
    uint64_t m = oarr_size(arr), e, bs, bd;
    ord_t trc_r, act_r, s, so;
    ndir_t Ns, j;
    oarr_t tmp, *out;
    oarr_init_empty(&tmp);
    int alias = dnou_alias(res, arr), status;
    sshelp_rank_tab_t tab;
    coeff_t fg, f;
    const coeff_t* src;
    coeff_t* dst;

    if (order == 0){
        return oarr_copy_to(arr, res);
    }

    // Order above trc: a real zero array with truncation order 0.
    if (order > oarr_trc_order(arr)){

        status = dnou_target(res, alias, &tmp, 0, arr, 0, &out);

        if (status == DN_OK && alias){
            dnob_move(&tmp, res);
        }

        oarr_free(&tmp);

        return status;

    }

    trc_r  = (ord_t)(oarr_trc_order(arr) - order);
    status = dnou_target(res, alias, &tmp, k, arr, trc_r, &out);

    if (status != DN_OK){
        return dnou_finish(status, alias, &tmp, res);
    }

    // A direction above act_order, or with a base above nact, gives zero (in the layout (nact, trc_r)).
    if (order > oarr_act_order(arr) || !dnutil_dir_inside(idx, order, k)){

        if (alias){
            dnob_move(&tmp, res);
        }

        oarr_free(&tmp);

        return DN_OK;

    }

    act_r = (ord_t)(oarr_act_order(arr) - order);

    if (sshelp_rank_tab_init(&tab, k, oarr_trc_order(arr)) != SSHELP_OK){

        oarr_free(&tmp);
        return DN_ERR_MEMORY;

    }

    sshelp_unrank((ndir_t)idx, order, gl);
    fg  = deriv ? dnutil_tuple_factor(gl, order) : 1.0;
    src = oarr_data(arr) + oarr_block_index(k, order, idx) * m;

    for (e = 0; e < m; e++){
        oarr_data(out)[e] = fg * src[e];
    }

    // Every quotient direction r of order s maps to the input direction r * g of order s + order.
    for (s = 1; s <= act_r; s++){

        Ns = sshelp_ndir_order(k, s);
        so = (ord_t)(s + order);
        bd = oarr_block_index(k, s, 0);
        bs = oarr_block_index(k, so, 0);

        memset(r, 0, (size_t)s * sizeof(bases_t));

        for (j = 0; j < Ns; j++){

            dnutil_merge_tuples(r, s, gl, order, d);
            src = oarr_data(arr) + (bs + sshelp_rank(d, so, &tab)) * m;
            dst = oarr_data(out) + (bd + j) * m;
            f   = deriv ? dnutil_tuple_factor(d, so) / dnutil_tuple_factor(r, s) : 1.0;

            for (e = 0; e < m; e++){
                dst[e] = f * src[e];
            }

            sshelp_next_dir(r, s, k);

        } // end for

    } // end for

    sshelp_rank_tab_free(&tab);

    dnob_expand_inplace(oarr_data(out), k, trc_r, oarr_nact(out), oarr_trc_order(out), m);
    oarr_set_act_order(out, (k == 0) ? 0 : act_r);

    // extract_im / extract_deriv lowers trc_order by order: install directly when aliased.
    if (alias){
        dnob_move(&tmp, res);
    }

    oarr_free(&tmp);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_extract_im_to(imdir_t idx, ord_t order, const oarr_t* arr, oarr_t* res){
    DN_ASSERT_NN(arr); DN_ASSERT_NN(res);

    DNOB_IN1(arr, res, oarr_extract_im_to(idx, order, c_.in[0], c_.res));

    return dnou_extract_common(idx, order, arr, 0, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_extract_deriv_to(imdir_t idx, ord_t order, const oarr_t* arr, oarr_t* res){
    DN_ASSERT_NN(arr); DN_ASSERT_NN(res);

    DNOB_IN1(arr, res, oarr_extract_deriv_to(idx, order, c_.in[0], c_.res));

    return dnou_extract_common(idx, order, arr, 1, res);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     TRUNCATED ALGEBRA     -------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarr_trunc_matmul_OO_to(ord_t orda, const oarr_t* A, ord_t ordb, const oarr_t* B,
                            oarr_t* res, dhelpl_t dhl){

    int32_t both_c = 0;
    const oarr_t *A0 = A, *B0 = B;
    uint64_t nrows, ninner, ncols, r_rows, r_cols;
    uint64_t sa, sb, sr, e;
    bases_t nu;
    ord_t trc;
    unsigned ordr;
    ndir_t Na = 0, Nb = 0, i, j;
    const coeff_t *Ea = NULL, *Eb = NULL;
    coeff_t *work = NULL, *R;
    oarr_t tmp, *out;
    oarr_init_empty(&tmp);
    int alias, status;
    dnok_pairsrc_t src;
    bases_t ui[256], uj[256];

    if (A != NULL && B != NULL && res != NULL && dnob_is_matrix(A) && dnob_is_matrix(B)
        && dnob_shared_layout(A, B) == ND_LAYOUT_C && dnob_res_direct(res)
        && (!oarr_owns(res) || oarr_ndim(res) != 2
            || oarr_shape(res, 0) != oarr_shape(A, 0)
            || oarr_shape(res, 1) != oarr_shape(B, 1)
            || dnob_block_layout_ok(res, ND_LAYOUT_C))){
        both_c = 1;
    }

    if (!both_c){
        DNOB_IN2(A, B, res, oarr_trunc_matmul_OO_to(orda, c_.in[0], ordb, c_.in[1], c_.res, dhl));
    }

    if (!dnob_is_matrix(A) || !dnob_is_matrix(B) || oarr_ncols(A) != oarr_nrows(B)){
        return DN_ERR_SIZE;
    }

    r_rows = oarr_nrows(A);
    r_cols = oarr_ncols(B);

    // Both C-compact: C = A * B in C order is identical bytes to B^T * A^T in F order (no packing).
    if (both_c){

        ord_t ot = orda;

        orda   = ordb;
        ordb   = ot;
        A      = B0;
        B      = A0;
        nrows  = oarr_ncols(A);
        ninner = oarr_nrows(A);
        ncols  = oarr_nrows(B);

    } else {

        nrows  = oarr_nrows(A);
        ninner = oarr_ncols(A);
        ncols  = oarr_ncols(B);

    }

    sa    = nrows * ninner;
    sb    = ninner * ncols;
    sr    = nrows * ncols;
    nu    = (oarr_nact(A) > oarr_nact(B)) ? oarr_nact(A) : oarr_nact(B);
    trc   = (oarr_trc_order(A) > oarr_trc_order(B)) ? oarr_trc_order(A) : oarr_trc_order(B);
    ordr  = (unsigned)orda + ordb;
    alias = dnou_alias(res, A0) || dnou_alias(res, B0);

    if (!oti_lapack_fits(nrows) || !oti_lapack_fits(ninner) || !oti_lapack_fits(ncols)){
        return DN_ERR_SIZE;
    }

    // Each operand's order block is a prefix of the layout over nu bases: only its own directions
    // are read, the rest are zero.
    if (ordr <= trc){

        if (orda == 0){

            Na = 1;
            Ea = oarr_data(A);

        } else if (orda <= dnou_top(A)){

            Na = sshelp_ndir_order(oarr_nact(A), orda);
            Ea = oarr_data(A) + oarr_block_index(oarr_nact(A), orda, 0) * sa;

        }

        if (ordb == 0){

            Nb = 1;
            Eb = oarr_data(B);

        } else if (ordb <= dnou_top(B)){

            Nb = sshelp_ndir_order(oarr_nact(B), ordb);
            Eb = oarr_data(B) + oarr_block_index(oarr_nact(B), ordb, 0) * sb;

        }

        if (!oti_lapack_fits(ncols * Nb)){
            return DN_ERR_SIZE;
        }

    }

    {
        dnob_shape_t S = dnob_shape2(r_rows, r_cols);

        S.layout = both_c ? ND_LAYOUT_C : ND_LAYOUT_F;
        status   = dnou_target_s(res, alias, &tmp, nu, &S, trc, &out);
    }

    if (status != DN_OK){
        return dnou_finish(status, alias, &tmp, res);
    }

    if (Ea != NULL && Eb != NULL && Na > 0 && Nb > 0 && sr > 0 && ninner > 0){

        R = oarr_data(out) + oarr_block_index(oarr_nact(out), (ord_t)ordr, 0) * sr;

        if (orda == 0){

            // A_0 [B_1 ... B_Nb]: the order-ordb blocks of B and of the result are contiguous.
            oti_dgemm('N', 'N', (int)nrows, (int)(ncols * Nb), (int)ninner, 1.0, Ea, (int)nrows, Eb,
                      (int)ninner, 0.0, R, (int)nrows);

        } else if (ordb == 0){

            for (i = 0; i < Na; i++){

                const coeff_t* Ai = Ea + (uint64_t)i * sa;

                if (dnou_zero(Ai, sa)){
                    continue;
                }

                oti_dgemm('N', 'N', (int)nrows, (int)ncols, (int)ninner, 1.0, Ai, (int)nrows, Eb,
                          (int)ninner, 0.0, R + (uint64_t)i * sr, (int)nrows);

            } // end for

        } else {

            work = (sr < SIZE_MAX / sizeof(coeff_t) / Nb - 1)
                   ? (coeff_t*)malloc((size_t)sr * Nb * sizeof(coeff_t) + 1) : NULL;

            if (work == NULL){
                return dnou_finish(DN_ERR_MEMORY, alias, &tmp, res);
            }

            src = dnok_pairsrc_init(nu, orda, ordb, dhl);
            dnok_tuple_reset(ui, orda);

            for (i = 0; i < Na; i++){

                const coeff_t* Ai = Ea + (uint64_t)i * sa;

                if (!dnou_zero(Ai, sa)){

                    oti_dgemm('N', 'N', (int)nrows, (int)(ncols * Nb), (int)ninner, 1.0, Ai,
                              (int)nrows, Eb, (int)ninner, 0.0, work, (int)nrows);

                    dnok_tuple_reset(uj, ordb);

                    for (j = 0; j < Nb; j++){

                        const coeff_t* Wj = work + (uint64_t)j * sr;
                        ndir_t d = dnok_pair_idx(&src, i, ui, j, uj);
                        coeff_t* Rd = R + (uint64_t)d * sr;

                        for (e = 0; e < sr; e++){
                            Rd[e] += Wj[e];
                        }

                        if (src.fallback){
                            sshelp_next_dir(uj, ordb, nu);
                        }

                    } // end for

                }

                if (src.fallback){
                    sshelp_next_dir(ui, orda, nu);
                }

            } // end for

            dnok_pairsrc_free(&src);
            free(work);

        } // end if

        oarr_set_act_order(out, (ord_t)ordr);

    } // end if

    return dnou_finish(DN_OK, alias, &tmp, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_trunc_sub_OO_to(ord_t order, const oarr_t* A, const oarr_t* B, oarr_t* res){

    DNOB_IN2(A, B, res, oarr_trunc_sub_OO_to(order, c_.in[0], c_.in[1], c_.res));

    bases_t nu = (oarr_nact(A) > oarr_nact(B)) ? oarr_nact(A) : oarr_nact(B);
    ord_t trc = (oarr_trc_order(A) > oarr_trc_order(B)) ? oarr_trc_order(A) : oarr_trc_order(B);
    uint64_t m = oarr_size(A), e, i, n;
    oarr_t tmp, *out;
    oarr_init_empty(&tmp);
    int alias = dnou_alias(res, A) || dnou_alias(res, B), status;
    const coeff_t* S;
    coeff_t* D;

    if (!dnob_same_shape(A, B)){
        return DN_ERR_SIZE;
    }

    status = dnou_target(res, alias, &tmp, nu, A, trc, &out);

    if (status != DN_OK){
        return dnou_finish(status, alias, &tmp, res);
    }

    if (order == 0){

        for (e = 0; e < m; e++){
            oarr_data(out)[e] = oarr_data(A)[e] - oarr_data(B)[e];
        }

    } else if (order <= trc && nu > 0){

        D = oarr_data(out) + oarr_block_index(oarr_nact(out), order, 0) * m;

        if (order <= dnou_top(A) && oarr_nact(A) > 0){

            n = sshelp_ndir_order(oarr_nact(A), order);
            S = oarr_data(A) + oarr_block_index(oarr_nact(A), order, 0) * m;

            for (i = 0; i < n * m; i++){
                D[i] += S[i];
            }

        }

        if (order <= dnou_top(B) && oarr_nact(B) > 0){

            n = sshelp_ndir_order(oarr_nact(B), order);
            S = oarr_data(B) + oarr_block_index(oarr_nact(B), order, 0) * m;

            for (i = 0; i < n * m; i++){
                D[i] -= S[i];
            }

        }

        oarr_set_act_order(out, order);

    } // end if

    return dnou_finish(DN_OK, alias, &tmp, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_dot_product_OO_to(const oarr_t* A, const oarr_t* B, otinum_t* res, dhelpl_t dhl){

    DNOB_IN2(A, B, NULL, oarr_dot_product_OO_to(c_.in[0], c_.in[1], res, dhl));

    uint64_t m = oarr_size(A), e;
    bases_t nu = (oarr_nact(A) > oarr_nact(B)) ? oarr_nact(A) : oarr_nact(B);
    ord_t trc = (oarr_trc_order(A) > oarr_trc_order(B)) ? oarr_trc_order(A) : oarr_trc_order(B);
    ord_t atop = dnou_top(A), btop = dnou_top(B), p, q;
    otinum_t tmp = oti_init();
    coeff_t s, re;
    int status;

    if (oarr_size(A) != oarr_size(B)){
        return DN_ERR_SIZE;
    }

    status = oti_create_empty_to(nu, trc, &tmp);

    if (status != DN_OK){
        return status;
    }

    re = 0.0;

    for (e = 0; e < m; e++){
        re += oarr_data(A)[e] * oarr_data(B)[e];
    }

    tmp.re = re;

    for (p = 0; p <= atop; p++){

        ndir_t Np = (p == 0) ? 1 : sshelp_ndir_order(oarr_nact(A), p), i, j;
        uint64_t bp = oarr_block_index(oarr_nact(A), p, 0);

        for (q = 0; q <= btop && p + q <= trc; q++){

            ndir_t Nq = (q == 0) ? 1 : sshelp_ndir_order(oarr_nact(B), q);
            uint64_t bq = oarr_block_index(oarr_nact(B), q, 0);
            coeff_t* Rq;
            dnok_pairsrc_t src;
            bases_t ui[256], uj[256];

            if (p + q == 0 || Np == 0 || Nq == 0){
                continue;
            }

            src = dnok_pairsrc_init(nu, p, q, dhl);
            Rq  = tmp.p_im + sshelp_order_offset(nu, (ord_t)(p + q));
            dnok_tuple_reset(ui, p);

            for (i = 0; i < Np; i++){

                const coeff_t* Ai = oarr_data(A) + (bp + i) * m;

                if (!dnou_zero(Ai, m)){

                    dnok_tuple_reset(uj, q);

                    for (j = 0; j < Nq; j++){

                        const coeff_t* Bj = oarr_data(B) + (bq + j) * m;

                        s = 0.0;

                        for (e = 0; e < m; e++){
                            s += Ai[e] * Bj[e];
                        }

                        Rq[dnok_pair_idx(&src, i, ui, j, uj)] += s;

                        if (src.fallback){
                            sshelp_next_dir(uj, q, nu);
                        }

                    } // end for

                }

                if (src.fallback){
                    sshelp_next_dir(ui, p, nu);
                }

            } // end for

            dnok_pairsrc_free(&src);

        } // end for

    } // end for

    tmp.act_order = (nu == 0) ? 0 : (((unsigned)atop + btop < trc) ? (ord_t)(atop + btop) : trc);

    status = oti_copy_to(&tmp, res);
    oti_free(&tmp);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ROM EVALUATION     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarr_rom_eval_to(const oarr_t* arr, const coeff_t* deltas, oarr_t* res){
    DN_ASSERT_NN(arr); DN_ASSERT_NN(res);

    DNOB_IN1(arr, res, oarr_rom_eval_to(c_.in[0], deltas, c_.res));

    bases_t k = oarr_nact(arr), v;
    uint64_t m = oarr_size(arr);
    ord_t top = (k == 0) ? 0 : dnou_top(arr);
    const coeff_t* dp_stk[64];
    const coeff_t** D_ptrs = dp_stk;
    oarr_t local;
    int status;

    oarr_init_empty(&local);

    if (k > 64){
        D_ptrs = (const coeff_t**)malloc((size_t)k * sizeof(const coeff_t*));
        if (D_ptrs == NULL){
            return DN_ERR_MEMORY;
        }
    }

    for (v = 0; v < k; v++){
        D_ptrs[v] = deltas + v;
    }

    status = oarr_zeros_nd_to(0, oarr_ndim(arr), arr->blocks.shape + 1, ND_LAYOUT_F, 0, &local);
    if (status == DN_OK && m > 0){
        status = oti_rom_eval_real_outer_core(oarr_data(arr), oarr_data(arr) + m, NULL, m, k, top,
                                              D_ptrs, 1u, oarr_data(&local));
    }

    if (status == DN_OK){
        status = oarr_zeros_nd_to(0, oarr_ndim(arr), arr->blocks.shape + 1, ND_LAYOUT_F, 0, res);
        if (status == DN_OK && m > 0){
            memcpy(oarr_data(res), oarr_data(&local), (size_t)m * sizeof(coeff_t));
        }
    }
    oarr_free(&local);

    if (D_ptrs != dp_stk){
        free(D_ptrs);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline int dnou_rom_res_writeable(const oarr_t* res){

    if (res == NULL){
        return 0;
    }
    if (res->blocks.data != NULL || oarr_is_view(res)){
        return (res->blocks.flags & ND_WRITEABLE) != 0;
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnou_rom_bcast_deltas(bases_t nb, const oarr_t* const* deltas,
                                 int32_t* p_ndim, int64_t* shape_pts){

    ndarr_t d_stk[64];
    const ndarr_t* p_stk[64];
    ndarr_t* desc = d_stk;
    const ndarr_t** ptrs = p_stk;
    bases_t i;
    int st;

    if (nb == 0){
        *p_ndim = 0;
        return OTI_OK;
    }

    if (nb > 64){
        desc = (ndarr_t*)malloc((size_t)nb * sizeof(ndarr_t));
        ptrs = (const ndarr_t**)malloc((size_t)nb * sizeof(const ndarr_t*));
        if (desc == NULL || ptrs == NULL){
            free(desc);
            free(ptrs);
            return OTI_ERR_MEMORY;
        }
    }

    for (i = 0; i < nb; i++){
        int32_t nd = oarr_ndim(deltas[i]);
        int32_t ax;
        nd_init_empty(&desc[i]);
        desc[i].ndim  = nd;
        desc[i].dtype = OTI_F64;
        for (ax = 0; ax < nd; ax++){
            desc[i].shape[ax]   = deltas[i]->blocks.shape[ax + 1];
            desc[i].strides[ax] = deltas[i]->blocks.strides[ax + 1];
        }
        ptrs[i] = &desc[i];
    }

    st = nd_broadcast_shapes((int32_t)nb, ptrs, p_ndim, shape_pts);

    if (desc != d_stk){ free(desc); }
    if (ptrs != p_stk){ free(ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnou_rom_expand_delta_outer(const oarr_t* dv, bases_t ku, ord_t trc_out,
                                       int32_t ndim_pts, const int64_t* shape_pts, uint64_t P,
                                       const coeff_t** out_ptr, oarr_t* owned){

    bases_t kd = oarr_nact(dv);
    ord_t trc_d = oarr_trc_order(dv);
    ord_t dt = (kd == 0) ? 0 : ((oarr_act_order(dv) < trc_d) ? oarr_act_order(dv) : trc_d);
    int same_shape = (oarr_ndim(dv) == ndim_pts);
    int32_t ax;
    dnob_shape_t S_pts;
    uint64_t nblocks = 0, sz_out = 0;
    size_t need = 0;
    int st = OTI_OK;

    oarr_init_empty(owned);
    if (dt > trc_out){ dt = trc_out; }

    for (ax = 0; same_shape && ax < ndim_pts; ax++){
        if (dv->blocks.shape[ax + 1] != shape_pts[ax]){
            same_shape = 0;
        }
    }

    if (same_shape && dnob_elems_compact(dv, ND_LAYOUT_C)
        && (dt == 0 || (kd == ku && trc_d >= trc_out))){
        *out_ptr = oarr_data(dv);
        return OTI_OK;
    }

    S_pts.sdim = ndim_pts;
    S_pts.layout = ND_LAYOUT_C;
    for (ax = 0; ax < ndim_pts; ax++){
        S_pts.ext[ax] = (uint64_t)shape_pts[ax];
    }

    st = dnob_layout_size(ku, trc_out, &S_pts, 1, &nblocks, &sz_out, &need);
    if (st == OTI_OK){
        st = dnob_new_owned(owned, need, ku, trc_out);
    }
    if (st != OTI_OK){
        return st;
    }
    dnob_set_layout(owned, nblocks, &S_pts);
    if (need > 0){
        memset(oarr_data(owned), 0, need * sizeof(coeff_t));
    }

    if (P > 0){
        ndarr_t src_desc, bview, dst_desc;
        ord_t p;

        nd_init_empty(&src_desc);
        src_desc.ndim  = oarr_ndim(dv);
        src_desc.dtype = OTI_F64;
        for (ax = 0; ax < src_desc.ndim; ax++){
            src_desc.shape[ax]   = dv->blocks.shape[ax + 1];
            src_desc.strides[ax] = dv->blocks.strides[ax + 1];
        }

        nd_init_empty(&dst_desc);
        dst_desc.ndim  = ndim_pts;
        dst_desc.dtype = OTI_F64;
        if (ndim_pts > 0){
            int64_t stride = 1;
            for (ax = ndim_pts - 1; ax >= 0; ax--){
                dst_desc.shape[ax]   = shape_pts[ax];
                dst_desc.strides[ax] = stride;
                stride *= shape_pts[ax];
            }
        }
        nd_update_flags(&dst_desc);
        dst_desc.flags |= ND_WRITEABLE;

        // Order 0 (real block).
        src_desc.data = oarr_data(dv);
        nd_init_empty(&bview);
        st = nd_view_broadcast_to(&src_desc, ndim_pts, shape_pts, &bview);
        if (st == OTI_OK){
            dst_desc.data = oarr_data(owned);
            st = nd_assign(NULL, &bview, &dst_desc);
        }

        // Dense prefix orders 1..dt: direction d of (kd, p) is direction d of (ku, p).
        for (p = 1; p <= dt && st == OTI_OK && kd > 0; p++){
            ndir_t np = sshelp_ndir_order(kd, p), d;
            uint64_t os = oarr_block_index(kd, p, 0);
            uint64_t od = oarr_block_index(ku, p, 0);
            for (d = 0; d < np && st == OTI_OK; d++){
                src_desc.data = oarr_data(dv) + (int64_t)(os + d) * oarr_bstride(dv);
                nd_init_empty(&bview);
                st = nd_view_broadcast_to(&src_desc, ndim_pts, shape_pts, &bview);
                if (st == OTI_OK){
                    dst_desc.data = oarr_data(owned) + (od + d) * P;
                    st = nd_assign(NULL, &bview, &dst_desc);
                }
            }
        }
    }

    if (st == OTI_OK){
        oarr_set_act_order(owned, dt);
        *out_ptr = oarr_data(owned);
    } else {
        oarr_free(owned);
    }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_rom_eval_oti_to(const otinum_t* num, const bases_t* bases, bases_t nb,
                        const oarr_t* const* deltas, ord_t trc_out, oarr_t* res, dhelpl_t dhl){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, ku = 0, v;
    ord_t dact_stk[64];
    const coeff_t* dp_stk[64];
    uint64_t map_stk[512];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    ord_t* d_act = dact_stk;
    const coeff_t** D_ptrs = dp_stk;
    oarr_t* D_own = NULL;
    uint64_t* im_map = NULL;
    int32_t ndim_pts = 0, ax;
    int64_t shape_pts[OTI_ND_MAXDIM];
    dnob_shape_t S_pts;
    oarr_t local;
    uint64_t nblocks = 0, P = 0;
    size_t need = 0;
    ord_t top, out_act = 0;
    int st = OTI_OK;

    oarr_init_empty(&local);

    if (num == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_out > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (!dnou_rom_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    for (v = 0; v < nb; v++){
        if (deltas[v] == NULL){
            return OTI_ERR_ARGUMENT;
        }
    }

    st = dnou_rom_bcast_deltas(nb, deltas, &ndim_pts, shape_pts);
    if (st != OTI_OK){
        return st;
    }
    if (ndim_pts > DNOB_MAX_SDIM){
        return OTI_ERR_SIZE;
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_act   = (ord_t*)malloc((size_t)nb * sizeof(ord_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        if (pos_eff == NULL || src_idx == NULL || d_act == NULL || D_ptrs == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = dnsu_rom_prune(num->nact, bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    top = (num->nact == 0) ? 0 : ((num->act_order < num->trc_order) ? num->act_order : num->trc_order);
    if (top > 0 && k_eff > 0){
        for (v = 0; v < k_eff; v++){
            const oarr_t* dv = deltas[src_idx[v]];
            ord_t dt = (oarr_nact(dv) == 0) ? 0
                     : ((oarr_act_order(dv) < oarr_trc_order(dv)) ? oarr_act_order(dv) : oarr_trc_order(dv));
            if (dt > trc_out){ dt = trc_out; }
            if (dt > 0 && oarr_nact(dv) > ku){
                ku = oarr_nact(dv);
            }
        }
    }

    S_pts.sdim = ndim_pts;
    S_pts.layout = ND_LAYOUT_C;
    for (ax = 0; ax < ndim_pts; ax++){
        S_pts.ext[ax] = (uint64_t)shape_pts[ax];
    }

    st = dnob_layout_size(ku, trc_out, &S_pts, 1, &nblocks, &P, &need);
    if (st == OTI_OK){
        st = dnob_new_owned(&local, need, ku, trc_out);
    }
    if (st != OTI_OK){
        goto cleanup;
    }
    dnob_set_layout(&local, nblocks, &S_pts);

    if (P == 0 || top == 0 || k_eff == 0){
        if (P > 0){
            coeff_t* out = oarr_data(&local);
            uint64_t t;
            for (t = 0; t < P; t++){
                out[t] = num->re;
            }
            if (nblocks > 1u){
                memset(out + P, 0, (size_t)(nblocks - 1u) * (size_t)P * sizeof(coeff_t));
            }
        }
        oarr_set_act_order(&local, 0);
        st = dnob_store(&local, res);
        goto cleanup;
    }

    D_own = (oarr_t*)malloc((size_t)k_eff * sizeof(oarr_t));
    if (D_own == NULL){
        st = OTI_ERR_MEMORY;
        goto cleanup;
    }
    for (v = 0; v < k_eff; v++){
        oarr_init_empty(&D_own[v]);
    }

    for (v = 0; v < k_eff; v++){
        const oarr_t* dv = deltas[src_idx[v]];
        ord_t dt = (oarr_nact(dv) == 0) ? 0
                 : ((oarr_act_order(dv) < oarr_trc_order(dv)) ? oarr_act_order(dv) : oarr_trc_order(dv));
        d_act[v] = (dt < trc_out) ? dt : trc_out;
        st = dnou_rom_expand_delta_outer(dv, ku, trc_out, ndim_pts, shape_pts, P,
                                         &D_ptrs[v], &D_own[v]);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    if (k_eff < num->nact){
        ndir_t n_im = 0;
        if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        im_map = (n_im <= 512) ? map_stk : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
        if (im_map == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        st = oti_rom_build_im_map(pos_eff, k_eff, num->nact, top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    st = oti_rom_eval_oti_outer_core(&num->re, num->p_im, im_map, 1u, k_eff, top,
                                     D_ptrs, d_act, P, ku, trc_out,
                                     oarr_data(&local), &out_act, dhl);
    if (st == OTI_OK){
        oarr_set_act_order(&local, out_act);
        st = dnob_store(&local, res);
    }

cleanup:
    if (D_own != NULL){
        for (v = 0; v < k_eff; v++){
            oarr_free(&D_own[v]);
        }
        free(D_own);
    }
    oarr_free(&local);
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (d_act != dact_stk){ free(d_act); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnou_rom_pack_F(const oarr_t* arr, const bases_t* pos_eff, bases_t k_eff,
                           ord_t top, int32_t target_layout,
                           const coeff_t** p_Cre, const coeff_t** p_Cim,
                           oarr_t* packed_out, coeff_t** owned_out){

    bases_t k_F = oarr_nact(arr);
    uint64_t M = oarr_size(arr);
    ndir_t n_im_eff = 0;
    uint64_t map_stk[512];
    uint64_t* im_map = NULL;
    dnob_shape_t St;
    const coeff_t* src_base;
    int64_t src_bs;
    int st = OTI_OK;

    oarr_init_empty(packed_out);
    *owned_out = NULL;
    *p_Cre = NULL;
    *p_Cim = NULL;

    if (top > 0 && k_eff > 0){
        if (sshelp_ndir_total_checked(k_eff, top, &n_im_eff) != SSHELP_OK){
            return OTI_ERR_MEMORY;
        }
    }

    if (dnob_elems_compact(arr, target_layout)){
        src_base = oarr_data(arr);
        src_bs   = oarr_bstride(arr);
        if (k_eff == k_F){
            *p_Cre = src_base;
            *p_Cim = (n_im_eff > 0) ? (src_base + src_bs) : NULL;
            return OTI_OK;
        }
    } else {
        St = dnob_shape_of(arr);
        St.layout = target_layout;
        st = dnob_pack(arr, &St, packed_out);
        if (st != OTI_OK){
            return st;
        }
        src_base = oarr_data(packed_out);
        src_bs   = oarr_bstride(packed_out);
        if (k_eff == k_F){
            *p_Cre = src_base;
            *p_Cim = (n_im_eff > 0) ? (src_base + src_bs) : NULL;
            return OTI_OK;
        }
    }

    {
        size_t n_blk = 1u + (size_t)n_im_eff;
        coeff_t* buf;
        uint64_t d;

        if (M > 0 && (n_blk > SIZE_MAX / (size_t)M || (n_blk * (size_t)M) > SIZE_MAX / sizeof(coeff_t))){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        buf = (coeff_t*)malloc((M > 0 ? n_blk * (size_t)M : 1u) * sizeof(coeff_t));
        if (buf == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }

        if (M > 0){
            memcpy(buf, src_base, (size_t)M * sizeof(coeff_t));
            if (n_im_eff > 0){
                im_map = (n_im_eff <= 512) ? map_stk
                       : (uint64_t*)malloc((size_t)n_im_eff * sizeof(uint64_t));
                if (im_map == NULL){
                    free(buf);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                st = oti_rom_build_im_map(pos_eff, k_eff, k_F, top, im_map);
                if (st != OTI_OK){
                    free(buf);
                    goto cleanup;
                }
                for (d = 0; d < (uint64_t)n_im_eff; d++){
                    memcpy(buf + (1u + d) * M,
                           src_base + (1 + (int64_t)im_map[d]) * src_bs,
                           (size_t)M * sizeof(coeff_t));
                }
            }
        }

        *owned_out = buf;
        *p_Cre = buf;
        *p_Cim = (n_im_eff > 0) ? (buf + M) : NULL;
    }

cleanup:
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (st != OTI_OK){
        oarr_free(packed_out);
    }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_rom_eval_real_1pt_to(const oarr_t* arr, const bases_t* bases, bases_t nb,
                              const coeff_t* deltas, ndarr_t* res){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, w_eff = 0, v;
    coeff_t d_stk[64];
    const coeff_t* dp_stk[64];
    uint64_t map_stk[512];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    coeff_t* d_eff = d_stk;
    const coeff_t** D_ptrs = dp_stk;
    uint64_t* im_map = NULL;
    oarr_t packed;
    const coeff_t *C_re = NULL, *C_im = NULL;
    int32_t ndim_F, layout, ax;
    int64_t shape_F[OTI_ND_MAXDIM];
    uint64_t M;
    ord_t top;
    int st = OTI_OK;

    oarr_init_empty(&packed);

    if (arr == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    nd_init_empty(res);

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_eff   = (coeff_t*)malloc((size_t)nb * sizeof(coeff_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        if (pos_eff == NULL || src_idx == NULL || d_eff == NULL || D_ptrs == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = dnsu_rom_prune(oarr_nact(arr), bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    for (v = 0; v < k_eff; v++){
        coeff_t dv = deltas[src_idx[v]];
        if (dv != 0.0){
            pos_eff[w_eff] = pos_eff[v];
            d_eff[w_eff]   = dv;
            D_ptrs[w_eff]  = &d_eff[w_eff];
            w_eff++;
        }
    }
    k_eff = w_eff;

    ndim_F = oarr_ndim(arr);
    for (ax = 0; ax < ndim_F; ax++){
        shape_F[ax] = arr->blocks.shape[ax + 1];
    }
    layout = (dnob_elems_compact(arr, ND_LAYOUT_F) && !dnob_elems_compact(arr, ND_LAYOUT_C))
           ? ND_LAYOUT_F : ND_LAYOUT_C;

    st = nd_empty(NULL, ndim_F, shape_F, layout, res);
    if (st != OTI_OK){
        goto cleanup;
    }

    M = (uint64_t)nd_size(res);
    if (M == 0){
        goto cleanup;
    }

    if (dnob_elems_compact(arr, layout)){
        C_re = oarr_data(arr);
        C_im = C_re + oarr_bstride(arr);
    } else {
        dnob_shape_t St = dnob_shape_of(arr);
        St.layout = layout;
        st = dnob_pack(arr, &St, &packed);
        if (st != OTI_OK){
            goto cleanup;
        }
        C_re = oarr_data(&packed);
        C_im = C_re + oarr_bstride(&packed);
    }

    top = (oarr_nact(arr) == 0) ? 0
        : ((oarr_act_order(arr) < oarr_trc_order(arr)) ? oarr_act_order(arr) : oarr_trc_order(arr));

    if (top > 0 && k_eff > 0 && k_eff < oarr_nact(arr)){
        ndir_t n_im = 0;
        if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        im_map = (n_im <= 512) ? map_stk : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
        if (im_map == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
        st = oti_rom_build_im_map(pos_eff, k_eff, oarr_nact(arr), top, im_map);
        if (st != OTI_OK){
            goto cleanup;
        }
    }

    if (top > 0 && k_eff > 0){
        int64_t bs = (oarr_data(&packed) != NULL) ? oarr_bstride(&packed) : oarr_bstride(arr);
        if ((uint64_t)bs != M){
            coeff_t* owned = NULL;
            oarr_free(&packed);
            st = dnou_rom_pack_F(arr, pos_eff, k_eff, top, layout, &C_re, &C_im, &packed, &owned);
            if (st == OTI_OK){
                st = oti_rom_eval_real_outer_core(C_re, C_im,
                                                  (owned == NULL && k_eff < oarr_nact(arr)) ? im_map : NULL,
                                                  M, k_eff, top, D_ptrs, 1u, nd_f64(res));
            }
            free(owned);
            goto cleanup;
        }
    }

    st = oti_rom_eval_real_outer_core(C_re, C_im, im_map, M, k_eff, top, D_ptrs, 1u, nd_f64(res));

cleanup:
    oarr_free(&packed);
    if (st != OTI_OK){
        nd_release(res);
    }
    if (im_map != NULL && im_map != map_stk){ free(im_map); }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (d_eff != d_stk){ free(d_eff); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_rom_eval_real_to(const oarr_t* arr, const bases_t* bases, bases_t nb,
                          const ndarr_t* const* deltas, int32_t mode, ndarr_t* res){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, v;
    const coeff_t* dp_stk[64];
    ndarr_t own_stk[64];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    const coeff_t** D_ptrs = dp_stk;
    ndarr_t* D_own = own_stk;
    int32_t ndim_pts = 0, ndim_F, ndim_out, ax;
    int64_t shape_pts[OTI_ND_MAXDIM], shape_F[OTI_ND_MAXDIM], shape_out[OTI_ND_MAXDIM];
    ord_t top;
    int st = OTI_OK;

    if (arr == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (mode != OTI_ROM_OUTER && mode != OTI_ROM_ELEMENTWISE){
        return OTI_ERR_ARGUMENT;
    }
    nd_init_empty(res);

    for (v = 0; v < nb; v++){
        if (deltas[v] == NULL){
            return OTI_ERR_ARGUMENT;
        }
        if (deltas[v]->dtype != OTI_F64){
            return OTI_ERR_DTYPE;
        }
    }

    if (nb > 0){
        st = nd_broadcast_shapes((int32_t)nb, deltas, &ndim_pts, shape_pts);
        if (st != OTI_OK){
            return st;
        }
    }

    ndim_F = oarr_ndim(arr);
    for (ax = 0; ax < ndim_F; ax++){
        shape_F[ax] = arr->blocks.shape[ax + 1];
    }

    if (mode == OTI_ROM_OUTER && ndim_pts == 0){
        coeff_t d1_stk[64];
        coeff_t* d1 = (nb <= 64) ? d1_stk : (coeff_t*)malloc((size_t)nb * sizeof(coeff_t));
        if (nb > 0 && d1 == NULL){
            return OTI_ERR_MEMORY;
        }
        for (v = 0; v < nb; v++){
            d1[v] = nd_f64(deltas[v])[0];
        }
        st = oarr_rom_eval_real_1pt_to(arr, bases, nb, d1, res);
        if (d1 != d1_stk){ free(d1); }
        return st;
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        D_own   = (ndarr_t*)malloc((size_t)nb * sizeof(ndarr_t));
        if (pos_eff == NULL || src_idx == NULL || D_ptrs == NULL || D_own == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }
    for (v = 0; v < nb; v++){
        nd_init_empty(&D_own[v]);
    }

    st = dnsu_rom_prune(oarr_nact(arr), bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    top = (oarr_nact(arr) == 0) ? 0
        : ((oarr_act_order(arr) < oarr_trc_order(arr)) ? oarr_act_order(arr) : oarr_trc_order(arr));

    if (mode == OTI_ROM_OUTER){
        oarr_t packed;
        coeff_t* c_owned = NULL;
        const coeff_t *C_re = NULL, *C_im = NULL;
        uint64_t P = 1, M = 1;

        oarr_init_empty(&packed);

        if (ndim_pts + ndim_F > OTI_ND_MAXDIM){
            st = OTI_ERR_SIZE;
            goto cleanup;
        }
        ndim_out = ndim_pts + ndim_F;
        for (ax = 0; ax < ndim_pts; ax++){
            shape_out[ax] = shape_pts[ax];
            P *= (uint64_t)shape_pts[ax];
        }
        for (ax = 0; ax < ndim_F; ax++){
            shape_out[ndim_pts + ax] = shape_F[ax];
            M *= (uint64_t)shape_F[ax];
        }

        st = nd_empty(NULL, ndim_out, shape_out, ND_LAYOUT_C, res);
        if (st != OTI_OK){
            goto cleanup;
        }
        if (P == 0 || M == 0){
            goto cleanup;
        }

        st = dnou_rom_pack_F(arr, pos_eff, k_eff, top, ND_LAYOUT_C, &C_re, &C_im, &packed, &c_owned);
        if (st != OTI_OK){
            oarr_free(&packed);
            free(c_owned);
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            for (v = 0; v < k_eff; v++){
                const ndarr_t* src = deltas[src_idx[v]];
                if ((src->flags & ND_C_CONTIG) && dnsu_nd_same_shape(src, ndim_pts, shape_pts)){
                    D_ptrs[v] = nd_f64(src);
                } else {
                    ndarr_t bview;
                    nd_init_empty(&bview);
                    st = nd_view_broadcast_to(src, ndim_pts, shape_pts, &bview);
                    if (st == OTI_OK){
                        st = nd_copy(NULL, &bview, ND_LAYOUT_C, &D_own[v]);
                    }
                    if (st != OTI_OK){
                        oarr_free(&packed);
                        free(c_owned);
                        goto cleanup;
                    }
                    D_ptrs[v] = nd_f64(&D_own[v]);
                }
            }
        }

        st = oti_rom_eval_real_outer_core(C_re, C_im, NULL, M, k_eff, top, D_ptrs, P, nd_f64(res));
        oarr_free(&packed);
        free(c_owned);
    } else {
        ndarr_t F_elem, F_bcast;
        const ndarr_t* bops[2];
        int64_t* D_strides = NULL;
        uint64_t map_stk[512];
        uint64_t* im_map = NULL;

        nd_init_empty(&F_elem);
        nd_init_empty(&F_bcast);
        F_elem.ndim  = ndim_F;
        F_elem.dtype = OTI_F64;
        F_elem.data  = oarr_data(arr);
        for (ax = 0; ax < ndim_F; ax++){
            F_elem.shape[ax]   = arr->blocks.shape[ax + 1];
            F_elem.strides[ax] = arr->blocks.strides[ax + 1];
        }

        if (nb > 0){
            ndarr_t pts_desc;
            nd_init_empty(&pts_desc);
            pts_desc.ndim  = ndim_pts;
            pts_desc.dtype = OTI_F64;
            for (ax = 0; ax < ndim_pts; ax++){
                pts_desc.shape[ax] = shape_pts[ax];
            }
            bops[0] = &F_elem;
            bops[1] = &pts_desc;
            st = nd_broadcast_shapes(2, bops, &ndim_out, shape_out);
            if (st != OTI_OK){
                goto cleanup;
            }
        } else {
            ndim_out = ndim_F;
            for (ax = 0; ax < ndim_F; ax++){
                shape_out[ax] = shape_F[ax];
            }
        }

        st = nd_empty(NULL, ndim_out, shape_out, ND_LAYOUT_C, res);
        if (st != OTI_OK || nd_size(res) == 0){
            goto cleanup;
        }

        st = nd_view_broadcast_to(&F_elem, ndim_out, shape_out, &F_bcast);
        if (st != OTI_OK){
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            if (ndim_out > 0){
                D_strides = (int64_t*)malloc((size_t)k_eff * (size_t)ndim_out * sizeof(int64_t));
                if (D_strides == NULL){
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
            }
            for (v = 0; v < k_eff; v++){
                ndarr_t dv;
                nd_init_empty(&dv);
                st = nd_view_broadcast_to(deltas[src_idx[v]], ndim_out, shape_out, &dv);
                if (st != OTI_OK){
                    free(D_strides);
                    goto cleanup;
                }
                D_ptrs[v] = nd_f64(&dv);
                for (ax = 0; ax < ndim_out; ax++){
                    D_strides[(size_t)v * (size_t)ndim_out + (size_t)ax] = dv.strides[ax];
                }
            }
            if (k_eff < oarr_nact(arr)){
                ndir_t n_im = 0;
                if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                im_map = (n_im <= 512) ? map_stk
                       : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
                if (im_map == NULL){
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                st = oti_rom_build_im_map(pos_eff, k_eff, oarr_nact(arr), top, im_map);
                if (st != OTI_OK){
                    if (im_map != map_stk){ free(im_map); }
                    free(D_strides);
                    goto cleanup;
                }
            }
        }

        st = oti_rom_eval_real_elem_core(oarr_data(arr), oarr_bstride(arr), F_bcast.strides,
                                         im_map, k_eff, top, D_ptrs, D_strides,
                                         ndim_out, shape_out, nd_f64(res));
        if (im_map != NULL && im_map != map_stk){ free(im_map); }
        free(D_strides);
    }

cleanup:
    for (v = 0; v < nb; v++){
        nd_release(&D_own[v]);
    }
    if (st != OTI_OK){
        nd_release(res);
    }
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    if (D_own != own_stk){ free(D_own); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_rom_eval_oti_to(const oarr_t* arr, const bases_t* bases, bases_t nb,
                         const oarr_t* const* deltas, ord_t trc_out, int32_t mode, oarr_t* res,
                         dhelpl_t dhl){

    bases_t pos_stk[64], src_stk[64], k_eff = 0, ku = 0, v;
    ord_t dact_stk[64];
    const coeff_t* dp_stk[64];
    bases_t *pos_eff = pos_stk, *src_idx = src_stk;
    ord_t* d_act = dact_stk;
    const coeff_t** D_ptrs = dp_stk;
    oarr_t* D_own = NULL;
    oarr_t local;
    int32_t ndim_pts = 0, ndim_F, ndim_out, ax;
    int64_t shape_pts[OTI_ND_MAXDIM], shape_F[OTI_ND_MAXDIM], shape_out[OTI_ND_MAXDIM];
    dnob_shape_t S_out;
    uint64_t nblocks = 0, sz_out = 0;
    size_t need = 0;
    ord_t top, out_act = 0;
    int st = OTI_OK;

    oarr_init_empty(&local);

    if (arr == NULL || res == NULL || (nb > 0 && (bases == NULL || deltas == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (trc_out > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }
    if (mode != OTI_ROM_OUTER && mode != OTI_ROM_ELEMENTWISE){
        return OTI_ERR_ARGUMENT;
    }
    if (!dnou_rom_res_writeable(res)){
        return OTI_ERR_READONLY;
    }

    for (v = 0; v < nb; v++){
        if (deltas[v] == NULL){
            return OTI_ERR_ARGUMENT;
        }
    }

    st = dnou_rom_bcast_deltas(nb, deltas, &ndim_pts, shape_pts);
    if (st != OTI_OK){
        return st;
    }

    ndim_F = oarr_ndim(arr);
    for (ax = 0; ax < ndim_F; ax++){
        shape_F[ax] = arr->blocks.shape[ax + 1];
    }

    if (nb > 64){
        pos_eff = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        src_idx = (bases_t*)malloc((size_t)nb * sizeof(bases_t));
        d_act   = (ord_t*)malloc((size_t)nb * sizeof(ord_t));
        D_ptrs  = (const coeff_t**)malloc((size_t)nb * sizeof(const coeff_t*));
        if (pos_eff == NULL || src_idx == NULL || d_act == NULL || D_ptrs == NULL){
            st = OTI_ERR_MEMORY;
            goto cleanup;
        }
    }

    st = dnsu_rom_prune(oarr_nact(arr), bases, nb, pos_eff, src_idx, &k_eff);
    if (st != OTI_OK){
        goto cleanup;
    }

    top = (oarr_nact(arr) == 0) ? 0
        : ((oarr_act_order(arr) < oarr_trc_order(arr)) ? oarr_act_order(arr) : oarr_trc_order(arr));

    if (top > 0 && k_eff > 0){
        for (v = 0; v < k_eff; v++){
            const oarr_t* dv = deltas[src_idx[v]];
            ord_t dt = (oarr_nact(dv) == 0) ? 0
                     : ((oarr_act_order(dv) < oarr_trc_order(dv)) ? oarr_act_order(dv) : oarr_trc_order(dv));
            if (dt > trc_out){ dt = trc_out; }
            if (dt > 0 && oarr_nact(dv) > ku){
                ku = oarr_nact(dv);
            }
        }
    }

    if (mode == OTI_ROM_OUTER){
        oarr_t packed;
        coeff_t* c_owned = NULL;
        const coeff_t *C_re = NULL, *C_im = NULL;
        uint64_t P = 1, M = 1;
        int32_t out_layout;

        oarr_init_empty(&packed);

        if (ndim_pts + ndim_F > DNOB_MAX_SDIM){
            st = OTI_ERR_SIZE;
            goto cleanup;
        }
        ndim_out = ndim_pts + ndim_F;
        for (ax = 0; ax < ndim_pts; ax++){
            shape_out[ax] = shape_pts[ax];
            P *= (uint64_t)shape_pts[ax];
        }
        for (ax = 0; ax < ndim_F; ax++){
            shape_out[ndim_pts + ax] = shape_F[ax];
            M *= (uint64_t)shape_F[ax];
        }
        out_layout = (ndim_pts > 0) ? ND_LAYOUT_C
                   : ((dnob_elems_compact(arr, ND_LAYOUT_F)
                       && !dnob_elems_compact(arr, ND_LAYOUT_C)) ? ND_LAYOUT_F : ND_LAYOUT_C);

        S_out.sdim = ndim_out;
        S_out.layout = out_layout;
        for (ax = 0; ax < ndim_out; ax++){
            S_out.ext[ax] = (uint64_t)shape_out[ax];
        }

        st = dnob_layout_size(ku, trc_out, &S_out, 1, &nblocks, &sz_out, &need);
        if (st == OTI_OK){
            st = dnob_new_owned(&local, need, ku, trc_out);
        }
        if (st != OTI_OK){
            goto cleanup;
        }
        dnob_set_layout(&local, nblocks, &S_out);

        if (P == 0 || M == 0){
            oarr_set_act_order(&local, 0);
            st = dnob_store(&local, res);
            goto cleanup;
        }

        st = dnou_rom_pack_F(arr, pos_eff, k_eff, top, out_layout, &C_re, &C_im, &packed, &c_owned);
        if (st != OTI_OK){
            oarr_free(&packed);
            free(c_owned);
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            D_own = (oarr_t*)malloc((size_t)k_eff * sizeof(oarr_t));
            if (D_own == NULL){
                oarr_free(&packed);
                free(c_owned);
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }
            for (v = 0; v < k_eff; v++){
                oarr_init_empty(&D_own[v]);
            }
            for (v = 0; v < k_eff; v++){
                const oarr_t* dv = deltas[src_idx[v]];
                ord_t dt = (oarr_nact(dv) == 0) ? 0
                         : ((oarr_act_order(dv) < oarr_trc_order(dv)) ? oarr_act_order(dv) : oarr_trc_order(dv));
                d_act[v] = (dt < trc_out) ? dt : trc_out;
                st = dnou_rom_expand_delta_outer(dv, ku, trc_out, ndim_pts, shape_pts, P,
                                                 &D_ptrs[v], &D_own[v]);
                if (st != OTI_OK){
                    oarr_free(&packed);
                    free(c_owned);
                    goto cleanup;
                }
            }
        }

        st = oti_rom_eval_oti_outer_core(C_re, C_im, NULL, M, k_eff, top, D_ptrs, d_act,
                                         P, ku, trc_out, oarr_data(&local), &out_act, dhl);
        oarr_free(&packed);
        free(c_owned);
    } else {
        ndarr_t F_elem, F_bcast;
        const ndarr_t* bops[2];
        int64_t* D_strides = NULL;
        int64_t* D_bstrides = NULL;
        uint64_t map_stk[512];
        uint64_t* im_map = NULL;

        nd_init_empty(&F_elem);
        nd_init_empty(&F_bcast);
        F_elem.ndim  = ndim_F;
        F_elem.dtype = OTI_F64;
        F_elem.data  = oarr_data(arr);
        for (ax = 0; ax < ndim_F; ax++){
            F_elem.shape[ax]   = arr->blocks.shape[ax + 1];
            F_elem.strides[ax] = arr->blocks.strides[ax + 1];
        }

        if (nb > 0){
            ndarr_t pts_desc;
            nd_init_empty(&pts_desc);
            pts_desc.ndim  = ndim_pts;
            pts_desc.dtype = OTI_F64;
            for (ax = 0; ax < ndim_pts; ax++){
                pts_desc.shape[ax] = shape_pts[ax];
            }
            bops[0] = &F_elem;
            bops[1] = &pts_desc;
            st = nd_broadcast_shapes(2, bops, &ndim_out, shape_out);
            if (st != OTI_OK){
                goto cleanup;
            }
        } else {
            ndim_out = ndim_F;
            for (ax = 0; ax < ndim_F; ax++){
                shape_out[ax] = shape_F[ax];
            }
        }
        if (ndim_out > DNOB_MAX_SDIM){
            st = OTI_ERR_SIZE;
            goto cleanup;
        }

        S_out.sdim = ndim_out;
        S_out.layout = ND_LAYOUT_C;
        for (ax = 0; ax < ndim_out; ax++){
            S_out.ext[ax] = (uint64_t)shape_out[ax];
        }

        st = dnob_layout_size(ku, trc_out, &S_out, 1, &nblocks, &sz_out, &need);
        if (st == OTI_OK){
            st = dnob_new_owned(&local, need, ku, trc_out);
        }
        if (st != OTI_OK){
            goto cleanup;
        }
        dnob_set_layout(&local, nblocks, &S_out);

        if (sz_out == 0){
            oarr_set_act_order(&local, 0);
            st = dnob_store(&local, res);
            goto cleanup;
        }

        st = nd_view_broadcast_to(&F_elem, ndim_out, shape_out, &F_bcast);
        if (st != OTI_OK){
            goto cleanup;
        }

        if (top > 0 && k_eff > 0){
            D_own = (oarr_t*)malloc((size_t)k_eff * sizeof(oarr_t));
            D_bstrides = (int64_t*)malloc((size_t)k_eff * sizeof(int64_t));
            if (ndim_out > 0){
                D_strides = (int64_t*)malloc((size_t)k_eff * (size_t)ndim_out * sizeof(int64_t));
            }
            if (D_own == NULL || D_bstrides == NULL || (ndim_out > 0 && D_strides == NULL)){
                free(D_bstrides);
                free(D_strides);
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }
            for (v = 0; v < k_eff; v++){
                oarr_init_empty(&D_own[v]);
            }

            for (v = 0; v < k_eff; v++){
                const oarr_t* dv = deltas[src_idx[v]];
                bases_t kd = oarr_nact(dv);
                ord_t dt = (kd == 0) ? 0
                         : ((oarr_act_order(dv) < oarr_trc_order(dv)) ? oarr_act_order(dv) : oarr_trc_order(dv));
                ndarr_t d_elem, d_bcast;
                int32_t d_nd = oarr_ndim(dv);
                int64_t d_sh[OTI_ND_MAXDIM];
                const coeff_t* d_ptr = NULL;
                int64_t d_bs = 0;

                if (dt > trc_out){ dt = trc_out; }
                d_act[v] = dt;

                for (ax = 0; ax < d_nd; ax++){
                    d_sh[ax] = dv->blocks.shape[ax + 1];
                }

                if (dt == 0 || (kd == ku && oarr_trc_order(dv) >= trc_out)){
                    d_ptr = oarr_data(dv);
                    d_bs  = oarr_bstride(dv);
                    nd_init_empty(&d_elem);
                    d_elem.ndim  = d_nd;
                    d_elem.dtype = OTI_F64;
                    d_elem.data  = (void*)d_ptr;
                    for (ax = 0; ax < d_nd; ax++){
                        d_elem.shape[ax]   = dv->blocks.shape[ax + 1];
                        d_elem.strides[ax] = dv->blocks.strides[ax + 1];
                    }
                } else {
                    uint64_t d_P = 1;
                    for (ax = 0; ax < d_nd; ax++){
                        d_P *= (uint64_t)d_sh[ax];
                    }
                    st = dnou_rom_expand_delta_outer(dv, ku, trc_out, d_nd, d_sh, d_P,
                                                     &d_ptr, &D_own[v]);
                    if (st != OTI_OK){
                        free(D_bstrides);
                        free(D_strides);
                        goto cleanup;
                    }
                    d_bs = (int64_t)d_P;
                    nd_init_empty(&d_elem);
                    d_elem.ndim  = d_nd;
                    d_elem.dtype = OTI_F64;
                    d_elem.data  = (void*)d_ptr;
                    if (d_nd > 0){
                        int64_t stride = 1;
                        for (ax = d_nd - 1; ax >= 0; ax--){
                            d_elem.shape[ax]   = d_sh[ax];
                            d_elem.strides[ax] = stride;
                            stride *= d_sh[ax];
                        }
                    }
                }

                nd_init_empty(&d_bcast);
                st = nd_view_broadcast_to(&d_elem, ndim_out, shape_out, &d_bcast);
                if (st != OTI_OK){
                    free(D_bstrides);
                    free(D_strides);
                    goto cleanup;
                }
                D_ptrs[v]     = nd_f64(&d_bcast);
                D_bstrides[v] = d_bs;
                for (ax = 0; ax < ndim_out; ax++){
                    D_strides[(size_t)v * (size_t)ndim_out + (size_t)ax] = d_bcast.strides[ax];
                }
            }

            if (k_eff < oarr_nact(arr)){
                ndir_t n_im = 0;
                if (sshelp_ndir_total_checked(k_eff, top, &n_im) != SSHELP_OK){
                    free(D_bstrides);
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                im_map = (n_im <= 512) ? map_stk
                       : (uint64_t*)malloc((size_t)n_im * sizeof(uint64_t));
                if (im_map == NULL){
                    free(D_bstrides);
                    free(D_strides);
                    st = OTI_ERR_MEMORY;
                    goto cleanup;
                }
                st = oti_rom_build_im_map(pos_eff, k_eff, oarr_nact(arr), top, im_map);
                if (st != OTI_OK){
                    if (im_map != map_stk){ free(im_map); }
                    free(D_bstrides);
                    free(D_strides);
                    goto cleanup;
                }
            }
        }

        st = oti_rom_eval_oti_elem_core(oarr_data(arr), oarr_bstride(arr), F_bcast.strides,
                                        im_map, k_eff, top, D_ptrs, D_bstrides, D_strides, d_act,
                                        ndim_out, shape_out, ku, trc_out,
                                        oarr_data(&local), &out_act, dhl);
        if (im_map != NULL && im_map != map_stk){ free(im_map); }
        free(D_bstrides);
        free(D_strides);
    }

    if (st == OTI_OK){
        oarr_set_act_order(&local, out_act);
        st = dnob_store(&local, res);
    }

cleanup:
    if (D_own != NULL){
        for (v = 0; v < k_eff; v++){
            oarr_free(&D_own[v]);
        }
        free(D_own);
    }
    oarr_free(&local);
    if (pos_eff != pos_stk){ free(pos_eff); }
    if (src_idx != src_stk){ free(src_idx); }
    if (d_act != dact_stk){ free(d_act); }
    if (D_ptrs != dp_stk){ free(D_ptrs); }
    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     GLOBAL LAYOUTS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Copies a column-major nrows x ncols block into a row-major one (scaled).
static void dnou_block_to_rowmajor(const coeff_t* blk, uint64_t nrows, uint64_t ncols, coeff_t f,
                                   coeff_t* out, uint64_t ldo){

    uint64_t r, c;

    for (r = 0; r < nrows; r++){

        for (c = 0; c < ncols; c++){
            out[r * ldo + c] = f * blk[r + c * nrows];
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_get_all_ims_to(const oarr_t* arr, bases_t nbasis, ord_t order, int derivs, coeff_t* out){
    DN_ASSERT_NN(arr); DN_ASSERT_NN(out);

    DNOB_IN1(arr, NULL, oarr_get_all_ims_to(c_.in[0], nbasis, order, derivs, out));

    // Ranks above 2: out is C-ordered (ndir, *S). Read through a C-order copy relabelled as a vector
    // (its flat order is out's element order; a canonical array is column-major), as arro_from_oarr().
    if (oarr_ndim(arr) > 2){

        oarr_t t;
        oarr_init_empty(&t);
        dnob_shape_t S = dnob_shape_of(arr), V;
        int st;

        S.layout = ND_LAYOUT_C;
        V.sdim   = 1;
        V.layout = ND_LAYOUT_F;
        V.ext[0] = oarr_size(arr);
        st       = dnob_pack(arr, &S, &t);

        if (st == DN_OK){

            dnob_set_layout(&t, (uint64_t)t.blocks.shape[0], &V);
            st = oarr_get_all_ims_to(&t, nbasis, order, derivs, out);

        }

        oarr_free(&t);

        return st;

    }

    bases_t k = oarr_nact(arr), kk = (oarr_nact(arr) < nbasis) ? oarr_nact(arr) : nbasis, u[256];
    uint64_t m = oarr_size(arr), nr = oarr_nrows(arr), nc = oarr_ncols(arr), bs, d0;
    ord_t top = (k == 0) ? 0 : dnou_top(arr), p;
    ndir_t ntot, Np, j;
    int status = dnsm_nimag(nbasis, order, &ntot);

    if (status != DN_OK){
        return status;
    }

    if (ntot >= UINT64_MAX / (m + 1) - 1 || (1 + (uint64_t)ntot) * m > SIZE_MAX / sizeof(coeff_t)){
        return DN_ERR_MEMORY;
    }

    memset(out, 0, (size_t)((1 + (uint64_t)ntot) * m) * sizeof(coeff_t));
    dnou_block_to_rowmajor(oarr_data(arr), nr, nc, 1.0, out, nc);

    if (order < top){
        top = order;
    }

    // Directions past nbasis are the indices from N_p(nbasis) on: only the first N_p(min) are written.
    for (p = 1; p <= top && kk > 0; p++){

        Np = sshelp_ndir_order(kk, p);
        bs = oarr_block_index(k, p, 0);
        d0 = 1 + (uint64_t)sshelp_order_offset(nbasis, p);

        if (derivs){
            memset(u, 0, (size_t)p * sizeof(bases_t));
        }

        for (j = 0; j < Np; j++){

            coeff_t f = derivs ? dnutil_tuple_factor(u, p) : 1.0;

            dnou_block_to_rowmajor(oarr_data(arr) + (bs + j) * m, nr, nc, f, out + (d0 + j) * m, nc);

            if (derivs){
                sshelp_next_dir(u, p, kk);
            }

        } // end for

    } // end for

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
bases_t oarr_order_max_base(ord_t p, const oarr_t* arr){
    DN_ASSERT_NN(arr);

    bases_t k = oarr_nact(arr);
    uint64_t m = oarr_size(arr), bp;
    ndir_t Np, j;

    if (p == 0 || p > dnou_top(arr) || k == 0){
        return 0;
    }

    // A view is read through a canonical copy.
    if (!dnob_canon(arr)){

        oarr_t t;
        oarr_init_empty(&t);
        dnob_shape_t S = dnob_shape_of(arr);
        bases_t b = 0;

        S.layout = ND_LAYOUT_F;

        if (dnob_pack(arr, &S, &t) == DN_OK){
            b = oarr_order_max_base(p, &t);
        }

        oarr_free(&t);

        return b;

    }

    Np = sshelp_ndir_order(k, p);
    bp = oarr_block_index(k, p, 0);

    // Colex order: the last nonzero direction has the largest last (= largest) base.
    for (j = Np; j > 0; j--){

        if (!dnou_zero(oarr_data(arr) + (bp + j - 1) * m, m)){
            return dnsb_max_base(j - 1, p);
        }

    }

    return 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_get_order_im_array_to(ord_t p, const oarr_t* arr, ndir_t width, coeff_t* out){

    // The side-by-side layout (nrows, ncols * width) is 2-D: rank 0 and 1 are their n x 1 matricization;
    // a rank above 2 has no such layout (refused before anything is written).
    if (arr != NULL && oarr_ndim(arr) > 2){
        return OTI_ERR_SHAPE;
    }

    DNOB_IN1(arr, NULL, oarr_get_order_im_array_to(p, c_.in[0], width, out));

    bases_t k = oarr_nact(arr);
    uint64_t m = oarr_size(arr), nr = oarr_nrows(arr), nc = oarr_ncols(arr), ldo = nc * width, bp;
    ndir_t Np, j;

    if (width != 0 && (ldo / width != nc || m > SIZE_MAX / sizeof(coeff_t) / width)){
        return DN_ERR_MEMORY;
    }

    memset(out, 0, (size_t)(m * width) * sizeof(coeff_t));

    if (width == 0){
        return DN_OK;
    }

    if (p == 0){

        dnou_block_to_rowmajor(oarr_data(arr), nr, nc, 1.0, out, ldo);
        return DN_OK;

    }

    if (p > dnou_top(arr) || k == 0){
        return DN_OK;
    }

    // The global index of a direction is its own index.
    Np = sshelp_ndir_order(k, p);
    bp = oarr_block_index(k, p, 0);

    if (Np > width){
        Np = width;
    }

    for (j = 0; j < Np; j++){
        dnou_block_to_rowmajor(oarr_data(arr) + (bp + j) * m, nr, nc, 1.0, out + nc * (uint64_t)j, ldo);
    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_add_order_im_array(ord_t p, const coeff_t* vals, ndir_t width, oarr_t* arr){

    // The layout of oarr_get_order_im_array_to(): a rank above 2 is refused, the array unchanged.
    if (arr != NULL && oarr_ndim(arr) > 2){
        return OTI_ERR_SHAPE;
    }

    DNOB_INPLACE(arr, oarr_add_order_im_array(p, vals, width, c_.res));

    uint64_t nr = oarr_nrows(arr), nc = oarr_ncols(arr), ldi = nc * width, r, c, bp;
    ndir_t g, gmax = 0;
    bases_t gl[256], k;
    coeff_t* blk;
    int any = 0, status;

    if (width == 0 || oarr_size(arr) == 0){
        return DN_OK;
    }

    if (p == 0){

        for (r = 0; r < nr; r++){

            for (c = 0; c < nc; c++){
                oarr_data(arr)[r + c * nr] += vals[r * ldi + c];
            }

        }

        return DN_OK;

    }

    // Largest global index with a nonzero value in any element (the largest base, in colex order).
    for (g = width; g > 0 && !any; g--){

        for (r = 0; r < nr && !any; r++){

            if (!dnou_zero(vals + r * ldi + nc * (uint64_t)(g - 1), nc)){

                gmax = g - 1;
                any  = 1;

            }

        }

    }

    if (!any){
        return DN_OK;
    }

    if (sshelp_global_unrank((imdir_t)gmax, p, gl) != SSHELP_OK){
        return DN_ERR_INDEX;
    }

    k = (gl[p - 1] > oarr_nact(arr)) ? gl[p - 1] : oarr_nact(arr);

    // The sparse sum takes the larger truncation order. Grown in its own shape (a 1-D or 0-D array is
    // not relabelled n x 1), the values kept and the new slots zero.
    status = oarr_grow_layout(arr, k, p);

    if (status != DN_OK){
        return status;
    }

    bp = oarr_block_index(oarr_nact(arr), p, 0);

    for (g = 0; g <= gmax; g++){

        blk = oarr_data(arr) + (bp + g) * oarr_size(arr);

        for (r = 0; r < nr; r++){

            for (c = 0; c < nc; c++){
                blk[r + c * nr] += vals[r * ldi + c + nc * (uint64_t)g];
            }

        }

    } // end for

    if (oarr_act_order(arr) < p){
        oarr_set_act_order(arr, p);
    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FILTERS AND INTERPOLATION     -----------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarr_moving_average_to(const oarr_t* arr, uint64_t size, oarr_t* res){

    if (res != NULL && !(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    DNOB_IN1(arr, res, oarr_moving_average_to(c_.in[0], size, c_.res));

    uint64_t n = oarr_size(arr), k, j, b, nblocks;
    int64_t left, right;
    ord_t top = dnou_top(arr);
    coeff_t factor;
    oarr_t tmp, *out;
    oarr_init_empty(&tmp);
    int alias = dnou_alias(res, arr), status;

    if (size == 0){
        return DN_ERR_SIZE;
    }

    factor  = 1.0 / (coeff_t)size;
    left    = (int64_t)size - (int64_t)(size / 2) - 1;
    right   = (int64_t)size - left;
    nblocks = 1 + sshelp_ndir_total(oarr_nact(arr), top);

    // res may alias arr: the result is then built in a call-local array.
    status = dnou_target2(res, alias, &tmp, oarr_nact(arr), n, 1, oarr_trc_order(arr), &out);

    if (status != DN_OK){
        return dnou_finish(status, alias, &tmp, res);
    }

    // Same operation order as the sparse filter, so every coefficient matches it exactly.
    for (b = 0; b < nblocks; b++){

        const coeff_t* src = oarr_data(arr) + b * n;
        coeff_t* dst = oarr_data(out) + b * n;

        for (k = 0; k < n; k++){

            int64_t lo = (int64_t)k - left, hi = (int64_t)k + right;
            uint64_t startj = (lo > 0) ? (uint64_t)lo : 0;
            uint64_t endj = (hi < (int64_t)n) ? (uint64_t)hi : n;
            int64_t nmis_s = (lo < 0) ? -lo : 0;
            int64_t nmis_e = (hi > (int64_t)n) ? hi - (int64_t)n : 0;
            coeff_t value = 0.0;

            if (nmis_s > 0){
                value = factor * (src[startj] * (coeff_t)nmis_s);
            }

            if (nmis_e > 0){
                value = value + factor * (src[endj - 1] * (coeff_t)nmis_e);
            }

            for (j = startj; j < endj; j++){
                value += src[j] * factor;
            }

            dst[k] = value;

        } // end for

    } // end for

    dnob_expand_inplace(oarr_data(out), oarr_nact(arr), top, oarr_nact(out), oarr_trc_order(out), n);
    oarr_set_act_order(out, oarr_act_order(arr));

    return dnou_finish(DN_OK, alias, &tmp, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_interp1d_o_to(const oarr_t* xvals, const oarr_t* yvals, const otinum_t* x, otinum_t* res,
                       dhelpl_t dhl){
    DN_ASSERT_NN(xvals); DN_ASSERT_NN(yvals); DN_ASSERT_NN(x); DN_ASSERT_NN(res);

    DNOB_IN2(xvals, yvals, NULL, oarr_interp1d_o_to(c_.in[0], c_.in[1], x, res, dhl));

    uint64_t n = oarr_nrows(xvals), start, finish, mid, rang;
    const coeff_t* xr = oarr_data(xvals);
    coeff_t xv = x->re;
    otinum_t y0 = oti_init(), y1 = oti_init(), x0 = oti_init(), x1 = oti_init(), dy = oti_init();
    otinum_t dx = oti_init(), slope = oti_init(), t = oti_init();
    int status;

    if (n == 0 || oarr_size(xvals) == 0 || oarr_nrows(yvals) < n || oarr_ncols(yvals) == 0){
        return DN_ERR_SIZE;
    }

    if (xv < xr[0] || n == 1){
        return oarr_get_item_to(0, 0, yvals, res);
    }

    if (xv > xr[n - 1]){
        return oarr_get_item_to(n - 1, 0, yvals, res);
    }

    // Bisection of the sparse interp1d(), 1-based: x[mid-1] <= x.re <= x[mid] at the end.
    start  = 1;
    finish = n;
    rang   = finish - start;
    mid    = (finish + start) / 2;

    while (rang > 1){

        if (xv > xr[mid - 1]){
            start = mid;
        } else {
            finish = mid;
        }

        rang = finish - start;
        mid  = (finish + start) / 2;

    }

    status = oarr_get_item_to(mid - 1, 0, yvals, &y0);

    if (status == DN_OK){
        status = oarr_get_item_to(mid, 0, yvals, &y1);
    }

    if (status == DN_OK){
        status = oarr_get_item_to(mid - 1, 0, xvals, &x0);
    }

    if (status == DN_OK){
        status = oarr_get_item_to(mid, 0, xvals, &x1);
    }

    if (status == DN_OK){
        status = oti_sub_oo_to(&y1, &y0, &dy, dhl);
    }

    if (status == DN_OK){
        status = oti_sub_oo_to(&x1, &x0, &dx, dhl);
    }

    if (status == DN_OK){
        status = oti_div_oo_to(&dy, &dx, &slope, dhl);
    }

    if (status == DN_OK){
        status = oti_sub_oo_to(x, &x0, &t, dhl);
    }

    if (status == DN_OK){
        status = oti_mul_oo_to(&slope, &t, &dy, dhl);
    }

    if (status == DN_OK){
        status = oti_sum_oo_to(&dy, &y0, res, dhl);
    }

    oti_free(&y0);
    oti_free(&y1);
    oti_free(&x0);
    oti_free(&x1);
    oti_free(&dy);
    oti_free(&dx);
    oti_free(&slope);
    oti_free(&t);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_interp1d_O_to(const oarr_t* xvals, const oarr_t* yvals, const oarr_t* X, oarr_t* res,
                       dhelpl_t dhl){

    DNOB_IN3(xvals, yvals, X, res, oarr_interp1d_O_to(c_.in[0], c_.in[1], c_.in[2], c_.res, dhl));

    ord_t trc = oarr_trc_order(X);
    otinum_t xe = oti_init(), ye = oti_init();
    uint64_t e, m;
    oarr_t tmp, *out;
    oarr_init_empty(&tmp);
    int alias = dnou_alias(res, X) || dnou_alias(res, xvals) || dnou_alias(res, yvals), status;

    if (oarr_trc_order(xvals) > trc){
        trc = oarr_trc_order(xvals);
    }

    if (oarr_trc_order(yvals) > trc){
        trc = oarr_trc_order(yvals);
    }

    // res may alias X, xvals or yvals: the result is then built in a call-local array. Elements in flat
    // F order (X is canonical, any rank).
    status = dnou_target(res, alias, &tmp, 0, X, trc, &out);
    m      = oarr_size(X);

    for (e = 0; e < m && status == DN_OK; e++){

        nd_index_t key[OTI_ND_MAXDIM];
        int64_t index[OTI_ND_MAXDIM];
        int32_t d;

        dnob_unflat(X, e, index);
        status = oarr_get_elem_to(X, oarr_ndim(X), index, &xe);

        if (status == DN_OK){
            status = oarr_interp1d_o_to(xvals, yvals, &xe, &ye, dhl);
        }

        for (d = 0; d < oarr_ndim(X); d++){

            key[d].kind  = ND_IDX_INT;
            key[d].has   = 0;
            key[d].start = index[d];
            key[d].stop  = 0;
            key[d].step  = 0;
            key[d].arr   = NULL;

        }

        if (status == DN_OK){
            status = oarr_index_set_o(out, oarr_ndim(X), key, &ye);
        }

    } // end for

    oti_free(&xe);
    oti_free(&ye);

    return dnou_finish(status, alias, &tmp, res);

}
// -------------------------------------------------------------------------------------------------------
