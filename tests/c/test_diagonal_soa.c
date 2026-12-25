// Phase 2 C tests for diagonal semi-sparse SoA arrays (oarrdss_t):
// lifecycle, n-D views/indexing, arithmetic (Paths 0/2, k > 256, k*m >= 512), all elementary
// functions (Phase 0b hybrid branches), matmul/transpose/tensordot/kron, utilities, and
// dense/semisparse diagonal-meta rejection.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _OPENMP
#include <omp.h>
#endif

#include "oti/diagonal.h"
#include "test_matmul_same.h"

static int g_fails = 0;

#define CHECK(cond, msg)                                                                          \
    do {                                                                                          \
        if (!(cond)){                                                                             \
            fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, (msg));                     \
            g_fails++;                                                                            \
        }                                                                                         \
    } while (0)

#define CHECK_CLOSE(a, b, tol, msg)                                                               \
    do {                                                                                          \
        double _da = (double)(a), _db = (double)(b);                                              \
        double _den = fabs(_db) > 1.0 ? fabs(_db) : 1.0;                                          \
        if (!isfinite(_da) || !isfinite(_db) || fabs(_da - _db) > (tol) * _den){                  \
            fprintf(stderr, "FAIL [%s:%d]: %s (got %.17g, exp %.17g, rel %.3e)\n",                \
                    __FILE__, __LINE__, (msg), _da, _db, fabs(_da - _db) / _den);                 \
            g_fails++;                                                                            \
        }                                                                                         \
    } while (0)

static double prng_next(uint64_t* s){
    uint64_t x = *s;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    *s = x;
    return (double)(x * 2685821657736338717ULL >> 11) * (1.0 / 9007199254740992.0);
}

static void fill_rand(oarrdss_t* a, uint64_t* seed, double re_lo, double re_hi, double im_scale,
                      ord_t act){
    bases_t k = oarrdss_nbases(a), u;
    ord_t trc = oarrdss_trc_order(a), p;
    uint64_t sz = oarrdss_size(a), e;
    coeff_t* d = oarrdss_data(a);
    if (act > trc){ act = trc; }
    memset(d, 0, (size_t)a->blocks.shape[0] * (size_t)sz * sizeof(coeff_t));
    for (e = 0; e < sz; e++){
        d[e] = re_lo + (re_hi - re_lo) * prng_next(seed);
    }
    for (p = 1; p <= act; p++){
        for (u = 0; u < k; u++){
            coeff_t* blk = d + oarrdss_block_index(k, p, u) * sz;
            for (e = 0; e < sz; e++){
                blk[e] = im_scale * (2.0 * prng_next(seed) - 1.0);
            }
        }
    }
    oarrdss_set_act_order(a, act);
}

// Compares oarrdss_t against oarrss_t pure directions (same bases, same order, same shape).
static void compare_vs_oarrss(const oarrdss_t* dg, const oarrss_t* ss, double tol, const char* label){
    uint64_t sz = oarrdss_size(dg), e;
    bases_t k = oarrdss_nbases(dg), u;
    ord_t trc = oarrdss_trc_order(dg), p;
    CHECK(sz == oarrss_size(ss), label);
    CHECK(k == oarrss_nbases(ss), label);
    CHECK(trc == oarrss_trc_order(ss), label);
    if (sz != oarrss_size(ss) || k != oarrss_nbases(ss) || trc != oarrss_trc_order(ss)){ return; }

    for (e = 0; e < sz; e++){
        CHECK_CLOSE(oarrdss_data(dg)[e], oarrss_data(ss)[e], tol, label);
    }
    for (p = 1; p <= trc; p++){
        for (u = 0; u < k; u++){
            uint64_t dg_blk = oarrdss_block_index(k, p, u);
            uint64_t ss_blk = 1u + (uint64_t)sshelp_order_offset(k, p)
                              + (sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p) - 1u);
            for (e = 0; e < sz; e++){
                CHECK_CLOSE(oarrdss_data(dg)[dg_blk * sz + e],
                            oarrss_data(ss)[ss_blk * sz + e], tol, label);
            }
        }
    }
}

static void compare_vs_scalar(const oarrdss_t* a, const oarrdss_t* r,
                              int (*fn)(const dssotinum_t*, dssotinum_t*),
                              double tol, const char* label){
    uint64_t sz = oarrdss_size(a), e;
    bases_t k = oarrdss_nbases(a), u;
    ord_t trc = oarrdss_trc_order(a), p;
    for (e = 0; e < sz; e++){
        dssotinum_t sc = dssoti_init(), ref = dssoti_init(), got = dssoti_init();
        int64_t idx[2] = { (int64_t)(e % oarrdss_nrows(a)), (int64_t)(e / oarrdss_nrows(a)) };
        CHECK(oarrdss_get_elem_to(a, 2, idx, &sc) == OTI_OK, label);
        CHECK(oarrdss_get_elem_to(r, 2, idx, &got) == OTI_OK, label);
        CHECK(fn(&sc, &ref) == OTI_OK, label);
        CHECK_CLOSE(got.re, ref.re, tol, label);
        for (p = 1; p <= trc; p++){
            for (u = 0; u < k; u++){
                double gv = (p <= got.act_order && got.p_im != NULL)
                            ? got.p_im[dssoti_im_index(got.nbases, p, u)] : 0.0;
                double rv = (p <= ref.act_order && ref.p_im != NULL)
                            ? ref.p_im[dssoti_im_index(ref.nbases, p, u)] : 0.0;
                CHECK_CLOSE(gv, rv, tol, label);
            }
        }
        dssoti_free(&sc); dssoti_free(&ref); dssoti_free(&got);
    }
}

static void test_lifecycle_and_views(void){
    const bases_t b1[3] = {2, 5, 9};
    const bases_t b2[2] = {1, 7};
    int64_t sh3[3] = {2, 3, 4};
    int64_t sh2[2] = {3, 8};
    int64_t sh0[1] = {0};
    oarrdss_t a = oarrdss_init(), v = oarrdss_init(), c = oarrdss_init();
    nd_index_t idx[3];
    dssotinum_t sc = dssoti_init(), got = dssoti_init();

    // 0-D..3-D creation & C/F layout.
    CHECK(oarrdss_zeros_nd_to(b1, 3, 0, NULL, ND_LAYOUT_F, 3, &a) == OTI_OK, "0-D zeros");
    CHECK(oarrdss_ndim(&a) == 0 && oarrdss_size(&a) == 1, "0-D size");
    CHECK(oarrdss_zeros_nd_to(b1, 3, 3, sh3, ND_LAYOUT_C, 4, &a) == OTI_OK, "3-D C zeros");
    CHECK(oarrdss_ndim(&a) == 3 && oarrdss_size(&a) == 24, "3-D size");
    CHECK(oarrdss_zeros_nd_to(b1, 3, 3, sh3, ND_LAYOUT_F, 4, &a) == OTI_OK, "3-D F zeros");
    {
        uint64_t seed = 101;
        fill_rand(&a, &seed, 1.0, 2.0, 0.2, 4);
    }

    // Add interleaved bases -> in-place Order-Major remap preserves all values.
    CHECK(oarrdss_copy_to(&a, &c) == OTI_OK, "copy before add_bases");
    CHECK(oarrdss_add_bases(b2, 2, &a) == OTI_OK, "add_bases interleaved");
    CHECK(oarrdss_nbases(&a) == 5, "nbases after add_bases");
    CHECK(oarrdss_bases(&a)[0] == 1 && oarrdss_bases(&a)[1] == 2 && oarrdss_bases(&a)[2] == 5
          && oarrdss_bases(&a)[3] == 7 && oarrdss_bases(&a)[4] == 9, "sorted bases");
    {
        int64_t pt[3] = {1, 2, 3};
        CHECK(oarrdss_get_elem_to(&a, 3, pt, &got) == OTI_OK, "get_elem after add_bases");
        CHECK(oarrdss_get_elem_to(&c, 3, pt, &sc) == OTI_OK, "get_elem before add_bases");
        CHECK_CLOSE(got.re, sc.re, 0.0, "re preserved");
        CHECK_CLOSE(dssoti_get_item_base(2, 3, &got), dssoti_get_item_base(2, 3, &sc), 0.0, "b2 preserved");
        CHECK_CLOSE(dssoti_get_item_base(5, 4, &got), dssoti_get_item_base(5, 4, &sc), 0.0, "b5 preserved");
        CHECK_CLOSE(dssoti_get_item_base(9, 2, &got), dssoti_get_item_base(9, 2, &sc), 0.0, "b9 preserved");
        CHECK_CLOSE(dssoti_get_item_base(1, 1, &got), 0.0, 0.0, "new b1 is 0");
        CHECK_CLOSE(dssoti_get_item_base(7, 3, &got), 0.0, 0.0, "new b7 is 0");
    }

    // Grow trc via grow_layout (preserves 3-D shape and appends zero blocks without shuffling).
    CHECK(oarrdss_grow_layout(&a, NULL, 0, 6) == OTI_OK, "grow_layout trc grow");
    CHECK(oarrdss_trc_order(&a) == 6, "trc grown");
    {
        int64_t pt[3] = {1, 2, 3};
        CHECK(oarrdss_get_elem_to(&a, 3, pt, &got) == OTI_OK, "get_elem after reserve");
        CHECK_CLOSE(dssoti_get_item_base(9, 4, &got), dssoti_get_item_base(9, 4, &sc), 0.0, "old ord4 kept");
        CHECK_CLOSE(dssoti_get_item_base(9, 5, &got), 0.0, 0.0, "new ord5 is 0");
    }

    // Retained view pins layout -> grow_layout / reshape_root fail with OTI_ERR_BUSY.
    idx[0].kind = ND_IDX_INT; idx[0].has = 0; idx[0].start = 1; idx[0].stop = 0; idx[0].step = 1; idx[0].arr = NULL;
    idx[1].kind = ND_IDX_SLICE; idx[1].has = 0; idx[1].start = 0; idx[1].stop = 0; idx[1].step = 1; idx[1].arr = NULL;
    idx[2].kind = ND_IDX_SLICE; idx[2].has = 0; idx[2].start = 0; idx[2].stop = 0; idx[2].step = 1; idx[2].arr = NULL;
    CHECK(oarrdss_view_index(&a, 3, idx, &v) == OTI_OK, "view_index");
    CHECK(oarrdss_is_shared(&a) && oarrdss_is_view(&v), "view flags");
    {
        const bases_t b3[1] = {11};
        CHECK(oarrdss_grow_layout(&a, b3, 1, 6) == OTI_ERR_BUSY, "grow_layout BUSY on shared root");
        CHECK(oarrdss_reshape_root(&a, 2, sh2) == OTI_ERR_BUSY, "reshape_root BUSY on shared root");
    }
    oarrdss_free(&v);
    CHECK(!oarrdss_is_shared(&a), "unshared after view free");
    CHECK(oarrdss_reshape_root(&a, 2, sh2) == OTI_OK, "reshape_root succeeds when unshared");

    // View transpose & reshape.
    CHECK(oarrdss_view_transpose(&a, 0, NULL, &v) == OTI_OK, "view_transpose");
    CHECK(oarrdss_nrows(&v) == 8 && oarrdss_ncols(&v) == 3, "transposed shape");
    oarrdss_free(&v);

    // Advanced indexing get & set.
    {
        int64_t ridx_data[3] = {0, 2, 1};
        ndarr_t ridx;
        int64_t rsh[1] = {3};
        oarrdss_t got_arr = oarrdss_init(), val_arr = oarrdss_init();
        nd_init_empty(&ridx);
        CHECK(nd_alloc(NULL, OTI_I64, 1, rsh, ND_LAYOUT_C, 0, &ridx) == OTI_OK, "alloc idx");
        memcpy(ridx.data, ridx_data, sizeof(ridx_data));
        idx[0].kind = ND_IDX_ARRAY; idx[0].has = 0; idx[0].arr = &ridx;
        idx[1].kind = ND_IDX_SLICE; idx[1].has = 0; idx[1].start = 0; idx[1].stop = 0; idx[1].step = 1; idx[1].arr = NULL;
        CHECK(oarrdss_index_get_to(&a, 2, idx, &got_arr) == OTI_OK, "index_get_to adv");
        CHECK(oarrdss_nrows(&got_arr) == 3 && oarrdss_ncols(&got_arr) == 8, "adv get shape");
        CHECK(oarrdss_index_set_r(&a, 2, idx, 42.0) == OTI_OK, "index_set_r adv");
        CHECK_CLOSE(oarrdss_data(&a)[1], 42.0, 0.0, "adv set_r value");
        CHECK(oarrdss_zeros_nd_to(NULL, 0, 1, sh0, ND_LAYOUT_F, 0, &val_arr) == OTI_OK, "empty 1-D");
        oarrdss_free(&got_arr);
        oarrdss_free(&val_arr);
        nd_release(&ridx);
    }

    // Read-only guard.
    {
        oarrdss_t ro = oarrdss_zeros(b1, 3, 2, 2, 2);
        ro.blocks.flags &= ~ND_WRITEABLE;
        CHECK(oarrdss_sum_rO_to(1.0, &ro, &ro) == OTI_ERR_READONLY, "READONLY guard");
        ro.blocks.flags |= ND_WRITEABLE;
        oarrdss_free(&ro);
    }

    dssoti_free(&sc); dssoti_free(&got);
    oarrdss_free(&c); oarrdss_free(&v); oarrdss_free(&a);
}

