// Phase 2 C tests for diagonal semi-sparse SoA Tier-1 linear algebra:
// lu_factor/lu_solve (batched dgetrs), solve (2-D & stacked), inv (2-D & stacked),
// det_ex (OARR_DET_ERROR n=0..6 + OARR_DET_EXACT Bird's algorithm + extreme scaling), det_nd,
// the det kernels (n = 2, 3 closed forms; n >= 4 trace recurrence with A0^{-1} or dgetrs), and the
// tangent solves of inv (product with A0^{-1} or dgetrs, chosen by the cancellation check).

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

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     DETERMINANT KERNELS     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

// Largest relative difference per order of `a` from `b` (relative to the largest entry of that order).
static double det_diff(const dssotinum_t* a, const dssotinum_t* b){
    double worst = (b->re != 0.0) ? fabs(a->re - b->re) / fabs(b->re) : fabs(a->re);
    ord_t p;
    bases_t u, k = b->nbases;
    if (a->nbases != k || a->trc_order != b->trc_order){ return HUGE_VAL; }
    for (p = 1; p <= b->trc_order; p++){
        double mx = 0.0, df = 0.0;
        for (u = 0; u < k; u++){
            size_t i = dssoti_im_index(k, p, u);
            double x = (p <= a->act_order) ? a->p_im[i] : 0.0;
            double y = (p <= b->act_order) ? b->p_im[i] : 0.0;
            if (!(fabs(x - y) <= df)){ df = fabs(x - y); }
            if (fabs(y) > mx){ mx = fabs(y); }
        }
        if (mx > 0.0){ df /= mx; }
        if (!(df <= worst)){ worst = df; }
    }
    return worst;
}

static int det_same_bits(const dssotinum_t* a, const dssotinum_t* b){
    size_t cnt = (size_t)b->nbases * (size_t)b->trc_order;
    return a->nbases == b->nbases && a->trc_order == b->trc_order && a->act_order == b->act_order
           && memcmp(&a->re, &b->re, sizeof(coeff_t)) == 0
           && (cnt == 0 || memcmp(a->p_im, b->p_im, cnt * sizeof(coeff_t)) == 0);
}

static void swap_rows(oarrdss_t* a, uint64_t r0, uint64_t r1){
    uint64_t n = oarrdss_nrows(a), nb = (uint64_t)a->blocks.shape[0], b, j;
    coeff_t* d = oarrdss_data(a);
    for (b = 0; b < nb; b++){
        for (j = 0; j < n; j++){
            coeff_t t = d[b * n * n + r0 + j * n];
            d[b * n * n + r0 + j * n] = d[b * n * n + r1 + j * n];
            d[b * n * n + r1 + j * n] = t;
        }
    }
}

// ERROR mode against Bird's division-free algorithm: every size class and order, partial active order,
// negative determinants through a row swap, one basis (dgetrs path) and several (inverse path).
static void test_det_vs_bird(void){
    const bases_t b[5] = {1, 2, 4, 7, 9};
    const bases_t ks[3] = {0, 1, 5};
    uint64_t seed = 777, n;
    ord_t m, act;
    int ik, neg;

    for (n = 2; n <= 8; n++){
        for (m = 1; m <= 6; m++){
            for (ik = 0; ik < 3; ik++){
                for (act = 0; act <= m; act++){
                    double re[2] = {0.0, 0.0};
                    oarrdss_t A = oarrdss_zeros(b, ks[ik], n, n, m);
                    fill_diagdom(&A, &seed, 0.8, act);
                    for (neg = 0; neg < 2; neg++){
                        dssotinum_t de = dssoti_init(), db = dssoti_init();
                        if (neg){ swap_rows(&A, 0, n - 1); }
                        CHECK(oarrdss_det_ex_to(&A, OARR_DET_ERROR, &de) == OTI_OK, "det ERROR");
                        CHECK(oarrdss_det_ex_to(&A, OARR_DET_EXACT, &db) == OTI_OK, "det EXACT");
                        CHECK(det_diff(&de, &db) < 2e-11, "det ERROR vs Bird");
                        re[neg] = de.re;
                        dssoti_free(&de); dssoti_free(&db);
                    }
                    CHECK(re[0] > 0.0 && re[1] < 0.0, "row swap changes the sign of det");
                    oarrdss_free(&A);
                }
            }
        }
    }
}

