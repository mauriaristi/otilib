// Static array kernels and element helpers, k = 2, p = 3 (PLAN-ndarray.md Phase 10 item 3).
//
// oarrm2n3_t is a dense SoA array (oarr_t) with nact = 2 and trc_order = 3 fixed: 10
// blocks of nrows x ncols elements (F order inside a block), block 0 the real part, then the
// directions in dense colex order, which is also the field order of onumm2n3_t (the layout asserts
// of scalar/structures.h). The helpers below gather one element into a onumm2n3_t and scatter it
// back; the generated block kernels (block_kernel_writer.py) run the products. Every function of the
// static array API keeps act_order = trc_order on the arrays it creates or writes, so all 10
// blocks are live, as the fields of a static scalar are.

_Static_assert(sizeof(onumm2n3_t) == 10 * sizeof(coeff_t),
               "onumm2n3_t: one field per dense block");

/// Number of blocks of a oarrm2n3_t (1 + the directions of orders 1..3 over 2 bases).
#define ONUMM2N3_NBLOCKS 10


// ****************************************************************************************************
// Gathers element e (storage index, F order) of arr into x.
static inline void oarrm2n3_gather(const oarrm2n3_t* arr, uint64_t e, onumm2n3_t* x){

    const coeff_t* src = oarr_data(arr) + e;
    coeff_t* dst = (coeff_t*)x;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM2N3_NBLOCKS; d++){
        dst[d] = src[d * bs];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Scatters x into element e (storage index) of arr.
static inline void oarrm2n3_scatter(const onumm2n3_t* x, uint64_t e, oarrm2n3_t* arr){

    const coeff_t* src = (const coeff_t*)x;
    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM2N3_NBLOCKS; d++){
        dst[d * bs] = src[d];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Sets element e (storage index) of arr to the real value val (directions zero).
static inline void oarrm2n3_scatter_r(coeff_t val, uint64_t e, oarrm2n3_t* arr){

    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    dst[0] = val;

    for (d = 1; d < ONUMM2N3_NBLOCKS; d++){
        dst[d * bs] = 0.0;
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of matrix element (i, j): F order inside a block.
static inline uint64_t oarrm2n3_at(const oarrm2n3_t* arr, uint64_t i, uint64_t j){

    return i + j * oarr_nrows(arr);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of the 1.x linear index k (row-major: k = j + i * ncols); k < size.
static inline uint64_t oarrm2n3_at_rm(const oarrm2n3_t* arr, uint64_t k){

    uint64_t ncols = oarr_ncols(arr);

    return oarrm2n3_at(arr, k / ncols, k % ncols);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Index into a darr_t (row-major) of storage index e of an array with nrows rows.
static inline uint64_t oarrm2n3_darr_at(const oarrm2n3_t* arr, const darr_t* real, uint64_t e){

    uint64_t nrows = oarr_nrows(arr);

    return (e / nrows) + (e % nrows) * real->ncols;

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Keeps every block live after a write (act_order = trc_order; see the file comment).
static inline void oarrm2n3_pin(oarrm2n3_t* arr){

    if (arr->meta != NULL){
        oarr_set_act_order(arr, 3);
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Tells whether two arrays share their buffer (static arrays are compact and never partial views).
static inline int oarrm2n3_alias(const oarrm2n3_t* a, const oarrm2n3_t* b){

    return oarr_data(a) != NULL && oarr_data(a) == oarr_data(b);

}
// ----------------------------------------------------------------------------------------------------


// Generated block kernels (src/python/pyoti/python/block_kernel_writer.py, library_source()).
// *******************************************************************************************************
static void oarrm2n3_kernel_mul(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
                                int64_t sb, coeff_t* restrict R, int64_t sr, int64_t n){

    int64_t e;
    const coeff_t* a0 = A + 0 * sa;
    const coeff_t* a1 = A + 1 * sa;
    const coeff_t* a2 = A + 2 * sa;
    const coeff_t* a3 = A + 3 * sa;
    const coeff_t* a4 = A + 4 * sa;
    const coeff_t* a5 = A + 5 * sa;
    const coeff_t* a6 = A + 6 * sa;
    const coeff_t* a7 = A + 7 * sa;
    const coeff_t* a8 = A + 8 * sa;
    const coeff_t* a9 = A + 9 * sa;
    const coeff_t* b0 = B + 0 * sb;
    const coeff_t* b1 = B + 1 * sb;
    const coeff_t* b2 = B + 2 * sb;
    const coeff_t* b3 = B + 3 * sb;
    const coeff_t* b4 = B + 4 * sb;
    const coeff_t* b5 = B + 5 * sb;
    const coeff_t* b6 = B + 6 * sb;
    const coeff_t* b7 = B + 7 * sb;
    const coeff_t* b8 = B + 8 * sb;
    const coeff_t* b9 = B + 9 * sb;
    coeff_t* r0 = R + 0 * sr;
    coeff_t* r1 = R + 1 * sr;
    coeff_t* r2 = R + 2 * sr;
    coeff_t* r3 = R + 3 * sr;
    coeff_t* r4 = R + 4 * sr;
    coeff_t* r5 = R + 5 * sr;
    coeff_t* r6 = R + 6 * sr;
    coeff_t* r7 = R + 7 * sr;
    coeff_t* r8 = R + 8 * sr;
    coeff_t* r9 = R + 9 * sr;

    if (n <= 0) { return; }

    // All output blocks fused in exact dense accumulation order.
    for (e = 0; e < n; e++) {
        coeff_t acc;
        const coeff_t va0 = a0[e];
        const coeff_t va1 = a1[e];
        const coeff_t va2 = a2[e];
        const coeff_t va3 = a3[e];
        const coeff_t va4 = a4[e];
        const coeff_t va5 = a5[e];
        const coeff_t vb0 = b0[e];
        const coeff_t vb1 = b1[e];
        const coeff_t vb2 = b2[e];
        const coeff_t vb3 = b3[e];
        const coeff_t vb4 = b4[e];
        const coeff_t vb5 = b5[e];
        r0[e] = 0.0 + va0 * vb0;
        acc = 0.0 + va0 * vb1;
        acc += va1 * vb0;
        r1[e] = acc;
        acc = 0.0 + va0 * vb2;
        acc += va2 * vb0;
        r2[e] = acc;
        acc = 0.0 + va0 * vb3;
        acc += va1 * vb1;
        acc += va3 * vb0;
        r3[e] = acc;
        acc = 0.0 + va0 * vb4;
        acc += va1 * vb2;
        acc += va2 * vb1;
        acc += va4 * vb0;
        r4[e] = acc;
        acc = 0.0 + va0 * vb5;
        acc += va2 * vb2;
        acc += va5 * vb0;
        r5[e] = acc;
        acc = 0.0 + va0 * b6[e];
        acc += va1 * vb3;
        acc += va3 * vb1;
        acc += a6[e] * vb0;
        r6[e] = acc;
        acc = 0.0 + va0 * b7[e];
        acc += va1 * vb4;
        acc += va2 * vb3;
        acc += va3 * vb2;
        acc += va4 * vb1;
        acc += a7[e] * vb0;
        r7[e] = acc;
        acc = 0.0 + va0 * b8[e];
        acc += va1 * vb5;
        acc += va2 * vb4;
        acc += va4 * vb2;
        acc += va5 * vb1;
        acc += a8[e] * vb0;
        r8[e] = acc;
        acc = 0.0 + va0 * b9[e];
        acc += va2 * vb5;
        acc += va5 * vb2;
        acc += a9[e] * vb0;
        r9[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm2n3_kernel_mul_acc(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
                                    int64_t sb, coeff_t* restrict R, int64_t sr, int64_t n){

    int64_t e;
    const coeff_t* a0 = A + 0 * sa;
    const coeff_t* a1 = A + 1 * sa;
    const coeff_t* a2 = A + 2 * sa;
    const coeff_t* a3 = A + 3 * sa;
    const coeff_t* a4 = A + 4 * sa;
    const coeff_t* a5 = A + 5 * sa;
    const coeff_t* a6 = A + 6 * sa;
    const coeff_t* a7 = A + 7 * sa;
    const coeff_t* a8 = A + 8 * sa;
    const coeff_t* a9 = A + 9 * sa;
    const coeff_t* b0 = B + 0 * sb;
    const coeff_t* b1 = B + 1 * sb;
    const coeff_t* b2 = B + 2 * sb;
    const coeff_t* b3 = B + 3 * sb;
    const coeff_t* b4 = B + 4 * sb;
    const coeff_t* b5 = B + 5 * sb;
    const coeff_t* b6 = B + 6 * sb;
    const coeff_t* b7 = B + 7 * sb;
    const coeff_t* b8 = B + 8 * sb;
    const coeff_t* b9 = B + 9 * sb;
    coeff_t* r0 = R + 0 * sr;
    coeff_t* r1 = R + 1 * sr;
    coeff_t* r2 = R + 2 * sr;
    coeff_t* r3 = R + 3 * sr;
    coeff_t* r4 = R + 4 * sr;
    coeff_t* r5 = R + 5 * sr;
    coeff_t* r6 = R + 6 * sr;
    coeff_t* r7 = R + 7 * sr;
    coeff_t* r8 = R + 8 * sr;
    coeff_t* r9 = R + 9 * sr;

    if (n <= 0) { return; }

    // All output blocks fused in exact dense accumulation order.
    for (e = 0; e < n; e++) {
        coeff_t acc;
        const coeff_t va0 = a0[e];
        const coeff_t va1 = a1[e];
        const coeff_t va2 = a2[e];
        const coeff_t va3 = a3[e];
        const coeff_t va4 = a4[e];
        const coeff_t va5 = a5[e];
        const coeff_t vb0 = b0[e];
        const coeff_t vb1 = b1[e];
        const coeff_t vb2 = b2[e];
        const coeff_t vb3 = b3[e];
        const coeff_t vb4 = b4[e];
        const coeff_t vb5 = b5[e];
        r0[e] += va0 * vb0;
        acc = r1[e];
        acc += va0 * vb1;
        acc += va1 * vb0;
        r1[e] = acc;
        acc = r2[e];
        acc += va0 * vb2;
        acc += va2 * vb0;
        r2[e] = acc;
        acc = r3[e];
        acc += va0 * vb3;
        acc += va1 * vb1;
        acc += va3 * vb0;
        r3[e] = acc;
        acc = r4[e];
        acc += va0 * vb4;
        acc += va1 * vb2;
        acc += va2 * vb1;
        acc += va4 * vb0;
        r4[e] = acc;
        acc = r5[e];
        acc += va0 * vb5;
        acc += va2 * vb2;
        acc += va5 * vb0;
        r5[e] = acc;
        acc = r6[e];
        acc += va0 * b6[e];
        acc += va1 * vb3;
        acc += va3 * vb1;
        acc += a6[e] * vb0;
        r6[e] = acc;
        acc = r7[e];
        acc += va0 * b7[e];
        acc += va1 * vb4;
        acc += va2 * vb3;
        acc += va3 * vb2;
        acc += va4 * vb1;
        acc += a7[e] * vb0;
        r7[e] = acc;
        acc = r8[e];
        acc += va0 * b8[e];
        acc += va1 * vb5;
        acc += va2 * vb4;
        acc += va4 * vb2;
        acc += va5 * vb1;
        acc += a8[e] * vb0;
        r8[e] = acc;
        acc = r9[e];
        acc += va0 * b9[e];
        acc += va2 * vb5;
        acc += va5 * vb2;
        acc += a9[e] * vb0;
        r9[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm2n3_kernel_mul_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
                                  coeff_t* restrict R, int64_t sr, int64_t n){

    int64_t e;
    const coeff_t a0 = a[0];
    const coeff_t a1 = a[1];
    const coeff_t a2 = a[2];
    const coeff_t a3 = a[3];
    const coeff_t a4 = a[4];
    const coeff_t a5 = a[5];
    const coeff_t a6 = a[6];
    const coeff_t a7 = a[7];
    const coeff_t a8 = a[8];
    const coeff_t a9 = a[9];
    const coeff_t* b0 = B + 0 * sb;
    const coeff_t* b1 = B + 1 * sb;
    const coeff_t* b2 = B + 2 * sb;
    const coeff_t* b3 = B + 3 * sb;
    const coeff_t* b4 = B + 4 * sb;
    const coeff_t* b5 = B + 5 * sb;
    const coeff_t* b6 = B + 6 * sb;
    const coeff_t* b7 = B + 7 * sb;
    const coeff_t* b8 = B + 8 * sb;
    const coeff_t* b9 = B + 9 * sb;
    coeff_t* r0 = R + 0 * sr;
    coeff_t* r1 = R + 1 * sr;
    coeff_t* r2 = R + 2 * sr;
    coeff_t* r3 = R + 3 * sr;
    coeff_t* r4 = R + 4 * sr;
    coeff_t* r5 = R + 5 * sr;
    coeff_t* r6 = R + 6 * sr;
    coeff_t* r7 = R + 7 * sr;
    coeff_t* r8 = R + 8 * sr;
    coeff_t* r9 = R + 9 * sr;

    if (n <= 0) { return; }

    // All output blocks fused in exact dense accumulation order.
    for (e = 0; e < n; e++) {
        coeff_t acc;
        const coeff_t vb0 = b0[e];
        const coeff_t vb1 = b1[e];
        const coeff_t vb2 = b2[e];
        const coeff_t vb3 = b3[e];
        const coeff_t vb4 = b4[e];
        const coeff_t vb5 = b5[e];
        r0[e] = 0.0 + a0 * vb0;
        acc = 0.0 + a0 * vb1;
        acc += a1 * vb0;
        r1[e] = acc;
        acc = 0.0 + a0 * vb2;
        acc += a2 * vb0;
        r2[e] = acc;
        acc = 0.0 + a0 * vb3;
        acc += a1 * vb1;
        acc += a3 * vb0;
        r3[e] = acc;
        acc = 0.0 + a0 * vb4;
        acc += a1 * vb2;
        acc += a2 * vb1;
        acc += a4 * vb0;
        r4[e] = acc;
        acc = 0.0 + a0 * vb5;
        acc += a2 * vb2;
        acc += a5 * vb0;
        r5[e] = acc;
        acc = 0.0 + a0 * b6[e];
        acc += a1 * vb3;
        acc += a3 * vb1;
        acc += a6 * vb0;
        r6[e] = acc;
        acc = 0.0 + a0 * b7[e];
        acc += a1 * vb4;
        acc += a2 * vb3;
        acc += a3 * vb2;
        acc += a4 * vb1;
        acc += a7 * vb0;
        r7[e] = acc;
        acc = 0.0 + a0 * b8[e];
        acc += a1 * vb5;
        acc += a2 * vb4;
        acc += a4 * vb2;
        acc += a5 * vb1;
        acc += a8 * vb0;
        r8[e] = acc;
        acc = 0.0 + a0 * b9[e];
        acc += a2 * vb5;
        acc += a5 * vb2;
        acc += a9 * vb0;
        r9[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm2n3_kernel_mul_acc_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
                                      coeff_t* restrict R, int64_t sr, int64_t n){

    int64_t e;
    const coeff_t a0 = a[0];
    const coeff_t a1 = a[1];
    const coeff_t a2 = a[2];
    const coeff_t a3 = a[3];
    const coeff_t a4 = a[4];
    const coeff_t a5 = a[5];
    const coeff_t a6 = a[6];
    const coeff_t a7 = a[7];
    const coeff_t a8 = a[8];
    const coeff_t a9 = a[9];
    const coeff_t* b0 = B + 0 * sb;
    const coeff_t* b1 = B + 1 * sb;
    const coeff_t* b2 = B + 2 * sb;
    const coeff_t* b3 = B + 3 * sb;
    const coeff_t* b4 = B + 4 * sb;
    const coeff_t* b5 = B + 5 * sb;
    const coeff_t* b6 = B + 6 * sb;
    const coeff_t* b7 = B + 7 * sb;
    const coeff_t* b8 = B + 8 * sb;
    const coeff_t* b9 = B + 9 * sb;
    coeff_t* r0 = R + 0 * sr;
    coeff_t* r1 = R + 1 * sr;
    coeff_t* r2 = R + 2 * sr;
    coeff_t* r3 = R + 3 * sr;
    coeff_t* r4 = R + 4 * sr;
    coeff_t* r5 = R + 5 * sr;
    coeff_t* r6 = R + 6 * sr;
    coeff_t* r7 = R + 7 * sr;
    coeff_t* r8 = R + 8 * sr;
    coeff_t* r9 = R + 9 * sr;

    if (n <= 0) { return; }

    // All output blocks fused in exact dense accumulation order.
    for (e = 0; e < n; e++) {
        coeff_t acc;
        const coeff_t vb0 = b0[e];
        const coeff_t vb1 = b1[e];
        const coeff_t vb2 = b2[e];
        const coeff_t vb3 = b3[e];
        const coeff_t vb4 = b4[e];
        const coeff_t vb5 = b5[e];
        r0[e] += a0 * vb0;
        acc = r1[e];
        acc += a0 * vb1;
        acc += a1 * vb0;
        r1[e] = acc;
        acc = r2[e];
        acc += a0 * vb2;
        acc += a2 * vb0;
        r2[e] = acc;
        acc = r3[e];
        acc += a0 * vb3;
        acc += a1 * vb1;
        acc += a3 * vb0;
        r3[e] = acc;
        acc = r4[e];
        acc += a0 * vb4;
        acc += a1 * vb2;
        acc += a2 * vb1;
        acc += a4 * vb0;
        r4[e] = acc;
        acc = r5[e];
        acc += a0 * vb5;
        acc += a2 * vb2;
        acc += a5 * vb0;
        r5[e] = acc;
        acc = r6[e];
        acc += a0 * b6[e];
        acc += a1 * vb3;
        acc += a3 * vb1;
        acc += a6 * vb0;
        r6[e] = acc;
        acc = r7[e];
        acc += a0 * b7[e];
        acc += a1 * vb4;
        acc += a2 * vb3;
        acc += a3 * vb2;
        acc += a4 * vb1;
        acc += a7 * vb0;
        r7[e] = acc;
        acc = r8[e];
        acc += a0 * b8[e];
        acc += a1 * vb5;
        acc += a2 * vb4;
        acc += a4 * vb2;
        acc += a5 * vb1;
        acc += a8 * vb0;
        r8[e] = acc;
        acc = r9[e];
        acc += a0 * b9[e];
        acc += a2 * vb5;
        acc += a5 * vb2;
        acc += a9 * vb0;
        r9[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------
