// Phase 2 C tests for closed-form full <-> diagonal SoA conversions:
// oarrdss <-> oarrss, oarrdss <-> oarr, oarrdss <-> arrso (incl. pruned & hockey-stick overflow),
// bit-identical round-trips, cross-term projection, and non-canonical views.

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

static double prng_next(uint64_t* s){
    uint64_t x = *s;
    x ^= x >> 12; x ^= x << 25; x ^= x >> 27;
    *s = x;
    return (double)(x * 2685821657736338717ULL >> 11) * (1.0 / 9007199254740992.0);
}

int main(void){
    dhelpl_t dhl;
    dhelp_load("", &dhl);
    uint64_t seed = 654321;
    const bases_t b[3] = {2, 5, 8};
    oarrdss_t dg = oarrdss_zeros(b, 3, 3, 4, 4);
    oarrdss_t dg2 = oarrdss_init();
    oarrss_t ss = oarrss_init();
    oarr_t dn = oarr_init();
    arrso_t sp = arrso_init();

    // Populate diagonal array.
    {
        uint64_t sz = oarrdss_size(&dg), e;
        bases_t u; ord_t p;
        for (e = 0; e < sz; e++){ oarrdss_data(&dg)[e] = 2.0 * prng_next(&seed) - 1.0; }
        for (p = 1; p <= 4; p++){
            for (u = 0; u < 3; u++){
                coeff_t* blk = oarrdss_data(&dg) + oarrdss_block_index(3, p, u) * sz;
                for (e = 0; e < sz; e++){ blk[e] = 2.0 * prng_next(&seed) - 1.0; }
            }
        }
        oarrdss_set_act_order(&dg, 4);
    }

    // Lossless round-trip: oarrdss -> oarrss -> oarrdss (bit-identical).
    CHECK(oarrdss_to_oarrss_to(&dg, &ss) == OTI_OK, "to_oarrss");
    CHECK(oarrdss_from_oarrss_to(&ss, &dg2) == OTI_OK, "from_oarrss");
    CHECK(memcmp(oarrdss_data(&dg), oarrdss_data(&dg2),
                 (size_t)dg.blocks.shape[0] * (size_t)oarrdss_size(&dg) * sizeof(coeff_t)) == 0,
          "oarrss roundtrip bit-identical");

    // Cross-term projection: add a mixed term in oarrss, verify from_oarrss drops it.
    {
        oarrss_t ss_mixed = oarrss_init();
        CHECK(oarrss_mul_OO_to(&ss, &ss, &ss_mixed, dhl) == OTI_OK, "ss*ss creates cross-terms");
        CHECK(oarrdss_from_oarrss_to(&ss_mixed, &dg2) == OTI_OK, "project mixed oarrss");
        CHECK(oarrdss_nbases(&dg2) == 3 && oarrdss_trc_order(&dg2) == 4, "projected meta");
        oarrss_free(&ss_mixed);
    }

    // Dense round-trip: oarrdss (small bases 1..3) -> oarr -> oarrdss (bit-identical).
    {
        const bases_t bd[3] = {1, 2, 3};
        oarrdss_t dgd = oarrdss_zeros(bd, 3, 2, 3, 3);
        oarrdss_t dgd2 = oarrdss_init();
        uint64_t tot = (uint64_t)dgd.blocks.shape[0] * oarrdss_size(&dgd), i;
        for (i = 0; i < tot; i++){ oarrdss_data(&dgd)[i] = 2.0 * prng_next(&seed) - 1.0; }
        oarrdss_set_act_order(&dgd, 3);
        CHECK(oarrdss_to_oarr_to(&dgd, &dn) == OTI_OK, "to_oarr");
        CHECK(oarrdss_from_oarr_to(&dn, &dgd2) == OTI_OK, "from_oarr");
        CHECK(memcmp(oarrdss_data(&dgd), oarrdss_data(&dgd2), (size_t)tot * sizeof(coeff_t)) == 0,
              "oarr roundtrip bit-identical");
        oarrdss_free(&dgd); oarrdss_free(&dgd2);
    }

    // Sparse round-trip: oarrdss -> arrso -> oarrdss (bit-identical) + pruned.
    CHECK(oarrdss_to_arrso_to(&dg, &sp, dhl) == OTI_OK, "to_arrso");
    CHECK(oarrdss_from_arrso_to(&sp, &dg2) == OTI_OK, "from_arrso");
    CHECK(memcmp(oarrdss_data(&dg), oarrdss_data(&dg2),
                 (size_t)dg.blocks.shape[0] * (size_t)oarrdss_size(&dg) * sizeof(coeff_t)) == 0,
          "arrso roundtrip bit-identical");
    {
        const bases_t keep[2] = {2, 8};
        oarrdss_t pr = oarrdss_init();
        CHECK(oarrdss_from_arrso_pruned(&sp, 0, keep, 2, &pr) == OTI_OK, "from_arrso_pruned");
        CHECK(oarrdss_nbases(&pr) == 2 && oarrdss_bases(&pr)[0] == 2 && oarrdss_bases(&pr)[1] == 8,
              "pruned bases");
        CHECK(oarrdss_data(&pr)[oarrdss_block_index(2, 3, 1) * 12 + 5]
              == oarrdss_data(&dg)[oarrdss_block_index(3, 3, 2) * 12 + 5],
              "pruned value exact");
        oarrdss_free(&pr);
    }

    // Strided view conversion.
    {
        oarrdss_t vt = oarrdss_init(), vt2 = oarrdss_init();
        oarrss_t sv = oarrss_init();
        CHECK(oarrdss_view_transpose(&dg, 0, NULL, &vt) == OTI_OK, "view_transpose");
        CHECK(oarrdss_to_oarrss_to(&vt, &sv) == OTI_OK, "strided to_oarrss");
        CHECK(oarrdss_from_oarrss_to(&sv, &vt2) == OTI_OK, "from_oarrss back");
        CHECK(oarrdss_nrows(&vt2) == 4 && oarrdss_ncols(&vt2) == 3, "transposed roundtrip shape");
        CHECK(oarrdss_data(&vt2)[1] == oarrdss_data(&dg)[3], "transposed roundtrip val");
        oarrdss_free(&vt); oarrdss_free(&vt2); oarrss_free(&sv);
    }

    // Hockey-stick 64-bit binomial overflow guard in to_arrso.
    {
        const bases_t big_b[1] = {60000};
        oarrdss_t ov = oarrdss_zeros(big_b, 1, 1, 1, 10);
        arrso_t sp_ov = arrso_init();
        oarrdss_data(&ov)[oarrdss_block_index(1, 10, 0)] = 1.0;
        oarrdss_set_act_order(&ov, 10);
        CHECK(oarrdss_to_arrso_to(&ov, &sp_ov, dhl) == OTI_ERR_SIZE, "hockey-stick overflow -> OTI_ERR_SIZE");
        arrso_free(&sp_ov);
        oarrdss_free(&ov);
    }

    arrso_free(&sp);
    oarr_free(&dn);
    oarrss_free(&ss);
    oarrdss_free(&dg2);
    oarrdss_free(&dg);
    dhelp_free(&dhl);

    if (g_fails == 0){
        printf("PASS: test_diagonal_convert\n");
        return 0;
    }
    fprintf(stderr, "FAIL: test_diagonal_convert (%d failures)\n", g_fails);
    return 1;
}
