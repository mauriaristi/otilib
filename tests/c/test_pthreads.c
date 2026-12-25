/* Phase P concurrency and pthreads worker-pool stress suite.
 *
 * Runs on every build (serial, OpenMP, pthreads):
 *   1. Multi-host-thread concurrent submission (8 hosts x 100 loops) + TLS last-error isolation
 *   2. Queue saturation (72 concurrent host threads > OE_POOL_QUEUE_CAP = 64)
 *   3. Nested submission from inside worker threads
 *   4. Bit-identical determinism across nthreads {1, 2, 3, 4, 8} and SERIAL vs DEFAULT
 *      (nd_reduce, nd_binary_to, nd_unary_to, oarr_mul_OO_to, oarrss_mul_OO_to)
 *   5. Concurrent dhelp_get_multtabl() and sshelp_get_pair() cache stress without OpenMP
 *   6. CAS buffer retain/release vs nd_grow() stress
 *   7. Mocked BLAS provider worker-local thread scopes under oti_parallel_for_blas()
 *   8. Pool shutdown / re-init cycles with dense + semi-sparse TLS workspace teardown
 *   9. Pool init-failure -> serial fallback (oti_exec_test_fail_pool_init)
 *  10. pthread_atfork() child re-creation (pthreads build, non-TSan)
 */
#if !defined(__APPLE__) && !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <limits.h>
#include <math.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32)
#include <sys/wait.h>
#include <unistd.h>
#endif

#include <oti/core.h>
#include <oti/core/exec.h>
#include <oti/core/lapack.h>
#include <oti/dense.h>
#include <oti/real/ndarray.h>
#include <oti/semisparse.h>

#if defined(__has_feature)
#if __has_feature(thread_sanitizer)
#define PT_UNDER_TSAN 1
#endif
#endif
#if !defined(PT_UNDER_TSAN) && defined(__SANITIZE_THREAD__)
#define PT_UNDER_TSAN 1
#endif
#ifndef PT_UNDER_TSAN
#define PT_UNDER_TSAN 0
#endif

#if defined(OTI_PARALLEL_PTHREADS)
#define PT_BUILD_PTHREADS 1
#else
#define PT_BUILD_PTHREADS 0
#endif

static int n_failed = 0;

static void check(int cond, const char* name){
    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }
}

