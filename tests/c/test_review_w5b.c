/* Regression tests for the C findings of the 2026-11-14 review (reports/2026-11-14-ndarray-agy-review/
 * review.md), written from the review's probes (build-agy/probes/probe_c_bugs.c) before the fixes. Each
 * test asserts the correct behaviour, so it fails on commit 8c5a02e4 and passes once the finding is
 * fixed.
 *
 *   H2   oarr_sum_OO_to / oarr_sub_OO_to with a NULL operand or result: OTI_ERR_ARGUMENT, no crash.
 *   H3   oarr_reshape_root with overflowing extents: a status, no abort; nd_internal_overlap with a
 *        stride of INT64_MIN: defined behaviour (run under UBSan with halt_on_error=1).
 *   H8   oarr_index_set_o on a read-only view, csro_solve_rhs on a read-only or C-order u, arro_set_item
 *        on a read-only array: OTI_ERR_READONLY and nothing written; arro_resize of a 3-D array to
 *        (2, 12) and arro_reshape of an exported root: see the rules in the comments.
 *   H9   oarr_get_all_ims_to and oarr_add_order_im_array on a (2, 3, 4) array.
 *   M2   nd_binary_scalar_to((1,), scalar, out = (5,)): contiguous and strided out, the same status;
 *        nd_view_index / nd_view_broadcast_to on a descriptor they cannot use: a status, no assert.
 *   M6   oti_exec_plan(1e9, 2, 1e300) returns at least one worker.
 *   D2   decision 2026-11-14 (2): det at n = 4, condition number about 1e10.
 *   D3   decision 2026-11-14 (3): the documented zero-skip (0 * inf in a skipped block gives 0).
 *   R2   round 2 (W5b-fix2.md): NULL scalar operands, Bird 1 x 1 with a large imaginary part, det n <= 3
 *        with an underflowing real determinant, Gauss results with a read-only or exported res, a
 *        semi-sparse file of order 200.
 *
 * Every test that can crash or abort runs in a forked child, so one finding never hides another; a
 * signal is a failure of that test. Run the ASan build with UBSAN_OPTIONS=halt_on_error=1.
 *
 * Build (see the report): link oti, oticwrap and OpenMP, include include/ and the generated include
 * directory. */
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <process.h>
#define getpid _getpid
#else
#include <sys/wait.h>
#include <unistd.h>
#endif
#include <oti/oti.h>
#include <oti/dense.h>
#include <oti/real/ndarray.h>
#include <oti/semisparse.h>

static dhelpl_t g_dhl;
static int n_failed = 0;


