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

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] = 0.0 + a0[e] * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] = 0.0 + a0[e] * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] = 0.0 + a0[e] * b2[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r3[e] = 0.0 + a0[e] * b3[e]; }
    for (e = 0; e < n; e++) { r4[e] = 0.0 + a0[e] * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] = 0.0 + a0[e] * b5[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r6[e] = 0.0 + a0[e] * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] = 0.0 + a0[e] * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] = 0.0 + a0[e] * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] = 0.0 + a0[e] * b9[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1[e] * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2[e] * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a1[e] * b1[e]; }
    for (e = 0; e < n; e++) { r4[e] += a1[e] * b2[e]; }
    for (e = 0; e < n; e++) { r4[e] += a2[e] * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2[e] * b2[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a1[e] * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1[e] * b4[e]; }
    for (e = 0; e < n; e++) { r8[e] += a1[e] * b5[e]; }
    for (e = 0; e < n; e++) { r7[e] += a2[e] * b3[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2[e] * b4[e]; }
    for (e = 0; e < n; e++) { r9[e] += a2[e] * b5[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a3[e] * b0[e]; }
    for (e = 0; e < n; e++) { r4[e] += a4[e] * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5[e] * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a3[e] * b1[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3[e] * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a4[e] * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a4[e] * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a5[e] * b1[e]; }
    for (e = 0; e < n; e++) { r9[e] += a5[e] * b2[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a6[e] * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7[e] * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8[e] * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9[e] * b0[e]; }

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

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] += a0[e] * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a0[e] * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] += a0[e] * b2[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a0[e] * b3[e]; }
    for (e = 0; e < n; e++) { r4[e] += a0[e] * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] += a0[e] * b5[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a0[e] * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] += a0[e] * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] += a0[e] * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] += a0[e] * b9[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1[e] * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2[e] * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a1[e] * b1[e]; }
    for (e = 0; e < n; e++) { r4[e] += a1[e] * b2[e]; }
    for (e = 0; e < n; e++) { r4[e] += a2[e] * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2[e] * b2[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a1[e] * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1[e] * b4[e]; }
    for (e = 0; e < n; e++) { r8[e] += a1[e] * b5[e]; }
    for (e = 0; e < n; e++) { r7[e] += a2[e] * b3[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2[e] * b4[e]; }
    for (e = 0; e < n; e++) { r9[e] += a2[e] * b5[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a3[e] * b0[e]; }
    for (e = 0; e < n; e++) { r4[e] += a4[e] * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5[e] * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a3[e] * b1[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3[e] * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a4[e] * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a4[e] * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a5[e] * b1[e]; }
    for (e = 0; e < n; e++) { r9[e] += a5[e] * b2[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a6[e] * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7[e] * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8[e] * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9[e] * b0[e]; }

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

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] = 0.0 + a0 * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] = 0.0 + a0 * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] = 0.0 + a0 * b2[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r3[e] = 0.0 + a0 * b3[e]; }
    for (e = 0; e < n; e++) { r4[e] = 0.0 + a0 * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] = 0.0 + a0 * b5[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r6[e] = 0.0 + a0 * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] = 0.0 + a0 * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] = 0.0 + a0 * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] = 0.0 + a0 * b9[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1 * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2 * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a1 * b1[e]; }
    for (e = 0; e < n; e++) { r4[e] += a1 * b2[e]; }
    for (e = 0; e < n; e++) { r4[e] += a2 * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2 * b2[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a1 * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1 * b4[e]; }
    for (e = 0; e < n; e++) { r8[e] += a1 * b5[e]; }
    for (e = 0; e < n; e++) { r7[e] += a2 * b3[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2 * b4[e]; }
    for (e = 0; e < n; e++) { r9[e] += a2 * b5[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a3 * b0[e]; }
    for (e = 0; e < n; e++) { r4[e] += a4 * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5 * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a3 * b1[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3 * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a4 * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a4 * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a5 * b1[e]; }
    for (e = 0; e < n; e++) { r9[e] += a5 * b2[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a6 * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7 * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8 * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9 * b0[e]; }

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

    // Order 0 x order 0 -> order 0.
    for (e = 0; e < n; e++) { r0[e] += a0 * b0[e]; }

    // Order 0 x order 1 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a0 * b1[e]; }
    for (e = 0; e < n; e++) { r2[e] += a0 * b2[e]; }

    // Order 0 x order 2 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a0 * b3[e]; }
    for (e = 0; e < n; e++) { r4[e] += a0 * b4[e]; }
    for (e = 0; e < n; e++) { r5[e] += a0 * b5[e]; }

    // Order 0 x order 3 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a0 * b6[e]; }
    for (e = 0; e < n; e++) { r7[e] += a0 * b7[e]; }
    for (e = 0; e < n; e++) { r8[e] += a0 * b8[e]; }
    for (e = 0; e < n; e++) { r9[e] += a0 * b9[e]; }

    // Order 1 x order 0 -> order 1.
    for (e = 0; e < n; e++) { r1[e] += a1 * b0[e]; }
    for (e = 0; e < n; e++) { r2[e] += a2 * b0[e]; }

    // Order 1 x order 1 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a1 * b1[e]; }
    for (e = 0; e < n; e++) { r4[e] += a1 * b2[e]; }
    for (e = 0; e < n; e++) { r4[e] += a2 * b1[e]; }
    for (e = 0; e < n; e++) { r5[e] += a2 * b2[e]; }

    // Order 1 x order 2 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a1 * b3[e]; }
    for (e = 0; e < n; e++) { r7[e] += a1 * b4[e]; }
    for (e = 0; e < n; e++) { r8[e] += a1 * b5[e]; }
    for (e = 0; e < n; e++) { r7[e] += a2 * b3[e]; }
    for (e = 0; e < n; e++) { r8[e] += a2 * b4[e]; }
    for (e = 0; e < n; e++) { r9[e] += a2 * b5[e]; }

    // Order 2 x order 0 -> order 2.
    for (e = 0; e < n; e++) { r3[e] += a3 * b0[e]; }
    for (e = 0; e < n; e++) { r4[e] += a4 * b0[e]; }
    for (e = 0; e < n; e++) { r5[e] += a5 * b0[e]; }

    // Order 2 x order 1 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a3 * b1[e]; }
    for (e = 0; e < n; e++) { r7[e] += a3 * b2[e]; }
    for (e = 0; e < n; e++) { r7[e] += a4 * b1[e]; }
    for (e = 0; e < n; e++) { r8[e] += a4 * b2[e]; }
    for (e = 0; e < n; e++) { r8[e] += a5 * b1[e]; }
    for (e = 0; e < n; e++) { r9[e] += a5 * b2[e]; }

    // Order 3 x order 0 -> order 3.
    for (e = 0; e < n; e++) { r6[e] += a6 * b0[e]; }
    for (e = 0; e < n; e++) { r7[e] += a7 * b0[e]; }
    for (e = 0; e < n; e++) { r8[e] += a8 * b0[e]; }
    for (e = 0; e < n; e++) { r9[e] += a9 * b0[e]; }

}
// -------------------------------------------------------------------------------------------------------