static void test_arithmetic_and_large_paths(dhelpl_t dhl){
    uint64_t seed = 2025;
    const bases_t ba[3] = {1, 4, 7};
    const bases_t bb[3] = {2, 4, 9};
    oarrdss_t a = oarrdss_zeros(ba, 3, 4, 5, 4);
    oarrdss_t b = oarrdss_zeros(bb, 3, 4, 5, 4);
    oarrdss_t r = oarrdss_init();
    oarrss_t sa = oarrss_init(), sb = oarrss_init(), sr = oarrss_init();

    fill_rand(&a, &seed, 1.5, 3.0, 0.15, 4);
    fill_rand(&b, &seed, 2.0, 4.0, 0.15, 4);
    CHECK(oarrdss_to_oarrss_to(&a, &sa) == OTI_OK, "to_oarrss a");
    CHECK(oarrdss_to_oarrss_to(&b, &sb) == OTI_OK, "to_oarrss b");

    // sum / sub / mul / div over interleaved bases vs oarrss pure directions.
    CHECK(oarrdss_sum_OO_to(&a, &b, &r) == OTI_OK, "sum_OO");
    CHECK(oarrss_sum_OO_to(&sa, &sb, &sr, dhl) == OTI_OK, "ss sum_OO");
    compare_vs_oarrss(&r, &sr, 1e-13, "sum_OO vs oarrss");

    CHECK(oarrdss_sub_OO_to(&a, &b, &r) == OTI_OK, "sub_OO");
    CHECK(oarrss_sub_OO_to(&sa, &sb, &sr, dhl) == OTI_OK, "ss sub_OO");
    compare_vs_oarrss(&r, &sr, 1e-13, "sub_OO vs oarrss");

    CHECK(oarrdss_mul_OO_to(&a, &b, &r) == OTI_OK, "mul_OO");
    CHECK(oarrss_mul_OO_to(&sa, &sb, &sr, dhl) == OTI_OK, "ss mul_OO");
    compare_vs_oarrss(&r, &sr, 1e-13, "mul_OO vs oarrss");

    CHECK(oarrdss_div_OO_to(&a, &b, &r) == OTI_OK, "div_OO");
    CHECK(oarrss_div_OO_to(&sa, &sb, &sr, dhl) == OTI_OK, "ss div_OO");
    compare_vs_oarrss(&r, &sr, 1e-12, "div_OO vs oarrss");

    // Aliasing: r = r * a.
    {
        oarrdss_t ra = oarrdss_copy(&a), ref = oarrdss_init();
        CHECK(oarrdss_mul_OO_to(&a, &a, &ref) == OTI_OK, "mul ref");
        CHECK(oarrdss_mul_OO_to(&ra, &ra, &ra) == OTI_OK, "mul aliased");
        CHECK_CLOSE(oarrdss_data(&ra)[3], oarrdss_data(&ref)[3], 1e-15, "mul aliased re");
        CHECK_CLOSE(oarrdss_data(&ra)[oarrdss_block_index(3, 4, 2) * 20 + 7],
                    oarrdss_data(&ref)[oarrdss_block_index(3, 4, 2) * 20 + 7], 1e-15, "mul aliased im");
        oarrdss_free(&ra); oarrdss_free(&ref);
    }

    // Large k = 300 > 256 (heap pair-list fallback) and k * m >= 512 (basis-outer loop path).
    {
        bases_t big_a[300], big_b[300], i;
        for (i = 0; i < 300; i++){
            big_a[i] = (bases_t)(2 * i + 1);
            big_b[i] = (bases_t)(2 * i + 2);
        }
        big_b[0] = 1; // one shared base
        oarrdss_t A = oarrdss_zeros(big_a, 300, 2, 2, 4);
        oarrdss_t B = oarrdss_zeros(big_b, 300, 2, 2, 4);
        oarrdss_t R = oarrdss_init();
        fill_rand(&A, &seed, 1.0, 2.0, 0.1, 4);
        fill_rand(&B, &seed, 1.0, 2.0, 0.1, 4);
        CHECK(oarrdss_mul_OO_to(&A, &B, &R) == OTI_OK, "mul k=300 disjoint+shared");
        CHECK(oarrdss_nbases(&R) == 599, "union k=599");
        // Verify shared base 1 via scalar oracle on element (0, 0).
        {
            dssotinum_t sa0 = oarrdss_get_item(0, 0, &A);
            dssotinum_t sb0 = oarrdss_get_item(0, 0, &B);
            dssotinum_t sr0 = dssoti_mul_oo(&sa0, &sb0);
            dssotinum_t gr0 = oarrdss_get_item(0, 0, &R);
            CHECK_CLOSE(dssoti_get_item_base(1, 4, &gr0), dssoti_get_item_base(1, 4, &sr0), 1e-13, "k=300 shared");
            CHECK_CLOSE(dssoti_get_item_base(3, 3, &gr0), dssoti_get_item_base(3, 3, &sr0), 1e-13, "k=300 disjA");
            CHECK_CLOSE(dssoti_get_item_base(4, 2, &gr0), dssoti_get_item_base(4, 2, &sr0), 1e-13, "k=300 disjB");
            dssoti_free(&sa0); dssoti_free(&sb0); dssoti_free(&sr0); dssoti_free(&gr0);
        }
        // Path 0 basis-outer loop: k=128, trc=4 -> k*trc = 512 >= 256.
        {
            oarrdss_t C = oarrdss_zeros(big_a, 128, 3, 3, 4);
            oarrdss_t D = oarrdss_zeros(big_a, 128, 3, 3, 4);
            oarrdss_t P = oarrdss_zeros(big_a, 128, 3, 3, 4);
            fill_rand(&C, &seed, 1.0, 2.0, 0.1, 4);
            fill_rand(&D, &seed, 1.0, 2.0, 0.1, 4);
            oarrdss_kernel_mul_acc(oarrdss_data(&C), 0, 4, oarrdss_data(&D), 0, 4,
                                   128, 4, 9, 0, 9, oarrdss_data(&P));
            oarrdss_set_act_order(&P, 4);
            CHECK(oarrdss_mul_OO_to(&C, &D, &R) == OTI_OK, "mul k=128 ref");
            CHECK_CLOSE(oarrdss_data(&P)[oarrdss_block_index(128, 4, 77) * 9 + 4],
                        oarrdss_data(&R)[oarrdss_block_index(128, 4, 77) * 9 + 4], 1e-13, "basis-outer");
            oarrdss_free(&C); oarrdss_free(&D); oarrdss_free(&P);
        }
        oarrdss_free(&A); oarrdss_free(&B); oarrdss_free(&R);
    }

    // Broadcasting: (3, 1) + (1, 4) -> (3, 4).
    {
        oarrdss_t x = oarrdss_zeros(ba, 3, 3, 1, 2);
        oarrdss_t y = oarrdss_zeros(bb, 3, 1, 4, 2);
        fill_rand(&x, &seed, 1.0, 2.0, 0.1, 2);
        fill_rand(&y, &seed, 1.0, 2.0, 0.1, 2);
        CHECK(oarrdss_sum_OO_to(&x, &y, &r) == OTI_OK, "bcast sum");
        CHECK(oarrdss_nrows(&r) == 3 && oarrdss_ncols(&r) == 4, "bcast shape");
        oarrdss_free(&x); oarrdss_free(&y);
    }

    oarrss_free(&sa); oarrss_free(&sb); oarrss_free(&sr);
    oarrdss_free(&a); oarrdss_free(&b); oarrdss_free(&r);
}

