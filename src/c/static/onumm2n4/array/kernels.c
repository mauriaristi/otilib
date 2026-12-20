// Static array kernels and element helpers, k = 2, p = 4 (PLAN-ndarray.md Phase 10 item 3).
//
// oarrm2n4_t is a dense SoA array (oarr_t) with nact = 2 and trc_order = 4 fixed: 15
// blocks of nrows x ncols elements (F order inside a block), block 0 the real part, then the
// directions in dense colex order, which is also the field order of onumm2n4_t (the layout asserts
// of scalar/structures.h). The helpers below gather one element into a onumm2n4_t and scatter it
// back; the generated block kernels (block_kernel_writer.py) run the products. Every function of the
// static array API keeps act_order = trc_order on the arrays it creates or writes, so all 15
// blocks are live, as the fields of a static scalar are.

_Static_assert(sizeof(onumm2n4_t) == 15 * sizeof(coeff_t),
               "onumm2n4_t: one field per dense block");

/// Number of blocks of a oarrm2n4_t (1 + the directions of orders 1..4 over 2 bases).
#define ONUMM2N4_NBLOCKS 15


// ****************************************************************************************************
// Gathers element e (storage index, F order) of arr into x.
static inline void oarrm2n4_gather(const oarrm2n4_t* arr, uint64_t e, onumm2n4_t* x){

    const coeff_t* src = oarr_data(arr) + e;
    coeff_t* dst = (coeff_t*)x;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM2N4_NBLOCKS; d++){
        dst[d] = src[d * bs];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Scatters x into element e (storage index) of arr.
static inline void oarrm2n4_scatter(const onumm2n4_t* x, uint64_t e, oarrm2n4_t* arr){

    const coeff_t* src = (const coeff_t*)x;
    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM2N4_NBLOCKS; d++){
        dst[d * bs] = src[d];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Sets element e (storage index) of arr to the real value val (directions zero).
static inline void oarrm2n4_scatter_r(coeff_t val, uint64_t e, oarrm2n4_t* arr){

    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    dst[0] = val;

    for (d = 1; d < ONUMM2N4_NBLOCKS; d++){
        dst[d * bs] = 0.0;
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of matrix element (i, j): F order inside a block.
static inline uint64_t oarrm2n4_at(const oarrm2n4_t* arr, uint64_t i, uint64_t j){

    return i + j * oarr_nrows(arr);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of the 1.x linear index k (row-major: k = j + i * ncols); k < size.
static inline uint64_t oarrm2n4_at_rm(const oarrm2n4_t* arr, uint64_t k){

    uint64_t ncols = oarr_ncols(arr);

    return oarrm2n4_at(arr, k / ncols, k % ncols);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Index into a darr_t (row-major) of storage index e of an array with nrows rows.
static inline uint64_t oarrm2n4_darr_at(const oarrm2n4_t* arr, const darr_t* real, uint64_t e){

    uint64_t nrows = oarr_nrows(arr);

    return (e / nrows) + (e % nrows) * real->ncols;

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Keeps every block live after a write (act_order = trc_order; see the file comment).
static inline void oarrm2n4_pin(oarrm2n4_t* arr){

    if (arr->meta != NULL){
        oarr_set_act_order(arr, 4);
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Tells whether two arrays share their buffer (static arrays are compact and never partial views).
static inline int oarrm2n4_alias(const oarrm2n4_t* a, const oarrm2n4_t* b){

    return oarr_data(a) != NULL && oarr_data(a) == oarr_data(b);

}
// ----------------------------------------------------------------------------------------------------


// Generated block kernels (src/python/pyoti/python/block_kernel_writer.py, library_source()).
// *******************************************************************************************************
static void oarrm2n4_kernel_mul(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
        const coeff_t va6 = a6[e];
        const coeff_t va7 = a7[e];
        const coeff_t va8 = a8[e];
        const coeff_t va9 = a9[e];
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
        acc = 0.0 + va0 * vb6;
        acc += va1 * vb3;
        acc += va3 * vb1;
        acc += va6 * vb0;
        r6[e] = acc;
        acc = 0.0 + va0 * vb7;
        acc += va1 * vb4;
        acc += va2 * vb3;
        acc += va3 * vb2;
        acc += va4 * vb1;
        acc += va7 * vb0;
        r7[e] = acc;
        acc = 0.0 + va0 * vb8;
        acc += va1 * vb5;
        acc += va2 * vb4;
        acc += va4 * vb2;
        acc += va5 * vb1;
        acc += va8 * vb0;
        r8[e] = acc;
        acc = 0.0 + va0 * vb9;
        acc += va2 * vb5;
        acc += va5 * vb2;
        acc += va9 * vb0;
        r9[e] = acc;
        acc = 0.0 + va0 * b10[e];
        acc += va1 * vb6;
        acc += va3 * vb3;
        acc += va6 * vb1;
        acc += a10[e] * vb0;
        r10[e] = acc;
        acc = 0.0 + va0 * b11[e];
        acc += va1 * vb7;
        acc += va2 * vb6;
        acc += va3 * vb4;
        acc += va4 * vb3;
        acc += va6 * vb2;
        acc += va7 * vb1;
        acc += a11[e] * vb0;
        r11[e] = acc;
        acc = 0.0 + va0 * b12[e];
        acc += va1 * vb8;
        acc += va2 * vb7;
        acc += va3 * vb5;
        acc += va4 * vb4;
        acc += va5 * vb3;
        acc += va7 * vb2;
        acc += va8 * vb1;
        acc += a12[e] * vb0;
        r12[e] = acc;
        acc = 0.0 + va0 * b13[e];
        acc += va1 * vb9;
        acc += va2 * vb8;
        acc += va4 * vb5;
        acc += va5 * vb4;
        acc += va8 * vb2;
        acc += va9 * vb1;
        acc += a13[e] * vb0;
        r13[e] = acc;
        acc = 0.0 + va0 * b14[e];
        acc += va2 * vb9;
        acc += va5 * vb5;
        acc += va9 * vb2;
        acc += a14[e] * vb0;
        r14[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm2n4_kernel_mul_acc(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
        const coeff_t va6 = a6[e];
        const coeff_t va7 = a7[e];
        const coeff_t va8 = a8[e];
        const coeff_t va9 = a9[e];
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
        acc += va0 * vb6;
        acc += va1 * vb3;
        acc += va3 * vb1;
        acc += va6 * vb0;
        r6[e] = acc;
        acc = r7[e];
        acc += va0 * vb7;
        acc += va1 * vb4;
        acc += va2 * vb3;
        acc += va3 * vb2;
        acc += va4 * vb1;
        acc += va7 * vb0;
        r7[e] = acc;
        acc = r8[e];
        acc += va0 * vb8;
        acc += va1 * vb5;
        acc += va2 * vb4;
        acc += va4 * vb2;
        acc += va5 * vb1;
        acc += va8 * vb0;
        r8[e] = acc;
        acc = r9[e];
        acc += va0 * vb9;
        acc += va2 * vb5;
        acc += va5 * vb2;
        acc += va9 * vb0;
        r9[e] = acc;
        acc = r10[e];
        acc += va0 * b10[e];
        acc += va1 * vb6;
        acc += va3 * vb3;
        acc += va6 * vb1;
        acc += a10[e] * vb0;
        r10[e] = acc;
        acc = r11[e];
        acc += va0 * b11[e];
        acc += va1 * vb7;
        acc += va2 * vb6;
        acc += va3 * vb4;
        acc += va4 * vb3;
        acc += va6 * vb2;
        acc += va7 * vb1;
        acc += a11[e] * vb0;
        r11[e] = acc;
        acc = r12[e];
        acc += va0 * b12[e];
        acc += va1 * vb8;
        acc += va2 * vb7;
        acc += va3 * vb5;
        acc += va4 * vb4;
        acc += va5 * vb3;
        acc += va7 * vb2;
        acc += va8 * vb1;
        acc += a12[e] * vb0;
        r12[e] = acc;
        acc = r13[e];
        acc += va0 * b13[e];
        acc += va1 * vb9;
        acc += va2 * vb8;
        acc += va4 * vb5;
        acc += va5 * vb4;
        acc += va8 * vb2;
        acc += va9 * vb1;
        acc += a13[e] * vb0;
        r13[e] = acc;
        acc = r14[e];
        acc += va0 * b14[e];
        acc += va2 * vb9;
        acc += va5 * vb5;
        acc += va9 * vb2;
        acc += a14[e] * vb0;
        r14[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm2n4_kernel_mul_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
        const coeff_t vb6 = b6[e];
        const coeff_t vb7 = b7[e];
        const coeff_t vb8 = b8[e];
        const coeff_t vb9 = b9[e];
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
        acc = 0.0 + a0 * vb6;
        acc += a1 * vb3;
        acc += a3 * vb1;
        acc += a6 * vb0;
        r6[e] = acc;
        acc = 0.0 + a0 * vb7;
        acc += a1 * vb4;
        acc += a2 * vb3;
        acc += a3 * vb2;
        acc += a4 * vb1;
        acc += a7 * vb0;
        r7[e] = acc;
        acc = 0.0 + a0 * vb8;
        acc += a1 * vb5;
        acc += a2 * vb4;
        acc += a4 * vb2;
        acc += a5 * vb1;
        acc += a8 * vb0;
        r8[e] = acc;
        acc = 0.0 + a0 * vb9;
        acc += a2 * vb5;
        acc += a5 * vb2;
        acc += a9 * vb0;
        r9[e] = acc;
        acc = 0.0 + a0 * b10[e];
        acc += a1 * vb6;
        acc += a3 * vb3;
        acc += a6 * vb1;
        acc += a10 * vb0;
        r10[e] = acc;
        acc = 0.0 + a0 * b11[e];
        acc += a1 * vb7;
        acc += a2 * vb6;
        acc += a3 * vb4;
        acc += a4 * vb3;
        acc += a6 * vb2;
        acc += a7 * vb1;
        acc += a11 * vb0;
        r11[e] = acc;
        acc = 0.0 + a0 * b12[e];
        acc += a1 * vb8;
        acc += a2 * vb7;
        acc += a3 * vb5;
        acc += a4 * vb4;
        acc += a5 * vb3;
        acc += a7 * vb2;
        acc += a8 * vb1;
        acc += a12 * vb0;
        r12[e] = acc;
        acc = 0.0 + a0 * b13[e];
        acc += a1 * vb9;
        acc += a2 * vb8;
        acc += a4 * vb5;
        acc += a5 * vb4;
        acc += a8 * vb2;
        acc += a9 * vb1;
        acc += a13 * vb0;
        r13[e] = acc;
        acc = 0.0 + a0 * b14[e];
        acc += a2 * vb9;
        acc += a5 * vb5;
        acc += a9 * vb2;
        acc += a14 * vb0;
        r14[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm2n4_kernel_mul_acc_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
        const coeff_t vb6 = b6[e];
        const coeff_t vb7 = b7[e];
        const coeff_t vb8 = b8[e];
        const coeff_t vb9 = b9[e];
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
        acc += a0 * vb6;
        acc += a1 * vb3;
        acc += a3 * vb1;
        acc += a6 * vb0;
        r6[e] = acc;
        acc = r7[e];
        acc += a0 * vb7;
        acc += a1 * vb4;
        acc += a2 * vb3;
        acc += a3 * vb2;
        acc += a4 * vb1;
        acc += a7 * vb0;
        r7[e] = acc;
        acc = r8[e];
        acc += a0 * vb8;
        acc += a1 * vb5;
        acc += a2 * vb4;
        acc += a4 * vb2;
        acc += a5 * vb1;
        acc += a8 * vb0;
        r8[e] = acc;
        acc = r9[e];
        acc += a0 * vb9;
        acc += a2 * vb5;
        acc += a5 * vb2;
        acc += a9 * vb0;
        r9[e] = acc;
        acc = r10[e];
        acc += a0 * b10[e];
        acc += a1 * vb6;
        acc += a3 * vb3;
        acc += a6 * vb1;
        acc += a10 * vb0;
        r10[e] = acc;
        acc = r11[e];
        acc += a0 * b11[e];
        acc += a1 * vb7;
        acc += a2 * vb6;
        acc += a3 * vb4;
        acc += a4 * vb3;
        acc += a6 * vb2;
        acc += a7 * vb1;
        acc += a11 * vb0;
        r11[e] = acc;
        acc = r12[e];
        acc += a0 * b12[e];
        acc += a1 * vb8;
        acc += a2 * vb7;
        acc += a3 * vb5;
        acc += a4 * vb4;
        acc += a5 * vb3;
        acc += a7 * vb2;
        acc += a8 * vb1;
        acc += a12 * vb0;
        r12[e] = acc;
        acc = r13[e];
        acc += a0 * b13[e];
        acc += a1 * vb9;
        acc += a2 * vb8;
        acc += a4 * vb5;
        acc += a5 * vb4;
        acc += a8 * vb2;
        acc += a9 * vb1;
        acc += a13 * vb0;
        r13[e] = acc;
        acc = r14[e];
        acc += a0 * b14[e];
        acc += a2 * vb9;
        acc += a5 * vb5;
        acc += a9 * vb2;
        acc += a14 * vb0;
        r14[e] = acc;
    }

}
// -------------------------------------------------------------------------------------------------------
