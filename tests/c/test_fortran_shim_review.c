/* Regression test of review finding L2 (reports/2026-11-14-ndarray-agy-review/review.md): the Fortran
 * shim's oti_fortran_is_contiguous() returned 1 for a descriptor of negative rank (rank -1 skipped
 * both loops). Its documented contract (oti_fortran_shim.h) is "OTI_ERR_ARGUMENT for NULL or a rank
 * outside 0 .. 15", the status the rank-16 case already gets (test_nd_shim_c.f90), so rank -1 must give
 * OTI_ERR_ARGUMENT too. The brief of the wave says "returns 0"; the header contract wins (a status, in
 * any case not 1).
 *
 * Needs the Fortran ndarray shim: include src/fortran/ndarray and the directory of the generated
 * ISO_Fortran_binding.h (build/lib/fortran_ndarray/cfi), link oti_fortran_nd and oti. */
#include <stdio.h>
#include <string.h>
#include "oti_fortran_shim.h"
#include "ISO_Fortran_binding.h"

static int n_failed = 0;


// *******************************************************************************************************
static void check(int cond, const char* name){

    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    CFI_cdesc_t d;

    memset(&d, 0, sizeof(d));
    d.rank = (CFI_rank_t)-1;
    check(oti_fortran_is_contiguous(&d) == OTI_ERR_ARGUMENT, "L2 rank -1 is OTI_ERR_ARGUMENT");

    memset(&d, 0, sizeof(d));
    d.rank = (CFI_rank_t)(OTI_FORTRAN_MAXRANK + 1);
    check(oti_fortran_is_contiguous(&d) == OTI_ERR_ARGUMENT, "L2 rank 16 is OTI_ERR_ARGUMENT");

    check(oti_fortran_is_contiguous(NULL) == OTI_ERR_ARGUMENT, "L2 NULL is OTI_ERR_ARGUMENT");

    memset(&d, 0, sizeof(d));
    d.rank = 0;
    check(oti_fortran_is_contiguous(&d) == 1, "L2 oti_fortran_is_contiguous: a rank-0 descriptor is 1");

    if (n_failed){
        fprintf(stderr, "%d shim review test(s) failed.\n", n_failed);
        return 1;
    }
    printf("fortran shim review tests passed.\n");

    return 0;

}
// -------------------------------------------------------------------------------------------------------
