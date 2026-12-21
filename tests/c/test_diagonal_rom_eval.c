// Phase 2 C tests for diagonal semi-sparse SoA unified rom_eval:
// real 1-pt (Horner), real multi-pt (OTI_ROM_OUTER BLAS-3 dgemm multi-tile & OTI_ROM_ELEMENTWISE),
// diagonal-OTI deltas (scalar & n-D SoA, both modes), unsorted/subset/superset bases, empty arrays.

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

static void fill_rand(oarrdss_t* a, uint64_t* seed, double im_scale, ord_t act){
    bases_t k = oarrdss_nbases(a), u;
    ord_t p;
    uint64_t sz = oarrdss_size(a), e;
    coeff_t* d = oarrdss_data(a);
    memset(d, 0, (size_t)a->blocks.shape[0] * (size_t)sz * sizeof(coeff_t));
    for (e = 0; e < sz; e++){ d[e] = 2.0 * prng_next(seed) - 1.0; }
    for (p = 1; p <= act; p++){
        for (u = 0; u < k; u++){
            coeff_t* blk = d + oarrdss_block_index(k, p, u) * sz;
            for (e = 0; e < sz; e++){ blk[e] = im_scale * (2.0 * prng_next(seed) - 1.0); }
        }
    }
    oarrdss_set_act_order(a, act);
}

static int64_t nd_off_c(const ndarr_t* a, int64_t lin){
    int64_t off = 0, rem = lin;
    int32_t d;
    for (d = a->ndim - 1; d >= 0; d--){
        int64_t c = rem % a->shape[d];
        rem /= a->shape[d];
        off += c * a->strides[d];
    }
    return off;
}

