// Phase 2 C tests for diagonal semi-sparse SoA Tier-2 linear algebra (2025_IJNME.pdf):
// eigh, geigh (full & subset_idx), qr (square/tall/wide), lstsq (1-D/2-D, tall/wide),
// svd (compute_uv=0/1, tall/wide), cross-checked against oarrss pure directions.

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

static void fill_sym(oarrdss_t* a, uint64_t* seed, double shift, double im_scale, ord_t act){
    uint64_t n = oarrdss_nrows(a), i, j, sz = n * n;
    bases_t k = oarrdss_nbases(a), u;
    ord_t p;
    coeff_t* d = oarrdss_data(a);
    memset(d, 0, (size_t)a->blocks.shape[0] * (size_t)sz * sizeof(coeff_t));
    for (j = 0; j < n; j++){
        for (i = j; i < n; i++){
            double v = (i == j) ? (shift + (double)(i + 1) * 1.3) : (0.3 * (2.0 * prng_next(seed) - 1.0));
            d[i + j * n] = v;
            d[j + i * n] = v;
        }
    }
    for (p = 1; p <= act; p++){
        for (u = 0; u < k; u++){
            coeff_t* blk = d + oarrdss_block_index(k, p, u) * sz;
            for (j = 0; j < n; j++){
                for (i = j; i < n; i++){
                    double v = im_scale * (2.0 * prng_next(seed) - 1.0);
                    blk[i + j * n] = v;
                    blk[j + i * n] = v;
                }
            }
        }
    }
    oarrdss_set_act_order(a, act);
}

