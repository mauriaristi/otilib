/* One 2-D matmul of the full SoA arrays (dense and semi-sparse) may compute ranges of its result columns in
 * parallel (oti_soa_matmul_cols()). The result must be that of the serial path for every thread count (same
 * bytes or rounding, see test_matmul_same.h). The reference is a stack of one matrix, which always takes the serial path, and in C order, where
 * the result of a stack has another layout, the same product with one thread. */
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _OPENMP
#include <omp.h>
#endif

#include "oti/core/exec.h"
#include "oti/core/lapack.h"
#include "oti/dense.h"
#include "oti/full/dense/soa/kernels.h"
#include "oti/semisparse.h"
#include "test_matmul_same.h"

#define CHECK(c, name) do { if (!(c)){ \
    fprintf(stderr, "FAILED: %s (line %d)\n", name, __LINE__); n_failed++; } } while (0)

static int n_failed = 0;
static uint64_t g_seed = 88172645463325252ULL;
static dhelpl_t dhl;

enum { DENSE_BLOCKS, REAL_ONLY, ONE_DIRECTION, HALF_ZERO, N_FILLS };


// *******************************************************************************************************
// Uniform in (-1, 1).
static double rnd(void){

    g_seed ^= g_seed << 13;
    g_seed ^= g_seed >> 7;
    g_seed ^= g_seed << 17;

    return (double)(g_seed >> 11) / 4503599627370496.0 - 1.0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void set_threads(int n){

#ifdef _OPENMP
    omp_set_num_threads(n);
#else
    (void)n;
#endif

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Fills nb compact blocks of len reals.
static void fill(coeff_t* x, size_t nb, size_t len, int kind){

    size_t b, e;

    for (b = 0; b < nb; b++){

        int zero = (kind == REAL_ONLY && b > 0) || (kind == ONE_DIRECTION && b > 1)
                   || (kind == HALF_ZERO && b % 2 == 1);

        for (e = 0; e < len; e++){
            x[b * len + e] = zero ? 0.0 : rnd();
        }

    }

    x[1] = -0.0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compares a * b with the serial path: into a new result, a reused one full of NaN, and a itself.
static void check_dense(bases_t ka, ord_t ma, bases_t kb, ord_t mb, const int64_t* d, int32_t layout,
                        int kind, const char* label){

    static const int TH[] = {1, 2, 3, 8};
    int64_t sa2[2] = {d[0], d[1]}, sb2[2] = {d[1], d[2]}, sa3[3] = {1, d[0], d[1]};
    oarr_t a = oarr_init(), b = oarr_init(), a1 = oarr_init(), ref = oarr_init(), r = oarr_init();
    oarr_t alias = oarr_init();
    size_t it, i, n;

    CHECK(oarr_zeros_nd_to(ka, 2, sa2, layout, ma, &a) == OTI_OK
          && oarr_zeros_nd_to(kb, 2, sb2, layout, mb, &b) == OTI_OK
          && oarr_zeros_nd_to(ka, 3, sa3, layout, ma, &a1) == OTI_OK, label);
    fill(oarr_data(&a), (size_t)a.blocks.shape[0], (size_t)(d[0] * d[1]), kind);
    fill(oarr_data(&b), (size_t)b.blocks.shape[0], (size_t)(d[1] * d[2]), DENSE_BLOCKS);
    memcpy(oarr_data(&a1), oarr_data(&a),
           (size_t)a.blocks.shape[0] * (size_t)(d[0] * d[1]) * sizeof(coeff_t));
    oarr_set_act_order(&a, (kind == REAL_ONLY) ? 0 : ma);
    oarr_set_act_order(&a1, (kind == REAL_ONLY) ? 0 : ma);
    oarr_set_act_order(&b, mb);

    set_threads(1);
    CHECK(oarr_matmul_OO_to((layout == ND_LAYOUT_C) ? &a : &a1, &b, &ref, dhl) == OTI_OK, label);
    n = (size_t)ref.blocks.shape[0] * (size_t)(d[0] * d[2]);

    for (it = 0; it < sizeof(TH) / sizeof(TH[0]); it++){

        set_threads(TH[it]);
        CHECK(oarr_matmul_OO_to(&a, &b, &r, dhl) == OTI_OK && r.blocks.shape[0] == ref.blocks.shape[0]
              && oarr_act_order(&r) == oarr_act_order(&ref)
              && matmul_same(oarr_data(&r), oarr_data(&ref), n, (size_t)d[1]), label);

        for (i = 0; i < n; i++){
            oarr_data(&r)[i] = NAN;
        }

        CHECK(oarr_matmul_OO_to(&a, &b, &r, dhl) == OTI_OK
              && matmul_same(oarr_data(&r), oarr_data(&ref), n, (size_t)d[1]), label);
        oarr_free(&r);

        // A copy can have another layout than its source: the first pass, with one thread, is the reference.
        CHECK(oarr_copy_to(&a, &r) == OTI_OK && oarr_matmul_OO_to(&r, &b, &r, dhl) == OTI_OK, label);

        if (it == 0){
            CHECK(oarr_copy_to(&r, &alias) == OTI_OK, label);
        }

        CHECK(matmul_same(oarr_data(&r), oarr_data(&alias), n, (size_t)d[1])
              && (layout == ND_LAYOUT_C || matmul_same(oarr_data(&r), oarr_data(&ref), n, (size_t)d[1])),
              label);
        oarr_free(&r);

    }

    oarr_free(&alias);
    oarr_free(&ref);
    oarr_free(&a1);
    oarr_free(&b);
    oarr_free(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The same for semi-sparse arrays, whose operands may have different bases.
static void check_semisparse(const bases_t* ba, bases_t ka, ord_t ma, const bases_t* bb, bases_t kb, ord_t mb,
                             const int64_t* d, int32_t layout, int kind, const char* label){

    static const int TH[] = {1, 2, 3, 8};
    int64_t sa2[2] = {d[0], d[1]}, sb2[2] = {d[1], d[2]}, sa3[3] = {1, d[0], d[1]};
    oarrss_t a = oarrss_init(), b = oarrss_init(), a1 = oarrss_init(), ref = oarrss_init(), r = oarrss_init();
    oarrss_t alias = oarrss_init();
    size_t it, i, n;

    CHECK(oarrss_zeros_nd_to(ba, ka, 2, sa2, layout, ma, &a) == OTI_OK
          && oarrss_zeros_nd_to(bb, kb, 2, sb2, layout, mb, &b) == OTI_OK
          && oarrss_zeros_nd_to(ba, ka, 3, sa3, layout, ma, &a1) == OTI_OK, label);
    fill(oarrss_data(&a), (size_t)a.blocks.shape[0], (size_t)(d[0] * d[1]), kind);
    fill(oarrss_data(&b), (size_t)b.blocks.shape[0], (size_t)(d[1] * d[2]), DENSE_BLOCKS);
    memcpy(oarrss_data(&a1), oarrss_data(&a),
           (size_t)a.blocks.shape[0] * (size_t)(d[0] * d[1]) * sizeof(coeff_t));
    oarrss_set_act_order(&a, (kind == REAL_ONLY) ? 0 : ma);
    oarrss_set_act_order(&a1, (kind == REAL_ONLY) ? 0 : ma);
    oarrss_set_act_order(&b, mb);

    set_threads(1);
    CHECK(oarrss_matmul_OO_to((layout == ND_LAYOUT_C) ? &a : &a1, &b, &ref, dhl) == OTI_OK, label);
    n = (size_t)ref.blocks.shape[0] * (size_t)(d[0] * d[2]);

    for (it = 0; it < sizeof(TH) / sizeof(TH[0]); it++){

        set_threads(TH[it]);
        CHECK(oarrss_matmul_OO_to(&a, &b, &r, dhl) == OTI_OK && r.blocks.shape[0] == ref.blocks.shape[0]
              && oarrss_act_order(&r) == oarrss_act_order(&ref)
              && matmul_same(oarrss_data(&r), oarrss_data(&ref), n, (size_t)d[1]), label);

        for (i = 0; i < n; i++){
            oarrss_data(&r)[i] = NAN;
        }

        CHECK(oarrss_matmul_OO_to(&a, &b, &r, dhl) == OTI_OK
              && matmul_same(oarrss_data(&r), oarrss_data(&ref), n, (size_t)d[1]), label);
        oarrss_free(&r);

        // A copy can have another layout than its source: the first pass, with one thread, is the reference.
        CHECK(oarrss_copy_to(&a, &r) == OTI_OK && oarrss_matmul_OO_to(&r, &b, &r, dhl) == OTI_OK, label);

        if (it == 0){
            CHECK(oarrss_copy_to(&r, &alias) == OTI_OK, label);
        }

        CHECK(matmul_same(oarrss_data(&r), oarrss_data(&alias), n, (size_t)d[1])
              && (layout == ND_LAYOUT_C
                  || matmul_same(oarrss_data(&r), oarrss_data(&ref), n, (size_t)d[1])),
              label);
        oarrss_free(&r);

    }

    oarrss_free(&alias);
    oarrss_free(&ref);
    oarrss_free(&a1);
    oarrss_free(&b);
    oarrss_free(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Sizes on both sides of the limits, with OpenBLAS and with Accelerate.
static void test_same_result(void){

    static const int64_t D[][3] = {{8, 8, 8}, {16, 16, 16}, {33, 40, 29}, {64, 64, 64}, {16, 100, 101},
                                   {100, 16, 24}, {70, 90, 1}, {101, 97, 103}, {130, 120, 64},
                                   {150, 150, 131}, {60, 270, 70}};
    static const ord_t ORD[][2] = {{1, 1}, {2, 2}, {3, 1}, {0, 2}, {2, 0}};
    const bases_t b1[4] = {1, 3, 5, 7}, b2[4] = {3, 4, 7, 9}, b3[4] = {2, 4, 6, 8};
    size_t id, io;
    int kind, layout;
    char label[128];

    for (id = 0; id < sizeof(D) / sizeof(D[0]); id++){

        for (io = 0; io < sizeof(ORD) / sizeof(ORD[0]); io++){

            // Zero blocks and C order do not depend on the orders: they take turns.
            kind   = (int)((id + io) % N_FILLS);
            layout = ((id + io) % 3 == 0) ? ND_LAYOUT_C : ND_LAYOUT_F;
            snprintf(label, sizeof(label), "%dx%dx%d orders %d %d fill %d layout %d", (int)D[id][0],
                     (int)D[id][1], (int)D[id][2], (int)ORD[io][0], (int)ORD[io][1], kind, layout);

            check_dense(4, ORD[io][0], 4, ORD[io][1], D[id], ND_LAYOUT_F, DENSE_BLOCKS, label);
            check_dense(2, ORD[io][0], 5, ORD[io][1], D[id], layout, kind, label);
            check_semisparse(b1, 4, ORD[io][0], b1, 4, ORD[io][1], D[id], layout, DENSE_BLOCKS, label);
            check_semisparse(b1, 4, ORD[io][0], b2, 3, ORD[io][1], D[id], ND_LAYOUT_F, kind, label);
            check_semisparse(b1, 2, ORD[io][0], b3, 3, ORD[io][1], D[id], layout, DENSE_BLOCKS, label);

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The columns run in parallel for a size inside every limit, and not for a small or a thin product. Without
// this the tests above could compare the serial path with itself.
static void test_plan(void){

    enum { K = 4, M = 2, N = 150, NB = 15 };
    oti_basis_map_t map = {OTI_META_DENSE, K, M, NULL};
    size_t len = (size_t)NB * N * N, i;
    coeff_t *A = (coeff_t*)malloc(len * sizeof(coeff_t)), *R = (coeff_t*)malloc(len * sizeof(coeff_t));
    int done = -1, can;

    if (A == NULL || R == NULL){
        CHECK(0, "plan: memory");
        free(A);
        free(R);
        return;
    }

    fill(A, NB, (size_t)N * N, DENSE_BLOCKS);

    for (i = 0; i < len; i++){
        R[i] = 7.0;
    }

    set_threads(8);

    // The start of the threads is timed once per process: on a loaded machine it can look too expensive. The
    // model is asked with 8 chunks and half of the product's estimated time (about 7.6 ms).
    can = (oti_blas_caps() & (OTI_BLAS_CAP_LOCAL_CONTROL | OTI_BLAS_CAP_OMP_NESTED)) != 0
          && oti_exec_max_workers(NULL) >= 8 && oti_exec_plan(NULL, 8, 1, 3.8e6 / 8.0) >= 8;

    CHECK(oti_soa_matmul_cols(A, 16 * 16, &map, M, A, 16 * 16, &map, M, K, M, 16, 16, 16, R, NULL, dhl, &done)
          == OTI_OK && done == 0 && R[0] == 7.0, "plan: small product stays serial");
    CHECK(oti_soa_matmul_cols(A, N * N, &map, M, A, N, &map, M, K, M, N, N, 1, R, NULL, dhl, &done) == OTI_OK
          && done == 0 && R[0] == 7.0, "plan: matrix times vector stays serial");
    CHECK(oti_soa_matmul_cols(A, N * N, &map, M, A, N * N, &map, M, K, M, N, N, N, R, NULL, dhl, &done)
          == OTI_OK && (done == 1 || !can), "plan: runs in parallel");

    if (!can){
        printf("fewer than 8 workers, busy machine or no control of BLAS threads: columns not tested\n");
    }

    set_threads(1);
    CHECK(oti_soa_matmul_cols(A, N * N, &map, M, A, N * N, &map, M, K, M, N, N, N, R, NULL, dhl, &done)
          == OTI_OK && (done == 0 || !can || oti_exec_max_workers(NULL) > 1), "plan: one thread is serial");

    free(R);
    free(A);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The kernel skips zero blocks of A: one nonzero entry anywhere must be enough to keep a block. A has it in
// its derivative block only and B is the identity, so the product is A.
static void test_single_nonzero(void){

    enum { M = 5, N = 8 };
    oarr_t a = oarr_init(), b = oarr_init(), r = oarr_init();
    int e, i, fails = 0;

    CHECK(oarr_zeros_to(1, M, N, 1, &a) == OTI_OK && oarr_zeros_to(1, N, N, 1, &b) == OTI_OK,
          "single: alloc");
    oarr_set_act_order(&a, 1);

    for (i = 0; i < N; i++){
        oarr_data(&b)[i * N + i] = 1.0;
    }

    for (e = 0; e < M * N; e++){

        oarr_data(&a)[M * N + e] = 3.0;
        fails += oarr_matmul_OO_to(&a, &b, &r, dhl) != OTI_OK || oarr_data(&r)[M * N + e] != 3.0;
        oarr_data(&a)[M * N + e] = 0.0;

    }

    CHECK(fails == 0, "single nonzero entry of a block");
    oarr_free(&r);
    oarr_free(&b);
    oarr_free(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    const oarr_t *a, *ref;
    int fails;
} user_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void* user_thread(void* arg){

    user_t* u = (user_t*)arg;
    size_t n = (size_t)u->ref->blocks.shape[0] * (size_t)oarr_size(u->ref);
    int it;

    set_threads(4);

    for (it = 0; it < 5; it++){

        oarr_t r = oarr_init();

        if (oarr_matmul_OO_to(u->a, u->a, &r, dhl) != OTI_OK
            || !matmul_same(oarr_data(&r), oarr_data(u->ref), n, (size_t)u->a->blocks.shape[2])){
            u->fails++;
        }

        oarr_free(&r);

    }

    return NULL;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The same product from several threads of the user at once.
static void test_concurrent(void){

    enum { NT = 4 };
    int64_t sh[2] = {150, 150};
    oarr_t a = oarr_init(), ref = oarr_init();
    pthread_t th[NT];
    user_t u[NT];
    int t;

    CHECK(oarr_zeros_nd_to(4, 2, sh, ND_LAYOUT_F, 2, &a) == OTI_OK, "concurrent: alloc");
    fill(oarr_data(&a), (size_t)a.blocks.shape[0], 150 * 150, DENSE_BLOCKS);
    oarr_set_act_order(&a, 2);
    set_threads(1);
    CHECK(oarr_matmul_OO_to(&a, &a, &ref, dhl) == OTI_OK, "concurrent: reference");

    for (t = 0; t < NT; t++){
        u[t].a = &a;
        u[t].ref = &ref;
        u[t].fails = 0;
        CHECK(pthread_create(&th[t], NULL, user_thread, &u[t]) == 0, "pthread_create");
    }

    for (t = 0; t < NT; t++){
        pthread_join(th[t], NULL);
        CHECK(u[t].fails == 0, "concurrent: same result");
    }

    oarr_free(&ref);
    oarr_free(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load("", &dhl);

    test_plan();
    test_same_result();
    test_single_nonzero();
    test_concurrent();

    dhelp_free(&dhl);
    oti_exec_shutdown();

    if (n_failed == 0){
        printf("All parallel matmul tests passed.\n");
    }

    return n_failed != 0;

}
// -------------------------------------------------------------------------------------------------------
