/* Phase U independent C oracle tests: the 13 former exit() conditions in src/c/semisparse/
 * (PLAN-ndarray.md "Phase U"; PLAN-ndarray-contracts.md section 4; build-orch/briefs/U-oracle.md).
 *
 * Rules:
 *   - NO fork() (macOS `leaks --atExit` hangs on forking binaries).
 *   - Conditions that still call exit() on the current tree are gated behind
 *     OTI_TEST_UNIFY_STATUS_ENABLED (default 0) and print an explicit SKIP line naming the
 *     file:line, trigger, and expected status code so the binary compiles and completes cleanly
 *     before Milestone 4.
 *   - Build with -DOTI_TEST_UNIFY_STATUS_ENABLED=1 once Milestone 4 turns the 13 exit() paths into
 *     OTI_ERR_* status returns (and update the call/status macros below if a signature changes from
 *     void to int).
 */
#if !defined(__APPLE__) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <oti/oti.h>
#include <oti/semisparse.h>
#include <oti/core/status.h>

static int n_failed = 0;
static int n_skipped = 0;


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
#ifndef OTI_TEST_UNIFY_STATUS_ENABLED
static void skip_case(const char* name, const char* site, const char* expect){

    printf("SKIP: %s [%s] (expects %s; enable with -DOTI_TEST_UNIFY_STATUS_ENABLED=1 at M4)\n",
           name, site, expect);
    n_skipped++;

}
#endif
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* Baseline checks that already return statuses without exiting on the current tree. */
static void test_existing_status_returns(dhelpl_t dhl){

    bases_t b1[1] = {1};
    oarrss_t a, b, res;
    oarrss_lu_t lu;
    int st;

    a = oarrss_zeros(b1, 1, 2, 3, 1);
    b = oarrss_zeros(b1, 1, 4, 2, 1);
    res = oarrss_init();

    /* oarrss_matmul_OO_to inner dimension mismatch -> OTI_ERR_SIZE (-1) */
    st = oarrss_matmul_OO_to(&a, &b, &res, dhl);
    check(st == OTI_ERR_SIZE, "baseline: oarrss_matmul_OO_to shape mismatch -> OTI_ERR_SIZE");

    /* oarrss_lu_factor non-square -> OTI_ERR_SIZE (-1) */
    memset(&lu, 0, sizeof(lu));
    st = oarrss_lu_factor(&a, &lu);
    check(st == OTI_ERR_SIZE, "baseline: oarrss_lu_factor non-square -> OTI_ERR_SIZE");
    oarrss_lu_free(&lu);

    /* oarrss_solve_to singular square matrix -> info > 0 */
    oarrss_free(&a);
    oarrss_free(&b);
    a = oarrss_zeros(b1, 1, 2, 2, 1); /* all-zero real part: singular */
    b = oarrss_zeros(b1, 1, 2, 1, 1);
    st = oarrss_solve_to(&a, &b, &res, dhl);
    check(st > 0, "baseline: oarrss_solve_to singular -> info > 0");

    oarrss_free(&a);
    oarrss_free(&b);
    oarrss_free(&res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/* All 13 former exit() conditions in src/c/semisparse/. */
static void test_former_exit_conditions(dhelpl_t dhl){

#ifdef OTI_TEST_UNIFY_STATUS_ENABLED
    /* At Milestone 4, every one of these calls must return a negative OTI_ERR_* status (or leave
     * the process alive with a failure status recorded) instead of calling exit(). */
    bases_t b1[1] = {1};
    int st;

    /* 1. array/array.c:342 - arrss_sum_OO_to shape mismatch */
    {
        arrss_t a = arrss_zeros(2, 3, 1);
        arrss_t b = arrss_zeros(3, 2, 1);
        arrss_t r = arrss_init();
        st = arrss_sum_OO_to(&a, &b, &r, dhl);
        check(st == OTI_ERR_SIZE || st == OTI_ERR_SHAPE, "status[1]: arrss_sum_OO_to mismatch");
        arrss_free(&a); arrss_free(&b); arrss_free(&r);
    }

    /* 2. array/array.c:395 - arrss_sub_OO_to shape mismatch */
    {
        arrss_t a = arrss_zeros(2, 3, 1);
        arrss_t b = arrss_zeros(3, 2, 1);
        arrss_t r = arrss_init();
        st = arrss_sub_OO_to(&a, &b, &r, dhl);
        check(st == OTI_ERR_SIZE || st == OTI_ERR_SHAPE, "status[2]: arrss_sub_OO_to mismatch");
        arrss_free(&a); arrss_free(&b); arrss_free(&r);
    }

    /* 3. array/array.c:480 - arrss_mul_OO_to shape mismatch */
    {
        arrss_t a = arrss_zeros(2, 3, 1);
        arrss_t b = arrss_zeros(3, 2, 1);
        arrss_t r = arrss_init();
        st = arrss_mul_OO_to(&a, &b, &r, dhl);
        check(st == OTI_ERR_SIZE || st == OTI_ERR_SHAPE, "status[3]: arrss_mul_OO_to mismatch");
        arrss_free(&a); arrss_free(&b); arrss_free(&r);
    }

    /* 4. array/array.c:533 - arrss_div_OO_to shape mismatch */
    {
        arrss_t a = arrss_zeros(2, 3, 1);
        arrss_t b = arrss_zeros(3, 2, 1);
        arrss_t r = arrss_init();
        st = arrss_div_OO_to(&a, &b, &r, dhl);
        check(st == OTI_ERR_SIZE || st == OTI_ERR_SHAPE, "status[4]: arrss_div_OO_to mismatch");
        arrss_free(&a); arrss_free(&b); arrss_free(&r);
    }

    /* 5. array/array.c:1004 - arrss_matmul_OO_to inner shape mismatch */
    {
        arrss_t a = arrss_zeros(2, 3, 1);
        arrss_t b = arrss_zeros(4, 2, 1);
        arrss_t r = arrss_init();
        st = arrss_matmul_OO_to(&a, &b, &r, dhl);
        check(st == OTI_ERR_SIZE || st == OTI_ERR_SHAPE, "status[5]: arrss_matmul_OO_to mismatch");
        arrss_free(&a); arrss_free(&b); arrss_free(&r);
    }

    /* 6. gauss/gauss.c:64 - fe_fail (Gauss shape/index error, e.g. get_ip out of range) */
    {
        feoarrss_t fe = feoarrss_zeros(b1, 1, 2, 2, 3, 1);
        oarrss_t r = oarrss_init();
        st = feoarrss_get_ip_to(99, &fe, &r);
        check(st == OTI_ERR_INDEX || st == OTI_ERR_SIZE, "status[6]: feoarrss_get_ip_to OOB");
        feoarrss_free(&fe); oarrss_free(&r);
    }

    /* 7. soa/algebra.c:23 - oarrss_dim_check (SoA elementwise shape mismatch) */
    {
        oarrss_t a = oarrss_zeros(b1, 1, 2, 3, 1);
        oarrss_t b = oarrss_zeros(b1, 1, 3, 2, 1);
        oarrss_t r = oarrss_init();
        st = oarrss_sum_OO_to(&a, &b, &r, dhl);
        check(st == OTI_ERR_SIZE || st == OTI_ERR_SHAPE, "status[7]: oarrss_sum_OO_to mismatch");
        oarrss_free(&a); oarrss_free(&b); oarrss_free(&r);
    }

    /* 8. soa/base.c:158 - oarrss_reserve on a view (OARR_VIEW) */
    {
        oarrss_t a = oarrss_zeros(b1, 1, 2, 2, 1);
        oarrss_t v = a;
        v.flags = OARR_VIEW;
        st = oarrss_reserve(&v, 4, 2, 2, 2);
        check(st == OTI_ERR_BUSY || st == OTI_ERR_ARGUMENT, "status[8]: oarrss_reserve on view");
        oarrss_free(&a);
    }

    /* 9. scalar/memory.c:13 - ssoti_out_of_memory (via oversized allocation budget/request) */
    {
        ssotinum_t s = ssoti_init();
        st = ssoti_reserve(&s, 65535, 10);
        check(st == OTI_ERR_MEMORY || st == OTI_ERR_SIZE, "status[9]: ssoti_out_of_memory");
        ssoti_free(&s);
    }

    /* 10. scalar/memory.c:40 - ssoti_nimag_checked overflow C(k+n, n) */
    {
        ssotinum_t s = ssoti_init();
        st = ssoti_reserve(&s, 500, 50);
        check(st == OTI_ERR_MEMORY || st == OTI_ERR_SIZE, "status[10]: ssoti_nimag_checked overflow");
        ssoti_free(&s);
    }

    /* 11. scalar/memory.c:146 - ssoti_e unrank label > 65535 */
    {
        ssotinum_t s = ssoti_init();
        st = ssoti_e_to((imdir_t)65536, 1, 1, &s);
        check(st == OTI_ERR_INDEX, "status[11]: ssoti_e label > 65535");
        ssoti_free(&s);
    }

    /* 12. scalar/memory.c:182 - ssoti_reserve on a view (flag == 0) */
    {
        ssotinum_t s = ssoti_create_empty(b1, 1, 1);
        ssotinum_t v = s;
        v.flag = 0;
        st = ssoti_reserve(&v, 4, 2);
        check(st == OTI_ERR_BUSY || st == OTI_ERR_ARGUMENT, "status[12]: ssoti_reserve on view");
        ssoti_free(&s);
    }

    /* 13. scalar/base.c:430 - ssoti_to_soti global index overflow */
    {
        bases_t hi[1] = {65535};
        ssotinum_t s = ssoti_create_empty(hi, 1, 10);
        sotinum_t out = soti_init();
        s.p_im[0] = 1.0;
        /* Highest order-10 pure direction of base 65535 overflows 64-bit global rank. */
        s.p_im[sshelp_order_offset(1, 10)] = 1.0;
        s.act_order = 10;
        st = ssoti_to_soti_to(&s, &out, dhl);
        check(st == OTI_ERR_SIZE || st == OTI_ERR_MEMORY, "status[13]: ssoti_to_soti overflow");
        soti_free(&out);
        ssoti_free(&s);
    }
#else
    (void)dhl;
    skip_case("arrss_sum_OO_to shape mismatch",        "array/array.c:342",    "OTI_ERR_SIZE/SHAPE");
    skip_case("arrss_sub_OO_to shape mismatch",        "array/array.c:395",    "OTI_ERR_SIZE/SHAPE");
    skip_case("arrss_mul_OO_to shape mismatch",        "array/array.c:480",    "OTI_ERR_SIZE/SHAPE");
    skip_case("arrss_div_OO_to shape mismatch",        "array/array.c:533",    "OTI_ERR_SIZE/SHAPE");
    skip_case("arrss_matmul_OO_to inner mismatch",     "array/array.c:1004",   "OTI_ERR_SIZE/SHAPE");
    skip_case("fe_fail (Gauss shape/index error)",     "gauss/gauss.c:64",     "OTI_ERR_INDEX/SIZE");
    skip_case("oarrss_dim_check shape mismatch",       "soa/algebra.c:23",     "OTI_ERR_SIZE/SHAPE");
    skip_case("oarrss_reserve on view (flag==0)",      "soa/base.c:158",       "OTI_ERR_BUSY/ARG");
    skip_case("ssoti_out_of_memory",                   "scalar/memory.c:13",   "OTI_ERR_MEMORY");
    skip_case("ssoti_nimag_checked C(k+n,n) overflow", "scalar/memory.c:40",   "OTI_ERR_MEMORY/SIZE");
    skip_case("ssoti_e base label > 65535",            "scalar/memory.c:146",  "OTI_ERR_INDEX");
    skip_case("ssoti_reserve on view (flag==0)",       "scalar/memory.c:182",  "OTI_ERR_BUSY/ARG");
    skip_case("ssoti_to_soti global index overflow",   "scalar/base.c:430",    "OTI_ERR_SIZE/MEMORY");
#endif

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelpl_t dhl;

    dhelp_load(NULL, &dhl);

    test_existing_status_returns(dhl);
    test_former_exit_conditions(dhl);

    dhelp_free(&dhl);

    if (n_failed != 0){
        fprintf(stderr, "%d unify status test(s) failed (%d skipped).\n", n_failed, n_skipped);
        return 1;
    }

    printf("C unify status tests passed (%d skipped pending M4).\n", n_skipped);
    return 0;

}
// -------------------------------------------------------------------------------------------------------