static void test_elementary_functions(void){
    uint64_t seed = 777;
    bases_t b16[16], i;
    for (i = 0; i < 16; i++){ b16[i] = (bases_t)(i + 1u); }

    // act==1 with k=4 (<8, Method A) AND k=16 (>=8, Method B)
    // act>=2 with trc=5 and trc=8 (covers both branches of 3-step ODE hybrid rule!)
    {
        bases_t ks[3] = {4, 16, 4};
        ord_t trcs[3] = {5, 5, 8};
        ord_t acts[3] = {1, 1, 4};
        int c;
        for (c = 0; c < 3; c++){
            oarrdss_t a = oarrdss_zeros(b16, ks[c], 2, 3, trcs[c]);
            oarrdss_t r = oarrdss_init(), r2 = oarrdss_init();
            // Positive domain around 1.5 for log/sqrt/cbrt/acosh/pow.
            fill_rand(&a, &seed, 1.3, 1.8, 0.08, acts[c]);
            CHECK(oarrdss_exp_to(&a, &r) == OTI_OK, "exp");
            compare_vs_scalar(&a, &r, dssoti_exp_to, 1e-13, "exp");
            CHECK(oarrdss_log_to(&a, &r) == OTI_OK, "log");
            compare_vs_scalar(&a, &r, dssoti_log_to, 1e-13, "log");
            CHECK(oarrdss_log10_to(&a, &r) == OTI_OK, "log10");
            compare_vs_scalar(&a, &r, dssoti_log10_to, 1e-13, "log10");
            CHECK(oarrdss_sqrt_to(&a, &r) == OTI_OK, "sqrt");
            compare_vs_scalar(&a, &r, dssoti_sqrt_to, 1e-13, "sqrt");
            CHECK(oarrdss_cbrt_to(&a, &r) == OTI_OK, "cbrt");
            compare_vs_scalar(&a, &r, dssoti_cbrt_to, 1e-13, "cbrt");
            CHECK(oarrdss_acosh_to(&a, &r) == OTI_OK, "acosh");
            compare_vs_scalar(&a, &r, dssoti_acosh_to, 1e-12, "acosh");
            CHECK(oarrdss_erf_to(&a, &r) == OTI_OK, "erf");
            compare_vs_scalar(&a, &r, dssoti_erf_to, 1e-12, "erf");

            // Unit-interval domain around 0.2..0.5 for trig/hyperbolic/inv-trig.
            fill_rand(&a, &seed, 0.15, 0.5, 0.06, acts[c]);
            CHECK(oarrdss_sin_to(&a, &r) == OTI_OK, "sin");
            compare_vs_scalar(&a, &r, dssoti_sin_to, 1e-13, "sin");
            CHECK(oarrdss_cos_to(&a, &r) == OTI_OK, "cos");
            compare_vs_scalar(&a, &r, dssoti_cos_to, 1e-13, "cos");
            CHECK(oarrdss_sincos_to(&a, &r, &r2) == OTI_OK, "sincos");
            compare_vs_scalar(&a, &r, dssoti_sin_to, 1e-13, "sincos.sin");
            compare_vs_scalar(&a, &r2, dssoti_cos_to, 1e-13, "sincos.cos");
            CHECK(oarrdss_tan_to(&a, &r) == OTI_OK, "tan");
            compare_vs_scalar(&a, &r, dssoti_tan_to, 1e-12, "tan");
            CHECK(oarrdss_asin_to(&a, &r) == OTI_OK, "asin");
            compare_vs_scalar(&a, &r, dssoti_asin_to, 1e-12, "asin");
            CHECK(oarrdss_acos_to(&a, &r) == OTI_OK, "acos");
            compare_vs_scalar(&a, &r, dssoti_acos_to, 1e-12, "acos");
            CHECK(oarrdss_atan_to(&a, &r) == OTI_OK, "atan");
            compare_vs_scalar(&a, &r, dssoti_atan_to, 1e-13, "atan");
            CHECK(oarrdss_sinh_to(&a, &r) == OTI_OK, "sinh");
            compare_vs_scalar(&a, &r, dssoti_sinh_to, 1e-13, "sinh");
            CHECK(oarrdss_cosh_to(&a, &r) == OTI_OK, "cosh");
            compare_vs_scalar(&a, &r, dssoti_cosh_to, 1e-13, "cosh");
            CHECK(oarrdss_sinhcosh_to(&a, &r, &r2) == OTI_OK, "sinhcosh");
            compare_vs_scalar(&a, &r, dssoti_sinh_to, 1e-13, "sinhcosh.sinh");
            compare_vs_scalar(&a, &r2, dssoti_cosh_to, 1e-13, "sinhcosh.cosh");
            CHECK(oarrdss_tanh_to(&a, &r) == OTI_OK, "tanh");
            compare_vs_scalar(&a, &r, dssoti_tanh_to, 1e-13, "tanh");
            CHECK(oarrdss_asinh_to(&a, &r) == OTI_OK, "asinh");
            compare_vs_scalar(&a, &r, dssoti_asinh_to, 1e-12, "asinh");
            CHECK(oarrdss_atanh_to(&a, &r) == OTI_OK, "atanh");
            compare_vs_scalar(&a, &r, dssoti_atanh_to, 1e-12, "atanh");

            // logb & pow (including non-integer).
            CHECK(oarrdss_logb_to(&a, 2.0, &r) == OTI_OK, "logb");
            CHECK_CLOSE(oarrdss_data(&r)[0], log(oarrdss_data(&a)[0]) / log(2.0), 1e-13, "logb re");
            CHECK(oarrdss_pow_to(&a, 2.5, &r) == OTI_OK, "pow 2.5");
            {
                dssotinum_t sc = oarrdss_get_item(0, 0, &a), gr = oarrdss_get_item(0, 0, &r);
                dssotinum_t rf = dssoti_pow(&sc, 2.5);
                CHECK_CLOSE(gr.re, rf.re, 1e-13, "pow 2.5 re");
                CHECK_CLOSE(dssoti_get_item_base(1, 3, &gr), dssoti_get_item_base(1, 3, &rf), 1e-12, "pow 2.5 o3");
                dssoti_free(&sc); dssoti_free(&gr); dssoti_free(&rf);
            }

            oarrdss_free(&a); oarrdss_free(&r); oarrdss_free(&r2);
        }
    }

    // pow at a0 == 0 with integer exponents 0, 1, 2, 3, 4.
    {
        const bases_t b2[2] = {1, 2};
        oarrdss_t a = oarrdss_zeros(b2, 2, 1, 1, 4), r = oarrdss_init();
        oarrdss_data(&a)[oarrdss_block_index(2, 1, 0)] = 2.0;
        oarrdss_set_act_order(&a, 1);
        CHECK(oarrdss_pow_to(&a, 0.0, &r) == OTI_OK && oarrdss_data(&r)[0] == 1.0, "pow(0+e, 0)");
        CHECK(oarrdss_pow_to(&a, 1.0, &r) == OTI_OK && oarrdss_data(&r)[1] == 2.0, "pow(0+e, 1)");
        CHECK(oarrdss_pow_to(&a, 2.0, &r) == OTI_OK, "pow(0+e, 2)");
        CHECK_CLOSE(oarrdss_data(&r)[oarrdss_block_index(2, 2, 0)], 4.0, 1e-15, "pow(0+2e, 2)");
        CHECK(oarrdss_pow_to(&a, 3.0, &r) == OTI_OK, "pow(0+e, 3)");
        CHECK_CLOSE(oarrdss_data(&r)[oarrdss_block_index(2, 3, 0)], 8.0, 1e-15, "pow(0+2e, 3)");
        CHECK(oarrdss_pow_to(&a, 4.0, &r) == OTI_OK, "pow(0+e, 4)");
        CHECK_CLOSE(oarrdss_data(&r)[oarrdss_block_index(2, 4, 0)], 16.0, 1e-15, "pow(0+2e, 4)");
        oarrdss_free(&a); oarrdss_free(&r);
    }

    // abs at re < 0 and re == 0.
    {
        const bases_t b2[2] = {1, 2};
        oarrdss_t a = oarrdss_zeros(b2, 2, 1, 2, 2), r = oarrdss_init();
        oarrdss_data(&a)[0] = -3.0;
        oarrdss_data(&a)[oarrdss_block_index(2, 1, 0) * 2] = 2.0;
        oarrdss_data(&a)[1] = 0.0;
        oarrdss_data(&a)[oarrdss_block_index(2, 1, 0) * 2 + 1] = -5.0;
        oarrdss_data(&a)[oarrdss_block_index(2, 1, 1) * 2 + 1] = 4.0;
        oarrdss_set_act_order(&a, 1);
        CHECK(oarrdss_abs_to(&a, &r) == OTI_OK, "abs");
        CHECK_CLOSE(oarrdss_data(&r)[0], 3.0, 1e-15, "abs re<0");
        CHECK_CLOSE(oarrdss_data(&r)[oarrdss_block_index(2, 1, 0) * 2], -2.0, 1e-15, "abs re<0 im");
        CHECK_CLOSE(oarrdss_data(&r)[oarrdss_block_index(2, 1, 0) * 2 + 1], 5.0, 1e-15, "abs re==0 b1");
        CHECK_CLOSE(oarrdss_data(&r)[oarrdss_block_index(2, 1, 1) * 2 + 1], 4.0, 1e-15, "abs re==0 b2");
        oarrdss_free(&a); oarrdss_free(&r);
    }
}