// n = 2 rounds exactly like the scalar expression a00 * a11 - a01 * a10.
static void test_det2_bits(void){
    const bases_t b[4] = {1, 3, 4, 8};
    uint64_t seed = 31337;
    ord_t m, act;
    for (m = 1; m <= 9; m++){
        for (act = 1; act <= m; act++){
            oarrdss_t A = oarrdss_zeros(b, 4, 2, 2, m);
            dssotinum_t e[4], t1 = dssoti_init(), t2 = dssoti_init(), ref = dssoti_init(), d = dssoti_init();
            int i, st = OTI_OK;
            fill_diagdom(&A, &seed, 1.0, act);
            for (i = 0; i < 4; i++){
                e[i] = dssoti_init();
                st |= oarrdss_get_item_to((uint64_t)(i & 1), (uint64_t)(i >> 1), &A, &e[i]);
            }
            st |= dssoti_mul_oo_to(&e[0], &e[3], &t1);
            st |= dssoti_mul_oo_to(&e[2], &e[1], &t2);
            st |= dssoti_sub_oo_to(&t1, &t2, &ref);
            CHECK(st == OTI_OK && oarrdss_det_to(&A, &d) == OTI_OK, "det 2x2");
            CHECK(det_same_bits(&d, &ref), "det 2x2 bits");
            for (i = 0; i < 4; i++){ dssoti_free(&e[i]); }
            dssoti_free(&t1); dssoti_free(&t2); dssoti_free(&ref); dssoti_free(&d);
            oarrdss_free(&A);
        }
    }
}

