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

    int64_t eb, e;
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

    if (n <= 0) { return; }

    // Avoid L1D set-associativity conflicts on large power-of-2 block strides.
    if (n >= 512 && (((sa & 511) == 0) || ((sb & 511) == 0) || ((sr & 511) == 0))) {
        for (eb = 0; eb < n; eb += 128) {
            int64_t end = (n - eb < 128) ? n : eb + 128;
            for (e = eb; e < end; e++) {
                r0[e] = 0.0 + a0[e] * b0[e];
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b1[e];
                acc += a1[e] * b0[e];
                r1[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b2[e];
                acc += a2[e] * b0[e];
                r2[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b3[e];
                acc += a3[e] * b0[e];
                r3[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b4[e];
                acc += a1[e] * b1[e];
                acc += a4[e] * b0[e];
                r4[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b5[e];
                acc += a1[e] * b2[e];
                acc += a2[e] * b1[e];
                acc += a5[e] * b0[e];
                r5[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b6[e];
                acc += a2[e] * b2[e];
                acc += a6[e] * b0[e];
                r6[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b7[e];
                acc += a1[e] * b3[e];
                acc += a3[e] * b1[e];
                acc += a7[e] * b0[e];
                r7[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b8[e];
                acc += a2[e] * b3[e];
                acc += a3[e] * b2[e];
                acc += a8[e] * b0[e];
                r8[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b9[e];
                acc += a3[e] * b3[e];
                acc += a9[e] * b0[e];
                r9[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b10[e];
                acc += a1[e] * b4[e];
                acc += a4[e] * b1[e];
                acc += a10[e] * b0[e];
                r10[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b11[e];
                acc += a1[e] * b5[e];
                acc += a2[e] * b4[e];
                acc += a4[e] * b2[e];
                acc += a5[e] * b1[e];
                acc += a11[e] * b0[e];
                r11[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b12[e];
                acc += a1[e] * b6[e];
                acc += a2[e] * b5[e];
                acc += a5[e] * b2[e];
                acc += a6[e] * b1[e];
                acc += a12[e] * b0[e];
                r12[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b13[e];
                acc += a2[e] * b6[e];
                acc += a6[e] * b2[e];
                acc += a13[e] * b0[e];
                r13[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b14[e];
                acc += a1[e] * b7[e];
                acc += a3[e] * b4[e];
                acc += a4[e] * b3[e];
                acc += a7[e] * b1[e];
                acc += a14[e] * b0[e];
                r14[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b15[e];
                acc += a1[e] * b8[e];
                acc += a2[e] * b7[e];
                acc += a3[e] * b5[e];
                acc += a5[e] * b3[e];
                acc += a7[e] * b2[e];
                acc += a8[e] * b1[e];
                acc += a15[e] * b0[e];
                r15[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b16[e];
                acc += a2[e] * b8[e];
                acc += a3[e] * b6[e];
                acc += a6[e] * b3[e];
                acc += a8[e] * b2[e];
                acc += a16[e] * b0[e];
                r16[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b17[e];
                acc += a1[e] * b9[e];
                acc += a3[e] * b7[e];
                acc += a7[e] * b3[e];
                acc += a9[e] * b1[e];
                acc += a17[e] * b0[e];
                r17[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b18[e];
                acc += a2[e] * b9[e];
                acc += a3[e] * b8[e];
                acc += a8[e] * b3[e];
                acc += a9[e] * b2[e];
                acc += a18[e] * b0[e];
                r18[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b19[e];
                acc += a3[e] * b9[e];
                acc += a9[e] * b3[e];
                acc += a19[e] * b0[e];
                r19[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b20[e];
                acc += a1[e] * b10[e];
                acc += a4[e] * b4[e];
                acc += a10[e] * b1[e];
                acc += a20[e] * b0[e];
                r20[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b21[e];
                acc += a1[e] * b11[e];
                acc += a2[e] * b10[e];
                acc += a4[e] * b5[e];
                acc += a5[e] * b4[e];
                acc += a10[e] * b2[e];
                acc += a11[e] * b1[e];
                acc += a21[e] * b0[e];
                r21[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b22[e];
                acc += a1[e] * b12[e];
                acc += a2[e] * b11[e];
                acc += a4[e] * b6[e];
                acc += a5[e] * b5[e];
                acc += a6[e] * b4[e];
                acc += a11[e] * b2[e];
                acc += a12[e] * b1[e];
                acc += a22[e] * b0[e];
                r22[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b23[e];
                acc += a1[e] * b13[e];
                acc += a2[e] * b12[e];
                acc += a5[e] * b6[e];
                acc += a6[e] * b5[e];
                acc += a12[e] * b2[e];
                acc += a13[e] * b1[e];
                acc += a23[e] * b0[e];
                r23[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b24[e];
                acc += a2[e] * b13[e];
                acc += a6[e] * b6[e];
                acc += a13[e] * b2[e];
                acc += a24[e] * b0[e];
                r24[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b25[e];
                acc += a1[e] * b14[e];
                acc += a3[e] * b10[e];
                acc += a4[e] * b7[e];
                acc += a7[e] * b4[e];
                acc += a10[e] * b3[e];
                acc += a14[e] * b1[e];
                acc += a25[e] * b0[e];
                r25[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b26[e];
                acc += a1[e] * b15[e];
                acc += a2[e] * b14[e];
                acc += a3[e] * b11[e];
                acc += a4[e] * b8[e];
                acc += a5[e] * b7[e];
                acc += a7[e] * b5[e];
                acc += a8[e] * b4[e];
                acc += a11[e] * b3[e];
                acc += a14[e] * b2[e];
                acc += a15[e] * b1[e];
                acc += a26[e] * b0[e];
                r26[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b27[e];
                acc += a1[e] * b16[e];
                acc += a2[e] * b15[e];
                acc += a3[e] * b12[e];
                acc += a5[e] * b8[e];
                acc += a6[e] * b7[e];
                acc += a7[e] * b6[e];
                acc += a8[e] * b5[e];
                acc += a12[e] * b3[e];
                acc += a15[e] * b2[e];
                acc += a16[e] * b1[e];
                acc += a27[e] * b0[e];
                r27[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b28[e];
                acc += a2[e] * b16[e];
                acc += a3[e] * b13[e];
                acc += a6[e] * b8[e];
                acc += a8[e] * b6[e];
                acc += a13[e] * b3[e];
                acc += a16[e] * b2[e];
                acc += a28[e] * b0[e];
                r28[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b29[e];
                acc += a1[e] * b17[e];
                acc += a3[e] * b14[e];
                acc += a4[e] * b9[e];
                acc += a7[e] * b7[e];
                acc += a9[e] * b4[e];
                acc += a14[e] * b3[e];
                acc += a17[e] * b1[e];
                acc += a29[e] * b0[e];
                r29[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b30[e];
                acc += a1[e] * b18[e];
                acc += a2[e] * b17[e];
                acc += a3[e] * b15[e];
                acc += a5[e] * b9[e];
                acc += a7[e] * b8[e];
                acc += a8[e] * b7[e];
                acc += a9[e] * b5[e];
                acc += a15[e] * b3[e];
                acc += a17[e] * b2[e];
                acc += a18[e] * b1[e];
                acc += a30[e] * b0[e];
                r30[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b31[e];
                acc += a2[e] * b18[e];
                acc += a3[e] * b16[e];
                acc += a6[e] * b9[e];
                acc += a8[e] * b8[e];
                acc += a9[e] * b6[e];
                acc += a16[e] * b3[e];
                acc += a18[e] * b2[e];
                acc += a31[e] * b0[e];
                r31[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b32[e];
                acc += a1[e] * b19[e];
                acc += a3[e] * b17[e];
                acc += a7[e] * b9[e];
                acc += a9[e] * b7[e];
                acc += a17[e] * b3[e];
                acc += a19[e] * b1[e];
                acc += a32[e] * b0[e];
                r32[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b33[e];
                acc += a2[e] * b19[e];
                acc += a3[e] * b18[e];
                acc += a8[e] * b9[e];
                acc += a9[e] * b8[e];
                acc += a18[e] * b3[e];
                acc += a19[e] * b2[e];
                acc += a33[e] * b0[e];
                r33[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0[e] * b34[e];
                acc += a3[e] * b19[e];
                acc += a9[e] * b9[e];
                acc += a19[e] * b3[e];
                acc += a34[e] * b0[e];
                r34[e] = acc;
            }
        }
        return;
    }

    // Balanced multi-output groups inside 128-element tiles.
    for (eb = 0; eb < n; eb += 128) {
        int64_t end = (n - eb < 128) ? n : eb + 128;
        for (e = eb; e < end; e++) {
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
            acc += va3 * vb0;
            r3[e] = acc;
            acc = 0.0 + va0 * vb4;
            acc += va1 * vb1;
            acc += va4 * vb0;
            r4[e] = acc;
            acc = 0.0 + va0 * vb5;
            acc += va1 * vb2;
            acc += va2 * vb1;
            acc += va5 * vb0;
            r5[e] = acc;
            acc = 0.0 + va0 * b6[e];
            acc += va2 * vb2;
            acc += a6[e] * vb0;
            r6[e] = acc;
            acc = 0.0 + va0 * b7[e];
            acc += va1 * vb3;
            acc += va3 * vb1;
            acc += a7[e] * vb0;
            r7[e] = acc;
            acc = 0.0 + va0 * b8[e];
            acc += va2 * vb3;
            acc += va3 * vb2;
            acc += a8[e] * vb0;
            r8[e] = acc;
            acc = 0.0 + va0 * b9[e];
            acc += va3 * vb3;
            acc += a9[e] * vb0;
            r9[e] = acc;
            acc = 0.0 + va0 * b10[e];
            acc += va1 * vb4;
            acc += va4 * vb1;
            acc += a10[e] * vb0;
            r10[e] = acc;
            acc = 0.0 + va0 * b11[e];
            acc += va1 * vb5;
            acc += va2 * vb4;
            acc += va4 * vb2;
            acc += va5 * vb1;
            acc += a11[e] * vb0;
            r11[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t va0 = a0[e];
            const coeff_t va1 = a1[e];
            const coeff_t va2 = a2[e];
            const coeff_t va3 = a3[e];
            const coeff_t va4 = a4[e];
            const coeff_t va5 = a5[e];
            const coeff_t va6 = a6[e];
            const coeff_t va7 = a7[e];
            const coeff_t va8 = a8[e];
            const coeff_t va9 = a9[e];
            const coeff_t va10 = a10[e];
            const coeff_t va11 = a11[e];
            const coeff_t va12 = a12[e];
            const coeff_t va13 = a13[e];
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb10 = b10[e];
            const coeff_t vb11 = b11[e];
            const coeff_t vb12 = b12[e];
            const coeff_t vb13 = b13[e];
            acc = 0.0 + va0 * vb12;
            acc += va1 * vb6;
            acc += va2 * vb5;
            acc += va5 * vb2;
            acc += va6 * vb1;
            acc += va12 * vb0;
            r12[e] = acc;
            acc = 0.0 + va0 * vb13;
            acc += va2 * vb6;
            acc += va6 * vb2;
            acc += va13 * vb0;
            r13[e] = acc;
            acc = 0.0 + va0 * b14[e];
            acc += va1 * vb7;
            acc += va3 * vb4;
            acc += va4 * vb3;
            acc += va7 * vb1;
            acc += a14[e] * vb0;
            r14[e] = acc;
            acc = 0.0 + va0 * b15[e];
            acc += va1 * vb8;
            acc += va2 * vb7;
            acc += va3 * vb5;
            acc += va5 * vb3;
            acc += va7 * vb2;
            acc += va8 * vb1;
            acc += a15[e] * vb0;
            r15[e] = acc;
            acc = 0.0 + va0 * b16[e];
            acc += va2 * vb8;
            acc += va3 * vb6;
            acc += va6 * vb3;
            acc += va8 * vb2;
            acc += a16[e] * vb0;
            r16[e] = acc;
            acc = 0.0 + va0 * b17[e];
            acc += va1 * vb9;
            acc += va3 * vb7;
            acc += va7 * vb3;
            acc += va9 * vb1;
            acc += a17[e] * vb0;
            r17[e] = acc;
            acc = 0.0 + va0 * b18[e];
            acc += va2 * vb9;
            acc += va3 * vb8;
            acc += va8 * vb3;
            acc += va9 * vb2;
            acc += a18[e] * vb0;
            r18[e] = acc;
            acc = 0.0 + va0 * b19[e];
            acc += va3 * vb9;
            acc += va9 * vb3;
            acc += a19[e] * vb0;
            r19[e] = acc;
            acc = 0.0 + va0 * b20[e];
            acc += va1 * vb10;
            acc += va4 * vb4;
            acc += va10 * vb1;
            acc += a20[e] * vb0;
            r20[e] = acc;
            acc = 0.0 + va0 * b21[e];
            acc += va1 * vb11;
            acc += va2 * vb10;
            acc += va4 * vb5;
            acc += va5 * vb4;
            acc += va10 * vb2;
            acc += va11 * vb1;
            acc += a21[e] * vb0;
            r21[e] = acc;
            acc = 0.0 + va0 * b22[e];
            acc += va1 * vb12;
            acc += va2 * vb11;
            acc += va4 * vb6;
            acc += va5 * vb5;
            acc += va6 * vb4;
            acc += va11 * vb2;
            acc += va12 * vb1;
            acc += a22[e] * vb0;
            r22[e] = acc;
            acc = 0.0 + va0 * b23[e];
            acc += va1 * vb13;
            acc += va2 * vb12;
            acc += va5 * vb6;
            acc += va6 * vb5;
            acc += va12 * vb2;
            acc += va13 * vb1;
            acc += a23[e] * vb0;
            r23[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t va0 = a0[e];
            const coeff_t va1 = a1[e];
            const coeff_t va2 = a2[e];
            const coeff_t va3 = a3[e];
            const coeff_t va4 = a4[e];
            const coeff_t va5 = a5[e];
            const coeff_t va6 = a6[e];
            const coeff_t va7 = a7[e];
            const coeff_t va8 = a8[e];
            const coeff_t va9 = a9[e];
            const coeff_t va13 = a13[e];
            const coeff_t va14 = a14[e];
            const coeff_t va15 = a15[e];
            const coeff_t va16 = a16[e];
            const coeff_t va17 = a17[e];
            const coeff_t va18 = a18[e];
            const coeff_t va19 = a19[e];
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb13 = b13[e];
            const coeff_t vb14 = b14[e];
            const coeff_t vb15 = b15[e];
            const coeff_t vb16 = b16[e];
            const coeff_t vb17 = b17[e];
            const coeff_t vb18 = b18[e];
            const coeff_t vb19 = b19[e];
            acc = 0.0 + va0 * b24[e];
            acc += va2 * vb13;
            acc += va6 * vb6;
            acc += va13 * vb2;
            acc += a24[e] * vb0;
            r24[e] = acc;
            acc = 0.0 + va0 * b25[e];
            acc += va1 * vb14;
            acc += va3 * b10[e];
            acc += va4 * vb7;
            acc += va7 * vb4;
            acc += a10[e] * vb3;
            acc += va14 * vb1;
            acc += a25[e] * vb0;
            r25[e] = acc;
            acc = 0.0 + va0 * b26[e];
            acc += va1 * vb15;
            acc += va2 * vb14;
            acc += va3 * b11[e];
            acc += va4 * vb8;
            acc += va5 * vb7;
            acc += va7 * vb5;
            acc += va8 * vb4;
            acc += a11[e] * vb3;
            acc += va14 * vb2;
            acc += va15 * vb1;
            acc += a26[e] * vb0;
            r26[e] = acc;
            acc = 0.0 + va0 * b27[e];
            acc += va1 * vb16;
            acc += va2 * vb15;
            acc += va3 * b12[e];
            acc += va5 * vb8;
            acc += va6 * vb7;
            acc += va7 * vb6;
            acc += va8 * vb5;
            acc += a12[e] * vb3;
            acc += va15 * vb2;
            acc += va16 * vb1;
            acc += a27[e] * vb0;
            r27[e] = acc;
            acc = 0.0 + va0 * b28[e];
            acc += va2 * vb16;
            acc += va3 * vb13;
            acc += va6 * vb8;
            acc += va8 * vb6;
            acc += va13 * vb3;
            acc += va16 * vb2;
            acc += a28[e] * vb0;
            r28[e] = acc;
            acc = 0.0 + va0 * b29[e];
            acc += va1 * vb17;
            acc += va3 * vb14;
            acc += va4 * vb9;
            acc += va7 * vb7;
            acc += va9 * vb4;
            acc += va14 * vb3;
            acc += va17 * vb1;
            acc += a29[e] * vb0;
            r29[e] = acc;
            acc = 0.0 + va0 * b30[e];
            acc += va1 * vb18;
            acc += va2 * vb17;
            acc += va3 * vb15;
            acc += va5 * vb9;
            acc += va7 * vb8;
            acc += va8 * vb7;
            acc += va9 * vb5;
            acc += va15 * vb3;
            acc += va17 * vb2;
            acc += va18 * vb1;
            acc += a30[e] * vb0;
            r30[e] = acc;
            acc = 0.0 + va0 * b31[e];
            acc += va2 * vb18;
            acc += va3 * vb16;
            acc += va6 * vb9;
            acc += va8 * vb8;
            acc += va9 * vb6;
            acc += va16 * vb3;
            acc += va18 * vb2;
            acc += a31[e] * vb0;
            r31[e] = acc;
            acc = 0.0 + va0 * b32[e];
            acc += va1 * vb19;
            acc += va3 * vb17;
            acc += va7 * vb9;
            acc += va9 * vb7;
            acc += va17 * vb3;
            acc += va19 * vb1;
            acc += a32[e] * vb0;
            r32[e] = acc;
            acc = 0.0 + va0 * b33[e];
            acc += va2 * vb19;
            acc += va3 * vb18;
            acc += va8 * vb9;
            acc += va9 * vb8;
            acc += va18 * vb3;
            acc += va19 * vb2;
            acc += a33[e] * vb0;
            r33[e] = acc;
            acc = 0.0 + va0 * b34[e];
            acc += va3 * vb19;
            acc += va9 * vb9;
            acc += va19 * vb3;
            acc += a34[e] * vb0;
            r34[e] = acc;
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n4_kernel_mul_acc(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
                                    int64_t sb, coeff_t* restrict R, int64_t sr, int64_t n){

    int64_t eb, e;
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

    if (n <= 0) { return; }

    // Avoid L1D set-associativity conflicts on large power-of-2 block strides.
    if (n >= 512 && (((sa & 511) == 0) || ((sb & 511) == 0) || ((sr & 511) == 0))) {
        for (eb = 0; eb < n; eb += 128) {
            int64_t end = (n - eb < 128) ? n : eb + 128;
            for (e = eb; e < end; e++) {
                r0[e] += a0[e] * b0[e];
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r1[e];
                acc += a0[e] * b1[e];
                acc += a1[e] * b0[e];
                r1[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r2[e];
                acc += a0[e] * b2[e];
                acc += a2[e] * b0[e];
                r2[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r3[e];
                acc += a0[e] * b3[e];
                acc += a3[e] * b0[e];
                r3[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r4[e];
                acc += a0[e] * b4[e];
                acc += a1[e] * b1[e];
                acc += a4[e] * b0[e];
                r4[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r5[e];
                acc += a0[e] * b5[e];
                acc += a1[e] * b2[e];
                acc += a2[e] * b1[e];
                acc += a5[e] * b0[e];
                r5[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r6[e];
                acc += a0[e] * b6[e];
                acc += a2[e] * b2[e];
                acc += a6[e] * b0[e];
                r6[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r7[e];
                acc += a0[e] * b7[e];
                acc += a1[e] * b3[e];
                acc += a3[e] * b1[e];
                acc += a7[e] * b0[e];
                r7[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r8[e];
                acc += a0[e] * b8[e];
                acc += a2[e] * b3[e];
                acc += a3[e] * b2[e];
                acc += a8[e] * b0[e];
                r8[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r9[e];
                acc += a0[e] * b9[e];
                acc += a3[e] * b3[e];
                acc += a9[e] * b0[e];
                r9[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r10[e];
                acc += a0[e] * b10[e];
                acc += a1[e] * b4[e];
                acc += a4[e] * b1[e];
                acc += a10[e] * b0[e];
                r10[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r11[e];
                acc += a0[e] * b11[e];
                acc += a1[e] * b5[e];
                acc += a2[e] * b4[e];
                acc += a4[e] * b2[e];
                acc += a5[e] * b1[e];
                acc += a11[e] * b0[e];
                r11[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r12[e];
                acc += a0[e] * b12[e];
                acc += a1[e] * b6[e];
                acc += a2[e] * b5[e];
                acc += a5[e] * b2[e];
                acc += a6[e] * b1[e];
                acc += a12[e] * b0[e];
                r12[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r13[e];
                acc += a0[e] * b13[e];
                acc += a2[e] * b6[e];
                acc += a6[e] * b2[e];
                acc += a13[e] * b0[e];
                r13[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r14[e];
                acc += a0[e] * b14[e];
                acc += a1[e] * b7[e];
                acc += a3[e] * b4[e];
                acc += a4[e] * b3[e];
                acc += a7[e] * b1[e];
                acc += a14[e] * b0[e];
                r14[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r15[e];
                acc += a0[e] * b15[e];
                acc += a1[e] * b8[e];
                acc += a2[e] * b7[e];
                acc += a3[e] * b5[e];
                acc += a5[e] * b3[e];
                acc += a7[e] * b2[e];
                acc += a8[e] * b1[e];
                acc += a15[e] * b0[e];
                r15[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r16[e];
                acc += a0[e] * b16[e];
                acc += a2[e] * b8[e];
                acc += a3[e] * b6[e];
                acc += a6[e] * b3[e];
                acc += a8[e] * b2[e];
                acc += a16[e] * b0[e];
                r16[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r17[e];
                acc += a0[e] * b17[e];
                acc += a1[e] * b9[e];
                acc += a3[e] * b7[e];
                acc += a7[e] * b3[e];
                acc += a9[e] * b1[e];
                acc += a17[e] * b0[e];
                r17[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r18[e];
                acc += a0[e] * b18[e];
                acc += a2[e] * b9[e];
                acc += a3[e] * b8[e];
                acc += a8[e] * b3[e];
                acc += a9[e] * b2[e];
                acc += a18[e] * b0[e];
                r18[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r19[e];
                acc += a0[e] * b19[e];
                acc += a3[e] * b9[e];
                acc += a9[e] * b3[e];
                acc += a19[e] * b0[e];
                r19[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r20[e];
                acc += a0[e] * b20[e];
                acc += a1[e] * b10[e];
                acc += a4[e] * b4[e];
                acc += a10[e] * b1[e];
                acc += a20[e] * b0[e];
                r20[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r21[e];
                acc += a0[e] * b21[e];
                acc += a1[e] * b11[e];
                acc += a2[e] * b10[e];
                acc += a4[e] * b5[e];
                acc += a5[e] * b4[e];
                acc += a10[e] * b2[e];
                acc += a11[e] * b1[e];
                acc += a21[e] * b0[e];
                r21[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r22[e];
                acc += a0[e] * b22[e];
                acc += a1[e] * b12[e];
                acc += a2[e] * b11[e];
                acc += a4[e] * b6[e];
                acc += a5[e] * b5[e];
                acc += a6[e] * b4[e];
                acc += a11[e] * b2[e];
                acc += a12[e] * b1[e];
                acc += a22[e] * b0[e];
                r22[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r23[e];
                acc += a0[e] * b23[e];
                acc += a1[e] * b13[e];
                acc += a2[e] * b12[e];
                acc += a5[e] * b6[e];
                acc += a6[e] * b5[e];
                acc += a12[e] * b2[e];
                acc += a13[e] * b1[e];
                acc += a23[e] * b0[e];
                r23[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r24[e];
                acc += a0[e] * b24[e];
                acc += a2[e] * b13[e];
                acc += a6[e] * b6[e];
                acc += a13[e] * b2[e];
                acc += a24[e] * b0[e];
                r24[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r25[e];
                acc += a0[e] * b25[e];
                acc += a1[e] * b14[e];
                acc += a3[e] * b10[e];
                acc += a4[e] * b7[e];
                acc += a7[e] * b4[e];
                acc += a10[e] * b3[e];
                acc += a14[e] * b1[e];
                acc += a25[e] * b0[e];
                r25[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r26[e];
                acc += a0[e] * b26[e];
                acc += a1[e] * b15[e];
                acc += a2[e] * b14[e];
                acc += a3[e] * b11[e];
                acc += a4[e] * b8[e];
                acc += a5[e] * b7[e];
                acc += a7[e] * b5[e];
                acc += a8[e] * b4[e];
                acc += a11[e] * b3[e];
                acc += a14[e] * b2[e];
                acc += a15[e] * b1[e];
                acc += a26[e] * b0[e];
                r26[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r27[e];
                acc += a0[e] * b27[e];
                acc += a1[e] * b16[e];
                acc += a2[e] * b15[e];
                acc += a3[e] * b12[e];
                acc += a5[e] * b8[e];
                acc += a6[e] * b7[e];
                acc += a7[e] * b6[e];
                acc += a8[e] * b5[e];
                acc += a12[e] * b3[e];
                acc += a15[e] * b2[e];
                acc += a16[e] * b1[e];
                acc += a27[e] * b0[e];
                r27[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r28[e];
                acc += a0[e] * b28[e];
                acc += a2[e] * b16[e];
                acc += a3[e] * b13[e];
                acc += a6[e] * b8[e];
                acc += a8[e] * b6[e];
                acc += a13[e] * b3[e];
                acc += a16[e] * b2[e];
                acc += a28[e] * b0[e];
                r28[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r29[e];
                acc += a0[e] * b29[e];
                acc += a1[e] * b17[e];
                acc += a3[e] * b14[e];
                acc += a4[e] * b9[e];
                acc += a7[e] * b7[e];
                acc += a9[e] * b4[e];
                acc += a14[e] * b3[e];
                acc += a17[e] * b1[e];
                acc += a29[e] * b0[e];
                r29[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r30[e];
                acc += a0[e] * b30[e];
                acc += a1[e] * b18[e];
                acc += a2[e] * b17[e];
                acc += a3[e] * b15[e];
                acc += a5[e] * b9[e];
                acc += a7[e] * b8[e];
                acc += a8[e] * b7[e];
                acc += a9[e] * b5[e];
                acc += a15[e] * b3[e];
                acc += a17[e] * b2[e];
                acc += a18[e] * b1[e];
                acc += a30[e] * b0[e];
                r30[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r31[e];
                acc += a0[e] * b31[e];
                acc += a2[e] * b18[e];
                acc += a3[e] * b16[e];
                acc += a6[e] * b9[e];
                acc += a8[e] * b8[e];
                acc += a9[e] * b6[e];
                acc += a16[e] * b3[e];
                acc += a18[e] * b2[e];
                acc += a31[e] * b0[e];
                r31[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r32[e];
                acc += a0[e] * b32[e];
                acc += a1[e] * b19[e];
                acc += a3[e] * b17[e];
                acc += a7[e] * b9[e];
                acc += a9[e] * b7[e];
                acc += a17[e] * b3[e];
                acc += a19[e] * b1[e];
                acc += a32[e] * b0[e];
                r32[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r33[e];
                acc += a0[e] * b33[e];
                acc += a2[e] * b19[e];
                acc += a3[e] * b18[e];
                acc += a8[e] * b9[e];
                acc += a9[e] * b8[e];
                acc += a18[e] * b3[e];
                acc += a19[e] * b2[e];
                acc += a33[e] * b0[e];
                r33[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r34[e];
                acc += a0[e] * b34[e];
                acc += a3[e] * b19[e];
                acc += a9[e] * b9[e];
                acc += a19[e] * b3[e];
                acc += a34[e] * b0[e];
                r34[e] = acc;
            }
        }
        return;
    }

    // Balanced multi-output groups inside 128-element tiles.
    for (eb = 0; eb < n; eb += 128) {
        int64_t end = (n - eb < 128) ? n : eb + 128;
        for (e = eb; e < end; e++) {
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
            acc += va3 * vb0;
            r3[e] = acc;
            acc = r4[e];
            acc += va0 * vb4;
            acc += va1 * vb1;
            acc += va4 * vb0;
            r4[e] = acc;
            acc = r5[e];
            acc += va0 * vb5;
            acc += va1 * vb2;
            acc += va2 * vb1;
            acc += va5 * vb0;
            r5[e] = acc;
            acc = r6[e];
            acc += va0 * b6[e];
            acc += va2 * vb2;
            acc += a6[e] * vb0;
            r6[e] = acc;
            acc = r7[e];
            acc += va0 * b7[e];
            acc += va1 * vb3;
            acc += va3 * vb1;
            acc += a7[e] * vb0;
            r7[e] = acc;
            acc = r8[e];
            acc += va0 * b8[e];
            acc += va2 * vb3;
            acc += va3 * vb2;
            acc += a8[e] * vb0;
            r8[e] = acc;
            acc = r9[e];
            acc += va0 * b9[e];
            acc += va3 * vb3;
            acc += a9[e] * vb0;
            r9[e] = acc;
            acc = r10[e];
            acc += va0 * b10[e];
            acc += va1 * vb4;
            acc += va4 * vb1;
            acc += a10[e] * vb0;
            r10[e] = acc;
            acc = r11[e];
            acc += va0 * b11[e];
            acc += va1 * vb5;
            acc += va2 * vb4;
            acc += va4 * vb2;
            acc += va5 * vb1;
            acc += a11[e] * vb0;
            r11[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t va0 = a0[e];
            const coeff_t va1 = a1[e];
            const coeff_t va2 = a2[e];
            const coeff_t va3 = a3[e];
            const coeff_t va4 = a4[e];
            const coeff_t va5 = a5[e];
            const coeff_t va6 = a6[e];
            const coeff_t va7 = a7[e];
            const coeff_t va8 = a8[e];
            const coeff_t va9 = a9[e];
            const coeff_t va10 = a10[e];
            const coeff_t va11 = a11[e];
            const coeff_t va12 = a12[e];
            const coeff_t va13 = a13[e];
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb10 = b10[e];
            const coeff_t vb11 = b11[e];
            const coeff_t vb12 = b12[e];
            const coeff_t vb13 = b13[e];
            acc = r12[e];
            acc += va0 * vb12;
            acc += va1 * vb6;
            acc += va2 * vb5;
            acc += va5 * vb2;
            acc += va6 * vb1;
            acc += va12 * vb0;
            r12[e] = acc;
            acc = r13[e];
            acc += va0 * vb13;
            acc += va2 * vb6;
            acc += va6 * vb2;
            acc += va13 * vb0;
            r13[e] = acc;
            acc = r14[e];
            acc += va0 * b14[e];
            acc += va1 * vb7;
            acc += va3 * vb4;
            acc += va4 * vb3;
            acc += va7 * vb1;
            acc += a14[e] * vb0;
            r14[e] = acc;
            acc = r15[e];
            acc += va0 * b15[e];
            acc += va1 * vb8;
            acc += va2 * vb7;
            acc += va3 * vb5;
            acc += va5 * vb3;
            acc += va7 * vb2;
            acc += va8 * vb1;
            acc += a15[e] * vb0;
            r15[e] = acc;
            acc = r16[e];
            acc += va0 * b16[e];
            acc += va2 * vb8;
            acc += va3 * vb6;
            acc += va6 * vb3;
            acc += va8 * vb2;
            acc += a16[e] * vb0;
            r16[e] = acc;
            acc = r17[e];
            acc += va0 * b17[e];
            acc += va1 * vb9;
            acc += va3 * vb7;
            acc += va7 * vb3;
            acc += va9 * vb1;
            acc += a17[e] * vb0;
            r17[e] = acc;
            acc = r18[e];
            acc += va0 * b18[e];
            acc += va2 * vb9;
            acc += va3 * vb8;
            acc += va8 * vb3;
            acc += va9 * vb2;
            acc += a18[e] * vb0;
            r18[e] = acc;
            acc = r19[e];
            acc += va0 * b19[e];
            acc += va3 * vb9;
            acc += va9 * vb3;
            acc += a19[e] * vb0;
            r19[e] = acc;
            acc = r20[e];
            acc += va0 * b20[e];
            acc += va1 * vb10;
            acc += va4 * vb4;
            acc += va10 * vb1;
            acc += a20[e] * vb0;
            r20[e] = acc;
            acc = r21[e];
            acc += va0 * b21[e];
            acc += va1 * vb11;
            acc += va2 * vb10;
            acc += va4 * vb5;
            acc += va5 * vb4;
            acc += va10 * vb2;
            acc += va11 * vb1;
            acc += a21[e] * vb0;
            r21[e] = acc;
            acc = r22[e];
            acc += va0 * b22[e];
            acc += va1 * vb12;
            acc += va2 * vb11;
            acc += va4 * vb6;
            acc += va5 * vb5;
            acc += va6 * vb4;
            acc += va11 * vb2;
            acc += va12 * vb1;
            acc += a22[e] * vb0;
            r22[e] = acc;
            acc = r23[e];
            acc += va0 * b23[e];
            acc += va1 * vb13;
            acc += va2 * vb12;
            acc += va5 * vb6;
            acc += va6 * vb5;
            acc += va12 * vb2;
            acc += va13 * vb1;
            acc += a23[e] * vb0;
            r23[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t va0 = a0[e];
            const coeff_t va1 = a1[e];
            const coeff_t va2 = a2[e];
            const coeff_t va3 = a3[e];
            const coeff_t va4 = a4[e];
            const coeff_t va5 = a5[e];
            const coeff_t va6 = a6[e];
            const coeff_t va7 = a7[e];
            const coeff_t va8 = a8[e];
            const coeff_t va9 = a9[e];
            const coeff_t va13 = a13[e];
            const coeff_t va14 = a14[e];
            const coeff_t va15 = a15[e];
            const coeff_t va16 = a16[e];
            const coeff_t va17 = a17[e];
            const coeff_t va18 = a18[e];
            const coeff_t va19 = a19[e];
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb13 = b13[e];
            const coeff_t vb14 = b14[e];
            const coeff_t vb15 = b15[e];
            const coeff_t vb16 = b16[e];
            const coeff_t vb17 = b17[e];
            const coeff_t vb18 = b18[e];
            const coeff_t vb19 = b19[e];
            acc = r24[e];
            acc += va0 * b24[e];
            acc += va2 * vb13;
            acc += va6 * vb6;
            acc += va13 * vb2;
            acc += a24[e] * vb0;
            r24[e] = acc;
            acc = r25[e];
            acc += va0 * b25[e];
            acc += va1 * vb14;
            acc += va3 * b10[e];
            acc += va4 * vb7;
            acc += va7 * vb4;
            acc += a10[e] * vb3;
            acc += va14 * vb1;
            acc += a25[e] * vb0;
            r25[e] = acc;
            acc = r26[e];
            acc += va0 * b26[e];
            acc += va1 * vb15;
            acc += va2 * vb14;
            acc += va3 * b11[e];
            acc += va4 * vb8;
            acc += va5 * vb7;
            acc += va7 * vb5;
            acc += va8 * vb4;
            acc += a11[e] * vb3;
            acc += va14 * vb2;
            acc += va15 * vb1;
            acc += a26[e] * vb0;
            r26[e] = acc;
            acc = r27[e];
            acc += va0 * b27[e];
            acc += va1 * vb16;
            acc += va2 * vb15;
            acc += va3 * b12[e];
            acc += va5 * vb8;
            acc += va6 * vb7;
            acc += va7 * vb6;
            acc += va8 * vb5;
            acc += a12[e] * vb3;
            acc += va15 * vb2;
            acc += va16 * vb1;
            acc += a27[e] * vb0;
            r27[e] = acc;
            acc = r28[e];
            acc += va0 * b28[e];
            acc += va2 * vb16;
            acc += va3 * vb13;
            acc += va6 * vb8;
            acc += va8 * vb6;
            acc += va13 * vb3;
            acc += va16 * vb2;
            acc += a28[e] * vb0;
            r28[e] = acc;
            acc = r29[e];
            acc += va0 * b29[e];
            acc += va1 * vb17;
            acc += va3 * vb14;
            acc += va4 * vb9;
            acc += va7 * vb7;
            acc += va9 * vb4;
            acc += va14 * vb3;
            acc += va17 * vb1;
            acc += a29[e] * vb0;
            r29[e] = acc;
            acc = r30[e];
            acc += va0 * b30[e];
            acc += va1 * vb18;
            acc += va2 * vb17;
            acc += va3 * vb15;
            acc += va5 * vb9;
            acc += va7 * vb8;
            acc += va8 * vb7;
            acc += va9 * vb5;
            acc += va15 * vb3;
            acc += va17 * vb2;
            acc += va18 * vb1;
            acc += a30[e] * vb0;
            r30[e] = acc;
            acc = r31[e];
            acc += va0 * b31[e];
            acc += va2 * vb18;
            acc += va3 * vb16;
            acc += va6 * vb9;
            acc += va8 * vb8;
            acc += va9 * vb6;
            acc += va16 * vb3;
            acc += va18 * vb2;
            acc += a31[e] * vb0;
            r31[e] = acc;
            acc = r32[e];
            acc += va0 * b32[e];
            acc += va1 * vb19;
            acc += va3 * vb17;
            acc += va7 * vb9;
            acc += va9 * vb7;
            acc += va17 * vb3;
            acc += va19 * vb1;
            acc += a32[e] * vb0;
            r32[e] = acc;
            acc = r33[e];
            acc += va0 * b33[e];
            acc += va2 * vb19;
            acc += va3 * vb18;
            acc += va8 * vb9;
            acc += va9 * vb8;
            acc += va18 * vb3;
            acc += va19 * vb2;
            acc += a33[e] * vb0;
            r33[e] = acc;
            acc = r34[e];
            acc += va0 * b34[e];
            acc += va3 * vb19;
            acc += va9 * vb9;
            acc += va19 * vb3;
            acc += a34[e] * vb0;
            r34[e] = acc;
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n4_kernel_mul_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
                                  coeff_t* restrict R, int64_t sr, int64_t n){

    int64_t eb, e;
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

    if (n <= 0) { return; }

    // Avoid L1D set-associativity conflicts on large power-of-2 block strides.
    if (n >= 512 && (((sb & 511) == 0) || ((sr & 511) == 0))) {
        for (eb = 0; eb < n; eb += 128) {
            int64_t end = (n - eb < 128) ? n : eb + 128;
            for (e = eb; e < end; e++) {
                r0[e] = 0.0 + a0 * b0[e];
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b1[e];
                acc += a1 * b0[e];
                r1[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b2[e];
                acc += a2 * b0[e];
                r2[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b3[e];
                acc += a3 * b0[e];
                r3[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b4[e];
                acc += a1 * b1[e];
                acc += a4 * b0[e];
                r4[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b5[e];
                acc += a1 * b2[e];
                acc += a2 * b1[e];
                acc += a5 * b0[e];
                r5[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b6[e];
                acc += a2 * b2[e];
                acc += a6 * b0[e];
                r6[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b7[e];
                acc += a1 * b3[e];
                acc += a3 * b1[e];
                acc += a7 * b0[e];
                r7[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b8[e];
                acc += a2 * b3[e];
                acc += a3 * b2[e];
                acc += a8 * b0[e];
                r8[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b9[e];
                acc += a3 * b3[e];
                acc += a9 * b0[e];
                r9[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b10[e];
                acc += a1 * b4[e];
                acc += a4 * b1[e];
                acc += a10 * b0[e];
                r10[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b11[e];
                acc += a1 * b5[e];
                acc += a2 * b4[e];
                acc += a4 * b2[e];
                acc += a5 * b1[e];
                acc += a11 * b0[e];
                r11[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b12[e];
                acc += a1 * b6[e];
                acc += a2 * b5[e];
                acc += a5 * b2[e];
                acc += a6 * b1[e];
                acc += a12 * b0[e];
                r12[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b13[e];
                acc += a2 * b6[e];
                acc += a6 * b2[e];
                acc += a13 * b0[e];
                r13[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b14[e];
                acc += a1 * b7[e];
                acc += a3 * b4[e];
                acc += a4 * b3[e];
                acc += a7 * b1[e];
                acc += a14 * b0[e];
                r14[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b15[e];
                acc += a1 * b8[e];
                acc += a2 * b7[e];
                acc += a3 * b5[e];
                acc += a5 * b3[e];
                acc += a7 * b2[e];
                acc += a8 * b1[e];
                acc += a15 * b0[e];
                r15[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b16[e];
                acc += a2 * b8[e];
                acc += a3 * b6[e];
                acc += a6 * b3[e];
                acc += a8 * b2[e];
                acc += a16 * b0[e];
                r16[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b17[e];
                acc += a1 * b9[e];
                acc += a3 * b7[e];
                acc += a7 * b3[e];
                acc += a9 * b1[e];
                acc += a17 * b0[e];
                r17[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b18[e];
                acc += a2 * b9[e];
                acc += a3 * b8[e];
                acc += a8 * b3[e];
                acc += a9 * b2[e];
                acc += a18 * b0[e];
                r18[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b19[e];
                acc += a3 * b9[e];
                acc += a9 * b3[e];
                acc += a19 * b0[e];
                r19[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b20[e];
                acc += a1 * b10[e];
                acc += a4 * b4[e];
                acc += a10 * b1[e];
                acc += a20 * b0[e];
                r20[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b21[e];
                acc += a1 * b11[e];
                acc += a2 * b10[e];
                acc += a4 * b5[e];
                acc += a5 * b4[e];
                acc += a10 * b2[e];
                acc += a11 * b1[e];
                acc += a21 * b0[e];
                r21[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b22[e];
                acc += a1 * b12[e];
                acc += a2 * b11[e];
                acc += a4 * b6[e];
                acc += a5 * b5[e];
                acc += a6 * b4[e];
                acc += a11 * b2[e];
                acc += a12 * b1[e];
                acc += a22 * b0[e];
                r22[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b23[e];
                acc += a1 * b13[e];
                acc += a2 * b12[e];
                acc += a5 * b6[e];
                acc += a6 * b5[e];
                acc += a12 * b2[e];
                acc += a13 * b1[e];
                acc += a23 * b0[e];
                r23[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b24[e];
                acc += a2 * b13[e];
                acc += a6 * b6[e];
                acc += a13 * b2[e];
                acc += a24 * b0[e];
                r24[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b25[e];
                acc += a1 * b14[e];
                acc += a3 * b10[e];
                acc += a4 * b7[e];
                acc += a7 * b4[e];
                acc += a10 * b3[e];
                acc += a14 * b1[e];
                acc += a25 * b0[e];
                r25[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b26[e];
                acc += a1 * b15[e];
                acc += a2 * b14[e];
                acc += a3 * b11[e];
                acc += a4 * b8[e];
                acc += a5 * b7[e];
                acc += a7 * b5[e];
                acc += a8 * b4[e];
                acc += a11 * b3[e];
                acc += a14 * b2[e];
                acc += a15 * b1[e];
                acc += a26 * b0[e];
                r26[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b27[e];
                acc += a1 * b16[e];
                acc += a2 * b15[e];
                acc += a3 * b12[e];
                acc += a5 * b8[e];
                acc += a6 * b7[e];
                acc += a7 * b6[e];
                acc += a8 * b5[e];
                acc += a12 * b3[e];
                acc += a15 * b2[e];
                acc += a16 * b1[e];
                acc += a27 * b0[e];
                r27[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b28[e];
                acc += a2 * b16[e];
                acc += a3 * b13[e];
                acc += a6 * b8[e];
                acc += a8 * b6[e];
                acc += a13 * b3[e];
                acc += a16 * b2[e];
                acc += a28 * b0[e];
                r28[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b29[e];
                acc += a1 * b17[e];
                acc += a3 * b14[e];
                acc += a4 * b9[e];
                acc += a7 * b7[e];
                acc += a9 * b4[e];
                acc += a14 * b3[e];
                acc += a17 * b1[e];
                acc += a29 * b0[e];
                r29[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b30[e];
                acc += a1 * b18[e];
                acc += a2 * b17[e];
                acc += a3 * b15[e];
                acc += a5 * b9[e];
                acc += a7 * b8[e];
                acc += a8 * b7[e];
                acc += a9 * b5[e];
                acc += a15 * b3[e];
                acc += a17 * b2[e];
                acc += a18 * b1[e];
                acc += a30 * b0[e];
                r30[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b31[e];
                acc += a2 * b18[e];
                acc += a3 * b16[e];
                acc += a6 * b9[e];
                acc += a8 * b8[e];
                acc += a9 * b6[e];
                acc += a16 * b3[e];
                acc += a18 * b2[e];
                acc += a31 * b0[e];
                r31[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b32[e];
                acc += a1 * b19[e];
                acc += a3 * b17[e];
                acc += a7 * b9[e];
                acc += a9 * b7[e];
                acc += a17 * b3[e];
                acc += a19 * b1[e];
                acc += a32 * b0[e];
                r32[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b33[e];
                acc += a2 * b19[e];
                acc += a3 * b18[e];
                acc += a8 * b9[e];
                acc += a9 * b8[e];
                acc += a18 * b3[e];
                acc += a19 * b2[e];
                acc += a33 * b0[e];
                r33[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = 0.0 + a0 * b34[e];
                acc += a3 * b19[e];
                acc += a9 * b9[e];
                acc += a19 * b3[e];
                acc += a34 * b0[e];
                r34[e] = acc;
            }
        }
        return;
    }

    // Balanced multi-output groups inside 128-element tiles.
    for (eb = 0; eb < n; eb += 128) {
        int64_t end = (n - eb < 128) ? n : eb + 128;
        for (e = eb; e < end; e++) {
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
            acc += a3 * vb0;
            r3[e] = acc;
            acc = 0.0 + a0 * vb4;
            acc += a1 * vb1;
            acc += a4 * vb0;
            r4[e] = acc;
            acc = 0.0 + a0 * vb5;
            acc += a1 * vb2;
            acc += a2 * vb1;
            acc += a5 * vb0;
            r5[e] = acc;
            acc = 0.0 + a0 * b6[e];
            acc += a2 * vb2;
            acc += a6 * vb0;
            r6[e] = acc;
            acc = 0.0 + a0 * b7[e];
            acc += a1 * vb3;
            acc += a3 * vb1;
            acc += a7 * vb0;
            r7[e] = acc;
            acc = 0.0 + a0 * b8[e];
            acc += a2 * vb3;
            acc += a3 * vb2;
            acc += a8 * vb0;
            r8[e] = acc;
            acc = 0.0 + a0 * b9[e];
            acc += a3 * vb3;
            acc += a9 * vb0;
            r9[e] = acc;
            acc = 0.0 + a0 * b10[e];
            acc += a1 * vb4;
            acc += a4 * vb1;
            acc += a10 * vb0;
            r10[e] = acc;
            acc = 0.0 + a0 * b11[e];
            acc += a1 * vb5;
            acc += a2 * vb4;
            acc += a4 * vb2;
            acc += a5 * vb1;
            acc += a11 * vb0;
            r11[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb10 = b10[e];
            const coeff_t vb11 = b11[e];
            const coeff_t vb12 = b12[e];
            const coeff_t vb13 = b13[e];
            acc = 0.0 + a0 * vb12;
            acc += a1 * vb6;
            acc += a2 * vb5;
            acc += a5 * vb2;
            acc += a6 * vb1;
            acc += a12 * vb0;
            r12[e] = acc;
            acc = 0.0 + a0 * vb13;
            acc += a2 * vb6;
            acc += a6 * vb2;
            acc += a13 * vb0;
            r13[e] = acc;
            acc = 0.0 + a0 * b14[e];
            acc += a1 * vb7;
            acc += a3 * vb4;
            acc += a4 * vb3;
            acc += a7 * vb1;
            acc += a14 * vb0;
            r14[e] = acc;
            acc = 0.0 + a0 * b15[e];
            acc += a1 * vb8;
            acc += a2 * vb7;
            acc += a3 * vb5;
            acc += a5 * vb3;
            acc += a7 * vb2;
            acc += a8 * vb1;
            acc += a15 * vb0;
            r15[e] = acc;
            acc = 0.0 + a0 * b16[e];
            acc += a2 * vb8;
            acc += a3 * vb6;
            acc += a6 * vb3;
            acc += a8 * vb2;
            acc += a16 * vb0;
            r16[e] = acc;
            acc = 0.0 + a0 * b17[e];
            acc += a1 * vb9;
            acc += a3 * vb7;
            acc += a7 * vb3;
            acc += a9 * vb1;
            acc += a17 * vb0;
            r17[e] = acc;
            acc = 0.0 + a0 * b18[e];
            acc += a2 * vb9;
            acc += a3 * vb8;
            acc += a8 * vb3;
            acc += a9 * vb2;
            acc += a18 * vb0;
            r18[e] = acc;
            acc = 0.0 + a0 * b19[e];
            acc += a3 * vb9;
            acc += a9 * vb3;
            acc += a19 * vb0;
            r19[e] = acc;
            acc = 0.0 + a0 * b20[e];
            acc += a1 * vb10;
            acc += a4 * vb4;
            acc += a10 * vb1;
            acc += a20 * vb0;
            r20[e] = acc;
            acc = 0.0 + a0 * b21[e];
            acc += a1 * vb11;
            acc += a2 * vb10;
            acc += a4 * vb5;
            acc += a5 * vb4;
            acc += a10 * vb2;
            acc += a11 * vb1;
            acc += a21 * vb0;
            r21[e] = acc;
            acc = 0.0 + a0 * b22[e];
            acc += a1 * vb12;
            acc += a2 * vb11;
            acc += a4 * vb6;
            acc += a5 * vb5;
            acc += a6 * vb4;
            acc += a11 * vb2;
            acc += a12 * vb1;
            acc += a22 * vb0;
            r22[e] = acc;
            acc = 0.0 + a0 * b23[e];
            acc += a1 * vb13;
            acc += a2 * vb12;
            acc += a5 * vb6;
            acc += a6 * vb5;
            acc += a12 * vb2;
            acc += a13 * vb1;
            acc += a23 * vb0;
            r23[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb13 = b13[e];
            const coeff_t vb14 = b14[e];
            const coeff_t vb15 = b15[e];
            const coeff_t vb16 = b16[e];
            const coeff_t vb17 = b17[e];
            const coeff_t vb18 = b18[e];
            const coeff_t vb19 = b19[e];
            acc = 0.0 + a0 * b24[e];
            acc += a2 * vb13;
            acc += a6 * vb6;
            acc += a13 * vb2;
            acc += a24 * vb0;
            r24[e] = acc;
            acc = 0.0 + a0 * b25[e];
            acc += a1 * vb14;
            acc += a3 * b10[e];
            acc += a4 * vb7;
            acc += a7 * vb4;
            acc += a10 * vb3;
            acc += a14 * vb1;
            acc += a25 * vb0;
            r25[e] = acc;
            acc = 0.0 + a0 * b26[e];
            acc += a1 * vb15;
            acc += a2 * vb14;
            acc += a3 * b11[e];
            acc += a4 * vb8;
            acc += a5 * vb7;
            acc += a7 * vb5;
            acc += a8 * vb4;
            acc += a11 * vb3;
            acc += a14 * vb2;
            acc += a15 * vb1;
            acc += a26 * vb0;
            r26[e] = acc;
            acc = 0.0 + a0 * b27[e];
            acc += a1 * vb16;
            acc += a2 * vb15;
            acc += a3 * b12[e];
            acc += a5 * vb8;
            acc += a6 * vb7;
            acc += a7 * vb6;
            acc += a8 * vb5;
            acc += a12 * vb3;
            acc += a15 * vb2;
            acc += a16 * vb1;
            acc += a27 * vb0;
            r27[e] = acc;
            acc = 0.0 + a0 * b28[e];
            acc += a2 * vb16;
            acc += a3 * vb13;
            acc += a6 * vb8;
            acc += a8 * vb6;
            acc += a13 * vb3;
            acc += a16 * vb2;
            acc += a28 * vb0;
            r28[e] = acc;
            acc = 0.0 + a0 * b29[e];
            acc += a1 * vb17;
            acc += a3 * vb14;
            acc += a4 * vb9;
            acc += a7 * vb7;
            acc += a9 * vb4;
            acc += a14 * vb3;
            acc += a17 * vb1;
            acc += a29 * vb0;
            r29[e] = acc;
            acc = 0.0 + a0 * b30[e];
            acc += a1 * vb18;
            acc += a2 * vb17;
            acc += a3 * vb15;
            acc += a5 * vb9;
            acc += a7 * vb8;
            acc += a8 * vb7;
            acc += a9 * vb5;
            acc += a15 * vb3;
            acc += a17 * vb2;
            acc += a18 * vb1;
            acc += a30 * vb0;
            r30[e] = acc;
            acc = 0.0 + a0 * b31[e];
            acc += a2 * vb18;
            acc += a3 * vb16;
            acc += a6 * vb9;
            acc += a8 * vb8;
            acc += a9 * vb6;
            acc += a16 * vb3;
            acc += a18 * vb2;
            acc += a31 * vb0;
            r31[e] = acc;
            acc = 0.0 + a0 * b32[e];
            acc += a1 * vb19;
            acc += a3 * vb17;
            acc += a7 * vb9;
            acc += a9 * vb7;
            acc += a17 * vb3;
            acc += a19 * vb1;
            acc += a32 * vb0;
            r32[e] = acc;
            acc = 0.0 + a0 * b33[e];
            acc += a2 * vb19;
            acc += a3 * vb18;
            acc += a8 * vb9;
            acc += a9 * vb8;
            acc += a18 * vb3;
            acc += a19 * vb2;
            acc += a33 * vb0;
            r33[e] = acc;
            acc = 0.0 + a0 * b34[e];
            acc += a3 * vb19;
            acc += a9 * vb9;
            acc += a19 * vb3;
            acc += a34 * vb0;
            r34[e] = acc;
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n4_kernel_mul_acc_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
                                      coeff_t* restrict R, int64_t sr, int64_t n){

    int64_t eb, e;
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

    if (n <= 0) { return; }

    // Avoid L1D set-associativity conflicts on large power-of-2 block strides.
    if (n >= 512 && (((sb & 511) == 0) || ((sr & 511) == 0))) {
        for (eb = 0; eb < n; eb += 128) {
            int64_t end = (n - eb < 128) ? n : eb + 128;
            for (e = eb; e < end; e++) {
                r0[e] += a0 * b0[e];
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r1[e];
                acc += a0 * b1[e];
                acc += a1 * b0[e];
                r1[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r2[e];
                acc += a0 * b2[e];
                acc += a2 * b0[e];
                r2[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r3[e];
                acc += a0 * b3[e];
                acc += a3 * b0[e];
                r3[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r4[e];
                acc += a0 * b4[e];
                acc += a1 * b1[e];
                acc += a4 * b0[e];
                r4[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r5[e];
                acc += a0 * b5[e];
                acc += a1 * b2[e];
                acc += a2 * b1[e];
                acc += a5 * b0[e];
                r5[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r6[e];
                acc += a0 * b6[e];
                acc += a2 * b2[e];
                acc += a6 * b0[e];
                r6[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r7[e];
                acc += a0 * b7[e];
                acc += a1 * b3[e];
                acc += a3 * b1[e];
                acc += a7 * b0[e];
                r7[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r8[e];
                acc += a0 * b8[e];
                acc += a2 * b3[e];
                acc += a3 * b2[e];
                acc += a8 * b0[e];
                r8[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r9[e];
                acc += a0 * b9[e];
                acc += a3 * b3[e];
                acc += a9 * b0[e];
                r9[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r10[e];
                acc += a0 * b10[e];
                acc += a1 * b4[e];
                acc += a4 * b1[e];
                acc += a10 * b0[e];
                r10[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r11[e];
                acc += a0 * b11[e];
                acc += a1 * b5[e];
                acc += a2 * b4[e];
                acc += a4 * b2[e];
                acc += a5 * b1[e];
                acc += a11 * b0[e];
                r11[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r12[e];
                acc += a0 * b12[e];
                acc += a1 * b6[e];
                acc += a2 * b5[e];
                acc += a5 * b2[e];
                acc += a6 * b1[e];
                acc += a12 * b0[e];
                r12[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r13[e];
                acc += a0 * b13[e];
                acc += a2 * b6[e];
                acc += a6 * b2[e];
                acc += a13 * b0[e];
                r13[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r14[e];
                acc += a0 * b14[e];
                acc += a1 * b7[e];
                acc += a3 * b4[e];
                acc += a4 * b3[e];
                acc += a7 * b1[e];
                acc += a14 * b0[e];
                r14[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r15[e];
                acc += a0 * b15[e];
                acc += a1 * b8[e];
                acc += a2 * b7[e];
                acc += a3 * b5[e];
                acc += a5 * b3[e];
                acc += a7 * b2[e];
                acc += a8 * b1[e];
                acc += a15 * b0[e];
                r15[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r16[e];
                acc += a0 * b16[e];
                acc += a2 * b8[e];
                acc += a3 * b6[e];
                acc += a6 * b3[e];
                acc += a8 * b2[e];
                acc += a16 * b0[e];
                r16[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r17[e];
                acc += a0 * b17[e];
                acc += a1 * b9[e];
                acc += a3 * b7[e];
                acc += a7 * b3[e];
                acc += a9 * b1[e];
                acc += a17 * b0[e];
                r17[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r18[e];
                acc += a0 * b18[e];
                acc += a2 * b9[e];
                acc += a3 * b8[e];
                acc += a8 * b3[e];
                acc += a9 * b2[e];
                acc += a18 * b0[e];
                r18[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r19[e];
                acc += a0 * b19[e];
                acc += a3 * b9[e];
                acc += a9 * b3[e];
                acc += a19 * b0[e];
                r19[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r20[e];
                acc += a0 * b20[e];
                acc += a1 * b10[e];
                acc += a4 * b4[e];
                acc += a10 * b1[e];
                acc += a20 * b0[e];
                r20[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r21[e];
                acc += a0 * b21[e];
                acc += a1 * b11[e];
                acc += a2 * b10[e];
                acc += a4 * b5[e];
                acc += a5 * b4[e];
                acc += a10 * b2[e];
                acc += a11 * b1[e];
                acc += a21 * b0[e];
                r21[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r22[e];
                acc += a0 * b22[e];
                acc += a1 * b12[e];
                acc += a2 * b11[e];
                acc += a4 * b6[e];
                acc += a5 * b5[e];
                acc += a6 * b4[e];
                acc += a11 * b2[e];
                acc += a12 * b1[e];
                acc += a22 * b0[e];
                r22[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r23[e];
                acc += a0 * b23[e];
                acc += a1 * b13[e];
                acc += a2 * b12[e];
                acc += a5 * b6[e];
                acc += a6 * b5[e];
                acc += a12 * b2[e];
                acc += a13 * b1[e];
                acc += a23 * b0[e];
                r23[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r24[e];
                acc += a0 * b24[e];
                acc += a2 * b13[e];
                acc += a6 * b6[e];
                acc += a13 * b2[e];
                acc += a24 * b0[e];
                r24[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r25[e];
                acc += a0 * b25[e];
                acc += a1 * b14[e];
                acc += a3 * b10[e];
                acc += a4 * b7[e];
                acc += a7 * b4[e];
                acc += a10 * b3[e];
                acc += a14 * b1[e];
                acc += a25 * b0[e];
                r25[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r26[e];
                acc += a0 * b26[e];
                acc += a1 * b15[e];
                acc += a2 * b14[e];
                acc += a3 * b11[e];
                acc += a4 * b8[e];
                acc += a5 * b7[e];
                acc += a7 * b5[e];
                acc += a8 * b4[e];
                acc += a11 * b3[e];
                acc += a14 * b2[e];
                acc += a15 * b1[e];
                acc += a26 * b0[e];
                r26[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r27[e];
                acc += a0 * b27[e];
                acc += a1 * b16[e];
                acc += a2 * b15[e];
                acc += a3 * b12[e];
                acc += a5 * b8[e];
                acc += a6 * b7[e];
                acc += a7 * b6[e];
                acc += a8 * b5[e];
                acc += a12 * b3[e];
                acc += a15 * b2[e];
                acc += a16 * b1[e];
                acc += a27 * b0[e];
                r27[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r28[e];
                acc += a0 * b28[e];
                acc += a2 * b16[e];
                acc += a3 * b13[e];
                acc += a6 * b8[e];
                acc += a8 * b6[e];
                acc += a13 * b3[e];
                acc += a16 * b2[e];
                acc += a28 * b0[e];
                r28[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r29[e];
                acc += a0 * b29[e];
                acc += a1 * b17[e];
                acc += a3 * b14[e];
                acc += a4 * b9[e];
                acc += a7 * b7[e];
                acc += a9 * b4[e];
                acc += a14 * b3[e];
                acc += a17 * b1[e];
                acc += a29 * b0[e];
                r29[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r30[e];
                acc += a0 * b30[e];
                acc += a1 * b18[e];
                acc += a2 * b17[e];
                acc += a3 * b15[e];
                acc += a5 * b9[e];
                acc += a7 * b8[e];
                acc += a8 * b7[e];
                acc += a9 * b5[e];
                acc += a15 * b3[e];
                acc += a17 * b2[e];
                acc += a18 * b1[e];
                acc += a30 * b0[e];
                r30[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r31[e];
                acc += a0 * b31[e];
                acc += a2 * b18[e];
                acc += a3 * b16[e];
                acc += a6 * b9[e];
                acc += a8 * b8[e];
                acc += a9 * b6[e];
                acc += a16 * b3[e];
                acc += a18 * b2[e];
                acc += a31 * b0[e];
                r31[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r32[e];
                acc += a0 * b32[e];
                acc += a1 * b19[e];
                acc += a3 * b17[e];
                acc += a7 * b9[e];
                acc += a9 * b7[e];
                acc += a17 * b3[e];
                acc += a19 * b1[e];
                acc += a32 * b0[e];
                r32[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r33[e];
                acc += a0 * b33[e];
                acc += a2 * b19[e];
                acc += a3 * b18[e];
                acc += a8 * b9[e];
                acc += a9 * b8[e];
                acc += a18 * b3[e];
                acc += a19 * b2[e];
                acc += a33 * b0[e];
                r33[e] = acc;
            }
            for (e = eb; e < end; e++) {
                coeff_t acc;
                acc = r34[e];
                acc += a0 * b34[e];
                acc += a3 * b19[e];
                acc += a9 * b9[e];
                acc += a19 * b3[e];
                acc += a34 * b0[e];
                r34[e] = acc;
            }
        }
        return;
    }

    // Balanced multi-output groups inside 128-element tiles.
    for (eb = 0; eb < n; eb += 128) {
        int64_t end = (n - eb < 128) ? n : eb + 128;
        for (e = eb; e < end; e++) {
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
            acc += a3 * vb0;
            r3[e] = acc;
            acc = r4[e];
            acc += a0 * vb4;
            acc += a1 * vb1;
            acc += a4 * vb0;
            r4[e] = acc;
            acc = r5[e];
            acc += a0 * vb5;
            acc += a1 * vb2;
            acc += a2 * vb1;
            acc += a5 * vb0;
            r5[e] = acc;
            acc = r6[e];
            acc += a0 * b6[e];
            acc += a2 * vb2;
            acc += a6 * vb0;
            r6[e] = acc;
            acc = r7[e];
            acc += a0 * b7[e];
            acc += a1 * vb3;
            acc += a3 * vb1;
            acc += a7 * vb0;
            r7[e] = acc;
            acc = r8[e];
            acc += a0 * b8[e];
            acc += a2 * vb3;
            acc += a3 * vb2;
            acc += a8 * vb0;
            r8[e] = acc;
            acc = r9[e];
            acc += a0 * b9[e];
            acc += a3 * vb3;
            acc += a9 * vb0;
            r9[e] = acc;
            acc = r10[e];
            acc += a0 * b10[e];
            acc += a1 * vb4;
            acc += a4 * vb1;
            acc += a10 * vb0;
            r10[e] = acc;
            acc = r11[e];
            acc += a0 * b11[e];
            acc += a1 * vb5;
            acc += a2 * vb4;
            acc += a4 * vb2;
            acc += a5 * vb1;
            acc += a11 * vb0;
            r11[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb10 = b10[e];
            const coeff_t vb11 = b11[e];
            const coeff_t vb12 = b12[e];
            const coeff_t vb13 = b13[e];
            acc = r12[e];
            acc += a0 * vb12;
            acc += a1 * vb6;
            acc += a2 * vb5;
            acc += a5 * vb2;
            acc += a6 * vb1;
            acc += a12 * vb0;
            r12[e] = acc;
            acc = r13[e];
            acc += a0 * vb13;
            acc += a2 * vb6;
            acc += a6 * vb2;
            acc += a13 * vb0;
            r13[e] = acc;
            acc = r14[e];
            acc += a0 * b14[e];
            acc += a1 * vb7;
            acc += a3 * vb4;
            acc += a4 * vb3;
            acc += a7 * vb1;
            acc += a14 * vb0;
            r14[e] = acc;
            acc = r15[e];
            acc += a0 * b15[e];
            acc += a1 * vb8;
            acc += a2 * vb7;
            acc += a3 * vb5;
            acc += a5 * vb3;
            acc += a7 * vb2;
            acc += a8 * vb1;
            acc += a15 * vb0;
            r15[e] = acc;
            acc = r16[e];
            acc += a0 * b16[e];
            acc += a2 * vb8;
            acc += a3 * vb6;
            acc += a6 * vb3;
            acc += a8 * vb2;
            acc += a16 * vb0;
            r16[e] = acc;
            acc = r17[e];
            acc += a0 * b17[e];
            acc += a1 * vb9;
            acc += a3 * vb7;
            acc += a7 * vb3;
            acc += a9 * vb1;
            acc += a17 * vb0;
            r17[e] = acc;
            acc = r18[e];
            acc += a0 * b18[e];
            acc += a2 * vb9;
            acc += a3 * vb8;
            acc += a8 * vb3;
            acc += a9 * vb2;
            acc += a18 * vb0;
            r18[e] = acc;
            acc = r19[e];
            acc += a0 * b19[e];
            acc += a3 * vb9;
            acc += a9 * vb3;
            acc += a19 * vb0;
            r19[e] = acc;
            acc = r20[e];
            acc += a0 * b20[e];
            acc += a1 * vb10;
            acc += a4 * vb4;
            acc += a10 * vb1;
            acc += a20 * vb0;
            r20[e] = acc;
            acc = r21[e];
            acc += a0 * b21[e];
            acc += a1 * vb11;
            acc += a2 * vb10;
            acc += a4 * vb5;
            acc += a5 * vb4;
            acc += a10 * vb2;
            acc += a11 * vb1;
            acc += a21 * vb0;
            r21[e] = acc;
            acc = r22[e];
            acc += a0 * b22[e];
            acc += a1 * vb12;
            acc += a2 * vb11;
            acc += a4 * vb6;
            acc += a5 * vb5;
            acc += a6 * vb4;
            acc += a11 * vb2;
            acc += a12 * vb1;
            acc += a22 * vb0;
            r22[e] = acc;
            acc = r23[e];
            acc += a0 * b23[e];
            acc += a1 * vb13;
            acc += a2 * vb12;
            acc += a5 * vb6;
            acc += a6 * vb5;
            acc += a12 * vb2;
            acc += a13 * vb1;
            acc += a23 * vb0;
            r23[e] = acc;
        }
        for (e = eb; e < end; e++) {
            coeff_t acc;
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
            const coeff_t vb4 = b4[e];
            const coeff_t vb5 = b5[e];
            const coeff_t vb6 = b6[e];
            const coeff_t vb7 = b7[e];
            const coeff_t vb8 = b8[e];
            const coeff_t vb9 = b9[e];
            const coeff_t vb13 = b13[e];
            const coeff_t vb14 = b14[e];
            const coeff_t vb15 = b15[e];
            const coeff_t vb16 = b16[e];
            const coeff_t vb17 = b17[e];
            const coeff_t vb18 = b18[e];
            const coeff_t vb19 = b19[e];
            acc = r24[e];
            acc += a0 * b24[e];
            acc += a2 * vb13;
            acc += a6 * vb6;
            acc += a13 * vb2;
            acc += a24 * vb0;
            r24[e] = acc;
            acc = r25[e];
            acc += a0 * b25[e];
            acc += a1 * vb14;
            acc += a3 * b10[e];
            acc += a4 * vb7;
            acc += a7 * vb4;
            acc += a10 * vb3;
            acc += a14 * vb1;
            acc += a25 * vb0;
            r25[e] = acc;
            acc = r26[e];
            acc += a0 * b26[e];
            acc += a1 * vb15;
            acc += a2 * vb14;
            acc += a3 * b11[e];
            acc += a4 * vb8;
            acc += a5 * vb7;
            acc += a7 * vb5;
            acc += a8 * vb4;
            acc += a11 * vb3;
            acc += a14 * vb2;
            acc += a15 * vb1;
            acc += a26 * vb0;
            r26[e] = acc;
            acc = r27[e];
            acc += a0 * b27[e];
            acc += a1 * vb16;
            acc += a2 * vb15;
            acc += a3 * b12[e];
            acc += a5 * vb8;
            acc += a6 * vb7;
            acc += a7 * vb6;
            acc += a8 * vb5;
            acc += a12 * vb3;
            acc += a15 * vb2;
            acc += a16 * vb1;
            acc += a27 * vb0;
            r27[e] = acc;
            acc = r28[e];
            acc += a0 * b28[e];
            acc += a2 * vb16;
            acc += a3 * vb13;
            acc += a6 * vb8;
            acc += a8 * vb6;
            acc += a13 * vb3;
            acc += a16 * vb2;
            acc += a28 * vb0;
            r28[e] = acc;
            acc = r29[e];
            acc += a0 * b29[e];
            acc += a1 * vb17;
            acc += a3 * vb14;
            acc += a4 * vb9;
            acc += a7 * vb7;
            acc += a9 * vb4;
            acc += a14 * vb3;
            acc += a17 * vb1;
            acc += a29 * vb0;
            r29[e] = acc;
            acc = r30[e];
            acc += a0 * b30[e];
            acc += a1 * vb18;
            acc += a2 * vb17;
            acc += a3 * vb15;
            acc += a5 * vb9;
            acc += a7 * vb8;
            acc += a8 * vb7;
            acc += a9 * vb5;
            acc += a15 * vb3;
            acc += a17 * vb2;
            acc += a18 * vb1;
            acc += a30 * vb0;
            r30[e] = acc;
            acc = r31[e];
            acc += a0 * b31[e];
            acc += a2 * vb18;
            acc += a3 * vb16;
            acc += a6 * vb9;
            acc += a8 * vb8;
            acc += a9 * vb6;
            acc += a16 * vb3;
            acc += a18 * vb2;
            acc += a31 * vb0;
            r31[e] = acc;
            acc = r32[e];
            acc += a0 * b32[e];
            acc += a1 * vb19;
            acc += a3 * vb17;
            acc += a7 * vb9;
            acc += a9 * vb7;
            acc += a17 * vb3;
            acc += a19 * vb1;
            acc += a32 * vb0;
            r32[e] = acc;
            acc = r33[e];
            acc += a0 * b33[e];
            acc += a2 * vb19;
            acc += a3 * vb18;
            acc += a8 * vb9;
            acc += a9 * vb8;
            acc += a18 * vb3;
            acc += a19 * vb2;
            acc += a33 * vb0;
            r33[e] = acc;
            acc = r34[e];
            acc += a0 * b34[e];
            acc += a3 * vb19;
            acc += a9 * vb9;
            acc += a19 * vb3;
            acc += a34 * vb0;
            r34[e] = acc;
        }
    }

}
// -------------------------------------------------------------------------------------------------------