static void test_products_and_utils(dhelpl_t dhl){
    uint64_t seed = 31415;
    const bases_t b[3] = {1, 3, 5};
    oarrdss_t A = oarrdss_zeros(b, 3, 3, 4, 3);
    oarrdss_t B = oarrdss_zeros(b, 3, 4, 2, 3);
    oarrdss_t R = oarrdss_init();
    oarrss_t sA = oarrss_init(), sB = oarrss_init(), sR = oarrss_init();

    fill_rand(&A, &seed, -1.0, 2.0, 0.2, 3);
    fill_rand(&B, &seed, -1.0, 2.0, 0.2, 3);
    CHECK(oarrdss_to_oarrss_to(&A, &sA) == OTI_OK, "to_oarrss A");
    CHECK(oarrdss_to_oarrss_to(&B, &sB) == OTI_OK, "to_oarrss B");

    CHECK(oarrdss_matmul_OO_to(&A, &B, &R) == OTI_OK, "matmul 2-D");
    CHECK(oarrss_matmul_OO_to(&sA, &sB, &sR, dhl) == OTI_OK, "ss matmul");
    compare_vs_oarrss(&R, &sR, 1e-13, "matmul vs oarrss");

    // transpose & kron.
    CHECK(oarrdss_transpose_to(&A, &R) == OTI_OK, "transpose");
    CHECK(oarrdss_nrows(&R) == 4 && oarrdss_ncols(&R) == 3, "transpose shape");
    CHECK(oarrdss_kron_to(&A, &B, &R) == OTI_OK, "kron");
    CHECK(oarrdss_nrows(&R) == 12 && oarrdss_ncols(&R) == 8, "kron shape");

    // tensordot matching matmul.
    {
        int32_t aa[1] = {1}, ab[1] = {0};
        oarrdss_t Rmm = oarrdss_init();
        CHECK(oarrdss_matmul_OO_to(&A, &B, &Rmm) == OTI_OK, "matmul ref");
        CHECK(oarrdss_tensordot_to(&A, &B, 1, aa, ab, &R) == OTI_OK, "tensordot");
        CHECK_CLOSE(oarrdss_data(&R)[0], oarrdss_data(&Rmm)[0], 1e-13, "tensordot re");
        CHECK_CLOSE(oarrdss_data(&R)[oarrdss_block_index(3, 3, 2) * 6 + 5],
                    oarrdss_data(&Rmm)[oarrdss_block_index(3, 3, 2) * 6 + 5], 1e-13, "tensordot o3");
        oarrdss_free(&Rmm);
    }

    // extract_im / extract_deriv / trunc_matmul / trunc_sub / dot_product / compact.
    {
        imdir_t g1 = 0;
        dssotinum_t dp = dssoti_init();
        CHECK(dssoti_pure_global_index(3, 1, &g1) == OTI_OK, "pure g1");
        CHECK(oarrdss_extract_im_to(g1, 1, &A, &R) == OTI_OK, "extract_im");
        CHECK(oarrdss_trc_order(&R) == 2, "extract_im trc");
        CHECK_CLOSE(oarrdss_data(&R)[0], oarrdss_data(&A)[oarrdss_block_index(3, 1, 1) * 12], 1e-15, "extract_im re");
        CHECK(oarrdss_extract_deriv_to(g1, 1, &A, &R) == OTI_OK, "extract_deriv");
        CHECK_CLOSE(oarrdss_data(&R)[oarrdss_block_index(3, 1, 1) * 12],
                    2.0 * oarrdss_data(&A)[oarrdss_block_index(3, 2, 1) * 12], 1e-15, "extract_deriv o1");
        CHECK(oarrdss_trunc_matmul_OO_to(1, &A, 2, &B, &R) == OTI_OK, "trunc_matmul");
        CHECK(oarrdss_dot_product_OO_to(&A, &A, &dp) == OTI_OK, "dot_product");
        CHECK(oarrdss_order_max_base(2, &A) == 5, "order_max_base");
        dssoti_free(&dp);
    }

    // moving_average & interp1d.
    {
        oarrdss_t x = oarrdss_zeros(b, 3, 4, 1, 2);
        oarrdss_t y = oarrdss_zeros(b, 3, 4, 1, 2);
        dssotinum_t pt = dssoti_create_r(1.5, 2), out = dssoti_init();
        uint64_t i;
        for (i = 0; i < 4; i++){
            oarrdss_data(&x)[i] = (double)i;
            oarrdss_data(&y)[i] = 2.0 * (double)i + 1.0;
        }
        CHECK(oarrdss_moving_average_to(&x, 3, &R) == OTI_OK, "moving_average");
        CHECK_CLOSE(oarrdss_data(&R)[1], 1.0, 1e-15, "moving_average[1]");
        CHECK(oarrdss_interp1d_o_to(&x, &y, &pt, &out) == OTI_OK, "interp1d_o");
        CHECK_CLOSE(out.re, 4.0, 1e-14, "interp1d_o re");
        dssoti_free(&pt); dssoti_free(&out);
        oarrdss_free(&x); oarrdss_free(&y);
    }

    // Diagonal-meta rejection in full dense & semisparse entry points.
    {
        oarr_t dn_out = oarr_init();
        oarrss_t ss_out = oarrss_init();
        oarr_lu_t lu;
        CHECK(oarr_copy_to(&A, &dn_out) == OTI_ERR_ARGUMENT, "oarr_copy_to rejects diag");
        CHECK(oarr_sum_OO_to(&A, &A, &dn_out, dhl) == OTI_ERR_ARGUMENT, "oarr_sum_OO_to rejects diag");
        CHECK(oarr_lu_factor(&A, &lu) == OTI_ERR_ARGUMENT, "oarr_lu_factor rejects diag");
        CHECK(oarrss_copy_to(&A, &ss_out) == OTI_ERR_ARGUMENT, "oarrss_copy_to rejects diag");
        CHECK(oarrss_sum_OO_to(&A, &A, &ss_out, dhl) == OTI_ERR_ARGUMENT, "oarrss_sum_OO_to rejects diag");
        CHECK(oarrss_lu_factor(&A, &lu) == OTI_ERR_ARGUMENT, "oarrss_lu_factor rejects diag");
        oarr_free(&dn_out);
        oarrss_free(&ss_out);
    }

    oarrss_free(&sA); oarrss_free(&sB); oarrss_free(&sR);
    oarrdss_free(&A); oarrdss_free(&B); oarrdss_free(&R);
}

// Element (i, j) of `a` holds exactly `num`: each of its directions, zero for bases num lacks.
static int elem_is(const oarrdss_t* a, uint64_t i, uint64_t j, const dssotinum_t* num){
    dssotinum_t g = dssoti_init();
    bases_t u, w, found = 0;
    ord_t p;
    int ok = (oarrdss_get_item_to(i, j, a, &g) == OTI_OK && g.re == num->re
              && g.trc_order >= num->act_order);
    for (u = 0; ok && u < g.nbases; u++){
        for (w = 0; w < num->nbases && num->p_bases[w] != g.p_bases[u]; w++){}
        found += (w < num->nbases);
        for (p = 1; p <= g.trc_order; p++){
            double e = (w < num->nbases && p <= num->act_order)
                       ? num->p_im[dssoti_im_index(num->nbases, p, w)] : 0.0;
            ok = ok && (p <= g.act_order ? g.p_im[dssoti_im_index(g.nbases, p, u)] : 0.0) == e;
        }
    }
    dssoti_free(&g);
    return ok && found == num->nbases;
}

static dssotinum_t full_scalar(const bases_t* b, bases_t k, ord_t trc, ord_t act, double re){
    dssotinum_t z = dssoti_create_empty(b, k, trc);
    size_t i;
    z.re = re;
    z.act_order = act;
    for (i = 0; i < (size_t)k * act; i++){ z.p_im[i] = re + 1.0 + (double)i; }
    return z;
}

