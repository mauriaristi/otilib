/* Phase 8 independent C oracle tests for semi-sparse AoS (arrss_t on ndarr_t), unified Gauss
 * (feoarrss_t on (nblocks, nip, nrows, ncols)), and CSR (csrss_solve_rhs) (PLAN-ndarray.md "Phase 8",
 * "Gauss types"; PLAN-ndarray-contracts.md sections 3, 7, 9.3, 11.8).
 *
 * Written from the specification and the dense mirror headers (include/oti/dense/aos/aos.h,
 * include/oti/dense/gauss/gauss.h, include/oti/dense/csr/csr.h), independently of the implementation.
 * No fork().
 *
 * Covered:
 *   1. arrss_t on ndarr_t:
 *      - offsetof(ssotinum_t, re) == 0 and sizeof(ssotinum_t) % sizeof(coeff_t) == 0.
 *      - n-D arrss_zeros_nd_to (0-D, 1-D, 3-D), .elems real view strides in units of ARRSS_W.
 *      - arrss_reshape -> OTI_ERR_BUSY while nd_export of .elems is live.
 *      - arrss_set_item -> OTI_ERR_READONLY when .elems lacks ND_WRITEABLE.
 *      - arrss_from_oarrss / arrss_to_oarrss round-trip on 3-D arrays.
 *   2. feoarrss_t unified (nblocks, nip, nrows, ncols) layout:
 *      - feoarrss_nrows / _ncols / _nip and F-order block strides (points fastest).
 *      - feoarrss_det_ex_to (OARR_DET_ERROR / OARR_DET_EXACT, late singular point leaves res untouched).
 *      - feoarrss_solve_to vs per-point oarrss_solve_to.
 *      - Read-only (OTI_ERR_READONLY) and live export / shape change (OTI_ERR_BUSY) rules.
 *   3. csrss_solve_rhs:
 *      - OTI_ERR_READONLY on read-only u (u unchanged).
 *      - OTI_ERR_LAYOUT on C-compact and strided u (u unchanged).
 *      - Valid block solve matches oarrss_solve_to on the dense conversion of K. */
#if !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <oti/oti.h>
#include <oti/dense.h>
#include <oti/semisparse.h>
#include <oti/core/lapack.h>
#include <oti/real/ndarray/buffer.h>
#include <oti/real/ndarray/views.h>

OTI_ND_STATIC_ASSERT(offsetof(ssotinum_t, re) == 0,
                     "ssotinum_t.re must be the first field (arrss_t)");
OTI_ND_STATIC_ASSERT(sizeof(ssotinum_t) % sizeof(coeff_t) == 0,
                     "sizeof(ssotinum_t) must be a multiple of 8 (arrss_t element stride)");

#define MAXD 6

static int n_failed = 0;
static dhelpl_t g_dhl;


