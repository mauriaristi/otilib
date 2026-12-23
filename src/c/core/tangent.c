// Tangent solves of the matrix inverse, shared by the SoA engines (oti/core/tangent.h).
//
// File-static helpers carry the otn_ prefix.

#include <limits.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "oti/core/lapack.h"
#include "oti/core/tangent.h"

// *******************************************************************************************************
// sum_i |x[i]| with 8 partial sums (vectorizes without -ffast-math).
static double otn_asum(const coeff_t* x, uint64_t cnt){
    double r[8] = {0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0};
    uint64_t i = 0;
    int j;
    for (; i + 8 <= cnt; i += 8){
        for (j = 0; j < 8; j++){ r[j] += fabs(x[i + (uint64_t)j]); }
    }
    for (; i < cnt; i++){ r[0] += fabs(x[i]); }
    return ((r[0] + r[1]) + (r[2] + r[3])) + ((r[4] + r[5]) + (r[6] + r[7]));
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// max_j sum_i |a_ij| for an n x n matrix with strides rs, cs (in elements); NaN if any entry is NaN.
double oti_tangent_norm1(const coeff_t* a, int64_t rs, int64_t cs, uint64_t n){
    double mx = 0.0;
    uint64_t i, j;
    for (j = 0; j < n; j++){
        const coeff_t* c = a + (int64_t)j * cs;
        double t = 0.0;
        if (rs == 1){
            t = otn_asum(c, n);
        } else {
            for (i = 0; i < n; i++){ t += fabs(c[(int64_t)i * rs]); }
        }
        if (t != t){ return t; }
        if (t > mx){ mx = t; }
    }
    return mx;
}
// -------------------------------------------------------------------------------------------------------


// Up to this n (<= 15) oti_tangent_mul() uses unrolled loops instead of dgemm. Lower where the compiler's
// default vectors are narrower than the ones BLAS uses.
#if defined(__aarch64__) || defined(_M_ARM64)
#define OTN_INLINE_N 15
#else
#define OTN_INLINE_N 8
#endif


// *******************************************************************************************************
// C = A * B (sub == 0) or C -= A * B (sub == 1) with A n x n, B and C n x m. The callers pass a constant
// n so that the compiler unrolls the loops over it.
static inline void otn_mul_fixed(const int n, int m, int sub, const coeff_t* A, const coeff_t* B,
                                 coeff_t* C){
    int i, j, l;
    for (j = 0; j < m; j++, B += n, C += n){
        double t[OTN_INLINE_N];
        for (i = 0; i < n; i++){ t[i] = A[i] * B[0]; }
        for (l = 1; l < n; l++){
            for (i = 0; i < n; i++){ t[i] += A[i + l * n] * B[l]; }
        }
        if (sub){
            for (i = 0; i < n; i++){ C[i] -= t[i]; }
        } else {
            for (i = 0; i < n; i++){ C[i] = t[i]; }
        }
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oti_tangent_mul(int n, int m, int sub, const coeff_t* A, const coeff_t* B, coeff_t* C){
    switch (n <= OTN_INLINE_N ? n : 0){
        case 1: otn_mul_fixed(1, m, sub, A, B, C); break;
        case 2: otn_mul_fixed(2, m, sub, A, B, C); break;
        case 3: otn_mul_fixed(3, m, sub, A, B, C); break;
        case 4: otn_mul_fixed(4, m, sub, A, B, C); break;
        case 5: otn_mul_fixed(5, m, sub, A, B, C); break;
        case 6: otn_mul_fixed(6, m, sub, A, B, C); break;
        case 7: otn_mul_fixed(7, m, sub, A, B, C); break;
        case 8: otn_mul_fixed(8, m, sub, A, B, C); break;
#if OTN_INLINE_N > 8
        case 9: otn_mul_fixed(9, m, sub, A, B, C); break;
        case 10: otn_mul_fixed(10, m, sub, A, B, C); break;
        case 11: otn_mul_fixed(11, m, sub, A, B, C); break;
        case 12: otn_mul_fixed(12, m, sub, A, B, C); break;
        case 13: otn_mul_fixed(13, m, sub, A, B, C); break;
        case 14: otn_mul_fixed(14, m, sub, A, B, C); break;
        case 15: otn_mul_fixed(15, m, sub, A, B, C); break;
#endif
        default:
            oti_dgemm('N', 'N', n, m, n, sub ? -1.0 : 1.0, A, n, B, n, sub ? 1.0 : 0.0, C, n);
    }
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// x = A0^{-1} x for ncol columns, in as few dgetrs calls as a LAPACK int allows. Returns its info.
static int otn_lu_cols(const coeff_t* lu, const int* ipiv, uint64_t n, uint64_t ncol, coeff_t* x){
    int info = 0;
    while (ncol > 0 && info == 0){
        int c = oti_lapack_fits(ncol) ? (int)ncol : INT_MAX;
        oti_dgetrs('N', (int)n, c, lu, (int)n, ipiv, x, (int)n, &info);
        x    += (uint64_t)c * n;
        ncol -= (uint64_t)c;
    }
    return info;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Lists in idx which of the m columns of x = X_0 r cancelled: nx0 |r_j|_1 > growth |x_j|_1, with
// nx0 = |X_0|_1. Returns their number.
static uint64_t otn_cancelled(const coeff_t* r, const coeff_t* x, uint64_t n, uint64_t m,
                              double nx0, double growth, uint64_t* idx){
    uint64_t j, c = 0;
    for (j = 0; j < m; j++){
        // Written so that NaN counts as cancelled.
        if (!(nx0 * otn_asum(r + j * n, n) <= growth * otn_asum(x + j * n, n))){
            idx[c++] = j;
        }
    }
    return c;
}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oti_tangent_init(oti_tangent_t* t, uint64_t n, const coeff_t* lu, const int* ipiv, const coeff_t* X0,
                      double na0, double growth, uint64_t cols){

    double nx0 = oti_tangent_norm1(X0, 1, (int64_t)n, n);

    t->n      = n;
    t->lu     = lu;
    t->ipiv   = ipiv;
    t->X0     = X0;
    t->growth = growth;
    t->begun  = 0;

    // The cancellation is at most cond_1(A0): no check needed for well-conditioned A0.
    t->nx0  = (na0 * nx0 <= growth) ? 0.0 : nx0;
    t->step = (t->nx0 == 0.0 && oti_lapack_fits(cols)) ? cols : n;

    t->W   = NULL;
    t->idx = NULL;

    // Written so that a NaN norm uses dgetrs.
    if (nx0 > 0.0 && cols <= SIZE_MAX / sizeof(coeff_t) / n){
        t->W   = (coeff_t*)malloc((size_t)(cols * n) * sizeof(coeff_t));
        t->idx = (uint64_t*)malloc((size_t)n * sizeof(uint64_t));
    }

    t->use_lu = (t->W == NULL || t->idx == NULL);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oti_tangent_free(oti_tangent_t* t){

    free(t->W);
    free(t->idx);

    t->W   = NULL;
    t->idx = NULL;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_tangent_solve(oti_tangent_t* t, uint64_t ncol, coeff_t* R, coeff_t* X){

    const uint64_t n = t->n;
    const size_t colsize = (size_t)n * sizeof(coeff_t);
    uint64_t i, j, m, bad;
    coeff_t *Rj, *Xj;
    int info;

    for (j = 0; j < ncol && !t->use_lu; j += m){

        // The first group has only 4 columns, to waste little when all of them cancel.
        m = (t->nx0 > 0.0 && !t->begun && n > 8) ? 4 : t->step;
        m = (m > ncol - j) ? ncol - j : m;

        t->begun = 1;

        Xj = X + j * n;
        Rj = R + j * n;

        if (R == X){
            memcpy(t->W, Xj, (size_t)m * colsize);
            Rj = t->W;
        }

        oti_tangent_mul((int)n, (int)m, 0, t->X0, Rj, Xj);

        if (t->nx0 == 0.0){
            continue;
        }

        bad = otn_cancelled(Rj, Xj, n, m, t->nx0, t->growth, t->idx);

        if (2u * bad > m){

            // Most of the group cancelled: dgetrs for it and for everything that is left.
            if (R == X){
                memcpy(Xj, Rj, (size_t)m * colsize);
            }

            t->use_lu = 1;
            break;

        }

        if (bad > 0){

            // Solve them together, gathered at the front of this group of R.
            for (i = 0; i < bad; i++){
                memmove(Rj + i * n, Rj + t->idx[i] * n, colsize);
            }

            info = otn_lu_cols(t->lu, t->ipiv, n, bad, Rj);

            if (info != 0){
                return info;
            }

            for (i = 0; i < bad; i++){
                memcpy(Xj + t->idx[i] * n, Rj + i * n, colsize);
            }

        }

    } // end for

    if (j >= ncol){
        return 0;
    }

    if (R != X){
        memcpy(X + j * n, R + j * n, (size_t)(ncol - j) * colsize);
    }

    return otn_lu_cols(t->lu, t->ipiv, n, ncol - j, X + j * n);

}
// -------------------------------------------------------------------------------------------------------