static void fill_rect(oarrdss_t* a, uint64_t* seed, double im_scale, ord_t act){
    uint64_t m = oarrdss_nrows(a), n = oarrdss_ncols(a), i, j, sz = m * n;
    bases_t k = oarrdss_nbases(a), u;
    ord_t p;
    coeff_t* d = oarrdss_data(a);
    memset(d, 0, (size_t)a->blocks.shape[0] * (size_t)sz * sizeof(coeff_t));
    for (j = 0; j < n; j++){
        for (i = 0; i < m; i++){
            d[i + j * m] = (2.0 * prng_next(seed) - 1.0) + ((i == j) ? 4.0 : 0.0);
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

static void check_zero_arr(const oarrdss_t* a, double tol, const char* label){
    uint64_t i, tot = (uint64_t)a->blocks.shape[0] * oarrdss_size(a);
    for (i = 0; i < tot; i++){
        CHECK_CLOSE(oarrdss_data(a)[i], 0.0, tol, label);
    }
}

static void test_eigh_and_geigh(dhelpl_t dhl){
    uint64_t seed = 12345;
    const bases_t b[3] = {1, 3, 5};
    oarrdss_t K = oarrdss_zeros(b, 3, 4, 4, 3);
    oarrdss_t M = oarrdss_zeros(b, 3, 4, 4, 3);
    oarrdss_t w = oarrdss_init(), V = oarrdss_init();
    oarrss_t sK = oarrss_init(), sM = oarrss_init(), sw = oarrss_init(), sV = oarrss_init();

    fill_sym(&K, &seed, 3.0, 0.08, 3);
    fill_sym(&M, &seed, 5.0, 0.05, 3);
    CHECK(oarrdss_to_oarrss_to(&K, &sK) == OTI_OK, "to_oarrss K");
    CHECK(oarrdss_to_oarrss_to(&M, &sM) == OTI_OK, "to_oarrss M");

    CHECK(oarrdss_eigh_to(&K, 1, 0, -1.0, &w, &V) == OTI_OK, "eigh");
    CHECK(oarrss_eigh_to(&sK, 1, 0, -1.0, &sw, &sV, dhl) == OTI_OK, "ss eigh");
    compare_vs_oarrss(&w, &sw, 1e-11, "eigh w vs oarrss");
    compare_vs_oarrss(&V, &sV, 1e-11, "eigh V vs oarrss");

    // eigvals_only == 1.
    CHECK(oarrdss_eigh_to(&K, 1, 1, -1.0, &w, NULL) == OTI_OK, "eigh eigvals_only");
    compare_vs_oarrss(&w, &sw, 1e-11, "eigh eigvals_only vs oarrss");

    // geigh full & subset_idx.
    CHECK(oarrdss_geigh_to(&K, &M, 1, NULL, 0, 0, -1.0, &w, &V) == OTI_OK, "geigh full");
    CHECK(oarrss_geigh_to(&sK, &sM, 1, NULL, 0, 0, -1.0, &sw, &sV, dhl) == OTI_OK, "ss geigh full");
    compare_vs_oarrss(&w, &sw, 1e-11, "geigh w vs oarrss");
    compare_vs_oarrss(&V, &sV, 1e-11, "geigh V vs oarrss");

    {
        int64_t sub[2] = {0, 2};
        oarrdss_t ws = oarrdss_init(), Vs = oarrdss_init();
        oarrss_t sws = oarrss_init(), sVs = oarrss_init();
        CHECK(oarrdss_geigh_to(&K, &M, 1, sub, 2, 0, -1.0, &ws, &Vs) == OTI_OK, "geigh subset");
        CHECK(oarrss_geigh_to(&sK, &sM, 1, sub, 2, 0, -1.0, &sws, &sVs, dhl) == OTI_OK, "ss geigh subset");
        compare_vs_oarrss(&ws, &sws, 1e-11, "geigh subset w");
        compare_vs_oarrss(&Vs, &sVs, 1e-11, "geigh subset V");
        oarrdss_free(&ws); oarrdss_free(&Vs);
        oarrss_free(&sws); oarrss_free(&sVs);
    }

    // Repeated eigenvalue returns positive info.
    {
        oarrdss_t D = oarrdss_eye(3, 2);
        oarrdss_add_bases(b, 1, &D);
        oarrdss_data(&D)[oarrdss_block_index(1, 1, 0) * 9] = 0.1;
        oarrdss_set_act_order(&D, 1);
        CHECK(oarrdss_eigh_to(&D, 1, 0, -1.0, &w, &V) > 0, "eigh repeated eigval");
        oarrdss_free(&D);
    }

    oarrss_free(&sK); oarrss_free(&sM); oarrss_free(&sw); oarrss_free(&sV);
    oarrdss_free(&K); oarrdss_free(&M); oarrdss_free(&w); oarrdss_free(&V);
}

static void test_qr_lstsq_svd(dhelpl_t dhl){
    uint64_t seed = 54321;
    const bases_t b[3] = {1, 2, 4};
    uint64_t shapes[3][2] = {{4, 4}, {5, 3}, {3, 5}};
    int c;

    for (c = 0; c < 3; c++){
        uint64_t m = shapes[c][0], n = shapes[c][1];
        oarrdss_t A = oarrdss_zeros(b, 3, m, n, 3);
        oarrdss_t Q = oarrdss_init(), R = oarrdss_init(), QR = oarrdss_init(), diff = oarrdss_init();
        oarrdss_t U = oarrdss_init(), s = oarrdss_init(), Vt = oarrdss_init();
        oarrss_t sA = oarrss_init(), sQ = oarrss_init(), sR = oarrss_init();
        oarrss_t sU = oarrss_init(), ss = oarrss_init(), sVt = oarrss_init();

        fill_rect(&A, &seed, 0.08, 3);
        CHECK(oarrdss_to_oarrss_to(&A, &sA) == OTI_OK, "to_oarrss A");

        // QR.
        CHECK(oarrdss_qr_to(&A, -1.0, &Q, &R) == OTI_OK, "qr");
        CHECK(oarrss_qr_to(&sA, -1.0, &sQ, &sR, dhl) == OTI_OK, "ss qr");
        compare_vs_oarrss(&Q, &sQ, 1e-11, "qr Q vs oarrss");
        compare_vs_oarrss(&R, &sR, 1e-11, "qr R vs oarrss");
        CHECK(oarrdss_matmul_OO_to(&Q, &R, &QR) == OTI_OK, "Q * R");
        CHECK(oarrdss_sub_OO_to(&QR, &A, &diff) == OTI_OK, "Q*R - A");
        check_zero_arr(&diff, 1e-11, "qr residual");

        // SVD.
        CHECK(oarrdss_svd_to(&A, 1, -1.0, &U, &s, &Vt) == OTI_OK, "svd");
        CHECK(oarrss_svd_to(&sA, 1, -1.0, &sU, &ss, &sVt, dhl) == OTI_OK, "ss svd");
        compare_vs_oarrss(&s, &ss, 1e-11, "svd s vs oarrss");
        compare_vs_oarrss(&U, &sU, 1e-11, "svd U vs oarrss");
        compare_vs_oarrss(&Vt, &sVt, 1e-11, "svd Vt vs oarrss");
        CHECK(oarrdss_svd_to(&A, 0, -1.0, NULL, &s, NULL) == OTI_OK, "svd s only");
        compare_vs_oarrss(&s, &ss, 1e-11, "svd s only vs oarrss");

        // lstsq (2-D RHS).
        {
            oarrdss_t rhs = oarrdss_zeros(b, 3, m, 2, 3), x = oarrdss_init();
            oarrss_t srhs = oarrss_init(), sx = oarrss_init();
            fill_rect(&rhs, &seed, 0.08, 3);
            CHECK(oarrdss_to_oarrss_to(&rhs, &srhs) == OTI_OK, "to_oarrss rhs");
            CHECK(oarrdss_lstsq_to(&A, &rhs, -1.0, &x) == OTI_OK, "lstsq");
            CHECK(oarrss_lstsq_to(&sA, &srhs, -1.0, &sx, dhl) == OTI_OK, "ss lstsq");
            compare_vs_oarrss(&x, &sx, 1e-11, "lstsq vs oarrss");
            oarrdss_free(&rhs); oarrdss_free(&x);
            oarrss_free(&srhs); oarrss_free(&sx);
        }

        oarrss_free(&sA); oarrss_free(&sQ); oarrss_free(&sR);
        oarrss_free(&sU); oarrss_free(&ss); oarrss_free(&sVt);
        oarrdss_free(&A); oarrdss_free(&Q); oarrdss_free(&R); oarrdss_free(&QR); oarrdss_free(&diff);
        oarrdss_free(&U); oarrdss_free(&s); oarrdss_free(&Vt);
    }
}

int main(void){
    dhelpl_t dhl;
    dhelp_load("", &dhl);
    test_eigh_and_geigh(dhl);
    test_qr_lstsq_svd(dhl);
    dhelp_free(&dhl);

    if (g_fails == 0){
        printf("PASS: test_diagonal_tier2\n");
        return 0;
    }
    fprintf(stderr, "FAIL: test_diagonal_tier2 (%d failures)\n", g_fails);
    return 1;
}
