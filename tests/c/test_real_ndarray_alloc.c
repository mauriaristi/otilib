/* Tests of the W4 allocation paths of include/oti/real/ndarray/buffer.h (the 7a allocation fix):
 * nd_alloc_extra() (an extra zone in the control block's allocation; small data in the same
 * allocation), ND_ALLOC_SCRATCH (call-local arrays from the calling thread's arena), nd_buffer_extra(),
 * nd_buffer_extra_bytes() and nd_scratch_release().
 *
 * Written by nd-core (the implementer; oracle has no test of these paths, W4 brief). Checks: alignment
 * and disjointness of control block, zone and data; zone lifetime through views and exports; growth
 * (the data moves, the control block and the zone stay); exports refused for scratch arrays; the LIFO
 * reuse of the arena, its overflow to the heap and its regrowth; budgets; failure injection at every
 * allocation; scratch arrays on several threads, with the thread-exit destructor; and, in ASan builds,
 * that a stale use of a released scratch block is reported (forked children). Leaks are checked with
 * ASan / `leaks --atExit` on this executable.
 *
 * W5 (nd-core): the small-array fast path of nd_alloc_extra() / nd_alloc() pinned against the general
 * path (same descriptor, flags, state, sizes, zone; budgets honoured when set; the same statuses for
 * declined requests; failure injection still fires), and the last-reference release (views and
 * exports released in either order; concurrent last releases destroy a buffer exactly once). */
#if !defined(__APPLE__) && !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L   // contracts S23
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <pthread.h>
#if !defined(_WIN32)
#include <unistd.h>
#include <fcntl.h>
#include <sys/wait.h>
#endif
#include <oti/core/exec.h>
#include <oti/real/ndarray/structures.h>
#include <oti/real/ndarray/buffer.h>
#include <oti/real/ndarray/create.h>
#include <oti/real/ndarray/views.h>

#ifdef __has_feature
#if __has_feature(address_sanitizer)
#define TA_ASAN 1
#endif
#endif
#if !defined(TA_ASAN) && defined(__SANITIZE_ADDRESS__)
#define TA_ASAN 1
#endif

// Size of a scratch block in the arena: control block (96 bytes), zone, data, each start 64-aligned.
#define TA_HDR 96

static int n_failed = 0;
static int n_passed = 0;


