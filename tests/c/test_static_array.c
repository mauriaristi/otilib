/* Checks of the static arrays as fixed-(k, p) dense SoA arrays (PLAN-ndarray.md Phase 10 item 3).
 *
 * oarrmXnY_t is an oarr_t with nact = X and trc_order = Y fixed. For each of the 17 static
 * combinations (test_static_array_case.h, included once per combination) every operation of the
 * static array API runs on random operands and is compared:
 *   - with the dense SoA function on the same arrays (an oarrmXnY_t is an oarr_t): bit for bit where
 *     the operation order is the same (additions, subtractions, real scalings, the products of the
 *     generated block kernels, matmul, transpose, det / inv for n >= 4, element access, truncation,
 *     extraction), else to a relative tolerance (division, functions, det / inv for n <= 3, gem,
 *     dot product);
 *   - with the static scalar, element by element, bit for bit for the operations that gather each
 *     element and call it (division, functions, truncation, extraction, the darr_t operands);
 *   - in place (the result aliasing an operand) against the out-of-place result, bit for bit.
 * Every result keeps nact = X, trc_order = Y and act_order = Y. The Gauss arrays integrate against
 * the element-wise static scalar sum. Exit status 0 when every check passes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

#include <oti/oti.h>

static int n_failed = 0;
static int n_passed = 0;

static uint64_t g_rng_state = 0x9E3779B97F4A7C15ULL;

/// Relative tolerance where the static and dense operation orders differ.
#define TOL_ORDER 1e-10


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
// Deterministic xorshift64* in [lo, hi).
static double rnd(double lo, double hi){

    uint64_t x = g_rng_state;

    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g_rng_state = x;

    return lo + (hi - lo) * ((double)((x * 0x2545F4914F6CDD1DULL) >> 11) / 9007199254740992.0);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether two doubles have the same bits.
static int same_bits(double x, double y){

    uint64_t a, b;

    memcpy(&a, &x, sizeof(a));
    memcpy(&b, &y, sizeof(b));

    return a == b;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compares n coefficients: bit for bit (tol 0) or within tol relative to the largest |want|.
static int same_coeffs(const coeff_t* got, const coeff_t* want, uint64_t n, int64_t sg, int64_t sw,
                       double tol){

    uint64_t i;
    double scale = 1.0;

    for (i = 0; i < n; i++){
        scale = fmax(scale, fabs(want[i * sw]));
    }

    for (i = 0; i < n; i++){

        if (tol == 0.0 ? !same_bits(got[i * sg], want[i * sw])
                       : !(fabs(got[i * sg] - want[i * sw]) <= tol * scale)){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compares two arrays of the same layout block by block (nblk blocks); tol as same_coeffs().
static int same_arrays(const oarr_t* got, const oarr_t* want, int64_t nblk, double tol){

    int64_t d;
    uint64_t n = oarr_size(got);

    if (oarr_nrows(got) != oarr_nrows(want) || oarr_ncols(got) != oarr_ncols(want)){
        return 0;
    }

    if (oarr_nact(want) != oarr_nact(got) || oarr_trc_order(want) != oarr_trc_order(got)){
        return 0;
    }

    for (d = 0; d < nblk; d++){

        if (!same_coeffs(oarr_data(got) + d * oarr_bstride(got),
                         oarr_data(want) + d * oarr_bstride(want), n, 1, 1, tol)){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether a static result has the fixed layout: nact k, trc_order p, act_order p (owning).
static int fixed_layout(const oarr_t* a, bases_t k, ord_t p){

    return oarr_owns(a) && oarr_nact(a) == k && oarr_trc_order(a) == p && oarr_act_order(a) == p;

}
// -------------------------------------------------------------------------------------------------------


// The 17 static combinations.
#define ST_K 1
#define ST_P 1
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 2
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 3
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 4
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 10
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 20
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 30
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 1
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 2
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 3
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 4
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 1
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 2
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 3
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 4
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 10
#define ST_P 1
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P

#define ST_K 10
#define ST_P 2
#include "test_static_array_case.h"
#undef ST_K
#undef ST_P


// *******************************************************************************************************
int main(void){

    dhelpl_t dhl;

    dhelp_load(NULL, &dhl);

    case_1n1(dhl);
    case_1n2(dhl);
    case_1n3(dhl);
    case_1n4(dhl);
    case_1n10(dhl);
    case_1n20(dhl);
    case_1n30(dhl);
    case_2n1(dhl);
    case_2n2(dhl);
    case_2n3(dhl);
    case_2n4(dhl);
    case_3n1(dhl);
    case_3n2(dhl);
    case_3n3(dhl);
    case_3n4(dhl);
    case_10n1(dhl);
    case_10n2(dhl);

    dhelp_free(&dhl);

    printf("test_static_array: %d passed, %d failed\n", n_passed, n_failed);

    return n_failed == 0 ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