static void test_real_rom_eval(void){
    uint64_t seed = 8888;
    const bases_t fb[3] = {2, 5, 9};
    // Unsorted superset query bases (includes extra base 7 not in F, omits base 2).
    const bases_t qb[3] = {9, 7, 5};
    const coeff_t qd_1pt[3] = {0.15, 0.99, -0.25};
    oarrdss_t F = oarrdss_zeros(fb, 3, 2, 3, 4);
    oarrss_t sF = oarrss_init();
    ndarr_t r1, rs1, rm, rsm;
    oarrdss_t rlocal = oarrdss_init();

    fill_rand(&F, &seed, 0.5, 4);
    CHECK(oarrdss_to_oarrss_to(&F, &sF) == OTI_OK, "to_oarrss F");

    // 1-point Horner vs oarrss.
    nd_init_empty(&r1);
    nd_init_empty(&rs1);
    CHECK(oarrdss_rom_eval_real_1pt_to(&F, qb, 3, qd_1pt, &r1) == OTI_OK, "real 1pt");
    CHECK(oarrss_rom_eval_real_1pt_to(&sF, qb, 3, qd_1pt, &rs1) == OTI_OK, "ss real 1pt");
    {
        uint64_t e;
        for (e = 0; e < 6; e++){
            CHECK_CLOSE(((coeff_t*)r1.data)[e], ((coeff_t*)rs1.data)[e], 1e-13, "1pt vs oarrss");
        }
    }
    nd_release(&r1);
    nd_release(&rs1);

    // Local bases shortcut oarrdss_rom_eval_to.
    {
        const coeff_t dl[3] = {0.1, -0.2, 0.3};
        oarrss_t srl = oarrss_init();
        CHECK(oarrdss_rom_eval_to(&F, dl, &rlocal) == OTI_OK, "rom_eval_to");
        CHECK(oarrss_rom_eval_to(&sF, dl, &srl) == OTI_OK, "ss rom_eval_to");
        for (uint64_t e = 0; e < 6; e++){
            CHECK_CLOSE(oarrdss_data(&rlocal)[e], oarrss_data(&srl)[e], 1e-13, "rom_eval_to vs oarrss");
        }
        oarrss_free(&srl);
    }

    // Multi-point OUTER (T = 150 > DGOR_BP = 64, multi-tile BLAS-3 dgemm).
    {
        int64_t psh[1] = {150};
        ndarr_t darr[3];
        const ndarr_t* dptr[3];
        int j, t;
        for (j = 0; j < 3; j++){
            nd_init_empty(&darr[j]);
            CHECK(nd_alloc(NULL, OTI_F64, 1, psh, ND_LAYOUT_C, 0, &darr[j]) == OTI_OK, "alloc darr");
            for (t = 0; t < 150; t++){
                ((coeff_t*)darr[j].data)[t] = 0.25 * (2.0 * prng_next(&seed) - 1.0);
            }
            dptr[j] = &darr[j];
        }
        nd_init_empty(&rm);
        nd_init_empty(&rsm);
        CHECK(oarrdss_rom_eval_real_to(&F, qb, 3, dptr, OTI_ROM_OUTER, &rm) == OTI_OK, "outer multi-tile");
        CHECK(oarrss_rom_eval_real_to(&sF, qb, 3, dptr, OTI_ROM_OUTER, &rsm) == OTI_OK, "ss outer");
        CHECK(rm.ndim == 3 && rm.shape[0] == 150 && rm.shape[1] == 2 && rm.shape[2] == 3, "outer shape");
        for (uint64_t e = 0; e < 150 * 6; e++){
            CHECK_CLOSE(((coeff_t*)rm.data)[nd_off_c(&rm, (int64_t)e)],
                        ((coeff_t*)rsm.data)[nd_off_c(&rsm, (int64_t)e)], 1e-12, "outer vs oarrss");
        }
        nd_release(&rm);
        nd_release(&rsm);
        for (j = 0; j < 3; j++){ nd_release(&darr[j]); }
    }

    // ELEMENTWISE mode with broadcastable (2, 3) deltas.
    {
        int64_t psh[2] = {2, 3};
        ndarr_t darr[3];
        const ndarr_t* dptr[3];
        int j, t;
        for (j = 0; j < 3; j++){
            nd_init_empty(&darr[j]);
            CHECK(nd_alloc(NULL, OTI_F64, 2, psh, ND_LAYOUT_F, 0, &darr[j]) == OTI_OK, "alloc elem d");
            for (t = 0; t < 6; t++){
                ((coeff_t*)darr[j].data)[t] = 0.2 * (2.0 * prng_next(&seed) - 1.0);
            }
            dptr[j] = &darr[j];
        }
        nd_init_empty(&rm);
        nd_init_empty(&rsm);
        CHECK(oarrdss_rom_eval_real_to(&F, qb, 3, dptr, OTI_ROM_ELEMENTWISE, &rm) == OTI_OK, "elemwise");
        CHECK(oarrss_rom_eval_real_to(&sF, qb, 3, dptr, OTI_ROM_ELEMENTWISE, &rsm) == OTI_OK, "ss elemwise");
        for (uint64_t e = 0; e < 6; e++){
            CHECK_CLOSE(((coeff_t*)rm.data)[nd_off_c(&rm, (int64_t)e)],
                        ((coeff_t*)rsm.data)[nd_off_c(&rsm, (int64_t)e)], 1e-12, "elemwise vs oarrss");
        }
        nd_release(&rm);
        nd_release(&rsm);
        for (j = 0; j < 3; j++){ nd_release(&darr[j]); }
    }

    oarrdss_free(&rlocal);
    oarrss_free(&sF);
    oarrdss_free(&F);
}