// Rows and columns scaled by powers of two. For n = 3 the exponents reach the limits of double and must
// not change a single bit. For n >= 4 they are divided by 3 (the LU has no row equilibration, so larger
// spreads lose accuracy) and compared with a tolerance.
static void test_det_scaling(void){
    static const int ex[6][8] = {
        {  600,  300, -899,    0,   0,   0, 0, 0},
        { -600, -300,  899,    0,   0,   0, 0, 0},
        {  900, -450, -450,    0,   0,   0, 0, 0},
        { -900,  900,    0,   10, -10,   0, 0, 0},
        {  250, -250,  250, -250,   0,   0, 0, 0},
        {-1010, 1000,   10,    0,   0,   0, 0, 0}};
    const bases_t b[3] = {1, 2, 5};
    uint64_t seed = 99, n, i, j, q;
    int c, by_col;
    for (n = 3; n <= 6; n++){
        for (c = 0; c < 6; c++){
            // The n = 3 kernel scales rows only, as Bird does.
            for (by_col = 0; by_col < ((n == 3) ? 1 : 2); by_col++){
                oarrdss_t A = oarrdss_zeros(b, 3, n, n, 4), S = oarrdss_init();
                dssotinum_t d = dssoti_init(), s = dssoti_init();
                int sum = 0;
                fill_diagdom(&A, &seed, 0.5, 4);
                CHECK(oarrdss_copy_to(&A, &S) == OTI_OK, "copy");
                for (i = 0; i < n && i < 8; i++){ sum += ex[c][i] / ((n == 3) ? 1 : 3); }
                for (q = 0; q < (uint64_t)S.blocks.shape[0]; q++){
                    for (j = 0; j < n; j++){
                        for (i = 0; i < n; i++){
                            coeff_t* x = oarrdss_data(&S) + q * n * n + i + j * n;
                            *x = ldexp(*x, ex[c][by_col ? j : i] / ((n == 3) ? 1 : 3));
                        }
                    }
                }
                CHECK(oarrdss_det_to(&A, &d) == OTI_OK && oarrdss_det_to(&S, &s) == OTI_OK, "det scaled");
                CHECK(dssoti_mul_or_to(&d, ldexp(1.0, sum), &d) == OTI_OK, "scale det");
                if (n == 3){
                    CHECK(det_same_bits(&s, &d), "det 3x3 scaled bits");
                } else {
                    CHECK(det_diff(&s, &d) < 5e-12, "det scaled");
                }
                dssoti_free(&d); dssoti_free(&s);
                oarrdss_free(&A); oarrdss_free(&S);
            }
        }
    }

    // Diagonals near the limits of double.
    {
        static const double dg[3][4] = {{1e-300, 1e290, 1e5, 1e5}, {1e308, 1e-300, 1e-4, 1e-4},
                                        {1e308, 1.7e308, 1e-307, 1e-305}};
        for (c = 0; c < 3; c++){
            oarrdss_t A = oarrdss_zeros(b, 3, 4, 4, 3);
            dssotinum_t d = dssoti_init();
            for (i = 0; i < 4; i++){
                oarrdss_data(&A)[i * 5] = dg[c][i];
                for (q = 0; q < 3; q++){
                    oarrdss_data(&A)[oarrdss_block_index(3, 1, (bases_t)q) * 16 + i * 5] = 0.5 * dg[c][i];
                }
            }
            oarrdss_set_act_order(&A, 1);
            CHECK(oarrdss_det_to(&A, &d) == OTI_OK, "det extreme diagonal");
            // det (1 + e/2)^4 = 1 + 2 e + 1.5 e^2 + 0.5 e^3.
            for (q = 0; q < 3; q++){
                CHECK_CLOSE(d.p_im[dssoti_im_index(3, 1, (bases_t)q)] / d.re, 2.0, 1e-12, "extreme order 1");
                CHECK_CLOSE(d.p_im[dssoti_im_index(3, 2, (bases_t)q)] / d.re, 1.5, 1e-12, "extreme order 2");
                CHECK_CLOSE(d.p_im[dssoti_im_index(3, 3, (bases_t)q)] / d.re, 0.5, 1e-12, "extreme order 3");
            }
            dssoti_free(&d); oarrdss_free(&A);
        }
    }

    // A determinant outside the range of double is inf or 0, in both modes.
    {
        static const double v[2] = {1e110, 1e-120};
        for (c = 0; c < 2; c++){
            int mode;
            for (mode = 0; mode < 2; mode++){
                oarrdss_t A = oarrdss_zeros(b, 3, 3, 3, 1);
                dssotinum_t d = dssoti_init();
                for (i = 0; i < 3; i++){ oarrdss_data(&A)[i * 4] = v[c]; }
                CHECK(oarrdss_det_ex_to(&A, mode ? OARR_DET_EXACT : OARR_DET_ERROR, &d) == OTI_OK,
                      "det out of range");
                CHECK(c == 0 ? isinf(d.re) : d.re == 0.0, "det overflow is inf, underflow is 0");
                dssoti_free(&d); oarrdss_free(&A);
            }
        }
    }
}

// A = A0 D(t), D_jj = 1 + c_j t, has det(A) = det(A0) prod_j (1 + c_j t) for any A0. A0 goes from well to
// badly conditioned (I plus a graded rank-one part, then Hilbert), which covers both sides of the limit
// between the inverse and dgetrs. A_1 cancels against A0^{-1}, the hard case for the inverse.
static void test_det_conditioning(void){
    const bases_t b[4] = {1, 2, 3, 4};
    uint64_t n, i, j, seed = 5;
    int lev;
    for (n = 4; n <= 8; n++){
        for (lev = 0; lev < 5; lev++){
            oarrdss_t A = oarrdss_zeros(b, 4, n, n, 4);
            coeff_t* d = oarrdss_data(&A);
            dssotinum_t r = dssoti_init();
            double tol = 1e-13 * pow(10.0, 2.0 * lev), c[4][8];
            bases_t u;
            ord_t p;
            for (j = 0; j < n; j++){
                for (i = 0; i < n; i++){
                    d[i + j * n] = (lev == 4) ? 1.0 / (double)(i + j + 1)
                                              : 1.0 + ((i == j) ? pow(10.0, -2.0 * lev) * (double)(i + 1) : 0.0);
                }
            }
            for (u = 0; u < 4; u++){
                for (j = 0; j < n; j++){
                    c[u][j] = 2.0 * prng_next(&seed) - 1.0;
                    for (i = 0; i < n; i++){
                        d[oarrdss_block_index(4, 1, u) * n * n + i + j * n] = d[i + j * n] * c[u][j];
                    }
                }
            }
            if (lev == 4){ tol = 1e-15 * exp(3.5 * (double)n); }
            oarrdss_set_act_order(&A, 1);
            CHECK(oarrdss_det_to(&A, &r) == OTI_OK, "det conditioning");
            for (u = 0; u < 4; u++){
                double e[5] = {1.0, 0.0, 0.0, 0.0, 0.0};
                for (j = 0; j < n; j++){
                    for (p = 4; p >= 1; p--){ e[p] += c[u][j] * e[p - 1]; }
                }
                for (p = 1; p <= 4; p++){
                    CHECK_CLOSE(r.p_im[dssoti_im_index(4, p, u)] / r.re, e[p], tol, "det of A0 D(t)");
                }
            }
            dssoti_free(&r); oarrdss_free(&A);
        }
    }
}

