// Phase 2 C tests for diagonal semi-sparse SoA Tier-1 linear algebra:
// lu_factor/lu_solve (batched dgetrs), solve (2-D & stacked), inv (2-D & stacked),
// det_ex (OARR_DET_ERROR n=0..6 + OARR_DET_EXACT Bird's algorithm + extreme scaling), det_nd.

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oti/diagonal.h"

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

static void fill_diagdom(oarrdss_t* a, uint64_t* seed, double im_scale, ord_t act){
    uint64_t m = oarrdss_nrows(a), n = oarrdss_ncols(a), i, j, sz = m * n;
    bases_t k = oarrdss_nbases(a), u;
    ord_t p;
    coeff_t* d = oarrdss_data(a);
    memset(d, 0, (size_t)a->blocks.shape[0] * (size_t)sz * sizeof(coeff_t));
    for (j = 0; j < n; j++){
        for (i = 0; i < m; i++){
            d[i + j * m] = (2.0 * prng_next(seed) - 1.0) + ((i == j) ? (double)(m + 2) : 0.0);
        }
    }
    for (p = 1; p <= act; p++){
        for (u = 0; u < k; u++){
            coeff_t* blk = d + oarrdss_block_index(k, p, u) * sz;
            for (i = 0; i < sz; i++){
                blk[i] = im_scale * (2.0 * prng_next(seed) - 1.0);
            }
        }
    }
    oarrdss_set_act_order(a, act);
}