// Element assignment: same bases, prefix, gap, new bases, lower/higher orders, over a dense element,
// for both metadata kinds, both layouts and both entry points.
static void test_put_elem(void){
    static const bases_t D[4] = {1, 2, 3, 5}, P[2] = {1, 2}, G[2] = {2, 5}, N[2] = {4, 9};
    static const struct { const bases_t* b; bases_t k; ord_t trc, act; const char* name; } C[] = {
        {D, 4, 4, 4, "same bases"}, {D, 4, 4, 1, "lower active order"}, {P, 2, 4, 4, "prefix"},
        {G, 2, 4, 4, "gap"}, {G, 2, 2, 2, "gap, lower order"}, {N, 2, 4, 4, "new bases"},
        {G, 2, 6, 6, "gap, higher order"}, {D, 4, 6, 6, "same bases, higher order"},
        {D, 0, 4, 0, "no bases"}
    };
    int64_t shape[2] = {2, 3};
    size_t c;
    int v;

    for (c = 0; c < sizeof(C) / sizeof(C[0]); c++){
        dssotinum_t z = full_scalar(C[c].b, C[c].k, C[c].trc, C[c].act, 2.0);
        for (v = 0; v < 8; v++){
            int dense = v & 1, layout = (v & 2) ? ND_LAYOUT_C : ND_LAYOUT_F, item = v & 4;
            dssotinum_t old = full_scalar(D, 4, 4, 4, 100.0);
            nd_index_t key[2] = {{0}, {0}};
            oarrdss_t a;
            int st, ok = 1;
            uint64_t i, j;
            char msg[160];

            oarrdss_init_empty(&a);
            st = dense ? oarrd_zeros_nd_to(5, 2, shape, layout, 4, &a)
                       : oarrdss_zeros_nd_to(D, 4, 2, shape, layout, 4, &a);
            for (i = 0; i < 2; i++){
                for (j = 0; j < 3; j++){
                    if (st == OTI_OK){ st = oarrdss_set_item(&old, i, j, &a); }
                }
            }
            key[0].kind = key[1].kind = ND_IDX_INT;
            key[0].start = -1;
            key[1].start = 1;
            if (st == OTI_OK){
                st = item ? oarrdss_set_item(&z, 1, 1, &a) : oarrdss_index_set_o(&a, 2, key, &z);
            }
            snprintf(msg, sizeof(msg), "%s, %s, %s: %s", item ? "set_item" : "index_set_o",
                     dense ? "dense" : "bases", (v & 2) ? "C" : "F", C[c].name);
            CHECK(st == OTI_OK, msg);
            for (i = 0; i < 2 && st == OTI_OK; i++){
                for (j = 0; j < 3; j++){
                    ok = ok && elem_is(&a, i, j, (i == 1 && j == 1) ? &z : &old);
                }
            }
            CHECK(ok, msg);

            key[1].start = 3;
            CHECK(oarrdss_index_set_o(&a, 2, key, &z) == OTI_ERR_INDEX, "index_set_o: out of range");
            key[1].start = 1;
            CHECK(oarrdss_index_set_r(&a, 2, key, 3.0) == OTI_OK, "index_set_r status");
            {
                dssotinum_t r = dssoti_create_r(3.0, 0);
                CHECK(elem_is(&a, 1, 1, &r) && elem_is(&a, 0, 1, &old), "index_set_r clears one element");
                dssoti_free(&r);
            }
            dssoti_free(&old);
            oarrdss_free(&a);
        }
        dssoti_free(&z);
    }

    // dotinum_t entry points: the order grows with the number.
    {
        dotinum_t d = doti_init(), g = doti_init();
        dssotinum_t z = full_scalar(G, 2, 6, 6, 2.0);
        oarrd_t a = oarrd_init();
        CHECK(doti_from_dssoti_to(&z, &d) == OTI_OK, "doti_from_dssoti_to");
        CHECK(oarrd_zeros_nd_to(1, 2, shape, ND_LAYOUT_F, 2, &a) == OTI_OK, "oarrd zeros");
        CHECK(oarrd_set_item(&d, 1, 2, &a) == OTI_OK && elem_is(&a, 1, 2, &z), "oarrd_set_item grows");
        doti_free(&d); doti_free(&g); dssoti_free(&z); oarrdss_free(&a);
    }

    // A base the array does not have and cannot get is an error, not a silent drop; a view and a
    // rank above 2 are rejected; a failed call leaves the element alone.
    {
        dssotinum_t old = full_scalar(P, 2, 2, 2, 7.0), hi = full_scalar(P, 2, 3, 3, 1.0), nob = old;
        oarrdss_t a = oarrdss_zeros(P, 2, 2, 2, 2), v, b3;
        int64_t sh3[3] = {2, 2, 2};
        nd_index_t row = {0};
        double im[6] = {1, 2, 3, 4, 5, 6};

        CHECK(oarrdss_set_item(&old, 0, 0, &a) == OTI_OK, "set_item");
        nob.p_bases = NULL;
        nob.nbases  = 3;
        nob.p_im    = im;
        CHECK(oarrdss_set_item(&nob, 0, 0, &a) == OTI_ERR_ARGUMENT, "missing base is an error");
        CHECK(elem_is(&a, 0, 0, &old), "failed set_item leaves the element unchanged");

        oarrdss_init_empty(&v);
        row.kind = ND_IDX_INT;
        CHECK(oarrdss_view_index(&a, 1, &row, &v) == OTI_OK, "view_index");
        CHECK(oarrdss_set_item(&hi, 0, 0, &v) == OTI_ERR_BUSY, "set_item: growth through a view");
        CHECK(oarrdss_index_set_o(&v, 1, &row, &hi) == OTI_ERR_BUSY, "index_set_o: growth via view");
        CHECK(elem_is(&a, 0, 0, &old), "failed growth leaves the element unchanged");
        oarrdss_free(&v);

        oarrdss_init_empty(&b3);
        CHECK(oarrdss_zeros_nd_to(P, 2, 3, sh3, ND_LAYOUT_F, 2, &b3) == OTI_OK, "3-D zeros");
        CHECK(oarrdss_set_item(&old, 1, 1, &b3) == OTI_ERR_INDEX, "set_item: 3-D is rejected");
        CHECK(oarrdss_set_item_r(1.0, 1, 1, &b3) == OTI_ERR_INDEX, "set_item_r: 3-D is rejected");
        oarrdss_free(&b3); oarrdss_free(&a);
        dssoti_free(&old); dssoti_free(&hi);
    }
}

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BIT-EXACT ELEMENTWISE KERNELS     -------------------------------
// -------------------------------------------------------------------------------------------------------
//
// The general loops and the one-pass kernels (kernels_onepass.c) must give the same bits. Both are
// compared with the scalar references below, which add the terms in the documented order.

#define OP_MAX_ORDER 8