// Stacked det uses the same code on strided slices: bit-identical to det of each packed matrix.
static void test_det_stacked(void){
    const bases_t b[3] = {2, 3, 7};
    uint64_t seed = 4711, n, i, q;
    int64_t t;
    for (n = 1; n <= 6; n++){
        int64_t sh[3];
        oarrdss_t A = oarrdss_init(), R = oarrdss_init();
        sh[0] = 5; sh[1] = (int64_t)n; sh[2] = (int64_t)n;
        CHECK(oarrdss_zeros_nd_to(b, 3, 3, sh, ND_LAYOUT_F, 3, &A) == OTI_OK, "stack");
        for (i = 0; i < 10 * 5 * n * n; i++){
            oarrdss_data(&A)[i] = prng_next(&seed) + ((i < 5 * n * n && (i / 5) % (n + 1) == 0) ? 3.0 : 0.0);
        }
        oarrdss_set_act_order(&A, 3);
        CHECK(oarrdss_det_nd_to(&A, OARR_DET_ERROR, &R) == OTI_OK, "det_nd");
        for (t = 0; t < 5; t++){
            oarrdss_t P = oarrdss_zeros(b, 3, n, n, 3);
            dssotinum_t d = dssoti_init(), e = dssoti_init();
            for (q = 0; q < 10; q++){
                for (i = 0; i < n * n; i++){
                    oarrdss_data(&P)[q * n * n + i] = oarrdss_data(&A)[(q * n * n + i) * 5 + (uint64_t)t];
                }
            }
            oarrdss_set_act_order(&P, 3);
            CHECK(oarrdss_det_to(&P, &d) == OTI_OK, "det slice");
            CHECK(oarrdss_get_elem_to(&R, 1, &t, &e) == OTI_OK, "det_nd item");
            CHECK(det_same_bits(&e, &d), "det_nd equals det of each slice");
            dssoti_free(&d); dssoti_free(&e); oarrdss_free(&P);
        }
        oarrdss_free(&A); oarrdss_free(&R);
    }
}

// Largest entry of (A X - I)_p, p >= 1, relative to the same sum with absolute values.
static double inv_residual(const oarrdss_t* A, const oarrdss_t* X){
    uint64_t n = oarrdss_nrows(A), nn = n * n, i, j, l;
    bases_t k = oarrdss_nbases(A), u;
    ord_t trc = oarrdss_trc_order(A), p, s;
    double worst = 0.0;
    for (u = 0; u < k; u++){
        for (p = 1; p <= trc; p++){
            for (j = 0; j < n; j++){
                for (i = 0; i < n; i++){
                    double r = 0.0, t = 0.0;
                    for (s = 0; s <= p; s++){
                        const coeff_t* a = oarrdss_data(A) + (s ? oarrdss_block_index(k, s, u) * nn : 0);
                        const coeff_t* x = oarrdss_data(X) + j * n
                                           + (s < p ? oarrdss_block_index(k, (ord_t)(p - s), u) * nn : 0);
                        for (l = 0; l < n; l++){
                            r += a[i + l * n] * x[l];
                            t += fabs(a[i + l * n] * x[l]);
                        }
                    }
                    if (!(fabs(r) <= worst * t)){ worst = fabs(r) / t; }
                }
            }
        }
    }
    return worst;
}

