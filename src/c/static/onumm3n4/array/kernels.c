// Static array kernels and element helpers, k = 3, p = 4 (PLAN-ndarray.md Phase 10 item 3).
//
// oarrm3n4_t is a dense SoA array (oarr_t) with nact = 3 and trc_order = 4 fixed: 35
// blocks of nrows x ncols elements (F order inside a block), block 0 the real part, then the
// directions in dense colex order, which is also the field order of onumm3n4_t (the layout asserts
// of scalar/structures.h). The helpers below gather one element into a onumm3n4_t and scatter it
// back; the generated block kernels (block_kernel_writer.py) run the products. Every function of the
// static array API keeps act_order = trc_order on the arrays it creates or writes, so all 35
// blocks are live, as the fields of a static scalar are.

_Static_assert(sizeof(onumm3n4_t) == 35 * sizeof(coeff_t),
               "onumm3n4_t: one field per dense block");

/// Number of blocks of a oarrm3n4_t (1 + the directions of orders 1..4 over 3 bases).
#define ONUMM3N4_NBLOCKS 35


// ****************************************************************************************************
// Gathers element e (storage index, F order) of arr into x.
static inline void oarrm3n4_gather(const oarrm3n4_t* arr, uint64_t e, onumm3n4_t* x){

    const coeff_t* src = oarr_data(arr) + e;
    coeff_t* dst = (coeff_t*)x;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM3N4_NBLOCKS; d++){
        dst[d] = src[d * bs];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Scatters x into element e (storage index) of arr.
static inline void oarrm3n4_scatter(const onumm3n4_t* x, uint64_t e, oarrm3n4_t* arr){

    const coeff_t* src = (const coeff_t*)x;
    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM3N4_NBLOCKS; d++){
        dst[d * bs] = src[d];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Sets element e (storage index) of arr to the real value val (directions zero).
static inline void oarrm3n4_scatter_r(coeff_t val, uint64_t e, oarrm3n4_t* arr){

    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    dst[0] = val;

    for (d = 1; d < ONUMM3N4_NBLOCKS; d++){
        dst[d * bs] = 0.0;
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of matrix element (i, j): F order inside a block.
static inline uint64_t oarrm3n4_at(const oarrm3n4_t* arr, uint64_t i, uint64_t j){

    return i + j * oarr_nrows(arr);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of the 1.x linear index k (row-major: k = j + i * ncols); k < size.
static inline uint64_t oarrm3n4_at_rm(const oarrm3n4_t* arr, uint64_t k){

    uint64_t ncols = oarr_ncols(arr);

    return oarrm3n4_at(arr, k / ncols, k % ncols);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Index into a darr_t (row-major) of storage index e of an array with nrows rows.
static inline uint64_t oarrm3n4_darr_at(const oarrm3n4_t* arr, const darr_t* real, uint64_t e){

    uint64_t nrows = oarr_nrows(arr);

    return (e / nrows) + (e % nrows) * real->ncols;

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Keeps every block live after a write (act_order = trc_order; see the file comment).
static inline void oarrm3n4_pin(oarrm3n4_t* arr){

    if (arr->meta != NULL){
        oarr_set_act_order(arr, 4);
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Tells whether two arrays share their buffer (static arrays are compact and never partial views).
static inline int oarrm3n4_alias(const oarrm3n4_t* a, const oarrm3n4_t* b){

    return oarr_data(a) != NULL && oarr_data(a) == oarr_data(b);

}
// ----------------------------------------------------------------------------------------------------


// Generated block kernels (src/python/pyoti/python/block_kernel_writer.py, library_source()).
// *******************************************************************************************************
static void oarrm3n4_kernel_mul(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
    const coeff_t* a31 = A + 31 * sa;
    const coeff_t* a32 = A + 32 * sa;
    const coeff_t* a33 = A + 33 * sa;
    const coeff_t* a34 = A + 34 * sa;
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
    const coeff_t* b31 = B + 31 * sb;
    const coeff_t* b32 = B + 32 * sb;
    const coeff_t* b33 = B + 33 * sb;
    const coeff_t* b34 = B + 34 * sb;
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
    coeff_t* r31 = R + 31 * sr;
    coeff_t* r32 = R + 32 * sr;
    coeff_t* r33 = R + 33 * sr;
    coeff_t* r34 = R + 34 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] = 0.0 + a0[e] * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] = 0.0 + a0[e] * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] = 0.0 + a0[e] * b2[e]; }
    for (e = 0; e < n; e++) { r3[e] = 0.0 + a0[e] * b3[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r4[e] = 0.0 + a0[e] * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] = 0.0 + a0[e] * b5[e]; }
    for (e = 0; e < n; e++) { r6[e] = 0.0 + a0[e] * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] = 0.0 + a0[e] * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] = 0.0 + a0[e] * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] = 0.0 + a0[e] * b9[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r10[e] = 0.0 + a0[e] * b10[e]; }
    for (e = 0; e < n; e++) { r11[e] = 0.0 + a0[e] * b11[e]; }
    for (e = 0; e < n; e++) { r12[e] = 0.0 + a0[e] * b12[e]; }
    for (e = 0; e < n; e++) { r13[e] = 0.0 + a0[e] * b13[e]; }
    for (e = 0; e < n; e++) { r14[e] = 0.0 + a0[e] * b14[e]; }
    for (e = 0; e < n; e++) { r15[e] = 0.0 + a0[e] * b15[e]; }
    for (e = 0; e < n; e++) { r16[e] = 0.0 + a0[e] * b16[e]; }
    for (e = 0; e < n; e++) { r17[e] = 0.0 + a0[e] * b17[e]; }
    for (e = 0; e < n; e++) { r18[e] = 0.0 + a0[e] * b18[e]; }
    for (e = 0; e < n; e++) { r19[e] = 0.0 + a0[e] * b19[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r20[e] = 0.0 + a0[e] * b20[e]; }
    for (e = 0; e < n; e++) { r21[e] = 0.0 + a0[e] * b21[e]; }
    for (e = 0; e < n; e++) { r22[e] = 0.0 + a0[e] * b22[e]; }
    for (e = 0; e < n; e++) { r23[e] = 0.0 + a0[e] * b23[e]; }
    for (e = 0; e < n; e++) { r24[e] = 0.0 + a0[e] * b24[e]; }
    for (e = 0; e < n; e++) { r25[e] = 0.0 + a0[e] * b25[e]; }
    for (e = 0; e < n; e++) { r26[e] = 0.0 + a0[e] * b26[e]; }
    for (e = 0; e < n; e++) { r27[e] = 0.0 + a0[e] * b27[e]; }
    for (e = 0; e < n; e++) { r28[e] = 0.0 + a0[e] * b28[e]; }
    for (e = 0; e < n; e++) { r29[e] = 0.0 + a0[e] * b29[e]; }
    for (e = 0; e < n; e++) { r30[e] = 0.0 + a0[e] * b30[e]; }
    for (e = 0; e < n; e++) { r31[e] = 0.0 + a0[e] * b31[e]; }
    for (e = 0; e < n; e++) { r32[e] = 0.0 + a0[e] * b32[e]; }
    for (e = 0; e < n; e++) { r33[e] = 0.0 + a0[e] * b33[e]; }
    for (e = 0; e < n; e++) { r34[e] = 0.0 + a0[e] * b34[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1[e] * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2[e] * b0[e]; }
    for (e = 0; e < n; e++) { r3[e] += a3[e] * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a1[e] * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a1[e] * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1[e] * b3[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2[e] * b1[e]; }
    for (e = 0; e < n; e++) { r6[e] += a2[e] * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2[e] * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3[e] * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a3[e] * b2[e]; }
    for (e = 0; e < n; e++) { r9[e] += a3[e] * b3[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a1[e] * b4[e]; }
    for (e = 0; e < n; e++) { r11[e] += a1[e] * b5[e]; }
    for (e = 0; e < n; e++) { r12[e] += a1[e] * b6[e]; }
    for (e = 0; e < n; e++) { r14[e] += a1[e] * b7[e]; }
    for (e = 0; e < n; e++) { r15[e] += a1[e] * b8[e]; }
    for (e = 0; e < n; e++) { r17[e] += a1[e] * b9[e]; }
    for (e = 0; e < n; e++) { r11[e] += a2[e] * b4[e]; }
    for (e = 0; e < n; e++) { r12[e] += a2[e] * b5[e]; }
    for (e = 0; e < n; e++) { r13[e] += a2[e] * b6[e]; }
    for (e = 0; e < n; e++) { r15[e] += a2[e] * b7[e]; }
    for (e = 0; e < n; e++) { r16[e] += a2[e] * b8[e]; }
    for (e = 0; e < n; e++) { r18[e] += a2[e] * b9[e]; }
    for (e = 0; e < n; e++) { r14[e] += a3[e] * b4[e]; }
    for (e = 0; e < n; e++) { r15[e] += a3[e] * b5[e]; }
    for (e = 0; e < n; e++) { r16[e] += a3[e] * b6[e]; }
    for (e = 0; e < n; e++) { r17[e] += a3[e] * b7[e]; }
    for (e = 0; e < n; e++) { r18[e] += a3[e] * b8[e]; }
    for (e = 0; e < n; e++) { r19[e] += a3[e] * b9[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a1[e] * b10[e]; }
    for (e = 0; e < n; e++) { r21[e] += a1[e] * b11[e]; }
    for (e = 0; e < n; e++) { r22[e] += a1[e] * b12[e]; }
    for (e = 0; e < n; e++) { r23[e] += a1[e] * b13[e]; }
    for (e = 0; e < n; e++) { r25[e] += a1[e] * b14[e]; }
    for (e = 0; e < n; e++) { r26[e] += a1[e] * b15[e]; }
    for (e = 0; e < n; e++) { r27[e] += a1[e] * b16[e]; }
    for (e = 0; e < n; e++) { r29[e] += a1[e] * b17[e]; }
    for (e = 0; e < n; e++) { r30[e] += a1[e] * b18[e]; }
    for (e = 0; e < n; e++) { r32[e] += a1[e] * b19[e]; }
    for (e = 0; e < n; e++) { r21[e] += a2[e] * b10[e]; }
    for (e = 0; e < n; e++) { r22[e] += a2[e] * b11[e]; }
    for (e = 0; e < n; e++) { r23[e] += a2[e] * b12[e]; }
    for (e = 0; e < n; e++) { r24[e] += a2[e] * b13[e]; }
    for (e = 0; e < n; e++) { r26[e] += a2[e] * b14[e]; }
    for (e = 0; e < n; e++) { r27[e] += a2[e] * b15[e]; }
    for (e = 0; e < n; e++) { r28[e] += a2[e] * b16[e]; }
    for (e = 0; e < n; e++) { r30[e] += a2[e] * b17[e]; }
    for (e = 0; e < n; e++) { r31[e] += a2[e] * b18[e]; }
    for (e = 0; e < n; e++) { r33[e] += a2[e] * b19[e]; }
    for (e = 0; e < n; e++) { r25[e] += a3[e] * b10[e]; }
    for (e = 0; e < n; e++) { r26[e] += a3[e] * b11[e]; }
    for (e = 0; e < n; e++) { r27[e] += a3[e] * b12[e]; }
    for (e = 0; e < n; e++) { r28[e] += a3[e] * b13[e]; }
    for (e = 0; e < n; e++) { r29[e] += a3[e] * b14[e]; }
    for (e = 0; e < n; e++) { r30[e] += a3[e] * b15[e]; }
    for (e = 0; e < n; e++) { r31[e] += a3[e] * b16[e]; }
    for (e = 0; e < n; e++) { r32[e] += a3[e] * b17[e]; }
    for (e = 0; e < n; e++) { r33[e] += a3[e] * b18[e]; }
    for (e = 0; e < n; e++) { r34[e] += a3[e] * b19[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a4[e] * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5[e] * b0[e]; }
    for (e = 0; e < n; e++) { r6[e] += a6[e] * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7[e] * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8[e] * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9[e] * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a4[e] * b1[e]; }
    for (e = 0; e < n; e++) { r11[e] += a4[e] * b2[e]; }
    for (e = 0; e < n; e++) { r14[e] += a4[e] * b3[e]; }
    for (e = 0; e < n; e++) { r11[e] += a5[e] * b1[e]; }
    for (e = 0; e < n; e++) { r12[e] += a5[e] * b2[e]; }
    for (e = 0; e < n; e++) { r15[e] += a5[e] * b3[e]; }
    for (e = 0; e < n; e++) { r12[e] += a6[e] * b1[e]; }
    for (e = 0; e < n; e++) { r13[e] += a6[e] * b2[e]; }
    for (e = 0; e < n; e++) { r16[e] += a6[e] * b3[e]; }
    for (e = 0; e < n; e++) { r14[e] += a7[e] * b1[e]; }
    for (e = 0; e < n; e++) { r15[e] += a7[e] * b2[e]; }
    for (e = 0; e < n; e++) { r17[e] += a7[e] * b3[e]; }
    for (e = 0; e < n; e++) { r15[e] += a8[e] * b1[e]; }
    for (e = 0; e < n; e++) { r16[e] += a8[e] * b2[e]; }
    for (e = 0; e < n; e++) { r18[e] += a8[e] * b3[e]; }
    for (e = 0; e < n; e++) { r17[e] += a9[e] * b1[e]; }
    for (e = 0; e < n; e++) { r18[e] += a9[e] * b2[e]; }
    for (e = 0; e < n; e++) { r19[e] += a9[e] * b3[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a4[e] * b4[e]; }
    for (e = 0; e < n; e++) { r21[e] += a4[e] * b5[e]; }
    for (e = 0; e < n; e++) { r22[e] += a4[e] * b6[e]; }
    for (e = 0; e < n; e++) { r25[e] += a4[e] * b7[e]; }
    for (e = 0; e < n; e++) { r26[e] += a4[e] * b8[e]; }
    for (e = 0; e < n; e++) { r29[e] += a4[e] * b9[e]; }
    for (e = 0; e < n; e++) { r21[e] += a5[e] * b4[e]; }
    for (e = 0; e < n; e++) { r22[e] += a5[e] * b5[e]; }
    for (e = 0; e < n; e++) { r23[e] += a5[e] * b6[e]; }
    for (e = 0; e < n; e++) { r26[e] += a5[e] * b7[e]; }
    for (e = 0; e < n; e++) { r27[e] += a5[e] * b8[e]; }
    for (e = 0; e < n; e++) { r30[e] += a5[e] * b9[e]; }
    for (e = 0; e < n; e++) { r22[e] += a6[e] * b4[e]; }
    for (e = 0; e < n; e++) { r23[e] += a6[e] * b5[e]; }
    for (e = 0; e < n; e++) { r24[e] += a6[e] * b6[e]; }
    for (e = 0; e < n; e++) { r27[e] += a6[e] * b7[e]; }
    for (e = 0; e < n; e++) { r28[e] += a6[e] * b8[e]; }
    for (e = 0; e < n; e++) { r31[e] += a6[e] * b9[e]; }
    for (e = 0; e < n; e++) { r25[e] += a7[e] * b4[e]; }
    for (e = 0; e < n; e++) { r26[e] += a7[e] * b5[e]; }
    for (e = 0; e < n; e++) { r27[e] += a7[e] * b6[e]; }
    for (e = 0; e < n; e++) { r29[e] += a7[e] * b7[e]; }
    for (e = 0; e < n; e++) { r30[e] += a7[e] * b8[e]; }
    for (e = 0; e < n; e++) { r32[e] += a7[e] * b9[e]; }
    for (e = 0; e < n; e++) { r26[e] += a8[e] * b4[e]; }
    for (e = 0; e < n; e++) { r27[e] += a8[e] * b5[e]; }
    for (e = 0; e < n; e++) { r28[e] += a8[e] * b6[e]; }
    for (e = 0; e < n; e++) { r30[e] += a8[e] * b7[e]; }
    for (e = 0; e < n; e++) { r31[e] += a8[e] * b8[e]; }
    for (e = 0; e < n; e++) { r33[e] += a8[e] * b9[e]; }
    for (e = 0; e < n; e++) { r29[e] += a9[e] * b4[e]; }
    for (e = 0; e < n; e++) { r30[e] += a9[e] * b5[e]; }
    for (e = 0; e < n; e++) { r31[e] += a9[e] * b6[e]; }
    for (e = 0; e < n; e++) { r32[e] += a9[e] * b7[e]; }
    for (e = 0; e < n; e++) { r33[e] += a9[e] * b8[e]; }
    for (e = 0; e < n; e++) { r34[e] += a9[e] * b9[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a10[e] * b0[e]; }
    for (e = 0; e < n; e++) { r11[e] += a11[e] * b0[e]; }
    for (e = 0; e < n; e++) { r12[e] += a12[e] * b0[e]; }
    for (e = 0; e < n; e++) { r13[e] += a13[e] * b0[e]; }
    for (e = 0; e < n; e++) { r14[e] += a14[e] * b0[e]; }
    for (e = 0; e < n; e++) { r15[e] += a15[e] * b0[e]; }
    for (e = 0; e < n; e++) { r16[e] += a16[e] * b0[e]; }
    for (e = 0; e < n; e++) { r17[e] += a17[e] * b0[e]; }
    for (e = 0; e < n; e++) { r18[e] += a18[e] * b0[e]; }
    for (e = 0; e < n; e++) { r19[e] += a19[e] * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a10[e] * b1[e]; }
    for (e = 0; e < n; e++) { r21[e] += a10[e] * b2[e]; }
    for (e = 0; e < n; e++) { r25[e] += a10[e] * b3[e]; }
    for (e = 0; e < n; e++) { r21[e] += a11[e] * b1[e]; }
    for (e = 0; e < n; e++) { r22[e] += a11[e] * b2[e]; }
    for (e = 0; e < n; e++) { r26[e] += a11[e] * b3[e]; }
    for (e = 0; e < n; e++) { r22[e] += a12[e] * b1[e]; }
    for (e = 0; e < n; e++) { r23[e] += a12[e] * b2[e]; }
    for (e = 0; e < n; e++) { r27[e] += a12[e] * b3[e]; }
    for (e = 0; e < n; e++) { r23[e] += a13[e] * b1[e]; }
    for (e = 0; e < n; e++) { r24[e] += a13[e] * b2[e]; }
    for (e = 0; e < n; e++) { r28[e] += a13[e] * b3[e]; }
    for (e = 0; e < n; e++) { r25[e] += a14[e] * b1[e]; }
    for (e = 0; e < n; e++) { r26[e] += a14[e] * b2[e]; }
    for (e = 0; e < n; e++) { r29[e] += a14[e] * b3[e]; }
    for (e = 0; e < n; e++) { r26[e] += a15[e] * b1[e]; }
    for (e = 0; e < n; e++) { r27[e] += a15[e] * b2[e]; }
    for (e = 0; e < n; e++) { r30[e] += a15[e] * b3[e]; }
    for (e = 0; e < n; e++) { r27[e] += a16[e] * b1[e]; }
    for (e = 0; e < n; e++) { r28[e] += a16[e] * b2[e]; }
    for (e = 0; e < n; e++) { r31[e] += a16[e] * b3[e]; }
    for (e = 0; e < n; e++) { r29[e] += a17[e] * b1[e]; }
    for (e = 0; e < n; e++) { r30[e] += a17[e] * b2[e]; }
    for (e = 0; e < n; e++) { r32[e] += a17[e] * b3[e]; }
    for (e = 0; e < n; e++) { r30[e] += a18[e] * b1[e]; }
    for (e = 0; e < n; e++) { r31[e] += a18[e] * b2[e]; }
    for (e = 0; e < n; e++) { r33[e] += a18[e] * b3[e]; }
    for (e = 0; e < n; e++) { r32[e] += a19[e] * b1[e]; }
    for (e = 0; e < n; e++) { r33[e] += a19[e] * b2[e]; }
    for (e = 0; e < n; e++) { r34[e] += a19[e] * b3[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a20[e] * b0[e]; }
    for (e = 0; e < n; e++) { r21[e] += a21[e] * b0[e]; }
    for (e = 0; e < n; e++) { r22[e] += a22[e] * b0[e]; }
    for (e = 0; e < n; e++) { r23[e] += a23[e] * b0[e]; }
    for (e = 0; e < n; e++) { r24[e] += a24[e] * b0[e]; }
    for (e = 0; e < n; e++) { r25[e] += a25[e] * b0[e]; }
    for (e = 0; e < n; e++) { r26[e] += a26[e] * b0[e]; }
    for (e = 0; e < n; e++) { r27[e] += a27[e] * b0[e]; }
    for (e = 0; e < n; e++) { r28[e] += a28[e] * b0[e]; }
    for (e = 0; e < n; e++) { r29[e] += a29[e] * b0[e]; }
    for (e = 0; e < n; e++) { r30[e] += a30[e] * b0[e]; }
    for (e = 0; e < n; e++) { r31[e] += a31[e] * b0[e]; }
    for (e = 0; e < n; e++) { r32[e] += a32[e] * b0[e]; }
    for (e = 0; e < n; e++) { r33[e] += a33[e] * b0[e]; }
    for (e = 0; e < n; e++) { r34[e] += a34[e] * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n4_kernel_mul_acc(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
    const coeff_t* a31 = A + 31 * sa;
    const coeff_t* a32 = A + 32 * sa;
    const coeff_t* a33 = A + 33 * sa;
    const coeff_t* a34 = A + 34 * sa;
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
    const coeff_t* b31 = B + 31 * sb;
    const coeff_t* b32 = B + 32 * sb;
    const coeff_t* b33 = B + 33 * sb;
    const coeff_t* b34 = B + 34 * sb;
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
    coeff_t* r31 = R + 31 * sr;
    coeff_t* r32 = R + 32 * sr;
    coeff_t* r33 = R + 33 * sr;
    coeff_t* r34 = R + 34 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] += a0[e] * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a0[e] * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] += a0[e] * b2[e]; }
    for (e = 0; e < n; e++) { r3[e] += a0[e] * b3[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a0[e] * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] += a0[e] * b5[e]; }
    for (e = 0; e < n; e++) { r6[e] += a0[e] * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] += a0[e] * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] += a0[e] * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] += a0[e] * b9[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a0[e] * b10[e]; }
    for (e = 0; e < n; e++) { r11[e] += a0[e] * b11[e]; }
    for (e = 0; e < n; e++) { r12[e] += a0[e] * b12[e]; }
    for (e = 0; e < n; e++) { r13[e] += a0[e] * b13[e]; }
    for (e = 0; e < n; e++) { r14[e] += a0[e] * b14[e]; }
    for (e = 0; e < n; e++) { r15[e] += a0[e] * b15[e]; }
    for (e = 0; e < n; e++) { r16[e] += a0[e] * b16[e]; }
    for (e = 0; e < n; e++) { r17[e] += a0[e] * b17[e]; }
    for (e = 0; e < n; e++) { r18[e] += a0[e] * b18[e]; }
    for (e = 0; e < n; e++) { r19[e] += a0[e] * b19[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a0[e] * b20[e]; }
    for (e = 0; e < n; e++) { r21[e] += a0[e] * b21[e]; }
    for (e = 0; e < n; e++) { r22[e] += a0[e] * b22[e]; }
    for (e = 0; e < n; e++) { r23[e] += a0[e] * b23[e]; }
    for (e = 0; e < n; e++) { r24[e] += a0[e] * b24[e]; }
    for (e = 0; e < n; e++) { r25[e] += a0[e] * b25[e]; }
    for (e = 0; e < n; e++) { r26[e] += a0[e] * b26[e]; }
    for (e = 0; e < n; e++) { r27[e] += a0[e] * b27[e]; }
    for (e = 0; e < n; e++) { r28[e] += a0[e] * b28[e]; }
    for (e = 0; e < n; e++) { r29[e] += a0[e] * b29[e]; }
    for (e = 0; e < n; e++) { r30[e] += a0[e] * b30[e]; }
    for (e = 0; e < n; e++) { r31[e] += a0[e] * b31[e]; }
    for (e = 0; e < n; e++) { r32[e] += a0[e] * b32[e]; }
    for (e = 0; e < n; e++) { r33[e] += a0[e] * b33[e]; }
    for (e = 0; e < n; e++) { r34[e] += a0[e] * b34[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1[e] * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2[e] * b0[e]; }
    for (e = 0; e < n; e++) { r3[e] += a3[e] * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a1[e] * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a1[e] * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1[e] * b3[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2[e] * b1[e]; }
    for (e = 0; e < n; e++) { r6[e] += a2[e] * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2[e] * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3[e] * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a3[e] * b2[e]; }
    for (e = 0; e < n; e++) { r9[e] += a3[e] * b3[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a1[e] * b4[e]; }
    for (e = 0; e < n; e++) { r11[e] += a1[e] * b5[e]; }
    for (e = 0; e < n; e++) { r12[e] += a1[e] * b6[e]; }
    for (e = 0; e < n; e++) { r14[e] += a1[e] * b7[e]; }
    for (e = 0; e < n; e++) { r15[e] += a1[e] * b8[e]; }
    for (e = 0; e < n; e++) { r17[e] += a1[e] * b9[e]; }
    for (e = 0; e < n; e++) { r11[e] += a2[e] * b4[e]; }
    for (e = 0; e < n; e++) { r12[e] += a2[e] * b5[e]; }
    for (e = 0; e < n; e++) { r13[e] += a2[e] * b6[e]; }
    for (e = 0; e < n; e++) { r15[e] += a2[e] * b7[e]; }
    for (e = 0; e < n; e++) { r16[e] += a2[e] * b8[e]; }
    for (e = 0; e < n; e++) { r18[e] += a2[e] * b9[e]; }
    for (e = 0; e < n; e++) { r14[e] += a3[e] * b4[e]; }
    for (e = 0; e < n; e++) { r15[e] += a3[e] * b5[e]; }
    for (e = 0; e < n; e++) { r16[e] += a3[e] * b6[e]; }
    for (e = 0; e < n; e++) { r17[e] += a3[e] * b7[e]; }
    for (e = 0; e < n; e++) { r18[e] += a3[e] * b8[e]; }
    for (e = 0; e < n; e++) { r19[e] += a3[e] * b9[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a1[e] * b10[e]; }
    for (e = 0; e < n; e++) { r21[e] += a1[e] * b11[e]; }
    for (e = 0; e < n; e++) { r22[e] += a1[e] * b12[e]; }
    for (e = 0; e < n; e++) { r23[e] += a1[e] * b13[e]; }
    for (e = 0; e < n; e++) { r25[e] += a1[e] * b14[e]; }
    for (e = 0; e < n; e++) { r26[e] += a1[e] * b15[e]; }
    for (e = 0; e < n; e++) { r27[e] += a1[e] * b16[e]; }
    for (e = 0; e < n; e++) { r29[e] += a1[e] * b17[e]; }
    for (e = 0; e < n; e++) { r30[e] += a1[e] * b18[e]; }
    for (e = 0; e < n; e++) { r32[e] += a1[e] * b19[e]; }
    for (e = 0; e < n; e++) { r21[e] += a2[e] * b10[e]; }
    for (e = 0; e < n; e++) { r22[e] += a2[e] * b11[e]; }
    for (e = 0; e < n; e++) { r23[e] += a2[e] * b12[e]; }
    for (e = 0; e < n; e++) { r24[e] += a2[e] * b13[e]; }
    for (e = 0; e < n; e++) { r26[e] += a2[e] * b14[e]; }
    for (e = 0; e < n; e++) { r27[e] += a2[e] * b15[e]; }
    for (e = 0; e < n; e++) { r28[e] += a2[e] * b16[e]; }
    for (e = 0; e < n; e++) { r30[e] += a2[e] * b17[e]; }
    for (e = 0; e < n; e++) { r31[e] += a2[e] * b18[e]; }
    for (e = 0; e < n; e++) { r33[e] += a2[e] * b19[e]; }
    for (e = 0; e < n; e++) { r25[e] += a3[e] * b10[e]; }
    for (e = 0; e < n; e++) { r26[e] += a3[e] * b11[e]; }
    for (e = 0; e < n; e++) { r27[e] += a3[e] * b12[e]; }
    for (e = 0; e < n; e++) { r28[e] += a3[e] * b13[e]; }
    for (e = 0; e < n; e++) { r29[e] += a3[e] * b14[e]; }
    for (e = 0; e < n; e++) { r30[e] += a3[e] * b15[e]; }
    for (e = 0; e < n; e++) { r31[e] += a3[e] * b16[e]; }
    for (e = 0; e < n; e++) { r32[e] += a3[e] * b17[e]; }
    for (e = 0; e < n; e++) { r33[e] += a3[e] * b18[e]; }
    for (e = 0; e < n; e++) { r34[e] += a3[e] * b19[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a4[e] * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5[e] * b0[e]; }
    for (e = 0; e < n; e++) { r6[e] += a6[e] * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7[e] * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8[e] * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9[e] * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a4[e] * b1[e]; }
    for (e = 0; e < n; e++) { r11[e] += a4[e] * b2[e]; }
    for (e = 0; e < n; e++) { r14[e] += a4[e] * b3[e]; }
    for (e = 0; e < n; e++) { r11[e] += a5[e] * b1[e]; }
    for (e = 0; e < n; e++) { r12[e] += a5[e] * b2[e]; }
    for (e = 0; e < n; e++) { r15[e] += a5[e] * b3[e]; }
    for (e = 0; e < n; e++) { r12[e] += a6[e] * b1[e]; }
    for (e = 0; e < n; e++) { r13[e] += a6[e] * b2[e]; }
    for (e = 0; e < n; e++) { r16[e] += a6[e] * b3[e]; }
    for (e = 0; e < n; e++) { r14[e] += a7[e] * b1[e]; }
    for (e = 0; e < n; e++) { r15[e] += a7[e] * b2[e]; }
    for (e = 0; e < n; e++) { r17[e] += a7[e] * b3[e]; }
    for (e = 0; e < n; e++) { r15[e] += a8[e] * b1[e]; }
    for (e = 0; e < n; e++) { r16[e] += a8[e] * b2[e]; }
    for (e = 0; e < n; e++) { r18[e] += a8[e] * b3[e]; }
    for (e = 0; e < n; e++) { r17[e] += a9[e] * b1[e]; }
    for (e = 0; e < n; e++) { r18[e] += a9[e] * b2[e]; }
    for (e = 0; e < n; e++) { r19[e] += a9[e] * b3[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a4[e] * b4[e]; }
    for (e = 0; e < n; e++) { r21[e] += a4[e] * b5[e]; }
    for (e = 0; e < n; e++) { r22[e] += a4[e] * b6[e]; }
    for (e = 0; e < n; e++) { r25[e] += a4[e] * b7[e]; }
    for (e = 0; e < n; e++) { r26[e] += a4[e] * b8[e]; }
    for (e = 0; e < n; e++) { r29[e] += a4[e] * b9[e]; }
    for (e = 0; e < n; e++) { r21[e] += a5[e] * b4[e]; }
    for (e = 0; e < n; e++) { r22[e] += a5[e] * b5[e]; }
    for (e = 0; e < n; e++) { r23[e] += a5[e] * b6[e]; }
    for (e = 0; e < n; e++) { r26[e] += a5[e] * b7[e]; }
    for (e = 0; e < n; e++) { r27[e] += a5[e] * b8[e]; }
    for (e = 0; e < n; e++) { r30[e] += a5[e] * b9[e]; }
    for (e = 0; e < n; e++) { r22[e] += a6[e] * b4[e]; }
    for (e = 0; e < n; e++) { r23[e] += a6[e] * b5[e]; }
    for (e = 0; e < n; e++) { r24[e] += a6[e] * b6[e]; }
    for (e = 0; e < n; e++) { r27[e] += a6[e] * b7[e]; }
    for (e = 0; e < n; e++) { r28[e] += a6[e] * b8[e]; }
    for (e = 0; e < n; e++) { r31[e] += a6[e] * b9[e]; }
    for (e = 0; e < n; e++) { r25[e] += a7[e] * b4[e]; }
    for (e = 0; e < n; e++) { r26[e] += a7[e] * b5[e]; }
    for (e = 0; e < n; e++) { r27[e] += a7[e] * b6[e]; }
    for (e = 0; e < n; e++) { r29[e] += a7[e] * b7[e]; }
    for (e = 0; e < n; e++) { r30[e] += a7[e] * b8[e]; }
    for (e = 0; e < n; e++) { r32[e] += a7[e] * b9[e]; }
    for (e = 0; e < n; e++) { r26[e] += a8[e] * b4[e]; }
    for (e = 0; e < n; e++) { r27[e] += a8[e] * b5[e]; }
    for (e = 0; e < n; e++) { r28[e] += a8[e] * b6[e]; }
    for (e = 0; e < n; e++) { r30[e] += a8[e] * b7[e]; }
    for (e = 0; e < n; e++) { r31[e] += a8[e] * b8[e]; }
    for (e = 0; e < n; e++) { r33[e] += a8[e] * b9[e]; }
    for (e = 0; e < n; e++) { r29[e] += a9[e] * b4[e]; }
    for (e = 0; e < n; e++) { r30[e] += a9[e] * b5[e]; }
    for (e = 0; e < n; e++) { r31[e] += a9[e] * b6[e]; }
    for (e = 0; e < n; e++) { r32[e] += a9[e] * b7[e]; }
    for (e = 0; e < n; e++) { r33[e] += a9[e] * b8[e]; }
    for (e = 0; e < n; e++) { r34[e] += a9[e] * b9[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a10[e] * b0[e]; }
    for (e = 0; e < n; e++) { r11[e] += a11[e] * b0[e]; }
    for (e = 0; e < n; e++) { r12[e] += a12[e] * b0[e]; }
    for (e = 0; e < n; e++) { r13[e] += a13[e] * b0[e]; }
    for (e = 0; e < n; e++) { r14[e] += a14[e] * b0[e]; }
    for (e = 0; e < n; e++) { r15[e] += a15[e] * b0[e]; }
    for (e = 0; e < n; e++) { r16[e] += a16[e] * b0[e]; }
    for (e = 0; e < n; e++) { r17[e] += a17[e] * b0[e]; }
    for (e = 0; e < n; e++) { r18[e] += a18[e] * b0[e]; }
    for (e = 0; e < n; e++) { r19[e] += a19[e] * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a10[e] * b1[e]; }
    for (e = 0; e < n; e++) { r21[e] += a10[e] * b2[e]; }
    for (e = 0; e < n; e++) { r25[e] += a10[e] * b3[e]; }
    for (e = 0; e < n; e++) { r21[e] += a11[e] * b1[e]; }
    for (e = 0; e < n; e++) { r22[e] += a11[e] * b2[e]; }
    for (e = 0; e < n; e++) { r26[e] += a11[e] * b3[e]; }
    for (e = 0; e < n; e++) { r22[e] += a12[e] * b1[e]; }
    for (e = 0; e < n; e++) { r23[e] += a12[e] * b2[e]; }
    for (e = 0; e < n; e++) { r27[e] += a12[e] * b3[e]; }
    for (e = 0; e < n; e++) { r23[e] += a13[e] * b1[e]; }
    for (e = 0; e < n; e++) { r24[e] += a13[e] * b2[e]; }
    for (e = 0; e < n; e++) { r28[e] += a13[e] * b3[e]; }
    for (e = 0; e < n; e++) { r25[e] += a14[e] * b1[e]; }
    for (e = 0; e < n; e++) { r26[e] += a14[e] * b2[e]; }
    for (e = 0; e < n; e++) { r29[e] += a14[e] * b3[e]; }
    for (e = 0; e < n; e++) { r26[e] += a15[e] * b1[e]; }
    for (e = 0; e < n; e++) { r27[e] += a15[e] * b2[e]; }
    for (e = 0; e < n; e++) { r30[e] += a15[e] * b3[e]; }
    for (e = 0; e < n; e++) { r27[e] += a16[e] * b1[e]; }
    for (e = 0; e < n; e++) { r28[e] += a16[e] * b2[e]; }
    for (e = 0; e < n; e++) { r31[e] += a16[e] * b3[e]; }
    for (e = 0; e < n; e++) { r29[e] += a17[e] * b1[e]; }
    for (e = 0; e < n; e++) { r30[e] += a17[e] * b2[e]; }
    for (e = 0; e < n; e++) { r32[e] += a17[e] * b3[e]; }
    for (e = 0; e < n; e++) { r30[e] += a18[e] * b1[e]; }
    for (e = 0; e < n; e++) { r31[e] += a18[e] * b2[e]; }
    for (e = 0; e < n; e++) { r33[e] += a18[e] * b3[e]; }
    for (e = 0; e < n; e++) { r32[e] += a19[e] * b1[e]; }
    for (e = 0; e < n; e++) { r33[e] += a19[e] * b2[e]; }
    for (e = 0; e < n; e++) { r34[e] += a19[e] * b3[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a20[e] * b0[e]; }
    for (e = 0; e < n; e++) { r21[e] += a21[e] * b0[e]; }
    for (e = 0; e < n; e++) { r22[e] += a22[e] * b0[e]; }
    for (e = 0; e < n; e++) { r23[e] += a23[e] * b0[e]; }
    for (e = 0; e < n; e++) { r24[e] += a24[e] * b0[e]; }
    for (e = 0; e < n; e++) { r25[e] += a25[e] * b0[e]; }
    for (e = 0; e < n; e++) { r26[e] += a26[e] * b0[e]; }
    for (e = 0; e < n; e++) { r27[e] += a27[e] * b0[e]; }
    for (e = 0; e < n; e++) { r28[e] += a28[e] * b0[e]; }
    for (e = 0; e < n; e++) { r29[e] += a29[e] * b0[e]; }
    for (e = 0; e < n; e++) { r30[e] += a30[e] * b0[e]; }
    for (e = 0; e < n; e++) { r31[e] += a31[e] * b0[e]; }
    for (e = 0; e < n; e++) { r32[e] += a32[e] * b0[e]; }
    for (e = 0; e < n; e++) { r33[e] += a33[e] * b0[e]; }
    for (e = 0; e < n; e++) { r34[e] += a34[e] * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n4_kernel_mul_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
    const coeff_t a31 = a[31];
    const coeff_t a32 = a[32];
    const coeff_t a33 = a[33];
    const coeff_t a34 = a[34];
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
    const coeff_t* b31 = B + 31 * sb;
    const coeff_t* b32 = B + 32 * sb;
    const coeff_t* b33 = B + 33 * sb;
    const coeff_t* b34 = B + 34 * sb;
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
    coeff_t* r31 = R + 31 * sr;
    coeff_t* r32 = R + 32 * sr;
    coeff_t* r33 = R + 33 * sr;
    coeff_t* r34 = R + 34 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] = 0.0 + a0 * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] = 0.0 + a0 * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] = 0.0 + a0 * b2[e]; }
    for (e = 0; e < n; e++) { r3[e] = 0.0 + a0 * b3[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r4[e] = 0.0 + a0 * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] = 0.0 + a0 * b5[e]; }
    for (e = 0; e < n; e++) { r6[e] = 0.0 + a0 * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] = 0.0 + a0 * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] = 0.0 + a0 * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] = 0.0 + a0 * b9[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r10[e] = 0.0 + a0 * b10[e]; }
    for (e = 0; e < n; e++) { r11[e] = 0.0 + a0 * b11[e]; }
    for (e = 0; e < n; e++) { r12[e] = 0.0 + a0 * b12[e]; }
    for (e = 0; e < n; e++) { r13[e] = 0.0 + a0 * b13[e]; }
    for (e = 0; e < n; e++) { r14[e] = 0.0 + a0 * b14[e]; }
    for (e = 0; e < n; e++) { r15[e] = 0.0 + a0 * b15[e]; }
    for (e = 0; e < n; e++) { r16[e] = 0.0 + a0 * b16[e]; }
    for (e = 0; e < n; e++) { r17[e] = 0.0 + a0 * b17[e]; }
    for (e = 0; e < n; e++) { r18[e] = 0.0 + a0 * b18[e]; }
    for (e = 0; e < n; e++) { r19[e] = 0.0 + a0 * b19[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r20[e] = 0.0 + a0 * b20[e]; }
    for (e = 0; e < n; e++) { r21[e] = 0.0 + a0 * b21[e]; }
    for (e = 0; e < n; e++) { r22[e] = 0.0 + a0 * b22[e]; }
    for (e = 0; e < n; e++) { r23[e] = 0.0 + a0 * b23[e]; }
    for (e = 0; e < n; e++) { r24[e] = 0.0 + a0 * b24[e]; }
    for (e = 0; e < n; e++) { r25[e] = 0.0 + a0 * b25[e]; }
    for (e = 0; e < n; e++) { r26[e] = 0.0 + a0 * b26[e]; }
    for (e = 0; e < n; e++) { r27[e] = 0.0 + a0 * b27[e]; }
    for (e = 0; e < n; e++) { r28[e] = 0.0 + a0 * b28[e]; }
    for (e = 0; e < n; e++) { r29[e] = 0.0 + a0 * b29[e]; }
    for (e = 0; e < n; e++) { r30[e] = 0.0 + a0 * b30[e]; }
    for (e = 0; e < n; e++) { r31[e] = 0.0 + a0 * b31[e]; }
    for (e = 0; e < n; e++) { r32[e] = 0.0 + a0 * b32[e]; }
    for (e = 0; e < n; e++) { r33[e] = 0.0 + a0 * b33[e]; }
    for (e = 0; e < n; e++) { r34[e] = 0.0 + a0 * b34[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1 * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2 * b0[e]; }
    for (e = 0; e < n; e++) { r3[e] += a3 * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a1 * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a1 * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1 * b3[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2 * b1[e]; }
    for (e = 0; e < n; e++) { r6[e] += a2 * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2 * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3 * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a3 * b2[e]; }
    for (e = 0; e < n; e++) { r9[e] += a3 * b3[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a1 * b4[e]; }
    for (e = 0; e < n; e++) { r11[e] += a1 * b5[e]; }
    for (e = 0; e < n; e++) { r12[e] += a1 * b6[e]; }
    for (e = 0; e < n; e++) { r14[e] += a1 * b7[e]; }
    for (e = 0; e < n; e++) { r15[e] += a1 * b8[e]; }
    for (e = 0; e < n; e++) { r17[e] += a1 * b9[e]; }
    for (e = 0; e < n; e++) { r11[e] += a2 * b4[e]; }
    for (e = 0; e < n; e++) { r12[e] += a2 * b5[e]; }
    for (e = 0; e < n; e++) { r13[e] += a2 * b6[e]; }
    for (e = 0; e < n; e++) { r15[e] += a2 * b7[e]; }
    for (e = 0; e < n; e++) { r16[e] += a2 * b8[e]; }
    for (e = 0; e < n; e++) { r18[e] += a2 * b9[e]; }
    for (e = 0; e < n; e++) { r14[e] += a3 * b4[e]; }
    for (e = 0; e < n; e++) { r15[e] += a3 * b5[e]; }
    for (e = 0; e < n; e++) { r16[e] += a3 * b6[e]; }
    for (e = 0; e < n; e++) { r17[e] += a3 * b7[e]; }
    for (e = 0; e < n; e++) { r18[e] += a3 * b8[e]; }
    for (e = 0; e < n; e++) { r19[e] += a3 * b9[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a1 * b10[e]; }
    for (e = 0; e < n; e++) { r21[e] += a1 * b11[e]; }
    for (e = 0; e < n; e++) { r22[e] += a1 * b12[e]; }
    for (e = 0; e < n; e++) { r23[e] += a1 * b13[e]; }
    for (e = 0; e < n; e++) { r25[e] += a1 * b14[e]; }
    for (e = 0; e < n; e++) { r26[e] += a1 * b15[e]; }
    for (e = 0; e < n; e++) { r27[e] += a1 * b16[e]; }
    for (e = 0; e < n; e++) { r29[e] += a1 * b17[e]; }
    for (e = 0; e < n; e++) { r30[e] += a1 * b18[e]; }
    for (e = 0; e < n; e++) { r32[e] += a1 * b19[e]; }
    for (e = 0; e < n; e++) { r21[e] += a2 * b10[e]; }
    for (e = 0; e < n; e++) { r22[e] += a2 * b11[e]; }
    for (e = 0; e < n; e++) { r23[e] += a2 * b12[e]; }
    for (e = 0; e < n; e++) { r24[e] += a2 * b13[e]; }
    for (e = 0; e < n; e++) { r26[e] += a2 * b14[e]; }
    for (e = 0; e < n; e++) { r27[e] += a2 * b15[e]; }
    for (e = 0; e < n; e++) { r28[e] += a2 * b16[e]; }
    for (e = 0; e < n; e++) { r30[e] += a2 * b17[e]; }
    for (e = 0; e < n; e++) { r31[e] += a2 * b18[e]; }
    for (e = 0; e < n; e++) { r33[e] += a2 * b19[e]; }
    for (e = 0; e < n; e++) { r25[e] += a3 * b10[e]; }
    for (e = 0; e < n; e++) { r26[e] += a3 * b11[e]; }
    for (e = 0; e < n; e++) { r27[e] += a3 * b12[e]; }
    for (e = 0; e < n; e++) { r28[e] += a3 * b13[e]; }
    for (e = 0; e < n; e++) { r29[e] += a3 * b14[e]; }
    for (e = 0; e < n; e++) { r30[e] += a3 * b15[e]; }
    for (e = 0; e < n; e++) { r31[e] += a3 * b16[e]; }
    for (e = 0; e < n; e++) { r32[e] += a3 * b17[e]; }
    for (e = 0; e < n; e++) { r33[e] += a3 * b18[e]; }
    for (e = 0; e < n; e++) { r34[e] += a3 * b19[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a4 * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5 * b0[e]; }
    for (e = 0; e < n; e++) { r6[e] += a6 * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7 * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8 * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9 * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a4 * b1[e]; }
    for (e = 0; e < n; e++) { r11[e] += a4 * b2[e]; }
    for (e = 0; e < n; e++) { r14[e] += a4 * b3[e]; }
    for (e = 0; e < n; e++) { r11[e] += a5 * b1[e]; }
    for (e = 0; e < n; e++) { r12[e] += a5 * b2[e]; }
    for (e = 0; e < n; e++) { r15[e] += a5 * b3[e]; }
    for (e = 0; e < n; e++) { r12[e] += a6 * b1[e]; }
    for (e = 0; e < n; e++) { r13[e] += a6 * b2[e]; }
    for (e = 0; e < n; e++) { r16[e] += a6 * b3[e]; }
    for (e = 0; e < n; e++) { r14[e] += a7 * b1[e]; }
    for (e = 0; e < n; e++) { r15[e] += a7 * b2[e]; }
    for (e = 0; e < n; e++) { r17[e] += a7 * b3[e]; }
    for (e = 0; e < n; e++) { r15[e] += a8 * b1[e]; }
    for (e = 0; e < n; e++) { r16[e] += a8 * b2[e]; }
    for (e = 0; e < n; e++) { r18[e] += a8 * b3[e]; }
    for (e = 0; e < n; e++) { r17[e] += a9 * b1[e]; }
    for (e = 0; e < n; e++) { r18[e] += a9 * b2[e]; }
    for (e = 0; e < n; e++) { r19[e] += a9 * b3[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a4 * b4[e]; }
    for (e = 0; e < n; e++) { r21[e] += a4 * b5[e]; }
    for (e = 0; e < n; e++) { r22[e] += a4 * b6[e]; }
    for (e = 0; e < n; e++) { r25[e] += a4 * b7[e]; }
    for (e = 0; e < n; e++) { r26[e] += a4 * b8[e]; }
    for (e = 0; e < n; e++) { r29[e] += a4 * b9[e]; }
    for (e = 0; e < n; e++) { r21[e] += a5 * b4[e]; }
    for (e = 0; e < n; e++) { r22[e] += a5 * b5[e]; }
    for (e = 0; e < n; e++) { r23[e] += a5 * b6[e]; }
    for (e = 0; e < n; e++) { r26[e] += a5 * b7[e]; }
    for (e = 0; e < n; e++) { r27[e] += a5 * b8[e]; }
    for (e = 0; e < n; e++) { r30[e] += a5 * b9[e]; }
    for (e = 0; e < n; e++) { r22[e] += a6 * b4[e]; }
    for (e = 0; e < n; e++) { r23[e] += a6 * b5[e]; }
    for (e = 0; e < n; e++) { r24[e] += a6 * b6[e]; }
    for (e = 0; e < n; e++) { r27[e] += a6 * b7[e]; }
    for (e = 0; e < n; e++) { r28[e] += a6 * b8[e]; }
    for (e = 0; e < n; e++) { r31[e] += a6 * b9[e]; }
    for (e = 0; e < n; e++) { r25[e] += a7 * b4[e]; }
    for (e = 0; e < n; e++) { r26[e] += a7 * b5[e]; }
    for (e = 0; e < n; e++) { r27[e] += a7 * b6[e]; }
    for (e = 0; e < n; e++) { r29[e] += a7 * b7[e]; }
    for (e = 0; e < n; e++) { r30[e] += a7 * b8[e]; }
    for (e = 0; e < n; e++) { r32[e] += a7 * b9[e]; }
    for (e = 0; e < n; e++) { r26[e] += a8 * b4[e]; }
    for (e = 0; e < n; e++) { r27[e] += a8 * b5[e]; }
    for (e = 0; e < n; e++) { r28[e] += a8 * b6[e]; }
    for (e = 0; e < n; e++) { r30[e] += a8 * b7[e]; }
    for (e = 0; e < n; e++) { r31[e] += a8 * b8[e]; }
    for (e = 0; e < n; e++) { r33[e] += a8 * b9[e]; }
    for (e = 0; e < n; e++) { r29[e] += a9 * b4[e]; }
    for (e = 0; e < n; e++) { r30[e] += a9 * b5[e]; }
    for (e = 0; e < n; e++) { r31[e] += a9 * b6[e]; }
    for (e = 0; e < n; e++) { r32[e] += a9 * b7[e]; }
    for (e = 0; e < n; e++) { r33[e] += a9 * b8[e]; }
    for (e = 0; e < n; e++) { r34[e] += a9 * b9[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a10 * b0[e]; }
    for (e = 0; e < n; e++) { r11[e] += a11 * b0[e]; }
    for (e = 0; e < n; e++) { r12[e] += a12 * b0[e]; }
    for (e = 0; e < n; e++) { r13[e] += a13 * b0[e]; }
    for (e = 0; e < n; e++) { r14[e] += a14 * b0[e]; }
    for (e = 0; e < n; e++) { r15[e] += a15 * b0[e]; }
    for (e = 0; e < n; e++) { r16[e] += a16 * b0[e]; }
    for (e = 0; e < n; e++) { r17[e] += a17 * b0[e]; }
    for (e = 0; e < n; e++) { r18[e] += a18 * b0[e]; }
    for (e = 0; e < n; e++) { r19[e] += a19 * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a10 * b1[e]; }
    for (e = 0; e < n; e++) { r21[e] += a10 * b2[e]; }
    for (e = 0; e < n; e++) { r25[e] += a10 * b3[e]; }
    for (e = 0; e < n; e++) { r21[e] += a11 * b1[e]; }
    for (e = 0; e < n; e++) { r22[e] += a11 * b2[e]; }
    for (e = 0; e < n; e++) { r26[e] += a11 * b3[e]; }
    for (e = 0; e < n; e++) { r22[e] += a12 * b1[e]; }
    for (e = 0; e < n; e++) { r23[e] += a12 * b2[e]; }
    for (e = 0; e < n; e++) { r27[e] += a12 * b3[e]; }
    for (e = 0; e < n; e++) { r23[e] += a13 * b1[e]; }
    for (e = 0; e < n; e++) { r24[e] += a13 * b2[e]; }
    for (e = 0; e < n; e++) { r28[e] += a13 * b3[e]; }
    for (e = 0; e < n; e++) { r25[e] += a14 * b1[e]; }
    for (e = 0; e < n; e++) { r26[e] += a14 * b2[e]; }
    for (e = 0; e < n; e++) { r29[e] += a14 * b3[e]; }
    for (e = 0; e < n; e++) { r26[e] += a15 * b1[e]; }
    for (e = 0; e < n; e++) { r27[e] += a15 * b2[e]; }
    for (e = 0; e < n; e++) { r30[e] += a15 * b3[e]; }
    for (e = 0; e < n; e++) { r27[e] += a16 * b1[e]; }
    for (e = 0; e < n; e++) { r28[e] += a16 * b2[e]; }
    for (e = 0; e < n; e++) { r31[e] += a16 * b3[e]; }
    for (e = 0; e < n; e++) { r29[e] += a17 * b1[e]; }
    for (e = 0; e < n; e++) { r30[e] += a17 * b2[e]; }
    for (e = 0; e < n; e++) { r32[e] += a17 * b3[e]; }
    for (e = 0; e < n; e++) { r30[e] += a18 * b1[e]; }
    for (e = 0; e < n; e++) { r31[e] += a18 * b2[e]; }
    for (e = 0; e < n; e++) { r33[e] += a18 * b3[e]; }
    for (e = 0; e < n; e++) { r32[e] += a19 * b1[e]; }
    for (e = 0; e < n; e++) { r33[e] += a19 * b2[e]; }
    for (e = 0; e < n; e++) { r34[e] += a19 * b3[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a20 * b0[e]; }
    for (e = 0; e < n; e++) { r21[e] += a21 * b0[e]; }
    for (e = 0; e < n; e++) { r22[e] += a22 * b0[e]; }
    for (e = 0; e < n; e++) { r23[e] += a23 * b0[e]; }
    for (e = 0; e < n; e++) { r24[e] += a24 * b0[e]; }
    for (e = 0; e < n; e++) { r25[e] += a25 * b0[e]; }
    for (e = 0; e < n; e++) { r26[e] += a26 * b0[e]; }
    for (e = 0; e < n; e++) { r27[e] += a27 * b0[e]; }
    for (e = 0; e < n; e++) { r28[e] += a28 * b0[e]; }
    for (e = 0; e < n; e++) { r29[e] += a29 * b0[e]; }
    for (e = 0; e < n; e++) { r30[e] += a30 * b0[e]; }
    for (e = 0; e < n; e++) { r31[e] += a31 * b0[e]; }
    for (e = 0; e < n; e++) { r32[e] += a32 * b0[e]; }
    for (e = 0; e < n; e++) { r33[e] += a33 * b0[e]; }
    for (e = 0; e < n; e++) { r34[e] += a34 * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n4_kernel_mul_acc_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
    const coeff_t a31 = a[31];
    const coeff_t a32 = a[32];
    const coeff_t a33 = a[33];
    const coeff_t a34 = a[34];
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
    const coeff_t* b31 = B + 31 * sb;
    const coeff_t* b32 = B + 32 * sb;
    const coeff_t* b33 = B + 33 * sb;
    const coeff_t* b34 = B + 34 * sb;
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
    coeff_t* r31 = R + 31 * sr;
    coeff_t* r32 = R + 32 * sr;
    coeff_t* r33 = R + 33 * sr;
    coeff_t* r34 = R + 34 * sr;

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] += a0 * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a0 * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] += a0 * b2[e]; }
    for (e = 0; e < n; e++) { r3[e] += a0 * b3[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a0 * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] += a0 * b5[e]; }
    for (e = 0; e < n; e++) { r6[e] += a0 * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] += a0 * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] += a0 * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] += a0 * b9[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a0 * b10[e]; }
    for (e = 0; e < n; e++) { r11[e] += a0 * b11[e]; }
    for (e = 0; e < n; e++) { r12[e] += a0 * b12[e]; }
    for (e = 0; e < n; e++) { r13[e] += a0 * b13[e]; }
    for (e = 0; e < n; e++) { r14[e] += a0 * b14[e]; }
    for (e = 0; e < n; e++) { r15[e] += a0 * b15[e]; }
    for (e = 0; e < n; e++) { r16[e] += a0 * b16[e]; }
    for (e = 0; e < n; e++) { r17[e] += a0 * b17[e]; }
    for (e = 0; e < n; e++) { r18[e] += a0 * b18[e]; }
    for (e = 0; e < n; e++) { r19[e] += a0 * b19[e]; }

    // Order 0 x order 4 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a0 * b20[e]; }
    for (e = 0; e < n; e++) { r21[e] += a0 * b21[e]; }
    for (e = 0; e < n; e++) { r22[e] += a0 * b22[e]; }
    for (e = 0; e < n; e++) { r23[e] += a0 * b23[e]; }
    for (e = 0; e < n; e++) { r24[e] += a0 * b24[e]; }
    for (e = 0; e < n; e++) { r25[e] += a0 * b25[e]; }
    for (e = 0; e < n; e++) { r26[e] += a0 * b26[e]; }
    for (e = 0; e < n; e++) { r27[e] += a0 * b27[e]; }
    for (e = 0; e < n; e++) { r28[e] += a0 * b28[e]; }
    for (e = 0; e < n; e++) { r29[e] += a0 * b29[e]; }
    for (e = 0; e < n; e++) { r30[e] += a0 * b30[e]; }
    for (e = 0; e < n; e++) { r31[e] += a0 * b31[e]; }
    for (e = 0; e < n; e++) { r32[e] += a0 * b32[e]; }
    for (e = 0; e < n; e++) { r33[e] += a0 * b33[e]; }
    for (e = 0; e < n; e++) { r34[e] += a0 * b34[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1 * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2 * b0[e]; }
    for (e = 0; e < n; e++) { r3[e] += a3 * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a1 * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a1 * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1 * b3[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2 * b1[e]; }
    for (e = 0; e < n; e++) { r6[e] += a2 * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2 * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3 * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a3 * b2[e]; }
    for (e = 0; e < n; e++) { r9[e] += a3 * b3[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a1 * b4[e]; }
    for (e = 0; e < n; e++) { r11[e] += a1 * b5[e]; }
    for (e = 0; e < n; e++) { r12[e] += a1 * b6[e]; }
    for (e = 0; e < n; e++) { r14[e] += a1 * b7[e]; }
    for (e = 0; e < n; e++) { r15[e] += a1 * b8[e]; }
    for (e = 0; e < n; e++) { r17[e] += a1 * b9[e]; }
    for (e = 0; e < n; e++) { r11[e] += a2 * b4[e]; }
    for (e = 0; e < n; e++) { r12[e] += a2 * b5[e]; }
    for (e = 0; e < n; e++) { r13[e] += a2 * b6[e]; }
    for (e = 0; e < n; e++) { r15[e] += a2 * b7[e]; }
    for (e = 0; e < n; e++) { r16[e] += a2 * b8[e]; }
    for (e = 0; e < n; e++) { r18[e] += a2 * b9[e]; }
    for (e = 0; e < n; e++) { r14[e] += a3 * b4[e]; }
    for (e = 0; e < n; e++) { r15[e] += a3 * b5[e]; }
    for (e = 0; e < n; e++) { r16[e] += a3 * b6[e]; }
    for (e = 0; e < n; e++) { r17[e] += a3 * b7[e]; }
    for (e = 0; e < n; e++) { r18[e] += a3 * b8[e]; }
    for (e = 0; e < n; e++) { r19[e] += a3 * b9[e]; }

    // Order 1 x order 3 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a1 * b10[e]; }
    for (e = 0; e < n; e++) { r21[e] += a1 * b11[e]; }
    for (e = 0; e < n; e++) { r22[e] += a1 * b12[e]; }
    for (e = 0; e < n; e++) { r23[e] += a1 * b13[e]; }
    for (e = 0; e < n; e++) { r25[e] += a1 * b14[e]; }
    for (e = 0; e < n; e++) { r26[e] += a1 * b15[e]; }
    for (e = 0; e < n; e++) { r27[e] += a1 * b16[e]; }
    for (e = 0; e < n; e++) { r29[e] += a1 * b17[e]; }
    for (e = 0; e < n; e++) { r30[e] += a1 * b18[e]; }
    for (e = 0; e < n; e++) { r32[e] += a1 * b19[e]; }
    for (e = 0; e < n; e++) { r21[e] += a2 * b10[e]; }
    for (e = 0; e < n; e++) { r22[e] += a2 * b11[e]; }
    for (e = 0; e < n; e++) { r23[e] += a2 * b12[e]; }
    for (e = 0; e < n; e++) { r24[e] += a2 * b13[e]; }
    for (e = 0; e < n; e++) { r26[e] += a2 * b14[e]; }
    for (e = 0; e < n; e++) { r27[e] += a2 * b15[e]; }
    for (e = 0; e < n; e++) { r28[e] += a2 * b16[e]; }
    for (e = 0; e < n; e++) { r30[e] += a2 * b17[e]; }
    for (e = 0; e < n; e++) { r31[e] += a2 * b18[e]; }
    for (e = 0; e < n; e++) { r33[e] += a2 * b19[e]; }
    for (e = 0; e < n; e++) { r25[e] += a3 * b10[e]; }
    for (e = 0; e < n; e++) { r26[e] += a3 * b11[e]; }
    for (e = 0; e < n; e++) { r27[e] += a3 * b12[e]; }
    for (e = 0; e < n; e++) { r28[e] += a3 * b13[e]; }
    for (e = 0; e < n; e++) { r29[e] += a3 * b14[e]; }
    for (e = 0; e < n; e++) { r30[e] += a3 * b15[e]; }
    for (e = 0; e < n; e++) { r31[e] += a3 * b16[e]; }
    for (e = 0; e < n; e++) { r32[e] += a3 * b17[e]; }
    for (e = 0; e < n; e++) { r33[e] += a3 * b18[e]; }
    for (e = 0; e < n; e++) { r34[e] += a3 * b19[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r4[e] += a4 * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5 * b0[e]; }
    for (e = 0; e < n; e++) { r6[e] += a6 * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7 * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8 * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9 * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a4 * b1[e]; }
    for (e = 0; e < n; e++) { r11[e] += a4 * b2[e]; }
    for (e = 0; e < n; e++) { r14[e] += a4 * b3[e]; }
    for (e = 0; e < n; e++) { r11[e] += a5 * b1[e]; }
    for (e = 0; e < n; e++) { r12[e] += a5 * b2[e]; }
    for (e = 0; e < n; e++) { r15[e] += a5 * b3[e]; }
    for (e = 0; e < n; e++) { r12[e] += a6 * b1[e]; }
    for (e = 0; e < n; e++) { r13[e] += a6 * b2[e]; }
    for (e = 0; e < n; e++) { r16[e] += a6 * b3[e]; }
    for (e = 0; e < n; e++) { r14[e] += a7 * b1[e]; }
    for (e = 0; e < n; e++) { r15[e] += a7 * b2[e]; }
    for (e = 0; e < n; e++) { r17[e] += a7 * b3[e]; }
    for (e = 0; e < n; e++) { r15[e] += a8 * b1[e]; }
    for (e = 0; e < n; e++) { r16[e] += a8 * b2[e]; }
    for (e = 0; e < n; e++) { r18[e] += a8 * b3[e]; }
    for (e = 0; e < n; e++) { r17[e] += a9 * b1[e]; }
    for (e = 0; e < n; e++) { r18[e] += a9 * b2[e]; }
    for (e = 0; e < n; e++) { r19[e] += a9 * b3[e]; }

    // Order 2 x order 2 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a4 * b4[e]; }
    for (e = 0; e < n; e++) { r21[e] += a4 * b5[e]; }
    for (e = 0; e < n; e++) { r22[e] += a4 * b6[e]; }
    for (e = 0; e < n; e++) { r25[e] += a4 * b7[e]; }
    for (e = 0; e < n; e++) { r26[e] += a4 * b8[e]; }
    for (e = 0; e < n; e++) { r29[e] += a4 * b9[e]; }
    for (e = 0; e < n; e++) { r21[e] += a5 * b4[e]; }
    for (e = 0; e < n; e++) { r22[e] += a5 * b5[e]; }
    for (e = 0; e < n; e++) { r23[e] += a5 * b6[e]; }
    for (e = 0; e < n; e++) { r26[e] += a5 * b7[e]; }
    for (e = 0; e < n; e++) { r27[e] += a5 * b8[e]; }
    for (e = 0; e < n; e++) { r30[e] += a5 * b9[e]; }
    for (e = 0; e < n; e++) { r22[e] += a6 * b4[e]; }
    for (e = 0; e < n; e++) { r23[e] += a6 * b5[e]; }
    for (e = 0; e < n; e++) { r24[e] += a6 * b6[e]; }
    for (e = 0; e < n; e++) { r27[e] += a6 * b7[e]; }
    for (e = 0; e < n; e++) { r28[e] += a6 * b8[e]; }
    for (e = 0; e < n; e++) { r31[e] += a6 * b9[e]; }
    for (e = 0; e < n; e++) { r25[e] += a7 * b4[e]; }
    for (e = 0; e < n; e++) { r26[e] += a7 * b5[e]; }
    for (e = 0; e < n; e++) { r27[e] += a7 * b6[e]; }
    for (e = 0; e < n; e++) { r29[e] += a7 * b7[e]; }
    for (e = 0; e < n; e++) { r30[e] += a7 * b8[e]; }
    for (e = 0; e < n; e++) { r32[e] += a7 * b9[e]; }
    for (e = 0; e < n; e++) { r26[e] += a8 * b4[e]; }
    for (e = 0; e < n; e++) { r27[e] += a8 * b5[e]; }
    for (e = 0; e < n; e++) { r28[e] += a8 * b6[e]; }
    for (e = 0; e < n; e++) { r30[e] += a8 * b7[e]; }
    for (e = 0; e < n; e++) { r31[e] += a8 * b8[e]; }
    for (e = 0; e < n; e++) { r33[e] += a8 * b9[e]; }
    for (e = 0; e < n; e++) { r29[e] += a9 * b4[e]; }
    for (e = 0; e < n; e++) { r30[e] += a9 * b5[e]; }
    for (e = 0; e < n; e++) { r31[e] += a9 * b6[e]; }
    for (e = 0; e < n; e++) { r32[e] += a9 * b7[e]; }
    for (e = 0; e < n; e++) { r33[e] += a9 * b8[e]; }
    for (e = 0; e < n; e++) { r34[e] += a9 * b9[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r10[e] += a10 * b0[e]; }
    for (e = 0; e < n; e++) { r11[e] += a11 * b0[e]; }
    for (e = 0; e < n; e++) { r12[e] += a12 * b0[e]; }
    for (e = 0; e < n; e++) { r13[e] += a13 * b0[e]; }
    for (e = 0; e < n; e++) { r14[e] += a14 * b0[e]; }
    for (e = 0; e < n; e++) { r15[e] += a15 * b0[e]; }
    for (e = 0; e < n; e++) { r16[e] += a16 * b0[e]; }
    for (e = 0; e < n; e++) { r17[e] += a17 * b0[e]; }
    for (e = 0; e < n; e++) { r18[e] += a18 * b0[e]; }
    for (e = 0; e < n; e++) { r19[e] += a19 * b0[e]; }

    // Order 3 x order 1 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a10 * b1[e]; }
    for (e = 0; e < n; e++) { r21[e] += a10 * b2[e]; }
    for (e = 0; e < n; e++) { r25[e] += a10 * b3[e]; }
    for (e = 0; e < n; e++) { r21[e] += a11 * b1[e]; }
    for (e = 0; e < n; e++) { r22[e] += a11 * b2[e]; }
    for (e = 0; e < n; e++) { r26[e] += a11 * b3[e]; }
    for (e = 0; e < n; e++) { r22[e] += a12 * b1[e]; }
    for (e = 0; e < n; e++) { r23[e] += a12 * b2[e]; }
    for (e = 0; e < n; e++) { r27[e] += a12 * b3[e]; }
    for (e = 0; e < n; e++) { r23[e] += a13 * b1[e]; }
    for (e = 0; e < n; e++) { r24[e] += a13 * b2[e]; }
    for (e = 0; e < n; e++) { r28[e] += a13 * b3[e]; }
    for (e = 0; e < n; e++) { r25[e] += a14 * b1[e]; }
    for (e = 0; e < n; e++) { r26[e] += a14 * b2[e]; }
    for (e = 0; e < n; e++) { r29[e] += a14 * b3[e]; }
    for (e = 0; e < n; e++) { r26[e] += a15 * b1[e]; }
    for (e = 0; e < n; e++) { r27[e] += a15 * b2[e]; }
    for (e = 0; e < n; e++) { r30[e] += a15 * b3[e]; }
    for (e = 0; e < n; e++) { r27[e] += a16 * b1[e]; }
    for (e = 0; e < n; e++) { r28[e] += a16 * b2[e]; }
    for (e = 0; e < n; e++) { r31[e] += a16 * b3[e]; }
    for (e = 0; e < n; e++) { r29[e] += a17 * b1[e]; }
    for (e = 0; e < n; e++) { r30[e] += a17 * b2[e]; }
    for (e = 0; e < n; e++) { r32[e] += a17 * b3[e]; }
    for (e = 0; e < n; e++) { r30[e] += a18 * b1[e]; }
    for (e = 0; e < n; e++) { r31[e] += a18 * b2[e]; }
    for (e = 0; e < n; e++) { r33[e] += a18 * b3[e]; }
    for (e = 0; e < n; e++) { r32[e] += a19 * b1[e]; }
    for (e = 0; e < n; e++) { r33[e] += a19 * b2[e]; }
    for (e = 0; e < n; e++) { r34[e] += a19 * b3[e]; }

    // Order 4 x order 0 -> order 4.
    for (e = 0; e < n; e++) { r20[e] += a20 * b0[e]; }
    for (e = 0; e < n; e++) { r21[e] += a21 * b0[e]; }
    for (e = 0; e < n; e++) { r22[e] += a22 * b0[e]; }
    for (e = 0; e < n; e++) { r23[e] += a23 * b0[e]; }
    for (e = 0; e < n; e++) { r24[e] += a24 * b0[e]; }
    for (e = 0; e < n; e++) { r25[e] += a25 * b0[e]; }
    for (e = 0; e < n; e++) { r26[e] += a26 * b0[e]; }
    for (e = 0; e < n; e++) { r27[e] += a27 * b0[e]; }
    for (e = 0; e < n; e++) { r28[e] += a28 * b0[e]; }
    for (e = 0; e < n; e++) { r29[e] += a29 * b0[e]; }
    for (e = 0; e < n; e++) { r30[e] += a30 * b0[e]; }
    for (e = 0; e < n; e++) { r31[e] += a31 * b0[e]; }
    for (e = 0; e < n; e++) { r32[e] += a32 * b0[e]; }
    for (e = 0; e < n; e++) { r33[e] += a33 * b0[e]; }
    for (e = 0; e < n; e++) { r34[e] += a34 * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------