static void compare_vs_oarrss(const oarrdss_t* dg, const oarrss_t* ss, double tol, const char* label){
    uint64_t sz = oarrdss_size(dg), e;
    bases_t k = oarrdss_nbases(dg), u;
    ord_t trc = oarrdss_trc_order(dg), p;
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

static void test_solve_and_inv(dhelpl_t dhl){
    uint64_t seed = 4242;
    const bases_t ba[4] = {1, 3, 6, 8};
    const bases_t bb[3] = {2, 3, 8};
    oarrdss_t A = oarrdss_zeros(ba, 4, 5, 5, 4);
    oarrdss_t B = oarrdss_zeros(bb, 3, 5, 3, 4);
    oarrdss_t X = oarrdss_init(), I = oarrdss_init(), P = oarrdss_init();
    oarrss_t sA = oarrss_init(), sB = oarrss_init(), sX = oarrss_init(), sI = oarrss_init();
    oarrdss_lu_t lu;

    fill_diagdom(&A, &seed, 0.12, 4);
    fill_diagdom(&B, &seed, 0.10, 4);
    {
        uint64_t i;
        for (i = 0; i < 15; i++){
            oarrdss_data(&B)[i] = 2.0 * prng_next(&seed) - 1.0;
        }
    }

    CHECK(oarrdss_to_oarrss_to(&A, &sA) == OTI_OK, "to_oarrss A");
    CHECK(oarrdss_to_oarrss_to(&B, &sB) == OTI_OK, "to_oarrss B");

    // 2-D solve & LU solve.
    CHECK(oarrdss_lu_factor(&A, &lu) == OTI_OK, "lu_factor");
    CHECK(oarrdss_lu_solve(&lu, &B, &X) == OTI_OK, "lu_solve");
    CHECK(oarrss_solve_to(&sA, &sB, &sX, dhl) == OTI_OK, "ss solve");
    compare_vs_oarrss(&X, &sX, 1e-12, "lu_solve vs oarrss");
    oarrdss_lu_free(&lu);

    // 1-D RHS solve.
    {
        int64_t vsh[1] = {5};
        oarrdss_t bv = oarrdss_init(), xv = oarrdss_init(), res = oarrdss_init();
        CHECK(oarrdss_zeros_nd_to(bb, 3, 1, vsh, ND_LAYOUT_F, 4, &bv) == OTI_OK, "1-D b");
        oarrdss_data(&bv)[0] = 1.0; oarrdss_data(&bv)[2] = -2.0;
        CHECK(oarrdss_solve_to(&A, &bv, &xv) == OTI_OK, "solve 1-D");
        CHECK(oarrdss_ndim(&xv) == 1 && oarrdss_shape(&xv, 0) == 5, "solve 1-D shape");
        CHECK(oarrdss_matmul_OO_to(&A, &xv, &res) == OTI_OK, "A * xv");
        CHECK_CLOSE(oarrdss_data(&res)[0], 1.0, 1e-12, "A*xv[0]");
        CHECK_CLOSE(oarrdss_data(&res)[2], -2.0, 1e-12, "A*xv[2]");
        oarrdss_free(&bv); oarrdss_free(&xv); oarrdss_free(&res);
    }

    // inv & A * A^-1 == I.
    CHECK(oarrdss_inv_to(&A, &I) == OTI_OK, "inv");
    CHECK(oarrss_inv_to(&sA, &sI, dhl) == OTI_OK, "ss inv");
    compare_vs_oarrss(&I, &sI, 1e-12, "inv vs oarrss");
    CHECK(oarrdss_matmul_OO_to(&A, &I, &P) == OTI_OK, "A * inv");
    {
        uint64_t r, c, sz = 25;
        for (c = 0; c < 5; c++){
            for (r = 0; r < 5; r++){
                CHECK_CLOSE(oarrdss_data(&P)[r + c * 5], (r == c) ? 1.0 : 0.0, 1e-12, "A*inv re");
            }
        }
        for (c = 1; c < (uint64_t)P.blocks.shape[0]; c++){
            for (r = 0; r < sz; r++){
                CHECK_CLOSE(oarrdss_data(&P)[c * sz + r], 0.0, 1e-12, "A*inv im==0");
            }
        }
    }

    // Singular matrix leaves destination untouched and returns info > 0.
    {
        oarrdss_t S = oarrdss_zeros(ba, 4, 3, 3, 2);
        oarrdss_t dst = oarrdss_eye(3, 2);
        oarrdss_data(&dst)[0] = 7.0;
        CHECK(oarrdss_inv_to(&S, &dst) > 0, "singular inv info > 0");
        CHECK_CLOSE(oarrdss_data(&dst)[0], 7.0, 0.0, "singular preserves dst");
        oarrdss_free(&S); oarrdss_free(&dst);
    }

    // Stacked solve & inv (2, 3, 3).
    {
        int64_t sh3[3] = {2, 3, 3};
        oarrdss_t Ks = oarrdss_init(), Is = oarrdss_init(), Ps = oarrdss_init();
        CHECK(oarrdss_zeros_nd_to(ba, 4, 3, sh3, ND_LAYOUT_F, 3, &Ks) == OTI_OK, "stacked K");
        {
            uint64_t b0, i, j;
            for (b0 = 0; b0 < 2; b0++){
                for (j = 0; j < 3; j++){
                    for (i = 0; i < 3; i++){
                        oarrdss_data(&Ks)[b0 + (i + j * 3) * 2] = (i == j) ? (5.0 + b0) : 0.3;
                    }
                }
                oarrdss_data(&Ks)[oarrdss_block_index(4, 1, 0) * 18 + b0] = 0.2;
            }
            oarrdss_set_act_order(&Ks, 1);
        }
        CHECK(oarrdss_inv_to(&Ks, &Is) == OTI_OK, "stacked inv");
        CHECK(oarrdss_matmul_OO_to(&Ks, &Is, &Ps) == OTI_OK, "stacked K * inv");
        CHECK_CLOSE(oarrdss_data(&Ps)[0], 1.0, 1e-12, "stacked I[0,0,0]");
        CHECK_CLOSE(oarrdss_data(&Ps)[1], 1.0, 1e-12, "stacked I[1,0,0]");
        oarrdss_free(&Ks); oarrdss_free(&Is); oarrdss_free(&Ps);
    }

    oarrss_free(&sA); oarrss_free(&sB); oarrss_free(&sX); oarrss_free(&sI);
    oarrdss_free(&A); oarrdss_free(&B); oarrdss_free(&X); oarrdss_free(&I); oarrdss_free(&P);
}

static void test_determinants(dhelpl_t dhl){
    uint64_t seed = 9001;
    const bases_t b[3] = {1, 2, 4};
    uint64_t ns[6] = {0, 1, 2, 3, 4, 6};
    int t;

    for (t = 0; t < 6; t++){
        uint64_t n = ns[t];
        oarrdss_t A = oarrdss_zeros(b, 3, n, n, 4);
        oarrss_t sA = oarrss_init();
        dssotinum_t de = dssoti_init(), db = dssoti_init();
        ssotinum_t sr = ssoti_init();
        if (n > 0){ fill_diagdom(&A, &seed, 0.1, 4); }
        CHECK(oarrdss_det_ex_to(&A, OARR_DET_ERROR, &de) == OTI_OK, "det ERROR");
        CHECK(oarrdss_det_ex_to(&A, OARR_DET_EXACT, &db) == OTI_OK, "det EXACT");
        CHECK_CLOSE(de.re, db.re, 1e-11, "det ERROR vs EXACT re");
        if (n > 0){
            bases_t u; ord_t p;
            CHECK(oarrdss_to_oarrss_to(&A, &sA) == OTI_OK, "to_oarrss det");
            CHECK(oarrss_det_ex_to(&sA, OARR_DET_ERROR, &sr, dhl) == OTI_OK, "ss det");
            CHECK_CLOSE(de.re, sr.re, 1e-11, "det vs oarrss re");
            for (p = 1; p <= 4; p++){
                for (u = 0; u < 3; u++){
                    uint64_t idx = (uint64_t)sshelp_order_offset(3, p)
                                   + (sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p) - 1u);
                    CHECK_CLOSE(de.p_im[dssoti_im_index(3, p, u)], sr.p_im[idx], 1e-10, "det vs oarrss im");
                    CHECK_CLOSE(db.p_im[dssoti_im_index(3, p, u)], de.p_im[dssoti_im_index(3, p, u)], 1e-10, "bird vs lu");
                }
            }
        }
        ssoti_free(&sr); dssoti_free(&de); dssoti_free(&db);
        oarrss_free(&sA); oarrdss_free(&A);
    }

    // Extreme scaling: diag(1e200, 1e200, 1e-200, 1e-200) -> det = 1.0.
    {
        oarrdss_t D = oarrdss_zeros(b, 3, 4, 4, 2);
        dssotinum_t de = dssoti_init(), db = dssoti_init();
        oarrdss_data(&D)[0]  = 1e200;
        oarrdss_data(&D)[5]  = 1e200;
        oarrdss_data(&D)[10] = 1e-200;
        oarrdss_data(&D)[15] = 1e-200;
        CHECK(oarrdss_det_ex_to(&D, OARR_DET_ERROR, &de) == OTI_OK, "det extreme LU");
        CHECK_CLOSE(de.re, 1.0, 1e-13, "det extreme LU == 1");
        CHECK(oarrdss_det_ex_to(&D, OARR_DET_EXACT, &db) == OTI_OK, "det extreme Bird");
        CHECK_CLOSE(db.re, 1.0, 1e-13, "det extreme Bird == 1");
        dssoti_free(&de); dssoti_free(&db); oarrdss_free(&D);
    }

    // Singular real part: OARR_DET_ERROR returns info > 0; OARR_DET_EXACT succeeds.
    {
        oarrdss_t S = oarrdss_zeros(b, 3, 3, 3, 3);
        dssotinum_t d = dssoti_init();
        oarrdss_data(&S)[0] = 1.0;
        oarrdss_data(&S)[oarrdss_block_index(3, 1, 0) * 9 + 4] = 2.0;
        oarrdss_data(&S)[oarrdss_block_index(3, 1, 0) * 9 + 8] = 3.0;
        oarrdss_set_act_order(&S, 1);
        CHECK(oarrdss_det_ex_to(&S, OARR_DET_ERROR, &d) > 0, "singular det ERROR");
        CHECK(oarrdss_det_ex_to(&S, OARR_DET_EXACT, &d) == OTI_OK, "singular det EXACT");
        CHECK_CLOSE(d.re, 0.0, 1e-15, "singular det re == 0");
        CHECK_CLOSE(dssoti_get_item_base(1, 2, &d), 6.0, 1e-14, "singular det e1^2 == 6");
        dssoti_free(&d); oarrdss_free(&S);
    }

    // det_nd atomicity: batch of 2 where matrix 1 is singular leaves res untouched.
    {
        int64_t sh3[3] = {2, 2, 2};
        oarrdss_t S = oarrdss_init(), res = oarrdss_eye(2, 2);
        CHECK(oarrdss_zeros_nd_to(b, 3, 3, sh3, ND_LAYOUT_F, 2, &S) == OTI_OK, "det_nd S");
        oarrdss_data(&S)[0] = 1.0; oarrdss_data(&S)[6] = 1.0; // matrix 0 = I, matrix 1 = 0
        oarrdss_data(&res)[0] = 99.0;
        CHECK(oarrdss_det_nd_to(&S, OARR_DET_ERROR, &res) > 0, "det_nd fails on singular");
        CHECK_CLOSE(oarrdss_data(&res)[0], 99.0, 0.0, "det_nd atomic");
        oarrdss_free(&S); oarrdss_free(&res);
    }
}

int main(void){
    dhelpl_t dhl;
    dhelp_load("", &dhl);
    test_solve_and_inv(dhl);
    test_determinants(dhl);
    dhelp_free(&dhl);

    if (g_fails == 0){
        printf("PASS: test_diagonal_linalg\n");
        return 0;
    }
    fprintf(stderr, "FAIL: test_diagonal_linalg (%d failures)\n", g_fails);
    return 1;
}