// *******************************************************************************************************
static void check(int cond, const char* name){

    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        n_passed++;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// 1 when the descriptor is the empty temporary (the state of every output after a failure).
static int is_empty(const ndarr_t* a){

    return a->data == NULL && a->buf == NULL && !(a->flags & ND_RETAINED) && a->ndim == 1 &&
           a->shape[0] == 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int64_t round64(int64_t n){

    return (n + 63) & ~(int64_t)63;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Bytes a scratch block of n data bytes and x zone bytes takes in the arena.
static int64_t block_size(int64_t n, int64_t x){

    return round64(round64(TA_HDR + x) + n);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int scratch_alloc(int64_t n, int32_t flags, ndarr_t* a){

    nd_init_empty(a);

    return nd_alloc(NULL, OTI_F64, 1, &n, ND_LAYOUT_C, ND_ALLOC_SCRATCH | flags, a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void fill(ndarr_t* a, double v){

    int64_t i, n = nd_size(a);

    for (i = 0; i < n; i++){
        ((double*)a->data)[i] = v + (double)i;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int holds(const ndarr_t* a, double v){

    int64_t i, n = nd_size(a);

    for (i = 0; i < n; i++){
        if (((const double*)a->data)[i] != v + (double)i){
            return 0;
        }
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// nd_alloc(): small data shares the control block's allocation, large data does not.
static void test_inline(void){

    int64_t sh[2] = {2, 3}, big = 10000, k;
    ndarr_t a;
    int st;

    nd_init_empty(&a);

    st = nd_alloc(NULL, OTI_F64, 2, sh, ND_LAYOUT_C, 0, &a);
    check(st == OTI_OK && a.data == nd_buffer_base(a.buf) && ((uintptr_t)a.data % 64) == 0,
          "small nd_alloc: data at base, 64-byte aligned");
    check(nd_buffer_nbytes(a.buf) == 48 && nd_buffer_extra(a.buf) == NULL &&
          nd_buffer_extra_bytes(a.buf) == 0, "small nd_alloc: nbytes 48, no zone");
    check((nd_buffer_state(a.buf) & ND_STATE_SCRATCH) == 0 && nd_buffer_refs(a.buf) == 1,
          "small nd_alloc: not scratch, refs 1");
    nd_release(&a);

    // One allocation event for small data, two for large data.
    nd_test_fail_alloc(1);
    st = nd_alloc(NULL, OTI_F64, 2, sh, ND_LAYOUT_C, 0, &a);
    nd_test_fail_alloc(0);
    check(st == OTI_ERR_MEMORY && is_empty(&a), "small nd_alloc: injected failure 1 -> MEMORY, empty");
    nd_test_fail_alloc(2);
    st = nd_alloc(NULL, OTI_F64, 2, sh, ND_LAYOUT_C, 0, &a);
    nd_test_fail_alloc(0);
    check(st == OTI_OK, "small nd_alloc: one allocation (injected failure 2 not reached)");
    nd_release(&a);
    for (k = 1; k <= 2; k++){
        nd_test_fail_alloc(k);
        st = nd_alloc(NULL, OTI_F64, 1, &big, ND_LAYOUT_C, 0, &a);
        nd_test_fail_alloc(0);
        check(st == OTI_ERR_MEMORY && is_empty(&a), "large nd_alloc: injected failure -> MEMORY");
    }
    nd_test_fail_alloc(3);
    st = nd_alloc(NULL, OTI_F64, 1, &big, ND_LAYOUT_C, 0, &a);
    nd_test_fail_alloc(0);
    check(st == OTI_OK && ((uintptr_t)a.data % 64) == 0 && a.data == nd_buffer_base(a.buf),
          "large nd_alloc: two allocations, aligned");
    fill(&a, 1.0);
    check(holds(&a, 1.0), "large nd_alloc: data usable");
    nd_release(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// nd_alloc_extra(): alignment, zero fill, disjointness, every size class, arguments.
static void test_extra(void){

    static const int64_t xs[] = {1, 15, 16, 17, 100, 4000, ND_EXTRA_MAX_BYTES};
    static const int64_t ns[] = {1, 24, 512, 513, 5000};
    int64_t sh3[3] = {3, 2, 2}, st3[3] = {4, 1, 2}, bad3[3] = {5, 1, 2}, x, n, i;
    const char* where = NULL;
    size_t ix, in;
    unsigned char* z;
    void* extra;
    ndarr_t a;
    oti_ctx ctx;
    int st, ok;

    nd_init_empty(&a);

    for (ix = 0; ix < sizeof(xs) / sizeof(xs[0]); ix++){
        for (in = 0; in < sizeof(ns) / sizeof(ns[0]); in++){
            x = xs[ix];
            n = ns[in];
            nd_init_empty(&a);
            extra = (void*)&a;
            st = nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, 0, x, &extra, &a);
            ok = (st == OTI_OK) && extra != NULL && ((uintptr_t)extra % ND_EXTRA_ALIGN) == 0 &&
                 ((uintptr_t)a.data % 64) == 0 && nd_buffer_extra(a.buf) == extra &&
                 nd_buffer_extra_bytes(a.buf) == x;
            check(ok, "nd_alloc_extra: zone aligned to 16, data to 64, queries");
            if (!ok){
                nd_release(&a);
                continue;
            }
            z = (unsigned char*)extra;
            for (i = 0; i < x && z[i] == 0; i++){
            }
            check(i == x, "nd_alloc_extra: zone zero-filled");
            check((const char*)z + x <= (const char*)a.data ||
                  (const char*)a.data + 8 * n <= (const char*)z,
                  "nd_alloc_extra: zone and data disjoint");
            // Fill both completely: an overlap with the control block would show in the state word
            // (and to ASan as an overflow).
            memset(z, 0xA5, (size_t)x);
            fill(&a, 3.0);
            check(nd_buffer_refs(a.buf) == 1 && nd_buffer_nbytes(a.buf) == 8 * n &&
                  holds(&a, 3.0) && z[x - 1] == 0xA5, "nd_alloc_extra: zone and data writable");
            nd_release(&a);
        }
    }

    // extra_bytes 0: no zone; extra may be NULL.
    n = 7;
    extra = (void*)&a;
    st = nd_alloc_extra(NULL, OTI_I64, 1, &n, NULL, ND_LAYOUT_C, ND_ALLOC_ZERO, 0, &extra, &a);
    check(st == OTI_OK && extra == NULL && nd_buffer_extra(a.buf) == NULL && a.dtype == OTI_I64 &&
          ((int64_t*)a.data)[6] == 0, "nd_alloc_extra: extra_bytes 0, ZERO");
    nd_release(&a);
    st = nd_alloc_extra(NULL, OTI_U8, 1, &n, NULL, ND_LAYOUT_C, 0, 32, NULL, &a);
    check(st == OTI_OK && nd_buffer_extra_bytes(a.buf) == 32, "nd_alloc_extra: extra pointer NULL");
    nd_release(&a);

    // Arguments.
    extra = (void*)&a;
    st = nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, 0, -1, &extra, &a);
    check(st == OTI_ERR_ARGUMENT && extra == NULL && is_empty(&a),
          "nd_alloc_extra: extra -1 -> ARGUMENT");
    oti_ctx_clear_error(NULL);
    extra = (void*)&a;
    st = nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, 0, ND_EXTRA_MAX_BYTES + 1, &extra, &a);
    check(st == OTI_ERR_ARGUMENT && extra == NULL && is_empty(&a) &&
          oti_ctx_last_error(NULL, &where, NULL) == OTI_ERR_ARGUMENT && where != NULL &&
          strcmp(where, "nd_alloc_extra") == 0, "nd_alloc_extra: too large -> ARGUMENT, recorded");
    st = nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, 7, 0, 16, &extra, &a);
    check(st == OTI_ERR_ARGUMENT && is_empty(&a), "nd_alloc_extra: bad layout -> ARGUMENT");
    st = nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, 0x40, 16, &extra, &a);
    check(st == OTI_ERR_ARGUMENT && is_empty(&a), "nd_alloc_extra: unknown flag -> ARGUMENT");
    st = nd_alloc_extra(NULL, 99, 1, &n, NULL, ND_LAYOUT_C, 0, 16, &extra, &a);
    check(st == OTI_ERR_DTYPE && is_empty(&a), "nd_alloc_extra: dtype -> DTYPE");
    oti_ctx_init(&ctx);
    ctx.struct_size = 3;
    st = nd_alloc_extra(&ctx, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, 0, 16, &extra, &a);
    check(st == OTI_ERR_ARGUMENT && extra == NULL && is_empty(&a), "nd_alloc_extra: bad context");

    // Strided (dense SoA block layout), F layout, rank 0.
    st = nd_alloc_extra(NULL, OTI_F64, 3, sh3, st3, ND_LAYOUT_F, 0, 48, &extra, &a);
    check(st == OTI_OK && a.strides[0] == 4 && a.strides[1] == 1 && a.strides[2] == 2 &&
          nd_buffer_nbytes(a.buf) == 96 && extra != NULL, "nd_alloc_extra: given strides");
    nd_release(&a);
    st = nd_alloc_extra(NULL, OTI_F64, 3, sh3, bad3, ND_LAYOUT_C, 0, 48, &extra, &a);
    check(st == OTI_ERR_LAYOUT && extra == NULL && is_empty(&a), "nd_alloc_extra: non-compact -> LAYOUT");
    st = nd_alloc_extra(NULL, OTI_F64, 3, sh3, NULL, ND_LAYOUT_F, 0, 48, &extra, &a);
    check(st == OTI_OK && a.strides[0] == 1 && a.strides[1] == 3 && a.strides[2] == 6 &&
          (a.flags & ND_F_CONTIG), "nd_alloc_extra: F layout");
    nd_release(&a);
    st = nd_alloc_extra(NULL, OTI_F64, 0, NULL, st3, ND_LAYOUT_C, 0, 48, &extra, &a);
    check(st == OTI_OK && a.ndim == 0 && nd_buffer_nbytes(a.buf) == 8, "nd_alloc_extra: rank 0");
    nd_release(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The zone lives exactly as long as the buffer: through retained views and exports.
static void test_extra_lifetime(void){

    int64_t n = 10, i;
    ndarr_t a, v, e;
    unsigned char* z;
    void* extra;
    int st, ok;

    nd_init_empty(&a);
    nd_init_empty(&v);
    nd_init_empty(&e);

    st = nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, 0, 200, &extra, &a);
    check(st == OTI_OK, "lifetime: alloc");
    z = (unsigned char*)extra;
    for (i = 0; i < 200; i++){
        z[i] = (unsigned char)i;
    }
    st = nd_view_retain(&a, &v);
    check(st == OTI_OK && nd_buffer_extra(v.buf) == extra, "lifetime: a view sees the zone");
    st = nd_export(&a, 1, &e);
    check(st == OTI_OK, "lifetime: export of a heap array");
    nd_release(&a);
    nd_release(&v);
    z = (unsigned char*)nd_buffer_extra(e.buf);
    ok = (z == extra);
    for (i = 0; ok && i < 200; i++){
        ok = (z[i] == (unsigned char)i);
    }
    check(ok && nd_buffer_refs(e.buf) == 1 && nd_buffer_exports(e.buf) == 1,
          "lifetime: zone intact while the export lives");
    nd_release(&e);

    // nd_wrap buffers have no zone.
    {
        double mem[4] = {1, 2, 3, 4};
        ndarr_t d, w;
        nd_init_empty(&d);
        nd_init_empty(&w);
        nd_wrap_trusted(mem, OTI_F64, 1, &(int64_t){4}, NULL, 1, &d);
        st = nd_wrap(NULL, &d, mem, (int64_t)sizeof(mem), NULL, NULL, &w);
        check(st == OTI_OK && nd_buffer_extra(w.buf) == NULL && nd_buffer_extra_bytes(w.buf) == 0 &&
              !(nd_buffer_state(w.buf) & ND_STATE_SCRATCH), "nd_wrap: no zone, not scratch");
        nd_release(&w);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Growth moves the data, never the control block or the zone (inline -> heap, heap -> heap).
static void grow_case(int32_t flags, int64_t n0, const char* name){

    nd_buffer_t* b;
    unsigned char* z;
    ndarr_t a, v;
    void* extra;
    char msg[160];
    int64_t i;
    int st, ok;

    nd_init_empty(&a);
    nd_init_empty(&v);

    st = nd_alloc_extra(NULL, OTI_F64, 1, &n0, NULL, ND_LAYOUT_C, flags, 64, &extra, &a);
    snprintf(msg, sizeof(msg), "%s: alloc", name);
    check(st == OTI_OK, msg);
    if (st != OTI_OK){
        return;
    }
    b = a.buf;
    z = (unsigned char*)extra;
    memset(z, 0x5A, 64);
    fill(&a, 10.0);

    // A second reference blocks growth.
    nd_init_empty(&v);
    nd_view_retain(&a, &v);
    st = nd_grow(NULL, &a, 100000, 8 * n0);
    snprintf(msg, sizeof(msg), "%s: grow while viewed -> BUSY", name);
    check(st == OTI_ERR_BUSY && a.buf == b, msg);
    nd_release(&v);

    st = nd_grow(NULL, &a, 100000, 8 * n0);
    ok = (st == OTI_OK) && a.buf == b && nd_buffer_extra(a.buf) == extra && a.data == nd_buffer_base(b) &&
         nd_buffer_nbytes(b) == 100000 && ((uintptr_t)a.data % 64) == 0 && holds(&a, 10.0);
    for (i = 0; ok && i < 64; i++){
        ok = (z[i] == 0x5A);
    }
    snprintf(msg, sizeof(msg), "%s: grow to 100000 bytes keeps buffer, zone and data", name);
    check(ok, msg);
    ((double*)a.data)[12499] = 7.0;

    // Heap -> heap under the caller's lock.
    st = nd_buffer_lock_layout(a.buf);
    if (st == OTI_OK){
        st = nd_grow_locked(NULL, &a, 8 * n0 + 8, 8 * n0);
        nd_buffer_unlock_layout(a.buf);
    }
    snprintf(msg, sizeof(msg), "%s: shrink under the lock keeps buffer, zone and data", name);
    check(st == OTI_OK && a.buf == b && nd_buffer_extra(b) == extra && holds(&a, 10.0) &&
          nd_buffer_nbytes(b) == 8 * n0 + 8, msg);
    snprintf(msg, sizeof(msg), "%s: state after growth", name);
    check(nd_buffer_refs(b) == 1 && !(nd_buffer_state(b) & ND_STATE_GROWING) &&
          (nd_buffer_state(b) & ND_STATE_SCRATCH) == ((flags & ND_ALLOC_SCRATCH) ? ND_STATE_SCRATCH : 0),
          msg);
    nd_release(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_growth(void){

    grow_case(0, 24, "growth, inline");
    grow_case(0, 1000, "growth, heap data");
    grow_case(ND_ALLOC_SCRATCH, 24, "growth, scratch");
    check(nd_scratch_release() == OTI_OK, "growth: arena empty after the scratch case");

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Scratch arrays: state, retain, clone, lock, exports refused.
static void test_scratch_basic(void){

    int64_t sh3[3] = {3, 2, 2}, st3[3] = {4, 1, 2};
    uint64_t s;
    ndarr_t a, v, c, e;
    void* extra;
    int st;

    nd_init_empty(&a);
    nd_init_empty(&v);
    nd_init_empty(&c);
    nd_init_empty(&e);

    st = scratch_alloc(16, 0, &a);
    s = nd_buffer_state(a.buf);
    check(st == OTI_OK && (s & ND_STATE_SCRATCH) && (s & ND_STATE_OWNS) && (s & ND_STATE_GROWABLE) &&
          (s & ND_STATE_WRITEABLE) && nd_buffer_refs(a.buf) == 1 && (a.flags & ND_RETAINED) &&
          ((uintptr_t)a.data % 64) == 0, "scratch: state SCRATCH | OWNS | GROWABLE | WRITEABLE");
    check(nd_scratch_release() == OTI_ERR_BUSY, "scratch: nd_scratch_release while alive -> BUSY");

    nd_init_empty(&e);
    st = nd_export(&a, 0, &e);
    check(st == OTI_ERR_BUSY && is_empty(&e) && nd_buffer_refs(a.buf) == 1 &&
          nd_buffer_exports(a.buf) == 0, "scratch: nd_export -> BUSY, nothing changed");
    st = nd_view_retain(&a, &v);
    check(st == OTI_OK && nd_buffer_refs(a.buf) == 2, "scratch: nd_view_retain");
    st = nd_clone(&v, &c);
    check(st == OTI_OK && nd_buffer_refs(a.buf) == 3, "scratch: nd_clone");
    check(nd_buffer_lock_layout(a.buf) == OTI_ERR_BUSY, "scratch: lock refused while shared");
    nd_release(&v);
    nd_release(&c);
    check(nd_buffer_lock_layout(a.buf) == OTI_OK, "scratch: lock taken when unshared");
    nd_buffer_unlock_layout(a.buf);
    nd_release(&a);

    st = nd_alloc_strided(NULL, OTI_F64, 3, sh3, st3, ND_ALLOC_SCRATCH | ND_ALLOC_ZERO, &a);
    check(st == OTI_OK && (nd_buffer_state(a.buf) & ND_STATE_SCRATCH) && a.strides[0] == 4 &&
          ((double*)a.data)[11] == 0.0, "scratch: nd_alloc_strided");
    st = nd_alloc_extra(NULL, OTI_U8, 3, sh3, NULL, ND_LAYOUT_C, ND_ALLOC_SCRATCH, 40, &extra, &v);
    check(st == OTI_OK && extra != NULL && ((uintptr_t)extra % 16) == 0 &&
          (nd_buffer_state(v.buf) & ND_STATE_SCRATCH) && nd_buffer_extra_bytes(v.buf) == 40,
          "scratch: nd_alloc_extra with a zone");
    st = nd_export(&v, 1, &e);
    check(st == OTI_ERR_BUSY && is_empty(&e), "scratch: writeable export -> BUSY");
    nd_release(&v);
    nd_release(&a);
    check(nd_scratch_release() == OTI_OK, "scratch: nd_scratch_release when empty");
    check(nd_scratch_release() == OTI_OK, "scratch: nd_scratch_release twice");

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// LIFO reuse: a released block is reused once the blocks above it are released.
static void test_scratch_lifo(void){

    int64_t bs = block_size(800, 0);
    ndarr_t a, b, c, d, e, f;
    nd_buffer_t* base_a;

    nd_init_empty(&a);
    nd_init_empty(&b);
    nd_init_empty(&c);
    nd_init_empty(&d);
    nd_init_empty(&e);
    nd_init_empty(&f);

    scratch_alloc(100, 0, &a);
    base_a = a.buf;
    scratch_alloc(100, 0, &b);
    scratch_alloc(100, 0, &c);
    check((char*)b.buf - (char*)a.buf == bs && (char*)c.buf - (char*)b.buf == bs,
          "lifo: consecutive blocks are adjacent");
    fill(&a, 1.0);
    fill(&b, 2.0);
    fill(&c, 3.0);
    nd_release(&b);
    scratch_alloc(100, 0, &d);
    check((char*)d.buf - (char*)c.buf == bs, "lifo: a released middle block is not reused yet");
    check(holds(&a, 1.0) && holds(&c, 3.0), "lifo: neighbours intact");
    nd_release(&d);
    nd_release(&c);
    scratch_alloc(100, 0, &e);
    check((char*)e.buf - (char*)a.buf == bs, "lifo: c, d and the released b popped together");
    nd_release(&a);
    check(nd_scratch_release() == OTI_ERR_BUSY, "lifo: e alive -> BUSY");
    nd_release(&e);
    scratch_alloc(3, 0, &f);
    check(f.buf == base_a, "lifo: an empty arena restarts at its base");
    nd_release(&f);
    check(nd_scratch_release() == OTI_OK, "lifo: arena freed");

    // A new arena after nd_scratch_release().
    check(scratch_alloc(5, ND_ALLOC_ZERO, &a) == OTI_OK && ((double*)a.data)[4] == 0.0,
          "lifo: arena re-created");
    nd_release(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Reuse returns dirty memory: ND_ALLOC_ZERO and the zone are still zero-filled.
static void test_scratch_reuse(void){

    nd_buffer_t* first;
    unsigned char* z;
    void* extra;
    ndarr_t a;
    int64_t n = 64, i;
    int ok;

    nd_init_empty(&a);

    nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, ND_ALLOC_SCRATCH, 32, &extra, &a);
    first = a.buf;
    fill(&a, 7.0);
    memset(extra, 0xFF, 32);
    nd_release(&a);
    nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, ND_ALLOC_SCRATCH | ND_ALLOC_ZERO, 32,
                   &extra, &a);
    z = (unsigned char*)extra;
    ok = (a.buf == first);
    for (i = 0; ok && i < 64; i++){
        ok = (((double*)a.data)[i] == 0.0);
    }
    for (i = 0; ok && i < 32; i++){
        ok = (z[i] == 0);
    }
    check(ok, "reuse: same block, data zeroed (ZERO), zone zeroed");
    nd_release(&a);
    check(nd_scratch_release() == OTI_OK, "reuse: arena freed");

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A full arena overflows to the heap (still scratch), and grows when it is next empty.
static void test_scratch_overflow(void){

    int64_t bs = block_size(16000, 0), big = 40000;
    int order[10] = {2, 0, 9, 5, 1, 8, 3, 7, 4, 6};
    ndarr_t a[10], e, l;
    int k, ok = 1, adj = 1;

    nd_init_empty(&e);
    nd_init_empty(&l);

    for (k = 0; k < 10; k++){
        ok = ok && scratch_alloc(2000, 0, &a[k]) == OTI_OK &&
             (nd_buffer_state(a[k].buf) & ND_STATE_SCRATCH) && ((uintptr_t)a[k].data % 64) == 0;
        fill(&a[k], 100.0 * k);
    }
    check(ok, "overflow: ten 16 kB scratch arrays (the first arena is 16 kB)");

    nd_init_empty(&e);
    check(nd_export(&a[9], 0, &e) == OTI_ERR_BUSY,
          "overflow: a heap-fallback scratch array is not exported");
    for (k = 0; k < 10; k++){
        ok = ok && holds(&a[k], 100.0 * k);
    }
    check(ok, "overflow: every array intact");
    for (k = 0; k < 10; k++){
        nd_release(&a[order[k]]);
    }

    // The arena grew to what the ten wanted: four now sit side by side.
    for (k = 0; k < 4; k++){
        scratch_alloc(2000, 0, &a[k]);
    }
    for (k = 1; k < 4; k++){
        adj = adj && ((char*)a[k].buf - (char*)a[k - 1].buf == bs);
    }
    check(adj, "overflow: the arena grew when it emptied");
    for (k = 3; k >= 0; k--){
        nd_release(&a[k]);
    }

    // Larger than a scratch block: heap, still scratch; the arena holds nothing.
    check(scratch_alloc(big, 0, &l) == OTI_OK && (nd_buffer_state(l.buf) & ND_STATE_SCRATCH),
          "overflow: a 320 kB scratch array comes from the heap");
    fill(&l, 5.0);
    check(nd_scratch_release() == OTI_OK && holds(&l, 5.0),
          "overflow: nd_scratch_release while only heap scratch arrays live");
    check(nd_export(&l, 0, &e) == OTI_ERR_BUSY, "overflow: large scratch array not exported");
    nd_release(&l);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Growth is charged like allocation: a scratch buffer stays scratch, so growing it is checked against
// max_temp_bytes as well (checker W4 finding 1: temp cap 64, alloc cap 4096, a one-element scratch array
// grown to 1024 bytes was accepted). Both entry points; the old buffer and data survive a rejection.
static void test_budgets_growth(void){

    int64_t n1 = 1;
    const char* where = NULL;
    nd_buffer_t* b;
    void* base;
    oti_ctx ctx;
    ndarr_t a;
    int st;

    nd_init_empty(&a);
    oti_ctx_init(&ctx);
    ctx.max_alloc_bytes = 4096;
    ctx.max_temp_bytes = 64;

    st = nd_alloc(&ctx, OTI_F64, 1, &n1, ND_LAYOUT_C, ND_ALLOC_SCRATCH, &a);
    check(st == OTI_OK, "budgets, growth: scratch alloc of 8 bytes under a 64-byte temp cap");
    if (st != OTI_OK){
        return;
    }
    b = a.buf;
    base = a.data;
    ((double*)a.data)[0] = 3.5;

    st = nd_grow(&ctx, &a, 1024, 8);
    check(st == OTI_ERR_MEMORY && oti_ctx_last_error(&ctx, &where, NULL) == OTI_ERR_MEMORY &&
          strcmp(where, "nd_grow") == 0,
          "budgets, growth: nd_grow of scratch to 1024 > temp cap -> MEMORY");
    check(a.buf == b && a.data == base && nd_buffer_nbytes(b) == 8 && ((double*)a.data)[0] == 3.5 &&
          !(nd_buffer_state(b) & ND_STATE_GROWING) && nd_buffer_refs(b) == 1,
          "budgets, growth: rejected nd_grow keeps buffer, data and state");

    st = nd_buffer_lock_layout(a.buf);
    if (st == OTI_OK){
        st = nd_grow_locked(&ctx, &a, 1024, 8);
        nd_buffer_unlock_layout(a.buf);
    }
    check(st == OTI_ERR_MEMORY && oti_ctx_last_error(&ctx, &where, NULL) == OTI_ERR_MEMORY &&
          strcmp(where, "nd_grow_locked") == 0,
          "budgets, growth: nd_grow_locked of scratch to 1024 > temp cap -> MEMORY");
    check(a.buf == b && a.data == base && nd_buffer_nbytes(b) == 8 && ((double*)a.data)[0] == 3.5 &&
          !(nd_buffer_state(b) & ND_STATE_GROWING), "budgets, growth: rejected locked growth keeps all");

    st = nd_grow(&ctx, &a, 64, 8);
    check(st == OTI_OK && a.buf == b && nd_buffer_nbytes(b) == 64 && ((double*)a.data)[0] == 3.5 &&
          (nd_buffer_state(b) & ND_STATE_SCRATCH), "budgets, growth: scratch growth up to the temp cap");
    nd_release(&a);
    check(nd_scratch_release() == OTI_OK, "budgets, growth: arena empty");

    // A heap array is not limited by max_temp_bytes when growing, only by max_alloc_bytes.
    st = nd_alloc(&ctx, OTI_F64, 1, &n1, ND_LAYOUT_C, 0, &a);
    check(st == OTI_OK, "budgets, growth: heap alloc");
    if (st != OTI_OK){
        return;
    }
    b = a.buf;
    st = nd_grow(&ctx, &a, 1024, 8);
    check(st == OTI_OK && a.buf == b && nd_buffer_nbytes(b) == 1024,
          "budgets, growth: heap growth to 1024 ignores the temp cap");
    st = nd_grow(&ctx, &a, 8192, 8);
    check(st == OTI_ERR_MEMORY && a.buf == b && nd_buffer_nbytes(b) == 1024,
          "budgets, growth: heap growth past max_alloc_bytes -> MEMORY, buffer kept");
    nd_release(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Budgets: max_alloc_bytes for every array, max_temp_bytes also for scratch arrays.
static void test_budgets(void){

    int64_t n200 = 200, n100 = 100;
    const char* where = NULL;
    oti_ctx ctx;
    ndarr_t a;
    int st;

    nd_init_empty(&a);

    oti_ctx_init(&ctx);
    ctx.max_alloc_bytes = 1000;
    st = nd_alloc(&ctx, OTI_F64, 1, &n200, ND_LAYOUT_C, 0, &a);
    check(st == OTI_ERR_MEMORY && is_empty(&a), "budgets: max_alloc_bytes, heap");
    st = nd_alloc(&ctx, OTI_F64, 1, &n200, ND_LAYOUT_C, ND_ALLOC_SCRATCH, &a);
    check(st == OTI_ERR_MEMORY && is_empty(&a) &&
          oti_ctx_last_error(&ctx, &where, NULL) == OTI_ERR_MEMORY &&
          strcmp(where, "nd_alloc") == 0, "budgets: max_alloc_bytes, scratch, recorded");

    oti_ctx_init(&ctx);
    ctx.max_temp_bytes = 1000;
    st = nd_alloc(&ctx, OTI_F64, 1, &n200, ND_LAYOUT_C, 0, &a);
    check(st == OTI_OK, "budgets: max_temp_bytes does not limit a heap array");
    nd_release(&a);
    st = nd_alloc_extra(&ctx, OTI_F64, 1, &n200, NULL, ND_LAYOUT_C, ND_ALLOC_SCRATCH, 16, NULL, &a);
    check(st == OTI_ERR_MEMORY && is_empty(&a), "budgets: max_temp_bytes limits a scratch array");
    st = nd_alloc(&ctx, OTI_F64, 1, &n100, ND_LAYOUT_C, ND_ALLOC_SCRATCH, &a);
    check(st == OTI_OK, "budgets: a scratch array under max_temp_bytes");
    nd_release(&a);
    check(nd_scratch_release() == OTI_OK, "budgets: arena empty");

    test_budgets_growth();

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Failure injection at every allocation of each path: MEMORY, empty output, NULL zone, no residue.
static void test_fail_alloc(void){

    static const int64_t ns[] = {4, 4, 3000, 3000, 40000};
    static const int32_t fl[] = {0, ND_ALLOC_SCRATCH, 0, ND_ALLOC_SCRATCH, ND_ALLOC_SCRATCH};
    void* extra;
    ndarr_t a;
    int64_t k, n;
    size_t c;
    int st, ok;

    nd_init_empty(&a);

    for (c = 0; c < sizeof(ns) / sizeof(ns[0]); c++){
        ok = 1;
        n = ns[c];
        for (k = 1; k < 10; k++){
            nd_test_fail_alloc(k);
            extra = (void*)&a;
            st = nd_alloc_extra(NULL, OTI_F64, 1, &n, NULL, ND_LAYOUT_C, fl[c], 24, &extra, &a);
            nd_test_fail_alloc(0);
            if (st == OTI_OK){
                ok = ok && extra != NULL && (k >= 2);
                nd_release(&a);
                break;
            }
            ok = ok && st == OTI_ERR_MEMORY && extra == NULL && is_empty(&a);
        }
        check(ok && k < 10, "fail_alloc: every injected failure -> MEMORY, then OK");
        check(nd_scratch_release() == OTI_OK, "fail_alloc: no scratch block left behind");
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// One thread's workload: nested and out-of-order scratch arrays with thread-specific values, verified
// before every release. Returns the number of failures.
static void* thread_work(void* arg){

    int64_t id = (int64_t)(intptr_t)arg, it, sz;
    uint64_t r = 0x9E3779B97F4A7C15ULL ^ (uint64_t)(id * 7919 + 1);
    ndarr_t live[8];
    double val[8];
    int nlive = 0, j, bad = 0;

    for (it = 0; it < 4000; it++){
        r ^= r << 13;
        r ^= r >> 7;
        r ^= r << 17;
        if (nlive < 8 && (nlive == 0 || (r & 3) != 0)){
            sz = 1 + (int64_t)((r >> 8) % 700);
            if (scratch_alloc(sz, 0, &live[nlive]) != OTI_OK){
                bad++;
                continue;
            }
            val[nlive] = (double)(id * 1000000 + it);
            fill(&live[nlive], val[nlive]);
            nlive++;
        } else {
            j = (int)((r >> 20) % (uint64_t)nlive);    // any live array, not only the top one
            bad += !holds(&live[j], val[j]);
            nd_release(&live[j]);
            live[j] = live[nlive - 1];
            val[j] = val[nlive - 1];
            nd_init_empty(&live[nlive - 1]);
            nlive--;
        }
    }
    while (nlive > 0){
        nlive--;
        bad += !holds(&live[nlive], val[nlive]);
        nd_release(&live[nlive]);
    }
    if (id == 0 && nd_scratch_release() != OTI_OK){
        bad++;
    }

    // The other threads end with their arena allocated: the thread-exit destructor frees it.
    return (void*)(intptr_t)bad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_threads(void){

    pthread_t th[4];
    void* ret;
    int64_t k;
    int bad = 0, started = 0;

    for (k = 0; k < 4; k++){
        if (pthread_create(&th[k], NULL, thread_work, (void*)(intptr_t)k) == 0){
            started++;
        }
    }
    for (k = 0; k < started; k++){
        pthread_join(th[k], &ret);
        bad += (int)(intptr_t)ret;
    }
    check(started == 4 && bad == 0, "threads: four threads, nested out-of-order scratch arrays intact");
    ret = thread_work((void*)(intptr_t)0);
    check(ret == NULL, "threads: the same workload on the main thread");

}
// -------------------------------------------------------------------------------------------------------


#if defined(TA_ASAN) && !defined(_WIN32)
// *******************************************************************************************************
// Forks a child that reads a released scratch block (mode 0: the top one; 1: one in the middle); ASan
// must abort it. Returns 1 when the child failed (the expected outcome).
static int stale_child(int mode){

    pid_t pid = fork();
    int status = 0;

    if (pid == 0){
        ndarr_t a, b;
        volatile double x;
        int fd = open("/dev/null", O_WRONLY);
        if (fd >= 0){
            dup2(fd, 2);
        }
        scratch_alloc(16, 0, &a);
        scratch_alloc(16, 0, &b);
        {
            double* p = (mode == 0) ? (double*)b.data : (double*)a.data;
            if (mode == 0){
                nd_release(&b);
            } else {
                nd_release(&a);
            }
            x = p[3];
            (void)x;
        }
        _exit(0);
    }
    if (pid < 0){
        return 0;
    }
    waitpid(pid, &status, 0);

    return !(WIFEXITED(status) && WEXITSTATUS(status) == 0);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void test_asan_stale(void){

    check(stale_child(0), "asan: a read of a released top scratch block is reported");
    check(stale_child(1), "asan: a read of a released middle scratch block is reported");

}
// -------------------------------------------------------------------------------------------------------
#endif


// *******************************************************************************************************
// 1 when two descriptors from the same request agree: rank, dtype, flags, reserved, every shape / stride
// entry below ndim (entry 0 too for rank 0), the buffer's state word, size, zone size, and the data at
// the buffer's base, 64-byte aligned.
static int same_alloc(const ndarr_t* a, const ndarr_t* b){

    int32_t k, n = (a->ndim > 0) ? a->ndim : 1;

    if (a->ndim != b->ndim || a->dtype != b->dtype || a->flags != b->flags ||
        a->reserved != 0 || b->reserved != 0 || a->buf == NULL || b->buf == NULL){
        return 0;
    }
    for (k = 0; k < n; k++){
        if (a->shape[k] != b->shape[k] || a->strides[k] != b->strides[k]){
            return 0;
        }
    }

    return nd_buffer_state(a->buf) == nd_buffer_state(b->buf) &&
           nd_buffer_nbytes(a->buf) == nd_buffer_nbytes(b->buf) &&
           nd_buffer_extra_bytes(a->buf) == nd_buffer_extra_bytes(b->buf) &&
           a->data == nd_buffer_base(a->buf) && b->data == nd_buffer_base(b->buf) &&
           ((uintptr_t)a->data % 64) == 0 && ((uintptr_t)b->data % 64) == 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// 1 when the zone of a's buffer (x bytes) is ND_EXTRA_ALIGN-aligned, zeroed and outside the data, and
// the data is zero when zero is set; then writes the whole zone and data (out of bounds would be
// reported by ASan).
static int zone_ok(const ndarr_t* a, int64_t x, int zero){

    unsigned char* z = (unsigned char*)nd_buffer_extra(a->buf);
    unsigned char* d = (unsigned char*)a->data;
    int64_t nb = nd_buffer_nbytes(a->buf), i;
    int ok = 1;

    if (x == 0){
        ok = (z == NULL);
    } else {
        ok = z != NULL && ((uintptr_t)z % ND_EXTRA_ALIGN) == 0 && (z + x <= d || d + nb <= z);
        for (i = 0; ok && i < x; i++){
            ok = (z[i] == 0);
        }
        if (ok){
            memset(z, 0xA5, (size_t)x);
        }
    }
    for (i = 0; ok && zero && i < nb; i++){
        ok = (d[i] == 0);
    }
    memset(d, 0x5A, (size_t)nb);

    return ok;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Allocation fast path (W5) against the general path, for the same requests: the fast path (NULL
// context, or a user context without budgets) and the general path (a context with large budgets
// set, or the same strides given explicitly) give the same descriptor, flags, state, sizes and zone,
// and the flags nd_update_flags() finds. Shapes cover rank 0, extents of 1 (both contiguity flags),
// empty arrays (one with a 2^40 extent), the largest inline size (512 F64), sizes above it (data in a
// second allocation: 5 KB, 28-32 KB, and 320 KB, above the largest scratch block) and rank 32.
static void test_fast_vs_general(void){

    static const int64_t shapes[][9] = {
        {0}, {24}, {2, 3}, {1, 5, 1}, {3, 1, 4}, {0, 7}, {7, 0, 3}, {512}, {513}, {8, 8, 8},
        {2, 2, 2, 2, 2, 2, 2, 2, 2}, {4, 128}, {1, 1},
        {640}, {8, 8, 10}, {3584}, {20, 200}, {1, 4000, 1}, {40000}, {0, (int64_t)1 << 40}, {65, 8}
    };
    static const int32_t ndims[] = {0, 1, 2, 3, 3, 2, 3, 1, 1, 3, 9, 2, 2, 1, 3, 1, 2, 3, 1, 2, 2};
    static const int32_t flagset[] = {0, ND_ALLOC_ZERO, ND_ALLOC_SCRATCH,
                                      ND_ALLOC_SCRATCH | ND_ALLOC_ZERO | ND_ALLOC_GROWABLE};
    static const int64_t xs[] = {0, 48, 100};
    int64_t sh32[OTI_ND_MAXDIM];
    oti_ctx big, zero;
    ndarr_t a, b, c, d, t;
    void *xa, *xb, *xc, *xd;
    size_t s, f, x;
    int32_t lay, nd;
    const int64_t* sh;
    int ok = 1, okz = 1, st;

    nd_init_empty(&a);
    nd_init_empty(&b);
    nd_init_empty(&c);
    nd_init_empty(&d);
    oti_ctx_init(&big);
    big.max_alloc_bytes = (int64_t)1 << 40;
    big.max_temp_bytes = (int64_t)1 << 40;
    oti_ctx_init(&zero);
    for (nd = 0; nd < OTI_ND_MAXDIM; nd++){
        sh32[nd] = (nd % 7 == 3) ? 2 : 1;    // rank 32, extents 1 and 2, 32 elements
    }

    for (s = 0; s <= sizeof(ndims) / sizeof(ndims[0]); s++){
        sh = (s < sizeof(ndims) / sizeof(ndims[0])) ? shapes[s] : sh32;
        nd = (s < sizeof(ndims) / sizeof(ndims[0])) ? ndims[s] : OTI_ND_MAXDIM;
        for (lay = 0; lay < 2; lay++){
            for (f = 0; f < sizeof(flagset) / sizeof(flagset[0]); f++){
                for (x = 0; x < sizeof(xs) / sizeof(xs[0]); x++){
                    int32_t layout = lay ? ND_LAYOUT_F : ND_LAYOUT_C;
                    st = nd_alloc_extra(NULL, OTI_F64, nd, sh, NULL, layout, flagset[f], xs[x], &xa, &a);
                    ok = ok && st == OTI_OK;
                    st = nd_alloc_extra(&big, OTI_F64, nd, sh, NULL, layout, flagset[f], xs[x], &xb, &b);
                    ok = ok && st == OTI_OK;
                    st = nd_alloc_extra(&zero, OTI_F64, nd, sh, NULL, layout, flagset[f], xs[x], &xc,
                                        &c);
                    ok = ok && st == OTI_OK;
                    st = nd_alloc_extra(NULL, OTI_F64, nd, sh, (nd > 0) ? b.strides : NULL, layout,
                                        flagset[f], xs[x], &xd, &d);
                    ok = ok && st == OTI_OK;
                    if (!ok){
                        fprintf(stderr, "  fast vs general: allocation failed, case %zu %d %zu %zu\n",
                                s, lay, f, x);
                        break;
                    }
                    t = a;
                    nd_update_flags(&t);
                    ok = ok && same_alloc(&a, &b) && same_alloc(&a, &c) && same_alloc(&a, &d) &&
                         t.flags == a.flags && xa == nd_buffer_extra(a.buf) &&
                         xb == nd_buffer_extra(b.buf);
                    okz = okz && zone_ok(&a, xs[x], (flagset[f] & ND_ALLOC_ZERO) != 0) &&
                          zone_ok(&b, xs[x], (flagset[f] & ND_ALLOC_ZERO) != 0) &&
                          zone_ok(&c, xs[x], (flagset[f] & ND_ALLOC_ZERO) != 0);
                    if (!ok){
                        fprintf(stderr, "  fast vs general: mismatch, case %zu %d %zu %zu\n", s, lay, f,
                                x);
                    }
                    nd_release(&d);
                    nd_release(&c);
                    nd_release(&b);
                    nd_release(&a);
                }
            }
        }
    }
    check(ok, "fast path: same descriptor, flags, state and sizes as the general path");
    check(okz, "fast path: zone aligned, zeroed and disjoint; ZERO honoured; whole block writable");
    check(nd_scratch_release() == OTI_OK, "fast path: no scratch block left behind");

    // nd_alloc() and nd_empty() / nd_zeros() take the same path.
    {
        int64_t sh2[2] = {3, 4};
        st = nd_alloc(NULL, OTI_F64, 2, sh2, ND_LAYOUT_F, 0, &a);
        ok = (st == OTI_OK);
        st = nd_zeros(NULL, 2, sh2, ND_LAYOUT_F, &b);
        ok = ok && st == OTI_OK && same_alloc(&a, &b) && zone_ok(&b, 0, 1) &&
             a.strides[0] == 1 && a.strides[1] == 3 && a.flags == (ND_F_CONTIG | ND_WRITEABLE |
             ND_RETAINED);
        nd_release(&b);
        nd_release(&a);
        check(ok, "fast path: nd_alloc / nd_zeros, F strides and flags");
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Requests the fast path declines keep the general path's statuses: empty output, NULL zone, the error
// recorded under the public name.
static void test_fast_statuses(void){

    int64_t sh[2] = {2, 3}, neg[2] = {2, -1}, ovf[3] = {0, INT64_MAX, 4}, big33[33];
    int64_t ovf8[2] = {INT64_MAX / 8 + 1, 1}, huge[1] = {(int64_t)1 << 58};    // bytes overflow; 2 EiB
    const char* where = NULL;
    oti_ctx bad;
    void* x;
    ndarr_t a;
    int st, k, ok = 1;

    struct { int32_t dtype, ndim; const int64_t* shape; int32_t layout, flags; int64_t xb; int want; }
    cases[] = {
        {99, 2, sh, ND_LAYOUT_C, 0, 0, OTI_ERR_DTYPE},
        {OTI_F64, 2, neg, ND_LAYOUT_C, 0, 0, OTI_ERR_SHAPE},
        {OTI_F64, 2, sh, 7, 0, 0, OTI_ERR_ARGUMENT},
        {OTI_F64, 2, sh, ND_LAYOUT_C, 0x80, 0, OTI_ERR_ARGUMENT},
        {OTI_F64, 2, sh, ND_LAYOUT_C, 0, -1, OTI_ERR_ARGUMENT},
        {OTI_F64, 2, sh, ND_LAYOUT_C, 0, ND_EXTRA_MAX_BYTES + 1, OTI_ERR_ARGUMENT},
        {OTI_F64, -1, sh, ND_LAYOUT_C, 0, 0, OTI_ERR_SHAPE},
        {OTI_F64, 33, big33, ND_LAYOUT_C, 0, 0, OTI_ERR_SHAPE},
        {OTI_F64, 1, NULL, ND_LAYOUT_C, 0, 0, OTI_ERR_ARGUMENT},
        {OTI_F64, 3, ovf, ND_LAYOUT_C, 0, 0, OTI_ERR_SIZE},
        {OTI_F64, 3, ovf, ND_LAYOUT_F, ND_ALLOC_SCRATCH, 16, OTI_ERR_SIZE},
        {OTI_F64, 2, ovf8, ND_LAYOUT_C, 0, 48, OTI_ERR_SIZE},
        {OTI_F64, 1, huge, ND_LAYOUT_C, 0, 48, OTI_ERR_MEMORY},
        {OTI_F64, 1, huge, ND_LAYOUT_F, ND_ALLOC_SCRATCH, 0, OTI_ERR_MEMORY},
    };

    for (k = 0; k < 33; k++){
        big33[k] = 1;
    }
    nd_init_empty(&a);
    for (k = 0; k < (int)(sizeof(cases) / sizeof(cases[0])); k++){
        x = (void*)&a;
        oti_ctx_clear_error(NULL);
        st = nd_alloc_extra(NULL, cases[k].dtype, cases[k].ndim, cases[k].shape, NULL, cases[k].layout,
                            cases[k].flags, cases[k].xb, &x, &a);
        if (st != cases[k].want || x != NULL || !is_empty(&a) ||
            oti_ctx_last_error(NULL, &where, NULL) != cases[k].want || strcmp(where, "nd_alloc_extra")){
            fprintf(stderr, "  fast statuses: case %d gave %d\n", k, st);
            ok = 0;
        }
    }
    check(ok, "fast path: declined requests keep the general statuses, empty output, NULL zone");

    check(nd_alloc_extra(NULL, OTI_F64, 2, sh, NULL, ND_LAYOUT_C, 0, 0, NULL, NULL) == OTI_ERR_ARGUMENT,
          "fast path: NULL result -> ARGUMENT");
    oti_ctx_init(&bad);
    bad.struct_size = 3;
    x = (void*)&a;
    st = nd_alloc_extra(&bad, OTI_F64, 2, sh, NULL, ND_LAYOUT_C, 0, 16, &x, &a);
    check(st == OTI_ERR_ARGUMENT && x == NULL && is_empty(&a),
          "fast path: a bad context is still checked");

    // An I64 array is not F64: the general path, same layout rules.
    st = nd_alloc(NULL, OTI_I64, 2, sh, ND_LAYOUT_C, ND_ALLOC_ZERO, &a);
    check(st == OTI_OK && a.dtype == OTI_I64 && a.strides[0] == 3 && nd_buffer_nbytes(a.buf) == 48 &&
          ((int64_t*)a.data)[5] == 0, "fast path: I64 through the general path");
    nd_release(&a);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Budgets set on a context are honoured (the fast path only runs without budgets), at the exact limit
// too, below and above the inline limit; failure injection fires on the fast path, once per small
// array, twice for heap data above the inline limit (block, then data), once in the arena.
static void test_fast_budgets_fail(void){

    int64_t n24 = 24, n640 = 640, sh[2] = {4, 6}, sh2[2] = {64, 10}, sh3[2] = {64, 130};
    void* x;
    oti_ctx ctx;
    ndarr_t a, b;
    int st, k, ok;

    nd_init_empty(&a);
    nd_init_empty(&b);
    oti_ctx_init(&ctx);
    ctx.max_alloc_bytes = 191;
    st = nd_alloc(&ctx, OTI_F64, 1, &n24, ND_LAYOUT_C, 0, &a);
    check(st == OTI_ERR_MEMORY && is_empty(&a), "fast budgets: 192 bytes over max_alloc_bytes 191");
    ctx.max_alloc_bytes = 192;
    st = nd_alloc(&ctx, OTI_F64, 1, &n24, ND_LAYOUT_C, 0, &a);
    check(st == OTI_OK, "fast budgets: 192 bytes at max_alloc_bytes 192");
    nd_release(&a);
    oti_ctx_init(&ctx);
    ctx.max_temp_bytes = 100;
    st = nd_alloc_extra(&ctx, OTI_F64, 2, sh, NULL, ND_LAYOUT_F, ND_ALLOC_SCRATCH, 48, &x, &a);
    check(st == OTI_ERR_MEMORY && is_empty(&a) && x == NULL,
          "fast budgets: a small scratch array over max_temp_bytes");
    st = nd_alloc_extra(&ctx, OTI_F64, 2, sh, NULL, ND_LAYOUT_F, 0, 48, &x, &a);
    check(st == OTI_OK && x != NULL, "fast budgets: max_temp_bytes does not limit a small heap array");
    nd_release(&a);
    oti_ctx_init(&ctx);
    ctx.max_alloc_bytes = 5119;
    st = nd_alloc(&ctx, OTI_F64, 1, &n640, ND_LAYOUT_C, ND_ALLOC_SCRATCH, &a);
    check(st == OTI_ERR_MEMORY && is_empty(&a), "fast budgets: 5120 bytes over max_alloc_bytes 5119");
    ctx.max_alloc_bytes = 5120;
    st = nd_alloc(&ctx, OTI_F64, 1, &n640, ND_LAYOUT_C, 0, &a);
    check(st == OTI_OK && nd_buffer_nbytes(a.buf) == 5120, "fast budgets: 5120 bytes at the limit");
    nd_release(&a);

    // One element above the default context's budget: refused before anything is allocated, for a NULL
    // context and a user context without budgets, heap and scratch (the fast path's cap; a request
    // that reached malloc() could succeed on a system that overcommits). Run with OTI_DENSE_MAX_MB=1 to
    // see it at 1 MiB.
    {
        const oti_ctx* dflt = oti_ctx_default();
        int64_t cap = dflt->max_alloc_bytes < dflt->max_temp_bytes ? dflt->max_alloc_bytes :
                      dflt->max_temp_bytes;
        int64_t over = cap / 8 + 1;
        const char* where = NULL;
        oti_ctx_init(&ctx);
        ok = 1;
        for (k = 0; k < 4; k++){
            nd_test_fail_alloc(1);    // an allocation attempt would fail with MEMORY and use the event
            st = nd_alloc_extra((k & 2) ? &ctx : NULL, OTI_F64, 1, &over, NULL, ND_LAYOUT_C,
                                (k & 1) ? ND_ALLOC_SCRATCH : 0, 48, &x, &a);
            ok = ok && st == OTI_ERR_MEMORY && is_empty(&a) && x == NULL &&
                 oti_ctx_last_error((k & 2) ? &ctx : NULL, &where, NULL) == OTI_ERR_MEMORY;
            st = nd_alloc(NULL, OTI_F64, 1, &n24, ND_LAYOUT_C, 0, &b);    // the event is still armed
            nd_test_fail_alloc(0);
            ok = ok && st == OTI_ERR_MEMORY && is_empty(&b);
        }
        check(ok && cap > 0 && over > 0, "fast budgets: above the default budget, refused unallocated");
    }

    for (k = 0; k < 4; k++){
        int32_t fl = (k & 1) ? ND_ALLOC_SCRATCH : 0;
        int32_t lay = (k & 2) ? ND_LAYOUT_F : ND_LAYOUT_C;
        nd_test_fail_alloc(1);
        x = (void*)&a;
        st = nd_alloc_extra(NULL, OTI_F64, 2, sh, NULL, lay, fl | ND_ALLOC_ZERO, 48, &x, &a);
        nd_test_fail_alloc(0);
        ok = (st == OTI_ERR_MEMORY && is_empty(&a) && x == NULL);
        nd_test_fail_alloc(2);
        st = nd_alloc_extra(NULL, OTI_F64, 2, sh, NULL, lay, fl, 48, &x, &a);
        ok = ok && st == OTI_OK;
        st = nd_alloc_extra(NULL, OTI_F64, 2, sh, NULL, lay, fl, 48, &x, &b);
        nd_test_fail_alloc(0);
        ok = ok && st == OTI_ERR_MEMORY && is_empty(&b);
        nd_release(&a);
        check(ok, "fast fail: injection fires on the first small allocation, one event each");
    }
    for (k = 0; k < 2; k++){
        int32_t fl = k ? ND_ALLOC_SCRATCH : 0;
        int64_t ev, events = k ? 1 : 2;    // heap: block, then data; scratch: one arena block
        int64_t* shk = k ? sh2 : sh3;      // heap: 65 KiB, above the inline size; scratch: 5 KiB
        ok = 1;
        for (ev = 1; ev <= events; ev++){
            nd_test_fail_alloc(ev);
            x = (void*)&a;
            st = nd_alloc_extra(NULL, OTI_F64, 2, shk, NULL, ND_LAYOUT_F, fl, 48, &x, &a);
            nd_test_fail_alloc(0);
            ok = ok && st == OTI_ERR_MEMORY && is_empty(&a) && x == NULL;
        }
        nd_test_fail_alloc(events + 1);
        st = nd_alloc_extra(NULL, OTI_F64, 2, shk, NULL, ND_LAYOUT_F, fl, 48, &x, &a);
        nd_test_fail_alloc(0);
        ok = ok && st == OTI_OK && x != NULL && nd_buffer_nbytes(a.buf) == (k ? 5120 : 66560);
        nd_release(&a);
        check(ok, k ? "fast fail: 5 KB scratch array, one event" :
                      "fast fail: 65 KB heap array, two events");
    }
    check(nd_scratch_release() == OTI_OK, "fast fail: no scratch block left behind");

}
// -------------------------------------------------------------------------------------------------------


typedef struct {
    ndarr_t v;
    volatile int* go;
} rel_arg_t;


// *******************************************************************************************************
static void count_release(void* p){

    __atomic_add_fetch((int*)p, 1, __ATOMIC_SEQ_CST);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void* release_view(void* p){

    rel_arg_t* r = (rel_arg_t*)p;

    while (!__atomic_load_n(r->go, __ATOMIC_ACQUIRE)){
        // spin until every thread is ready
    }
    nd_release(&r->v);

    return NULL;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The last-reference release (W5): a shared or exported buffer survives until its last holder releases
// it, whatever the order; a buffer released from several threads at once is destroyed exactly once
// (the release callback of a wrapped buffer counts it), after every holder's writes.
static void test_release_last(void){

    enum { NT = 4, ITERS = 300 };
    int64_t sh[2] = {3, 4};
    double mem[12];
    ndarr_t a, v, e, w;
    rel_arg_t args[NT];
    pthread_t th[NT];
    volatile int go;
    int count, it, j, nth, ok = 1;

    nd_init_empty(&a);
    nd_init_empty(&v);
    nd_init_empty(&e);
    nd_init_empty(&w);

    check(nd_alloc_extra(NULL, OTI_F64, 2, sh, NULL, ND_LAYOUT_C, 0, 48, NULL, &a) == OTI_OK &&
          nd_view_retain(&a, &v) == OTI_OK && nd_buffer_refs(a.buf) == 2, "release: a view, refs 2");
    nd_release(&a);
    fill(&v, 3.0);
    check(nd_buffer_refs(v.buf) == 1 && holds(&v, 3.0), "release: the view outlives its parent");
    nd_release(&v);

    check(nd_alloc(NULL, OTI_F64, 2, sh, ND_LAYOUT_F, 0, &a) == OTI_OK &&
          nd_export(&a, 1, &e) == OTI_OK && nd_buffer_exports(a.buf) == 1, "release: an export");
    nd_release(&a);
    fill(&e, 4.0);
    check(nd_buffer_refs(e.buf) == 1 && nd_buffer_exports(e.buf) == 1 && holds(&e, 4.0),
          "release: the export outlives the array");
    nd_release(&e);
    check(nd_alloc(NULL, OTI_F64, 2, sh, ND_LAYOUT_F, 0, &a) == OTI_OK &&
          nd_export(&a, 0, &e) == OTI_OK, "release: an export, released first");
    nd_release(&e);
    check(nd_buffer_refs(a.buf) == 1 && nd_buffer_exports(a.buf) == 0, "release: unexported, refs 1");
    nd_release(&a);

    // Concurrent releases of the views of one wrapped buffer: the callback runs once per buffer.
    for (it = 0; it < ITERS && ok; it++){
        ndarr_t d;
        count = 0;
        go = 0;
        nd_init_empty(&d);
        d.data = mem;
        d.ndim = 1;
        d.shape[0] = 12;
        d.strides[0] = 1;
        d.dtype = OTI_F64;
        d.flags = ND_WRITEABLE;
        ok = (nd_wrap(NULL, &d, mem, sizeof(mem), count_release, &count, &w) == OTI_OK);
        for (j = 0; ok && j < NT; j++){
            ok = (nd_view_retain(&w, &args[j].v) == OTI_OK);
            args[j].go = &go;
        }
        nd_release(&w);
        for (nth = 0; ok && nth < NT; nth++){
            ok = (pthread_create(&th[nth], NULL, release_view, &args[nth]) == 0);
        }
        __atomic_store_n(&go, 1, __ATOMIC_RELEASE);
        for (j = 0; j < nth - (ok ? 0 : 1); j++){
            pthread_join(th[j], NULL);
        }
        ok = ok && __atomic_load_n(&count, __ATOMIC_SEQ_CST) == 1;
    }
    check(ok, "release: concurrent last releases destroy a buffer exactly once");

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    test_inline();
    test_extra();
    test_extra_lifetime();
    test_growth();
    test_scratch_basic();
    test_scratch_lifo();
    test_scratch_reuse();
    test_scratch_overflow();
    test_budgets();
    test_fail_alloc();
    test_threads();
    test_fast_vs_general();
    test_fast_statuses();
    test_fast_budgets_fail();
    test_release_last();
#if defined(TA_ASAN) && !defined(_WIN32)
    test_asan_stale();
#endif
    check(nd_scratch_release() == OTI_OK, "end: the main thread's arena is freed");

    printf("test_real_ndarray_alloc: %d passed, %d failed\n", n_passed, n_failed);

    return n_failed == 0 ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