// A_1 .. A_act for test_inv_orders. kind 0: random. 1: A0 D with D diagonal, where every column of
// X_0 r cancels. 2: C A0 with C = [A0 v, random, ...], where every third column cancels. 3: kinds 0, 1
// and 2 in turn over the bases.
static void inv_fill(oarrdss_t* A, ord_t act, int kind, uint64_t* seed){
    uint64_t n = oarrdss_nrows(A), nn = n * n, i, j, l;
    bases_t k = oarrdss_nbases(A), u;
    coeff_t* A0 = oarrdss_data(A);
    double* C = (double*)calloc((size_t)(2 * nn), sizeof(double));
    ord_t p;
    for (p = 1; p <= act; p++){
        for (u = 0; u < k; u++){
            coeff_t* B = A0 + oarrdss_block_index(k, p, u) * nn;
            int kd = (kind == 3) ? (int)(u % 3u) : kind;
            double* V = C + nn;
            for (i = 0; i < nn; i++){ V[i] = 2.0 * prng_next(seed) - 1.0; }
            memset(B, 0, (size_t)nn * sizeof(coeff_t));
            for (j = 0; j < n; j++){
                for (i = 0; i < n; i++){
                    C[i + j * n] = V[i + j * n];
                    if (j % 3 == 0){
                        C[i + j * n] = 0.0;
                        for (l = 0; l < n; l++){ C[i + j * n] += A0[i + l * n] * V[l + j * n]; }
                    }
                }
            }
            for (j = 0; j < n; j++){
                for (i = 0; i < n; i++){
                    if (kd == 0){ B[i + j * n] = V[i + j * n]; }
                    if (kd == 1){ B[i + j * n] = A0[i + j * n] * V[j]; }
                    for (l = 0; kd == 2 && l < n; l++){ B[i + j * n] += C[i + l * n] * A0[l + j * n]; }
                }
            }
        }
    }
    oarrdss_set_act_order(A, act);
    free(C);
}

