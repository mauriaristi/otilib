// Semi-sparse SoA residual-based Tier-2 linear algebra (2025_IJNME.pdf) and OTI tensor
// contractions. Unity-included from src/c/semisparse.c; file-static prefix: sst2_.
// Delegates all math to the shared oti_soa_*_core engines in src/c/dense/soa/linalg_tier2.c.

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// *******************************************************************************************************
// Checked int64 multiplication (returns 1 on overflow).
static inline int sst2_ckd_mul_i64(int64_t a, int64_t b, int64_t* out){

    if (a == 0 || b == 0){
        *out = 0;
        return 0;
    }
    if (a > 0){
        if (b > 0){
            if (a > INT64_MAX / b){ return 1; }
        } else {
            if (b < INT64_MIN / a){ return 1; }
        }
    } else {
        if (b > 0){
            if (a < INT64_MIN / b){ return 1; }
        } else {
            if (a != 0 && b < INT64_MAX / a){ return 1; }
        }
    }
    *out = a * b;
    return 0;

}
// -------------------------------------------------------------------------------------------------------


static inline uint64_t sst2_ord_off(bases_t k, ord_t p){

    return (p == 0) ? 0u : (1u + (uint64_t)sshelp_order_offset(k, p));

}
// -------------------------------------------------------------------------------------------------------