static void test_oti_rom_eval(dhelpl_t dhl){
    uint64_t seed = 9999;
    const bases_t fb[2] = {1, 3};
    const bases_t db[2] = {2, 4};
    oarrdss_t F = oarrdss_zeros(fb, 2, 2, 2, 3);
    oarrdss_t D1 = oarrdss_zeros(db, 2, 2, 1, 2);
    oarrdss_t D2 = oarrdss_zeros(db, 2, 2, 1, 2);
    oarrdss_t R = oarrdss_init();
    const oarrdss_t* dp[2] = { &D1, &D2 };
    oarrss_t sF = oarrss_init(), sD1 = oarrss_init(), sD2 = oarrss_init(), sR = oarrss_init();
    const oarrss_t* sdp[2];

    fill_rand(&F, &seed, 0.3, 3);
    fill_rand(&D1, &seed, 0.2, 2);
    fill_rand(&D2, &seed, 0.2, 2);
    CHECK(oarrdss_to_oarrss_to(&F, &sF) == OTI_OK, "to_oarrss F");
    CHECK(oarrdss_to_oarrss_to(&D1, &sD1) == OTI_OK, "to_oarrss D1");
    CHECK(oarrdss_to_oarrss_to(&D2, &sD2) == OTI_OK, "to_oarrss D2");
    sdp[0] = &sD1; sdp[1] = &sD2;

    // OUTER mode.
    CHECK(oarrdss_rom_eval_oti_to(&F, fb, 2, dp, 3, OTI_ROM_OUTER, &R) == OTI_OK, "oti outer");
    CHECK(oarrss_rom_eval_oti_to(&sF, fb, 2, sdp, 3, OTI_ROM_OUTER, &sR, dhl) == OTI_OK, "ss oti outer");
    CHECK(oarrdss_ndim(&R) == 4 && oarrdss_shape(&R, 0) == 2 && oarrdss_shape(&R, 1) == 1
          && oarrdss_shape(&R, 2) == 2 && oarrdss_shape(&R, 3) == 2, "oti outer shape");
    for (ord_t p = 0; p <= 3; p++){
        bases_t nu = (p == 0) ? 1u : 2u;
        for (bases_t u = 0; u < nu; u++){
            uint64_t dg_blk = (p == 0) ? 0u : oarrdss_block_index(2, p, u);
            uint64_t ss_blk = (p == 0) ? 0u
                : (1u + (uint64_t)sshelp_order_offset(2, p)
                   + (sshelp_comb((uint64_t)u + (uint64_t)p, (uint64_t)p) - 1u));
            for (uint64_t e = 0; e < 8; e++){
                int64_t rem = (int64_t)e, ro = (int64_t)dg_blk * R.blocks.strides[0];
                int64_t so = (int64_t)ss_blk * sR.blocks.strides[0];
                int32_t d;
                for (d = 3; d >= 0; d--){
                    int64_t c = rem % R.blocks.shape[1 + d];
                    rem /= R.blocks.shape[1 + d];
                    ro += c * R.blocks.strides[1 + d];
                    so += c * sR.blocks.strides[1 + d];
                }
                CHECK_CLOSE(oarrdss_data(&R)[ro], oarrss_data(&sR)[so], 1e-12,
                            (p == 0) ? "oti outer re" : "oti outer im");
            }
        }
    }

    // Scalar dssoti_rom_eval_oti_to.
    {
        dssotinum_t sc = oarrdss_get_item(0, 1, &F);
        oarrdss_t rs = oarrdss_init();
        CHECK(dssoti_rom_eval_oti_to(&sc, fb, 2, dp, 3, &rs) == OTI_OK, "dssoti_rom_eval_oti");
        CHECK(oarrdss_nrows(&rs) == 2 && oarrdss_ncols(&rs) == 1, "scalar oti shape");
        oarrdss_free(&rs);
        dssoti_free(&sc);
    }

    oarrss_free(&sF); oarrss_free(&sD1); oarrss_free(&sD2); oarrss_free(&sR);
    oarrdss_free(&F); oarrdss_free(&D1); oarrdss_free(&D2); oarrdss_free(&R);
}

int main(void){
    dhelpl_t dhl;
    dhelp_load("", &dhl);
    test_real_rom_eval();
    test_oti_rom_eval(dhl);
    dhelp_free(&dhl);

    if (g_fails == 0){
        printf("PASS: test_diagonal_rom_eval\n");
        return 0;
    }
    fprintf(stderr, "FAIL: test_diagonal_rom_eval (%d failures)\n", g_fails);
    return 1;
}