// inv against lu_solve with an identity right-hand side, which always uses dgetrs, for well and badly
// conditioned A0 (a rank-one matrix plus a graded diagonal). The residual A X - I must stay at rounding
// level at every condition number; without the cancellation check it grows with cond(A0).
static void test_inv_orders(void){
    const bases_t b[5] = {1, 3, 4, 7, 9};
    const uint64_t ns[] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 33};
    uint64_t seed = 77, i, j, n, e;
    size_t in;
    int lev, kind;
    for (in = 0; in < sizeof(ns) / sizeof(ns[0]); in++){
        for (lev = 0; lev < 5; lev++){
            for (kind = 0; kind < 4; kind++){
                ord_t m = (ord_t)(1 + (in + (size_t)lev + (size_t)kind) % 4);
                ord_t act = (m > 2 && kind == 0) ? (ord_t)(m - 1) : m;
                bases_t k = (bases_t)((kind == 3) ? 5 : 1 + 2 * (lev % 2));
                oarrdss_t A, Id, X = oarrdss_init(), Y = oarrdss_init();
                oarrdss_lu_t lu;
                double rx, ry;
                // With C A0 and a large row even dgetrs has no correct digits: only the residual counts.
                int cmp = lev < 2 && (kind < 2 || in % 2 == 0);
                n   = ns[in];
                A   = oarrdss_zeros(b, k, n, n, m);
                Id  = oarrdss_zeros(b, 0, n, n, 0);
                for (j = 0; j < n; j++){
                    oarrdss_data(&Id)[j + j * n] = 1.0;
                    for (i = 0; i < n; i++){
                        double g = (i == j) ? pow(10.0, -2.0 * lev) * (double)(i + 1) : 0.0;
                        // A large first row makes the first column of X_0 and of r_p small.
                        double row = (i == 0 && in % 2 == 1) ? 1073741824.0 : 1.0;
                        oarrdss_data(&A)[i + j * n] = (1.0 + g) * row;
                    }
                }
                inv_fill(&A, act, kind, &seed);
                CHECK(oarrdss_inv_to(&A, &X) == OTI_OK, "inv orders");
                CHECK(oarrdss_lu_factor(&A, &lu) == OTI_OK, "lu");
                CHECK(oarrdss_lu_solve(&lu, &Id, &Y) == OTI_OK, "lu_solve identity");
                CHECK(oarrdss_act_order(&X) == m && oarrdss_trc_order(&X) == m
                      && oarrdss_nbases(&X) == k, "inv layout");
                rx = inv_residual(&A, &X);
                ry = inv_residual(&A, &Y);
                CHECK(rx <= 4e-15 && ry <= 4e-15, "inv residual");
                CHECK(memcmp(oarrdss_data(&X), oarrdss_data(&Y), (size_t)(n * n) * sizeof(coeff_t)) == 0,
                      "inv real part");
                for (e = n; cmp && e < (1 + (uint64_t)k * m) * n; e++){
                    // Column by column, relative to the largest entry.
                    const coeff_t *x = oarrdss_data(&X) + e * n, *y = oarrdss_data(&Y) + e * n;
                    double big = 0.0, dif = 0.0;
                    for (i = 0; i < n; i++){
                        big = fmax(big, fabs(y[i]));
                        dif = fmax(dif, fabs(x[i] - y[i]));
                    }
                    CHECK(dif <= (lev ? 1e-9 : 1e-11) * big, "inv vs dgetrs");
                }
                oarrdss_lu_free(&lu);
                oarrdss_free(&A); oarrdss_free(&Id); oarrdss_free(&X); oarrdss_free(&Y);
            }
        }
    }
}

// inv(2^s A) = 2^-s inv(A) bit by bit: neither the products nor the cancellation check may overflow or
// underflow where dgetrs does not.
static void test_inv_scaling(void){
    const bases_t b[2] = {1, 2};
    const int es[] = {-900, -500, 500, 900};
    uint64_t seed = 31, n, i, tot;
    int e, kind;
    for (n = 2; n <= 18; n += 4){
        for (kind = 0; kind < 4; kind++){
            oarrdss_t A = oarrdss_zeros(b, 2, n, n, 3), X = oarrdss_init();
            for (i = 0; i < n * n; i++){
                oarrdss_data(&A)[i] = 1.0 + ((i % (n + 1) == 0) ? 1e-3 * (double)(i + 1) : 0.0);
            }
            inv_fill(&A, 3, kind, &seed);
            CHECK(oarrdss_inv_to(&A, &X) == OTI_OK, "inv");
            tot = 7 * n * n;
            for (e = 0; e < 4; e++){
                oarrdss_t B = oarrdss_zeros(b, 2, n, n, 3), Y = oarrdss_init();
                int same = 1;
                for (i = 0; i < tot; i++){ oarrdss_data(&B)[i] = ldexp(oarrdss_data(&A)[i], es[e]); }
                oarrdss_set_act_order(&B, 3);
                CHECK(oarrdss_inv_to(&B, &Y) == OTI_OK, "inv scaled");
                for (i = 0; i < tot; i++){
                    if (oarrdss_data(&Y)[i] != ldexp(oarrdss_data(&X)[i], -es[e])){ same = 0; }
                }
                CHECK(same, "inv(2^s A) == 2^-s inv(A)");
                oarrdss_free(&B); oarrdss_free(&Y);
            }
            oarrdss_free(&A); oarrdss_free(&X);
        }
    }
}