// *******************************************************************************************************
// Product rounded on its own: the volatile store keeps the compiler from fusing it into an FMA.
static double op_mul(double x, double y){
    volatile double r = x * y;
    return r;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Same bits, or both NaN (the sign and payload of a NaN depend on the operand order the compiler picks).
static int op_same(double x, double y){
    return (x != x && y != y) || memcmp(&x, &y, sizeof(x)) == 0;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// r = a * b for one element and one basis; has_a / has_b tell whether each operand has the basis.
static void op_ref_mul(const double* a, int aa, int has_a, const double* b, int ab, int has_b, int trc,
                       double* r){
    int act = (aa + ab < trc) ? aa + ab : trc, p, q;

    r[0] = op_mul(a[0], b[0]);
    for (p = 1; p <= trc; p++){
        r[p] = 0.0;
        if (has_a && has_b){
            int qlo = (p > ab) ? p - ab : 0, qhi = (p < aa) ? p : aa;
            for (q = qlo; p <= act && q <= qhi; q++){
                double t = op_mul(a[q], b[p - q]);
                r[p] = (q == qlo) ? t : r[p] + t;
            }
        } else if (has_a && p <= aa){
            r[p] = op_mul(a[p], b[0]);
        } else if (has_b && p <= ab){
            r[p] = op_mul(a[0], b[p]);
        }
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// r = a / b, with the same conventions as op_ref_mul.
static void op_ref_div(const double* a, int aa, int has_a, const double* b, int ab, int has_b, int trc,
                       double* r){
    int act = (ab > 0) ? trc : aa, p, q;
    volatile double iv = 1.0 / b[0];

    r[0] = op_mul(a[0], iv);
    for (p = 1; p <= trc; p++){
        double acc = (has_a && p <= aa) ? a[p] : 0.0;
        r[p] = 0.0;
        if (p > act || (!has_b && p > aa)){
            continue;
        }
        for (q = 1; has_b && q <= p && q <= ab; q++){
            acc -= op_mul(b[q], r[p - q]);
        }
        r[p] = op_mul(acc, iv);
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Recurrences of the elementary functions for one element and one basis. r[0] (and s[0] for the second
// output) hold the real parts on entry. sc scales log; sgn is -1 for sin / cos, 1 for sinh / cosh.
typedef enum { OP_EXP, OP_LOG, OP_SQRT, OP_SINCOS } op_fn_t;

static void op_ref_fn(op_fn_t fn, const double* a, int act, int trc, double sc, double sgn, double* r,
                      double* s){
    int p, q;
    volatile double iv = (fn == OP_SQRT) ? 0.5 / r[0] : 1.0 / a[0];

    for (p = 1; p <= trc; p++){
        volatile double ip = 1.0 / (double)p;
        double acc = 0.0, acc2 = 0.0;
        double ap = (p <= act) ? a[p] : 0.0;

        for (q = 1; q <= p; q++){
            if (fn == OP_EXP && q <= act){
                double t = op_mul(op_mul((double)q, a[q]), r[p - q]);
                acc = (q == 1) ? t : acc + t;
            } else if (fn == OP_LOG && q < p && p - q <= act){
                acc += op_mul(op_mul((double)q, r[q]), a[p - q]);
            } else if (fn == OP_SQRT && q < p){
                acc += op_mul(r[q], r[p - q]);
            } else if (fn == OP_SINCOS && q <= act){
                acc  += op_mul(op_mul((double)q, a[q]), s[p - q]);
                acc2 += op_mul(op_mul((double)q, a[q]), r[p - q]);
            }
        }
        if (fn == OP_EXP){
            r[p] = op_mul(acc, ip);
        } else if (fn == OP_LOG){
            acc  = op_mul(acc, ip);
            r[p] = op_mul((p <= act) ? ap - acc : -acc, iv);
        } else if (fn == OP_SQRT){
            r[p] = op_mul((p <= act) ? ap - acc : -acc, iv);
        } else {
            r[p] = op_mul(acc, ip);
            s[p] = op_mul(op_mul(sgn, acc2), ip);
        }
    }
    for (p = 1; fn == OP_LOG && p <= trc; p++){
        r[p] = op_mul(r[p], sc);
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Position of a basis in the array, or -1.
static int op_find(const oarrdss_t* a, bases_t base){
    bases_t k = oarrdss_nbases(a), u;
    const bases_t* ub = oarrdss_bases(a);

    for (u = 0; u < k; u++){
        if ((ub != NULL ? ub[u] : (bases_t)(u + 1u)) == base){
            return (int)u;
        }
    }
    return -1;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Coefficients 0..trc of one element and one basis position (-1: the basis is missing).
static void op_load(const oarrdss_t* a, uint64_t e, int u, int trc, double* c){
    uint64_t sz = oarrdss_size(a);
    int p;

    c[0] = oarrdss_data(a)[e];
    for (p = 1; p <= trc; p++){
        c[p] = 0.0;
        if (u >= 0){
            uint64_t blk = oarrdss_block_index(oarrdss_nbases(a), (ord_t)p, (bases_t)u);
            c[p] = oarrdss_data(a)[blk * sz + e];
        }
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compares every coefficient of r = a (op) b with the reference; reports the first difference only.
static void op_check_bin(const oarrdss_t* a, const oarrdss_t* b, const oarrdss_t* r, int is_div,
                         const char* label){
    uint64_t sz = oarrdss_size(r), e;
    bases_t k = oarrdss_nbases(r), u;
    int trc = oarrdss_trc_order(r), p;

    CHECK(sz == oarrdss_size(a) && trc == oarrdss_trc_order(a), label);
    for (u = 0; u < k; u++){
        bases_t base = (oarrdss_bases(r) != NULL) ? oarrdss_bases(r)[u] : (bases_t)(u + 1u);
        int ia = op_find(a, base), ib = op_find(b, base);
        for (e = 0; e < sz; e++){
            double ca[OP_MAX_ORDER + 1], cb[OP_MAX_ORDER + 1], got[OP_MAX_ORDER + 1];
            double ref[OP_MAX_ORDER + 1];
            op_load(a, e, ia, trc, ca);
            op_load(b, e, ib, trc, cb);
            op_load(r, e, (int)u, trc, got);
            (is_div ? op_ref_div : op_ref_mul)(ca, oarrdss_act_order(a), ia >= 0, cb,
                                               oarrdss_act_order(b), ib >= 0, trc, ref);
            for (p = 0; p <= trc; p++){
                if (!op_same(got[p], ref[p])){
                    fprintf(stderr, "FAIL %s: trc=%d act=%d,%d size=%d e=%d u=%d p=%d: %.17g vs %.17g\n",
                            label, trc, (int)oarrdss_act_order(a), (int)oarrdss_act_order(b), (int)sz,
                            (int)e, (int)u, p, got[p], ref[p]);
                    g_fails++;
                    return;
                }
            }
        }
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compares r = fn(a) with the reference. r2 is the cosine when both are requested, or NULL. For fn ==
// OP_SINCOS, want_cos tells that r is the cosine alone; hyp selects sinh / cosh; and s0 / c0 hold the
// real parts of both, computed by the library: a compiler may merge sin(x) and cos(x) into one call that
// rounds differently, so calling them here could differ in the last bit.
static void op_check_fn(op_fn_t fn, const oarrdss_t* a, const oarrdss_t* r, const oarrdss_t* r2,
                        const oarrdss_t* s0, const oarrdss_t* c0, double sc, int want_cos, int hyp,
                        const char* label){
    uint64_t sz = oarrdss_size(a), e;
    bases_t k = oarrdss_nbases(a), u;
    int trc = oarrdss_trc_order(a), p;

    CHECK(oarrdss_size(r) == sz && oarrdss_nbases(r) == k && oarrdss_trc_order(r) == trc, label);
    for (u = 0; u < k; u++){
        for (e = 0; e < sz; e++){
            double ca[OP_MAX_ORDER + 1], g1[OP_MAX_ORDER + 1], g2[OP_MAX_ORDER + 1];
            double f1[OP_MAX_ORDER + 1], f2[OP_MAX_ORDER + 1];
            op_load(a, e, (int)u, trc, ca);
            op_load(r, e, (int)u, trc, g1);
            op_load((r2 != NULL) ? r2 : r, e, (int)u, trc, g2);
            f1[0] = g1[0];
            f2[0] = 0.0;
            if (fn == OP_SINCOS){
                f1[0] = oarrdss_data(s0)[e];
                f2[0] = oarrdss_data(c0)[e];
            }
            op_ref_fn(fn, ca, oarrdss_act_order(a), trc, sc, hyp ? 1.0 : -1.0, f1, f2);
            for (p = 0; p <= trc; p++){
                if (!op_same(g1[p], want_cos ? f2[p] : f1[p]) || (r2 != NULL && !op_same(g2[p], f2[p]))){
                    fprintf(stderr, "FAIL %s: trc=%d act=%d size=%d e=%d u=%d p=%d: %.17g vs %.17g\n",
                            label, trc, (int)oarrdss_act_order(a), (int)sz, (int)e, (int)u, p, g1[p],
                            want_cos ? f2[p] : f1[p]);
                    g_fails++;
                    return;
                }
            }
        }
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Overwrites some coefficients with inf, NaN, -0.0, 0.0, a subnormal and huge values.
static void op_put_special(oarrdss_t* a){
    const double v[7] = { HUGE_VAL, -HUGE_VAL, NAN, -0.0, 0.0, 4e-320, 1e300 };
    uint64_t n = oarrdss_size(a) * (1u + (uint64_t)oarrdss_nbases(a) * oarrdss_act_order(a)), i;

    for (i = 0; i < n; i += 5){
        oarrdss_data(a)[i] = v[(i / 5) % 7];
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void op_check_all_fns(const oarrdss_t* a){
    oarrdss_t r = oarrdss_init(), s = oarrdss_init(), c = oarrdss_init();

    CHECK(oarrdss_exp_to(a, &r) == OTI_OK, "exp");
    op_check_fn(OP_EXP, a, &r, NULL, NULL, NULL, 1.0, 0, 0, "exp bits");
    CHECK(oarrdss_log_to(a, &r) == OTI_OK, "log");
    op_check_fn(OP_LOG, a, &r, NULL, NULL, NULL, 1.0, 0, 0, "log bits");
    CHECK(oarrdss_log10_to(a, &r) == OTI_OK, "log10");
    op_check_fn(OP_LOG, a, &r, NULL, NULL, NULL, 0.4342944819032518276511289, 0, 0, "log10 bits");
    CHECK(oarrdss_logb_to(a, 3.0, &r) == OTI_OK, "logb");
    op_check_fn(OP_LOG, a, &r, NULL, NULL, NULL, 1.0 / log(3.0), 0, 0, "logb bits");
    CHECK(oarrdss_sqrt_to(a, &r) == OTI_OK, "sqrt");
    op_check_fn(OP_SQRT, a, &r, NULL, NULL, NULL, 1.0, 0, 0, "sqrt bits");
    CHECK(oarrdss_sincos_to(a, &s, &c) == OTI_OK, "sincos");
    op_check_fn(OP_SINCOS, a, &s, &c, &s, &c, 1.0, 0, 0, "sincos bits");
    CHECK(oarrdss_sin_to(a, &r) == OTI_OK, "sin");
    op_check_fn(OP_SINCOS, a, &r, NULL, &s, &c, 1.0, 0, 0, "sin bits");
    CHECK(oarrdss_cos_to(a, &r) == OTI_OK, "cos");
    op_check_fn(OP_SINCOS, a, &r, NULL, &s, &c, 1.0, 1, 0, "cos bits");
    CHECK(oarrdss_sinhcosh_to(a, &s, &c) == OTI_OK, "sinhcosh");
    op_check_fn(OP_SINCOS, a, &s, &c, &s, &c, 1.0, 0, 1, "sinhcosh bits");
    CHECK(oarrdss_sinh_to(a, &r) == OTI_OK, "sinh");
    op_check_fn(OP_SINCOS, a, &r, NULL, &s, &c, 1.0, 0, 1, "sinh bits");
    CHECK(oarrdss_cosh_to(a, &r) == OTI_OK, "cosh");
    op_check_fn(OP_SINCOS, a, &r, NULL, &s, &c, 1.0, 1, 1, "cosh bits");

    oarrdss_free(&r);
    oarrdss_free(&s);
    oarrdss_free(&c);
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// a (op) b, a (op) a and the in-place forms.
static void op_check_all_bins(const oarrdss_t* a, const oarrdss_t* b){
    oarrdss_t r = oarrdss_init(), c;

    CHECK(oarrdss_mul_OO_to(a, b, &r) == OTI_OK, "mul");
    op_check_bin(a, b, &r, 0, "mul bits");
    CHECK(oarrdss_div_OO_to(a, b, &r) == OTI_OK, "div");
    op_check_bin(a, b, &r, 1, "div bits");
    CHECK(oarrdss_mul_OO_to(a, a, &r) == OTI_OK, "mul a * a");
    op_check_bin(a, a, &r, 0, "mul a * a bits");
    CHECK(oarrdss_div_OO_to(a, a, &r) == OTI_OK, "div a / a");
    op_check_bin(a, a, &r, 1, "div a / a bits");

    c = oarrdss_copy(a);
    CHECK(oarrdss_mul_OO_to(&c, b, &c) == OTI_OK, "mul in place");
    op_check_bin(a, b, &c, 0, "mul in place bits");
    oarrdss_free(&c);
    c = oarrdss_copy(b);
    CHECK(oarrdss_div_OO_to(a, &c, &c) == OTI_OK, "div in place");
    op_check_bin(a, b, &c, 1, "div in place bits");
    oarrdss_free(&c);
    c = oarrdss_copy(a);
    CHECK(oarrdss_exp_to(&c, &c) == OTI_OK, "exp in place");
    if (oarrdss_act_order(a) != 1){
        op_check_fn(OP_EXP, a, &c, NULL, NULL, NULL, 1.0, 0, 0, "exp in place bits");
    }
    oarrdss_free(&c);
    oarrdss_free(&r);
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_elementwise_bits(void){
    const uint64_t sizes[8] = {1, 7, 16, 127, 128, 129, 1000, 4097};
    const bases_t ba[4] = {1, 2, 4, 7};
    const bases_t bb[3][4] = {{1, 2, 4, 7}, {2, 3, 7, 9}, {3, 5, 6, 8}};  // same, overlapping, disjoint.
    uint64_t seed = 4242;
    int m, is, ib, mode;

    for (m = 1; m <= OP_MAX_ORDER; m++){
        for (is = 0; is < 8; is++){
            for (ib = 0; ib < 3; ib++){
                // Full order, partial order in either operand, real operands, special values.
                for (mode = 0; mode < 6; mode++){
                    ord_t half = (ord_t)((m + 1) / 2);
                    ord_t aa = (ord_t)((mode == 1) ? half : ((mode == 3) ? 0 : m));
                    ord_t ab = (ord_t)((mode == 2) ? half : ((mode == 4) ? 0 : m));
                    oarrdss_t a = oarrdss_zeros(ba, 4, sizes[is], 1, (ord_t)m);
                    oarrdss_t b = oarrdss_zeros(bb[ib], (ib == 1) ? 3 : 4, sizes[is], 1, (ord_t)m);
                    fill_rand(&a, &seed, 0.3, 1.8, 0.7, aa);
                    fill_rand(&b, &seed, 0.5, 2.5, 0.7, ab);
                    if (mode == 5){
                        op_put_special(&a);
                        op_put_special(&b);
                    }
                    op_check_all_bins(&a, &b);
                    // With active order 0 or 1 the functions use Taylor tables, not these recurrences.
                    if (ib == 0 && aa >= 2){
                        op_check_all_fns(&a);
                    }
                    oarrdss_free(&a);
                    oarrdss_free(&b);
                }
            }
        }
    }

    // Diagonal dense operands with a different number of bases.
    for (m = 2; m <= 7; m++){
        const int64_t shape[1] = {130};
        oarrdss_t a = oarrdss_init(), b = oarrdss_init();
        CHECK(oarrd_zeros_nd_to(2, 1, shape, ND_LAYOUT_F, (ord_t)m, &a) == OTI_OK, "dense a");
        CHECK(oarrd_zeros_nd_to(5, 1, shape, ND_LAYOUT_F, (ord_t)m, &b) == OTI_OK, "dense b");
        fill_rand(&a, &seed, 0.3, 1.8, 0.7, (ord_t)m);
        fill_rand(&b, &seed, 0.5, 2.5, 0.7, (ord_t)m);
        op_check_all_bins(&a, &b);
        op_check_all_bins(&b, &a);
        op_check_all_fns(&b);
        oarrdss_free(&a);
        oarrdss_free(&b);
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Large enough for the thread planner to use a team: same bits as the reference for 1, 2 and 8 threads.
static void test_elementwise_threads(void){
    bases_t bases[12], i;
    uint64_t seed = 99;
    int m, t;
#ifdef _OPENMP
    const int teams[3] = {1, 2, 8};
    const int n_teams = 3, saved = omp_get_max_threads();
#else
    const int n_teams = 1;
#endif

    for (i = 0; i < 12; i++){ bases[i] = (bases_t)(2u * i + 1u); }
    for (m = 2; m <= 7; m++){
        oarrdss_t a = oarrdss_zeros(bases, 12, 9001, 1, (ord_t)m);
        oarrdss_t b = oarrdss_zeros(bases, 12, 9001, 1, (ord_t)m);
        fill_rand(&a, &seed, 0.3, 1.8, 0.7, (ord_t)m);
        fill_rand(&b, &seed, 0.5, 2.5, 0.7, (ord_t)m);
        for (t = 0; t < n_teams; t++){
#ifdef _OPENMP
            omp_set_num_threads(teams[t]);
#endif
            op_check_all_bins(&a, &b);
            op_check_all_fns(&a);
        }
        oarrdss_free(&a);
        oarrdss_free(&b);
    }
#ifdef _OPENMP
    omp_set_num_threads(saved);
#endif
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Coefficient (i, j) of block blk, for any strides.
static double* ro_at(const oarrdss_t* a, int64_t blk, int64_t i, int64_t j){
    const int64_t* st = a->blocks.strides;
    return oarrdss_data(a) + blk * st[0] + i * st[1] + j * st[2];
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Calls operation op (0..5: val + a, val - a, a - val, val * a, a / val, -a).
static int ro_call(int op, double val, const oarrdss_t* a, oarrdss_t* r){
    switch (op){
        case 0:  return oarrdss_sum_rO_to(val, a, r);
        case 1:  return oarrdss_sub_rO_to(val, a, r);
        case 2:  return oarrdss_sub_Or_to(a, val, r);
        case 3:  return oarrdss_mul_rO_to(val, a, r);
        case 4:  return oarrdss_div_Or_to(a, val, r);
        default: return oarrdss_neg_to(a, r);
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Expected coefficient of operation op, for the input coefficient x; is_re marks the real block.
static double ro_ref(int op, double val, double x, int is_re){
    volatile double r;
    switch (op){
        case 0:  r = is_re ? x + val : x;  break;
        case 1:  r = is_re ? val - x : -x; break;
        case 2:  r = is_re ? x - val : x;  break;
        case 3:  r = x * val;              break;
        case 4:  r = x / val;              break;
        default: r = -x;                   break;
    }
    return r;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Runs one operation from a into r (r may be a) and compares every coefficient with the reference.
// Blocks above the active order must stay exactly +0. Returns the status of the call.
static int ro_check(int op, double val, const oarrdss_t* a, oarrdss_t* r, const char* label){
    int64_t nb = a->blocks.shape[0], n = a->blocks.shape[1], m = a->blocks.shape[2], b, i, j;
    int64_t active = 1 + (int64_t)oarrdss_nbases(a) * oarrdss_act_order(a), bad = 0;
    ord_t act = oarrdss_act_order(a), trc = oarrdss_trc_order(a);
    int dense = oarrdss_is_dense(a), owned = !oarrdss_is_view(r), st;
    double* x = (double*)malloc((size_t)(nb * n * m + 1) * sizeof(double));

    for (b = 0; b < nb; b++){
        for (j = 0; j < m; j++){
            for (i = 0; i < n; i++){ x[(b * m + j) * n + i] = *ro_at(a, b, i, j); }
        }
    }
    st = ro_call(op, val, a, r);
    if (st == OTI_OK){
        CHECK(r->blocks.ndim == 3 && r->blocks.shape[0] == nb && r->blocks.shape[1] == n
              && r->blocks.shape[2] == m, label);
        CHECK(oarrdss_trc_order(r) == trc && oarrdss_is_dense(r) == dense, label);
        CHECK(!owned || oarrdss_act_order(r) == act, label);
        for (b = 0; b < nb; b++){
            for (j = 0; j < m; j++){
                for (i = 0; i < n; i++){
                    double v = x[(b * m + j) * n + i];
                    double e = (b < active) ? ro_ref(op, val, v, b == 0) : 0.0;
                    bad += !op_same(*ro_at(r, b, i, j), e);
                    bad += (a != r) && !op_same(*ro_at(a, b, i, j), v);
                }
            }
        }
        CHECK(bad == 0, label);
    }
    free(x);
    return st;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Operations with a real number: same bits as the scalar reference for F, C, transposed and strided
// inputs, written to a new array, a used one, a strided view and the input itself.
static void test_real_operand_bits(void){
    const double vals[7] = {2.5, -1.0, 0.0, -0.0, HUGE_VAL, NAN, 1e300};
    const int64_t shapes[5][2] = {{1, 1}, {3, 5}, {17, 8}, {40, 33}, {0, 3}};
    const bases_t labels[3] = {2, 5, 9}, other[4] = {1, 3, 5, 7};
    uint64_t seed = 31;
    int is, m, act, kind, op, layout, iv;

    for (is = 0; is < 5; is++) for (m = 0; m <= 4; m++) for (act = 0; act <= m; act += (m > 2) ? 2 : 1)
    for (kind = 0; kind < 2; kind++) for (layout = 0; layout < 4; layout++){
        // Layouts: F, C, transposed view, every second row of a parent.
        int64_t n = shapes[is][0], c = shapes[is][1];
        int64_t ps[2] = {(layout == 3) ? 2 * n : ((layout == 2) ? c : n), (layout == 2) ? n : c};
        int64_t qs[2] = {2 * n, c};
        int32_t lay = (layout == 1) ? ND_LAYOUT_C : ND_LAYOUT_F;
        for (op = 0; op < 6; op++){
            oarrdss_t p = oarrdss_init(), v = oarrdss_init(), q = oarrdss_init(), w = oarrdss_init();
            oarrdss_t r = oarrdss_init(), u = oarrdss_zeros(other, 4, 2, 3, 2), *a = &p;
            nd_index_t idx[2];
            memset(idx, 0, sizeof(idx));
            idx[0].kind = ND_IDX_SLICE; idx[0].has = ND_HAS_STEP; idx[0].step = 2;
            idx[1].kind = ND_IDX_SLICE; idx[1].step = 1;
            iv = (is + m + act + op) % 7;

            if (kind == 0){
                CHECK(oarrdss_zeros_nd_to(labels, 3, 2, ps, lay, (ord_t)m, &p) == OTI_OK, "zeros");
                CHECK(oarrdss_zeros_nd_to(labels, 3, 2, qs, lay, (ord_t)m, &q) == OTI_OK, "zeros");
            } else {
                CHECK(oarrd_zeros_nd_to(3, 2, ps, lay, (ord_t)m, &p) == OTI_OK, "zeros dense");
                CHECK(oarrd_zeros_nd_to(3, 2, qs, lay, (ord_t)m, &q) == OTI_OK, "zeros dense");
            }
            fill_rand(&p, &seed, -1.5, 1.5, 0.7, (ord_t)act);
            if (op & 1){ op_put_special(&p); }
            if (layout == 2){
                CHECK(oarrdss_view_transpose(&p, 0, NULL, &v) == OTI_OK, "transpose view");
                a = &v;
            } else if (layout == 3){
                CHECK(oarrdss_view_index(&p, 2, idx, &v) == OTI_OK, "strided view");
                a = &v;
            }

            CHECK(ro_check(op, vals[iv], a, &r, "real operand: new result") == OTI_OK, "status new");
            CHECK(ro_check(op, vals[(iv + 1) % 7], a, &r, "real operand: reused result") == OTI_OK, "status reused");
            CHECK(ro_check(op, vals[(iv + 2) % 7], a, &u, "real operand: other layout") == OTI_OK, "status other");
            CHECK(oarrdss_view_index(&q, 2, idx, &w) == OTI_OK, "output view");
            CHECK(ro_check(op, vals[(iv + 3) % 7], a, &w, "real operand: into a view") == OTI_OK, "status view");
            CHECK(ro_check(op, vals[(iv + 4) % 7], a, a, "real operand: in place") == OTI_OK, "status in place");

            oarrdss_free(&w); oarrdss_free(&v); oarrdss_free(&u);
            oarrdss_free(&r); oarrdss_free(&q); oarrdss_free(&p);
        }
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Error codes, overlapping operands and buffer reuse of the operations with a real number.
static void test_real_operand_rules(void){
    const bases_t labels[2] = {1, 4};
    uint64_t seed = 77;
    int op;

    for (op = 0; op < 6; op++){
        oarrdss_t a = oarrdss_zeros(labels, 2, 6, 4, 3), v = oarrdss_init(), r = oarrdss_init();
        const coeff_t* data;
        fill_rand(&a, &seed, 0.5, 1.5, 0.7, 3);

        // In place: a sole owner keeps its buffer.
        data = oarrdss_data(&a);
        CHECK(ro_check(op, 1.25, &a, &a, "in place, sole owner") == OTI_OK, "in place status");
        CHECK(oarrdss_data(&a) == data, "in place keeps the buffer");

        // Another array still refers to the buffer: the result goes to the same memory.
        CHECK(oarrdss_view_transpose(&a, 0, NULL, &v) == OTI_OK, "view");
        CHECK(ro_check(op, 1.25, &a, &a, "in place, shared") == OTI_OK, "shared status");
        CHECK(oarrdss_data(&a) == data && oarrdss_data(&v) == data, "shared buffer kept");
        CHECK(ro_check(op, 1.25, &v, &a, "shape mismatch") == OTI_ERR_SIZE, "shape mismatch status");
        oarrdss_free(&v);

        // The input is a temporary (borrowed) view of the output.
        CHECK(oarrdss_view_matrix(&a, 6, 4, &v) == OTI_OK, "borrowed view");
        CHECK(oarrdss_copy_to(&a, &r) == OTI_OK, "copy");
        CHECK(ro_call(op, 1.25, &r, &r) == OTI_OK && ro_call(op, 1.25, &v, &a) == OTI_OK, "overlap status");
        CHECK(memcmp(oarrdss_data(&a), oarrdss_data(&r), (size_t)(7 * 24) * sizeof(coeff_t)) == 0,
              "overlap result");

        // Read-only results.
        a.blocks.flags &= ~ND_WRITEABLE;
        CHECK(ro_call(op, 1.25, &a, &a) == OTI_ERR_READONLY, "read-only in place");
        CHECK(ro_call(op, 1.25, &r, &a) == OTI_ERR_READONLY, "read-only result");
        CHECK(memcmp(oarrdss_data(&a), oarrdss_data(&r), (size_t)(7 * 24) * sizeof(coeff_t)) == 0,
              "read-only result unchanged");
        a.blocks.flags |= ND_WRITEABLE;

        CHECK(ro_call(op, 1.25, NULL, &r) == OTI_ERR_ARGUMENT, "NULL input");
        CHECK(ro_call(op, 1.25, &r, NULL) == OTI_ERR_ARGUMENT, "NULL result");
        oarrdss_free(&r);
        oarrdss_free(&a);
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Product by the serial path: a stack of one matrix never runs its bases in parallel. The result is
// (1, m, n) in F order, so its blocks compare byte by byte with an (m, n) F-order result.
static int matmul_serial(const oarrdss_t* a, const oarrdss_t* b, oarrdss_t* res){
    int64_t sh[3] = { 1, a->blocks.shape[1], a->blocks.shape[2] };
    oarrdss_t v = oarrdss_init();
    int st = oarrdss_zeros_nd_to(oarrdss_bases(a), oarrdss_nbases(a), 3, sh, ND_LAYOUT_F,
                                 oarrdss_trc_order(a), &v);

    if (st == OTI_OK){
        int64_t nb = a->blocks.shape[0], q, i, j;
        for (q = 0; q < nb; q++){
            for (j = 0; j < sh[2]; j++){
                for (i = 0; i < sh[1]; i++){
                    oarrdss_data(&v)[q * v.blocks.strides[0] + i * v.blocks.strides[2] + j * v.blocks.strides[3]]
                        = oarrdss_data(a)[q * a->blocks.strides[0] + i * a->blocks.strides[1]
                                          + j * a->blocks.strides[2]];
                }
            }
        }
        oarrdss_set_act_order(&v, oarrdss_act_order(a));
        st = oarrdss_matmul_OO_to(&v, b, res);
    }
    oarrdss_free(&v);
    return st;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compares a * b (into a new result, a reused one full of garbage, and a itself) with the serial path.
static void matmul_check(const oarrdss_t* a, const oarrdss_t* b, const char* label){
    oarrdss_t ref = oarrdss_init(), r = oarrdss_init();
    size_t nc, ninner = (size_t)oarrdss_ncols(a), i;

    CHECK(matmul_serial(a, b, &ref) == OTI_OK, label);
    nc = (size_t)ref.blocks.shape[0] * (size_t)oarrdss_size(&ref);

    CHECK(oarrdss_matmul_OO_to(a, b, &r) == OTI_OK, label);
    CHECK(oarrdss_size(&r) == oarrdss_size(&ref) && r.blocks.shape[0] == ref.blocks.shape[0]
          && oarrdss_act_order(&r) == oarrdss_act_order(&ref), label);
    CHECK(matmul_same(oarrdss_data(&r), oarrdss_data(&ref), nc, ninner), label);

    for (i = 0; i < nc; i++){ oarrdss_data(&r)[i] = NAN; }
    CHECK(oarrdss_matmul_OO_to(a, b, &r) == OTI_OK, label);
    CHECK(matmul_same(oarrdss_data(&r), oarrdss_data(&ref), nc, ninner), label);

    CHECK(oarrdss_copy_to(a, &r) == OTI_OK && oarrdss_matmul_OO_to(&r, b, &r) == OTI_OK, label);
    CHECK(matmul_same(oarrdss_data(&r), oarrdss_data(&ref), nc, ninner), label);
    oarrdss_free(&r);
    oarrdss_free(&ref);
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The bases of one matmul may run in parallel (dgoa_mmb_plan): same result as the serial path for every
// thread count (test_matmul_same.h), for sizes on both sides of its limits (with OpenBLAS and with Accelerate).
static void test_matmul_parallel_bases(void){
    static const struct { int64_t m, k_in, n; bases_t k; } S[] = {
        { 8, 8, 8, 24 }, { 16, 17, 16, 24 }, { 33, 40, 29, 9 }, { 64, 64, 64, 5 }, { 90, 70, 1, 16 },
        { 101, 97, 103, 8 }, { 130, 120, 64, 9 }, { 200, 100, 50, 4 }
    };
    static const ord_t ORD[][4] = { { 1, 1, 1, 1 }, { 3, 3, 3, 3 }, { 3, 1, 3, 2 }, { 2, 2, 3, 3 }, { 3, 3, 1, 1 },
                                   { 2, 0, 2, 2 } };
    static const int TH[] = { 1, 2, 8 };
    bases_t b1[24], b2[24], b3[24];
    uint64_t seed = 20261223;
    size_t is, io, it;
    int u, set;

    for (u = 0; u < 24; u++){
        b1[u] = (bases_t)(2 * u + 1);
        b2[u] = (bases_t)(3 * u + 1);       // some bases in common with b1
        b3[u] = (bases_t)(2 * u + 2);       // none in common
    }
    for (is = 0; is < sizeof(S) / sizeof(S[0]); is++){
        for (io = 0; io < sizeof(ORD) / sizeof(ORD[0]); io++){
            for (set = 0; set < 3; set++){
                const bases_t* bb = (set == 0) ? b1 : ((set == 1) ? b2 : b3);
                oarrdss_t a = oarrdss_zeros(b1, S[is].k, S[is].m, S[is].k_in, ORD[io][0]);
                // Different bases also come in a different number.
                oarrdss_t b = oarrdss_zeros(bb, (set == 0) ? S[is].k : (bases_t)(S[is].k - 1), S[is].k_in, S[is].n, ORD[io][2]);
                char label[128];

                fill_rand(&a, &seed, -1.0, 1.0, 1.0, ORD[io][1]);
                fill_rand(&b, &seed, -1.0, 1.0, 1.0, ORD[io][3]);
                oarrdss_data(&a)[1] = -0.0;
                for (it = 0; it < sizeof(TH) / sizeof(TH[0]); it++){
#ifdef _OPENMP
                    omp_set_num_threads(TH[it]);
#endif
                    snprintf(label, sizeof(label), "matmul bases %dx%dx%d k=%d orders %d bases %d threads %d",
                             (int)S[is].m, (int)S[is].k_in, (int)S[is].n, (int)S[is].k, (int)io, set, TH[it]);
                    matmul_check(&a, &b, label);
                }
                oarrdss_free(&b);
                oarrdss_free(&a);
            }
        }
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Inner dimension above 512, where OpenBLAS rounds differently with 1 and with several threads: the blocks
// of a product with 16 bases are those of products with one basis, which never run in parallel
// (test_matmul_same.h).
static void test_matmul_large_inner(int IN){
    enum { M = 40, N = 36, K = 16, P = 2 };
    oarrdss_t a, b, a1, b1, r = oarrdss_init(), r1 = oarrdss_init();
    bases_t lab[K];
    uint64_t seed = 77;
    size_t sa = (size_t)(M * IN), sb = (size_t)(IN * N), sr = M * N;
    int u, p;

    for (u = 0; u < K; u++){ lab[u] = (bases_t)(u + 1); }
#ifdef _OPENMP
    omp_set_num_threads(8);
#endif
    a = oarrdss_zeros(lab, K, M, IN, P);
    b = oarrdss_zeros(lab, K, IN, N, P);
    fill_rand(&a, &seed, -1.0, 1.0, 1.0, P);
    fill_rand(&b, &seed, -1.0, 1.0, 1.0, P);
    CHECK(oarrdss_matmul_OO_to(&a, &b, &r) == OTI_OK, "large inner product");

    for (u = 0; u < K; u++){
        a1 = oarrdss_zeros(&lab[u], 1, M, IN, P);
        b1 = oarrdss_zeros(&lab[u], 1, IN, N, P);
        for (p = 0; p <= P; p++){
            size_t q = (p == 0) ? 0 : (size_t)oarrdss_block_index(K, (ord_t)p, (bases_t)u);
            memcpy(oarrdss_data(&a1) + (size_t)p * sa, oarrdss_data(&a) + q * sa, sa * sizeof(coeff_t));
            memcpy(oarrdss_data(&b1) + (size_t)p * sb, oarrdss_data(&b) + q * sb, sb * sizeof(coeff_t));
        }
        oarrdss_set_act_order(&a1, P);
        oarrdss_set_act_order(&b1, P);
        CHECK(oarrdss_matmul_OO_to(&a1, &b1, &r1) == OTI_OK, "large inner product, one basis");
        for (p = 0; p <= P; p++){
            size_t q = (p == 0) ? 0 : (size_t)oarrdss_block_index(K, (ord_t)p, (bases_t)u);
            CHECK(matmul_same(oarrdss_data(&r1) + (size_t)p * sr, oarrdss_data(&r) + q * sr, sr, (size_t)IN),
                  "large inner product: same result");
        }
        oarrdss_free(&b1);
        oarrdss_free(&a1);
    }
    oarrdss_free(&r1);
    oarrdss_free(&r);
    oarrdss_free(&b);
    oarrdss_free(&a);
}
// -------------------------------------------------------------------------------------------------------


int main(void){
    dhelpl_t dhl;
    dhelp_load("", &dhl);
    test_lifecycle_and_views();
    test_put_elem();
    test_arithmetic_and_large_paths(dhl);
    test_elementary_functions();
    test_elementwise_bits();
    test_elementwise_threads();
    test_real_operand_bits();
    test_real_operand_rules();
    test_products_and_utils(dhl);
    test_matmul_parallel_bases();
    test_matmul_large_inner(513);
    test_matmul_large_inner(700);
    dhelp_free(&dhl);

    if (g_fails == 0){
        printf("PASS: test_diagonal_soa\n");
        return 0;
    }
    fprintf(stderr, "FAIL: test_diagonal_soa (%d failures)\n", g_fails);
    return 1;
}
