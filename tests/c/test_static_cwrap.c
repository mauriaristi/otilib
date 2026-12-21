/* Checks of the Fortran cwrap modules (src/fortran/static/cwrapmXnY.f90, PLAN-ndarray.md Phase 10
 * item 4) on the fixed-(k, p) dense SoA static arrays: for the 12 combinations m1-3 n1-4, each of the
 * 15 BIND(C) wrappers runs on a C static array (oarrmXnY_t, i.e. oarr_t) and is compared with the C
 * static array function (the C static scalar element by element) to a relative tolerance (the native
 * Fortran and C scalar functions round differently), out of place and with the result aliasing the
 * first operand (bit for bit with out of place). Exit status 0 when every check passes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>

#include <oti/oti.h>

static int n_failed = 0;
static int n_passed = 0;

static uint64_t g_rng_state = 0x2545F4914F6CDD1DULL;

/// Relative tolerance between the native Fortran and the C static scalar functions.
#define TOL_FC 1e-12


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
// Compares two arrays of the same layout, all nblk blocks: bits (tol 0) or tol relative to max |want|.
static int same_arrays(const oarr_t* got, const oarr_t* want, int64_t nblk, double tol){

    uint64_t n = oarr_size(want), i;
    double scale = 1.0;
    const coeff_t* g = oarr_data(got);
    const coeff_t* w = oarr_data(want);

    if (oarr_nrows(got) != oarr_nrows(want) || oarr_ncols(got) != oarr_ncols(want)){
        return 0;
    }

    for (i = 0; i < n * (uint64_t)nblk; i++){
        scale = fmax(scale, fabs(w[i]));
    }

    for (i = 0; i < n * (uint64_t)nblk; i++){

        if (tol == 0.0 ? memcmp(&g[i], &w[i], sizeof(coeff_t)) != 0
                       : !(fabs(g[i] - w[i]) <= tol * scale)){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


#define ST_K 1
#define ST_P 1
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 2
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 3
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 1
#define ST_P 4
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 1
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 2
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 3
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 2
#define ST_P 4
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 1
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 2
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 3
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P

#define ST_K 3
#define ST_P 4
#include "test_static_cwrap_case.h"
#undef ST_K
#undef ST_P


// *******************************************************************************************************
int main(void){

    cw_1n1();
    cw_1n2();
    cw_1n3();
    cw_1n4();
    cw_2n1();
    cw_2n2();
    cw_2n3();
    cw_2n4();
    cw_3n1();
    cw_3n2();
    cw_3n3();
    cw_3n4();

    printf("test_static_cwrap: %d passed, %d failed\n", n_passed, n_failed);

    return n_failed == 0 ? 0 : 1;

}
// -------------------------------------------------------------------------------------------------------
