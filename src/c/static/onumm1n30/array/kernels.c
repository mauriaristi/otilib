// Static array kernels and element helpers, k = 1, p = 30 (PLAN-ndarray.md Phase 10 item 3).
//
// oarrm1n30_t is a dense SoA array (oarr_t) with nact = 1 and trc_order = 30 fixed: 31
// blocks of nrows x ncols elements (F order inside a block), block 0 the real part, then the
// directions in dense colex order, which is also the field order of onumm1n30_t (the layout asserts
// of scalar/structures.h). The helpers below gather one element into a onumm1n30_t and scatter it
// back; the generated block kernels (block_kernel_writer.py) run the products. Every function of the
// static array API keeps act_order = trc_order on the arrays it creates or writes, so all 31
// blocks are live, as the fields of a static scalar are.

_Static_assert(sizeof(onumm1n30_t) == 31 * sizeof(coeff_t),
               "onumm1n30_t: one field per dense block");

/// Number of blocks of a oarrm1n30_t (1 + the directions of orders 1..30 over 1 bases).
#define ONUMM1N30_NBLOCKS 31


// ****************************************************************************************************
// Gathers element e (storage index, F order) of arr into x.
static inline void oarrm1n30_gather(const oarrm1n30_t* arr, uint64_t e, onumm1n30_t* x){

    const coeff_t* src = oarr_data(arr) + e;
    coeff_t* dst = (coeff_t*)x;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM1N30_NBLOCKS; d++){
        dst[d] = src[d * bs];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Scatters x into element e (storage index) of arr.
static inline void oarrm1n30_scatter(const onumm1n30_t* x, uint64_t e, oarrm1n30_t* arr){

    const coeff_t* src = (const coeff_t*)x;
    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM1N30_NBLOCKS; d++){
        dst[d * bs] = src[d];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Sets element e (storage index) of arr to the real value val (directions zero).
static inline void oarrm1n30_scatter_r(coeff_t val, uint64_t e, oarrm1n30_t* arr){

    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    dst[0] = val;

    for (d = 1; d < ONUMM1N30_NBLOCKS; d++){
        dst[d * bs] = 0.0;
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of matrix element (i, j): F order inside a block.
static inline uint64_t oarrm1n30_at(const oarrm1n30_t* arr, uint64_t i, uint64_t j){

    return i + j * oarr_nrows(arr);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of the 1.x linear index k (row-major: k = j + i * ncols); k < size.
static inline uint64_t oarrm1n30_at_rm(const oarrm1n30_t* arr, uint64_t k){

    uint64_t ncols = oarr_ncols(arr);

    return oarrm1n30_at(arr, k / ncols, k % ncols);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Index into a darr_t (row-major) of storage index e of an array with nrows rows.
static inline uint64_t oarrm1n30_darr_at(const oarrm1n30_t* arr, const darr_t* real, uint64_t e){

    uint64_t nrows = oarr_nrows(arr);

    return (e / nrows) + (e % nrows) * real->ncols;

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Keeps every block live after a write (act_order = trc_order; see the file comment).
static inline void oarrm1n30_pin(oarrm1n30_t* arr){

    if (arr->meta != NULL){
        oarr_set_act_order(arr, 30);
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Tells whether two arrays share their buffer (static arrays are compact and never partial views).
static inline int oarrm1n30_alias(const oarrm1n30_t* a, const oarrm1n30_t* b){

    return oarr_data(a) != NULL && oarr_data(a) == oarr_data(b);

}
// ----------------------------------------------------------------------------------------------------


// Generated block kernels (src/python/pyoti/python/block_kernel_writer.py, library_source()).
// *******************************************************************************************************
static void oarrm1n30_kernel_mul(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
    const coeff_t* a10 = A + 10 * sa;
    const coeff_t* a11 = A + 11 * sa;
    const coeff_t* a12 = A + 12 * sa;
    const coeff_t* a13 = A + 13 * sa;
    const coeff_t* a14 = A + 14 * sa;
    const coeff_t* a15 = A + 15 * sa;
    const coeff_t* a16 = A + 16 * sa;
    const coeff_t* a17 = A + 17 * sa;
    const coeff_t* a18 = A + 18 * sa;
    const coeff_t* a19 = A + 19 * sa;
    const coeff_t* a20 = A + 20 * sa;
    const coeff_t* a21 = A + 21 * sa;
    const coeff_t* a22 = A + 22 * sa;
    const coeff_t* a23 = A + 23 * sa;
    const coeff_t* a24 = A + 24 * sa;
    const coeff_t* a25 = A + 25 * sa;
    const coeff_t* a26 = A + 26 * sa;
    const coeff_t* a27 = A + 27 * sa;
    const coeff_t* a28 = A + 28 * sa;
    const coeff_t* a29 = A + 29 * sa;
    const coeff_t* a30 = A + 30 * sa;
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
    const coeff_t* b10 = B + 10 * sb;
    const coeff_t* b11 = B + 11 * sb;
    const coeff_t* b12 = B + 12 * sb;
    const coeff_t* b13 = B + 13 * sb;
    const coeff_t* b14 = B + 14 * sb;
    const coeff_t* b15 = B + 15 * sb;
    const coeff_t* b16 = B + 16 * sb;
    const coeff_t* b17 = B + 17 * sb;
    const coeff_t* b18 = B + 18 * sb;
    const coeff_t* b19 = B + 19 * sb;
    const coeff_t* b20 = B + 20 * sb;
    const coeff_t* b21 = B + 21 * sb;
    const coeff_t* b22 = B + 22 * sb;
    const coeff_t* b23 = B + 23 * sb;
    const coeff_t* b24 = B + 24 * sb;
    const coeff_t* b25 = B + 25 * sb;
    const coeff_t* b26 = B + 26 * sb;
    const coeff_t* b27 = B + 27 * sb;
    const coeff_t* b28 = B + 28 * sb;
    const coeff_t* b29 = B + 29 * sb;
    const coeff_t* b30 = B + 30 * sb;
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
    coeff_t* r10 = R + 10 * sr;
    coeff_t* r11 = R + 11 * sr;
    coeff_t* r12 = R + 12 * sr;
    coeff_t* r13 = R + 13 * sr;
    coeff_t* r14 = R + 14 * sr;
    coeff_t* r15 = R + 15 * sr;
    coeff_t* r16 = R + 16 * sr;
    coeff_t* r17 = R + 17 * sr;
    coeff_t* r18 = R + 18 * sr;
    coeff_t* r19 = R + 19 * sr;
    coeff_t* r20 = R + 20 * sr;
    coeff_t* r21 = R + 21 * sr;
    coeff_t* r22 = R + 22 * sr;
    coeff_t* r23 = R + 23 * sr;
    coeff_t* r24 = R + 24 * sr;
    coeff_t* r25 = R + 25 * sr;
    coeff_t* r26 = R + 26 * sr;
    coeff_t* r27 = R + 27 * sr;
    coeff_t* r28 = R + 28 * sr;
    coeff_t* r29 = R + 29 * sr;
    coeff_t* r30 = R + 30 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] = 0.0 + a0[e] * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] = 0.0 + a0[e] * b1[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r2[e] = 0.0 + a0[e] * b2[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r3[e] = 0.0 + a0[e] * b3[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r4[e] = 0.0 + a0[e] * b4[e]; }

    // Order 0 x order 5 -> order 5.
    for (e = 0; e < n; e++) { r5[e] = 0.0 + a0[e] * b5[e]; }

    // Order 0 x order 6 -> order 6.
    for (e = 0; e < n; e++) { r6[e] = 0.0 + a0[e] * b6[e]; }

    // Order 0 x order 7 -> order 7.
    for (e = 0; e < n; e++) { r7[e] = 0.0 + a0[e] * b7[e]; }

    // Order 0 x order 8 -> order 8.
    for (e = 0; e < n; e++) { r8[e] = 0.0 + a0[e] * b8[e]; }

    // Order 0 x order 9 -> order 9.
    for (e = 0; e < n; e++) { r9[e] = 0.0 + a0[e] * b9[e]; }

    // Order 0 x order 10 -> order 10.
    for (e = 0; e < n; e++) { r10[e] = 0.0 + a0[e] * b10[e]; }

    // Order 0 x order 11 -> order 11.
    for (e = 0; e < n; e++) { r11[e] = 0.0 + a0[e] * b11[e]; }

    // Order 0 x order 12 -> order 12.
    for (e = 0; e < n; e++) { r12[e] = 0.0 + a0[e] * b12[e]; }

    // Order 0 x order 13 -> order 13.
    for (e = 0; e < n; e++) { r13[e] = 0.0 + a0[e] * b13[e]; }

    // Order 0 x order 14 -> order 14.
    for (e = 0; e < n; e++) { r14[e] = 0.0 + a0[e] * b14[e]; }

    // Order 0 x order 15 -> order 15.
    for (e = 0; e < n; e++) { r15[e] = 0.0 + a0[e] * b15[e]; }

    // Order 0 x order 16 -> order 16.
    for (e = 0; e < n; e++) { r16[e] = 0.0 + a0[e] * b16[e]; }

    // Order 0 x order 17 -> order 17.
    for (e = 0; e < n; e++) { r17[e] = 0.0 + a0[e] * b17[e]; }

    // Order 0 x order 18 -> order 18.
    for (e = 0; e < n; e++) { r18[e] = 0.0 + a0[e] * b18[e]; }

    // Order 0 x order 19 -> order 19.
    for (e = 0; e < n; e++) { r19[e] = 0.0 + a0[e] * b19[e]; }

    // Order 0 x order 20 -> order 20.
    for (e = 0; e < n; e++) { r20[e] = 0.0 + a0[e] * b20[e]; }

    // Order 0 x order 21 -> order 21.
    for (e = 0; e < n; e++) { r21[e] = 0.0 + a0[e] * b21[e]; }

    // Order 0 x order 22 -> order 22.
    for (e = 0; e < n; e++) { r22[e] = 0.0 + a0[e] * b22[e]; }

    // Order 0 x order 23 -> order 23.
    for (e = 0; e < n; e++) { r23[e] = 0.0 + a0[e] * b23[e]; }

    // Order 0 x order 24 -> order 24.
    for (e = 0; e < n; e++) { r24[e] = 0.0 + a0[e] * b24[e]; }

    // Order 0 x order 25 -> order 25.
    for (e = 0; e < n; e++) { r25[e] = 0.0 + a0[e] * b25[e]; }

    // Order 0 x order 26 -> order 26.
    for (e = 0; e < n; e++) { r26[e] = 0.0 + a0[e] * b26[e]; }

    // Order 0 x order 27 -> order 27.
    for (e = 0; e < n; e++) { r27[e] = 0.0 + a0[e] * b27[e]; }

    // Order 0 x order 28 -> order 28.
    for (e = 0; e < n; e++) { r28[e] = 0.0 + a0[e] * b28[e]; }

    // Order 0 x order 29 -> order 29.
    for (e = 0; e < n; e++) { r29[e] = 0.0 + a0[e] * b29[e]; }

    // Order 0 x order 30 -> order 30.
    for (e = 0; e < n; e++) { r30[e] = 0.0 + a0[e] * b30[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1[e] * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a1[e] * b1[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a1[e] * b2[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a1[e] * b3[e]; }

    // Order 1 x order 4 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a1[e] * b4[e]; }

    // Order 1 x order 5 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a1[e] * b5[e]; }

    // Order 1 x order 6 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a1[e] * b6[e]; }

    // Order 1 x order 7 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a1[e] * b7[e]; }

    // Order 1 x order 8 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a1[e] * b8[e]; }

    // Order 1 x order 9 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a1[e] * b9[e]; }

    // Order 1 x order 10 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a1[e] * b10[e]; }

    // Order 1 x order 11 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a1[e] * b11[e]; }

    // Order 1 x order 12 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a1[e] * b12[e]; }

    // Order 1 x order 13 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a1[e] * b13[e]; }

    // Order 1 x order 14 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a1[e] * b14[e]; }

    // Order 1 x order 15 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a1[e] * b15[e]; }

    // Order 1 x order 16 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a1[e] * b16[e]; }

    // Order 1 x order 17 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a1[e] * b17[e]; }

    // Order 1 x order 18 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a1[e] * b18[e]; }

    // Order 1 x order 19 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a1[e] * b19[e]; }

    // Order 1 x order 20 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a1[e] * b20[e]; }

    // Order 1 x order 21 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a1[e] * b21[e]; }

    // Order 1 x order 22 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a1[e] * b22[e]; }

    // Order 1 x order 23 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a1[e] * b23[e]; }

    // Order 1 x order 24 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a1[e] * b24[e]; }

    // Order 1 x order 25 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a1[e] * b25[e]; }

    // Order 1 x order 26 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a1[e] * b26[e]; }

    // Order 1 x order 27 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a1[e] * b27[e]; }

    // Order 1 x order 28 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a1[e] * b28[e]; }

    // Order 1 x order 29 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a1[e] * b29[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a2[e] * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a2[e] * b1[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a2[e] * b2[e]; }

    // Order 2 x order 3 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a2[e] * b3[e]; }

    // Order 2 x order 4 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a2[e] * b4[e]; }

    // Order 2 x order 5 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a2[e] * b5[e]; }

    // Order 2 x order 6 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a2[e] * b6[e]; }

    // Order 2 x order 7 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a2[e] * b7[e]; }

    // Order 2 x order 8 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a2[e] * b8[e]; }

    // Order 2 x order 9 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a2[e] * b9[e]; }

    // Order 2 x order 10 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a2[e] * b10[e]; }

    // Order 2 x order 11 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a2[e] * b11[e]; }

    // Order 2 x order 12 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a2[e] * b12[e]; }

    // Order 2 x order 13 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a2[e] * b13[e]; }

    // Order 2 x order 14 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a2[e] * b14[e]; }

    // Order 2 x order 15 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a2[e] * b15[e]; }

    // Order 2 x order 16 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a2[e] * b16[e]; }

    // Order 2 x order 17 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a2[e] * b17[e]; }

    // Order 2 x order 18 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a2[e] * b18[e]; }

    // Order 2 x order 19 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a2[e] * b19[e]; }

    // Order 2 x order 20 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a2[e] * b20[e]; }

    // Order 2 x order 21 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a2[e] * b21[e]; }

    // Order 2 x order 22 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a2[e] * b22[e]; }

    // Order 2 x order 23 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a2[e] * b23[e]; }

    // Order 2 x order 24 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a2[e] * b24[e]; }

    // Order 2 x order 25 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a2[e] * b25[e]; }

    // Order 2 x order 26 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a2[e] * b26[e]; }

    // Order 2 x order 27 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a2[e] * b27[e]; }

    // Order 2 x order 28 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a2[e] * b28[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a3[e] * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a3[e] * b1[e]; }

    // Order 3 x order 2 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a3[e] * b2[e]; }

    // Order 3 x order 3 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a3[e] * b3[e]; }

    // Order 3 x order 4 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a3[e] * b4[e]; }

    // Order 3 x order 5 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a3[e] * b5[e]; }

    // Order 3 x order 6 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a3[e] * b6[e]; }

    // Order 3 x order 7 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a3[e] * b7[e]; }

    // Order 3 x order 8 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a3[e] * b8[e]; }

    // Order 3 x order 9 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a3[e] * b9[e]; }

    // Order 3 x order 10 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a3[e] * b10[e]; }

    // Order 3 x order 11 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a3[e] * b11[e]; }

    // Order 3 x order 12 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a3[e] * b12[e]; }

    // Order 3 x order 13 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a3[e] * b13[e]; }

    // Order 3 x order 14 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a3[e] * b14[e]; }

    // Order 3 x order 15 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a3[e] * b15[e]; }

    // Order 3 x order 16 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a3[e] * b16[e]; }

    // Order 3 x order 17 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a3[e] * b17[e]; }

    // Order 3 x order 18 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a3[e] * b18[e]; }

    // Order 3 x order 19 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a3[e] * b19[e]; }

    // Order 3 x order 20 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a3[e] * b20[e]; }

    // Order 3 x order 21 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a3[e] * b21[e]; }

    // Order 3 x order 22 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a3[e] * b22[e]; }

    // Order 3 x order 23 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a3[e] * b23[e]; }

    // Order 3 x order 24 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a3[e] * b24[e]; }

    // Order 3 x order 25 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a3[e] * b25[e]; }

    // Order 3 x order 26 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a3[e] * b26[e]; }

    // Order 3 x order 27 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a3[e] * b27[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a4[e] * b0[e]; }

    // Order 4 x order 1 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a4[e] * b1[e]; }

    // Order 4 x order 2 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a4[e] * b2[e]; }

    // Order 4 x order 3 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a4[e] * b3[e]; }

    // Order 4 x order 4 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a4[e] * b4[e]; }

    // Order 4 x order 5 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a4[e] * b5[e]; }

    // Order 4 x order 6 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a4[e] * b6[e]; }

    // Order 4 x order 7 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a4[e] * b7[e]; }

    // Order 4 x order 8 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a4[e] * b8[e]; }

    // Order 4 x order 9 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a4[e] * b9[e]; }

    // Order 4 x order 10 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a4[e] * b10[e]; }

    // Order 4 x order 11 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a4[e] * b11[e]; }

    // Order 4 x order 12 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a4[e] * b12[e]; }

    // Order 4 x order 13 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a4[e] * b13[e]; }

    // Order 4 x order 14 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a4[e] * b14[e]; }

    // Order 4 x order 15 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a4[e] * b15[e]; }

    // Order 4 x order 16 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a4[e] * b16[e]; }

    // Order 4 x order 17 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a4[e] * b17[e]; }

    // Order 4 x order 18 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a4[e] * b18[e]; }

    // Order 4 x order 19 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a4[e] * b19[e]; }

    // Order 4 x order 20 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a4[e] * b20[e]; }

    // Order 4 x order 21 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a4[e] * b21[e]; }

    // Order 4 x order 22 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a4[e] * b22[e]; }

    // Order 4 x order 23 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a4[e] * b23[e]; }

    // Order 4 x order 24 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a4[e] * b24[e]; }

    // Order 4 x order 25 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a4[e] * b25[e]; }

    // Order 4 x order 26 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a4[e] * b26[e]; }

    // Order 5 x order 0 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a5[e] * b0[e]; }

    // Order 5 x order 1 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a5[e] * b1[e]; }

    // Order 5 x order 2 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a5[e] * b2[e]; }

    // Order 5 x order 3 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a5[e] * b3[e]; }

    // Order 5 x order 4 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a5[e] * b4[e]; }

    // Order 5 x order 5 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a5[e] * b5[e]; }

    // Order 5 x order 6 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a5[e] * b6[e]; }

    // Order 5 x order 7 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a5[e] * b7[e]; }

    // Order 5 x order 8 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a5[e] * b8[e]; }

    // Order 5 x order 9 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a5[e] * b9[e]; }

    // Order 5 x order 10 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a5[e] * b10[e]; }

    // Order 5 x order 11 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a5[e] * b11[e]; }

    // Order 5 x order 12 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a5[e] * b12[e]; }

    // Order 5 x order 13 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a5[e] * b13[e]; }

    // Order 5 x order 14 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a5[e] * b14[e]; }

    // Order 5 x order 15 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a5[e] * b15[e]; }

    // Order 5 x order 16 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a5[e] * b16[e]; }

    // Order 5 x order 17 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a5[e] * b17[e]; }

    // Order 5 x order 18 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a5[e] * b18[e]; }

    // Order 5 x order 19 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a5[e] * b19[e]; }

    // Order 5 x order 20 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a5[e] * b20[e]; }

    // Order 5 x order 21 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a5[e] * b21[e]; }

    // Order 5 x order 22 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a5[e] * b22[e]; }

    // Order 5 x order 23 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a5[e] * b23[e]; }

    // Order 5 x order 24 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a5[e] * b24[e]; }

    // Order 5 x order 25 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a5[e] * b25[e]; }

    // Order 6 x order 0 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a6[e] * b0[e]; }

    // Order 6 x order 1 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a6[e] * b1[e]; }

    // Order 6 x order 2 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a6[e] * b2[e]; }

    // Order 6 x order 3 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a6[e] * b3[e]; }

    // Order 6 x order 4 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a6[e] * b4[e]; }

    // Order 6 x order 5 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a6[e] * b5[e]; }

    // Order 6 x order 6 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a6[e] * b6[e]; }

    // Order 6 x order 7 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a6[e] * b7[e]; }

    // Order 6 x order 8 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a6[e] * b8[e]; }

    // Order 6 x order 9 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a6[e] * b9[e]; }

    // Order 6 x order 10 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a6[e] * b10[e]; }

    // Order 6 x order 11 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a6[e] * b11[e]; }

    // Order 6 x order 12 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a6[e] * b12[e]; }

    // Order 6 x order 13 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a6[e] * b13[e]; }

    // Order 6 x order 14 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a6[e] * b14[e]; }

    // Order 6 x order 15 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a6[e] * b15[e]; }

    // Order 6 x order 16 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a6[e] * b16[e]; }

    // Order 6 x order 17 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a6[e] * b17[e]; }

    // Order 6 x order 18 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a6[e] * b18[e]; }

    // Order 6 x order 19 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a6[e] * b19[e]; }

    // Order 6 x order 20 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a6[e] * b20[e]; }

    // Order 6 x order 21 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a6[e] * b21[e]; }

    // Order 6 x order 22 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a6[e] * b22[e]; }

    // Order 6 x order 23 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a6[e] * b23[e]; }

    // Order 6 x order 24 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a6[e] * b24[e]; }

    // Order 7 x order 0 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a7[e] * b0[e]; }

    // Order 7 x order 1 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a7[e] * b1[e]; }

    // Order 7 x order 2 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a7[e] * b2[e]; }

    // Order 7 x order 3 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a7[e] * b3[e]; }

    // Order 7 x order 4 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a7[e] * b4[e]; }

    // Order 7 x order 5 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a7[e] * b5[e]; }

    // Order 7 x order 6 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a7[e] * b6[e]; }

    // Order 7 x order 7 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a7[e] * b7[e]; }

    // Order 7 x order 8 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a7[e] * b8[e]; }

    // Order 7 x order 9 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a7[e] * b9[e]; }

    // Order 7 x order 10 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a7[e] * b10[e]; }

    // Order 7 x order 11 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a7[e] * b11[e]; }

    // Order 7 x order 12 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a7[e] * b12[e]; }

    // Order 7 x order 13 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a7[e] * b13[e]; }

    // Order 7 x order 14 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a7[e] * b14[e]; }

    // Order 7 x order 15 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a7[e] * b15[e]; }

    // Order 7 x order 16 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a7[e] * b16[e]; }

    // Order 7 x order 17 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a7[e] * b17[e]; }

    // Order 7 x order 18 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a7[e] * b18[e]; }

    // Order 7 x order 19 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a7[e] * b19[e]; }

    // Order 7 x order 20 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a7[e] * b20[e]; }

    // Order 7 x order 21 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a7[e] * b21[e]; }

    // Order 7 x order 22 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a7[e] * b22[e]; }

    // Order 7 x order 23 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a7[e] * b23[e]; }

    // Order 8 x order 0 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a8[e] * b0[e]; }

    // Order 8 x order 1 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a8[e] * b1[e]; }

    // Order 8 x order 2 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a8[e] * b2[e]; }

    // Order 8 x order 3 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a8[e] * b3[e]; }

    // Order 8 x order 4 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a8[e] * b4[e]; }

    // Order 8 x order 5 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a8[e] * b5[e]; }

    // Order 8 x order 6 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a8[e] * b6[e]; }

    // Order 8 x order 7 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a8[e] * b7[e]; }

    // Order 8 x order 8 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a8[e] * b8[e]; }

    // Order 8 x order 9 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a8[e] * b9[e]; }

    // Order 8 x order 10 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a8[e] * b10[e]; }

    // Order 8 x order 11 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a8[e] * b11[e]; }

    // Order 8 x order 12 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a8[e] * b12[e]; }

    // Order 8 x order 13 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a8[e] * b13[e]; }

    // Order 8 x order 14 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a8[e] * b14[e]; }

    // Order 8 x order 15 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a8[e] * b15[e]; }

    // Order 8 x order 16 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a8[e] * b16[e]; }

    // Order 8 x order 17 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a8[e] * b17[e]; }

    // Order 8 x order 18 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a8[e] * b18[e]; }

    // Order 8 x order 19 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a8[e] * b19[e]; }

    // Order 8 x order 20 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a8[e] * b20[e]; }

    // Order 8 x order 21 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a8[e] * b21[e]; }

    // Order 8 x order 22 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a8[e] * b22[e]; }

    // Order 9 x order 0 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a9[e] * b0[e]; }

    // Order 9 x order 1 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a9[e] * b1[e]; }

    // Order 9 x order 2 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a9[e] * b2[e]; }

    // Order 9 x order 3 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a9[e] * b3[e]; }

    // Order 9 x order 4 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a9[e] * b4[e]; }

    // Order 9 x order 5 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a9[e] * b5[e]; }

    // Order 9 x order 6 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a9[e] * b6[e]; }

    // Order 9 x order 7 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a9[e] * b7[e]; }

    // Order 9 x order 8 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a9[e] * b8[e]; }

    // Order 9 x order 9 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a9[e] * b9[e]; }

    // Order 9 x order 10 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a9[e] * b10[e]; }

    // Order 9 x order 11 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a9[e] * b11[e]; }

    // Order 9 x order 12 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a9[e] * b12[e]; }

    // Order 9 x order 13 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a9[e] * b13[e]; }

    // Order 9 x order 14 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a9[e] * b14[e]; }

    // Order 9 x order 15 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a9[e] * b15[e]; }

    // Order 9 x order 16 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a9[e] * b16[e]; }

    // Order 9 x order 17 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a9[e] * b17[e]; }

    // Order 9 x order 18 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a9[e] * b18[e]; }

    // Order 9 x order 19 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a9[e] * b19[e]; }

    // Order 9 x order 20 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a9[e] * b20[e]; }

    // Order 9 x order 21 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a9[e] * b21[e]; }

    // Order 10 x order 0 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a10[e] * b0[e]; }

    // Order 10 x order 1 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a10[e] * b1[e]; }

    // Order 10 x order 2 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a10[e] * b2[e]; }

    // Order 10 x order 3 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a10[e] * b3[e]; }

    // Order 10 x order 4 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a10[e] * b4[e]; }

    // Order 10 x order 5 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a10[e] * b5[e]; }

    // Order 10 x order 6 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a10[e] * b6[e]; }

    // Order 10 x order 7 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a10[e] * b7[e]; }

    // Order 10 x order 8 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a10[e] * b8[e]; }

    // Order 10 x order 9 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a10[e] * b9[e]; }

    // Order 10 x order 10 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a10[e] * b10[e]; }

    // Order 10 x order 11 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a10[e] * b11[e]; }

    // Order 10 x order 12 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a10[e] * b12[e]; }

    // Order 10 x order 13 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a10[e] * b13[e]; }

    // Order 10 x order 14 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a10[e] * b14[e]; }

    // Order 10 x order 15 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a10[e] * b15[e]; }

    // Order 10 x order 16 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a10[e] * b16[e]; }

    // Order 10 x order 17 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a10[e] * b17[e]; }

    // Order 10 x order 18 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a10[e] * b18[e]; }

    // Order 10 x order 19 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a10[e] * b19[e]; }

    // Order 10 x order 20 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a10[e] * b20[e]; }

    // Order 11 x order 0 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a11[e] * b0[e]; }

    // Order 11 x order 1 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a11[e] * b1[e]; }

    // Order 11 x order 2 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a11[e] * b2[e]; }

    // Order 11 x order 3 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a11[e] * b3[e]; }

    // Order 11 x order 4 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a11[e] * b4[e]; }

    // Order 11 x order 5 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a11[e] * b5[e]; }

    // Order 11 x order 6 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a11[e] * b6[e]; }

    // Order 11 x order 7 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a11[e] * b7[e]; }

    // Order 11 x order 8 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a11[e] * b8[e]; }

    // Order 11 x order 9 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a11[e] * b9[e]; }

    // Order 11 x order 10 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a11[e] * b10[e]; }

    // Order 11 x order 11 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a11[e] * b11[e]; }

    // Order 11 x order 12 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a11[e] * b12[e]; }

    // Order 11 x order 13 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a11[e] * b13[e]; }

    // Order 11 x order 14 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a11[e] * b14[e]; }

    // Order 11 x order 15 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a11[e] * b15[e]; }

    // Order 11 x order 16 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a11[e] * b16[e]; }

    // Order 11 x order 17 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a11[e] * b17[e]; }

    // Order 11 x order 18 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a11[e] * b18[e]; }

    // Order 11 x order 19 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a11[e] * b19[e]; }

    // Order 12 x order 0 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a12[e] * b0[e]; }

    // Order 12 x order 1 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a12[e] * b1[e]; }

    // Order 12 x order 2 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a12[e] * b2[e]; }

    // Order 12 x order 3 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a12[e] * b3[e]; }

    // Order 12 x order 4 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a12[e] * b4[e]; }

    // Order 12 x order 5 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a12[e] * b5[e]; }

    // Order 12 x order 6 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a12[e] * b6[e]; }

    // Order 12 x order 7 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a12[e] * b7[e]; }

    // Order 12 x order 8 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a12[e] * b8[e]; }

    // Order 12 x order 9 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a12[e] * b9[e]; }

    // Order 12 x order 10 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a12[e] * b10[e]; }

    // Order 12 x order 11 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a12[e] * b11[e]; }

    // Order 12 x order 12 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a12[e] * b12[e]; }

    // Order 12 x order 13 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a12[e] * b13[e]; }

    // Order 12 x order 14 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a12[e] * b14[e]; }

    // Order 12 x order 15 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a12[e] * b15[e]; }

    // Order 12 x order 16 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a12[e] * b16[e]; }

    // Order 12 x order 17 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a12[e] * b17[e]; }

    // Order 12 x order 18 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a12[e] * b18[e]; }

    // Order 13 x order 0 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a13[e] * b0[e]; }

    // Order 13 x order 1 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a13[e] * b1[e]; }

    // Order 13 x order 2 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a13[e] * b2[e]; }

    // Order 13 x order 3 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a13[e] * b3[e]; }

    // Order 13 x order 4 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a13[e] * b4[e]; }

    // Order 13 x order 5 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a13[e] * b5[e]; }

    // Order 13 x order 6 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a13[e] * b6[e]; }

    // Order 13 x order 7 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a13[e] * b7[e]; }

    // Order 13 x order 8 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a13[e] * b8[e]; }

    // Order 13 x order 9 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a13[e] * b9[e]; }

    // Order 13 x order 10 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a13[e] * b10[e]; }

    // Order 13 x order 11 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a13[e] * b11[e]; }

    // Order 13 x order 12 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a13[e] * b12[e]; }

    // Order 13 x order 13 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a13[e] * b13[e]; }

    // Order 13 x order 14 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a13[e] * b14[e]; }

    // Order 13 x order 15 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a13[e] * b15[e]; }

    // Order 13 x order 16 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a13[e] * b16[e]; }

    // Order 13 x order 17 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a13[e] * b17[e]; }

    // Order 14 x order 0 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a14[e] * b0[e]; }

    // Order 14 x order 1 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a14[e] * b1[e]; }

    // Order 14 x order 2 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a14[e] * b2[e]; }

    // Order 14 x order 3 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a14[e] * b3[e]; }

    // Order 14 x order 4 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a14[e] * b4[e]; }

    // Order 14 x order 5 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a14[e] * b5[e]; }

    // Order 14 x order 6 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a14[e] * b6[e]; }

    // Order 14 x order 7 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a14[e] * b7[e]; }

    // Order 14 x order 8 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a14[e] * b8[e]; }

    // Order 14 x order 9 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a14[e] * b9[e]; }

    // Order 14 x order 10 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a14[e] * b10[e]; }

    // Order 14 x order 11 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a14[e] * b11[e]; }

    // Order 14 x order 12 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a14[e] * b12[e]; }

    // Order 14 x order 13 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a14[e] * b13[e]; }

    // Order 14 x order 14 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a14[e] * b14[e]; }

    // Order 14 x order 15 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a14[e] * b15[e]; }

    // Order 14 x order 16 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a14[e] * b16[e]; }

    // Order 15 x order 0 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a15[e] * b0[e]; }

    // Order 15 x order 1 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a15[e] * b1[e]; }

    // Order 15 x order 2 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a15[e] * b2[e]; }

    // Order 15 x order 3 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a15[e] * b3[e]; }

    // Order 15 x order 4 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a15[e] * b4[e]; }

    // Order 15 x order 5 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a15[e] * b5[e]; }

    // Order 15 x order 6 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a15[e] * b6[e]; }

    // Order 15 x order 7 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a15[e] * b7[e]; }

    // Order 15 x order 8 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a15[e] * b8[e]; }

    // Order 15 x order 9 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a15[e] * b9[e]; }

    // Order 15 x order 10 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a15[e] * b10[e]; }

    // Order 15 x order 11 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a15[e] * b11[e]; }

    // Order 15 x order 12 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a15[e] * b12[e]; }

    // Order 15 x order 13 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a15[e] * b13[e]; }

    // Order 15 x order 14 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a15[e] * b14[e]; }

    // Order 15 x order 15 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a15[e] * b15[e]; }

    // Order 16 x order 0 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a16[e] * b0[e]; }

    // Order 16 x order 1 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a16[e] * b1[e]; }

    // Order 16 x order 2 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a16[e] * b2[e]; }

    // Order 16 x order 3 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a16[e] * b3[e]; }

    // Order 16 x order 4 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a16[e] * b4[e]; }

    // Order 16 x order 5 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a16[e] * b5[e]; }

    // Order 16 x order 6 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a16[e] * b6[e]; }

    // Order 16 x order 7 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a16[e] * b7[e]; }

    // Order 16 x order 8 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a16[e] * b8[e]; }

    // Order 16 x order 9 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a16[e] * b9[e]; }

    // Order 16 x order 10 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a16[e] * b10[e]; }

    // Order 16 x order 11 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a16[e] * b11[e]; }

    // Order 16 x order 12 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a16[e] * b12[e]; }

    // Order 16 x order 13 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a16[e] * b13[e]; }

    // Order 16 x order 14 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a16[e] * b14[e]; }

    // Order 17 x order 0 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a17[e] * b0[e]; }

    // Order 17 x order 1 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a17[e] * b1[e]; }

    // Order 17 x order 2 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a17[e] * b2[e]; }

    // Order 17 x order 3 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a17[e] * b3[e]; }

    // Order 17 x order 4 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a17[e] * b4[e]; }

    // Order 17 x order 5 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a17[e] * b5[e]; }

    // Order 17 x order 6 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a17[e] * b6[e]; }

    // Order 17 x order 7 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a17[e] * b7[e]; }

    // Order 17 x order 8 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a17[e] * b8[e]; }

    // Order 17 x order 9 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a17[e] * b9[e]; }

    // Order 17 x order 10 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a17[e] * b10[e]; }

    // Order 17 x order 11 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a17[e] * b11[e]; }

    // Order 17 x order 12 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a17[e] * b12[e]; }

    // Order 17 x order 13 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a17[e] * b13[e]; }

    // Order 18 x order 0 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a18[e] * b0[e]; }

    // Order 18 x order 1 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a18[e] * b1[e]; }

    // Order 18 x order 2 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a18[e] * b2[e]; }

    // Order 18 x order 3 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a18[e] * b3[e]; }

    // Order 18 x order 4 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a18[e] * b4[e]; }

    // Order 18 x order 5 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a18[e] * b5[e]; }

    // Order 18 x order 6 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a18[e] * b6[e]; }

    // Order 18 x order 7 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a18[e] * b7[e]; }

    // Order 18 x order 8 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a18[e] * b8[e]; }

    // Order 18 x order 9 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a18[e] * b9[e]; }

    // Order 18 x order 10 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a18[e] * b10[e]; }

    // Order 18 x order 11 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a18[e] * b11[e]; }

    // Order 18 x order 12 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a18[e] * b12[e]; }

    // Order 19 x order 0 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a19[e] * b0[e]; }

    // Order 19 x order 1 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a19[e] * b1[e]; }

    // Order 19 x order 2 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a19[e] * b2[e]; }

    // Order 19 x order 3 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a19[e] * b3[e]; }

    // Order 19 x order 4 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a19[e] * b4[e]; }

    // Order 19 x order 5 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a19[e] * b5[e]; }

    // Order 19 x order 6 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a19[e] * b6[e]; }

    // Order 19 x order 7 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a19[e] * b7[e]; }

    // Order 19 x order 8 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a19[e] * b8[e]; }

    // Order 19 x order 9 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a19[e] * b9[e]; }

    // Order 19 x order 10 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a19[e] * b10[e]; }

    // Order 19 x order 11 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a19[e] * b11[e]; }

    // Order 20 x order 0 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a20[e] * b0[e]; }

    // Order 20 x order 1 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a20[e] * b1[e]; }

    // Order 20 x order 2 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a20[e] * b2[e]; }

    // Order 20 x order 3 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a20[e] * b3[e]; }

    // Order 20 x order 4 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a20[e] * b4[e]; }

    // Order 20 x order 5 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a20[e] * b5[e]; }

    // Order 20 x order 6 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a20[e] * b6[e]; }

    // Order 20 x order 7 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a20[e] * b7[e]; }

    // Order 20 x order 8 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a20[e] * b8[e]; }

    // Order 20 x order 9 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a20[e] * b9[e]; }

    // Order 20 x order 10 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a20[e] * b10[e]; }

    // Order 21 x order 0 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a21[e] * b0[e]; }

    // Order 21 x order 1 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a21[e] * b1[e]; }

    // Order 21 x order 2 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a21[e] * b2[e]; }

    // Order 21 x order 3 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a21[e] * b3[e]; }

    // Order 21 x order 4 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a21[e] * b4[e]; }

    // Order 21 x order 5 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a21[e] * b5[e]; }

    // Order 21 x order 6 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a21[e] * b6[e]; }

    // Order 21 x order 7 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a21[e] * b7[e]; }

    // Order 21 x order 8 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a21[e] * b8[e]; }

    // Order 21 x order 9 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a21[e] * b9[e]; }

    // Order 22 x order 0 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a22[e] * b0[e]; }

    // Order 22 x order 1 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a22[e] * b1[e]; }

    // Order 22 x order 2 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a22[e] * b2[e]; }

    // Order 22 x order 3 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a22[e] * b3[e]; }

    // Order 22 x order 4 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a22[e] * b4[e]; }

    // Order 22 x order 5 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a22[e] * b5[e]; }

    // Order 22 x order 6 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a22[e] * b6[e]; }

    // Order 22 x order 7 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a22[e] * b7[e]; }

    // Order 22 x order 8 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a22[e] * b8[e]; }

    // Order 23 x order 0 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a23[e] * b0[e]; }

    // Order 23 x order 1 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a23[e] * b1[e]; }

    // Order 23 x order 2 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a23[e] * b2[e]; }

    // Order 23 x order 3 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a23[e] * b3[e]; }

    // Order 23 x order 4 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a23[e] * b4[e]; }

    // Order 23 x order 5 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a23[e] * b5[e]; }

    // Order 23 x order 6 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a23[e] * b6[e]; }

    // Order 23 x order 7 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a23[e] * b7[e]; }

    // Order 24 x order 0 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a24[e] * b0[e]; }

    // Order 24 x order 1 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a24[e] * b1[e]; }

    // Order 24 x order 2 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a24[e] * b2[e]; }

    // Order 24 x order 3 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a24[e] * b3[e]; }

    // Order 24 x order 4 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a24[e] * b4[e]; }

    // Order 24 x order 5 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a24[e] * b5[e]; }

    // Order 24 x order 6 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a24[e] * b6[e]; }

    // Order 25 x order 0 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a25[e] * b0[e]; }

    // Order 25 x order 1 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a25[e] * b1[e]; }

    // Order 25 x order 2 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a25[e] * b2[e]; }

    // Order 25 x order 3 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a25[e] * b3[e]; }

    // Order 25 x order 4 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a25[e] * b4[e]; }

    // Order 25 x order 5 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a25[e] * b5[e]; }

    // Order 26 x order 0 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a26[e] * b0[e]; }

    // Order 26 x order 1 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a26[e] * b1[e]; }

    // Order 26 x order 2 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a26[e] * b2[e]; }

    // Order 26 x order 3 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a26[e] * b3[e]; }

    // Order 26 x order 4 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a26[e] * b4[e]; }

    // Order 27 x order 0 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a27[e] * b0[e]; }

    // Order 27 x order 1 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a27[e] * b1[e]; }

    // Order 27 x order 2 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a27[e] * b2[e]; }

    // Order 27 x order 3 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a27[e] * b3[e]; }

    // Order 28 x order 0 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a28[e] * b0[e]; }

    // Order 28 x order 1 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a28[e] * b1[e]; }

    // Order 28 x order 2 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a28[e] * b2[e]; }

    // Order 29 x order 0 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a29[e] * b0[e]; }

    // Order 29 x order 1 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a29[e] * b1[e]; }

    // Order 30 x order 0 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a30[e] * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm1n30_kernel_mul_acc(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
    const coeff_t* a10 = A + 10 * sa;
    const coeff_t* a11 = A + 11 * sa;
    const coeff_t* a12 = A + 12 * sa;
    const coeff_t* a13 = A + 13 * sa;
    const coeff_t* a14 = A + 14 * sa;
    const coeff_t* a15 = A + 15 * sa;
    const coeff_t* a16 = A + 16 * sa;
    const coeff_t* a17 = A + 17 * sa;
    const coeff_t* a18 = A + 18 * sa;
    const coeff_t* a19 = A + 19 * sa;
    const coeff_t* a20 = A + 20 * sa;
    const coeff_t* a21 = A + 21 * sa;
    const coeff_t* a22 = A + 22 * sa;
    const coeff_t* a23 = A + 23 * sa;
    const coeff_t* a24 = A + 24 * sa;
    const coeff_t* a25 = A + 25 * sa;
    const coeff_t* a26 = A + 26 * sa;
    const coeff_t* a27 = A + 27 * sa;
    const coeff_t* a28 = A + 28 * sa;
    const coeff_t* a29 = A + 29 * sa;
    const coeff_t* a30 = A + 30 * sa;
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
    const coeff_t* b10 = B + 10 * sb;
    const coeff_t* b11 = B + 11 * sb;
    const coeff_t* b12 = B + 12 * sb;
    const coeff_t* b13 = B + 13 * sb;
    const coeff_t* b14 = B + 14 * sb;
    const coeff_t* b15 = B + 15 * sb;
    const coeff_t* b16 = B + 16 * sb;
    const coeff_t* b17 = B + 17 * sb;
    const coeff_t* b18 = B + 18 * sb;
    const coeff_t* b19 = B + 19 * sb;
    const coeff_t* b20 = B + 20 * sb;
    const coeff_t* b21 = B + 21 * sb;
    const coeff_t* b22 = B + 22 * sb;
    const coeff_t* b23 = B + 23 * sb;
    const coeff_t* b24 = B + 24 * sb;
    const coeff_t* b25 = B + 25 * sb;
    const coeff_t* b26 = B + 26 * sb;
    const coeff_t* b27 = B + 27 * sb;
    const coeff_t* b28 = B + 28 * sb;
    const coeff_t* b29 = B + 29 * sb;
    const coeff_t* b30 = B + 30 * sb;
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
    coeff_t* r10 = R + 10 * sr;
    coeff_t* r11 = R + 11 * sr;
    coeff_t* r12 = R + 12 * sr;
    coeff_t* r13 = R + 13 * sr;
    coeff_t* r14 = R + 14 * sr;
    coeff_t* r15 = R + 15 * sr;
    coeff_t* r16 = R + 16 * sr;
    coeff_t* r17 = R + 17 * sr;
    coeff_t* r18 = R + 18 * sr;
    coeff_t* r19 = R + 19 * sr;
    coeff_t* r20 = R + 20 * sr;
    coeff_t* r21 = R + 21 * sr;
    coeff_t* r22 = R + 22 * sr;
    coeff_t* r23 = R + 23 * sr;
    coeff_t* r24 = R + 24 * sr;
    coeff_t* r25 = R + 25 * sr;
    coeff_t* r26 = R + 26 * sr;
    coeff_t* r27 = R + 27 * sr;
    coeff_t* r28 = R + 28 * sr;
    coeff_t* r29 = R + 29 * sr;
    coeff_t* r30 = R + 30 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] += a0[e] * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a0[e] * b1[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a0[e] * b2[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a0[e] * b3[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a0[e] * b4[e]; }

    // Order 0 x order 5 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a0[e] * b5[e]; }

    // Order 0 x order 6 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a0[e] * b6[e]; }

    // Order 0 x order 7 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a0[e] * b7[e]; }

    // Order 0 x order 8 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a0[e] * b8[e]; }

    // Order 0 x order 9 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a0[e] * b9[e]; }

    // Order 0 x order 10 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a0[e] * b10[e]; }

    // Order 0 x order 11 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a0[e] * b11[e]; }

    // Order 0 x order 12 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a0[e] * b12[e]; }

    // Order 0 x order 13 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a0[e] * b13[e]; }

    // Order 0 x order 14 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a0[e] * b14[e]; }

    // Order 0 x order 15 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a0[e] * b15[e]; }

    // Order 0 x order 16 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a0[e] * b16[e]; }

    // Order 0 x order 17 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a0[e] * b17[e]; }

    // Order 0 x order 18 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a0[e] * b18[e]; }

    // Order 0 x order 19 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a0[e] * b19[e]; }

    // Order 0 x order 20 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a0[e] * b20[e]; }

    // Order 0 x order 21 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a0[e] * b21[e]; }

    // Order 0 x order 22 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a0[e] * b22[e]; }

    // Order 0 x order 23 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a0[e] * b23[e]; }

    // Order 0 x order 24 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a0[e] * b24[e]; }

    // Order 0 x order 25 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a0[e] * b25[e]; }

    // Order 0 x order 26 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a0[e] * b26[e]; }

    // Order 0 x order 27 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a0[e] * b27[e]; }

    // Order 0 x order 28 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a0[e] * b28[e]; }

    // Order 0 x order 29 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a0[e] * b29[e]; }

    // Order 0 x order 30 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a0[e] * b30[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1[e] * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a1[e] * b1[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a1[e] * b2[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a1[e] * b3[e]; }

    // Order 1 x order 4 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a1[e] * b4[e]; }

    // Order 1 x order 5 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a1[e] * b5[e]; }

    // Order 1 x order 6 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a1[e] * b6[e]; }

    // Order 1 x order 7 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a1[e] * b7[e]; }

    // Order 1 x order 8 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a1[e] * b8[e]; }

    // Order 1 x order 9 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a1[e] * b9[e]; }

    // Order 1 x order 10 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a1[e] * b10[e]; }

    // Order 1 x order 11 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a1[e] * b11[e]; }

    // Order 1 x order 12 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a1[e] * b12[e]; }

    // Order 1 x order 13 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a1[e] * b13[e]; }

    // Order 1 x order 14 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a1[e] * b14[e]; }

    // Order 1 x order 15 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a1[e] * b15[e]; }

    // Order 1 x order 16 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a1[e] * b16[e]; }

    // Order 1 x order 17 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a1[e] * b17[e]; }

    // Order 1 x order 18 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a1[e] * b18[e]; }

    // Order 1 x order 19 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a1[e] * b19[e]; }

    // Order 1 x order 20 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a1[e] * b20[e]; }

    // Order 1 x order 21 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a1[e] * b21[e]; }

    // Order 1 x order 22 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a1[e] * b22[e]; }

    // Order 1 x order 23 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a1[e] * b23[e]; }

    // Order 1 x order 24 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a1[e] * b24[e]; }

    // Order 1 x order 25 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a1[e] * b25[e]; }

    // Order 1 x order 26 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a1[e] * b26[e]; }

    // Order 1 x order 27 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a1[e] * b27[e]; }

    // Order 1 x order 28 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a1[e] * b28[e]; }

    // Order 1 x order 29 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a1[e] * b29[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a2[e] * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a2[e] * b1[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a2[e] * b2[e]; }

    // Order 2 x order 3 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a2[e] * b3[e]; }

    // Order 2 x order 4 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a2[e] * b4[e]; }

    // Order 2 x order 5 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a2[e] * b5[e]; }

    // Order 2 x order 6 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a2[e] * b6[e]; }

    // Order 2 x order 7 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a2[e] * b7[e]; }

    // Order 2 x order 8 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a2[e] * b8[e]; }

    // Order 2 x order 9 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a2[e] * b9[e]; }

    // Order 2 x order 10 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a2[e] * b10[e]; }

    // Order 2 x order 11 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a2[e] * b11[e]; }

    // Order 2 x order 12 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a2[e] * b12[e]; }

    // Order 2 x order 13 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a2[e] * b13[e]; }

    // Order 2 x order 14 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a2[e] * b14[e]; }

    // Order 2 x order 15 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a2[e] * b15[e]; }

    // Order 2 x order 16 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a2[e] * b16[e]; }

    // Order 2 x order 17 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a2[e] * b17[e]; }

    // Order 2 x order 18 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a2[e] * b18[e]; }

    // Order 2 x order 19 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a2[e] * b19[e]; }

    // Order 2 x order 20 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a2[e] * b20[e]; }

    // Order 2 x order 21 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a2[e] * b21[e]; }

    // Order 2 x order 22 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a2[e] * b22[e]; }

    // Order 2 x order 23 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a2[e] * b23[e]; }

    // Order 2 x order 24 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a2[e] * b24[e]; }

    // Order 2 x order 25 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a2[e] * b25[e]; }

    // Order 2 x order 26 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a2[e] * b26[e]; }

    // Order 2 x order 27 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a2[e] * b27[e]; }

    // Order 2 x order 28 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a2[e] * b28[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a3[e] * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a3[e] * b1[e]; }

    // Order 3 x order 2 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a3[e] * b2[e]; }

    // Order 3 x order 3 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a3[e] * b3[e]; }

    // Order 3 x order 4 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a3[e] * b4[e]; }

    // Order 3 x order 5 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a3[e] * b5[e]; }

    // Order 3 x order 6 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a3[e] * b6[e]; }

    // Order 3 x order 7 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a3[e] * b7[e]; }

    // Order 3 x order 8 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a3[e] * b8[e]; }

    // Order 3 x order 9 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a3[e] * b9[e]; }

    // Order 3 x order 10 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a3[e] * b10[e]; }

    // Order 3 x order 11 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a3[e] * b11[e]; }

    // Order 3 x order 12 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a3[e] * b12[e]; }

    // Order 3 x order 13 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a3[e] * b13[e]; }

    // Order 3 x order 14 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a3[e] * b14[e]; }

    // Order 3 x order 15 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a3[e] * b15[e]; }

    // Order 3 x order 16 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a3[e] * b16[e]; }

    // Order 3 x order 17 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a3[e] * b17[e]; }

    // Order 3 x order 18 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a3[e] * b18[e]; }

    // Order 3 x order 19 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a3[e] * b19[e]; }

    // Order 3 x order 20 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a3[e] * b20[e]; }

    // Order 3 x order 21 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a3[e] * b21[e]; }

    // Order 3 x order 22 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a3[e] * b22[e]; }

    // Order 3 x order 23 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a3[e] * b23[e]; }

    // Order 3 x order 24 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a3[e] * b24[e]; }

    // Order 3 x order 25 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a3[e] * b25[e]; }

    // Order 3 x order 26 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a3[e] * b26[e]; }

    // Order 3 x order 27 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a3[e] * b27[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a4[e] * b0[e]; }

    // Order 4 x order 1 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a4[e] * b1[e]; }

    // Order 4 x order 2 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a4[e] * b2[e]; }

    // Order 4 x order 3 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a4[e] * b3[e]; }

    // Order 4 x order 4 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a4[e] * b4[e]; }

    // Order 4 x order 5 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a4[e] * b5[e]; }

    // Order 4 x order 6 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a4[e] * b6[e]; }

    // Order 4 x order 7 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a4[e] * b7[e]; }

    // Order 4 x order 8 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a4[e] * b8[e]; }

    // Order 4 x order 9 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a4[e] * b9[e]; }

    // Order 4 x order 10 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a4[e] * b10[e]; }

    // Order 4 x order 11 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a4[e] * b11[e]; }

    // Order 4 x order 12 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a4[e] * b12[e]; }

    // Order 4 x order 13 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a4[e] * b13[e]; }

    // Order 4 x order 14 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a4[e] * b14[e]; }

    // Order 4 x order 15 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a4[e] * b15[e]; }

    // Order 4 x order 16 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a4[e] * b16[e]; }

    // Order 4 x order 17 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a4[e] * b17[e]; }

    // Order 4 x order 18 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a4[e] * b18[e]; }

    // Order 4 x order 19 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a4[e] * b19[e]; }

    // Order 4 x order 20 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a4[e] * b20[e]; }

    // Order 4 x order 21 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a4[e] * b21[e]; }

    // Order 4 x order 22 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a4[e] * b22[e]; }

    // Order 4 x order 23 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a4[e] * b23[e]; }

    // Order 4 x order 24 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a4[e] * b24[e]; }

    // Order 4 x order 25 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a4[e] * b25[e]; }

    // Order 4 x order 26 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a4[e] * b26[e]; }

    // Order 5 x order 0 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a5[e] * b0[e]; }

    // Order 5 x order 1 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a5[e] * b1[e]; }

    // Order 5 x order 2 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a5[e] * b2[e]; }

    // Order 5 x order 3 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a5[e] * b3[e]; }

    // Order 5 x order 4 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a5[e] * b4[e]; }

    // Order 5 x order 5 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a5[e] * b5[e]; }

    // Order 5 x order 6 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a5[e] * b6[e]; }

    // Order 5 x order 7 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a5[e] * b7[e]; }

    // Order 5 x order 8 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a5[e] * b8[e]; }

    // Order 5 x order 9 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a5[e] * b9[e]; }

    // Order 5 x order 10 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a5[e] * b10[e]; }

    // Order 5 x order 11 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a5[e] * b11[e]; }

    // Order 5 x order 12 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a5[e] * b12[e]; }

    // Order 5 x order 13 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a5[e] * b13[e]; }

    // Order 5 x order 14 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a5[e] * b14[e]; }

    // Order 5 x order 15 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a5[e] * b15[e]; }

    // Order 5 x order 16 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a5[e] * b16[e]; }

    // Order 5 x order 17 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a5[e] * b17[e]; }

    // Order 5 x order 18 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a5[e] * b18[e]; }

    // Order 5 x order 19 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a5[e] * b19[e]; }

    // Order 5 x order 20 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a5[e] * b20[e]; }

    // Order 5 x order 21 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a5[e] * b21[e]; }

    // Order 5 x order 22 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a5[e] * b22[e]; }

    // Order 5 x order 23 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a5[e] * b23[e]; }

    // Order 5 x order 24 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a5[e] * b24[e]; }

    // Order 5 x order 25 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a5[e] * b25[e]; }

    // Order 6 x order 0 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a6[e] * b0[e]; }

    // Order 6 x order 1 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a6[e] * b1[e]; }

    // Order 6 x order 2 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a6[e] * b2[e]; }

    // Order 6 x order 3 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a6[e] * b3[e]; }

    // Order 6 x order 4 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a6[e] * b4[e]; }

    // Order 6 x order 5 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a6[e] * b5[e]; }

    // Order 6 x order 6 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a6[e] * b6[e]; }

    // Order 6 x order 7 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a6[e] * b7[e]; }

    // Order 6 x order 8 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a6[e] * b8[e]; }

    // Order 6 x order 9 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a6[e] * b9[e]; }

    // Order 6 x order 10 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a6[e] * b10[e]; }

    // Order 6 x order 11 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a6[e] * b11[e]; }

    // Order 6 x order 12 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a6[e] * b12[e]; }

    // Order 6 x order 13 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a6[e] * b13[e]; }

    // Order 6 x order 14 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a6[e] * b14[e]; }

    // Order 6 x order 15 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a6[e] * b15[e]; }

    // Order 6 x order 16 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a6[e] * b16[e]; }

    // Order 6 x order 17 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a6[e] * b17[e]; }

    // Order 6 x order 18 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a6[e] * b18[e]; }

    // Order 6 x order 19 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a6[e] * b19[e]; }

    // Order 6 x order 20 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a6[e] * b20[e]; }

    // Order 6 x order 21 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a6[e] * b21[e]; }

    // Order 6 x order 22 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a6[e] * b22[e]; }

    // Order 6 x order 23 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a6[e] * b23[e]; }

    // Order 6 x order 24 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a6[e] * b24[e]; }

    // Order 7 x order 0 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a7[e] * b0[e]; }

    // Order 7 x order 1 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a7[e] * b1[e]; }

    // Order 7 x order 2 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a7[e] * b2[e]; }

    // Order 7 x order 3 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a7[e] * b3[e]; }

    // Order 7 x order 4 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a7[e] * b4[e]; }

    // Order 7 x order 5 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a7[e] * b5[e]; }

    // Order 7 x order 6 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a7[e] * b6[e]; }

    // Order 7 x order 7 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a7[e] * b7[e]; }

    // Order 7 x order 8 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a7[e] * b8[e]; }

    // Order 7 x order 9 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a7[e] * b9[e]; }

    // Order 7 x order 10 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a7[e] * b10[e]; }

    // Order 7 x order 11 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a7[e] * b11[e]; }

    // Order 7 x order 12 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a7[e] * b12[e]; }

    // Order 7 x order 13 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a7[e] * b13[e]; }

    // Order 7 x order 14 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a7[e] * b14[e]; }

    // Order 7 x order 15 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a7[e] * b15[e]; }

    // Order 7 x order 16 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a7[e] * b16[e]; }

    // Order 7 x order 17 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a7[e] * b17[e]; }

    // Order 7 x order 18 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a7[e] * b18[e]; }

    // Order 7 x order 19 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a7[e] * b19[e]; }

    // Order 7 x order 20 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a7[e] * b20[e]; }

    // Order 7 x order 21 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a7[e] * b21[e]; }

    // Order 7 x order 22 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a7[e] * b22[e]; }

    // Order 7 x order 23 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a7[e] * b23[e]; }

    // Order 8 x order 0 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a8[e] * b0[e]; }

    // Order 8 x order 1 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a8[e] * b1[e]; }

    // Order 8 x order 2 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a8[e] * b2[e]; }

    // Order 8 x order 3 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a8[e] * b3[e]; }

    // Order 8 x order 4 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a8[e] * b4[e]; }

    // Order 8 x order 5 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a8[e] * b5[e]; }

    // Order 8 x order 6 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a8[e] * b6[e]; }

    // Order 8 x order 7 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a8[e] * b7[e]; }

    // Order 8 x order 8 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a8[e] * b8[e]; }

    // Order 8 x order 9 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a8[e] * b9[e]; }

    // Order 8 x order 10 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a8[e] * b10[e]; }

    // Order 8 x order 11 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a8[e] * b11[e]; }

    // Order 8 x order 12 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a8[e] * b12[e]; }

    // Order 8 x order 13 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a8[e] * b13[e]; }

    // Order 8 x order 14 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a8[e] * b14[e]; }

    // Order 8 x order 15 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a8[e] * b15[e]; }

    // Order 8 x order 16 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a8[e] * b16[e]; }

    // Order 8 x order 17 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a8[e] * b17[e]; }

    // Order 8 x order 18 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a8[e] * b18[e]; }

    // Order 8 x order 19 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a8[e] * b19[e]; }

    // Order 8 x order 20 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a8[e] * b20[e]; }

    // Order 8 x order 21 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a8[e] * b21[e]; }

    // Order 8 x order 22 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a8[e] * b22[e]; }

    // Order 9 x order 0 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a9[e] * b0[e]; }

    // Order 9 x order 1 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a9[e] * b1[e]; }

    // Order 9 x order 2 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a9[e] * b2[e]; }

    // Order 9 x order 3 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a9[e] * b3[e]; }

    // Order 9 x order 4 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a9[e] * b4[e]; }

    // Order 9 x order 5 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a9[e] * b5[e]; }

    // Order 9 x order 6 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a9[e] * b6[e]; }

    // Order 9 x order 7 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a9[e] * b7[e]; }

    // Order 9 x order 8 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a9[e] * b8[e]; }

    // Order 9 x order 9 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a9[e] * b9[e]; }

    // Order 9 x order 10 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a9[e] * b10[e]; }

    // Order 9 x order 11 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a9[e] * b11[e]; }

    // Order 9 x order 12 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a9[e] * b12[e]; }

    // Order 9 x order 13 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a9[e] * b13[e]; }

    // Order 9 x order 14 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a9[e] * b14[e]; }

    // Order 9 x order 15 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a9[e] * b15[e]; }

    // Order 9 x order 16 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a9[e] * b16[e]; }

    // Order 9 x order 17 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a9[e] * b17[e]; }

    // Order 9 x order 18 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a9[e] * b18[e]; }

    // Order 9 x order 19 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a9[e] * b19[e]; }

    // Order 9 x order 20 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a9[e] * b20[e]; }

    // Order 9 x order 21 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a9[e] * b21[e]; }

    // Order 10 x order 0 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a10[e] * b0[e]; }

    // Order 10 x order 1 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a10[e] * b1[e]; }

    // Order 10 x order 2 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a10[e] * b2[e]; }

    // Order 10 x order 3 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a10[e] * b3[e]; }

    // Order 10 x order 4 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a10[e] * b4[e]; }

    // Order 10 x order 5 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a10[e] * b5[e]; }

    // Order 10 x order 6 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a10[e] * b6[e]; }

    // Order 10 x order 7 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a10[e] * b7[e]; }

    // Order 10 x order 8 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a10[e] * b8[e]; }

    // Order 10 x order 9 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a10[e] * b9[e]; }

    // Order 10 x order 10 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a10[e] * b10[e]; }

    // Order 10 x order 11 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a10[e] * b11[e]; }

    // Order 10 x order 12 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a10[e] * b12[e]; }

    // Order 10 x order 13 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a10[e] * b13[e]; }

    // Order 10 x order 14 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a10[e] * b14[e]; }

    // Order 10 x order 15 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a10[e] * b15[e]; }

    // Order 10 x order 16 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a10[e] * b16[e]; }

    // Order 10 x order 17 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a10[e] * b17[e]; }

    // Order 10 x order 18 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a10[e] * b18[e]; }

    // Order 10 x order 19 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a10[e] * b19[e]; }

    // Order 10 x order 20 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a10[e] * b20[e]; }

    // Order 11 x order 0 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a11[e] * b0[e]; }

    // Order 11 x order 1 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a11[e] * b1[e]; }

    // Order 11 x order 2 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a11[e] * b2[e]; }

    // Order 11 x order 3 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a11[e] * b3[e]; }

    // Order 11 x order 4 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a11[e] * b4[e]; }

    // Order 11 x order 5 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a11[e] * b5[e]; }

    // Order 11 x order 6 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a11[e] * b6[e]; }

    // Order 11 x order 7 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a11[e] * b7[e]; }

    // Order 11 x order 8 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a11[e] * b8[e]; }

    // Order 11 x order 9 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a11[e] * b9[e]; }

    // Order 11 x order 10 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a11[e] * b10[e]; }

    // Order 11 x order 11 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a11[e] * b11[e]; }

    // Order 11 x order 12 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a11[e] * b12[e]; }

    // Order 11 x order 13 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a11[e] * b13[e]; }

    // Order 11 x order 14 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a11[e] * b14[e]; }

    // Order 11 x order 15 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a11[e] * b15[e]; }

    // Order 11 x order 16 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a11[e] * b16[e]; }

    // Order 11 x order 17 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a11[e] * b17[e]; }

    // Order 11 x order 18 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a11[e] * b18[e]; }

    // Order 11 x order 19 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a11[e] * b19[e]; }

    // Order 12 x order 0 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a12[e] * b0[e]; }

    // Order 12 x order 1 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a12[e] * b1[e]; }

    // Order 12 x order 2 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a12[e] * b2[e]; }

    // Order 12 x order 3 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a12[e] * b3[e]; }

    // Order 12 x order 4 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a12[e] * b4[e]; }

    // Order 12 x order 5 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a12[e] * b5[e]; }

    // Order 12 x order 6 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a12[e] * b6[e]; }

    // Order 12 x order 7 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a12[e] * b7[e]; }

    // Order 12 x order 8 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a12[e] * b8[e]; }

    // Order 12 x order 9 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a12[e] * b9[e]; }

    // Order 12 x order 10 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a12[e] * b10[e]; }

    // Order 12 x order 11 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a12[e] * b11[e]; }

    // Order 12 x order 12 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a12[e] * b12[e]; }

    // Order 12 x order 13 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a12[e] * b13[e]; }

    // Order 12 x order 14 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a12[e] * b14[e]; }

    // Order 12 x order 15 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a12[e] * b15[e]; }

    // Order 12 x order 16 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a12[e] * b16[e]; }

    // Order 12 x order 17 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a12[e] * b17[e]; }

    // Order 12 x order 18 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a12[e] * b18[e]; }

    // Order 13 x order 0 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a13[e] * b0[e]; }

    // Order 13 x order 1 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a13[e] * b1[e]; }

    // Order 13 x order 2 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a13[e] * b2[e]; }

    // Order 13 x order 3 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a13[e] * b3[e]; }

    // Order 13 x order 4 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a13[e] * b4[e]; }

    // Order 13 x order 5 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a13[e] * b5[e]; }

    // Order 13 x order 6 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a13[e] * b6[e]; }

    // Order 13 x order 7 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a13[e] * b7[e]; }

    // Order 13 x order 8 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a13[e] * b8[e]; }

    // Order 13 x order 9 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a13[e] * b9[e]; }

    // Order 13 x order 10 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a13[e] * b10[e]; }

    // Order 13 x order 11 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a13[e] * b11[e]; }

    // Order 13 x order 12 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a13[e] * b12[e]; }

    // Order 13 x order 13 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a13[e] * b13[e]; }

    // Order 13 x order 14 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a13[e] * b14[e]; }

    // Order 13 x order 15 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a13[e] * b15[e]; }

    // Order 13 x order 16 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a13[e] * b16[e]; }

    // Order 13 x order 17 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a13[e] * b17[e]; }

    // Order 14 x order 0 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a14[e] * b0[e]; }

    // Order 14 x order 1 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a14[e] * b1[e]; }

    // Order 14 x order 2 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a14[e] * b2[e]; }

    // Order 14 x order 3 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a14[e] * b3[e]; }

    // Order 14 x order 4 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a14[e] * b4[e]; }

    // Order 14 x order 5 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a14[e] * b5[e]; }

    // Order 14 x order 6 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a14[e] * b6[e]; }

    // Order 14 x order 7 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a14[e] * b7[e]; }

    // Order 14 x order 8 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a14[e] * b8[e]; }

    // Order 14 x order 9 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a14[e] * b9[e]; }

    // Order 14 x order 10 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a14[e] * b10[e]; }

    // Order 14 x order 11 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a14[e] * b11[e]; }

    // Order 14 x order 12 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a14[e] * b12[e]; }

    // Order 14 x order 13 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a14[e] * b13[e]; }

    // Order 14 x order 14 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a14[e] * b14[e]; }

    // Order 14 x order 15 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a14[e] * b15[e]; }

    // Order 14 x order 16 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a14[e] * b16[e]; }

    // Order 15 x order 0 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a15[e] * b0[e]; }

    // Order 15 x order 1 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a15[e] * b1[e]; }

    // Order 15 x order 2 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a15[e] * b2[e]; }

    // Order 15 x order 3 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a15[e] * b3[e]; }

    // Order 15 x order 4 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a15[e] * b4[e]; }

    // Order 15 x order 5 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a15[e] * b5[e]; }

    // Order 15 x order 6 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a15[e] * b6[e]; }

    // Order 15 x order 7 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a15[e] * b7[e]; }

    // Order 15 x order 8 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a15[e] * b8[e]; }

    // Order 15 x order 9 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a15[e] * b9[e]; }

    // Order 15 x order 10 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a15[e] * b10[e]; }

    // Order 15 x order 11 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a15[e] * b11[e]; }

    // Order 15 x order 12 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a15[e] * b12[e]; }

    // Order 15 x order 13 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a15[e] * b13[e]; }

    // Order 15 x order 14 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a15[e] * b14[e]; }

    // Order 15 x order 15 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a15[e] * b15[e]; }

    // Order 16 x order 0 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a16[e] * b0[e]; }

    // Order 16 x order 1 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a16[e] * b1[e]; }

    // Order 16 x order 2 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a16[e] * b2[e]; }

    // Order 16 x order 3 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a16[e] * b3[e]; }

    // Order 16 x order 4 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a16[e] * b4[e]; }

    // Order 16 x order 5 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a16[e] * b5[e]; }

    // Order 16 x order 6 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a16[e] * b6[e]; }

    // Order 16 x order 7 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a16[e] * b7[e]; }

    // Order 16 x order 8 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a16[e] * b8[e]; }

    // Order 16 x order 9 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a16[e] * b9[e]; }

    // Order 16 x order 10 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a16[e] * b10[e]; }

    // Order 16 x order 11 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a16[e] * b11[e]; }

    // Order 16 x order 12 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a16[e] * b12[e]; }

    // Order 16 x order 13 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a16[e] * b13[e]; }

    // Order 16 x order 14 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a16[e] * b14[e]; }

    // Order 17 x order 0 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a17[e] * b0[e]; }

    // Order 17 x order 1 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a17[e] * b1[e]; }

    // Order 17 x order 2 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a17[e] * b2[e]; }

    // Order 17 x order 3 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a17[e] * b3[e]; }

    // Order 17 x order 4 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a17[e] * b4[e]; }

    // Order 17 x order 5 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a17[e] * b5[e]; }

    // Order 17 x order 6 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a17[e] * b6[e]; }

    // Order 17 x order 7 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a17[e] * b7[e]; }

    // Order 17 x order 8 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a17[e] * b8[e]; }

    // Order 17 x order 9 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a17[e] * b9[e]; }

    // Order 17 x order 10 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a17[e] * b10[e]; }

    // Order 17 x order 11 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a17[e] * b11[e]; }

    // Order 17 x order 12 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a17[e] * b12[e]; }

    // Order 17 x order 13 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a17[e] * b13[e]; }

    // Order 18 x order 0 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a18[e] * b0[e]; }

    // Order 18 x order 1 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a18[e] * b1[e]; }

    // Order 18 x order 2 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a18[e] * b2[e]; }

    // Order 18 x order 3 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a18[e] * b3[e]; }

    // Order 18 x order 4 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a18[e] * b4[e]; }

    // Order 18 x order 5 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a18[e] * b5[e]; }

    // Order 18 x order 6 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a18[e] * b6[e]; }

    // Order 18 x order 7 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a18[e] * b7[e]; }

    // Order 18 x order 8 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a18[e] * b8[e]; }

    // Order 18 x order 9 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a18[e] * b9[e]; }

    // Order 18 x order 10 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a18[e] * b10[e]; }

    // Order 18 x order 11 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a18[e] * b11[e]; }

    // Order 18 x order 12 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a18[e] * b12[e]; }

    // Order 19 x order 0 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a19[e] * b0[e]; }

    // Order 19 x order 1 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a19[e] * b1[e]; }

    // Order 19 x order 2 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a19[e] * b2[e]; }

    // Order 19 x order 3 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a19[e] * b3[e]; }

    // Order 19 x order 4 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a19[e] * b4[e]; }

    // Order 19 x order 5 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a19[e] * b5[e]; }

    // Order 19 x order 6 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a19[e] * b6[e]; }

    // Order 19 x order 7 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a19[e] * b7[e]; }

    // Order 19 x order 8 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a19[e] * b8[e]; }

    // Order 19 x order 9 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a19[e] * b9[e]; }

    // Order 19 x order 10 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a19[e] * b10[e]; }

    // Order 19 x order 11 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a19[e] * b11[e]; }

    // Order 20 x order 0 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a20[e] * b0[e]; }

    // Order 20 x order 1 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a20[e] * b1[e]; }

    // Order 20 x order 2 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a20[e] * b2[e]; }

    // Order 20 x order 3 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a20[e] * b3[e]; }

    // Order 20 x order 4 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a20[e] * b4[e]; }

    // Order 20 x order 5 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a20[e] * b5[e]; }

    // Order 20 x order 6 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a20[e] * b6[e]; }

    // Order 20 x order 7 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a20[e] * b7[e]; }

    // Order 20 x order 8 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a20[e] * b8[e]; }

    // Order 20 x order 9 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a20[e] * b9[e]; }

    // Order 20 x order 10 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a20[e] * b10[e]; }

    // Order 21 x order 0 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a21[e] * b0[e]; }

    // Order 21 x order 1 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a21[e] * b1[e]; }

    // Order 21 x order 2 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a21[e] * b2[e]; }

    // Order 21 x order 3 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a21[e] * b3[e]; }

    // Order 21 x order 4 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a21[e] * b4[e]; }

    // Order 21 x order 5 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a21[e] * b5[e]; }

    // Order 21 x order 6 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a21[e] * b6[e]; }

    // Order 21 x order 7 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a21[e] * b7[e]; }

    // Order 21 x order 8 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a21[e] * b8[e]; }

    // Order 21 x order 9 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a21[e] * b9[e]; }

    // Order 22 x order 0 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a22[e] * b0[e]; }

    // Order 22 x order 1 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a22[e] * b1[e]; }

    // Order 22 x order 2 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a22[e] * b2[e]; }

    // Order 22 x order 3 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a22[e] * b3[e]; }

    // Order 22 x order 4 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a22[e] * b4[e]; }

    // Order 22 x order 5 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a22[e] * b5[e]; }

    // Order 22 x order 6 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a22[e] * b6[e]; }

    // Order 22 x order 7 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a22[e] * b7[e]; }

    // Order 22 x order 8 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a22[e] * b8[e]; }

    // Order 23 x order 0 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a23[e] * b0[e]; }

    // Order 23 x order 1 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a23[e] * b1[e]; }

    // Order 23 x order 2 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a23[e] * b2[e]; }

    // Order 23 x order 3 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a23[e] * b3[e]; }

    // Order 23 x order 4 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a23[e] * b4[e]; }

    // Order 23 x order 5 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a23[e] * b5[e]; }

    // Order 23 x order 6 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a23[e] * b6[e]; }

    // Order 23 x order 7 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a23[e] * b7[e]; }

    // Order 24 x order 0 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a24[e] * b0[e]; }

    // Order 24 x order 1 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a24[e] * b1[e]; }

    // Order 24 x order 2 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a24[e] * b2[e]; }

    // Order 24 x order 3 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a24[e] * b3[e]; }

    // Order 24 x order 4 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a24[e] * b4[e]; }

    // Order 24 x order 5 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a24[e] * b5[e]; }

    // Order 24 x order 6 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a24[e] * b6[e]; }

    // Order 25 x order 0 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a25[e] * b0[e]; }

    // Order 25 x order 1 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a25[e] * b1[e]; }

    // Order 25 x order 2 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a25[e] * b2[e]; }

    // Order 25 x order 3 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a25[e] * b3[e]; }

    // Order 25 x order 4 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a25[e] * b4[e]; }

    // Order 25 x order 5 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a25[e] * b5[e]; }

    // Order 26 x order 0 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a26[e] * b0[e]; }

    // Order 26 x order 1 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a26[e] * b1[e]; }

    // Order 26 x order 2 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a26[e] * b2[e]; }

    // Order 26 x order 3 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a26[e] * b3[e]; }

    // Order 26 x order 4 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a26[e] * b4[e]; }

    // Order 27 x order 0 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a27[e] * b0[e]; }

    // Order 27 x order 1 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a27[e] * b1[e]; }

    // Order 27 x order 2 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a27[e] * b2[e]; }

    // Order 27 x order 3 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a27[e] * b3[e]; }

    // Order 28 x order 0 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a28[e] * b0[e]; }

    // Order 28 x order 1 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a28[e] * b1[e]; }

    // Order 28 x order 2 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a28[e] * b2[e]; }

    // Order 29 x order 0 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a29[e] * b0[e]; }

    // Order 29 x order 1 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a29[e] * b1[e]; }

    // Order 30 x order 0 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a30[e] * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm1n30_kernel_mul_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
    const coeff_t a10 = a[10];
    const coeff_t a11 = a[11];
    const coeff_t a12 = a[12];
    const coeff_t a13 = a[13];
    const coeff_t a14 = a[14];
    const coeff_t a15 = a[15];
    const coeff_t a16 = a[16];
    const coeff_t a17 = a[17];
    const coeff_t a18 = a[18];
    const coeff_t a19 = a[19];
    const coeff_t a20 = a[20];
    const coeff_t a21 = a[21];
    const coeff_t a22 = a[22];
    const coeff_t a23 = a[23];
    const coeff_t a24 = a[24];
    const coeff_t a25 = a[25];
    const coeff_t a26 = a[26];
    const coeff_t a27 = a[27];
    const coeff_t a28 = a[28];
    const coeff_t a29 = a[29];
    const coeff_t a30 = a[30];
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
    const coeff_t* b10 = B + 10 * sb;
    const coeff_t* b11 = B + 11 * sb;
    const coeff_t* b12 = B + 12 * sb;
    const coeff_t* b13 = B + 13 * sb;
    const coeff_t* b14 = B + 14 * sb;
    const coeff_t* b15 = B + 15 * sb;
    const coeff_t* b16 = B + 16 * sb;
    const coeff_t* b17 = B + 17 * sb;
    const coeff_t* b18 = B + 18 * sb;
    const coeff_t* b19 = B + 19 * sb;
    const coeff_t* b20 = B + 20 * sb;
    const coeff_t* b21 = B + 21 * sb;
    const coeff_t* b22 = B + 22 * sb;
    const coeff_t* b23 = B + 23 * sb;
    const coeff_t* b24 = B + 24 * sb;
    const coeff_t* b25 = B + 25 * sb;
    const coeff_t* b26 = B + 26 * sb;
    const coeff_t* b27 = B + 27 * sb;
    const coeff_t* b28 = B + 28 * sb;
    const coeff_t* b29 = B + 29 * sb;
    const coeff_t* b30 = B + 30 * sb;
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
    coeff_t* r10 = R + 10 * sr;
    coeff_t* r11 = R + 11 * sr;
    coeff_t* r12 = R + 12 * sr;
    coeff_t* r13 = R + 13 * sr;
    coeff_t* r14 = R + 14 * sr;
    coeff_t* r15 = R + 15 * sr;
    coeff_t* r16 = R + 16 * sr;
    coeff_t* r17 = R + 17 * sr;
    coeff_t* r18 = R + 18 * sr;
    coeff_t* r19 = R + 19 * sr;
    coeff_t* r20 = R + 20 * sr;
    coeff_t* r21 = R + 21 * sr;
    coeff_t* r22 = R + 22 * sr;
    coeff_t* r23 = R + 23 * sr;
    coeff_t* r24 = R + 24 * sr;
    coeff_t* r25 = R + 25 * sr;
    coeff_t* r26 = R + 26 * sr;
    coeff_t* r27 = R + 27 * sr;
    coeff_t* r28 = R + 28 * sr;
    coeff_t* r29 = R + 29 * sr;
    coeff_t* r30 = R + 30 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] = 0.0 + a0 * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] = 0.0 + a0 * b1[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r2[e] = 0.0 + a0 * b2[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r3[e] = 0.0 + a0 * b3[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r4[e] = 0.0 + a0 * b4[e]; }

    // Order 0 x order 5 -> order 5.
    for (e = 0; e < n; e++) { r5[e] = 0.0 + a0 * b5[e]; }

    // Order 0 x order 6 -> order 6.
    for (e = 0; e < n; e++) { r6[e] = 0.0 + a0 * b6[e]; }

    // Order 0 x order 7 -> order 7.
    for (e = 0; e < n; e++) { r7[e] = 0.0 + a0 * b7[e]; }

    // Order 0 x order 8 -> order 8.
    for (e = 0; e < n; e++) { r8[e] = 0.0 + a0 * b8[e]; }

    // Order 0 x order 9 -> order 9.
    for (e = 0; e < n; e++) { r9[e] = 0.0 + a0 * b9[e]; }

    // Order 0 x order 10 -> order 10.
    for (e = 0; e < n; e++) { r10[e] = 0.0 + a0 * b10[e]; }

    // Order 0 x order 11 -> order 11.
    for (e = 0; e < n; e++) { r11[e] = 0.0 + a0 * b11[e]; }

    // Order 0 x order 12 -> order 12.
    for (e = 0; e < n; e++) { r12[e] = 0.0 + a0 * b12[e]; }

    // Order 0 x order 13 -> order 13.
    for (e = 0; e < n; e++) { r13[e] = 0.0 + a0 * b13[e]; }

    // Order 0 x order 14 -> order 14.
    for (e = 0; e < n; e++) { r14[e] = 0.0 + a0 * b14[e]; }

    // Order 0 x order 15 -> order 15.
    for (e = 0; e < n; e++) { r15[e] = 0.0 + a0 * b15[e]; }

    // Order 0 x order 16 -> order 16.
    for (e = 0; e < n; e++) { r16[e] = 0.0 + a0 * b16[e]; }

    // Order 0 x order 17 -> order 17.
    for (e = 0; e < n; e++) { r17[e] = 0.0 + a0 * b17[e]; }

    // Order 0 x order 18 -> order 18.
    for (e = 0; e < n; e++) { r18[e] = 0.0 + a0 * b18[e]; }

    // Order 0 x order 19 -> order 19.
    for (e = 0; e < n; e++) { r19[e] = 0.0 + a0 * b19[e]; }

    // Order 0 x order 20 -> order 20.
    for (e = 0; e < n; e++) { r20[e] = 0.0 + a0 * b20[e]; }

    // Order 0 x order 21 -> order 21.
    for (e = 0; e < n; e++) { r21[e] = 0.0 + a0 * b21[e]; }

    // Order 0 x order 22 -> order 22.
    for (e = 0; e < n; e++) { r22[e] = 0.0 + a0 * b22[e]; }

    // Order 0 x order 23 -> order 23.
    for (e = 0; e < n; e++) { r23[e] = 0.0 + a0 * b23[e]; }

    // Order 0 x order 24 -> order 24.
    for (e = 0; e < n; e++) { r24[e] = 0.0 + a0 * b24[e]; }

    // Order 0 x order 25 -> order 25.
    for (e = 0; e < n; e++) { r25[e] = 0.0 + a0 * b25[e]; }

    // Order 0 x order 26 -> order 26.
    for (e = 0; e < n; e++) { r26[e] = 0.0 + a0 * b26[e]; }

    // Order 0 x order 27 -> order 27.
    for (e = 0; e < n; e++) { r27[e] = 0.0 + a0 * b27[e]; }

    // Order 0 x order 28 -> order 28.
    for (e = 0; e < n; e++) { r28[e] = 0.0 + a0 * b28[e]; }

    // Order 0 x order 29 -> order 29.
    for (e = 0; e < n; e++) { r29[e] = 0.0 + a0 * b29[e]; }

    // Order 0 x order 30 -> order 30.
    for (e = 0; e < n; e++) { r30[e] = 0.0 + a0 * b30[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1 * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a1 * b1[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a1 * b2[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a1 * b3[e]; }

    // Order 1 x order 4 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a1 * b4[e]; }

    // Order 1 x order 5 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a1 * b5[e]; }

    // Order 1 x order 6 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a1 * b6[e]; }

    // Order 1 x order 7 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a1 * b7[e]; }

    // Order 1 x order 8 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a1 * b8[e]; }

    // Order 1 x order 9 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a1 * b9[e]; }

    // Order 1 x order 10 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a1 * b10[e]; }

    // Order 1 x order 11 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a1 * b11[e]; }

    // Order 1 x order 12 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a1 * b12[e]; }

    // Order 1 x order 13 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a1 * b13[e]; }

    // Order 1 x order 14 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a1 * b14[e]; }

    // Order 1 x order 15 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a1 * b15[e]; }

    // Order 1 x order 16 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a1 * b16[e]; }

    // Order 1 x order 17 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a1 * b17[e]; }

    // Order 1 x order 18 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a1 * b18[e]; }

    // Order 1 x order 19 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a1 * b19[e]; }

    // Order 1 x order 20 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a1 * b20[e]; }

    // Order 1 x order 21 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a1 * b21[e]; }

    // Order 1 x order 22 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a1 * b22[e]; }

    // Order 1 x order 23 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a1 * b23[e]; }

    // Order 1 x order 24 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a1 * b24[e]; }

    // Order 1 x order 25 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a1 * b25[e]; }

    // Order 1 x order 26 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a1 * b26[e]; }

    // Order 1 x order 27 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a1 * b27[e]; }

    // Order 1 x order 28 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a1 * b28[e]; }

    // Order 1 x order 29 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a1 * b29[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a2 * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a2 * b1[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a2 * b2[e]; }

    // Order 2 x order 3 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a2 * b3[e]; }

    // Order 2 x order 4 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a2 * b4[e]; }

    // Order 2 x order 5 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a2 * b5[e]; }

    // Order 2 x order 6 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a2 * b6[e]; }

    // Order 2 x order 7 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a2 * b7[e]; }

    // Order 2 x order 8 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a2 * b8[e]; }

    // Order 2 x order 9 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a2 * b9[e]; }

    // Order 2 x order 10 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a2 * b10[e]; }

    // Order 2 x order 11 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a2 * b11[e]; }

    // Order 2 x order 12 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a2 * b12[e]; }

    // Order 2 x order 13 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a2 * b13[e]; }

    // Order 2 x order 14 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a2 * b14[e]; }

    // Order 2 x order 15 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a2 * b15[e]; }

    // Order 2 x order 16 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a2 * b16[e]; }

    // Order 2 x order 17 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a2 * b17[e]; }

    // Order 2 x order 18 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a2 * b18[e]; }

    // Order 2 x order 19 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a2 * b19[e]; }

    // Order 2 x order 20 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a2 * b20[e]; }

    // Order 2 x order 21 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a2 * b21[e]; }

    // Order 2 x order 22 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a2 * b22[e]; }

    // Order 2 x order 23 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a2 * b23[e]; }

    // Order 2 x order 24 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a2 * b24[e]; }

    // Order 2 x order 25 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a2 * b25[e]; }

    // Order 2 x order 26 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a2 * b26[e]; }

    // Order 2 x order 27 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a2 * b27[e]; }

    // Order 2 x order 28 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a2 * b28[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a3 * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a3 * b1[e]; }

    // Order 3 x order 2 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a3 * b2[e]; }

    // Order 3 x order 3 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a3 * b3[e]; }

    // Order 3 x order 4 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a3 * b4[e]; }

    // Order 3 x order 5 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a3 * b5[e]; }

    // Order 3 x order 6 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a3 * b6[e]; }

    // Order 3 x order 7 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a3 * b7[e]; }

    // Order 3 x order 8 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a3 * b8[e]; }

    // Order 3 x order 9 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a3 * b9[e]; }

    // Order 3 x order 10 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a3 * b10[e]; }

    // Order 3 x order 11 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a3 * b11[e]; }

    // Order 3 x order 12 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a3 * b12[e]; }

    // Order 3 x order 13 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a3 * b13[e]; }

    // Order 3 x order 14 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a3 * b14[e]; }

    // Order 3 x order 15 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a3 * b15[e]; }

    // Order 3 x order 16 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a3 * b16[e]; }

    // Order 3 x order 17 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a3 * b17[e]; }

    // Order 3 x order 18 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a3 * b18[e]; }

    // Order 3 x order 19 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a3 * b19[e]; }

    // Order 3 x order 20 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a3 * b20[e]; }

    // Order 3 x order 21 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a3 * b21[e]; }

    // Order 3 x order 22 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a3 * b22[e]; }

    // Order 3 x order 23 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a3 * b23[e]; }

    // Order 3 x order 24 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a3 * b24[e]; }

    // Order 3 x order 25 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a3 * b25[e]; }

    // Order 3 x order 26 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a3 * b26[e]; }

    // Order 3 x order 27 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a3 * b27[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a4 * b0[e]; }

    // Order 4 x order 1 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a4 * b1[e]; }

    // Order 4 x order 2 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a4 * b2[e]; }

    // Order 4 x order 3 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a4 * b3[e]; }

    // Order 4 x order 4 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a4 * b4[e]; }

    // Order 4 x order 5 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a4 * b5[e]; }

    // Order 4 x order 6 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a4 * b6[e]; }

    // Order 4 x order 7 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a4 * b7[e]; }

    // Order 4 x order 8 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a4 * b8[e]; }

    // Order 4 x order 9 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a4 * b9[e]; }

    // Order 4 x order 10 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a4 * b10[e]; }

    // Order 4 x order 11 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a4 * b11[e]; }

    // Order 4 x order 12 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a4 * b12[e]; }

    // Order 4 x order 13 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a4 * b13[e]; }

    // Order 4 x order 14 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a4 * b14[e]; }

    // Order 4 x order 15 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a4 * b15[e]; }

    // Order 4 x order 16 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a4 * b16[e]; }

    // Order 4 x order 17 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a4 * b17[e]; }

    // Order 4 x order 18 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a4 * b18[e]; }

    // Order 4 x order 19 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a4 * b19[e]; }

    // Order 4 x order 20 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a4 * b20[e]; }

    // Order 4 x order 21 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a4 * b21[e]; }

    // Order 4 x order 22 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a4 * b22[e]; }

    // Order 4 x order 23 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a4 * b23[e]; }

    // Order 4 x order 24 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a4 * b24[e]; }

    // Order 4 x order 25 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a4 * b25[e]; }

    // Order 4 x order 26 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a4 * b26[e]; }

    // Order 5 x order 0 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a5 * b0[e]; }

    // Order 5 x order 1 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a5 * b1[e]; }

    // Order 5 x order 2 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a5 * b2[e]; }

    // Order 5 x order 3 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a5 * b3[e]; }

    // Order 5 x order 4 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a5 * b4[e]; }

    // Order 5 x order 5 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a5 * b5[e]; }

    // Order 5 x order 6 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a5 * b6[e]; }

    // Order 5 x order 7 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a5 * b7[e]; }

    // Order 5 x order 8 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a5 * b8[e]; }

    // Order 5 x order 9 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a5 * b9[e]; }

    // Order 5 x order 10 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a5 * b10[e]; }

    // Order 5 x order 11 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a5 * b11[e]; }

    // Order 5 x order 12 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a5 * b12[e]; }

    // Order 5 x order 13 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a5 * b13[e]; }

    // Order 5 x order 14 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a5 * b14[e]; }

    // Order 5 x order 15 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a5 * b15[e]; }

    // Order 5 x order 16 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a5 * b16[e]; }

    // Order 5 x order 17 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a5 * b17[e]; }

    // Order 5 x order 18 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a5 * b18[e]; }

    // Order 5 x order 19 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a5 * b19[e]; }

    // Order 5 x order 20 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a5 * b20[e]; }

    // Order 5 x order 21 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a5 * b21[e]; }

    // Order 5 x order 22 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a5 * b22[e]; }

    // Order 5 x order 23 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a5 * b23[e]; }

    // Order 5 x order 24 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a5 * b24[e]; }

    // Order 5 x order 25 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a5 * b25[e]; }

    // Order 6 x order 0 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a6 * b0[e]; }

    // Order 6 x order 1 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a6 * b1[e]; }

    // Order 6 x order 2 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a6 * b2[e]; }

    // Order 6 x order 3 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a6 * b3[e]; }

    // Order 6 x order 4 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a6 * b4[e]; }

    // Order 6 x order 5 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a6 * b5[e]; }

    // Order 6 x order 6 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a6 * b6[e]; }

    // Order 6 x order 7 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a6 * b7[e]; }

    // Order 6 x order 8 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a6 * b8[e]; }

    // Order 6 x order 9 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a6 * b9[e]; }

    // Order 6 x order 10 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a6 * b10[e]; }

    // Order 6 x order 11 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a6 * b11[e]; }

    // Order 6 x order 12 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a6 * b12[e]; }

    // Order 6 x order 13 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a6 * b13[e]; }

    // Order 6 x order 14 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a6 * b14[e]; }

    // Order 6 x order 15 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a6 * b15[e]; }

    // Order 6 x order 16 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a6 * b16[e]; }

    // Order 6 x order 17 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a6 * b17[e]; }

    // Order 6 x order 18 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a6 * b18[e]; }

    // Order 6 x order 19 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a6 * b19[e]; }

    // Order 6 x order 20 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a6 * b20[e]; }

    // Order 6 x order 21 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a6 * b21[e]; }

    // Order 6 x order 22 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a6 * b22[e]; }

    // Order 6 x order 23 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a6 * b23[e]; }

    // Order 6 x order 24 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a6 * b24[e]; }

    // Order 7 x order 0 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a7 * b0[e]; }

    // Order 7 x order 1 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a7 * b1[e]; }

    // Order 7 x order 2 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a7 * b2[e]; }

    // Order 7 x order 3 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a7 * b3[e]; }

    // Order 7 x order 4 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a7 * b4[e]; }

    // Order 7 x order 5 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a7 * b5[e]; }

    // Order 7 x order 6 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a7 * b6[e]; }

    // Order 7 x order 7 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a7 * b7[e]; }

    // Order 7 x order 8 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a7 * b8[e]; }

    // Order 7 x order 9 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a7 * b9[e]; }

    // Order 7 x order 10 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a7 * b10[e]; }

    // Order 7 x order 11 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a7 * b11[e]; }

    // Order 7 x order 12 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a7 * b12[e]; }

    // Order 7 x order 13 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a7 * b13[e]; }

    // Order 7 x order 14 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a7 * b14[e]; }

    // Order 7 x order 15 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a7 * b15[e]; }

    // Order 7 x order 16 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a7 * b16[e]; }

    // Order 7 x order 17 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a7 * b17[e]; }

    // Order 7 x order 18 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a7 * b18[e]; }

    // Order 7 x order 19 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a7 * b19[e]; }

    // Order 7 x order 20 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a7 * b20[e]; }

    // Order 7 x order 21 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a7 * b21[e]; }

    // Order 7 x order 22 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a7 * b22[e]; }

    // Order 7 x order 23 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a7 * b23[e]; }

    // Order 8 x order 0 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a8 * b0[e]; }

    // Order 8 x order 1 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a8 * b1[e]; }

    // Order 8 x order 2 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a8 * b2[e]; }

    // Order 8 x order 3 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a8 * b3[e]; }

    // Order 8 x order 4 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a8 * b4[e]; }

    // Order 8 x order 5 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a8 * b5[e]; }

    // Order 8 x order 6 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a8 * b6[e]; }

    // Order 8 x order 7 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a8 * b7[e]; }

    // Order 8 x order 8 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a8 * b8[e]; }

    // Order 8 x order 9 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a8 * b9[e]; }

    // Order 8 x order 10 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a8 * b10[e]; }

    // Order 8 x order 11 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a8 * b11[e]; }

    // Order 8 x order 12 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a8 * b12[e]; }

    // Order 8 x order 13 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a8 * b13[e]; }

    // Order 8 x order 14 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a8 * b14[e]; }

    // Order 8 x order 15 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a8 * b15[e]; }

    // Order 8 x order 16 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a8 * b16[e]; }

    // Order 8 x order 17 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a8 * b17[e]; }

    // Order 8 x order 18 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a8 * b18[e]; }

    // Order 8 x order 19 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a8 * b19[e]; }

    // Order 8 x order 20 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a8 * b20[e]; }

    // Order 8 x order 21 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a8 * b21[e]; }

    // Order 8 x order 22 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a8 * b22[e]; }

    // Order 9 x order 0 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a9 * b0[e]; }

    // Order 9 x order 1 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a9 * b1[e]; }

    // Order 9 x order 2 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a9 * b2[e]; }

    // Order 9 x order 3 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a9 * b3[e]; }

    // Order 9 x order 4 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a9 * b4[e]; }

    // Order 9 x order 5 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a9 * b5[e]; }

    // Order 9 x order 6 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a9 * b6[e]; }

    // Order 9 x order 7 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a9 * b7[e]; }

    // Order 9 x order 8 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a9 * b8[e]; }

    // Order 9 x order 9 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a9 * b9[e]; }

    // Order 9 x order 10 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a9 * b10[e]; }

    // Order 9 x order 11 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a9 * b11[e]; }

    // Order 9 x order 12 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a9 * b12[e]; }

    // Order 9 x order 13 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a9 * b13[e]; }

    // Order 9 x order 14 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a9 * b14[e]; }

    // Order 9 x order 15 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a9 * b15[e]; }

    // Order 9 x order 16 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a9 * b16[e]; }

    // Order 9 x order 17 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a9 * b17[e]; }

    // Order 9 x order 18 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a9 * b18[e]; }

    // Order 9 x order 19 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a9 * b19[e]; }

    // Order 9 x order 20 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a9 * b20[e]; }

    // Order 9 x order 21 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a9 * b21[e]; }

    // Order 10 x order 0 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a10 * b0[e]; }

    // Order 10 x order 1 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a10 * b1[e]; }

    // Order 10 x order 2 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a10 * b2[e]; }

    // Order 10 x order 3 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a10 * b3[e]; }

    // Order 10 x order 4 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a10 * b4[e]; }

    // Order 10 x order 5 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a10 * b5[e]; }

    // Order 10 x order 6 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a10 * b6[e]; }

    // Order 10 x order 7 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a10 * b7[e]; }

    // Order 10 x order 8 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a10 * b8[e]; }

    // Order 10 x order 9 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a10 * b9[e]; }

    // Order 10 x order 10 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a10 * b10[e]; }

    // Order 10 x order 11 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a10 * b11[e]; }

    // Order 10 x order 12 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a10 * b12[e]; }

    // Order 10 x order 13 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a10 * b13[e]; }

    // Order 10 x order 14 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a10 * b14[e]; }

    // Order 10 x order 15 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a10 * b15[e]; }

    // Order 10 x order 16 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a10 * b16[e]; }

    // Order 10 x order 17 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a10 * b17[e]; }

    // Order 10 x order 18 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a10 * b18[e]; }

    // Order 10 x order 19 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a10 * b19[e]; }

    // Order 10 x order 20 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a10 * b20[e]; }

    // Order 11 x order 0 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a11 * b0[e]; }

    // Order 11 x order 1 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a11 * b1[e]; }

    // Order 11 x order 2 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a11 * b2[e]; }

    // Order 11 x order 3 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a11 * b3[e]; }

    // Order 11 x order 4 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a11 * b4[e]; }

    // Order 11 x order 5 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a11 * b5[e]; }

    // Order 11 x order 6 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a11 * b6[e]; }

    // Order 11 x order 7 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a11 * b7[e]; }

    // Order 11 x order 8 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a11 * b8[e]; }

    // Order 11 x order 9 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a11 * b9[e]; }

    // Order 11 x order 10 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a11 * b10[e]; }

    // Order 11 x order 11 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a11 * b11[e]; }

    // Order 11 x order 12 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a11 * b12[e]; }

    // Order 11 x order 13 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a11 * b13[e]; }

    // Order 11 x order 14 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a11 * b14[e]; }

    // Order 11 x order 15 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a11 * b15[e]; }

    // Order 11 x order 16 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a11 * b16[e]; }

    // Order 11 x order 17 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a11 * b17[e]; }

    // Order 11 x order 18 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a11 * b18[e]; }

    // Order 11 x order 19 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a11 * b19[e]; }

    // Order 12 x order 0 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a12 * b0[e]; }

    // Order 12 x order 1 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a12 * b1[e]; }

    // Order 12 x order 2 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a12 * b2[e]; }

    // Order 12 x order 3 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a12 * b3[e]; }

    // Order 12 x order 4 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a12 * b4[e]; }

    // Order 12 x order 5 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a12 * b5[e]; }

    // Order 12 x order 6 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a12 * b6[e]; }

    // Order 12 x order 7 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a12 * b7[e]; }

    // Order 12 x order 8 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a12 * b8[e]; }

    // Order 12 x order 9 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a12 * b9[e]; }

    // Order 12 x order 10 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a12 * b10[e]; }

    // Order 12 x order 11 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a12 * b11[e]; }

    // Order 12 x order 12 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a12 * b12[e]; }

    // Order 12 x order 13 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a12 * b13[e]; }

    // Order 12 x order 14 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a12 * b14[e]; }

    // Order 12 x order 15 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a12 * b15[e]; }

    // Order 12 x order 16 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a12 * b16[e]; }

    // Order 12 x order 17 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a12 * b17[e]; }

    // Order 12 x order 18 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a12 * b18[e]; }

    // Order 13 x order 0 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a13 * b0[e]; }

    // Order 13 x order 1 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a13 * b1[e]; }

    // Order 13 x order 2 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a13 * b2[e]; }

    // Order 13 x order 3 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a13 * b3[e]; }

    // Order 13 x order 4 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a13 * b4[e]; }

    // Order 13 x order 5 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a13 * b5[e]; }

    // Order 13 x order 6 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a13 * b6[e]; }

    // Order 13 x order 7 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a13 * b7[e]; }

    // Order 13 x order 8 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a13 * b8[e]; }

    // Order 13 x order 9 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a13 * b9[e]; }

    // Order 13 x order 10 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a13 * b10[e]; }

    // Order 13 x order 11 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a13 * b11[e]; }

    // Order 13 x order 12 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a13 * b12[e]; }

    // Order 13 x order 13 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a13 * b13[e]; }

    // Order 13 x order 14 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a13 * b14[e]; }

    // Order 13 x order 15 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a13 * b15[e]; }

    // Order 13 x order 16 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a13 * b16[e]; }

    // Order 13 x order 17 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a13 * b17[e]; }

    // Order 14 x order 0 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a14 * b0[e]; }

    // Order 14 x order 1 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a14 * b1[e]; }

    // Order 14 x order 2 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a14 * b2[e]; }

    // Order 14 x order 3 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a14 * b3[e]; }

    // Order 14 x order 4 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a14 * b4[e]; }

    // Order 14 x order 5 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a14 * b5[e]; }

    // Order 14 x order 6 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a14 * b6[e]; }

    // Order 14 x order 7 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a14 * b7[e]; }

    // Order 14 x order 8 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a14 * b8[e]; }

    // Order 14 x order 9 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a14 * b9[e]; }

    // Order 14 x order 10 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a14 * b10[e]; }

    // Order 14 x order 11 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a14 * b11[e]; }

    // Order 14 x order 12 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a14 * b12[e]; }

    // Order 14 x order 13 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a14 * b13[e]; }

    // Order 14 x order 14 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a14 * b14[e]; }

    // Order 14 x order 15 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a14 * b15[e]; }

    // Order 14 x order 16 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a14 * b16[e]; }

    // Order 15 x order 0 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a15 * b0[e]; }

    // Order 15 x order 1 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a15 * b1[e]; }

    // Order 15 x order 2 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a15 * b2[e]; }

    // Order 15 x order 3 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a15 * b3[e]; }

    // Order 15 x order 4 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a15 * b4[e]; }

    // Order 15 x order 5 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a15 * b5[e]; }

    // Order 15 x order 6 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a15 * b6[e]; }

    // Order 15 x order 7 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a15 * b7[e]; }

    // Order 15 x order 8 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a15 * b8[e]; }

    // Order 15 x order 9 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a15 * b9[e]; }

    // Order 15 x order 10 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a15 * b10[e]; }

    // Order 15 x order 11 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a15 * b11[e]; }

    // Order 15 x order 12 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a15 * b12[e]; }

    // Order 15 x order 13 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a15 * b13[e]; }

    // Order 15 x order 14 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a15 * b14[e]; }

    // Order 15 x order 15 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a15 * b15[e]; }

    // Order 16 x order 0 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a16 * b0[e]; }

    // Order 16 x order 1 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a16 * b1[e]; }

    // Order 16 x order 2 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a16 * b2[e]; }

    // Order 16 x order 3 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a16 * b3[e]; }

    // Order 16 x order 4 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a16 * b4[e]; }

    // Order 16 x order 5 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a16 * b5[e]; }

    // Order 16 x order 6 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a16 * b6[e]; }

    // Order 16 x order 7 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a16 * b7[e]; }

    // Order 16 x order 8 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a16 * b8[e]; }

    // Order 16 x order 9 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a16 * b9[e]; }

    // Order 16 x order 10 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a16 * b10[e]; }

    // Order 16 x order 11 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a16 * b11[e]; }

    // Order 16 x order 12 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a16 * b12[e]; }

    // Order 16 x order 13 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a16 * b13[e]; }

    // Order 16 x order 14 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a16 * b14[e]; }

    // Order 17 x order 0 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a17 * b0[e]; }

    // Order 17 x order 1 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a17 * b1[e]; }

    // Order 17 x order 2 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a17 * b2[e]; }

    // Order 17 x order 3 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a17 * b3[e]; }

    // Order 17 x order 4 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a17 * b4[e]; }

    // Order 17 x order 5 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a17 * b5[e]; }

    // Order 17 x order 6 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a17 * b6[e]; }

    // Order 17 x order 7 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a17 * b7[e]; }

    // Order 17 x order 8 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a17 * b8[e]; }

    // Order 17 x order 9 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a17 * b9[e]; }

    // Order 17 x order 10 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a17 * b10[e]; }

    // Order 17 x order 11 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a17 * b11[e]; }

    // Order 17 x order 12 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a17 * b12[e]; }

    // Order 17 x order 13 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a17 * b13[e]; }

    // Order 18 x order 0 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a18 * b0[e]; }

    // Order 18 x order 1 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a18 * b1[e]; }

    // Order 18 x order 2 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a18 * b2[e]; }

    // Order 18 x order 3 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a18 * b3[e]; }

    // Order 18 x order 4 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a18 * b4[e]; }

    // Order 18 x order 5 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a18 * b5[e]; }

    // Order 18 x order 6 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a18 * b6[e]; }

    // Order 18 x order 7 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a18 * b7[e]; }

    // Order 18 x order 8 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a18 * b8[e]; }

    // Order 18 x order 9 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a18 * b9[e]; }

    // Order 18 x order 10 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a18 * b10[e]; }

    // Order 18 x order 11 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a18 * b11[e]; }

    // Order 18 x order 12 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a18 * b12[e]; }

    // Order 19 x order 0 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a19 * b0[e]; }

    // Order 19 x order 1 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a19 * b1[e]; }

    // Order 19 x order 2 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a19 * b2[e]; }

    // Order 19 x order 3 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a19 * b3[e]; }

    // Order 19 x order 4 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a19 * b4[e]; }

    // Order 19 x order 5 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a19 * b5[e]; }

    // Order 19 x order 6 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a19 * b6[e]; }

    // Order 19 x order 7 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a19 * b7[e]; }

    // Order 19 x order 8 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a19 * b8[e]; }

    // Order 19 x order 9 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a19 * b9[e]; }

    // Order 19 x order 10 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a19 * b10[e]; }

    // Order 19 x order 11 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a19 * b11[e]; }

    // Order 20 x order 0 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a20 * b0[e]; }

    // Order 20 x order 1 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a20 * b1[e]; }

    // Order 20 x order 2 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a20 * b2[e]; }

    // Order 20 x order 3 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a20 * b3[e]; }

    // Order 20 x order 4 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a20 * b4[e]; }

    // Order 20 x order 5 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a20 * b5[e]; }

    // Order 20 x order 6 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a20 * b6[e]; }

    // Order 20 x order 7 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a20 * b7[e]; }

    // Order 20 x order 8 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a20 * b8[e]; }

    // Order 20 x order 9 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a20 * b9[e]; }

    // Order 20 x order 10 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a20 * b10[e]; }

    // Order 21 x order 0 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a21 * b0[e]; }

    // Order 21 x order 1 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a21 * b1[e]; }

    // Order 21 x order 2 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a21 * b2[e]; }

    // Order 21 x order 3 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a21 * b3[e]; }

    // Order 21 x order 4 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a21 * b4[e]; }

    // Order 21 x order 5 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a21 * b5[e]; }

    // Order 21 x order 6 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a21 * b6[e]; }

    // Order 21 x order 7 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a21 * b7[e]; }

    // Order 21 x order 8 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a21 * b8[e]; }

    // Order 21 x order 9 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a21 * b9[e]; }

    // Order 22 x order 0 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a22 * b0[e]; }

    // Order 22 x order 1 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a22 * b1[e]; }

    // Order 22 x order 2 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a22 * b2[e]; }

    // Order 22 x order 3 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a22 * b3[e]; }

    // Order 22 x order 4 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a22 * b4[e]; }

    // Order 22 x order 5 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a22 * b5[e]; }

    // Order 22 x order 6 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a22 * b6[e]; }

    // Order 22 x order 7 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a22 * b7[e]; }

    // Order 22 x order 8 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a22 * b8[e]; }

    // Order 23 x order 0 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a23 * b0[e]; }

    // Order 23 x order 1 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a23 * b1[e]; }

    // Order 23 x order 2 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a23 * b2[e]; }

    // Order 23 x order 3 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a23 * b3[e]; }

    // Order 23 x order 4 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a23 * b4[e]; }

    // Order 23 x order 5 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a23 * b5[e]; }

    // Order 23 x order 6 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a23 * b6[e]; }

    // Order 23 x order 7 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a23 * b7[e]; }

    // Order 24 x order 0 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a24 * b0[e]; }

    // Order 24 x order 1 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a24 * b1[e]; }

    // Order 24 x order 2 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a24 * b2[e]; }

    // Order 24 x order 3 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a24 * b3[e]; }

    // Order 24 x order 4 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a24 * b4[e]; }

    // Order 24 x order 5 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a24 * b5[e]; }

    // Order 24 x order 6 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a24 * b6[e]; }

    // Order 25 x order 0 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a25 * b0[e]; }

    // Order 25 x order 1 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a25 * b1[e]; }

    // Order 25 x order 2 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a25 * b2[e]; }

    // Order 25 x order 3 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a25 * b3[e]; }

    // Order 25 x order 4 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a25 * b4[e]; }

    // Order 25 x order 5 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a25 * b5[e]; }

    // Order 26 x order 0 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a26 * b0[e]; }

    // Order 26 x order 1 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a26 * b1[e]; }

    // Order 26 x order 2 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a26 * b2[e]; }

    // Order 26 x order 3 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a26 * b3[e]; }

    // Order 26 x order 4 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a26 * b4[e]; }

    // Order 27 x order 0 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a27 * b0[e]; }

    // Order 27 x order 1 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a27 * b1[e]; }

    // Order 27 x order 2 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a27 * b2[e]; }

    // Order 27 x order 3 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a27 * b3[e]; }

    // Order 28 x order 0 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a28 * b0[e]; }

    // Order 28 x order 1 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a28 * b1[e]; }

    // Order 28 x order 2 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a28 * b2[e]; }

    // Order 29 x order 0 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a29 * b0[e]; }

    // Order 29 x order 1 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a29 * b1[e]; }

    // Order 30 x order 0 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a30 * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm1n30_kernel_mul_acc_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
    const coeff_t a10 = a[10];
    const coeff_t a11 = a[11];
    const coeff_t a12 = a[12];
    const coeff_t a13 = a[13];
    const coeff_t a14 = a[14];
    const coeff_t a15 = a[15];
    const coeff_t a16 = a[16];
    const coeff_t a17 = a[17];
    const coeff_t a18 = a[18];
    const coeff_t a19 = a[19];
    const coeff_t a20 = a[20];
    const coeff_t a21 = a[21];
    const coeff_t a22 = a[22];
    const coeff_t a23 = a[23];
    const coeff_t a24 = a[24];
    const coeff_t a25 = a[25];
    const coeff_t a26 = a[26];
    const coeff_t a27 = a[27];
    const coeff_t a28 = a[28];
    const coeff_t a29 = a[29];
    const coeff_t a30 = a[30];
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
    const coeff_t* b10 = B + 10 * sb;
    const coeff_t* b11 = B + 11 * sb;
    const coeff_t* b12 = B + 12 * sb;
    const coeff_t* b13 = B + 13 * sb;
    const coeff_t* b14 = B + 14 * sb;
    const coeff_t* b15 = B + 15 * sb;
    const coeff_t* b16 = B + 16 * sb;
    const coeff_t* b17 = B + 17 * sb;
    const coeff_t* b18 = B + 18 * sb;
    const coeff_t* b19 = B + 19 * sb;
    const coeff_t* b20 = B + 20 * sb;
    const coeff_t* b21 = B + 21 * sb;
    const coeff_t* b22 = B + 22 * sb;
    const coeff_t* b23 = B + 23 * sb;
    const coeff_t* b24 = B + 24 * sb;
    const coeff_t* b25 = B + 25 * sb;
    const coeff_t* b26 = B + 26 * sb;
    const coeff_t* b27 = B + 27 * sb;
    const coeff_t* b28 = B + 28 * sb;
    const coeff_t* b29 = B + 29 * sb;
    const coeff_t* b30 = B + 30 * sb;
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
    coeff_t* r10 = R + 10 * sr;
    coeff_t* r11 = R + 11 * sr;
    coeff_t* r12 = R + 12 * sr;
    coeff_t* r13 = R + 13 * sr;
    coeff_t* r14 = R + 14 * sr;
    coeff_t* r15 = R + 15 * sr;
    coeff_t* r16 = R + 16 * sr;
    coeff_t* r17 = R + 17 * sr;
    coeff_t* r18 = R + 18 * sr;
    coeff_t* r19 = R + 19 * sr;
    coeff_t* r20 = R + 20 * sr;
    coeff_t* r21 = R + 21 * sr;
    coeff_t* r22 = R + 22 * sr;
    coeff_t* r23 = R + 23 * sr;
    coeff_t* r24 = R + 24 * sr;
    coeff_t* r25 = R + 25 * sr;
    coeff_t* r26 = R + 26 * sr;
    coeff_t* r27 = R + 27 * sr;
    coeff_t* r28 = R + 28 * sr;
    coeff_t* r29 = R + 29 * sr;
    coeff_t* r30 = R + 30 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] += a0 * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a0 * b1[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a0 * b2[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a0 * b3[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a0 * b4[e]; }

    // Order 0 x order 5 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a0 * b5[e]; }

    // Order 0 x order 6 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a0 * b6[e]; }

    // Order 0 x order 7 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a0 * b7[e]; }

    // Order 0 x order 8 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a0 * b8[e]; }

    // Order 0 x order 9 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a0 * b9[e]; }

    // Order 0 x order 10 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a0 * b10[e]; }

    // Order 0 x order 11 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a0 * b11[e]; }

    // Order 0 x order 12 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a0 * b12[e]; }

    // Order 0 x order 13 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a0 * b13[e]; }

    // Order 0 x order 14 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a0 * b14[e]; }

    // Order 0 x order 15 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a0 * b15[e]; }

    // Order 0 x order 16 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a0 * b16[e]; }

    // Order 0 x order 17 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a0 * b17[e]; }

    // Order 0 x order 18 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a0 * b18[e]; }

    // Order 0 x order 19 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a0 * b19[e]; }

    // Order 0 x order 20 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a0 * b20[e]; }

    // Order 0 x order 21 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a0 * b21[e]; }

    // Order 0 x order 22 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a0 * b22[e]; }

    // Order 0 x order 23 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a0 * b23[e]; }

    // Order 0 x order 24 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a0 * b24[e]; }

    // Order 0 x order 25 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a0 * b25[e]; }

    // Order 0 x order 26 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a0 * b26[e]; }

    // Order 0 x order 27 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a0 * b27[e]; }

    // Order 0 x order 28 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a0 * b28[e]; }

    // Order 0 x order 29 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a0 * b29[e]; }

    // Order 0 x order 30 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a0 * b30[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1 * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a1 * b1[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a1 * b2[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a1 * b3[e]; }

    // Order 1 x order 4 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a1 * b4[e]; }

    // Order 1 x order 5 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a1 * b5[e]; }

    // Order 1 x order 6 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a1 * b6[e]; }

    // Order 1 x order 7 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a1 * b7[e]; }

    // Order 1 x order 8 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a1 * b8[e]; }

    // Order 1 x order 9 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a1 * b9[e]; }

    // Order 1 x order 10 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a1 * b10[e]; }

    // Order 1 x order 11 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a1 * b11[e]; }

    // Order 1 x order 12 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a1 * b12[e]; }

    // Order 1 x order 13 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a1 * b13[e]; }

    // Order 1 x order 14 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a1 * b14[e]; }

    // Order 1 x order 15 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a1 * b15[e]; }

    // Order 1 x order 16 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a1 * b16[e]; }

    // Order 1 x order 17 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a1 * b17[e]; }

    // Order 1 x order 18 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a1 * b18[e]; }

    // Order 1 x order 19 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a1 * b19[e]; }

    // Order 1 x order 20 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a1 * b20[e]; }

    // Order 1 x order 21 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a1 * b21[e]; }

    // Order 1 x order 22 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a1 * b22[e]; }

    // Order 1 x order 23 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a1 * b23[e]; }

    // Order 1 x order 24 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a1 * b24[e]; }

    // Order 1 x order 25 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a1 * b25[e]; }

    // Order 1 x order 26 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a1 * b26[e]; }

    // Order 1 x order 27 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a1 * b27[e]; }

    // Order 1 x order 28 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a1 * b28[e]; }

    // Order 1 x order 29 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a1 * b29[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r2[e] += a2 * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a2 * b1[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a2 * b2[e]; }

    // Order 2 x order 3 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a2 * b3[e]; }

    // Order 2 x order 4 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a2 * b4[e]; }

    // Order 2 x order 5 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a2 * b5[e]; }

    // Order 2 x order 6 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a2 * b6[e]; }

    // Order 2 x order 7 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a2 * b7[e]; }

    // Order 2 x order 8 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a2 * b8[e]; }

    // Order 2 x order 9 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a2 * b9[e]; }

    // Order 2 x order 10 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a2 * b10[e]; }

    // Order 2 x order 11 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a2 * b11[e]; }

    // Order 2 x order 12 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a2 * b12[e]; }

    // Order 2 x order 13 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a2 * b13[e]; }

    // Order 2 x order 14 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a2 * b14[e]; }

    // Order 2 x order 15 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a2 * b15[e]; }

    // Order 2 x order 16 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a2 * b16[e]; }

    // Order 2 x order 17 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a2 * b17[e]; }

    // Order 2 x order 18 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a2 * b18[e]; }

    // Order 2 x order 19 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a2 * b19[e]; }

    // Order 2 x order 20 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a2 * b20[e]; }

    // Order 2 x order 21 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a2 * b21[e]; }

    // Order 2 x order 22 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a2 * b22[e]; }

    // Order 2 x order 23 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a2 * b23[e]; }

    // Order 2 x order 24 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a2 * b24[e]; }

    // Order 2 x order 25 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a2 * b25[e]; }

    // Order 2 x order 26 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a2 * b26[e]; }

    // Order 2 x order 27 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a2 * b27[e]; }

    // Order 2 x order 28 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a2 * b28[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r3[e] += a3 * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a3 * b1[e]; }

    // Order 3 x order 2 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a3 * b2[e]; }

    // Order 3 x order 3 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a3 * b3[e]; }

    // Order 3 x order 4 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a3 * b4[e]; }

    // Order 3 x order 5 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a3 * b5[e]; }

    // Order 3 x order 6 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a3 * b6[e]; }

    // Order 3 x order 7 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a3 * b7[e]; }

    // Order 3 x order 8 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a3 * b8[e]; }

    // Order 3 x order 9 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a3 * b9[e]; }

    // Order 3 x order 10 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a3 * b10[e]; }

    // Order 3 x order 11 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a3 * b11[e]; }

    // Order 3 x order 12 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a3 * b12[e]; }

    // Order 3 x order 13 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a3 * b13[e]; }

    // Order 3 x order 14 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a3 * b14[e]; }

    // Order 3 x order 15 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a3 * b15[e]; }

    // Order 3 x order 16 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a3 * b16[e]; }

    // Order 3 x order 17 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a3 * b17[e]; }

    // Order 3 x order 18 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a3 * b18[e]; }

    // Order 3 x order 19 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a3 * b19[e]; }

    // Order 3 x order 20 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a3 * b20[e]; }

    // Order 3 x order 21 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a3 * b21[e]; }

    // Order 3 x order 22 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a3 * b22[e]; }

    // Order 3 x order 23 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a3 * b23[e]; }

    // Order 3 x order 24 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a3 * b24[e]; }

    // Order 3 x order 25 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a3 * b25[e]; }

    // Order 3 x order 26 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a3 * b26[e]; }

    // Order 3 x order 27 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a3 * b27[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r4[e] += a4 * b0[e]; }

    // Order 4 x order 1 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a4 * b1[e]; }

    // Order 4 x order 2 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a4 * b2[e]; }

    // Order 4 x order 3 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a4 * b3[e]; }

    // Order 4 x order 4 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a4 * b4[e]; }

    // Order 4 x order 5 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a4 * b5[e]; }

    // Order 4 x order 6 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a4 * b6[e]; }

    // Order 4 x order 7 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a4 * b7[e]; }

    // Order 4 x order 8 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a4 * b8[e]; }

    // Order 4 x order 9 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a4 * b9[e]; }

    // Order 4 x order 10 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a4 * b10[e]; }

    // Order 4 x order 11 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a4 * b11[e]; }

    // Order 4 x order 12 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a4 * b12[e]; }

    // Order 4 x order 13 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a4 * b13[e]; }

    // Order 4 x order 14 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a4 * b14[e]; }

    // Order 4 x order 15 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a4 * b15[e]; }

    // Order 4 x order 16 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a4 * b16[e]; }

    // Order 4 x order 17 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a4 * b17[e]; }

    // Order 4 x order 18 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a4 * b18[e]; }

    // Order 4 x order 19 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a4 * b19[e]; }

    // Order 4 x order 20 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a4 * b20[e]; }

    // Order 4 x order 21 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a4 * b21[e]; }

    // Order 4 x order 22 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a4 * b22[e]; }

    // Order 4 x order 23 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a4 * b23[e]; }

    // Order 4 x order 24 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a4 * b24[e]; }

    // Order 4 x order 25 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a4 * b25[e]; }

    // Order 4 x order 26 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a4 * b26[e]; }

    // Order 5 x order 0 -> order 5.
    for (e = 0; e < n; e++) { r5[e] += a5 * b0[e]; }

    // Order 5 x order 1 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a5 * b1[e]; }

    // Order 5 x order 2 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a5 * b2[e]; }

    // Order 5 x order 3 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a5 * b3[e]; }

    // Order 5 x order 4 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a5 * b4[e]; }

    // Order 5 x order 5 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a5 * b5[e]; }

    // Order 5 x order 6 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a5 * b6[e]; }

    // Order 5 x order 7 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a5 * b7[e]; }

    // Order 5 x order 8 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a5 * b8[e]; }

    // Order 5 x order 9 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a5 * b9[e]; }

    // Order 5 x order 10 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a5 * b10[e]; }

    // Order 5 x order 11 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a5 * b11[e]; }

    // Order 5 x order 12 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a5 * b12[e]; }

    // Order 5 x order 13 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a5 * b13[e]; }

    // Order 5 x order 14 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a5 * b14[e]; }

    // Order 5 x order 15 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a5 * b15[e]; }

    // Order 5 x order 16 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a5 * b16[e]; }

    // Order 5 x order 17 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a5 * b17[e]; }

    // Order 5 x order 18 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a5 * b18[e]; }

    // Order 5 x order 19 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a5 * b19[e]; }

    // Order 5 x order 20 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a5 * b20[e]; }

    // Order 5 x order 21 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a5 * b21[e]; }

    // Order 5 x order 22 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a5 * b22[e]; }

    // Order 5 x order 23 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a5 * b23[e]; }

    // Order 5 x order 24 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a5 * b24[e]; }

    // Order 5 x order 25 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a5 * b25[e]; }

    // Order 6 x order 0 -> order 6.
    for (e = 0; e < n; e++) { r6[e] += a6 * b0[e]; }

    // Order 6 x order 1 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a6 * b1[e]; }

    // Order 6 x order 2 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a6 * b2[e]; }

    // Order 6 x order 3 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a6 * b3[e]; }

    // Order 6 x order 4 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a6 * b4[e]; }

    // Order 6 x order 5 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a6 * b5[e]; }

    // Order 6 x order 6 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a6 * b6[e]; }

    // Order 6 x order 7 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a6 * b7[e]; }

    // Order 6 x order 8 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a6 * b8[e]; }

    // Order 6 x order 9 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a6 * b9[e]; }

    // Order 6 x order 10 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a6 * b10[e]; }

    // Order 6 x order 11 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a6 * b11[e]; }

    // Order 6 x order 12 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a6 * b12[e]; }

    // Order 6 x order 13 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a6 * b13[e]; }

    // Order 6 x order 14 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a6 * b14[e]; }

    // Order 6 x order 15 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a6 * b15[e]; }

    // Order 6 x order 16 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a6 * b16[e]; }

    // Order 6 x order 17 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a6 * b17[e]; }

    // Order 6 x order 18 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a6 * b18[e]; }

    // Order 6 x order 19 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a6 * b19[e]; }

    // Order 6 x order 20 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a6 * b20[e]; }

    // Order 6 x order 21 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a6 * b21[e]; }

    // Order 6 x order 22 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a6 * b22[e]; }

    // Order 6 x order 23 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a6 * b23[e]; }

    // Order 6 x order 24 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a6 * b24[e]; }

    // Order 7 x order 0 -> order 7.
    for (e = 0; e < n; e++) { r7[e] += a7 * b0[e]; }

    // Order 7 x order 1 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a7 * b1[e]; }

    // Order 7 x order 2 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a7 * b2[e]; }

    // Order 7 x order 3 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a7 * b3[e]; }

    // Order 7 x order 4 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a7 * b4[e]; }

    // Order 7 x order 5 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a7 * b5[e]; }

    // Order 7 x order 6 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a7 * b6[e]; }

    // Order 7 x order 7 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a7 * b7[e]; }

    // Order 7 x order 8 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a7 * b8[e]; }

    // Order 7 x order 9 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a7 * b9[e]; }

    // Order 7 x order 10 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a7 * b10[e]; }

    // Order 7 x order 11 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a7 * b11[e]; }

    // Order 7 x order 12 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a7 * b12[e]; }

    // Order 7 x order 13 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a7 * b13[e]; }

    // Order 7 x order 14 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a7 * b14[e]; }

    // Order 7 x order 15 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a7 * b15[e]; }

    // Order 7 x order 16 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a7 * b16[e]; }

    // Order 7 x order 17 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a7 * b17[e]; }

    // Order 7 x order 18 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a7 * b18[e]; }

    // Order 7 x order 19 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a7 * b19[e]; }

    // Order 7 x order 20 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a7 * b20[e]; }

    // Order 7 x order 21 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a7 * b21[e]; }

    // Order 7 x order 22 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a7 * b22[e]; }

    // Order 7 x order 23 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a7 * b23[e]; }

    // Order 8 x order 0 -> order 8.
    for (e = 0; e < n; e++) { r8[e] += a8 * b0[e]; }

    // Order 8 x order 1 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a8 * b1[e]; }

    // Order 8 x order 2 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a8 * b2[e]; }

    // Order 8 x order 3 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a8 * b3[e]; }

    // Order 8 x order 4 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a8 * b4[e]; }

    // Order 8 x order 5 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a8 * b5[e]; }

    // Order 8 x order 6 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a8 * b6[e]; }

    // Order 8 x order 7 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a8 * b7[e]; }

    // Order 8 x order 8 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a8 * b8[e]; }

    // Order 8 x order 9 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a8 * b9[e]; }

    // Order 8 x order 10 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a8 * b10[e]; }

    // Order 8 x order 11 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a8 * b11[e]; }

    // Order 8 x order 12 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a8 * b12[e]; }

    // Order 8 x order 13 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a8 * b13[e]; }

    // Order 8 x order 14 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a8 * b14[e]; }

    // Order 8 x order 15 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a8 * b15[e]; }

    // Order 8 x order 16 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a8 * b16[e]; }

    // Order 8 x order 17 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a8 * b17[e]; }

    // Order 8 x order 18 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a8 * b18[e]; }

    // Order 8 x order 19 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a8 * b19[e]; }

    // Order 8 x order 20 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a8 * b20[e]; }

    // Order 8 x order 21 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a8 * b21[e]; }

    // Order 8 x order 22 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a8 * b22[e]; }

    // Order 9 x order 0 -> order 9.
    for (e = 0; e < n; e++) { r9[e] += a9 * b0[e]; }

    // Order 9 x order 1 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a9 * b1[e]; }

    // Order 9 x order 2 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a9 * b2[e]; }

    // Order 9 x order 3 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a9 * b3[e]; }

    // Order 9 x order 4 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a9 * b4[e]; }

    // Order 9 x order 5 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a9 * b5[e]; }

    // Order 9 x order 6 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a9 * b6[e]; }

    // Order 9 x order 7 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a9 * b7[e]; }

    // Order 9 x order 8 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a9 * b8[e]; }

    // Order 9 x order 9 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a9 * b9[e]; }

    // Order 9 x order 10 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a9 * b10[e]; }

    // Order 9 x order 11 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a9 * b11[e]; }

    // Order 9 x order 12 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a9 * b12[e]; }

    // Order 9 x order 13 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a9 * b13[e]; }

    // Order 9 x order 14 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a9 * b14[e]; }

    // Order 9 x order 15 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a9 * b15[e]; }

    // Order 9 x order 16 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a9 * b16[e]; }

    // Order 9 x order 17 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a9 * b17[e]; }

    // Order 9 x order 18 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a9 * b18[e]; }

    // Order 9 x order 19 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a9 * b19[e]; }

    // Order 9 x order 20 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a9 * b20[e]; }

    // Order 9 x order 21 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a9 * b21[e]; }

    // Order 10 x order 0 -> order 10.
    for (e = 0; e < n; e++) { r10[e] += a10 * b0[e]; }

    // Order 10 x order 1 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a10 * b1[e]; }

    // Order 10 x order 2 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a10 * b2[e]; }

    // Order 10 x order 3 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a10 * b3[e]; }

    // Order 10 x order 4 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a10 * b4[e]; }

    // Order 10 x order 5 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a10 * b5[e]; }

    // Order 10 x order 6 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a10 * b6[e]; }

    // Order 10 x order 7 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a10 * b7[e]; }

    // Order 10 x order 8 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a10 * b8[e]; }

    // Order 10 x order 9 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a10 * b9[e]; }

    // Order 10 x order 10 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a10 * b10[e]; }

    // Order 10 x order 11 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a10 * b11[e]; }

    // Order 10 x order 12 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a10 * b12[e]; }

    // Order 10 x order 13 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a10 * b13[e]; }

    // Order 10 x order 14 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a10 * b14[e]; }

    // Order 10 x order 15 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a10 * b15[e]; }

    // Order 10 x order 16 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a10 * b16[e]; }

    // Order 10 x order 17 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a10 * b17[e]; }

    // Order 10 x order 18 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a10 * b18[e]; }

    // Order 10 x order 19 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a10 * b19[e]; }

    // Order 10 x order 20 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a10 * b20[e]; }

    // Order 11 x order 0 -> order 11.
    for (e = 0; e < n; e++) { r11[e] += a11 * b0[e]; }

    // Order 11 x order 1 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a11 * b1[e]; }

    // Order 11 x order 2 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a11 * b2[e]; }

    // Order 11 x order 3 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a11 * b3[e]; }

    // Order 11 x order 4 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a11 * b4[e]; }

    // Order 11 x order 5 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a11 * b5[e]; }

    // Order 11 x order 6 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a11 * b6[e]; }

    // Order 11 x order 7 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a11 * b7[e]; }

    // Order 11 x order 8 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a11 * b8[e]; }

    // Order 11 x order 9 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a11 * b9[e]; }

    // Order 11 x order 10 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a11 * b10[e]; }

    // Order 11 x order 11 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a11 * b11[e]; }

    // Order 11 x order 12 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a11 * b12[e]; }

    // Order 11 x order 13 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a11 * b13[e]; }

    // Order 11 x order 14 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a11 * b14[e]; }

    // Order 11 x order 15 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a11 * b15[e]; }

    // Order 11 x order 16 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a11 * b16[e]; }

    // Order 11 x order 17 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a11 * b17[e]; }

    // Order 11 x order 18 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a11 * b18[e]; }

    // Order 11 x order 19 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a11 * b19[e]; }

    // Order 12 x order 0 -> order 12.
    for (e = 0; e < n; e++) { r12[e] += a12 * b0[e]; }

    // Order 12 x order 1 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a12 * b1[e]; }

    // Order 12 x order 2 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a12 * b2[e]; }

    // Order 12 x order 3 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a12 * b3[e]; }

    // Order 12 x order 4 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a12 * b4[e]; }

    // Order 12 x order 5 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a12 * b5[e]; }

    // Order 12 x order 6 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a12 * b6[e]; }

    // Order 12 x order 7 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a12 * b7[e]; }

    // Order 12 x order 8 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a12 * b8[e]; }

    // Order 12 x order 9 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a12 * b9[e]; }

    // Order 12 x order 10 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a12 * b10[e]; }

    // Order 12 x order 11 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a12 * b11[e]; }

    // Order 12 x order 12 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a12 * b12[e]; }

    // Order 12 x order 13 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a12 * b13[e]; }

    // Order 12 x order 14 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a12 * b14[e]; }

    // Order 12 x order 15 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a12 * b15[e]; }

    // Order 12 x order 16 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a12 * b16[e]; }

    // Order 12 x order 17 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a12 * b17[e]; }

    // Order 12 x order 18 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a12 * b18[e]; }

    // Order 13 x order 0 -> order 13.
    for (e = 0; e < n; e++) { r13[e] += a13 * b0[e]; }

    // Order 13 x order 1 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a13 * b1[e]; }

    // Order 13 x order 2 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a13 * b2[e]; }

    // Order 13 x order 3 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a13 * b3[e]; }

    // Order 13 x order 4 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a13 * b4[e]; }

    // Order 13 x order 5 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a13 * b5[e]; }

    // Order 13 x order 6 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a13 * b6[e]; }

    // Order 13 x order 7 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a13 * b7[e]; }

    // Order 13 x order 8 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a13 * b8[e]; }

    // Order 13 x order 9 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a13 * b9[e]; }

    // Order 13 x order 10 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a13 * b10[e]; }

    // Order 13 x order 11 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a13 * b11[e]; }

    // Order 13 x order 12 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a13 * b12[e]; }

    // Order 13 x order 13 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a13 * b13[e]; }

    // Order 13 x order 14 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a13 * b14[e]; }

    // Order 13 x order 15 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a13 * b15[e]; }

    // Order 13 x order 16 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a13 * b16[e]; }

    // Order 13 x order 17 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a13 * b17[e]; }

    // Order 14 x order 0 -> order 14.
    for (e = 0; e < n; e++) { r14[e] += a14 * b0[e]; }

    // Order 14 x order 1 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a14 * b1[e]; }

    // Order 14 x order 2 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a14 * b2[e]; }

    // Order 14 x order 3 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a14 * b3[e]; }

    // Order 14 x order 4 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a14 * b4[e]; }

    // Order 14 x order 5 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a14 * b5[e]; }

    // Order 14 x order 6 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a14 * b6[e]; }

    // Order 14 x order 7 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a14 * b7[e]; }

    // Order 14 x order 8 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a14 * b8[e]; }

    // Order 14 x order 9 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a14 * b9[e]; }

    // Order 14 x order 10 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a14 * b10[e]; }

    // Order 14 x order 11 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a14 * b11[e]; }

    // Order 14 x order 12 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a14 * b12[e]; }

    // Order 14 x order 13 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a14 * b13[e]; }

    // Order 14 x order 14 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a14 * b14[e]; }

    // Order 14 x order 15 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a14 * b15[e]; }

    // Order 14 x order 16 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a14 * b16[e]; }

    // Order 15 x order 0 -> order 15.
    for (e = 0; e < n; e++) { r15[e] += a15 * b0[e]; }

    // Order 15 x order 1 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a15 * b1[e]; }

    // Order 15 x order 2 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a15 * b2[e]; }

    // Order 15 x order 3 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a15 * b3[e]; }

    // Order 15 x order 4 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a15 * b4[e]; }

    // Order 15 x order 5 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a15 * b5[e]; }

    // Order 15 x order 6 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a15 * b6[e]; }

    // Order 15 x order 7 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a15 * b7[e]; }

    // Order 15 x order 8 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a15 * b8[e]; }

    // Order 15 x order 9 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a15 * b9[e]; }

    // Order 15 x order 10 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a15 * b10[e]; }

    // Order 15 x order 11 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a15 * b11[e]; }

    // Order 15 x order 12 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a15 * b12[e]; }

    // Order 15 x order 13 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a15 * b13[e]; }

    // Order 15 x order 14 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a15 * b14[e]; }

    // Order 15 x order 15 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a15 * b15[e]; }

    // Order 16 x order 0 -> order 16.
    for (e = 0; e < n; e++) { r16[e] += a16 * b0[e]; }

    // Order 16 x order 1 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a16 * b1[e]; }

    // Order 16 x order 2 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a16 * b2[e]; }

    // Order 16 x order 3 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a16 * b3[e]; }

    // Order 16 x order 4 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a16 * b4[e]; }

    // Order 16 x order 5 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a16 * b5[e]; }

    // Order 16 x order 6 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a16 * b6[e]; }

    // Order 16 x order 7 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a16 * b7[e]; }

    // Order 16 x order 8 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a16 * b8[e]; }

    // Order 16 x order 9 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a16 * b9[e]; }

    // Order 16 x order 10 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a16 * b10[e]; }

    // Order 16 x order 11 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a16 * b11[e]; }

    // Order 16 x order 12 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a16 * b12[e]; }

    // Order 16 x order 13 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a16 * b13[e]; }

    // Order 16 x order 14 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a16 * b14[e]; }

    // Order 17 x order 0 -> order 17.
    for (e = 0; e < n; e++) { r17[e] += a17 * b0[e]; }

    // Order 17 x order 1 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a17 * b1[e]; }

    // Order 17 x order 2 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a17 * b2[e]; }

    // Order 17 x order 3 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a17 * b3[e]; }

    // Order 17 x order 4 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a17 * b4[e]; }

    // Order 17 x order 5 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a17 * b5[e]; }

    // Order 17 x order 6 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a17 * b6[e]; }

    // Order 17 x order 7 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a17 * b7[e]; }

    // Order 17 x order 8 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a17 * b8[e]; }

    // Order 17 x order 9 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a17 * b9[e]; }

    // Order 17 x order 10 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a17 * b10[e]; }

    // Order 17 x order 11 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a17 * b11[e]; }

    // Order 17 x order 12 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a17 * b12[e]; }

    // Order 17 x order 13 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a17 * b13[e]; }

    // Order 18 x order 0 -> order 18.
    for (e = 0; e < n; e++) { r18[e] += a18 * b0[e]; }

    // Order 18 x order 1 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a18 * b1[e]; }

    // Order 18 x order 2 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a18 * b2[e]; }

    // Order 18 x order 3 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a18 * b3[e]; }

    // Order 18 x order 4 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a18 * b4[e]; }

    // Order 18 x order 5 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a18 * b5[e]; }

    // Order 18 x order 6 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a18 * b6[e]; }

    // Order 18 x order 7 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a18 * b7[e]; }

    // Order 18 x order 8 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a18 * b8[e]; }

    // Order 18 x order 9 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a18 * b9[e]; }

    // Order 18 x order 10 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a18 * b10[e]; }

    // Order 18 x order 11 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a18 * b11[e]; }

    // Order 18 x order 12 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a18 * b12[e]; }

    // Order 19 x order 0 -> order 19.
    for (e = 0; e < n; e++) { r19[e] += a19 * b0[e]; }

    // Order 19 x order 1 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a19 * b1[e]; }

    // Order 19 x order 2 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a19 * b2[e]; }

    // Order 19 x order 3 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a19 * b3[e]; }

    // Order 19 x order 4 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a19 * b4[e]; }

    // Order 19 x order 5 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a19 * b5[e]; }

    // Order 19 x order 6 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a19 * b6[e]; }

    // Order 19 x order 7 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a19 * b7[e]; }

    // Order 19 x order 8 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a19 * b8[e]; }

    // Order 19 x order 9 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a19 * b9[e]; }

    // Order 19 x order 10 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a19 * b10[e]; }

    // Order 19 x order 11 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a19 * b11[e]; }

    // Order 20 x order 0 -> order 20.
    for (e = 0; e < n; e++) { r20[e] += a20 * b0[e]; }

    // Order 20 x order 1 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a20 * b1[e]; }

    // Order 20 x order 2 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a20 * b2[e]; }

    // Order 20 x order 3 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a20 * b3[e]; }

    // Order 20 x order 4 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a20 * b4[e]; }

    // Order 20 x order 5 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a20 * b5[e]; }

    // Order 20 x order 6 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a20 * b6[e]; }

    // Order 20 x order 7 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a20 * b7[e]; }

    // Order 20 x order 8 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a20 * b8[e]; }

    // Order 20 x order 9 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a20 * b9[e]; }

    // Order 20 x order 10 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a20 * b10[e]; }

    // Order 21 x order 0 -> order 21.
    for (e = 0; e < n; e++) { r21[e] += a21 * b0[e]; }

    // Order 21 x order 1 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a21 * b1[e]; }

    // Order 21 x order 2 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a21 * b2[e]; }

    // Order 21 x order 3 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a21 * b3[e]; }

    // Order 21 x order 4 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a21 * b4[e]; }

    // Order 21 x order 5 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a21 * b5[e]; }

    // Order 21 x order 6 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a21 * b6[e]; }

    // Order 21 x order 7 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a21 * b7[e]; }

    // Order 21 x order 8 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a21 * b8[e]; }

    // Order 21 x order 9 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a21 * b9[e]; }

    // Order 22 x order 0 -> order 22.
    for (e = 0; e < n; e++) { r22[e] += a22 * b0[e]; }

    // Order 22 x order 1 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a22 * b1[e]; }

    // Order 22 x order 2 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a22 * b2[e]; }

    // Order 22 x order 3 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a22 * b3[e]; }

    // Order 22 x order 4 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a22 * b4[e]; }

    // Order 22 x order 5 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a22 * b5[e]; }

    // Order 22 x order 6 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a22 * b6[e]; }

    // Order 22 x order 7 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a22 * b7[e]; }

    // Order 22 x order 8 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a22 * b8[e]; }

    // Order 23 x order 0 -> order 23.
    for (e = 0; e < n; e++) { r23[e] += a23 * b0[e]; }

    // Order 23 x order 1 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a23 * b1[e]; }

    // Order 23 x order 2 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a23 * b2[e]; }

    // Order 23 x order 3 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a23 * b3[e]; }

    // Order 23 x order 4 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a23 * b4[e]; }

    // Order 23 x order 5 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a23 * b5[e]; }

    // Order 23 x order 6 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a23 * b6[e]; }

    // Order 23 x order 7 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a23 * b7[e]; }

    // Order 24 x order 0 -> order 24.
    for (e = 0; e < n; e++) { r24[e] += a24 * b0[e]; }

    // Order 24 x order 1 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a24 * b1[e]; }

    // Order 24 x order 2 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a24 * b2[e]; }

    // Order 24 x order 3 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a24 * b3[e]; }

    // Order 24 x order 4 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a24 * b4[e]; }

    // Order 24 x order 5 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a24 * b5[e]; }

    // Order 24 x order 6 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a24 * b6[e]; }

    // Order 25 x order 0 -> order 25.
    for (e = 0; e < n; e++) { r25[e] += a25 * b0[e]; }

    // Order 25 x order 1 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a25 * b1[e]; }

    // Order 25 x order 2 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a25 * b2[e]; }

    // Order 25 x order 3 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a25 * b3[e]; }

    // Order 25 x order 4 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a25 * b4[e]; }

    // Order 25 x order 5 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a25 * b5[e]; }

    // Order 26 x order 0 -> order 26.
    for (e = 0; e < n; e++) { r26[e] += a26 * b0[e]; }

    // Order 26 x order 1 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a26 * b1[e]; }

    // Order 26 x order 2 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a26 * b2[e]; }

    // Order 26 x order 3 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a26 * b3[e]; }

    // Order 26 x order 4 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a26 * b4[e]; }

    // Order 27 x order 0 -> order 27.
    for (e = 0; e < n; e++) { r27[e] += a27 * b0[e]; }

    // Order 27 x order 1 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a27 * b1[e]; }

    // Order 27 x order 2 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a27 * b2[e]; }

    // Order 27 x order 3 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a27 * b3[e]; }

    // Order 28 x order 0 -> order 28.
    for (e = 0; e < n; e++) { r28[e] += a28 * b0[e]; }

    // Order 28 x order 1 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a28 * b1[e]; }

    // Order 28 x order 2 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a28 * b2[e]; }

    // Order 29 x order 0 -> order 29.
    for (e = 0; e < n; e++) { r29[e] += a29 * b0[e]; }

    // Order 29 x order 1 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a29 * b1[e]; }

    // Order 30 x order 0 -> order 30.
    for (e = 0; e < n; e++) { r30[e] += a30 * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------
