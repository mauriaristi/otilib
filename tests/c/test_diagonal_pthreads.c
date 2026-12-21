// Phase 2 C concurrency & determinism tests for diagonal semi-sparse SoA arrays:
// - Bit-identical determinism across repeated runs above OTI_EXEC_CHUNK_ELEMS = 4096.
// - Concurrent pthread stress test creating, operating on, and freeing independent oarrdss_t arrays.

#include <math.h>
#include <pthread.h>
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

typedef struct {
    int tid;
    int fails;
} worker_arg_t;

static void* stress_worker(void* varg){
    worker_arg_t* w = (worker_arg_t*)varg;
    const bases_t ba[4] = {1, 3, 7, 11};
    const bases_t bb[4] = {2, 3, 7, 13};
    int iter;
    w->fails = 0;

    for (iter = 0; iter < 40; iter++){
        oarrdss_t a = oarrdss_zeros(ba, 4, 8, 8, 4);
        oarrdss_t b = oarrdss_zeros(bb, 4, 8, 8, 4);
        oarrdss_t r = oarrdss_init(), e = oarrdss_init(), mm = oarrdss_init();
        uint64_t i;
        for (i = 0; i < 64; i++){
            oarrdss_data(&a)[i] = 1.2 + 0.01 * (double)((i + w->tid + iter) % 17);
            oarrdss_data(&b)[i] = 0.8 + 0.02 * (double)((i + iter) % 13);
        }
        oarrdss_data(&a)[oarrdss_block_index(4, 1, 1) * 64 + 3] = 0.15;
        oarrdss_data(&b)[oarrdss_block_index(4, 1, 2) * 64 + 5] = 0.12;
        oarrdss_set_act_order(&a, 1);
        oarrdss_set_act_order(&b, 1);

        if (oarrdss_mul_OO_to(&a, &b, &r) != OTI_OK){ w->fails++; }
        if (oarrdss_exp_to(&r, &e) != OTI_OK){ w->fails++; }
        if (oarrdss_matmul_OO_to(&a, &b, &mm) != OTI_OK){ w->fails++; }

        oarrdss_free(&mm);
        oarrdss_free(&e);
        oarrdss_free(&r);
        oarrdss_free(&b);
        oarrdss_free(&a);
    }
    return NULL;
}

static void test_determinism_large(void){
    // N = 5000 > OTI_EXEC_CHUNK_ELEMS (4096) exercises multi-chunk parallel dispatch.
    const bases_t b[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    int64_t sh[2] = {50, 100};
    oarrdss_t a = oarrdss_init(), r1 = oarrdss_init(), r2 = oarrdss_init();
    uint64_t e, sz = 5000;
    size_t nbytes;

    CHECK(oarrdss_zeros_nd_to(b, 8, 2, sh, ND_LAYOUT_F, 4, &a) == OTI_OK, "alloc N=5000");
    for (e = 0; e < sz; e++){
        oarrdss_data(&a)[e] = 0.25 + 0.4 * (double)(e % 97) / 97.0;
        oarrdss_data(&a)[oarrdss_block_index(8, 1, (bases_t)(e % 8)) * sz + e] = 0.05;
    }
    oarrdss_set_act_order(&a, 1);

    CHECK(oarrdss_mul_OO_to(&a, &a, &r1) == OTI_OK, "mul run 1");
    CHECK(oarrdss_mul_OO_to(&a, &a, &r2) == OTI_OK, "mul run 2");
    nbytes = (size_t)r1.blocks.shape[0] * (size_t)sz * sizeof(coeff_t);
    CHECK(memcmp(oarrdss_data(&r1), oarrdss_data(&r2), nbytes) == 0, "mul bit-identical");

    CHECK(oarrdss_exp_to(&a, &r1) == OTI_OK, "exp run 1");
    CHECK(oarrdss_exp_to(&a, &r2) == OTI_OK, "exp run 2");
    CHECK(memcmp(oarrdss_data(&r1), oarrdss_data(&r2), nbytes) == 0, "exp bit-identical");

    CHECK(oarrdss_sin_to(&a, &r1) == OTI_OK, "sin run 1");
    CHECK(oarrdss_sin_to(&a, &r2) == OTI_OK, "sin run 2");
    CHECK(memcmp(oarrdss_data(&r1), oarrdss_data(&r2), nbytes) == 0, "sin bit-identical");

    CHECK(oarrdss_asin_to(&a, &r1) == OTI_OK, "asin run 1");
    CHECK(oarrdss_asin_to(&a, &r2) == OTI_OK, "asin run 2");
    CHECK(memcmp(oarrdss_data(&r1), oarrdss_data(&r2), nbytes) == 0, "asin bit-identical");

    // Multi-tile rom_eval_real OUTER (T = 200).
    {
        int64_t psh[1] = {200};
        ndarr_t darr[8], y1, y2;
        const ndarr_t* dptr[8];
        int j, t;
        for (j = 0; j < 8; j++){
            nd_init_empty(&darr[j]);
            CHECK(nd_alloc(NULL, OTI_F64, 1, psh, ND_LAYOUT_C, 0, &darr[j]) == OTI_OK, "alloc d");
            for (t = 0; t < 200; t++){ ((coeff_t*)darr[j].data)[t] = 0.02 * (double)((t + j) % 11); }
            dptr[j] = &darr[j];
        }
        nd_init_empty(&y1); nd_init_empty(&y2);
        CHECK(oarrdss_rom_eval_real_to(&a, b, 8, dptr, OTI_ROM_OUTER, &y1) == OTI_OK, "rom run 1");
        CHECK(oarrdss_rom_eval_real_to(&a, b, 8, dptr, OTI_ROM_OUTER, &y2) == OTI_OK, "rom run 2");
        CHECK(memcmp(y1.data, y2.data, 200 * sz * sizeof(coeff_t)) == 0, "rom outer bit-identical");
        nd_release(&y1); nd_release(&y2);
        for (j = 0; j < 8; j++){ nd_release(&darr[j]); }
    }

    oarrdss_free(&r2);
    oarrdss_free(&r1);
    oarrdss_free(&a);
}

static void test_concurrent_pthreads(void){
    enum { NTHREADS = 4 };
    pthread_t th[NTHREADS];
    worker_arg_t args[NTHREADS];
    int i;

    for (i = 0; i < NTHREADS; i++){
        args[i].tid = i;
        args[i].fails = 0;
        CHECK(pthread_create(&th[i], NULL, stress_worker, &args[i]) == 0, "pthread_create");
    }
    for (i = 0; i < NTHREADS; i++){
        pthread_join(th[i], NULL);
        CHECK(args[i].fails == 0, "worker completed cleanly");
    }
}

int main(void){
    test_determinism_large();
    test_concurrent_pthreads();
    oti_exec_shutdown();

    if (g_fails == 0){
        printf("PASS: test_diagonal_pthreads\n");
        return 0;
    }
    fprintf(stderr, "FAIL: test_diagonal_pthreads (%d failures)\n", g_fails);
    return 1;
}
