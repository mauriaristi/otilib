#ifndef TEST_MATMUL_SAME_H
#define TEST_MATMUL_SAME_H

// Comparison of a matmul computed in parallel with the same matmul on the serial path.
//
// Both paths add the same products in the same order, but the last digits belong to the dgemm of the BLAS.
// On Apple silicon it rounds an entry alike however the product is split, so the results must have the same
// bytes there. On x86 it does not: with OpenBLAS (Haswell and Zen kernels) and MKL the rounding of an entry
// depends on the columns next to it and on the number of BLAS threads. Everywhere else the results must
// agree to a few units of rounding.

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#if defined(__APPLE__) && defined(__aarch64__)
#define MATMUL_SAME_BYTES 1
#else
#define MATMUL_SAME_BYTES 0
#endif


// *******************************************************************************************************
// Compares n reals of two results of a product with inner dimension ninner. The tolerance is
// 4 * DBL_EPSILON * ninner * (largest |ref|); NaN and infinity never pass.
static inline int matmul_same(const double* r, const double* ref, size_t n, size_t ninner){

    double big = 0.0, tol;
    size_t i;

    if (MATMUL_SAME_BYTES){
        return memcmp(r, ref, n * sizeof(double)) == 0;
    }

    for (i = 0; i < n; i++){
        big = (fabs(ref[i]) > big) ? fabs(ref[i]) : big;
    }

    tol = 4.0 * DBL_EPSILON * (double)ninner * big;

    for (i = 0; i < n; i++){

        if (!isfinite(ref[i]) || !(fabs(r[i] - ref[i]) <= tol)){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------

#endif