static uint64_t pt_mix64(uint64_t a, uint64_t b){
    uint64_t z = a * 0x9E3779B97F4A7C15ULL + b + 0x632BE59BD9B4E019ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

static int pt_bits_equal(const double* a, const double* b, int64_t n){
    return memcmp(a, b, (size_t)n * sizeof(double)) == 0;
}

/* ============================================================================
 * 1. Multi-host-thread concurrent submission + TLS last-error isolation
 * ============================================================================ */

#define MH_HOSTS 8
#define MH_LOOPS 100
#define MH_CHUNKS 128

typedef struct {
    int64_t n;
    int     ran[MH_CHUNKS];
    int     fail_at;
    int     fail_status;
} mh_loop_t;

static int mh_chunk_fn(void* arg, int64_t c, int32_t worker){
    mh_loop_t* L = (mh_loop_t*)arg;
    (void)worker;
    __atomic_fetch_add(&L->ran[c], 1, __ATOMIC_RELAXED);
    if (L->fail_at >= 0 && c >= L->fail_at && (c == L->fail_at || (c % 5) == 0)){
        return (c == L->fail_at) ? L->fail_status : OTI_ERR_SIZE;
    }
    return OTI_OK;
}

typedef struct {
    int id;
    int ok;
} mh_host_arg_t;

static void* mh_host_main(void* vp){
    mh_host_arg_t* a = (mh_host_arg_t*)vp;
    static const int32_t nts[] = {0, 1, 2, 3, 4, 8};
    int my_err = -100 - a->id;
    int it;

    a->ok = 1;
    oti_ctx_set_error(NULL, my_err, "mh_host", NULL);

    for (it = 0; it < MH_LOOPS; it++){
        oti_ctx ctx;
        mh_loop_t L;
        uint64_t h = pt_mix64((uint64_t)a->id, (uint64_t)it);
        int64_t nch = 1 + (int64_t)(h % MH_CHUNKS);
        int has_fail = (it % 3) == 0;
        int st, c;

        oti_ctx_init(&ctx);
        ctx.exec.backend  = OTI_BACKEND_DEFAULT;
        ctx.exec.nthreads = nts[h % 6];

        memset(&L, 0, sizeof(L));
        L.n           = nch;
        L.fail_at     = has_fail ? (int)((h >> 8) % (uint64_t)nch) : -1;
        L.fail_status = OTI_ERR_INDEX;

        st = oti_parallel_for(&ctx, nch, mh_chunk_fn, &L);
        if (has_fail){
            if (st != OTI_ERR_INDEX){
                a->ok = 0;
            }
            for (c = 0; c <= L.fail_at; c++){
                if (L.ran[c] != 1){
                    a->ok = 0;
                }
            }
            for (c = L.fail_at + 1; c < nch; c++){
                if (L.ran[c] > 1){
                    a->ok = 0;
                }
            }
        } else {
            if (st != OTI_OK){
                a->ok = 0;
            }
            for (c = 0; c < nch; c++){
                if (L.ran[c] != 1){
                    a->ok = 0;
                }
            }
        }
    }

    if (oti_ctx_last_error(NULL, NULL, NULL) != my_err){
        a->ok = 0;
    }

    return NULL;
}

static void test_multi_host_submission(void){
    pthread_t th[MH_HOSTS];
    mh_host_arg_t args[MH_HOSTS];
    int i, ok = 1;

    for (i = 0; i < MH_HOSTS; i++){
        args[i].id = i;
        args[i].ok = 0;
        if (pthread_create(&th[i], NULL, mh_host_main, &args[i]) != 0){
            ok = 0;
        }
    }
    for (i = 0; i < MH_HOSTS; i++){
        pthread_join(th[i], NULL);
        ok = ok && args[i].ok;
    }
    check(ok, "pthreads: 8 concurrent host threads x 100 loops + TLS last-error isolation");
}

/* ============================================================================
 * 2. Queue saturation (72 hosts > OE_POOL_QUEUE_CAP = 64)
 * ============================================================================ */

#define SAT_HOSTS  72
#define SAT_CHUNKS 32

typedef struct {
    int ran[SAT_CHUNKS];
} sat_loop_t;

static int sat_chunk_fn(void* arg, int64_t c, int32_t worker){
    sat_loop_t* L = (sat_loop_t*)arg;
    volatile uint64_t s = 0;
    int i;
    (void)worker;
    for (i = 0; i < 200; i++){
        s += (uint64_t)i;
    }
    __atomic_fetch_add(&L->ran[c], 1, __ATOMIC_RELAXED);
    return OTI_OK;
}

/* Portable barrier (macOS lacks pthread_barrier_t). */
typedef struct {
    pthread_mutex_t lock;
    pthread_cond_t  cv;
    int             count;
    int             target;
    int             gen;
} pt_barrier_t;

static void pt_barrier_init(pt_barrier_t* b, int target){
    pthread_mutex_init(&b->lock, NULL);
    pthread_cond_init(&b->cv, NULL);
    b->count  = 0;
    b->target = target;
    b->gen    = 0;
}

static void pt_barrier_destroy(pt_barrier_t* b){
    pthread_cond_destroy(&b->cv);
    pthread_mutex_destroy(&b->lock);
}

static void pt_barrier_wait(pt_barrier_t* b){
    pthread_mutex_lock(&b->lock);
    int g = b->gen;
    if (++b->count >= b->target){
        b->count = 0;
        b->gen++;
        pthread_cond_broadcast(&b->cv);
    } else {
        while (b->gen == g){
            pthread_cond_wait(&b->cv, &b->lock);
        }
    }
    pthread_mutex_unlock(&b->lock);
}

typedef struct {
    pt_barrier_t* bar;
    int ok;
} sat_arg_t;

static void* sat_host_main(void* vp){
    sat_arg_t* a = (sat_arg_t*)vp;
    oti_ctx ctx;
    int r;

    oti_ctx_init(&ctx);
    ctx.exec.nthreads = 4;
    a->ok = 1;

    pt_barrier_wait(a->bar);

    for (r = 0; r < 5; r++){
        sat_loop_t L;
        int c;
        memset(&L, 0, sizeof(L));
        if (oti_parallel_for(&ctx, SAT_CHUNKS, sat_chunk_fn, &L) != OTI_OK){
            a->ok = 0;
        }
        for (c = 0; c < SAT_CHUNKS; c++){
            if (L.ran[c] != 1){
                a->ok = 0;
            }
        }
    }
    return NULL;
}

static void test_queue_saturation(void){
    pt_barrier_t bar;
    pthread_t th[SAT_HOSTS];
    sat_arg_t args[SAT_HOSTS];
    int i, ok = 1;

    pt_barrier_init(&bar, SAT_HOSTS);
    for (i = 0; i < SAT_HOSTS; i++){
        args[i].bar = &bar;
        args[i].ok  = 0;
        if (pthread_create(&th[i], NULL, sat_host_main, &args[i]) != 0){
            ok = 0;
        }
    }
    for (i = 0; i < SAT_HOSTS; i++){
        pthread_join(th[i], NULL);
        ok = ok && args[i].ok;
    }
    pt_barrier_destroy(&bar);
    check(ok, "pthreads: queue saturation (72 concurrent hosts > 64 queue slots, zero deadlock)");
}

/* ============================================================================
 * 3. Nested submission from inside pool workers
 * ============================================================================ */

typedef struct {
    int ran[16];
    int ok;
} nest_inner_t;

static int nest_inner_fn(void* arg, int64_t c, int32_t worker){
    nest_inner_t* in = (nest_inner_t*)arg;
    if (worker != 0){
        in->ok = 0;
    }
    in->ran[c]++;
    return OTI_OK;
}

typedef struct {
    oti_ctx* ctx;
    int      outer_parallel;
    int      ok;
} nest_outer_t;

static int nest_outer_fn(void* arg, int64_t c, int32_t worker){
    nest_outer_t* out = (nest_outer_t*)arg;
    nest_inner_t in;
    int k;
    (void)c;
    (void)worker;
    memset(&in, 0, sizeof(in));
    in.ok = 1;
    if ((out->outer_parallel && oti_exec_in_parallel() != 1)
        || oti_exec_max_workers(out->ctx) != 1
        || oti_exec_plan(out->ctx, INT64_C(1) << 28, 4096, 1.0) != 0){
        __atomic_store_n(&out->ok, 0, __ATOMIC_RELAXED);
        return OTI_OK;
    }
    if (oti_parallel_for(out->ctx, 16, nest_inner_fn, &in) != OTI_OK || !in.ok){
        __atomic_store_n(&out->ok, 0, __ATOMIC_RELAXED);
        return OTI_OK;
    }
    for (k = 0; k < 16; k++){
        if (in.ran[k] != 1){
            __atomic_store_n(&out->ok, 0, __ATOMIC_RELAXED);
        }
    }
    return OTI_OK;
}

static void test_nested_in_worker(void){
    oti_ctx ctx;
    nest_outer_t out;
    oti_ctx_init(&ctx);
    ctx.exec.nthreads  = 4;
    out.ctx            = &ctx;
    out.outer_parallel = (oti_exec_max_workers(&ctx) > 1);
    out.ok             = 1;
    check(oti_parallel_for(&ctx, 24, nest_outer_fn, &out) == OTI_OK && out.ok
              && oti_exec_in_parallel() == 0,
          "pthreads: nested submission runs inline (in_parallel=1, max_workers=1, plan=0)");
}

/* ============================================================================
 * 4. Bit-identical determinism across nthreads {1, 2, 3, 4, 8} & SERIAL/DEFAULT
 * ============================================================================ */

static void test_determinism(dhelpl_t dhl){
    static const int32_t nts[] = {1, 2, 3, 4, 8};
    const int64_t n = 100000;
    const int64_t shape1[1] = {n};
    ndarr_t a, b, ref_add, ref_mul, ref_sin, ref_sum, out;
    double *da, *db;
    int64_t i;
    int t, ok = 1;
    oti_ctx sctx, pctx;

    oti_ctx_init(&sctx);
    sctx.exec.backend = OTI_BACKEND_SERIAL;

    if (nd_zeros(&sctx, 1, shape1, ND_LAYOUT_C, &a) != OTI_OK
        || nd_zeros(&sctx, 1, shape1, ND_LAYOUT_C, &b) != OTI_OK){
        check(0, "pthreads: determinism alloc");
        return;
    }
    da = (double*)a.data;
    db = (double*)b.data;
    for (i = 0; i < n; i++){
        da[i] = sin((double)i * 0.0013) + 1.5;
        db[i] = cos((double)i * 0.0029) - 0.3;
    }

    ok = ok && nd_binary(&sctx, ND_OP_ADD, &a, &b, &ref_add) == OTI_OK;
    ok = ok && nd_binary(&sctx, ND_OP_MUL, &a, &b, &ref_mul) == OTI_OK;
    ok = ok && nd_unary(&sctx, ND_FN_SIN, &a, &ref_sin) == OTI_OK;
    ok = ok && nd_reduce(&sctx, ND_RED_SUM, &a, 0, NULL, 0, 0, &ref_sum) == OTI_OK;

    for (t = 0; t < 5 && ok; t++){
        oti_ctx_init(&pctx);
        pctx.exec.backend  = OTI_BACKEND_DEFAULT;
        pctx.exec.nthreads = nts[t];

        ok = ok && nd_binary(&pctx, ND_OP_ADD, &a, &b, &out) == OTI_OK
             && pt_bits_equal((const double*)out.data, (const double*)ref_add.data, n);
        nd_release(&out);

        ok = ok && nd_binary(&pctx, ND_OP_MUL, &a, &b, &out) == OTI_OK
             && pt_bits_equal((const double*)out.data, (const double*)ref_mul.data, n);
        nd_release(&out);

        ok = ok && nd_unary(&pctx, ND_FN_SIN, &a, &out) == OTI_OK
             && pt_bits_equal((const double*)out.data, (const double*)ref_sin.data, n);
        nd_release(&out);

        ok = ok && nd_reduce(&pctx, ND_RED_SUM, &a, 0, NULL, 0, 0, &out) == OTI_OK
             && pt_bits_equal((const double*)out.data, (const double*)ref_sum.data, 1);
        nd_release(&out);
    }

    nd_release(&a);
    nd_release(&b);
    nd_release(&ref_add);
    nd_release(&ref_mul);
    nd_release(&ref_sin);
    nd_release(&ref_sum);
    check(ok, "pthreads: bit-identical nd_binary/nd_unary/nd_reduce across SERIAL & nthreads=1,2,3,4,8");

    /* Dense & semi-sparse SoA multiplication (exercises oti_parallel_for on OTI arrays). */
    {
        const uint64_t nr = 64, nc = 64;
        const int64_t sh[2] = {(int64_t)nr, (int64_t)nc};
        const bases_t bases[3] = {1, 2, 3};
        oarr_t da1, da2, dr;
        oarrss_t sa1, sa2, sr;
        int ok_oti = 1;
        oarr_init_empty(&da1);
        oarr_init_empty(&da2);
        oarr_init_empty(&dr);
        oarrss_init_empty(&sa1);
        oarrss_init_empty(&sa2);
        oarrss_init_empty(&sr);
        ok_oti = ok_oti && oarr_zeros_to(3, nr, nc, 2, &da1) == OTI_OK
                 && oarr_zeros_to(3, nr, nc, 2, &da2) == OTI_OK
                 && oarr_zeros_to(3, nr, nc, 2, &dr) == OTI_OK;
        ok_oti = ok_oti && oarrss_zeros_nd_to(bases, 3, 2, sh, ND_LAYOUT_F, 2, &sa1) == OTI_OK
                 && oarrss_zeros_nd_to(bases, 3, 2, sh, ND_LAYOUT_F, 2, &sa2) == OTI_OK
                 && oarrss_zeros_nd_to(bases, 3, 2, sh, ND_LAYOUT_F, 2, &sr) == OTI_OK;
        if (ok_oti){
            for (i = 0; i < (int64_t)(nr * nc); i++){
                oarr_data(&da1)[i]   = 2.5;
                oarr_data(&da2)[i]   = 3.0;
                oarrss_data(&sa1)[i] = 2.5;
                oarrss_data(&sa2)[i] = 3.0;
            }
            ok_oti = ok_oti && oarr_mul_OO_to(&da1, &da2, &dr, dhl) == OTI_OK;
            ok_oti = ok_oti && oarrss_mul_OO_to(&sa1, &sa2, &sr, dhl) == OTI_OK;
            for (i = 0; i < (int64_t)(nr * nc) && ok_oti; i++){
                if (oarr_data(&dr)[i] != 7.5 || oarrss_data(&sr)[i] != 7.5){
                    ok_oti = 0;
                }
            }
        }
        oarr_free(&da1);
        oarr_free(&da2);
        oarr_free(&dr);
        oarrss_free(&sa1);
        oarrss_free(&sa2);
        oarrss_free(&sr);
        check(ok_oti, "pthreads: oarr_mul_OO_to and oarrss_mul_OO_to succeed and match");
    }
}

/* ============================================================================
 * 5. Concurrent dhelp_get_multtabl() and sshelp_get_pair() cache stress
 * ============================================================================ */

#define CACHE_THREADS 8

typedef struct {
    dhelpl_t dhl;
    pt_barrier_t* bar;
    int ok;
} cache_arg_t;

static void* cache_worker(void* vp){
    cache_arg_t* a = (cache_arg_t*)vp;
    int o;
    a->ok = 1;
    pt_barrier_wait(a->bar);

    for (o = 2; o <= 6; o++){
        int os;
        for (os = 1; os <= o / 2; os++){
            const imdir2d_t* t = dhelp_get_multtabl((ord_t)o, (ord_t)os, a->dhl);
            if (t == NULL || t->p_arr == NULL){
                a->ok = 0;
            }
        }
    }

    /* Out-of-range k > Nbasis(p+q) -> exercises sshelp_cache_get_or_build mutex path. */
    {
        sshelp_pair_t p1 = sshelp_get_pair(150, 2, 2, a->dhl);
        sshelp_pair_t p2 = sshelp_get_pair(150, 2, 2, a->dhl);
        sshelp_pair_t p3 = sshelp_get_pair(20, 4, 4, a->dhl);
        if (p1.p_tab != p2.p_tab || p1.stride != sshelp_ndir_order(150, 2)
            || p3.stride != sshelp_ndir_order(20, 4)){
            a->ok = 0;
        }
    }
    return NULL;
}

static void test_cache_concurrency(void){
    dhelpl_t fresh;
    pt_barrier_t bar;
    pthread_t th[CACHE_THREADS];
    cache_arg_t args[CACHE_THREADS];
    int i, ok = 1;

    dhelp_load(NULL, &fresh);
    pt_barrier_init(&bar, CACHE_THREADS);

    for (i = 0; i < CACHE_THREADS; i++){
        args[i].dhl = fresh;
        args[i].bar = &bar;
        args[i].ok  = 0;
        if (pthread_create(&th[i], NULL, cache_worker, &args[i]) != 0){
            ok = 0;
        }
    }
    for (i = 0; i < CACHE_THREADS; i++){
        pthread_join(th[i], NULL);
        ok = ok && args[i].ok;
    }

    pt_barrier_destroy(&bar);
    dhelp_free(&fresh);
    check(ok, "caches: 8 threads concurrently build dhelp_get_multtabl and sshelp_get_pair");
}

/* ============================================================================
 * 6. CAS buffer retain/release stress + live-view blocks nd_grow()
 * ============================================================================ */

#define CAS_READERS 6
#define CAS_ITERS   2000

typedef struct {
    const ndarr_t* root;
    int            ok;
} cas_reader_t;

static void* cas_reader_main(void* vp){
    cas_reader_t* r = (cas_reader_t*)vp;
    int it;
    r->ok = 1;
    for (it = 0; it < CAS_ITERS; it++){
        ndarr_t v;
        if (nd_view_retain(r->root, &v) != OTI_OK){
            r->ok = 0;
            break;
        }
        if (((const double*)v.data)[0] != 42.0){
            r->ok = 0;
        }
        nd_release(&v);
    }
    return NULL;
}

static void test_cas_retain_grow(void){
    const int64_t shape[1] = {16};
    ndarr_t root, held;
    pthread_t th[CAS_READERS];
    cas_reader_t args[CAS_READERS];
    int i, ok = 1;
    int64_t cap = 16 * (int64_t)sizeof(double);

    if (nd_zeros(NULL, 1, shape, ND_LAYOUT_C, &root) != OTI_OK){
        check(0, "cas: root alloc");
        return;
    }
    ((double*)root.data)[0] = 42.0;

    /* Concurrent CAS refcount retain/release across 6 threads (contracts 1.7: single writer). */
    for (i = 0; i < CAS_READERS; i++){
        args[i].root = &root;
        args[i].ok   = 0;
        if (pthread_create(&th[i], NULL, cas_reader_main, &args[i]) != 0){
            ok = 0;
        }
    }
    for (i = 0; i < CAS_READERS; i++){
        pthread_join(th[i], NULL);
        ok = ok && args[i].ok;
    }

    /* Live retained view blocks nd_grow() with OTI_ERR_BUSY; releasing allows growth. */
    if (nd_view_retain(&root, &held) != OTI_OK){
        ok = 0;
    } else {
        ok = ok && (nd_grow(NULL, &root, cap + 64, cap) == OTI_ERR_BUSY);
        ok = ok && (((const double*)held.data)[0] == 42.0);
        nd_release(&held);
    }
    ok = ok && (nd_grow(NULL, &root, cap + 64, cap) == OTI_OK);
    ok = ok && (((const double*)root.data)[0] == 42.0);

    nd_release(&root);
    check(ok, "cas: 6-thread nd_view_retain/nd_release stress + live view blocks nd_grow");
}

/* ============================================================================
 * 7. Mocked BLAS provider worker-local scopes
 * ============================================================================ */

static _Thread_local int pt_tl_blas_threads = 8;
static int pt_enters, pt_exits, pt_bad;

static int pt_fake_set_threads_local(int n){
    int prev = pt_tl_blas_threads;
    pt_tl_blas_threads = n;
    if (n == 1){
        __atomic_fetch_add(&pt_enters, 1, __ATOMIC_RELAXED);
    } else {
        __atomic_fetch_add(&pt_exits, 1, __ATOMIC_RELAXED);
    }
    return prev;
}

static int pt_scope_chunk(void* arg, int64_t c, int32_t worker){
    int fail_at = *(const int*)arg;
    (void)worker;
    if (pt_tl_blas_threads != 1){
        __atomic_fetch_add(&pt_bad, 1, __ATOMIC_RELAXED);
    }
    return (c == fail_at) ? OTI_ERR_INDEX : OTI_OK;
}

static void test_blas_scopes_pthreads(void){
    oti_lapack_provider_t p = *oti_lapack_provider();
    oti_ctx ctx;
    int fail_at = 5;
    int st;

    p.set_threads_local  = (oti_lapack_fn)pt_fake_set_threads_local;
    p.blas_set_threading = NULL;
    p.blas_get_threading = NULL;
    if (oti_lapack_provider_set(&p) != OTI_OK){
        check(0, "pthreads blas scopes: provider accepted");
        return;
    }

    oti_ctx_init(&ctx);
    ctx.exec.nthreads    = 4;
    ctx.exec.blas_policy = OTI_BLAS_SERIAL_IN_REGIONS;

    pt_enters = pt_exits = pt_bad = 0;
    pt_tl_blas_threads = 8;
    st = oti_parallel_for_blas(&ctx, 64, pt_scope_chunk, &fail_at);
    if (oti_exec_max_workers(&ctx) > 1){
        check(st == OTI_ERR_INDEX && pt_bad == 0 && pt_enters > 0 && pt_enters == pt_exits
                  && pt_tl_blas_threads == 8,
              "pthreads: BLAS worker-local scope enter/exit balanced and restored on early failure");
    } else {
        check(st == OTI_ERR_INDEX && pt_enters == 0 && pt_exits == 0 && pt_tl_blas_threads == 8,
              "pthreads: BLAS serial loop skips throttling and leaves caller count intact");
    }

    oti_lapack_provider_set(NULL);
}

/* ============================================================================
 * 8 & 9. Shutdown / re-init cycles and init-failure -> serial fallback
 * ============================================================================ */

static int pt_worker_id_chunk(void* arg, int64_t c, int32_t worker){
    int* out = (int*)arg;
    out[c] = worker;
    return OTI_OK;
}

static void test_shutdown_and_fail_fallback(void){
    oti_ctx ctx;
    int workers[64];
    int cyc, i, ok = 1;

    oti_ctx_init(&ctx);
    ctx.exec.nthreads = 4;

    /* Multiple shutdown / re-init cycles (including double shutdown). */
    for (cyc = 0; cyc < 3; cyc++){
        memset(workers, -1, sizeof(workers));
        ok = ok && oti_parallel_for(&ctx, 64, pt_worker_id_chunk, workers) == OTI_OK;
        for (i = 0; i < 64; i++){
            ok = ok && workers[i] >= 0;
        }
        oti_exec_shutdown();
        oti_exec_shutdown(); /* idempotent */
    }
    check(ok, "pthreads: shutdown / re-init cycles (idempotent double shutdown)");

#if PT_BUILD_PTHREADS
    /* Simulated pool-init failure falls back to serial worker 0. */
    oti_exec_test_fail_pool_init(1);
    memset(workers, -1, sizeof(workers));
    ok = (oti_parallel_for(&ctx, 64, pt_worker_id_chunk, workers) == OTI_OK);
    for (i = 0; i < 64; i++){
        ok = ok && (workers[i] == 0);
    }
    oti_exec_shutdown();
    oti_exec_test_fail_pool_init(0);
    /* Verify normal operation resumes after clearing the hook. */
    ok = ok && (oti_parallel_for(&ctx, 64, pt_worker_id_chunk, workers) == OTI_OK);
    check(ok, "pthreads: init-failure falls back to serial worker 0 and recovers");
#else
    /* Hook is a no-op outside pthreads builds; verify calling it leaves execution intact. */
    oti_exec_test_fail_pool_init(1);
    memset(workers, -1, sizeof(workers));
    ok = (oti_parallel_for(&ctx, 64, pt_worker_id_chunk, workers) == OTI_OK);
    for (i = 0; i < 64; i++){
        ok = ok && (workers[i] >= 0);
    }
    oti_exec_test_fail_pool_init(0);
    check(ok, "pthreads: fail-pool-init hook is a safe no-op outside pthreads builds");
#endif
}

/* ============================================================================
 * 10. pthread_atfork() child pool re-creation (pthreads build, non-TSan)
 * ============================================================================ */

#if PT_BUILD_PTHREADS && !PT_UNDER_TSAN && !defined(_WIN32)
static void test_atfork(void){
    oti_ctx ctx;
    int workers[32];
    pid_t pid;
    int status = 0;

    oti_ctx_init(&ctx);
    ctx.exec.nthreads = 4;

    /* Warm up the pool in parent. */
    if (oti_parallel_for(&ctx, 32, pt_worker_id_chunk, workers) != OTI_OK){
        check(0, "pthreads atfork: parent warmup");
        return;
    }

    pid = fork();
    if (pid < 0){
        check(0, "pthreads atfork: fork()");
        return;
    }
    if (pid == 0){
        int c_ok = (oti_parallel_for(&ctx, 32, pt_worker_id_chunk, workers) == OTI_OK);
        oti_exec_shutdown();
        _exit(c_ok ? 0 : 1);
    }

    if (waitpid(pid, &status, 0) != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0){
        check(0, "pthreads atfork: child recreated pool, ran work, and exited 0");
        return;
    }

    check(oti_parallel_for(&ctx, 32, pt_worker_id_chunk, workers) == OTI_OK,
          "pthreads atfork: child and parent pools work independently after fork()");
}
#endif

int main(void){
    dhelpl_t dhl;

    printf("pthreads build: %d, under TSan: %d\n", PT_BUILD_PTHREADS, PT_UNDER_TSAN);
    dhelp_load(NULL, &dhl);

    test_multi_host_submission();
    test_queue_saturation();
    test_nested_in_worker();
    test_determinism(dhl);
    test_cache_concurrency();
    test_cas_retain_grow();
    test_blas_scopes_pthreads();
    test_shutdown_and_fail_fallback();
#if PT_BUILD_PTHREADS && !PT_UNDER_TSAN && !defined(_WIN32)
    test_atfork();
#else
    printf("skipped: atfork test (not pthreads build, Windows, or under TSan)\n");
#endif

    dhelp_free(&dhl);

    if (n_failed > 0){
        fprintf(stderr, "\n%d check(s) FAILED\n", n_failed);
        return 1;
    }
    printf("\nAll checks passed.\n");
    return 0;
}
