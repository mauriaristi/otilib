/* Phase 8 independent C oracle tests for semi-sparse SoA n-D arrays, views, indexing, broadcasting,
 * 'OTS' v2 n-D save/read, and global-layout helpers (PLAN-ndarray.md "Phase 8", "OTI views and
 * metadata", "File formats"; PLAN-ndarray-contracts.md sections 3, 7, 11.1-11.12).
 *
 * Written from the specification and the dense mirror headers (include/oti/dense/soa/{base,utils}.h,
 * include/oti/semisparse/io/io.h), independently of the implementation. No fork().
 *
 * Covered:
 *   1. oarrss_zeros_nd_to / oarrss_from_real_nd_to: 0-D, 1-D, 2-D, 3-D, 4-D in C and F layouts.
 *   2. Views (oarrss_view_index, oarrss_view_transpose, oarrss_view_reshape, oarrss_reshape_root):
 *      write-through reaches parent, OARR_VIEW set, OARR_CANON clear, OTI_ERR_BUSY on oarrss_reserve,
 *      oarrss_add_bases, oarrss_compact_to, oarrss_grow_layout, oarrss_reshape_root and oversized
 *      oarrss_assign_to while a view or nd_export is live; OTI_ERR_READONLY on read-only targets.
 *   3. Advanced indexing (oarrss_index_get_to, oarrss_index_set, _set_o, _set_r with int array,
 *      bool mask, and mixed keys) against dense oarr_t oracle on matching global bases.
 *   4. Full NumPy broadcasting: (3,1,4) + (2,4), 0-D + 3-D, elementwise mul with disjoint bases and
 *      0 * inf -> 0 (documented zero-block skip) against dense / compact F copies.
 *   5. 'OTS' v2 n-D round-trip: 0-D, 1-D, 3-D, 4-D in C and F layouts; corrupt reserved byte and
 *      invalid ndim rejected cleanly.
 *   6. oarrss_get_all_ims_to on 3-D (ndir, *shape) and rank > 2 rejected with OTI_ERR_SHAPE by
 *      oarrss_get_order_im_array_to and oarrss_add_order_im_array. */