// *******************************************************************************************************
/// Runs fn in a forked child and reports pass / fail; a signal or a nonzero exit code is a failure.
static void run_case(const char* name, int (*fn)(void)){

#if defined(_WIN32)
    int bad = fn();

    if (!bad){
        printf("passed: %s\n", name);
    } else {
        printf("FAILED: %s (returned %d)\n", name, bad);
        n_failed++;
    }
#else
    pid_t pid;
    int w = 0;

    fflush(stdout);
    fflush(stderr);
    pid = fork();
    if (pid == 0){
        int bad = fn();
        fflush(stdout);
        fflush(stderr);
        _exit(bad ? 1 : 0);
    }
    waitpid(pid, &w, 0);
    if (WIFSIGNALED(w)){
        printf("FAILED: %s (signal %d, %s)\n", name, WTERMSIG(w), strsignal(WTERMSIG(w)));
        n_failed++;
    } else if (WIFEXITED(w) && WEXITSTATUS(w) == 0){
        printf("passed: %s\n", name);
    } else {
        printf("FAILED: %s (exit code %d)\n", name, WIFEXITED(w) ? WEXITSTATUS(w) : -1);
        n_failed++;
    }
#endif

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// Reports a failed condition inside a case; returns 1 when cond is false.
static int bad(int cond, const char* what, int line){

    if (!cond){
        fprintf(stderr, "    check failed (line %d): %s\n", line, what);
    }

    return !cond;

}
// -------------------------------------------------------------------------------------------------------

#define CK(cond) (nbad += bad((cond), #cond, __LINE__))


// -------------------------------------------------------------------------------------------------------
// ------------------------------------------------     H2     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
/// Sum and difference with a NULL operand or result return OTI_ERR_ARGUMENT.
static int case_h2_null_operands(void){

    oarr_t a, b, r;
    int64_t sh[1] = {2};
    int nbad = 0;

    oarr_init_empty(&a);
    oarr_init_empty(&b);
    oarr_init_empty(&r);
    CK(oarr_zeros_nd_to(0, 1, sh, ND_LAYOUT_F, 0, &a) == OTI_OK);
    CK(oarr_zeros_nd_to(0, 1, sh, ND_LAYOUT_F, 0, &b) == OTI_OK);

    CK(oarr_sum_OO_to(NULL, &b, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_sum_OO_to(&a, NULL, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_sum_OO_to(&a, &b, NULL, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_sub_OO_to(NULL, &b, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_sub_OO_to(&a, NULL, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_sub_OO_to(&a, &b, NULL, g_dhl) == OTI_ERR_ARGUMENT);

    oarr_free(&a);
    oarr_free(&b);
    oarr_free(&r);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------------------------     H3     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
/// Extents whose product overflows int64: a status (shape, size, memory or argument), no abort, and the
/// array stays freeable. Both a wrapping product (2^32+1)(2^32-1) and a plainly huge one.
static int case_h3_reshape_overflow(void){

    oarr_t a;
    int64_t one[1] = {1};
    int64_t wrap[4] = {4294967297LL, 4294967295LL, 4294967297LL, 4294967295LL};
    int64_t huge[2] = {INT64_MAX / 2 + 1, 4};
    int nbad = 0, st;

    oarr_init_empty(&a);
    CK(oarr_zeros_nd_to(0, 1, one, ND_LAYOUT_F, 0, &a) == OTI_OK);

    st = oarr_reshape_root(&a, 4, wrap);
    CK(st < 0);
    st = oarr_reshape_root(&a, 2, huge);
    CK(st < 0);
    // The array is still a valid one-element array.
    CK(oarr_size(&a) == 1);

    oarr_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// A stride of INT64_MIN must not be negated (UB). An axis of extent 2 with that stride is out of any
/// representable span: the conservative answer is 1 (overlap). An axis of extent 1 is dropped first.
static int case_h3_overlap_int64_min(void){

    double buf[8] = {0};
    ndarr_t v, w;
    int nbad = 0;

    nd_init_empty(&v);
    v.data = buf;
    v.dtype = OTI_F64;
    v.ndim = 2;
    v.shape[0] = 2;
    v.shape[1] = 2;
    v.strides[0] = INT64_MIN;
    v.strides[1] = 8;
    CK(nd_internal_overlap(&v) == 1);

    nd_init_empty(&w);
    w.data = buf;
    w.dtype = OTI_F64;
    w.ndim = 2;
    w.shape[0] = 1;
    w.shape[1] = 2;
    w.strides[0] = INT64_MIN;
    w.strides[1] = 8;
    CK(nd_internal_overlap(&w) == 0);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------------------------     H8     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
/// oarr_index_set_o on a read-only array: OTI_ERR_READONLY, and the element is unchanged.
static int case_h8_index_set_readonly(void){

    oarr_t dst;
    int64_t sh[2] = {2, 2}, pos[2] = {0, 1};
    otinum_t e1 = oti_e(0, 1, 1), got = oti_init();
    nd_index_t idx[2] = {{ND_IDX_INT, 0, 0, 0, 0, NULL}, {ND_IDX_INT, 0, 1, 0, 0, NULL}};
    int nbad = 0, st;

    oarr_init_empty(&dst);
    CK(oarr_zeros_nd_to(1, 2, sh, ND_LAYOUT_F, 1, &dst) == OTI_OK);
    dst.blocks.flags &= ~ND_WRITEABLE;

    st = oarr_index_set_o(&dst, 2, idx, &e1);
    CK(st == OTI_ERR_READONLY);
    CK(oarr_get_elem_to(&dst, 2, pos, &got) == DN_OK);
    CK(oti_get_item(0, 1, &got) == 0.0);

    oti_free(&got);
    oti_free(&e1);
    dst.blocks.flags |= ND_WRITEABLE;
    oarr_free(&dst);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// Builds K (2 x 2, one entry (0, 1) = e1) and a 2 x 2 right-hand side u (real 5 at (0, 0), e1 = 7 at
/// (1, 0); order 1 over one base) in the layout asked for. Returns 0 when everything built.
typedef struct {
    lilo_t   lil;
    oarr_t   cval;
    int64_t  indices[1];
    int64_t  indptr[3];
    csro_t   K;
    oarr_t   u;
    otinum_t e1;
} csr_fix_t;

static int csr_fix_build(csr_fix_t* f, int layout){

    int64_t sh[2] = {2, 2};
    int64_t p00[2] = {0, 0}, p10[2] = {1, 0};
    otinum_t v = oti_e(0, 1, 1);
    int bad_ = 0;

    f->lil = lilo_init(2, 2);
    oarr_init_empty(&f->cval);
    oarr_init_empty(&f->u);
    f->e1 = oti_e(0, 1, 1);
    f->indices[0] = 0;
    f->indptr[0] = f->indptr[1] = f->indptr[2] = 0;
    bad_ += lilo_set(&f->lil, 0, 1, &f->e1) != CSRO_OK;
    bad_ += lilo_to_csr(&f->lil, &f->cval, f->indices, f->indptr) != CSRO_OK;
    f->K.p_val = &f->cval;
    f->K.p_indices = f->indices;
    f->K.p_indptr = f->indptr;
    f->K.nrows = 2;
    f->K.ncols = 2;
    bad_ += oarr_zeros_nd_to(1, 2, sh, layout, 1, &f->u) != OTI_OK;
    if (!bad_){
        nd_index_t i00[2] = {{ND_IDX_INT, 0, 0, 0, 0, NULL}, {ND_IDX_INT, 0, 0, 0, 0, NULL}};
        nd_index_t i10[2] = {{ND_IDX_INT, 0, 1, 0, 0, NULL}, {ND_IDX_INT, 0, 0, 0, 0, NULL}};

        oti_set_item(5.0, 0, 0, &v);       // real 5, e1 = 1 (oti_set_item sets the real and a direction)
        bad_ += oarr_index_set_o(&f->u, 2, i00, &v) != DN_OK;
        oti_set_item(7.0, 0, 1, &v);       // e1 = 7
        bad_ += oarr_index_set_o(&f->u, 2, i10, &v) != DN_OK;
    }
    (void)p00;
    (void)p10;
    oti_free(&v);

    return bad_;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void csr_fix_free(csr_fix_t* f){

    f->u.blocks.flags |= ND_WRITEABLE;
    oarr_free(&f->u);
    oarr_free(&f->cval);
    lilo_free(&f->lil);
    oti_free(&f->e1);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// Reads the four e1 coefficients of u (row-major) into v.
static void u_e1(const oarr_t* u, double* v){

    int64_t p[2];
    otinum_t g = oti_init();
    int r, c;

    for (r = 0; r < 2; r++){
        for (c = 0; c < 2; c++){
            p[0] = r;
            p[1] = c;
            oarr_get_elem_to(u, 2, p, &g);
            v[2 * r + c] = oti_get_item(0, 1, &g);
        }
    }
    oti_free(&g);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// csro_solve_rhs on a read-only u (C order, then F order): a read-only status (CSRO_* families return
/// no OTI_ERR_*, so any negative status is accepted: nothing in the CSRO_* list is more specific), and u
/// is unchanged.
static int case_h8_csro_readonly(void){

    int nbad = 0, layout, st;

    for (layout = 0; layout < 2; layout++){
        csr_fix_t f;
        double before[4], after[4];

        CK(csr_fix_build(&f, layout ? ND_LAYOUT_F : ND_LAYOUT_C) == 0);
        u_e1(&f.u, before);
        f.u.blocks.flags &= ~ND_WRITEABLE;
        st = csro_solve_rhs(&f.K, &f.u, 1, g_dhl);
        u_e1(&f.u, after);
        CK(st < 0);
        CK(memcmp(before, after, sizeof(before)) == 0);
        csr_fix_free(&f);
    }

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// csro_solve_rhs on a writeable C-order u: either the same result as the F-order twin (the function
/// reads the layout it is given), or a negative status with u unchanged. Never a silent wrong answer.
static int case_h8_csro_c_order(void){

    csr_fix_t fc, ff;
    double before[4], got[4], want[4];
    int nbad = 0, st;

    CK(csr_fix_build(&ff, ND_LAYOUT_F) == 0);
    CK(csro_solve_rhs(&ff.K, &ff.u, 1, g_dhl) == CSRO_OK);
    u_e1(&ff.u, want);

    CK(csr_fix_build(&fc, ND_LAYOUT_C) == 0);
    u_e1(&fc.u, before);
    st = csro_solve_rhs(&fc.K, &fc.u, 1, g_dhl);
    u_e1(&fc.u, got);
    if (st == CSRO_OK){
        CK(memcmp(got, want, sizeof(got)) == 0);
    } else {
        CK(st < 0);
        CK(memcmp(got, before, sizeof(got)) == 0);
    }
    csr_fix_free(&fc);
    csr_fix_free(&ff);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// arro_set_item on a read-only array: OTI_ERR_READONLY and the element is unchanged.
static int case_h8_arro_set_readonly(void){

    arro_t a = arro_init();
    int64_t sh[2] = {2, 2};
    otinum_t e1 = oti_e(0, 1, 1);
    int nbad = 0, st;

    CK(arro_zeros_nd_to(2, sh, 1, &a) == DN_OK);
    a.elems.flags &= ~ND_WRITEABLE;
    st = arro_set_item(&e1, 0, 0, &a);
    CK(st == OTI_ERR_READONLY);
    CK(arro_get_item_ptr(0, 0, &a) != NULL);
    CK(oti_get_item(0, 1, arro_get_item_ptr(0, 0, &a)) == 0.0);

    oti_free(&e1);
    a.elems.flags |= ND_WRITEABLE;
    arro_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// arro_resize(2, 12) on a (2, 3, 4) array. The 2-D-era resize either refuses (a negative status, the
/// array unchanged) or turns the array into the 2-D (2, 12) one; it must never return DN_OK while
/// keeping the 3-D shape (nrows 2, ncols 12 over a rank-3 descriptor). Rule: headers (aos.h, "On a
/// failure the array is unchanged") and contracts 11.2 (a shape is the descriptor's shape).
static int case_h8_arro_resize_3d(void){

    arro_t a = arro_init();
    int64_t sh3[3] = {2, 3, 4};
    int nbad = 0, st;

    CK(arro_zeros_nd_to(3, sh3, 1, &a) == DN_OK);
    st = arro_resize(2, 12, 1, &a);
    if (st == DN_OK){
        CK(arro_ndim(&a) == 2);
        CK(arro_shape(&a, 0) == 2 && arro_shape(&a, 1) == 12);
    } else {
        CK(st < 0);
        CK(arro_ndim(&a) == 3);
        CK(arro_shape(&a, 0) == 2 && arro_shape(&a, 1) == 3 && arro_shape(&a, 2) == 4);
    }
    arro_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// arro_reshape of a root with a live export: OTI_ERR_BUSY and the shape is unchanged. Rule applied:
/// contracts 7.2 (the layout is fixed while exports live; a shape change is the layout of an AoS root)
/// and the arro_resize header (a shape change is refused while the store is shared by a live export).
static int case_h8_arro_reshape_exported(void){

    arro_t a = arro_init();
    ndarr_t exp;
    int64_t sh3[3] = {2, 3, 4}, sh2[2] = {4, 6};
    int nbad = 0, st;

    CK(arro_zeros_nd_to(3, sh3, 1, &a) == DN_OK);
    nd_init_empty(&exp);
    CK(nd_export(&a.elems, 0, &exp) == OTI_OK);
    st = arro_reshape(2, sh2, &a);
    CK(st == OTI_ERR_BUSY);
    CK(arro_ndim(&a) == 3);
    CK(arro_shape(&a, 0) == 2 && arro_shape(&a, 1) == 3 && arro_shape(&a, 2) == 4);
    nd_release(&exp);
    // With the export released the same call is accepted.
    CK(arro_reshape(2, sh2, &a) == DN_OK);
    CK(arro_ndim(&a) == 2);
    arro_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------------------------     H9     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

/// A (2, 3, 4) array over 2 bases (order 1): element [1, 0, 3] holds 5 + 2 e2, the others are 0.
static int build_3d(oarr_t* a){

    int64_t sh[3] = {2, 3, 4}, m[3] = {1, 0, 3};
    int bad_ = 0;

    oarr_init_empty(a);
    bad_ += oarr_zeros_nd_to(2, 3, sh, ND_LAYOUT_C, 1, a) != OTI_OK;
    if (!bad_){
        coeff_t* p = oarr_data(a) + 0;
        int64_t off0 = m[0] * a->blocks.strides[1] + m[1] * a->blocks.strides[2]
                       + m[2] * a->blocks.strides[3];

        p[off0] = 5.0;                                          // real block
        p[a->blocks.strides[0] + off0] = 0.0;                   // direction e1
        p[2 * a->blocks.strides[0] + off0] = 2.0;               // direction e2 (global index 1, order 1)
        oarr_set_act_order(a, 1);
    }

    return bad_;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// oarr_get_all_ims_to on a (2, 3, 4) array. The helper is 2-D-era (its out layout is (ndirs, nrows,
/// ncols)); the contracts say nothing about n-D, so the test accepts exactly two outcomes: a negative
/// shape status (array unchanged), or DN_OK with the n-D result, out[d, i, j, k] over the C-order shape
/// (the one nonzero derivative, 2 for direction e2 at element [1, 0, 3], lands at that element's
/// coordinates and nowhere else) and the array's shape unchanged.
static int case_h9_get_all_ims_3d(void){

    oarr_t a;
    int nbad = 0, st;
    int64_t nel = 24, d, e, nonzero = 0, at_d = -1, at_e = -1;
    coeff_t* out;
    int64_t ndirs = 3;   // C(nbasis + order, order) = 3 positions for nbasis 2, order 1

    CK(build_3d(&a) == 0);
    // Layout of matso.get_all_ims(nbasis = 2, order = 1, derivs): C(2 + 1, 1) = 3 positions (the real
    // block at 0, directions e1, e2 at 1, 2) or, with derivs, the derivative positions only: allocate
    // for the larger and read what the function documents.
    out = (coeff_t*)calloc((size_t)(ndirs * nel + 64), sizeof(coeff_t));
    CK(out != NULL);
    st = oarr_get_all_ims_to(&a, 2, 1, 1, out);
    if (st == DN_OK){
        CK(oarr_ndim(&a) == 3 && oarr_shape(&a, 0) == 2 && oarr_shape(&a, 1) == 3
           && oarr_shape(&a, 2) == 4);
        for (d = 1; d < ndirs; d++){      // position 0 is the real part (documented, also with derivs)
            for (e = 0; e < nel; e++){
                if (out[d * nel + e] != 0.0){
                    nonzero++;
                    at_d = d;
                    at_e = e;
                }
            }
        }
        // Element [1, 0, 3] in C order is 1 * 12 + 0 * 4 + 3 = 15.
        CK(nonzero == 1);
        CK(at_e == 15);
        CK(at_d >= 0 && out[at_d * nel + at_e] == 2.0);
    } else {
        CK(st < 0);
        CK(oarr_ndim(&a) == 3 && oarr_shape(&a, 0) == 2 && oarr_shape(&a, 1) == 3
           && oarr_shape(&a, 2) == 4);
    }
    free(out);
    oarr_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// oarr_add_order_im_array on a (2, 3, 4) array: the array keeps its shape. Either a negative shape
/// status with nothing added, or DN_OK with the value added at the right element (C-order position
/// (r, c) of the matricized (2, 12) view is element [r, c / 4, c % 4]), the shape (2, 3, 4) unchanged.
static int case_h9_add_order_im_3d(void){

    oarr_t a;
    int nbad = 0, st;
    int64_t nel = 24, i;
    coeff_t* vals = (coeff_t*)calloc((size_t)(nel * 3), sizeof(coeff_t));   // 2 x (12 * 3), width 3
    otinum_t got = oti_init();
    int64_t p[3] = {0, 2, 1};

    CK(vals != NULL);
    oarr_init_empty(&a);
    {
        int64_t sh[3] = {2, 3, 4};
        // No bases and order 0: the call has to grow the layout (the path that reserves nrows x ncols).
        CK(oarr_zeros_nd_to(0, 3, sh, ND_LAYOUT_C, 0, &a) == OTI_OK);
    }
    // vals[r, c + ncols * g] with ncols = 12: element (r, c) = (0, 9) is [0, 2, 1]; direction g = 1 (e2).
    for (i = 0; i < nel * 3; i++){
        vals[i] = 0.0;
    }
    vals[0 * 36 + 9 + 12 * 1] = 3.0;
    st = oarr_add_order_im_array(1, vals, 3, &a);
    if (st == DN_OK){
        CK(oarr_ndim(&a) == 3 && oarr_shape(&a, 0) == 2 && oarr_shape(&a, 1) == 3
           && oarr_shape(&a, 2) == 4);
        CK(oarr_get_elem_to(&a, 3, p, &got) == DN_OK);
        CK(oti_get_item(1, 1, &got) == 3.0);       // e2, order 1
        CK(oti_get_item(0, 1, &got) == 0.0);       // e1
    } else {
        CK(st < 0);
        CK(oarr_ndim(&a) == 3 && oarr_shape(&a, 0) == 2 && oarr_shape(&a, 1) == 3
           && oarr_shape(&a, 2) == 4);
    }
    oti_free(&got);
    free(vals);
    oarr_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------------------------     M2     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
/// nd_binary_scalar_to((1,), scalar, out = (5,)): the out has not the broadcast shape of the inputs
/// ((1,)), so contracts 3.4 gives OTI_ERR_SHAPE for the contiguous and the strided out alike.
static int case_m2_out_shape(void){

    ndarr_t a, out_c, big10, view_s;
    int64_t n1 = 1, n5 = 5, n10 = 10;
    nd_index_t sl = {ND_IDX_SLICE, ND_HAS_STEP, 0, 0, 2, NULL};
    int nbad = 0, st_c, st_s;

    nd_init_empty(&a);
    nd_init_empty(&out_c);
    nd_init_empty(&big10);
    nd_init_empty(&view_s);
    CK(nd_alloc(NULL, OTI_F64, 1, &n1, ND_LAYOUT_C, 0, &a) == OTI_OK);
    CK(nd_alloc(NULL, OTI_F64, 1, &n5, ND_LAYOUT_C, 0, &out_c) == OTI_OK);
    CK(nd_alloc(NULL, OTI_F64, 1, &n10, ND_LAYOUT_C, 0, &big10) == OTI_OK);
    ((double*)a.data)[0] = 3.0;
    CK(nd_view_index(&big10, 1, &sl, &view_s) == OTI_OK);          // a (5,) view with stride 2

    st_c = nd_binary_scalar_to(NULL, ND_OP_ADD, &a, 2.0, 0, &out_c);
    st_s = nd_binary_scalar_to(NULL, ND_OP_ADD, &a, 2.0, 0, &view_s);
    CK(st_c == OTI_ERR_SHAPE);
    CK(st_s == OTI_ERR_SHAPE);
    CK(st_c == st_s);

    nd_release(&view_s);
    nd_release(&a);
    nd_release(&out_c);
    nd_release(&big10);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// Removed (nd-core's note, accepted): nd_view_index on a malformed descriptor and
// nd_view_broadcast_to with out == src assert in OTI_ND_DEBUG by design (contracts 1.1 and 1.4);
// they are not defects.


// -------------------------------------------------------------------------------------------------------
// ------------------------------------------------     M6     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
/// n_items * ns_per_item overflows a double: the loop is hugely expensive, so the plan must choose
/// parallel workers. Its contract (exec.h) is 0 = serial, otherwise 2 .. max workers ("never 1"), so
/// the test asks for >= 2 whenever the machine offers two workers (the brief's ">= 1" means "not
/// serial").
static int case_m6_exec_plan(void){

    int nbad = 0;
    int32_t wmax = oti_exec_max_workers(NULL);

    if (wmax >= 2){
        CK(oti_exec_plan(NULL, 1000000000LL, 2, 1e300) >= 2);
        CK(oti_exec_plan(NULL, INT64_MAX, 1, 1e300) >= 2);
    } else {
        printf("    (one worker only: the check is vacuous here)\n");
    }
    CK(oti_exec_plan(NULL, 1000000000LL, 2, 1e300) <= (wmax >= 2 ? wmax : 0));

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ----------------------------------     DECISIONS OF 2026-11-14     ------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
/// Decision 2 (the documented limit): A = A0 + B1 e1, trc 4, with A0 = [[1, 1], [1, 1 + 1e-10]] (+ I_2)
/// of condition number about 1e10 and B1 = [[0, 1], [1, 0]] (+ I_2). With d = (1 + 1e-10) - 1 as stored,
///   det = d + (2 d - 2) e1 + (d - 5) e1^2 - 4 e1^3 - e1^4.
/// OARR_DET_EXACT gives these to 1e-9 relative. The default mode is only required to return DN_OK: its
/// value is NOT asserted, it is the documented limit of the real-LU series for ill-conditioned input.
static int case_d2_det_ill_conditioned(void){

    oarr_t a;
    otinum_t d = oti_init();
    int64_t sh[2] = {4, 4}, m[2];
    double delta, want[5], got[5];
    int nbad = 0, st, p, i, j;

    oarr_init_empty(&a);
    CK(oarr_zeros_nd_to(1, 2, sh, ND_LAYOUT_F, 4, &a) == OTI_OK);
    for (i = 0; i < 4; i++){
        for (j = 0; j < 4; j++){
            double a0 = (i == j && i >= 2) ? 1.0 : 0.0, b1 = a0;

            if (i < 2 && j < 2){
                a0 = 1.0;
                b1 = (i != j) ? 1.0 : 0.0;
            }
            m[0] = i;
            m[1] = j;
            *(oarr_data(&a) + i * a.blocks.strides[1] + j * a.blocks.strides[2]) = a0;
            *(oarr_data(&a) + 1 * a.blocks.strides[0] + i * a.blocks.strides[1]
              + j * a.blocks.strides[2]) = b1;
        }
    }
    *(oarr_data(&a) + 1 * a.blocks.strides[1] + 1 * a.blocks.strides[2]) = 1.0 + 1e-10;
    oarr_set_act_order(&a, 4);
    delta = (1.0 + 1e-10) - 1.0;
    want[0] = delta;
    want[1] = 2.0 * delta - 2.0;
    want[2] = delta - 5.0;
    want[3] = -4.0;
    want[4] = -1.0;

    st = oarr_det_ex_to(&a, OARR_DET_EXACT, &d, g_dhl);
    CK(st == OTI_OK);
    got[0] = d.re;
    for (p = 1; p <= 4; p++){
        got[p] = (d.nact >= 1 && d.trc_order >= p) ? d.p_im[p - 1] : 0.0;
    }
    for (p = 0; p <= 4; p++){
        CK(fabs(got[p] - want[p]) <= 1e-9 * fabs(want[p]));
    }
    oti_free(&d);

    d = oti_init();
    st = oarr_det_ex_to(&a, OARR_DET_ERROR, &d, g_dhl);
    CK(st == OTI_OK);                 // the value is not asserted (documented limit)
    oti_free(&d);
    oarr_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// Decision 3 (documented): a product whose left operand has an all-zero imaginary block gives 0 in that
/// block even where the right operand holds inf: the pair (A_e1, B_real) is skipped, so 0 * inf is
/// never formed. A = 2 + 0 e1 and B = inf + 0 e1 at every element: re = inf, e1 = A0 B1 + A1 B0 = 0.
static int case_d3_zero_skip_documented(void){

    oarr_t a, b, r;
    int nbad = 0, st;
    int64_t i, n = 8;

    oarr_init_empty(&a);
    oarr_init_empty(&b);
    oarr_init_empty(&r);
    CK(oarr_zeros_to(1, n, 1, 1, &a) == OTI_OK);
    CK(oarr_zeros_to(1, n, 1, 1, &b) == OTI_OK);
    oarr_set_act_order(&a, 1);
    oarr_set_act_order(&b, 1);
    for (i = 0; i < n; i++){
        oarr_data(&a)[i] = 2.0;
        oarr_data(&b)[i] = INFINITY;
    }
    st = oarr_mul_OO_to(&a, &b, &r, g_dhl);
    CK(st == OTI_OK);
    for (i = 0; i < n; i++){
        CK(isinf(oarr_data(&r)[i]));
        CK(oarr_data(&r)[oarr_bstride(&r) + i] == 0.0);
    }
    oarr_free(&a);
    oarr_free(&b);
    oarr_free(&r);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------



// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ROUND 2     -----------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
/// Element (i, j) of block b of a rank-2 root, through the strides.
static coeff_t* el2(const oarr_t* a, int b, int i, int j){

    return oarr_data(a) + (int64_t)b * a->blocks.strides[0] + i * a->blocks.strides[1]
           + j * a->blocks.strides[2];

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// n x n real matrix (row-major vals), nact 1, trc 1, no imaginary part. Returns 0 when built.
static int mat_real(oarr_t* a, int n, const double* vals){

    int64_t sh[2] = {n, n};
    int i, j, bad_;

    oarr_init_empty(a);
    bad_ = oarr_zeros_nd_to(1, 2, sh, ND_LAYOUT_F, 1, a) != OTI_OK;
    for (i = 0; !bad_ && i < n; i++){
        for (j = 0; j < n; j++){
            *el2(a, 0, i, j) = vals[i * n + j];
        }
    }

    return bad_;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// R2 dense 1: the scalar-array entries with a NULL scalar return OTI_ERR_ARGUMENT.
static int case_r2_null_scalar(void){

    oarr_t a, r;
    int64_t sh[1] = {2};
    int nbad = 0;

    oarr_init_empty(&a);
    oarr_init_empty(&r);
    CK(oarr_zeros_nd_to(1, 1, sh, ND_LAYOUT_F, 1, &a) == OTI_OK);
    CK(oarr_sum_oO_to(NULL, &a, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_sub_oO_to(NULL, &a, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_sub_Oo_to(&a, NULL, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_mul_oO_to(NULL, &a, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_div_oO_to(NULL, &a, &r, g_dhl) == OTI_ERR_ARGUMENT);
    CK(oarr_div_Oo_to(&a, NULL, &r, g_dhl) == OTI_ERR_ARGUMENT);
    oarr_free(&a);
    oarr_free(&r);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// R2 dense 2: the exact determinant of the 1 x 1 matrix [1e-200 + 1e200 e1] is itself: no coefficient
/// may be rescaled into inf (the power-of-two scaling by the real parts alone destroyed it).
static int case_r2_bird_1x1(void){

    oarr_t a;
    otinum_t d = oti_init();
    int nbad = 0, st;

    CK(mat_real(&a, 1, (const double[]){1e-200}) == 0);
    *el2(&a, 1, 0, 0) = 1e200;
    oarr_set_act_order(&a, 1);
    st = oarr_det_ex_to(&a, OARR_DET_EXACT, &d, g_dhl);
    CK(st == OTI_OK);
    CK(d.re == 1e-200);
    CK(d.nact >= 1 && d.trc_order >= 1 && d.p_im[0] == 1e200);
    oti_free(&d);
    oarr_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// Default-mode det of a matrix at n = 2, 3: status for the rule the LU applies (an exactly zero pivot).
/// kind 0: diag(c, c(, c)) with c = 1e-200, nonsingular but its real determinant underflows to 0: OK;
/// kind 1: diag(0, 1); kind 2: [[1, 2], [2, 4]] (n = 2 only): singular, status > 0.
static int det_default_status(int kind, int n, int route){

    double v[9] = {0};
    oarr_t a, s, r;
    otinum_t d = oti_init();
    feoarr_t fe = fearr_init(), fd = fearr_init();
    int64_t sh3[3] = {1, n, n}, m3[3];
    int i, j, st = -99;

    if (kind == 0){
        for (i = 0; i < n; i++) v[i * n + i] = 1e-200;
    } else if (kind == 1){
        v[0] = 0.0;
        for (i = 1; i < n; i++) v[i * n + i] = 1.0;
    } else {
        v[0] = 1; v[1] = 2; v[2] = 2; v[3] = 4;
    }
    if (mat_real(&a, n, v) != 0){
        return -98;
    }
    oarr_init_empty(&s);
    oarr_init_empty(&r);
    if (route == 0){
        st = oarr_det_ex_to(&a, OARR_DET_ERROR, &d, g_dhl);
    } else if (route == 1){
        if (oarr_zeros_nd_to(1, 3, sh3, ND_LAYOUT_F, 1, &s) != OTI_OK){
            return -97;
        }
        for (i = 0; i < n; i++){
            for (j = 0; j < n; j++){
                m3[0] = 0; m3[1] = i; m3[2] = j;
                *(oarr_data(&s) + m3[0] * s.blocks.strides[1] + i * s.blocks.strides[2]
                  + j * s.blocks.strides[3]) = v[i * n + j];   // blocks: (nblocks, batch, row, col)
            }
        }
        st = oarr_det_nd_to(&s, OARR_DET_ERROR, &r, g_dhl);
    } else {
        if (fearr_zeros_to(1, (uint64_t)n, (uint64_t)n, 1, 1, &fe) != DN_OK
            || fearr_set_ip(&a, 0, &fe) != DN_OK){
            return -96;
        }
        st = fearr_det_ex_to(&fe, OARR_DET_ERROR, &fd, g_dhl);
    }
    oti_free(&d);
    oarr_free(&a);
    oarr_free(&s);
    oarr_free(&r);
    fearr_free(&fe);
    fearr_free(&fd);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// R2 dense 3: "exactly singular" in the default mode of det at n <= 3 means an exactly zero pivot of the
/// real part's LU, as at n >= 4. Routes: oarr_det_ex_to, oarr_det_nd_to, fearr_det_ex_to.
static int case_r2_det_underflow_vs_singular(void){

    int nbad = 0, route, n;

    for (route = 0; route < 3; route++){
        for (n = 2; n <= 3; n++){
            CK(det_default_status(0, n, route) == OTI_OK);     // nonsingular, det underflows
            CK(det_default_status(1, n, route) > 0);           // diag(0, 1, ...)
        }
        CK(det_default_status(2, 2, route) > 0);               // [[1, 2], [2, 4]]
    }

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// Gauss results (dense item 4): which = 0 fearr_det_to into a 1 x 1 res, 1 fearr_transpose_to, 2
/// fearr_matmul_FF_to (res is both operands; both 2 x 2). The operand holds diag(2, 3) at the one
/// point. A read-only res:
/// OTI_ERR_READONLY, value untouched. A res with a live export: OTI_ERR_BUSY, or written in place (the
/// export sees the new value and the buffer is the same); never status 0 with the export detached.
static int gauss_res_case(int which, int mode){

    feoarr_t fe = fearr_init(), res = fearr_init();
    oarr_t a;
    ndarr_t ex;
    double want = (which == 0) ? 6.0 : (which == 1) ? 2.0 : 4.0;
    uint64_t rn = (which == 0) ? 1 : 2;
    double init = 77.0;
    int nbad = 0, st;

    CK(mat_real(&a, 2, (const double[]){2.0, 0.0, 0.0, 3.0}) == 0);
    CK(fearr_zeros_to(1, 2, 2, 1, 1, &fe) == DN_OK);
    CK(fearr_set_ip(&a, 0, &fe) == DN_OK);
    CK(fearr_zeros_to(1, rn, rn, 1, 1, &res) == DN_OK);
    if (which == 2){
        CK(fearr_set_ip(&a, 0, &res) == DN_OK);   // res holds diag(2, 3) and is also both operands
        init = 2.0;
    }
    oarr_data(&res.arr)[0] = init;
    nd_init_empty(&ex);

    if (mode == 0){
        res.arr.blocks.flags &= ~ND_WRITEABLE;
    } else {
        CK(nd_export(&res.arr.blocks, 0, &ex) == OTI_OK);
    }
    if (which == 0){
        st = fearr_det_to(&fe, &res, g_dhl);
    } else if (which == 1){
        st = fearr_transpose_to(&fe, &res);
    } else {
        st = fearr_matmul_FF_to(&res, &res, &res, g_dhl);   // res aliases both operands
    }
    if (mode == 0){
        CK(st == OTI_ERR_READONLY);
        CK(oarr_data(&res.arr)[0] == init);
        res.arr.blocks.flags |= ND_WRITEABLE;
    } else if (st == OTI_OK){
        CK(ex.data == res.arr.blocks.data);
        CK(((double*)ex.data)[0] == want);
    } else {
        CK(st == OTI_ERR_BUSY);
        CK(((double*)ex.data)[0] == init);
    }
    if (mode != 0){
        nd_release(&ex);
    }
    fearr_free(&res);
    fearr_free(&fe);
    oarr_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


static int case_r2_gauss_det_ro(void){ return gauss_res_case(0, 0); }
static int case_r2_gauss_det_export(void){ return gauss_res_case(0, 1); }
static int case_r2_gauss_transpose_ro(void){ return gauss_res_case(1, 0); }
static int case_r2_gauss_transpose_export(void){ return gauss_res_case(1, 1); }
static int case_r2_gauss_matmul_ro(void){ return gauss_res_case(2, 0); }
static int case_r2_gauss_matmul_export(void){ return gauss_res_case(2, 1); }


// *******************************************************************************************************
/// R2 py 1 (C level): a semi-sparse file whose truncation order is 200 > _MAXORDER_OTI (150) is refused
/// by
/// the readers (scalar, SoA and AoS) with a negative status, as dense's reader does (io.c: trc_order >
/// _MAXORDER_OTI), instead of returning an object whose functions overflow a 151-entry stack buffer.
static int case_r2_ss_read_order200(void){

    const char* dir = getenv("TMPDIR");
    char path[512];
    bases_t base = 1;
    ssotinum_t x;
    oarrss_t oa;
    arrss_t aa;
    int nbad = 0, st;

    snprintf(path, sizeof(path), "%s/w5b_ord200_%d.ots", dir != NULL ? dir : ".", (int)getpid());

    {
        FILE* fp;
        uint8_t bad_ord = 200;

        x = ssoti_create_empty(&base, 1, 1);
        x.re = 1.0;
        CK(ssoti_save(path, &x) == 0);
        ssoti_free(&x);
        fp = fopen(path, "r+b");
        CK(fp != NULL);
        if (fp != NULL){
            CK(fseek(fp, 10, SEEK_SET) == 0);
            CK(fwrite(&bad_ord, 1, 1, fp) == 1);
            fclose(fp);
        }
    }
    st = ssoti_read(path, &x);
    CK(st < 0);
    if (st == 0){
        ssoti_free(&x);
    }

    {
        FILE* fp;
        uint8_t bad_ord = 200;

        oa = oarrss_zeros(&base, 1, 1, 1, 1);
        CK(oarrss_save(path, &oa) == 0);
        oarrss_free(&oa);
        fp = fopen(path, "r+b");
        CK(fp != NULL);
        if (fp != NULL){
            CK(fseek(fp, 10, SEEK_SET) == 0);
            CK(fwrite(&bad_ord, 1, 1, fp) == 1);
            fclose(fp);
        }
    }
    st = oarrss_read(path, &oa);
    CK(st < 0);
    if (st == 0){
        oarrss_free(&oa);
    }

    {
        FILE* fp;
        uint8_t bad_ord = 200;

        aa = arrss_zeros(1, 1, 1);
        CK(arrss_save(path, &aa) == 0);
        arrss_free(&aa);
        fp = fopen(path, "r+b");
        CK(fp != NULL);
        if (fp != NULL){
            CK(fseek(fp, 10, SEEK_SET) == 0);
            CK(fwrite(&bad_ord, 1, 1, fp) == 1);
            fclose(fp);
        }
    }
    st = arrss_read(path, &aa);
    CK(st < 0);
    if (st == 0){
        arrss_free(&aa);
    }
    remove(path);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------



// *******************************************************************************************************
/// R3b dense (agy R2-M4): growing a read-only Gauss array or dense root is OTI_ERR_READONLY and changes
/// nothing; a request the array already satisfies is DN_OK (header of fearr_grow).
static int case_r3b_grow_readonly(void){

    feoarr_t g = fearr_init();
    oarr_t a;
    int64_t sh[2] = {2, 2};
    int nbad = 0, st;

    CK(fearr_zeros_to(1, 2, 2, 1, 1, &g) == DN_OK);
    g.arr.blocks.flags &= ~ND_WRITEABLE;
    st = fearr_grow(2, 2, &g);
    CK(st == OTI_ERR_READONLY);
    CK(oarr_nact(&g.arr) == 1 && oarr_trc_order(&g.arr) == 1);
    CK(fearr_grow(1, 1, &g) == DN_OK);                  // already satisfied: nothing to write
    g.arr.blocks.flags |= ND_WRITEABLE;
    fearr_free(&g);

    oarr_init_empty(&a);
    CK(oarr_zeros_nd_to(1, 2, sh, ND_LAYOUT_F, 1, &a) == OTI_OK);
    a.blocks.flags &= ~ND_WRITEABLE;
    st = oarr_grow_layout(&a, 2, 2);
    CK(st == OTI_ERR_READONLY);
    CK(oarr_nact(&a) == 1 && oarr_trc_order(&a) == 1);
    a.blocks.flags |= ND_WRITEABLE;
    oarr_free(&a);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
/// R3b dense (agy R2-M4): fearr_zeros_to into a read-only res is OTI_ERR_READONLY (value untouched); into
/// an exported res of the same layout it writes in place (status 0, the export sees the zeros, same
/// buffer); into an exported res of another shape it is OTI_ERR_BUSY with the value untouched. These are
/// the statuses dngs_store gives the other Gauss _to functions.
static int case_r3b_gauss_zeros_dest(void){

    feoarr_t res = fearr_init();
    ndarr_t ex;
    int nbad = 0, st;

    CK(fearr_zeros_to(1, 2, 2, 2, 1, &res) == DN_OK);
    oarr_data(&res.arr)[0] = 77.0;
    res.arr.blocks.flags &= ~ND_WRITEABLE;
    st = fearr_zeros_to(1, 2, 2, 2, 1, &res);
    CK(st == OTI_ERR_READONLY);
    CK(oarr_data(&res.arr)[0] == 77.0);
    res.arr.blocks.flags |= ND_WRITEABLE;

    nd_init_empty(&ex);
    CK(nd_export(&res.arr.blocks, 0, &ex) == OTI_OK);
    st = fearr_zeros_to(1, 2, 2, 2, 1, &res);
    CK(st == OTI_OK);
    CK(ex.data == res.arr.blocks.data);
    CK(((double*)ex.data)[0] == 0.0);
    oarr_data(&res.arr)[0] = 77.0;
    st = fearr_zeros_to(1, 3, 2, 2, 1, &res);
    CK(st == OTI_ERR_BUSY);
    CK(((double*)ex.data)[0] == 77.0);
    CK(fearr_nrows(&res) == 2);
    nd_release(&ex);
    fearr_free(&res);

    return nbad;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load(NULL, &g_dhl);

    run_case("H2 oarr_sum_OO_to / oarr_sub_OO_to NULL operands: OTI_ERR_ARGUMENT", case_h2_null_operands);
    run_case("H3 oarr_reshape_root overflowing extents: a status, no abort", case_h3_reshape_overflow);
    run_case("H3 nd_internal_overlap stride INT64_MIN: defined (UBSan clean)", case_h3_overlap_int64_min);
    run_case("H8 oarr_index_set_o on a read-only array: OTI_ERR_READONLY, nothing written",
             case_h8_index_set_readonly);
    run_case("H8 csro_solve_rhs on a read-only u: error status, u unchanged", case_h8_csro_readonly);
    run_case("H8 csro_solve_rhs on a writeable C-order u: correct or refused", case_h8_csro_c_order);
    run_case("H8 arro_set_item on a read-only array: OTI_ERR_READONLY, nothing written",
             case_h8_arro_set_readonly);
    run_case("H8 arro_resize(2, 12) of a (2, 3, 4) array: coherent shape", case_h8_arro_resize_3d);
    run_case("H8 arro_reshape of an exported root: OTI_ERR_BUSY, shape unchanged",
             case_h8_arro_reshape_exported);
    run_case("H9 oarr_get_all_ims_to on a (2, 3, 4) array: n-D result or a clean status",
             case_h9_get_all_ims_3d);
    run_case("H9 oarr_add_order_im_array on a (2, 3, 4) array: shape kept, n-D result or a clean status",
             case_h9_add_order_im_3d);
    run_case("M2 nd_binary_scalar_to (1,) + scalar into (5,): OTI_ERR_SHAPE contiguous and strided",
             case_m2_out_shape);
    run_case("M6 oti_exec_plan with an overflowing cost estimate: >= 1 worker", case_m6_exec_plan);
    run_case("D2 det n = 4, kappa 1e10: exact mode to 1e-9, default mode DN_OK",
             case_d2_det_ill_conditioned);
    run_case("D3 zero-skip documented: 0 * inf in a skipped block gives 0", case_d3_zero_skip_documented);

    run_case("R2 NULL scalar in oarr_{sum,sub,mul,div}_{oO,Oo}_to: OTI_ERR_ARGUMENT",
             case_r2_null_scalar);
    run_case("R2 exact det of [1e-200 + 1e200 e1] keeps its coefficients", case_r2_bird_1x1);
    run_case("R2 det n <= 3 default mode: underflow is not singular, zero pivot is",
             case_r2_det_underflow_vs_singular);
    run_case("R2 fearr_det_to into a read-only res: OTI_ERR_READONLY", case_r2_gauss_det_ro);
    run_case("R2 fearr_det_to into an exported res: in place or OTI_ERR_BUSY", case_r2_gauss_det_export);
    run_case("R2 fearr_transpose_to into a read-only res", case_r2_gauss_transpose_ro);
    run_case("R2 fearr_transpose_to into an exported res", case_r2_gauss_transpose_export);
    run_case("R2 fearr_matmul_FF_to into a read-only res", case_r2_gauss_matmul_ro);
    run_case("R2 fearr_matmul_FF_to into an exported res", case_r2_gauss_matmul_export);
    run_case("R2 semi-sparse readers refuse trc_order 200", case_r2_ss_read_order200);
    run_case("R3b fearr_grow / oarr_grow_layout on a read-only array: OTI_ERR_READONLY",
             case_r3b_grow_readonly);
    run_case("R3b fearr_zeros_to into a read-only / exported res: READONLY, in place, BUSY",
             case_r3b_gauss_zeros_dest);

    dhelp_free(&g_dhl);
    if (n_failed){
        fprintf(stderr, "%d review test(s) failed.\n", n_failed);
        return 1;
    }
    printf("review w5b tests passed.\n");

    return 0;

}
// -------------------------------------------------------------------------------------------------------