// *******************************************************************************************************
static void check(int cond, const char* name){

    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int bits_eq(double a, double b){

    uint64_t ua, ub;

    memcpy(&ua, &a, sizeof(ua));
    memcpy(&ub, &b, sizeof(ub));
    return ua == ub;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int approx_eq(double a, double b, double tol){

    return fabs(a - b) <= tol * fmax(1.0, fmax(fabs(a), fabs(b)));

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static coeff_t* ss_at(const oarrss_t* a, const int64_t* m, uint64_t blk){

    int64_t off = (int64_t)blk * a->blocks.strides[0];
    int32_t d;

    for (d = 0; d < oarrss_ndim(a); d++){
        off += m[d] * a->blocks.strides[1 + d];
    }
    return oarrss_data(a) + off;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void multi_from_c(int32_t ndim, const int64_t* shape, int64_t lin, int64_t* m){

    int32_t d;

    for (d = ndim - 1; d >= 0; d--){
        m[d] = (shape[d] > 0) ? lin % shape[d] : 0;
        lin = (shape[d] > 0) ? lin / shape[d] : 0;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ss_eq_ss_bits(const oarrss_t* a, const oarrss_t* b){

    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a);
    int32_t nd = oarrss_ndim(a), d;
    int64_t sh[MAXD], m[MAXD], sz, e;
    uint64_t nblk, blk;

    if (oarrss_ndim(b) != nd || oarrss_nbases(b) != k || oarrss_trc_order(b) != trc){
        return 0;
    }
    for (d = 0; d < (int32_t)k; d++){
        if (oarrss_bases(a)[d] != oarrss_bases(b)[d]){
            return 0;
        }
    }
    for (d = 0; d < nd; d++){
        if (oarrss_shape(a, d) != oarrss_shape(b, d)){
            return 0;
        }
        sh[d] = oarrss_shape(a, d);
    }
    sz = (int64_t)oarrss_size(a);
    nblk = 1 + sshelp_ndir_total(k, trc);
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (blk = 0; blk < nblk; blk++){
            if (!bits_eq(*ss_at(a, m, blk), *ss_at(b, m, blk))){
                return 0;
            }
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int fe_eq_fe_bits(const feoarrss_t* a, const feoarrss_t* b){

    return feoarrss_nrows(a) == feoarrss_nrows(b) && feoarrss_ncols(a) == feoarrss_ncols(b)
           && feoarrss_nip(a) == feoarrss_nip(b) && ss_eq_ss_bits(&a->arr, &b->arr);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int ss_eq_ss_approx(const oarrss_t* a, const oarrss_t* b, double tol){

    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a);
    uint64_t nblk, blk, sz, e;

    if (oarrss_nrows(a) != oarrss_nrows(b) || oarrss_ncols(a) != oarrss_ncols(b)
        || oarrss_nbases(b) != k || oarrss_trc_order(b) != trc){
        return 0;
    }
    for (e = 0; e < (uint64_t)k; e++){
        if (oarrss_bases(a)[e] != oarrss_bases(b)[e]){
            return 0;
        }
    }
    sz = oarrss_size(a);
    nblk = 1 + sshelp_ndir_total(k, trc);
    for (blk = 0; blk < nblk; blk++){
        for (e = 0; e < sz; e++){
            if (!approx_eq(oarrss_data(a)[blk * sz + e], oarrss_data(b)[blk * sz + e], tol)){
                return 0;
            }
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// --------------------------------------     1. ARRSS_T N-D     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_arrss_nd(void){

    static const bases_t bases[2] = {2, 5};
    static const int64_t sh1[1] = {5};
    static const int64_t sh3[3] = {2, 3, 4};
    static const int64_t sh_re[2] = {6, 4};
    arrss_t a0, a1, a3, a_rt;
    oarrss_t soa, soa_rt;
    ndarr_t exp;
    ssotinum_t s;
    int st, ok;
    int64_t e, m[3];
    uint64_t blk, nblk;

    // Layout invariants.
    check(offsetof(ssotinum_t, re) == 0, "arrss: offsetof(ssotinum_t, re) == 0");
    check(sizeof(ssotinum_t) % sizeof(coeff_t) == 0,
          "arrss: sizeof(ssotinum_t) % sizeof(coeff_t) == 0");
    check(ARRSS_W == (int64_t)(sizeof(ssotinum_t) / sizeof(coeff_t)),
          "arrss: ARRSS_W matches struct size in doubles");

    a0 = arrss_init();
    a1 = arrss_init();
    a3 = arrss_init();
    a_rt = arrss_init();
    oarrss_init_empty(&soa);
    oarrss_init_empty(&soa_rt);
    nd_init_empty(&exp);

    // 0-D.
    st = arrss_zeros_nd_to(0, NULL, 2, &a0);
    check(st == OTI_OK && arrss_ndim(&a0) == 0 && arrss_nrows(&a0) == 1
          && arrss_ncols(&a0) == 1 && arrss_size(&a0) == 1,
          "arrss_zeros_nd_to: 0-D");

    // 1-D.
    st = arrss_zeros_nd_to(1, sh1, 2, &a1);
    check(st == OTI_OK && arrss_ndim(&a1) == 1 && arrss_shape(&a1, 0) == 5
          && arrss_nrows(&a1) == 5 && arrss_ncols(&a1) == 1 && arrss_size(&a1) == 5
          && arrss_elems(&a1)->strides[0] == ARRSS_W,
          "arrss_zeros_nd_to: 1-D with .elems stride == ARRSS_W");

    // 3-D.
    st = arrss_zeros_nd_to(3, sh3, 2, &a3);
    ok = (st == OTI_OK && arrss_ndim(&a3) == 3 && arrss_shape(&a3, 0) == 2
          && arrss_shape(&a3, 1) == 3 && arrss_shape(&a3, 2) == 4
          && arrss_nrows(&a3) == 2 && arrss_ncols(&a3) == 12 && arrss_size(&a3) == 24
          && arrss_elems(&a3)->strides[2] == ARRSS_W
          && arrss_elems(&a3)->strides[1] == 4 * ARRSS_W
          && arrss_elems(&a3)->strides[0] == 12 * ARRSS_W);
    check(ok, "arrss_zeros_nd_to: 3-D with row-major .elems strides in ARRSS_W");

    // arrss_reshape -> OTI_ERR_BUSY while export is live, succeeds after release.
    st = nd_export(arrss_elems(&a3), 0, &exp);
    check(st == OTI_OK && arrss_reshape(2, sh_re, &a3) == OTI_ERR_BUSY,
          "arrss_reshape: live export -> OTI_ERR_BUSY");
    nd_release(&exp);
    check(arrss_reshape(2, sh_re, &a3) == OTI_OK && arrss_ndim(&a3) == 2
          && arrss_shape(&a3, 0) == 6 && arrss_shape(&a3, 1) == 4,
          "arrss_reshape: succeeds after export released");

    // arrss_set_item -> OTI_ERR_READONLY on read-only target.
    s = ssoti_create_r(3.5, 2);
    arrss_elems(&a3)->flags &= ~ND_WRITEABLE;
    check(arrss_set_item(&s, 0, 0, &a3) == OTI_ERR_READONLY,
          "arrss_set_item: read-only -> OTI_ERR_READONLY");
    ssoti_free(&s);

    // 3-D round-trip: oarrss -> arrss -> oarrss preserves shape, bases, orders, values.
    oarrss_zeros_nd_to(bases, 2, 3, sh3, ND_LAYOUT_F, 2, &soa);
    nblk = 1 + sshelp_ndir_total(2, 2);
    for (e = 0; e < 24; e++){
        multi_from_c(3, sh3, e, m);
        for (blk = 0; blk < nblk; blk++){
            *ss_at(&soa, m, blk) = (double)(((e * 11 + (int64_t)blk * 3) % 17) - 8) * 0.25;
        }
    }
    oarrss_set_act_order(&soa, 2);

    st = arrss_from_oarrss(&soa, &a_rt);
    ok = (st == OTI_OK && arrss_ndim(&a_rt) == 3 && arrss_shape(&a_rt, 0) == 2
          && arrss_shape(&a_rt, 1) == 3 && arrss_shape(&a_rt, 2) == 4);
    check(ok, "arrss_from_oarrss: 3-D preserves shape");

    st = arrss_to_oarrss(&a_rt, &soa_rt);
    check(st == OTI_OK && ss_eq_ss_bits(&soa, &soa_rt),
          "arrss_to_oarrss: 3-D round-trip bit-identical");

    oarrss_free(&soa_rt);
    oarrss_free(&soa);
    arrss_free(&a_rt);
    arrss_free(&a3);
    arrss_free(&a1);
    arrss_free(&a0);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     2. FEOARRSS_T     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_feoarrss_unified(void){

    static const bases_t bases[2] = {1, 3};
    static const bases_t b_extra[1] = {5};
    const uint64_t nr = 3, nc = 3, nip = 4;
    feoarrss_t K, B, X, D, sent, bad;
    oarrss_t ptK, ptB, ptX, ptD;
    ndarr_t exp;
    uint64_t ip, i, j;
    int st, ok;

    feoarrss_init_empty(&K);
    feoarrss_init_empty(&B);
    feoarrss_init_empty(&X);
    feoarrss_init_empty(&D);
    feoarrss_init_empty(&sent);
    feoarrss_init_empty(&bad);
    oarrss_init_empty(&ptK);
    oarrss_init_empty(&ptB);
    oarrss_init_empty(&ptX);
    oarrss_init_empty(&ptD);
    nd_init_empty(&exp);

    // Unified (nblocks, nip, nrows, ncols) layout, F order inside a block (points fastest).
    st = feoarrss_zeros_to(bases, 2, nr, nc, nip, 2, &K);
    ok = (st == OTI_OK && feoarrss_nrows(&K) == nr && feoarrss_ncols(&K) == nc
          && feoarrss_nip(&K) == nip && K.arr.blocks.ndim == 4
          && (uint64_t)K.arr.blocks.shape[1] == nip
          && (uint64_t)K.arr.blocks.shape[2] == nr
          && (uint64_t)K.arr.blocks.shape[3] == nc
          && K.arr.blocks.strides[1] == 1
          && K.arr.blocks.strides[2] == (int64_t)nip
          && K.arr.blocks.strides[3] == (int64_t)(nip * nr)
          && K.arr.blocks.strides[0] == (int64_t)(nip * nr * nc));
    check(ok, "feoarrss: unified (nblocks, nip, nrows, ncols) layout and strides");

    feoarrss_zeros_to(bases, 2, nr, 2, nip, 2, &B);
    for (ip = 0; ip < nip; ip++){
        int64_t sh_k[2] = {(int64_t)nr, (int64_t)nc};
        int64_t sh_b[2] = {(int64_t)nr, 2};
        oarrss_zeros_nd_to(bases, 2, 2, sh_k, ND_LAYOUT_F, 2, &ptK);
        oarrss_zeros_nd_to(bases, 2, 2, sh_b, ND_LAYOUT_F, 2, &ptB);
        for (i = 0; i < nr; i++){
            for (j = 0; j < nc; j++){
                int64_t m[2] = {(int64_t)i, (int64_t)j};
                uint64_t b;
                for (b = 0; b < 6; b++){
                    double v = (double)(((ip * 13 + i * 5 + j * 3 + b * 7) % 11) - 5) * 0.125;
                    if (b == 0 && i == j){
                        v += 5.0 + (double)ip;
                    }
                    *ss_at(&ptK, m, b) = v;
                }
            }
            for (j = 0; j < 2; j++){
                int64_t m[2] = {(int64_t)i, (int64_t)j};
                uint64_t b;
                for (b = 0; b < 6; b++){
                    *ss_at(&ptB, m, b) = (double)(((ip * 7 + i * 11 + j * 5 + b) % 9) - 4) * 0.25;
                }
            }
        }
        oarrss_set_act_order(&ptK, 2);
        oarrss_set_act_order(&ptB, 2);
        feoarrss_set_ip(&ptK, ip, &K);
        feoarrss_set_ip(&ptB, ip, &B);
    }

    // feoarrss_solve_to matches per-point oarrss_solve_to.
    st = feoarrss_solve_to(&K, &B, &X, g_dhl);
    ok = (st == OTI_OK && feoarrss_nrows(&X) == nr && feoarrss_ncols(&X) == 2
          && feoarrss_nip(&X) == nip);
    for (ip = 0; ok && ip < nip; ip++){
        oarrss_t ref_x;
        oarrss_init_empty(&ref_x);
        if (feoarrss_get_ip_to(ip, &K, &ptK) != OTI_OK
            || feoarrss_get_ip_to(ip, &B, &ptB) != OTI_OK
            || feoarrss_get_ip_to(ip, &X, &ptX) != OTI_OK
            || oarrss_solve_to(&ptK, &ptB, &ref_x, g_dhl) != OTI_OK
            || !ss_eq_ss_approx(&ptX, &ref_x, 1e-12)){
            ok = 0;
        }
        oarrss_free(&ref_x);
    }
    check(ok, "feoarrss_solve_to: matches per-point oarrss_solve_to");

    // feoarrss_det_ex_to: late singular point leaves res untouched in OARR_DET_ERROR,
    // and returns e1 in OARR_DET_EXACT.
    feoarrss_zeros_to(bases, 2, 2, 2, 3, 2, &bad);
    for (ip = 0; ip < 3; ip++){
        int64_t sh2[2] = {2, 2}, m[2];
        oarrss_zeros_nd_to(bases, 2, 2, sh2, ND_LAYOUT_F, 2, &ptK);
        m[0] = 0; m[1] = 0; *ss_at(&ptK, m, 0) = (ip == 2) ? 0.0 : 2.0;
        m[0] = 1; m[1] = 1; *ss_at(&ptK, m, 0) = 1.0;
        if (ip == 2){
            m[0] = 0; m[1] = 0; *ss_at(&ptK, m, 1) = 1.0; // e1 at last point
        }
        oarrss_set_act_order(&ptK, 2);
        feoarrss_set_ip(&ptK, ip, &bad);
    }

    feoarrss_zeros_to(bases, 2, 1, 1, 3, 2, &D);
    for (ip = 0; ip < 3; ip++){
        feoarrss_set_ijk_r(-55.25 - (double)ip, 0, 0, ip, &D);
    }
    feoarrss_copy_to(&D, &sent);
    st = feoarrss_det_ex_to(&bad, OARR_DET_ERROR, &D, g_dhl);
    check(st > 0 && fe_eq_fe_bits(&D, &sent),
          "feoarrss_det_ex_to ERROR: late singular leaves res untouched");

    st = feoarrss_det_ex_to(&bad, OARR_DET_EXACT, &D, g_dhl);
    ok = (st == OTI_OK && feoarrss_nrows(&D) == 1 && feoarrss_ncols(&D) == 1
          && feoarrss_nip(&D) == 3);
    for (ip = 0; ok && ip < 3; ip++){
        int64_t z[2] = {0, 0};
        ok = feoarrss_get_ip_to(ip, &D, &ptD) == OTI_OK;
        if (ok && ip < 2){
            ok = bits_eq(*ss_at(&ptD, z, 0), 2.0) && bits_eq(*ss_at(&ptD, z, 1), 0.0);
        } else if (ok){
            ok = bits_eq(*ss_at(&ptD, z, 0), 0.0) && bits_eq(*ss_at(&ptD, z, 1), 1.0);
        }
    }
    check(ok, "feoarrss_det_ex_to EXACT: returns 2, 2, e1 across points");

    // Read-only rules: OTI_ERR_READONLY.
    K.arr.blocks.flags &= ~ND_WRITEABLE;
    check(feoarrss_grow(b_extra, 1, 3, &K) == OTI_ERR_READONLY,
          "feoarrss_grow: read-only -> OTI_ERR_READONLY");
    check(feoarrss_set_ijk_r(1.0, 0, 0, 0, &K) == OTI_ERR_READONLY,
          "feoarrss_set_ijk_r: read-only -> OTI_ERR_READONLY");
    check(feoarrss_zeros_to(bases, 2, nr, nc, nip, 2, &K) == OTI_ERR_READONLY,
          "feoarrss_zeros_to: read-only target -> OTI_ERR_READONLY");
    K.arr.blocks.flags |= ND_WRITEABLE;

    // Export / shape rules: OTI_ERR_BUSY.
    st = nd_export(&K.arr.blocks, 0, &exp);
    check(st == OTI_OK && feoarrss_grow(b_extra, 1, 3, &K) == OTI_ERR_BUSY,
          "feoarrss_grow: live export -> OTI_ERR_BUSY");
    check(feoarrss_zeros_to(bases, 2, 2, 2, nip, 2, &K) == OTI_ERR_BUSY,
          "feoarrss_zeros_to: shape change with live export -> OTI_ERR_BUSY");
    nd_release(&exp);

    oarrss_free(&ptD);
    oarrss_free(&ptX);
    oarrss_free(&ptB);
    oarrss_free(&ptK);
    feoarrss_free(&bad);
    feoarrss_free(&sent);
    feoarrss_free(&D);
    feoarrss_free(&X);
    feoarrss_free(&B);
    feoarrss_free(&K);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     3. CSRSS_SOLVE_RHS     --------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_csrss_solve_rhs(void){

    static const bases_t bases[2] = {2, 5};
    const uint64_t n = 4, m = 2;
    const ord_t trc = 2;
    lilss_t lil = lilss_init(n, n);
    oarrss_t val, K_dense, b, u, u_ref, u_ro, u_c, u_tr, sent;
    int64_t* indices = NULL;
    int64_t* indptr = NULL;
    int* ipiv = NULL;
    double* lu0 = NULL;
    csrss_t K;
    uint64_t i, j;
    int st, info = 0;

    oarrss_init_empty(&val);
    oarrss_init_empty(&K_dense);
    oarrss_init_empty(&b);
    oarrss_init_empty(&u);
    oarrss_init_empty(&u_ref);
    oarrss_init_empty(&u_ro);
    oarrss_init_empty(&u_c);
    oarrss_init_empty(&u_tr);
    oarrss_init_empty(&sent);

    // Build a diagonally dominant 4x4 semi-sparse matrix over {2, 5}, order 2.
    for (i = 0; i < n; i++){
        for (j = 0; j < n; j++){
            if (i == j || (i + 1 == j) || (j + 1 == i)){
                ssotinum_t v = ssoti_create_empty(bases, 2, trc);
                v.re = (i == j) ? 10.0 + (double)i : -0.5;
                v.p_im[0] = 0.25 * (double)(i + 1);
                v.p_im[1] = -0.125 * (double)(j + 1);
                v.p_im[2] = 0.0625;
                v.act_order = trc;
                lilss_set(&lil, i, j, &v);
                ssoti_free(&v);
            }
        }
    }

    indices = (int64_t*)malloc((size_t)lil.nnz * sizeof(int64_t));
    indptr = (int64_t*)malloc((size_t)(n + 1) * sizeof(int64_t));
    st = lilss_to_csr(&lil, &val, indices, indptr);
    check(st == CSRSS_OK, "csrss: lilss_to_csr succeeded");
    K.p_val = &val;
    K.p_indices = indices;
    K.p_indptr = indptr;
    K.nrows = n;
    K.ncols = n;
    check(csrss_check(&K) == CSRSS_OK, "csrss: csrss_check passed");

    // RHS b (n x m).
    {
        int64_t sh_b[2] = {(int64_t)n, (int64_t)m};
        oarrss_zeros_nd_to(bases, 2, 2, sh_b, ND_LAYOUT_F, trc, &b);
        for (i = 0; i < n; i++){
            for (j = 0; j < m; j++){
                int64_t pos[2] = {(int64_t)i, (int64_t)j};
                *ss_at(&b, pos, 0) = 1.0 + (double)i - 0.5 * (double)j;
                *ss_at(&b, pos, 1) = 0.25 * (double)(j + 1);
                *ss_at(&b, pos, 2) = -0.125 * (double)(i + 1);
            }
        }
        oarrss_set_act_order(&b, 1);
    }

    // 3a. OTI_ERR_READONLY on read-only u, leaving u unchanged.
    check(csrss_solve_init(&K, &b, &u_ro) == CSRSS_OK, "csrss: solve_init for readonly test");
    oarrss_copy_to(&u_ro, &sent);
    u_ro.blocks.flags &= ~ND_WRITEABLE;
    check(csrss_solve_rhs(&K, &u_ro, 1, g_dhl) == OTI_ERR_READONLY
          && ss_eq_ss_bits(&u_ro, &sent),
          "csrss_solve_rhs: read-only u -> OTI_ERR_READONLY and u unchanged");

    // 3b. OTI_ERR_LAYOUT on C-compact u, leaving u unchanged.
    {
        int64_t sh_u[2] = {(int64_t)n, (int64_t)m};
        oarrss_zeros_nd_to(bases, 2, 2, sh_u, ND_LAYOUT_C, trc, &u_c);
        for (i = 0; i < n; i++){
            for (j = 0; j < m; j++){
                int64_t pos[2] = {(int64_t)i, (int64_t)j};
                *ss_at(&u_c, pos, 0) = 2.0 + (double)(i * m + j);
            }
        }
        oarrss_copy_to(&u_c, &sent);
        check(csrss_solve_rhs(&K, &u_c, 1, g_dhl) == OTI_ERR_LAYOUT
              && ss_eq_ss_bits(&u_c, &sent),
              "csrss_solve_rhs: C-compact u -> OTI_ERR_LAYOUT and u unchanged");
    }

    // 3c. OTI_ERR_LAYOUT on strided (transposed view) u.
    {
        int64_t sh_ut[2] = {(int64_t)m, (int64_t)n};
        oarrss_t base_t;
        oarrss_init_empty(&base_t);
        oarrss_zeros_nd_to(bases, 2, 2, sh_ut, ND_LAYOUT_F, trc, &base_t);
        check(oarrss_view_transpose(&base_t, 0, NULL, &u_tr) == OTI_OK
              && csrss_solve_rhs(&K, &u_tr, 1, g_dhl) == OTI_ERR_LAYOUT,
              "csrss_solve_rhs: strided view u -> OTI_ERR_LAYOUT");
        oarrss_free(&u_tr);
        oarrss_free(&base_t);
    }

    // 3d. Valid block solve matches oarrss_solve_to on dense K.
    check(csrss_to_dense(&K, &K_dense) == CSRSS_OK
          && oarrss_solve_to(&K_dense, &b, &u_ref, g_dhl) == OTI_OK
          && csrss_solve_init(&K, &b, &u) == CSRSS_OK,
          "csrss: valid setup for block solve");

    lu0 = (double*)malloc((size_t)(n * n) * sizeof(double));
    ipiv = (int*)malloc((size_t)n * sizeof(int));
    memcpy(lu0, oarrss_data(&K_dense), (size_t)(n * n) * sizeof(double));
    oti_dgetrf((int)n, (int)n, lu0, (int)n, ipiv, &info);
    check(info == 0, "csrss: real LU factored");
    if (info == 0){
        ord_t p;
        bases_t ku = oarrss_nbases(&u);
        uint64_t bsz = oarrss_size(&u);
        oti_dgetrs('N', (int)n, (int)m, lu0, (int)n, ipiv, oarrss_data(&u), (int)n, &info);
        for (p = 1; info == 0 && p <= trc; p++){
            ndir_t np = sshelp_ndir_order(ku, p);
            coeff_t* blk_p = oarrss_data(&u) + (1 + sshelp_order_offset(ku, p)) * bsz;
            st = csrss_solve_rhs(&K, &u, p, g_dhl);
            check(st == CSRSS_OK, "csrss_solve_rhs: order step ok");
            oti_dgetrs('N', (int)n, (int)(m * np), lu0, (int)n, ipiv, blk_p, (int)n, &info);
        }
        check(info == 0 && ss_eq_ss_approx(&u, &u_ref, 1e-12),
              "csrss_solve_rhs: full block solve matches oarrss_solve_to");
    }

    free(ipiv);
    free(lu0);
    free(indptr);
    free(indices);
    oarrss_free(&sent);
    oarrss_free(&u_tr);
    oarrss_free(&u_c);
    oarrss_free(&u_ro);
    oarrss_free(&u_ref);
    oarrss_free(&u);
    oarrss_free(&b);
    oarrss_free(&K_dense);
    oarrss_free(&val);
    lilss_free(&lil);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load(NULL, &g_dhl);

    test_arrss_nd();
    test_feoarrss_unified();
    test_csrss_solve_rhs();

    ssoti_ws_release();
    oti_ws_release();
    dhelp_free(&g_dhl);

    printf("\nSummary: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