#if !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <oti/oti.h>
#include <oti/dense.h>
#include <oti/semisparse.h>
#include <oti/core/meta.h>
#include <oti/real/ndarray/buffer.h>
#include <oti/real/ndarray/create.h>
#include <oti/real/ndarray/views.h>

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
static coeff_t* dn_at(const oarr_t* a, const int64_t* m, uint64_t blk){

    int64_t off = (int64_t)blk * a->blocks.strides[0];
    int32_t d;

    for (d = 0; d < oarr_ndim(a); d++){
        off += m[d] * a->blocks.strides[1 + d];
    }
    return oarr_data(a) + off;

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
static int shape_matches_ss(const oarrss_t* a, int32_t ndim, const int64_t* shape){

    int32_t d;

    if (oarrss_ndim(a) != ndim){
        return 0;
    }
    for (d = 0; d < ndim; d++){
        if (oarrss_shape(a, d) != shape[d]){
            return 0;
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int check_strides_layout(const oarrss_t* a, int32_t layout){

    int32_t ndim = oarrss_ndim(a), d;
    int64_t expect = 1;

    if (a->blocks.strides[0] != (int64_t)oarrss_size(a)){
        return 0;
    }
    if (layout == ND_LAYOUT_F){
        for (d = 0; d < ndim; d++){
            if (oarrss_shape(a, d) > 1 && a->blocks.strides[1 + d] != expect){
                return 0;
            }
            expect *= oarrss_shape(a, d);
        }
    } else {
        for (d = ndim - 1; d >= 0; d--){
            if (oarrss_shape(a, d) > 1 && a->blocks.strides[1 + d] != expect){
                return 0;
            }
            expect *= oarrss_shape(a, d);
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static double det_val(int tag, int64_t lin, uint64_t blk){

    return (double)(((lin * 7 + (int64_t)blk * 5 + tag * 11) % 19) - 9) * 0.25;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void fill_ss_pattern(oarrss_t* a, int tag, ord_t act){

    bases_t k = oarrss_nbases(a);
    ord_t trc = oarrss_trc_order(a);
    uint64_t nblk = 1 + sshelp_ndir_total(k, trc);
    uint64_t b, max_b;
    int64_t sz = (int64_t)oarrss_size(a), e, m[MAXD], sh[MAXD];
    int32_t nd = oarrss_ndim(a), d;

    if (act > trc){
        act = trc;
    }
    max_b = 1 + sshelp_ndir_total(k, act);
    for (d = 0; d < nd; d++){
        sh[d] = oarrss_shape(a, d);
    }
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (b = 0; b < nblk; b++){
            *ss_at(a, m, b) = (b < max_b) ? det_val(tag, e, b) : 0.0;
        }
    }
    oarrss_set_act_order(a, act);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Compares a semi-sparse SoA array with a dense SoA array over matching bases 1..nact, bit-for-bit. */
static int ss_eq_dense_bits(const oarrss_t* ss, const oarr_t* dn){

    bases_t k = oarrss_nbases(ss);
    ord_t trc = oarrss_trc_order(ss);
    int32_t nd = oarrss_ndim(ss), d;
    int64_t sh[MAXD], m[MAXD], sz, e;
    uint64_t nblk, b;

    if (oarr_ndim(dn) != nd || oarr_nact(dn) != k || oarr_trc_order(dn) != trc){
        return 0;
    }
    for (d = 0; d < k; d++){
        if (oarrss_bases(ss)[d] != (bases_t)(d + 1)){
            return 0;
        }
    }
    for (d = 0; d < nd; d++){
        if (oarr_shape(dn, d) != oarrss_shape(ss, d)){
            return 0;
        }
        sh[d] = oarrss_shape(ss, d);
    }
    sz = (int64_t)oarrss_size(ss);
    nblk = 1 + sshelp_ndir_total(k, trc);
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (b = 0; b < nblk; b++){
            if (!bits_eq(*ss_at(ss, m, b), *dn_at(dn, m, b))){
                return 0;
            }
        }
    }
    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Compares two semi-sparse SoA arrays (same shape, bases, trc, coefficients bit-for-bit). */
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
static oarr_t ss_to_dense_same_bases(const oarrss_t* ss){

    oarr_t dn = oarr_init();
    bases_t k = oarrss_nbases(ss);
    ord_t trc = oarrss_trc_order(ss);
    int32_t nd = oarrss_ndim(ss), d;
    int64_t sh[MAXD], m[MAXD], sz, e;
    uint64_t nblk = 1 + sshelp_ndir_total(k, trc), b;

    for (d = 0; d < nd; d++){
        sh[d] = oarrss_shape(ss, d);
    }
    oarr_zeros_nd_to(k, nd, sh, ND_LAYOUT_F, trc, &dn);
    sz = (int64_t)oarrss_size(ss);
    for (e = 0; e < sz; e++){
        multi_from_c(nd, sh, e, m);
        for (b = 0; b < nblk; b++){
            *dn_at(&dn, m, b) = *ss_at(ss, m, b);
        }
    }
    oarr_set_act_order(&dn, oarrss_act_order(ss));
    return dn;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Writes a raw file and verifies `oarrss_read` rejects it. */
static int write_raw_file(const char* path, const unsigned char* buf, size_t n){

    FILE* f = fopen(path, "wb");
    size_t w;

    if (f == NULL){
        return 0;
    }
    w = fwrite(buf, 1, n, f);
    fclose(f);
    return w == n;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static unsigned char* read_raw_file(const char* path, size_t* out_n){

    FILE* f = fopen(path, "rb");
    long sz;
    unsigned char* buf;

    if (f == NULL){
        return NULL;
    }
    if (fseek(f, 0, SEEK_END) != 0){
        fclose(f);
        return NULL;
    }
    sz = ftell(f);
    if (sz < 0 || fseek(f, 0, SEEK_SET) != 0){
        fclose(f);
        return NULL;
    }
    buf = (unsigned char*)malloc((size_t)sz + 1);
    if (buf == NULL){
        fclose(f);
        return NULL;
    }
    if (sz > 0 && fread(buf, 1, (size_t)sz, f) != (size_t)sz){
        free(buf);
        fclose(f);
        return NULL;
    }
    fclose(f);
    *out_n = (size_t)sz;
    return buf;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// --------------------------------------     1. N-D CREATORS     ----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_nd_creators(void){

    static const bases_t bases[3] = {2, 5, 9};
    static const int64_t sh1[1] = {5};
    static const int64_t sh2[2] = {3, 4};
    static const int64_t sh3[3] = {2, 3, 4};
    static const int64_t sh4[4] = {2, 2, 3, 2};
    static const int32_t layouts[2] = {ND_LAYOUT_F, ND_LAYOUT_C};
    const int64_t* shapes[5] = {NULL, sh1, sh2, sh3, sh4};
    static const int32_t ndims[5] = {0, 1, 2, 3, 4};
    int s, l;

    for (s = 0; s < 5; s++){
        for (l = 0; l < 2; l++){
            oarrss_t z, fr;
            ndarr_t rdata;
            int st, ok, d;
            int64_t e, sz, m[MAXD];
            char msg[128];

            oarrss_init_empty(&z);
            oarrss_init_empty(&fr);
            nd_init_empty(&rdata);

            st = oarrss_zeros_nd_to(bases, 3, ndims[s], shapes[s], layouts[l], 2, &z);
            ok = st == OTI_OK && shape_matches_ss(&z, ndims[s], shapes[s])
                 && oarrss_nbases(&z) == 3 && oarrss_trc_order(&z) == 2
                 && oarrss_act_order(&z) == 0 && !oarrss_is_view(&z)
                 && oarrss_owns(&z) && z.meta != NULL && z.meta->kind == OTI_META_BASES
                 && z.meta->bases[0] == 2 && z.meta->bases[1] == 5 && z.meta->bases[2] == 9
                 && check_strides_layout(&z, layouts[l]);
            if (ok){
                // 0-D and 1-D arrays are both C- and F-contiguous, hence canonical (matches dense).
                int expect_canon = (layouts[l] == ND_LAYOUT_F || ndims[s] <= 1);
                ok = (((z.flags & OARR_CANON) != 0) == expect_canon);
            }
            snprintf(msg, sizeof(msg), "zeros_nd %d-D layout=%s",
                     (int)ndims[s], layouts[l] == ND_LAYOUT_F ? "F" : "C");
            check(ok, msg);

            st = nd_alloc(NULL, OTI_F64, ndims[s], shapes[s], layouts[l], 0, &rdata);
            sz = (int64_t)nd_size(&rdata);
            for (e = 0; st == OTI_OK && e < sz; e++){
                int64_t off = 0;
                multi_from_c(ndims[s], shapes[s], e, m);
                for (d = 0; d < ndims[s]; d++){
                    off += m[d] * rdata.strides[d];
                }
                nd_f64(&rdata)[off] = (double)(e + 1) * 0.5 - 3.0;
            }
            st = oarrss_from_real_nd_to(&rdata, 2, layouts[l], &fr);
            ok = st == OTI_OK && shape_matches_ss(&fr, ndims[s], shapes[s])
                 && oarrss_nbases(&fr) == 0 && oarrss_trc_order(&fr) == 2
                 && oarrss_act_order(&fr) == 0 && check_strides_layout(&fr, layouts[l]);
            for (e = 0; ok && e < sz; e++){
                int64_t off = 0;
                multi_from_c(ndims[s], shapes[s], e, m);
                for (d = 0; d < ndims[s]; d++){
                    off += m[d] * rdata.strides[d];
                }
                if (!bits_eq(*ss_at(&fr, m, 0), nd_f64(&rdata)[off])){
                    ok = 0;
                }
            }
            snprintf(msg, sizeof(msg), "from_real_nd %d-D layout=%s",
                     (int)ndims[s], layouts[l] == ND_LAYOUT_F ? "F" : "C");
            check(ok, msg);

            nd_release(&rdata);
            oarrss_free(&fr);
            oarrss_free(&z);
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ----------------------------------     2. VIEWS & BUSY / RO     ---------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_views_and_guards(void){

    static const bases_t b1[2] = {1, 3};
    static const bases_t b_extra[1] = {5};
    static const int64_t sh[3] = {2, 3, 4};
    static const int64_t sh_re[2] = {6, 4};
    static const int64_t sh_re_root[2] = {4, 6};
    static const int32_t perm[3] = {2, 0, 1};
    oarrss_t root, v_idx, v_tr, v_re, big, ro;
    nd_index_t idx[2];
    ndarr_t exp;
    ssotinum_t elem;
    int64_t pos[3] = {1, 2, 0};
    int st, ok;

    oarrss_init_empty(&root);
    oarrss_init_empty(&v_idx);
    oarrss_init_empty(&v_tr);
    oarrss_init_empty(&v_re);
    oarrss_init_empty(&big);
    oarrss_init_empty(&ro);
    nd_init_empty(&exp);
    elem = ssoti_init();

    st = oarrss_zeros_nd_to(b1, 2, 3, sh, ND_LAYOUT_F, 2, &root);
    check(st == OTI_OK && (root.flags & OARR_CANON) && !oarrss_is_view(&root),
          "views: root starts canonical and non-view");
    fill_ss_pattern(&root, 3, 2);

    // oarrss_view_index: root[1, 1:3] -> shape (2, 4).
    memset(idx, 0, sizeof(idx));
    idx[0].kind = ND_IDX_INT;
    idx[0].start = 1;
    idx[1].kind = ND_IDX_SLICE;
    idx[1].has = ND_HAS_START | ND_HAS_STOP;
    idx[1].start = 1;
    idx[1].stop = 3;
    st = oarrss_view_index(&root, 2, idx, &v_idx);
    ok = st == OTI_OK && oarrss_is_view(&v_idx) && (v_idx.flags & OARR_VIEW)
         && !(v_idx.flags & OARR_CANON) && oarrss_ndim(&v_idx) == 2
         && oarrss_shape(&v_idx, 0) == 2 && oarrss_shape(&v_idx, 1) == 4
         && v_idx.meta == root.meta && oarrss_is_shared(&root) && oarrss_is_shared(&v_idx);
    check(ok, "view_index: flags, shape, shared meta");

    // Write-through via oarrss_index_set_r reaches parent.
    {
        nd_index_t widx[2];
        memset(widx, 0, sizeof(widx));
        widx[0].kind = ND_IDX_INT;
        widx[0].start = 1;
        widx[1].kind = ND_IDX_INT;
        widx[1].start = 0;
        st = oarrss_index_set_r(&v_idx, 2, widx, 42.5);
        st = (st == OTI_OK) ? oarrss_get_elem_to(&root, 3, pos, &elem) : st;
        check(st == OTI_OK && elem.re == 42.5, "view_index: write-through reaches parent");
    }

    // While v_idx is live, layout-changing / root-reshaping operations fail with OTI_ERR_BUSY.
    check(oarrss_reserve(&root, 4, 2, 12, 3) == OTI_ERR_BUSY,
          "view live: oarrss_reserve -> OTI_ERR_BUSY");
    check(oarrss_add_bases(b_extra, 1, &root) == OTI_ERR_BUSY,
          "view live: oarrss_add_bases -> OTI_ERR_BUSY");
    check(oarrss_compact_to(&root, &root) == OTI_ERR_BUSY,
          "view live: oarrss_compact_to in-place -> OTI_ERR_BUSY");
    check(oarrss_grow_layout(&root, b_extra, 1, 3) == OTI_ERR_BUSY,
          "view live: oarrss_grow_layout -> OTI_ERR_BUSY");
    check(oarrss_reshape_root(&root, 2, sh_re_root) == OTI_ERR_BUSY,
          "view live: oarrss_reshape_root -> OTI_ERR_BUSY");

    // Oversized oarrss_assign_to into shared root / view fails with OTI_ERR_BUSY.
    st = oarrss_zeros_nd_to(b_extra, 1, 3, sh, ND_LAYOUT_F, 3, &big);
    fill_ss_pattern(&big, 7, 3);
    check(st == OTI_OK && oarrss_assign_to(&big, &root) == OTI_ERR_BUSY,
          "view live: oversized assign_to root -> OTI_ERR_BUSY");
    {
        oarrss_t big_slice;
        int64_t sh_s[2] = {2, 4};
        oarrss_init_empty(&big_slice);
        oarrss_zeros_nd_to(b_extra, 1, 2, sh_s, ND_LAYOUT_F, 3, &big_slice);
        check(oarrss_assign_to(&big_slice, &v_idx) == OTI_ERR_BUSY,
              "view live: oversized assign_to view -> OTI_ERR_BUSY");
        oarrss_free(&big_slice);
    }

    // oarrss_view_transpose.
    st = oarrss_view_transpose(&root, 3, perm, &v_tr);
    ok = st == OTI_OK && (v_tr.flags & OARR_VIEW) && !(v_tr.flags & OARR_CANON)
         && oarrss_ndim(&v_tr) == 3 && oarrss_shape(&v_tr, 0) == 4
         && oarrss_shape(&v_tr, 1) == 2 && oarrss_shape(&v_tr, 2) == 3;
    check(ok, "view_transpose: OARR_VIEW set, OARR_CANON clear, shape permuted");
    oarrss_free(&v_tr);

    // oarrss_view_reshape (F order on F-compact root).
    st = oarrss_view_reshape(&root, 2, sh_re, ND_LAYOUT_F, &v_re);
    ok = st == OTI_OK && (v_re.flags & OARR_VIEW) && !(v_re.flags & OARR_CANON)
         && oarrss_ndim(&v_re) == 2 && oarrss_shape(&v_re, 0) == 6
         && oarrss_shape(&v_re, 1) == 4;
    check(ok, "view_reshape: OARR_VIEW set, OARR_CANON clear, shape matches");
    oarrss_free(&v_re);
    oarrss_free(&v_idx);

    // After all views are released, nd_export still pins layout with OTI_ERR_BUSY.
    check(!oarrss_is_shared(&root), "views released: root unshared");
    st = nd_export(&root.blocks, 0, &exp);
    check(st == OTI_OK && oarrss_is_shared(&root), "nd_export: pins root");
    check(oarrss_reserve(&root, 4, 2, 12, 3) == OTI_ERR_BUSY,
          "export live: oarrss_reserve -> OTI_ERR_BUSY");
    check(oarrss_add_bases(b_extra, 1, &root) == OTI_ERR_BUSY,
          "export live: oarrss_add_bases -> OTI_ERR_BUSY");
    check(oarrss_compact_to(&root, &root) == OTI_ERR_BUSY,
          "export live: oarrss_compact_to -> OTI_ERR_BUSY");
    check(oarrss_grow_layout(&root, b_extra, 1, 3) == OTI_ERR_BUSY,
          "export live: oarrss_grow_layout -> OTI_ERR_BUSY");
    check(oarrss_reshape_root(&root, 2, sh_re_root) == OTI_ERR_BUSY,
          "export live: oarrss_reshape_root -> OTI_ERR_BUSY");
    check(oarrss_assign_to(&big, &root) == OTI_ERR_BUSY,
          "export live: oversized assign_to -> OTI_ERR_BUSY");
    nd_release(&exp);

    // Unshared root: reshape_root and grow_layout succeed.
    check(!oarrss_is_shared(&root), "export released: root unshared");
    check(oarrss_reshape_root(&root, 2, sh_re_root) == OTI_OK
          && shape_matches_ss(&root, 2, sh_re_root),
          "unshared root: oarrss_reshape_root succeeds");
    check(oarrss_grow_layout(&root, b_extra, 1, 3) == OTI_OK
          && oarrss_nbases(&root) == 3 && oarrss_trc_order(&root) == 3,
          "unshared root: oarrss_grow_layout succeeds");

    // Read-only targets return OTI_ERR_READONLY.
    st = oarrss_zeros_nd_to(b1, 2, 3, sh, ND_LAYOUT_F, 2, &ro);
    ro.blocks.flags &= ~ND_WRITEABLE;
    check(st == OTI_OK && oarrss_assign_to(&root, &ro) == OTI_ERR_READONLY,
          "readonly: oarrss_assign_to -> OTI_ERR_READONLY");
    check(oarrss_grow_layout(&ro, b_extra, 1, 3) == OTI_ERR_READONLY,
          "readonly: oarrss_grow_layout -> OTI_ERR_READONLY");
    {
        nd_index_t wi;
        memset(&wi, 0, sizeof(wi));
        wi.kind = ND_IDX_INT;
        wi.start = 0;
        check(oarrss_index_set_r(&ro, 1, &wi, 1.0) == OTI_ERR_READONLY,
              "readonly: oarrss_index_set_r -> OTI_ERR_READONLY");
    }

    ssoti_free(&elem);
    oarrss_free(&ro);
    oarrss_free(&big);
    oarrss_free(&root);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -----------------------------------     3. ADVANCED INDEXING     --------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_advanced_indexing(void){

    static const bases_t bases[2] = {1, 2};
    static const int64_t sh[3] = {3, 4, 2};
    static const int64_t i_sh[1] = {3};
    static const int64_t m_sh[1] = {4};
    static const int64_t v_sh[2] = {3, 2};
    static const int64_t vm_sh[2] = {2, 2};
    oarrss_t ss, ss_g, ss_d;
    oarr_t dn, dn_g, dn_d;
    ndarr_t iarr, mask;
    nd_index_t k_int[1], k_mask[2], k_mix[3];
    ssotinum_t s_num;
    otinum_t d_num;
    int st;

    oarrss_init_empty(&ss);
    oarrss_init_empty(&ss_g);
    oarrss_init_empty(&ss_d);
    oarr_init_empty(&dn);
    oarr_init_empty(&dn_g);
    oarr_init_empty(&dn_d);
    nd_init_empty(&iarr);
    nd_init_empty(&mask);
    s_num = ssoti_init();
    d_num = oti_init();

    oarrss_zeros_nd_to(bases, 2, 3, sh, ND_LAYOUT_F, 2, &ss);
    fill_ss_pattern(&ss, 5, 2);
    dn = ss_to_dense_same_bases(&ss);

    // Integer index array: [2, 0, 2] (duplicate index tests last-write-wins on scatter).
    nd_alloc(NULL, OTI_I64, 1, i_sh, ND_LAYOUT_C, 0, &iarr);
    nd_i64(&iarr)[0] = 2;
    nd_i64(&iarr)[1] = 0;
    nd_i64(&iarr)[2] = 2;

    // Boolean mask over axis 1 (length 4): [0, 1, 0, 1].
    nd_alloc(NULL, OTI_U8, 1, m_sh, ND_LAYOUT_C, 0, &mask);
    nd_u8(&mask)[0] = 0;
    nd_u8(&mask)[1] = 1;
    nd_u8(&mask)[2] = 0;
    nd_u8(&mask)[3] = 1;

    // 3a. Integer-array get.
    memset(k_int, 0, sizeof(k_int));
    k_int[0].kind = ND_IDX_ARRAY;
    k_int[0].arr = &iarr;
    st = oarrss_index_get_to(&ss, 1, k_int, &ss_g);
    check(st == OTI_OK && oarr_index_get_to(&dn, 1, k_int, &dn_g) == OTI_OK
          && ss_eq_dense_bits(&ss_g, &dn_g),
          "index_get: int array matches dense oracle");

    // 3b. Bool-mask get: (:, mask).
    memset(k_mask, 0, sizeof(k_mask));
    k_mask[0].kind = ND_IDX_SLICE;
    k_mask[1].kind = ND_IDX_ARRAY;
    k_mask[1].arr = &mask;
    st = oarrss_index_get_to(&ss, 2, k_mask, &ss_g);
    check(st == OTI_OK && oarr_index_get_to(&dn, 2, k_mask, &dn_g) == OTI_OK
          && ss_eq_dense_bits(&ss_g, &dn_g),
          "index_get: bool mask matches dense oracle");

    // 3c. Mixed key get: (iarr, 1:3, 1).
    memset(k_mix, 0, sizeof(k_mix));
    k_mix[0].kind = ND_IDX_ARRAY;
    k_mix[0].arr = &iarr;
    k_mix[1].kind = ND_IDX_SLICE;
    k_mix[1].has = ND_HAS_START | ND_HAS_STOP;
    k_mix[1].start = 1;
    k_mix[1].stop = 3;
    k_mix[2].kind = ND_IDX_INT;
    k_mix[2].start = 1;
    st = oarrss_index_get_to(&ss, 3, k_mix, &ss_g);
    check(st == OTI_OK && oarr_index_get_to(&dn, 3, k_mix, &dn_g) == OTI_OK
          && ss_eq_dense_bits(&ss_g, &dn_g),
          "index_get: mixed key matches dense oracle");

    // 3d. Scatter index_set with duplicate indices (last write wins).
    oarrss_zeros_nd_to(bases, 2, 2, v_sh, ND_LAYOUT_F, 2, &ss_d);
    fill_ss_pattern(&ss_d, 11, 2);
    dn_d = ss_to_dense_same_bases(&ss_d);
    st = oarrss_index_set(&ss, 3, k_mix, &ss_d);
    check(st == OTI_OK && oarr_index_set(&dn, 3, k_mix, &dn_d) == OTI_OK
          && ss_eq_dense_bits(&ss, &dn),
          "index_set: mixed scatter with duplicate ints matches dense oracle");

    // 3e. Scatter index_set_o with bool mask (scalar broadcast).
    s_num = ssoti_create_empty(bases, 2, 2);
    d_num = oti_create_empty(2, 2);
    s_num.re = 3.25;
    s_num.p_im[0] = -1.5;
    s_num.act_order = 1;
    d_num.re = 3.25;
    d_num.p_im[0] = -1.5;
    d_num.act_order = 1;
    k_mix[0].kind = ND_IDX_INT;
    k_mix[0].start = 1;
    k_mix[1].kind = ND_IDX_ARRAY;
    k_mix[1].arr = &mask;
    k_mix[2].kind = ND_IDX_SLICE;
    k_mix[2].has = 0;
    st = oarrss_index_set_o(&ss, 3, k_mix, &s_num);
    check(st == OTI_OK && oarr_index_set_o(&dn, 3, k_mix, &d_num) == OTI_OK
          && ss_eq_dense_bits(&ss, &dn),
          "index_set_o: bool mask scatter matches dense oracle");

    // 3f. Scatter index_set_r with bool mask.
    {
        nd_index_t k_r[3];
        memset(k_r, 0, sizeof(k_r));
        k_r[0].kind = ND_IDX_INT;
        k_r[0].start = 0;
        k_r[1].kind = ND_IDX_ARRAY;
        k_r[1].arr = &mask;
        k_r[2].kind = ND_IDX_SLICE;
        st = oarrss_index_set_r(&ss, 3, k_r, -7.75);
        check(st == OTI_OK && oarr_index_set_r(&dn, 3, k_r, -7.75) == OTI_OK
              && ss_eq_dense_bits(&ss, &dn),
              "index_set_r: bool mask scatter matches dense oracle");
    }

    // 3g. Unused shape sanity guard.
    (void)vm_sh;

    oti_free(&d_num);
    ssoti_free(&s_num);
    nd_release(&mask);
    nd_release(&iarr);
    oarr_free(&dn_d);
    oarr_free(&dn_g);
    oarr_free(&dn);
    oarrss_free(&ss_d);
    oarrss_free(&ss_g);
    oarrss_free(&ss);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------------------     4. BROADCASTING     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_broadcasting(void){

    static const bases_t b12[2] = {1, 2};
    static const bases_t b1[1] = {1};
    static const bases_t b2[1] = {2};
    static const int64_t sh_a[3] = {3, 1, 4};
    static const int64_t sh_b[2] = {2, 4};
    static const int64_t sh_c[3] = {3, 2, 4};
    oarrss_t a, b, r, a_f, b_f, r_f, s0, s0_b, z0, inf_a, r_z;
    oarr_t da, db, dr;
    int st;

    oarrss_init_empty(&a);
    oarrss_init_empty(&b);
    oarrss_init_empty(&r);
    oarrss_init_empty(&a_f);
    oarrss_init_empty(&b_f);
    oarrss_init_empty(&r_f);
    oarrss_init_empty(&s0);
    oarrss_init_empty(&s0_b);
    oarrss_init_empty(&z0);
    oarrss_init_empty(&inf_a);
    oarrss_init_empty(&r_z);
    oarr_init_empty(&da);
    oarr_init_empty(&db);
    oarr_init_empty(&dr);

    // 4a. (3,1,4) + (2,4) vs dense oracle.
    oarrss_zeros_nd_to(b12, 2, 3, sh_a, ND_LAYOUT_F, 2, &a);
    oarrss_zeros_nd_to(b12, 2, 2, sh_b, ND_LAYOUT_C, 2, &b);
    fill_ss_pattern(&a, 1, 2);
    fill_ss_pattern(&b, 2, 2);
    da = ss_to_dense_same_bases(&a);
    db = ss_to_dense_same_bases(&b);
    st = oarrss_sum_OO_to(&a, &b, &r, g_dhl);
    check(st == OTI_OK && shape_matches_ss(&r, 3, sh_c)
          && oarr_sum_OO_to(&da, &db, &dr, g_dhl) == OTI_OK
          && ss_eq_dense_bits(&r, &dr),
          "broadcast: (3,1,4) + (2,4) matches dense oracle");

    // 4b. 0-D + 3-D vs dense oracle.
    oarrss_zeros_nd_to(b12, 2, 0, NULL, ND_LAYOUT_F, 2, &s0);
    fill_ss_pattern(&s0, 9, 2);
    {
        oarr_t ds0 = ss_to_dense_same_bases(&s0);
        st = oarrss_sum_OO_to(&s0, &r, &s0_b, g_dhl);
        check(st == OTI_OK && shape_matches_ss(&s0_b, 3, sh_c)
              && oarr_sum_OO_to(&ds0, &dr, &dr, g_dhl) == OTI_OK
              && ss_eq_dense_bits(&s0_b, &dr),
              "broadcast: 0-D + 3-D matches dense oracle");
        oarr_free(&ds0);
    }

    // 4c. mul with disjoint bases {1} and {2} over (3,1,4) * (2,4) vs compact F copies.
    oarrss_zeros_nd_to(b1, 1, 3, sh_a, ND_LAYOUT_F, 2, &a_f);
    oarrss_zeros_nd_to(b2, 1, 2, sh_b, ND_LAYOUT_F, 2, &b_f);
    fill_ss_pattern(&a_f, 4, 2);
    fill_ss_pattern(&b_f, 6, 2);
    {
        oarr_t da_f = oarr_init(), db_f = oarr_init(), dr_f = oarr_init();
        int64_t e, m[MAXD], sz;
        // Build matching dense arrays over {1,2}.
        oarr_zeros_nd_to(2, 3, sh_a, ND_LAYOUT_F, 2, &da_f);
        oarr_zeros_nd_to(2, 2, sh_b, ND_LAYOUT_F, 2, &db_f);
        sz = (int64_t)oarrss_size(&a_f);
        for (e = 0; e < sz; e++){
            multi_from_c(3, sh_a, e, m);
            *dn_at(&da_f, m, 0) = *ss_at(&a_f, m, 0);
            *dn_at(&da_f, m, 1) = *ss_at(&a_f, m, 1); // e1
            *dn_at(&da_f, m, 3) = *ss_at(&a_f, m, 2); // e1^2
        }
        sz = (int64_t)oarrss_size(&b_f);
        for (e = 0; e < sz; e++){
            multi_from_c(2, sh_b, e, m);
            *dn_at(&db_f, m, 0) = *ss_at(&b_f, m, 0);
            *dn_at(&db_f, m, 2) = *ss_at(&b_f, m, 1); // e2
            *dn_at(&db_f, m, 5) = *ss_at(&b_f, m, 2); // e2^2
        }
        oarr_set_act_order(&da_f, 2);
        oarr_set_act_order(&db_f, 2);
        st = oarrss_mul_OO_to(&a_f, &b_f, &r_f, g_dhl);
        check(st == OTI_OK && oarr_mul_OO_to(&da_f, &db_f, &dr_f, g_dhl) == OTI_OK
              && ss_eq_dense_bits(&r_f, &dr_f),
              "broadcast: mul disjoint bases (3,1,4)*(2,4) matches dense oracle");
        oarr_free(&dr_f);
        oarr_free(&db_f);
        oarr_free(&da_f);
    }

    // 4d. Documented zero-block skip: disjoint bases {1} and {2} with e2=inf;
    //     absent e2 block in z0 * inf in inf_a gives e2^2 == 0.0 (not NaN), e1*e2 == inf.
    oarrss_zeros_nd_to(b1, 1, 3, sh_a, ND_LAYOUT_F, 2, &z0);
    oarrss_zeros_nd_to(b2, 1, 2, sh_b, ND_LAYOUT_F, 2, &inf_a);
    {
        int64_t e, m[MAXD];
        double inf_v = HUGE_VAL;
        for (e = 0; e < (int64_t)oarrss_size(&z0); e++){
            multi_from_c(3, sh_a, e, m);
            *ss_at(&z0, m, 0) = 1.0;
            *ss_at(&z0, m, 1) = 2.0; // e1
        }
        oarrss_set_act_order(&z0, 1);
        for (e = 0; e < (int64_t)oarrss_size(&inf_a); e++){
            multi_from_c(2, sh_b, e, m);
            *ss_at(&inf_a, m, 0) = 1.0;
            *ss_at(&inf_a, m, 1) = inf_v; // e2
        }
        oarrss_set_act_order(&inf_a, 1);
        st = oarrss_mul_OO_to(&z0, &inf_a, &r_z, g_dhl);
        {
            int ok = (st == OTI_OK && shape_matches_ss(&r_z, 3, sh_c)
                      && oarrss_nbases(&r_z) == 2 && oarrss_bases(&r_z)[0] == 1
                      && oarrss_bases(&r_z)[1] == 2);
            for (e = 0; ok && e < (int64_t)oarrss_size(&r_z); e++){
                double v_re, v_e12, v_e22;
                multi_from_c(3, sh_c, e, m);
                v_re = *ss_at(&r_z, m, 0);
                v_e12 = *ss_at(&r_z, m, 4);
                v_e22 = *ss_at(&r_z, m, 5);
                if (!bits_eq(v_re, 1.0) || !isinf(v_e12) || isnan(v_e12)
                    || !bits_eq(v_e22, 0.0)){
                    ok = 0;
                }
            }
            check(ok, "broadcast: mul zero-block skip gives e22=0 (not NaN) and e12=inf");
        }
    }

    oarr_free(&dr);
    oarr_free(&db);
    oarr_free(&da);
    oarrss_free(&r_z);
    oarrss_free(&inf_a);
    oarrss_free(&z0);
    oarrss_free(&s0_b);
    oarrss_free(&s0);
    oarrss_free(&r_f);
    oarrss_free(&b_f);
    oarrss_free(&a_f);
    oarrss_free(&r);
    oarrss_free(&b);
    oarrss_free(&a);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------------     5. 'OTS' V2 N-D I/O     --------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_ots_v2_nd(void){

    static const bases_t bases[3] = {2, 4, 7};
    static const int64_t sh1[1] = {5};
    static const int64_t sh3[3] = {2, 3, 2};
    static const int64_t sh4[4] = {2, 2, 1, 3};
    const int64_t* shapes[4] = {NULL, sh1, sh3, sh4};
    static const int32_t ndims[4] = {0, 1, 3, 4};
    static const int32_t layouts[2] = {ND_LAYOUT_F, ND_LAYOUT_C};
    const char* path = "test_p8_ots_tmp.bin";
    const char* bad_path = "test_p8_ots_bad.bin";
    int s, l;

    for (s = 0; s < 4; s++){
        for (l = 0; l < 2; l++){
            oarrss_t src, dst;
            ssio_info_t info;
            int st, ok, d;
            char msg[128];

            oarrss_init_empty(&src);
            oarrss_init_empty(&dst);
            oarrss_zeros_nd_to(bases, 3, ndims[s], shapes[s], layouts[l], 2, &src);
            fill_ss_pattern(&src, 10 + s * 2 + l, 2);

            st = oarrss_save(path, &src);
            ok = (st == SSIO_OK);
            if (ok){
                // 0-D and 1-D arrays are both C- and F-contiguous; writer emits SSIO_LAYOUT_F.
                int expect_layout = (layouts[l] == ND_LAYOUT_F || ndims[s] <= 1)
                                    ? SSIO_LAYOUT_F : SSIO_LAYOUT_C;
                st = ssio_peek(path, &info);
                ok = (st == SSIO_OK && info.version == SSIO_VERSION
                      && info.type == SSIO_TYPE_SOA && info.ndim == ndims[s]
                      && info.layout == expect_layout
                      && info.head_bytes == (uint64_t)(SSIO_HEADER_BYTES + 8 * ndims[s]));
                for (d = 0; ok && d < ndims[s]; d++){
                    if (info.shape[d] != (uint64_t)shapes[s][d]){
                        ok = 0;
                    }
                }
            }
            if (ok){
                st = oarrss_read(path, &dst);
                ok = (st == SSIO_OK && ss_eq_ss_bits(&src, &dst)
                      && check_strides_layout(&dst, layouts[l]));
            }
            snprintf(msg, sizeof(msg), "OTS v2 round-trip %d-D layout=%s",
                     (int)ndims[s], layouts[l] == ND_LAYOUT_F ? "F" : "C");
            check(ok, msg);

            oarrss_free(&dst);
            oarrss_free(&src);
        }
    }

    // Corrupt reserved byte (offset 45) and bad ndim (> SSIO_MAX_NDIM) must be rejected.
    {
        oarrss_t src, dst;
        unsigned char* raw;
        size_t n = 0;
        uint32_t bad_ndim = SSIO_MAX_NDIM + 1;

        oarrss_init_empty(&src);
        oarrss_init_empty(&dst);
        oarrss_zeros_nd_to(bases, 3, 3, sh3, ND_LAYOUT_F, 2, &src);
        fill_ss_pattern(&src, 17, 2);
        oarrss_save(path, &src);

        raw = read_raw_file(path, &n);
        check(raw != NULL && n > SSIO_HEADER_BYTES, "OTS v2 corrupt: loaded baseline file");
        if (raw != NULL && n > SSIO_HEADER_BYTES){
            raw[45] = 0x01; // reserved byte must be zero
            write_raw_file(bad_path, raw, n);
            check(oarrss_read(bad_path, &dst) == SSIO_ERR_FORMAT,
                  "OTS v2 corrupt: nonzero reserved byte -> SSIO_ERR_FORMAT");
            oarrss_free(&dst);
            raw[45] = 0x00;

            raw[63] = 0x7F; // last reserved byte
            write_raw_file(bad_path, raw, n);
            check(oarrss_read(bad_path, &dst) == SSIO_ERR_FORMAT,
                  "OTS v2 corrupt: nonzero reserved byte[63] -> SSIO_ERR_FORMAT");
            oarrss_free(&dst);
            raw[63] = 0x00;

            memcpy(raw + 40, &bad_ndim, sizeof(bad_ndim));
            write_raw_file(bad_path, raw, n);
            check(oarrss_read(bad_path, &dst) == SSIO_ERR_FORMAT,
                  "OTS v2 corrupt: ndim > SSIO_MAX_NDIM -> SSIO_ERR_FORMAT");
            oarrss_free(&dst);
        }
        free(raw);
        oarrss_free(&src);
    }

    remove(path);
    remove(bad_path);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -----------------------------------     6. GLOBAL LAYOUTS     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
static void test_global_layouts_nd(void){

    static const bases_t bases[2] = {1, 3};
    static const int64_t sh3[3] = {2, 3, 2};
    oarrss_t a3;
    bases_t nbasis = 3;
    ord_t order = 2;
    ndir_t ndir = 1 + sshelp_ndir_total(nbasis, order);
    uint64_t sz = 12;
    coeff_t* out = (coeff_t*)calloc((size_t)(ndir * sz), sizeof(coeff_t));
    coeff_t* buf2d = (coeff_t*)calloc((size_t)(sz * 4), sizeof(coeff_t));
    int64_t e, m[3];
    int ok = 1;

    oarrss_init_empty(&a3);
    oarrss_zeros_nd_to(bases, 2, 3, sh3, ND_LAYOUT_F, order, &a3);
    fill_ss_pattern(&a3, 13, order);

    // 3-D oarrss_get_all_ims_to writes C-ordered (ndir, *shape).
    oarrss_get_all_ims_to(&a3, nbasis, order, 0, out);
    for (e = 0; ok && e < (int64_t)sz; e++){
        ord_t p;
        multi_from_c(3, sh3, e, m);
        if (!bits_eq(out[e], *ss_at(&a3, m, 0))){
            ok = 0;
        }
        for (p = 1; ok && p <= order; p++){
            ndir_t np = sshelp_ndir_order(oarrss_nbases(&a3), p), j;
            uint64_t lp0 = 1 + sshelp_order_offset(oarrss_nbases(&a3), p);
            uint64_t gp0 = 1 + sshelp_order_offset(nbasis, p);
            for (j = 0; ok && j < np; j++){
                imdir_t gidx = 0;
                if (sshelp_local_to_global(j, p, bases, 2, &gidx) == 0){
                    if (!bits_eq(out[(gp0 + (uint64_t)gidx) * sz + (uint64_t)e],
                                 *ss_at(&a3, m, lp0 + j))){
                        ok = 0;
                    }
                }
            }
        }
    }
    check(ok, "get_all_ims_to: 3-D writes C-ordered (ndir, *shape)");

    // Rank > 2 rejected with OTI_ERR_SHAPE by get_order_im_array_to and add_order_im_array.
    check(oarrss_get_order_im_array_to(1, &a3, 3, buf2d) == OTI_ERR_SHAPE,
          "get_order_im_array_to: rank 3 -> OTI_ERR_SHAPE");
    check(oarrss_add_order_im_array(1, buf2d, 3, &a3) == OTI_ERR_SHAPE,
          "add_order_im_array: rank 3 -> OTI_ERR_SHAPE");

    free(buf2d);
    free(out);
    oarrss_free(&a3);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load(NULL, &g_dhl);

    test_nd_creators();
    test_views_and_guards();
    test_advanced_indexing();
    test_broadcasting();
    test_ots_v2_nd();
    test_global_layouts_nd();

    ssoti_ws_release();
    oti_ws_release();
    dhelp_free(&g_dhl);

    printf("\nSummary: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
