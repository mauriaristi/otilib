// Static array kernels and element helpers, k = 3, p = 3 (PLAN-ndarray.md Phase 10 item 3).
//
// oarrm3n3_t is a dense SoA array (oarr_t) with nact = 3 and trc_order = 3 fixed: 20
// blocks of nrows x ncols elements (F order inside a block), block 0 the real part, then the
// directions in dense colex order, which is also the field order of onumm3n3_t (the layout asserts
// of scalar/structures.h). The helpers below gather one element into a onumm3n3_t and scatter it
// back; the generated block kernels (block_kernel_writer.py) run the products. Every function of the
// static array API keeps act_order = trc_order on the arrays it creates or writes, so all 20
// blocks are live, as the fields of a static scalar are.

_Static_assert(sizeof(onumm3n3_t) == 20 * sizeof(coeff_t),
               "onumm3n3_t: one field per dense block");

/// Number of blocks of a oarrm3n3_t (1 + the directions of orders 1..3 over 3 bases).
#define ONUMM3N3_NBLOCKS 20


// ****************************************************************************************************
// Gathers element e (storage index, F order) of arr into x.
static inline void oarrm3n3_gather(const oarrm3n3_t* arr, uint64_t e, onumm3n3_t* x){

    const coeff_t* src = oarr_data(arr) + e;
    coeff_t* dst = (coeff_t*)x;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM3N3_NBLOCKS; d++){
        dst[d] = src[d * bs];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Scatters x into element e (storage index) of arr.
static inline void oarrm3n3_scatter(const onumm3n3_t* x, uint64_t e, oarrm3n3_t* arr){

    const coeff_t* src = (const coeff_t*)x;
    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    for (d = 0; d < ONUMM3N3_NBLOCKS; d++){
        dst[d * bs] = src[d];
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Sets element e (storage index) of arr to the real value val (directions zero).
static inline void oarrm3n3_scatter_r(coeff_t val, uint64_t e, oarrm3n3_t* arr){

    coeff_t* dst = oarr_data(arr) + e;
    int64_t bs = oarr_bstride(arr);
    int64_t d;

    dst[0] = val;

    for (d = 1; d < ONUMM3N3_NBLOCKS; d++){
        dst[d * bs] = 0.0;
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of matrix element (i, j): F order inside a block.
static inline uint64_t oarrm3n3_at(const oarrm3n3_t* arr, uint64_t i, uint64_t j){

    return i + j * oarr_nrows(arr);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Storage index of the 1.x linear index k (row-major: k = j + i * ncols); k < size.
static inline uint64_t oarrm3n3_at_rm(const oarrm3n3_t* arr, uint64_t k){

    uint64_t ncols = oarr_ncols(arr);

    return oarrm3n3_at(arr, k / ncols, k % ncols);

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Index into a darr_t (row-major) of storage index e of an array with nrows rows.
static inline uint64_t oarrm3n3_darr_at(const oarrm3n3_t* arr, const darr_t* real, uint64_t e){

    uint64_t nrows = oarr_nrows(arr);

    return (e / nrows) + (e % nrows) * real->ncols;

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Keeps every block live after a write (act_order = trc_order; see the file comment).
static inline void oarrm3n3_pin(oarrm3n3_t* arr){

    if (arr->meta != NULL){
        oarr_set_act_order(arr, 3);
    }

}
// ----------------------------------------------------------------------------------------------------


// ****************************************************************************************************
// Tells whether two arrays share their buffer (static arrays are compact and never partial views).
static inline int oarrm3n3_alias(const oarrm3n3_t* a, const oarrm3n3_t* b){

    return oarr_data(a) != NULL && oarr_data(a) == oarr_data(b);

}
// ----------------------------------------------------------------------------------------------------


// Generated block kernels (src/python/pyoti/python/block_kernel_writer.py, library_source()).
// *******************************************************************************************************
static void oarrm3n3_kernel_mul(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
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
            acc = 0.0 + va0 * b4[e];
            acc += va1 * vb1;
            acc += a4[e] * vb0;
            r4[e] = acc;
            acc = 0.0 + va0 * b5[e];
            acc += va1 * vb2;
            acc += va2 * vb1;
            acc += a5[e] * vb0;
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
            acc = 0.0 + va0 * b12[e];
            acc += va1 * vb6;
            acc += va2 * vb5;
            acc += va5 * vb2;
            acc += va6 * vb1;
            acc += a12[e] * vb0;
            r12[e] = acc;
            acc = 0.0 + va0 * b13[e];
            acc += va2 * vb6;
            acc += va6 * vb2;
            acc += a13[e] * vb0;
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
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n3_kernel_mul_acc(const coeff_t* restrict A, int64_t sa, const coeff_t* restrict B,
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
            const coeff_t vb0 = b0[e];
            const coeff_t vb1 = b1[e];
            const coeff_t vb2 = b2[e];
            const coeff_t vb3 = b3[e];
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
            acc += va0 * b4[e];
            acc += va1 * vb1;
            acc += a4[e] * vb0;
            r4[e] = acc;
            acc = r5[e];
            acc += va0 * b5[e];
            acc += va1 * vb2;
            acc += va2 * vb1;
            acc += a5[e] * vb0;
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
            acc = r12[e];
            acc += va0 * b12[e];
            acc += va1 * vb6;
            acc += va2 * vb5;
            acc += va5 * vb2;
            acc += va6 * vb1;
            acc += a12[e] * vb0;
            r12[e] = acc;
            acc = r13[e];
            acc += va0 * b13[e];
            acc += va2 * vb6;
            acc += va6 * vb2;
            acc += a13[e] * vb0;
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
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n3_kernel_mul_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
            acc = 0.0 + a0 * b4[e];
            acc += a1 * vb1;
            acc += a4 * vb0;
            r4[e] = acc;
            acc = 0.0 + a0 * b5[e];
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
            acc = 0.0 + a0 * b12[e];
            acc += a1 * vb6;
            acc += a2 * vb5;
            acc += a5 * vb2;
            acc += a6 * vb1;
            acc += a12 * vb0;
            r12[e] = acc;
            acc = 0.0 + a0 * b13[e];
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
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrm3n3_kernel_mul_acc_o(const coeff_t* restrict a, const coeff_t* restrict B, int64_t sb,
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
            acc += a0 * b4[e];
            acc += a1 * vb1;
            acc += a4 * vb0;
            r4[e] = acc;
            acc = r5[e];
            acc += a0 * b5[e];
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
            acc = r12[e];
            acc += a0 * b12[e];
            acc += a1 * vb6;
            acc += a2 * vb5;
            acc += a5 * vb2;
            acc += a6 * vb1;
            acc += a12 * vb0;
            r12[e] = acc;
            acc = r13[e];
            acc += a0 * b13[e];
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
        }
    }

}
// -------------------------------------------------------------------------------------------------------