// A NaN in A_1 of one basis does not reach the other one, and inv still returns OTI_OK.
static void test_inv_nan(void){
    const bases_t b[2] = {1, 2};
    uint64_t seed = 8, n, i;
    int lev;
    for (n = 3; n <= 17; n += 7){
        for (lev = 0; lev < 2; lev++){
            oarrdss_t A = oarrdss_zeros(b, 2, n, n, 1), X = oarrdss_init(), Y = oarrdss_init();
            for (i = 0; i < n * n; i++){
                double g = (lev ? 1e-3 : 40.0) * (double)(i + 1);
                oarrdss_data(&A)[i] = 1.0 + ((i % (n + 1) == 0) ? g : 0.0);
            }
            inv_fill(&A, 1, 0, &seed);
            CHECK(oarrdss_inv_to(&A, &X) == OTI_OK, "inv");
            oarrdss_data(&A)[n * n + 1] = NAN;
            CHECK(oarrdss_inv_to(&A, &Y) == OTI_OK, "inv with NaN");
            for (i = 0; i < n * n; i++){
                CHECK(isnan(oarrdss_data(&Y)[n * n + i]), "NaN reaches its own basis");
                CHECK_CLOSE(oarrdss_data(&Y)[2 * n * n + i], oarrdss_data(&X)[2 * n * n + i], 1e-9,
                            "NaN stays out of the other basis");
            }
            oarrdss_free(&A); oarrdss_free(&X); oarrdss_free(&Y);
        }
    }
}

// Stacked inv runs the same code on strided slices: bit-identical to inv of each packed matrix, on both
// sides of the cancellation check. A matrix can also be inverted in place.
static void test_inv_stacked(void){
    const bases_t b[3] = {2, 3, 7};
    uint64_t seed = 271, n, i, q;
    int t;
    for (n = 1; n <= 17; n += 4){
        int64_t sh[3];
        oarrdss_t A = oarrdss_init(), R = oarrdss_init();
        sh[0] = 4; sh[1] = (int64_t)n; sh[2] = (int64_t)n;
        CHECK(oarrdss_zeros_nd_to(b, 3, 3, sh, ND_LAYOUT_F, 2, &A) == OTI_OK, "stack");
        for (t = 0; t < 4; t++){
            oarrdss_t P = oarrdss_zeros(b, 3, n, n, 2);
            for (i = 0; i < n * n; i++){
                double g = (t % 2 ? 1e-5 : 40.0) * (double)(i + 1);
                oarrdss_data(&P)[i] = 1.0 + ((i % (n + 1) == 0) ? g : 0.0);
            }
            inv_fill(&P, 2, t, &seed);
            for (i = 0; i < 7 * n * n; i++){
                oarrdss_data(&A)[i * 4 + (uint64_t)t] = oarrdss_data(&P)[i];
            }
            oarrdss_free(&P);
        }
        oarrdss_set_act_order(&A, 2);
        CHECK(oarrdss_inv_to(&A, &R) == OTI_OK, "stacked inv");
        for (t = 0; t < 4; t++){
            oarrdss_t P = oarrdss_zeros(b, 3, n, n, 2);
            int same = 1;
            for (i = 0; i < 7 * n * n; i++){
                oarrdss_data(&P)[i] = oarrdss_data(&A)[i * 4 + (uint64_t)t];
            }
            oarrdss_set_act_order(&P, 2);
            CHECK(oarrdss_inv_to(&P, &P) == OTI_OK, "inv in place");
            for (q = 0; q < 7 * n * n; q++){
                if (oarrdss_data(&P)[q] != oarrdss_data(&R)[q * 4 + (uint64_t)t]){ same = 0; }
            }
            CHECK(same, "stacked inv equals inv of each slice");
            oarrdss_free(&P);
        }
        oarrdss_free(&A); oarrdss_free(&R);
    }
}

int main(void){
    dhelpl_t dhl;
    dhelp_load("", &dhl);
    test_solve_and_inv(dhl);
    test_determinants(dhl);
    test_det_vs_bird();
    test_det2_bits();
    test_det_scaling();
    test_det_conditioning();
    test_det_stacked();
    test_inv_orders();
    test_inv_scaling();
    test_inv_nan();
    test_inv_stacked();
    dhelp_free(&dhl);

    if (g_fails == 0){
        printf("PASS: test_diagonal_linalg\n");
        return 0;
    }
    fprintf(stderr, "FAIL: test_diagonal_linalg (%d failures)\n", g_fails);
    return 1;
}