static inline ndir_t sst2_ord_ndir(bases_t k, ord_t p){

    return (p == 0) ? 1 : sshelp_ndir_order(k, p);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Computes union basis set U of A and B (B may be NULL) and maps each operand into canonical F-order
// blocks over (nu, trc).
static int sst2_union_alloc(const oarrss_t* A, const oarrss_t* B, bases_t** pp_u,
                            bases_t** pp_pos_a, bases_t** pp_pos_b, bases_t* p_nu){

    bases_t ka = oarrss_nbases(A);
    bases_t kb = (B != NULL) ? oarrss_nbases(B) : 0;
    size_t nb = (size_t)ka + kb;
    bases_t* buf = NULL;

    if (nb == 0){
        *pp_u = NULL; *pp_pos_a = NULL; *pp_pos_b = NULL; *p_nu = 0;
        return OTI_OK;
    }

    buf = (bases_t*)malloc(2 * nb * sizeof(bases_t));
    if (buf == NULL){
        return OTI_ERR_MEMORY;
    }

    *pp_u     = buf;
    *pp_pos_a = buf + nb;
    *pp_pos_b = (B != NULL) ? (buf + nb + ka) : NULL;

    if (B == NULL){
        bases_t i;
        memcpy(buf, oarrss_bases(A), (size_t)ka * sizeof(bases_t));
        for (i = 0; i < ka; i++){ (*pp_pos_a)[i] = i; }
        *p_nu = ka;
    } else {
        *p_nu = sshelp_union_bases(oarrss_bases(A), ka, oarrss_bases(B), kb,
                                   buf, *pp_pos_a, *pp_pos_b);
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Packs an oarrss_t into a canonical F-order oarrss_t over (u_bases, nu, trc).
static int sst2_pack_expand_f(const oarrss_t* src, const bases_t* u_bases, bases_t nu,
                              const bases_t* pos_src, ord_t trc, oarrss_t* dst){

    oarrss_shape_t Sf = oarrss_shape_f(src);
    oarrss_t tmp;
    uint64_t sz = 0, nblocks;
    size_t need = 0;
    bases_t ks = oarrss_nbases(src);
    ord_t act = oarrss_act_order(src);
    ord_t top = (act < trc) ? act : trc;
    ndir_t nimag = 0;
    int st;

    oarrss_init_empty(&tmp);
    oarrss_init_empty(dst);

    st = oarrss_pack(src, &Sf, &tmp);
    if (st != OTI_OK){ return st; }

    st = oarrss_layout_size(nu, trc, &Sf, 1, &nblocks, &sz, &need);
    if (st == OTI_OK){
        st = oarrss_new_owned(dst, need, nu, u_bases, nu, trc, 0);
    }
    if (st != OTI_OK){
        oarrss_free(&tmp);
        return st;
    }

    (void)nimag;
    oarrss_set_layout_s(dst, nblocks, &Sf);

    if (need > 0){ memset(oarrss_data(dst), 0, need * sizeof(coeff_t)); }

    if (sz > 0){
        if (ks == nu && oarrss_trc_order(&tmp) == trc
            && (ks == 0 || sshelp_is_leading(pos_src, ks))){
            memcpy(oarrss_data(dst), oarrss_data(&tmp), need * sizeof(coeff_t));
        } else {
            ndir_t* map = NULL;
            size_t mlen = 0;
            int identity = (ks == 0 || top == 0 || sshelp_is_leading(pos_src, ks));
            if (!identity){
                st = oti_soa_basis_map_size(ks, top, &mlen);
                if (st == OTI_OK){
                    map = (ndir_t*)malloc(mlen * sizeof(ndir_t));
                    if (map == NULL){ st = OTI_ERR_MEMORY; }
                }
                if (st == OTI_OK){
                    st = oti_soa_fill_basis_map(pos_src, ks, nu, top, map);
                }
            }
            if (st == OTI_OK){
                ord_t p;
                for (p = 0; p <= top; p++){
                    ndir_t np = sst2_ord_ndir(ks, p), d;
                    uint64_t os = sst2_ord_off(ks, p);
                    uint64_t od = sst2_ord_off(nu, p);
                    for (d = 0; d < np; d++){
                        ndir_t dst_idx = (ndir_t)(od + (identity ? d : map[os + d]));
                        memcpy(oarrss_data(dst) + (uint64_t)dst_idx * sz,
                               oarrss_data(&tmp) + (os + (uint64_t)d) * sz,
                               (size_t)sz * sizeof(coeff_t));
                    }
                }
            }
            free(map);
        }
    }

    oarrss_set_act_order(dst, top);
    oarrss_free(&tmp);
    if (st != OTI_OK){ oarrss_free(dst); }

    return st;

}
// -------------------------------------------------------------------------------------------------------


static int sst2_finish_out(oarrss_t* local, oarrss_t* out){

    if (out == NULL){
        oarrss_free(local);
        return OTI_OK;
    }

    return oarrss_store(local, out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_eigh_to(const oarrss_t* A, int32_t lower, int32_t eigvals_only, double tol,
                   oarrss_t* w, oarrss_t* V, dhelpl_t dhl){

    oarrss_t Af, Wf, Vf;
    oarrss_shape_t Sw, Sv;
    bases_t *u = NULL, *pa = NULL, *pb = NULL, nu = 0;
    ord_t trc, act_A, act_out;
    uint64_t n, nblocks;
    ndir_t nimag = 0;
    size_t nw = 0, nv = 0;
    int st;

    if (A == NULL || w == NULL || (!eigvals_only && V == NULL)){
        return OTI_ERR_ARGUMENT;
    }
    if (lower != 0 && lower != 1){ return OTI_ERR_ARGUMENT; }
    if (oarrss_ndim(A) != 2 || oarrss_nrows(A) != oarrss_ncols(A)){
        return OTI_LINALG_ERR_SIZE;
    }

    n = oarrss_nrows(A);
    trc = oarrss_trc_order(A);
    act_A = oarrss_act_order(A);
    act_out = (act_A > 0) ? trc : 0;

    oarrss_init_empty(&Af); oarrss_init_empty(&Wf); oarrss_init_empty(&Vf);
    st = sst2_union_alloc(A, NULL, &u, &pa, &pb, &nu);
    if (st == OTI_OK){ st = sst2_pack_expand_f(A, u, nu, pa, trc, &Af); }
    if (st == OTI_OK && sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        st = OTI_ERR_SIZE;
    }
    nblocks = 1u + (uint64_t)nimag;

    memset(&Sw, 0, sizeof(Sw)); Sw.sdim = 1; Sw.ext[0] = n; Sw.layout = ND_LAYOUT_F;
    Sv = oarrss_shape2(n, n, ND_LAYOUT_F);

    if (st == OTI_OK){
        uint64_t sz_w = 0;
        st = oarrss_layout_size(nu, trc, &Sw, 1, &nblocks, &sz_w, &nw);
        if (st == OTI_OK){ st = oarrss_new_owned(&Wf, nw, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Wf, nblocks, &Sw); }
    }
    if (st == OTI_OK && !eigvals_only){
        uint64_t sz_v = 0;
        st = oarrss_layout_size(nu, trc, &Sv, 1, &nblocks, &sz_v, &nv);
        if (st == OTI_OK){ st = oarrss_new_owned(&Vf, nv, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Vf, nblocks, &Sv); }
    }
    if (st == OTI_OK){
        st = oti_soa_eigh_core(oarrss_data(&Af), n, nu, trc, act_A, lower, eigvals_only, tol,
                               oarrss_data(&Wf), eigvals_only ? NULL : oarrss_data(&Vf), dhl);
    }
    if (st == OTI_OK){
        oarrss_set_act_order(&Wf, act_out);
        st = sst2_finish_out(&Wf, w);
        if (st == OTI_OK && !eigvals_only){
            oarrss_set_act_order(&Vf, act_out);
            st = sst2_finish_out(&Vf, V);
        } else {
            oarrss_free(&Vf);
        }
    } else {
        oarrss_free(&Wf);
        oarrss_free(&Vf);
    }

    oarrss_free(&Af);
    free(u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_geigh_to(const oarrss_t* K, const oarrss_t* M, int32_t lower, const int64_t* subset_idx,
                    int64_t n_subset, int32_t eigvals_only, double tol,
                    oarrss_t* w, oarrss_t* V, dhelpl_t dhl){

    oarrss_t Kf, Mf, Wf, Vf;
    oarrss_shape_t Sw, Sv;
    bases_t *u = NULL, *pa = NULL, *pb = NULL, nu = 0;
    ord_t trc, act_K, act_M, act_out;
    uint64_t n, nq, nblocks;
    ndir_t nimag = 0;
    size_t nw = 0, nv = 0;
    int st;

    if (K == NULL || M == NULL || w == NULL || (!eigvals_only && V == NULL)){
        return OTI_ERR_ARGUMENT;
    }
    if (lower != 0 && lower != 1){ return OTI_ERR_ARGUMENT; }
    if (oarrss_ndim(K) != 2 || oarrss_nrows(K) != oarrss_ncols(K)
        || oarrss_ndim(M) != 2 || oarrss_nrows(M) != oarrss_nrows(K)
        || oarrss_ncols(M) != oarrss_nrows(K)){
        return OTI_LINALG_ERR_SIZE;
    }

    n = oarrss_nrows(K);
    nq = (subset_idx != NULL) ? (uint64_t)n_subset : n;
    if (subset_idx != NULL && (n_subset < 0 || nq > n)){
        return OTI_ERR_INDEX;
    }
    trc = (oarrss_trc_order(K) > oarrss_trc_order(M)) ? oarrss_trc_order(K) : oarrss_trc_order(M);
    act_K = oarrss_act_order(K);
    act_M = oarrss_act_order(M);
    act_out = (act_K > 0 || act_M > 0) ? trc : 0;

    oarrss_init_empty(&Kf); oarrss_init_empty(&Mf); oarrss_init_empty(&Wf); oarrss_init_empty(&Vf);
    st = sst2_union_alloc(K, M, &u, &pa, &pb, &nu);
    if (st == OTI_OK){ st = sst2_pack_expand_f(K, u, nu, pa, trc, &Kf); }
    if (st == OTI_OK){ st = sst2_pack_expand_f(M, u, nu, pb, trc, &Mf); }
    if (st == OTI_OK && sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        st = OTI_ERR_SIZE;
    }
    nblocks = 1u + (uint64_t)nimag;

    memset(&Sw, 0, sizeof(Sw)); Sw.sdim = 1; Sw.ext[0] = nq; Sw.layout = ND_LAYOUT_F;
    Sv = oarrss_shape2(n, nq, ND_LAYOUT_F);

    if (st == OTI_OK){
        uint64_t sz_w = 0;
        st = oarrss_layout_size(nu, trc, &Sw, 1, &nblocks, &sz_w, &nw);
        if (st == OTI_OK){ st = oarrss_new_owned(&Wf, nw, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Wf, nblocks, &Sw); }
    }
    if (st == OTI_OK && !eigvals_only){
        uint64_t sz_v = 0;
        st = oarrss_layout_size(nu, trc, &Sv, 1, &nblocks, &sz_v, &nv);
        if (st == OTI_OK){ st = oarrss_new_owned(&Vf, nv, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Vf, nblocks, &Sv); }
    }
    if (st == OTI_OK){
        st = oti_soa_geigh_core(oarrss_data(&Kf), oarrss_data(&Mf), n, nu, trc, act_K, act_M,
                                lower, subset_idx, n_subset, eigvals_only, tol,
                                oarrss_data(&Wf), eigvals_only ? NULL : oarrss_data(&Vf), dhl);
    }
    if (st == OTI_OK){
        oarrss_set_act_order(&Wf, act_out);
        st = sst2_finish_out(&Wf, w);
        if (st == OTI_OK && !eigvals_only){
            oarrss_set_act_order(&Vf, act_out);
            st = sst2_finish_out(&Vf, V);
        } else {
            oarrss_free(&Vf);
        }
    } else {
        oarrss_free(&Wf);
        oarrss_free(&Vf);
    }

    oarrss_free(&Mf); oarrss_free(&Kf);
    free(u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_qr_to(const oarrss_t* A, double tol, oarrss_t* Q, oarrss_t* R, dhelpl_t dhl){

    oarrss_t Af, Qf, Rf;
    oarrss_shape_t Sq, Sr;
    bases_t *u = NULL, *pa = NULL, *pb = NULL, nu = 0;
    ord_t trc, act_A, act_out;
    uint64_t m, n, r, nblocks;
    ndir_t nimag = 0;
    size_t nq = 0, nr = 0;
    int st;

    if (A == NULL || Q == NULL || R == NULL){ return OTI_ERR_ARGUMENT; }
    if (oarrss_ndim(A) != 2){ return OTI_LINALG_ERR_SIZE; }

    m = oarrss_nrows(A); n = oarrss_ncols(A); r = (m < n) ? m : n;
    trc = oarrss_trc_order(A); act_A = oarrss_act_order(A);
    act_out = (act_A > 0) ? trc : 0;

    oarrss_init_empty(&Af); oarrss_init_empty(&Qf); oarrss_init_empty(&Rf);
    st = sst2_union_alloc(A, NULL, &u, &pa, &pb, &nu);
    if (st == OTI_OK){ st = sst2_pack_expand_f(A, u, nu, pa, trc, &Af); }
    if (st == OTI_OK && sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        st = OTI_ERR_SIZE;
    }
    nblocks = 1u + (uint64_t)nimag;

    Sq = oarrss_shape2(m, r, ND_LAYOUT_F);
    Sr = oarrss_shape2(r, n, ND_LAYOUT_F);

    if (st == OTI_OK){
        uint64_t sz_q = 0;
        st = oarrss_layout_size(nu, trc, &Sq, 1, &nblocks, &sz_q, &nq);
        if (st == OTI_OK){ st = oarrss_new_owned(&Qf, nq, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Qf, nblocks, &Sq); }
    }
    if (st == OTI_OK){
        uint64_t sz_r = 0;
        st = oarrss_layout_size(nu, trc, &Sr, 1, &nblocks, &sz_r, &nr);
        if (st == OTI_OK){ st = oarrss_new_owned(&Rf, nr, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Rf, nblocks, &Sr); }
    }
    if (st == OTI_OK){
        st = oti_soa_qr_core(oarrss_data(&Af), m, n, nu, trc, act_A, tol,
                             oarrss_data(&Qf), oarrss_data(&Rf), dhl);
    }
    if (st == OTI_OK){
        oarrss_set_act_order(&Qf, act_out);
        oarrss_set_act_order(&Rf, act_out);
        st = sst2_finish_out(&Qf, Q);
        if (st == OTI_OK){ st = sst2_finish_out(&Rf, R); }
        else { oarrss_free(&Rf); }
    } else {
        oarrss_free(&Qf); oarrss_free(&Rf);
    }

    oarrss_free(&Af);
    free(u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_lstsq_to(const oarrss_t* A, const oarrss_t* b, double tol, oarrss_t* x, dhelpl_t dhl){

    oarrss_t Af, bf, Xf;
    oarrss_shape_t Sx;
    bases_t *u = NULL, *pa = NULL, *pb = NULL, nu = 0;
    ord_t trc, act_A, act_b, act_out;
    uint64_t m, n, nrhs, nblocks;
    int b_1d;
    ndir_t nimag = 0;
    size_t nx = 0;
    int st;

    if (A == NULL || b == NULL || x == NULL){ return OTI_ERR_ARGUMENT; }
    if (oarrss_ndim(A) != 2 || (oarrss_ndim(b) != 1 && oarrss_ndim(b) != 2)
        || oarrss_nrows(A) != oarrss_nrows(b)){
        return OTI_LINALG_ERR_SIZE;
    }

    m = oarrss_nrows(A); n = oarrss_ncols(A);
    b_1d = (oarrss_ndim(b) == 1);
    nrhs = b_1d ? 1 : oarrss_ncols(b);
    trc = (oarrss_trc_order(A) > oarrss_trc_order(b)) ? oarrss_trc_order(A) : oarrss_trc_order(b);
    act_A = oarrss_act_order(A); act_b = oarrss_act_order(b);
    act_out = (act_A > 0 || act_b > 0) ? trc : 0;

    oarrss_init_empty(&Af); oarrss_init_empty(&bf); oarrss_init_empty(&Xf);
    st = sst2_union_alloc(A, b, &u, &pa, &pb, &nu);
    if (st == OTI_OK){ st = sst2_pack_expand_f(A, u, nu, pa, trc, &Af); }
    if (st == OTI_OK){ st = sst2_pack_expand_f(b, u, nu, pb, trc, &bf); }
    if (st == OTI_OK && sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        st = OTI_ERR_SIZE;
    }
    nblocks = 1u + (uint64_t)nimag;

    memset(&Sx, 0, sizeof(Sx));
    if (b_1d){
        Sx.sdim = 1; Sx.ext[0] = n; Sx.layout = ND_LAYOUT_F;
    } else {
        Sx = oarrss_shape2(n, nrhs, ND_LAYOUT_F);
    }

    if (st == OTI_OK){
        uint64_t sz_x = 0;
        st = oarrss_layout_size(nu, trc, &Sx, 1, &nblocks, &sz_x, &nx);
        if (st == OTI_OK){ st = oarrss_new_owned(&Xf, nx, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Xf, nblocks, &Sx); }
    }
    if (st == OTI_OK){
        st = oti_soa_lstsq_core(oarrss_data(&Af), oarrss_data(&bf), m, n, nrhs, nu, trc,
                                act_A, act_b, tol, oarrss_data(&Xf), dhl);
    }
    if (st == OTI_OK){
        oarrss_set_act_order(&Xf, act_out);
        st = sst2_finish_out(&Xf, x);
    } else {
        oarrss_free(&Xf);
    }

    oarrss_free(&bf); oarrss_free(&Af);
    free(u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_svd_to(const oarrss_t* A, int32_t compute_uv, double tol,
                  oarrss_t* U, oarrss_t* s, oarrss_t* Vt, dhelpl_t dhl){

    oarrss_t Af, Uf, Sf, Vtf;
    oarrss_shape_t Su, Ss, Svt;
    bases_t *u = NULL, *pa = NULL, *pb = NULL, nu = 0;
    ord_t trc, act_A, act_out;
    uint64_t m, n, r, nblocks;
    ndir_t nimag = 0;
    size_t nu_sz = 0, ns_sz = 0, nvt_sz = 0;
    int st;

    if (A == NULL || s == NULL || (compute_uv && (U == NULL || Vt == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    if (oarrss_ndim(A) != 2){ return OTI_LINALG_ERR_SIZE; }

    m = oarrss_nrows(A); n = oarrss_ncols(A); r = (m < n) ? m : n;
    trc = oarrss_trc_order(A); act_A = oarrss_act_order(A);
    act_out = (act_A > 0) ? trc : 0;

    oarrss_init_empty(&Af); oarrss_init_empty(&Uf); oarrss_init_empty(&Sf); oarrss_init_empty(&Vtf);
    st = sst2_union_alloc(A, NULL, &u, &pa, &pb, &nu);
    if (st == OTI_OK){ st = sst2_pack_expand_f(A, u, nu, pa, trc, &Af); }
    if (st == OTI_OK && sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        st = OTI_ERR_SIZE;
    }
    nblocks = 1u + (uint64_t)nimag;

    Su = oarrss_shape2(m, r, ND_LAYOUT_F);
    memset(&Ss, 0, sizeof(Ss)); Ss.sdim = 1; Ss.ext[0] = r; Ss.layout = ND_LAYOUT_F;
    Svt = oarrss_shape2(r, n, ND_LAYOUT_F);

    if (st == OTI_OK){
        uint64_t sz_s = 0;
        st = oarrss_layout_size(nu, trc, &Ss, 1, &nblocks, &sz_s, &ns_sz);
        if (st == OTI_OK){ st = oarrss_new_owned(&Sf, ns_sz, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Sf, nblocks, &Ss); }
    }
    if (st == OTI_OK && compute_uv){
        uint64_t sz_u = 0, sz_vt = 0;
        st = oarrss_layout_size(nu, trc, &Su, 1, &nblocks, &sz_u, &nu_sz);
        if (st == OTI_OK){ st = oarrss_new_owned(&Uf, nu_sz, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Uf, nblocks, &Su); }
        if (st == OTI_OK){
            st = oarrss_layout_size(nu, trc, &Svt, 1, &nblocks, &sz_vt, &nvt_sz);
            if (st == OTI_OK){ st = oarrss_new_owned(&Vtf, nvt_sz, nu, u, nu, trc, 0); }
            if (st == OTI_OK){ oarrss_set_layout_s(&Vtf, nblocks, &Svt); }
        }
    }
    if (st == OTI_OK){
        st = oti_soa_svd_core(oarrss_data(&Af), m, n, nu, trc, act_A, compute_uv, tol,
                              compute_uv ? oarrss_data(&Uf) : NULL,
                              oarrss_data(&Sf),
                              compute_uv ? oarrss_data(&Vtf) : NULL, dhl);
    }
    if (st == OTI_OK){
        oarrss_set_act_order(&Sf, act_out);
        st = sst2_finish_out(&Sf, s);
        if (st == OTI_OK && compute_uv){
            oarrss_set_act_order(&Uf, act_out);
            oarrss_set_act_order(&Vtf, act_out);
            st = sst2_finish_out(&Uf, U);
            if (st == OTI_OK){ st = sst2_finish_out(&Vtf, Vt); }
            else { oarrss_free(&Vtf); }
        } else {
            oarrss_free(&Uf); oarrss_free(&Vtf);
        }
    } else {
        oarrss_free(&Sf); oarrss_free(&Uf); oarrss_free(&Vtf);
    }

    oarrss_free(&Af);
    free(u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_tensordot_to(const oarrss_t* A, const oarrss_t* B, int32_t naxes, const int32_t* axes_a,
                        const int32_t* axes_b, oarrss_t* res, dhelpl_t dhl){

    int32_t nda, ndb, fa = 0, fb = 0, i, out_nd;
    int32_t ca[OTI_ND_MAXDIM], cb[OTI_ND_MAXDIM], pa_ax[OTI_ND_MAXDIM], pb_ax[OTI_ND_MAXDIM];
    int8_t used_a[OTI_ND_MAXDIM], used_b[OTI_ND_MAXDIM];
    int64_t m = 1, kk = 1, n = 1, out_sh[OTI_ND_MAXDIM];
    bases_t *u = NULL, *pos_a = NULL, *pos_b = NULL, nu = 0;
    oarrss_t Ae, Be, Rf;
    oarrss_shape_t Sr;
    ord_t trc, act_a, act_b, act_out;
    ndir_t nimag = 0;
    uint64_t nblocks;
    size_t nr = 0;
    int st;

    if (A == NULL || B == NULL || res == NULL || naxes < 0 || naxes > OTI_ND_MAXDIM
        || ((axes_a == NULL) != (axes_b == NULL))){
        return OTI_ERR_ARGUMENT;
    }
    nda = oarrss_ndim(A); ndb = oarrss_ndim(B);
    memset(used_a, 0, sizeof(used_a)); memset(used_b, 0, sizeof(used_b));

    if (axes_a == NULL){
        if (naxes > nda || naxes > ndb){ return OTI_ERR_SHAPE; }
        for (i = 0; i < naxes; i++){ ca[i] = nda - naxes + i; cb[i] = i; }
    } else {
        for (i = 0; i < naxes; i++){
            int32_t ax = axes_a[i] < 0 ? axes_a[i] + nda : axes_a[i];
            int32_t bx = axes_b[i] < 0 ? axes_b[i] + ndb : axes_b[i];
            if (ax < 0 || ax >= nda || bx < 0 || bx >= ndb){ return OTI_ERR_INDEX; }
            if (used_a[ax] || used_b[bx]){ return OTI_ERR_ARGUMENT; }
            used_a[ax] = 1; used_b[bx] = 1; ca[i] = ax; cb[i] = bx;
        }
    }
    memset(used_a, 0, sizeof(used_a)); memset(used_b, 0, sizeof(used_b));
    for (i = 0; i < naxes; i++){
        if (oarrss_shape(A, ca[i]) != oarrss_shape(B, cb[i])){ return OTI_ERR_SHAPE; }
        used_a[ca[i]] = 1; used_b[cb[i]] = 1;
        if (sst2_ckd_mul_i64(kk, oarrss_shape(A, ca[i]), &kk)){ return OTI_ERR_SIZE; }
    }
    for (i = 0; i < nda; i++){
        if (!used_a[i]){ pa_ax[fa++] = i; if (sst2_ckd_mul_i64(m, oarrss_shape(A, i), &m)){ return OTI_ERR_SIZE; } }
    }
    for (i = 0; i < naxes; i++){ pa_ax[fa + i] = ca[i]; }
    for (i = 0; i < naxes; i++){ pb_ax[i] = cb[i]; }
    for (i = 0; i < ndb; i++){
        if (!used_b[i]){ pb_ax[naxes + fb++] = i; if (sst2_ckd_mul_i64(n, oarrss_shape(B, i), &n)){ return OTI_ERR_SIZE; } }
    }
    out_nd = fa + fb;
    if (out_nd > OTI_ND_MAXDIM){ return OTI_ERR_SHAPE; }
    for (i = 0; i < fa; i++){ out_sh[i] = oarrss_shape(A, pa_ax[i]); }
    for (i = 0; i < fb; i++){ out_sh[fa + i] = oarrss_shape(B, pb_ax[naxes + i]); }

    trc = (oarrss_trc_order(A) > oarrss_trc_order(B)) ? oarrss_trc_order(A) : oarrss_trc_order(B);
    act_a = oarrss_act_order(A); act_b = oarrss_act_order(B);
    act_out = ((ord_t)(act_a + act_b) < trc) ? (ord_t)(act_a + act_b) : trc;

    oarrss_init_empty(&Ae); oarrss_init_empty(&Be); oarrss_init_empty(&Rf);
    st = sst2_union_alloc(A, B, &u, &pos_a, &pos_b, &nu);
    if (st == OTI_OK && sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        st = OTI_ERR_SIZE;
    }
    nblocks = 1u + (uint64_t)nimag;

    memset(&Sr, 0, sizeof(Sr)); Sr.sdim = out_nd; Sr.layout = ND_LAYOUT_F;
    for (i = 0; i < out_nd; i++){ Sr.ext[i] = (uint64_t)out_sh[i]; }

    if (st == OTI_OK){
        uint64_t sz_r = 0;
        st = oarrss_layout_size(nu, trc, &Sr, 1, &nblocks, &sz_r, &nr);
        if (st == OTI_OK){ st = oarrss_new_owned(&Rf, nr, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Rf, nblocks, &Sr); }
    }
    if (st == OTI_OK && nr > 0){ memset(oarrss_data(&Rf), 0, nr * sizeof(coeff_t)); }

    if (st == OTI_OK && m > 0 && n > 0 && kk > 0){
        oarrss_t A2, B2;
        int64_t st_a[OTI_ND_MAXDIM], st_b[OTI_ND_MAXDIM], idx[OTI_ND_MAXDIM], li;
        uint64_t b, sz_a2 = 0, sz_b2 = 0;
        coeff_t* work = NULL;
        size_t na2 = 0, nb2 = 0;
        oarrss_shape_t S2a = oarrss_shape2((uint64_t)m, (uint64_t)kk, ND_LAYOUT_F);
        oarrss_shape_t S2b = oarrss_shape2((uint64_t)kk, (uint64_t)n, ND_LAYOUT_F);

        oarrss_init_empty(&A2); oarrss_init_empty(&B2);
        st = sst2_pack_expand_f(A, u, nu, pos_a, trc, &Ae);
        if (st == OTI_OK){ st = sst2_pack_expand_f(B, u, nu, pos_b, trc, &Be); }
        if (st == OTI_OK){ st = oarrss_layout_size(nu, trc, &S2a, 1, &nblocks, &sz_a2, &na2); }
        if (st == OTI_OK){ st = oarrss_new_owned(&A2, na2, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&A2, nblocks, &S2a); }
        if (st == OTI_OK){ st = oarrss_layout_size(nu, trc, &S2b, 1, &nblocks, &sz_b2, &nb2); }
        if (st == OTI_OK){ st = oarrss_new_owned(&B2, nb2, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&B2, nblocks, &S2b); }
        if (st != OTI_OK){ oarrss_free(&A2); oarrss_free(&B2); goto cleanup; }

        for (i = 0; i < nda; i++){ st_a[i] = Ae.blocks.strides[1 + i]; }
        for (i = 0; i < ndb; i++){ st_b[i] = Be.blocks.strides[1 + i]; }

        for (b = 0; b < nblocks; b++){
            const coeff_t* sa_p = oarrss_data(&Ae) + b * (uint64_t)(m * kk);
            coeff_t* da_p = oarrss_data(&A2) + b * (uint64_t)(m * kk);
            memset(idx, 0, sizeof(idx));
            for (li = 0; li < m * kk; li++){
                int64_t off = 0, r0 = 0, c0 = 0, mult = 1;
                for (i = fa - 1; i >= 0; i--){ r0 += idx[i] * mult; mult *= oarrss_shape(A, pa_ax[i]); }
                mult = 1;
                for (i = naxes - 1; i >= 0; i--){ c0 += idx[fa + i] * mult; mult *= oarrss_shape(A, pa_ax[fa + i]); }
                for (i = 0; i < nda; i++){ off += idx[i] * st_a[pa_ax[i]]; }
                da_p[c0 * m + r0] = sa_p[off];
                for (i = nda - 1; i >= 0; i--){
                    idx[i]++;
                    if (idx[i] < oarrss_shape(A, pa_ax[i])){ break; }
                    idx[i] = 0;
                }
            }
        }
        for (b = 0; b < nblocks; b++){
            const coeff_t* sb_p = oarrss_data(&Be) + b * (uint64_t)(kk * n);
            coeff_t* db_p = oarrss_data(&B2) + b * (uint64_t)(kk * n);
            memset(idx, 0, sizeof(idx));
            for (li = 0; li < kk * n; li++){
                int64_t off = 0, r0 = 0, c0 = 0, mult = 1;
                for (i = naxes - 1; i >= 0; i--){ r0 += idx[i] * mult; mult *= oarrss_shape(B, pb_ax[i]); }
                mult = 1;
                for (i = fb - 1; i >= 0; i--){ c0 += idx[naxes + i] * mult; mult *= oarrss_shape(B, pb_ax[naxes + i]); }
                for (i = 0; i < ndb; i++){ off += idx[i] * st_b[pb_ax[i]]; }
                db_p[c0 * kk + r0] = sb_p[off];
                for (i = ndb - 1; i >= 0; i--){
                    idx[i]++;
                    if (idx[i] < oarrss_shape(B, pb_ax[i])){ break; }
                    idx[i] = 0;
                }
            }
        }

        {
            oti_basis_map_t ma = { OTI_META_BASES, nu, act_a < trc ? act_a : trc, NULL };
            oti_basis_map_t mb = { OTI_META_BASES, nu, act_b < trc ? act_b : trc, NULL };
            ndir_t max_nb = 1;
            coeff_t* C2 = NULL;
            for (ord_t q = 0; q <= mb.top; q++){
                ndir_t nq = sst2_ord_ndir(nu, q);
                if (nq > max_nb){ max_nb = nq; }
            }
            C2 = (coeff_t*)calloc((size_t)(nblocks * (uint64_t)(m * n)), sizeof(coeff_t));
            work = (coeff_t*)calloc((size_t)((uint64_t)(m * n) * (uint64_t)max_nb), sizeof(coeff_t));
            if (C2 == NULL || work == NULL){
                st = OTI_ERR_MEMORY;
            } else {
                st = oti_soa_matmul_acc(oarrss_data(&A2), m * kk, &ma, 0, ma.top,
                                        oarrss_data(&B2), kk * n, &mb, 0, mb.top,
                                        nu, trc, (uint64_t)m, (uint64_t)kk, (uint64_t)n,
                                        1.0, C2, m * n, work, dhl);
            }
            if (st == OTI_OK){
                if (out_nd == 0){
                    memcpy(oarrss_data(&Rf), C2, (size_t)nblocks * sizeof(coeff_t));
                } else {
                    int64_t srf[OTI_ND_MAXDIM];
                    srf[0] = 1;
                    for (i = 1; i < out_nd; i++){ srf[i] = srf[i - 1] * out_sh[i - 1]; }
                    for (b = 0; b < nblocks; b++){
                        const coeff_t* src_b = C2 + b * (uint64_t)(m * n);
                        coeff_t* dst_b = oarrss_data(&Rf) + b * (uint64_t)(m * n);
                        memset(idx, 0, sizeof(idx));
                        for (li = 0; li < m * n; li++){
                            int64_t r0 = 0, c0 = 0, dst_o = 0, mult = 1;
                            for (i = fa - 1; i >= 0; i--){ r0 += idx[i] * mult; mult *= out_sh[i]; }
                            mult = 1;
                            for (i = fb - 1; i >= 0; i--){ c0 += idx[fa + i] * mult; mult *= out_sh[fa + i]; }
                            for (i = 0; i < out_nd; i++){ dst_o += idx[i] * srf[i]; }
                            dst_b[dst_o] = src_b[c0 * m + r0];
                            for (i = out_nd - 1; i >= 0; i--){
                                idx[i]++;
                                if (idx[i] < out_sh[i]){ break; }
                                idx[i] = 0;
                            }
                        }
                    }
                }
            }
            free(work);
            free(C2);
        }

        oarrss_free(&B2);
        oarrss_free(&A2);
    }

cleanup:
    if (st == OTI_OK){
        oarrss_set_act_order(&Rf, act_out);
        st = sst2_finish_out(&Rf, res);
    } else {
        oarrss_free(&Rf);
    }
    oarrss_free(&Be);
    oarrss_free(&Ae);
    free(u);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_kron_to(const oarrss_t* A, const oarrss_t* B, oarrss_t* res, dhelpl_t dhl){

    int32_t nda, ndb, r, i;
    int64_t sh_a[OTI_ND_MAXDIM], st_a[OTI_ND_MAXDIM];
    int64_t sh_b[OTI_ND_MAXDIM], st_b[OTI_ND_MAXDIM];
    oarrss_shape_t Sr;
    bases_t *u = NULL, *pos_a = NULL, *pos_b = NULL, nu = 0;
    oarrss_t Ae, Be, Rf;
    ord_t trc, act_a, act_b, act_out;
    ndir_t nimag = 0;
    uint64_t blk_r = 1, nblocks;
    size_t nr = 0;
    int st;

    if (A == NULL || B == NULL || res == NULL){ return OTI_ERR_ARGUMENT; }
    nda = oarrss_ndim(A); ndb = oarrss_ndim(B);
    r = (nda > ndb) ? nda : ndb;
    if (r > OTI_ND_MAXDIM){ return OTI_ERR_SHAPE; }

    memset(&Sr, 0, sizeof(Sr)); Sr.sdim = r; Sr.layout = ND_LAYOUT_F;
    for (i = 0; i < r; i++){
        int64_t da = (i < r - nda) ? 1 : oarrss_shape(A, i - (r - nda));
        int64_t db = (i < r - ndb) ? 1 : oarrss_shape(B, i - (r - ndb));
        int64_t ext_i = 0, blk_next = 0;
        if (sst2_ckd_mul_i64(da, db, &ext_i)){ return OTI_ERR_SIZE; }
        if (sst2_ckd_mul_i64((int64_t)blk_r, ext_i, &blk_next)){ return OTI_ERR_SIZE; }
        Sr.ext[i] = (uint64_t)ext_i;
        blk_r = (uint64_t)blk_next;
    }

    trc = (oarrss_trc_order(A) > oarrss_trc_order(B)) ? oarrss_trc_order(A) : oarrss_trc_order(B);
    act_a = oarrss_act_order(A); act_b = oarrss_act_order(B);
    act_out = ((ord_t)(act_a + act_b) < trc) ? (ord_t)(act_a + act_b) : trc;

    oarrss_init_empty(&Ae); oarrss_init_empty(&Be); oarrss_init_empty(&Rf);
    st = sst2_union_alloc(A, B, &u, &pos_a, &pos_b, &nu);
    if (st == OTI_OK){ st = sst2_pack_expand_f(A, u, nu, pos_a, trc, &Ae); }
    if (st == OTI_OK){ st = sst2_pack_expand_f(B, u, nu, pos_b, trc, &Be); }
    if (st == OTI_OK && sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        st = OTI_ERR_SIZE;
    }
    nblocks = 1u + (uint64_t)nimag;

    if (st == OTI_OK){
        uint64_t sz_r = 0;
        st = oarrss_layout_size(nu, trc, &Sr, 1, &nblocks, &sz_r, &nr);
        if (st == OTI_OK){ st = oarrss_new_owned(&Rf, nr, nu, u, nu, trc, 0); }
        if (st == OTI_OK){ oarrss_set_layout_s(&Rf, nblocks, &Sr); }
    }
    if (st == OTI_OK){
        oti_basis_map_t ma = { OTI_META_BASES, nu, act_a < trc ? act_a : trc, NULL };
        oti_basis_map_t mb = { OTI_META_BASES, nu, act_b < trc ? act_b : trc, NULL };
        for (i = 0; i < nda; i++){ sh_a[i] = oarrss_shape(&Ae, i); st_a[i] = Ae.blocks.strides[1 + i]; }
        for (i = 0; i < ndb; i++){ sh_b[i] = oarrss_shape(&Be, i); st_b[i] = Be.blocks.strides[1 + i]; }
        st = oti_soa_kron_core(oarrss_data(&Ae), nda, sh_a, st_a, Ae.blocks.strides[0], &ma, act_a,
                               oarrss_data(&Be), ndb, sh_b, st_b, Be.blocks.strides[0], &mb, act_b,
                               oarrss_data(&Rf), (int64_t)blk_r, nu, trc, dhl);
    }
    if (st == OTI_OK){
        oarrss_set_act_order(&Rf, act_out);
        st = sst2_finish_out(&Rf, res);
    } else {
        oarrss_free(&Rf);
    }

    oarrss_free(&Be); oarrss_free(&Ae);
    free(u);

    return st;

}
// -------------------------------------------------------------------------------------------------------
