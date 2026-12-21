/* One static combination of tests/c/test_static_array.c: included with ST_K (bases) and ST_P (order)
 * defined; defines case_<K>n<P>(dhl). No include guard on purpose. */

#ifndef ST_CASE_MACROS
#define ST_CASE_MACROS
#define ST_P5_(a, b, c, d, e) a##b##c##d##_##e
#define ST_P5(a, b, c, d, e) ST_P5_(a, b, c, d, e)
#define ST_P4_(a, b, c, d) a##b##c##d
#define ST_P4(a, b, c, d) ST_P4_(a, b, c, d)
#define SA(x) ST_P5(oarrm, ST_K, n, ST_P, x)
#define SN(x) ST_P5(onumm, ST_K, n, ST_P, x)
#define SF(x) ST_P5(feoarrm, ST_K, n, ST_P, x)
#define SFN(x) ST_P5(feonumm, ST_K, n, ST_P, x)
#define L(x) ST_P5(st, ST_K, n, ST_P, x)
#define ST_CASE ST_P4(case_, ST_K, n, ST_P)
#define ST_STR_(x) #x
#define ST_STR(x) ST_STR_(x)
#define ST_NAME "m" ST_STR(ST_K) "n" ST_STR(ST_P)
#define ST_NBLK ((int64_t)(sizeof(SN(t)) / sizeof(coeff_t)))
#endif

typedef void (*L(unary_t))(SA(t)*, SA(t)*);
typedef void (*L(sunary_t))(SN(t)*, SN(t)*);
typedef int (*L(dunary_t))(const oarr_t*, oarr_t*, dhelpl_t);


// *******************************************************************************************************
// Fills every block: the real part in [lo, hi), the directions in [-0.3, 0.3).
static void L(fill)(SA(t)* a, double lo, double hi){

    int64_t d;
    uint64_t e;

    for (d = 0; d < ST_NBLK; d++){

        for (e = 0; e < oarr_size(a); e++){
            oarr_data(a)[d * oarr_bstride(a) + e] = (d == 0) ? rnd(lo, hi) : rnd(-0.3, 0.3);
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A random static array, nrows x ncols.
static SA(t) L(rand)(uint64_t nrows, uint64_t ncols, double lo, double hi){

    SA(t) a = SA(zeros)(nrows, ncols);

    L(fill)(&a, lo, hi);

    return a;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A random static scalar.
static SN(t) L(rnum)(void){

    SN(t) x;
    coeff_t* c = (coeff_t*)&x;
    int64_t d;

    for (d = 0; d < ST_NBLK; d++){
        c[d] = (d == 0) ? rnd(0.4, 0.9) : rnd(-0.3, 0.3);
    }

    return x;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The dense scalar of a static scalar (element (0, 0) of a 1 x 1 array).
static otinum_t L(dense_num)(SN(t)* x){

    SA(t) a = SA(zeros)(1, 1);
    otinum_t res = oti_init();

    SA(set_item_ij_o)(x, 0, 0, &a);
    oarr_get_item_to(0, 0, &a, &res);
    SA(free)(&a);

    return res;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Compares a static scalar with a dense one (nact ST_K, trc ST_P).
static int L(same_num)(SN(t)* got, const otinum_t* want, double tol){

    coeff_t w[ST_NBLK];
    int64_t d;

    if (want->nact != ST_K || want->trc_order != ST_P){
        return 0;
    }

    w[0] = want->re;

    for (d = 1; d < ST_NBLK; d++){
        w[d] = want->p_im[d - 1];
    }

    return same_coeffs((const coeff_t*)got, w, (uint64_t)ST_NBLK, 1, 1, tol);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Every element of got equals f(element of a), bit for bit (the gather / scalar / scatter path); got
// was a zero array before the call.
static int L(elementwise)(SA(t)* a, SA(t)* got, L(sunary_t) f){

    uint64_t i, j;
    SN(t) x, r, g;

    for (i = 0; i < oarr_nrows(a); i++){

        for (j = 0; j < oarr_ncols(a); j++){

            x = SA(get_item_ij)(a, i, j);
            g = SA(get_item_ij)(got, i, j);
            memset(&r, 0, sizeof(r));
            f(&x, &r);

            if (!same_coeffs((coeff_t*)&g, (coeff_t*)&r, (uint64_t)ST_NBLK, 1, 1, 0.0)){
                return 0;
            }

        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// One function: static array vs static scalar (bits) and vs dense (tolerance). maxp is the highest
// order the static scalar computes (its derivative table, src/c/real/function_derivatives.c): above
// it the 1.x scalar reads an uninitialized array (a known defect), so the checks are skipped.
static void L(function)(const char* name, SA(t)* a, L(unary_t) fa, L(sunary_t) fs, L(dunary_t) fd,
                        int maxp, dhelpl_t dhl){

    char label[160];
    SA(t) r;
    oarr_t d = oarr_init();

    if (ST_P > maxp){
        printf("skipped: %s %s (static scalar derivatives stop at order %d)\n", ST_NAME, name, maxp);
        return;
    }

    r = SA(zeros)(oarr_nrows(a), oarr_ncols(a));

    fa(a, &r);
    snprintf(label, sizeof(label), "%s %s: static scalar, element by element", ST_NAME, name);
    check(L(elementwise)(a, &r, fs) && fixed_layout(&r, ST_K, ST_P), label);

    if (fd != NULL){

        snprintf(label, sizeof(label), "%s %s: dense", ST_NAME, name);
        check(fd(a, &d, dhl) == DN_OK && same_arrays(&r, &d, ST_NBLK, TOL_ORDER), label);

    }

    oarr_free(&d);
    SA(free)(&r);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// logb(x, 2) with the unary signature (static scalar).
static void L(s_logb2)(SN(t)* x, SN(t)* r){

    SN(logb_to)(x, 2.0, r);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// x^3 with the unary signature (static scalar).
static void L(s_pow3)(SN(t)* x, SN(t)* r){

    SN(pow_to)(x, 3.0, r);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// logb(x, 2) with the unary signature (static array).
static void L(a_logb2)(SA(t)* x, SA(t)* r){

    SA(logb_to)(x, 2.0, r);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// x^3 with the unary signature (static array).
static void L(a_pow3)(SA(t)* x, SA(t)* r){

    SA(pow_to)(x, 3.0, r);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// x^3 with the unary signature (dense).
static int L(d_pow3)(const oarr_t* x, oarr_t* r, dhelpl_t dhl){

    return oarr_pow_to(x, 3.0, r, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Elementwise algebra.
static void L(algebra)(dhelpl_t dhl){

    char label[160];
    SA(t) A = L(rand)(3, 4, 0.2, 0.9), B = L(rand)(3, 4, 0.2, 0.9), C = L(rand)(3, 4, 0.2, 0.9);
    SA(t) R = SA(zeros)(3, 4), T;
    SN(t) s = L(rnum)(), x, y, z, g;
    otinum_t sd = L(dense_num)(&s);
    oarr_t D = oarr_init(), D2 = oarr_init();
    darr_t Rr = darr_zeros(3, 4);
    uint64_t i, j;
    coeff_t r = 1.75, rv;
    int ok;

    for (i = 0; i < Rr.size; i++){
        Rr.p_data[i] = rnd(0.5, 1.5);
    }

    // Bit for bit with dense: the same blockwise operation.
    SA(sum_OO_to)(&A, &B, &R);
    oarr_sum_OO_to(&A, &B, &D, dhl);
    snprintf(label, sizeof(label), "%s sum_OO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0) && fixed_layout(&R, ST_K, ST_P), label);

    SA(sub_OO_to)(&A, &B, &R);
    oarr_sub_OO_to(&A, &B, &D, dhl);
    snprintf(label, sizeof(label), "%s sub_OO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(neg_to)(&A, &R);
    oarr_neg_to(&A, &D, dhl);
    snprintf(label, sizeof(label), "%s neg: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(sum_rO_to)(r, &A, &R);
    oarr_sum_rO_to(r, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s sum_rO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(sub_rO_to)(r, &A, &R);
    oarr_sub_rO_to(r, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s sub_rO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(sub_Or_to)(&A, r, &R);
    oarr_sub_Or_to(&A, r, &D, dhl);
    snprintf(label, sizeof(label), "%s sub_Or: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(mul_rO_to)(r, &A, &R);
    oarr_mul_rO_to(r, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s mul_rO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(sum_oO_to)(&s, &A, &R);
    oarr_sum_oO_to(&sd, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s sum_oO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(sub_oO_to)(&s, &A, &R);
    oarr_sub_oO_to(&sd, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s sub_oO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(sub_Oo_to)(&A, &s, &R);
    oarr_sub_Oo_to(&A, &sd, &D, dhl);
    snprintf(label, sizeof(label), "%s sub_Oo: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    // The generated block kernels: bit for bit with the dense product.
    SA(mul_OO_to)(&A, &B, &R);
    oarr_mul_OO_to(&A, &B, &D, dhl);
    snprintf(label, sizeof(label), "%s mul_OO (block kernel): dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0) && fixed_layout(&R, ST_K, ST_P), label);

    SA(mul_OO_to)(&A, &A, &R);
    oarr_mul_OO_to(&A, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s mul_OO square (B is A): dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    SA(mul_oO_to)(&s, &A, &R);
    oarr_mul_oO_to(&sd, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s mul_oO (scalar block kernel): dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    // In place: the result aliases an operand.
    T = SA(copy)(&A);
    SA(mul_OO_to)(&A, &B, &R);
    SA(mul_OO_to)(&T, &B, &T);
    snprintf(label, sizeof(label), "%s mul_OO in place", ST_NAME);
    check(same_arrays(&T, &R, ST_NBLK, 0.0) && fixed_layout(&T, ST_K, ST_P), label);
    SA(free)(&T);

    T = SA(copy)(&A);
    SA(mul_oO_to)(&s, &A, &R);
    SA(mul_oO_to)(&s, &T, &T);
    snprintf(label, sizeof(label), "%s mul_oO in place", ST_NAME);
    check(same_arrays(&T, &R, ST_NBLK, 0.0), label);
    SA(free)(&T);

    T = SA(copy)(&A);
    SA(sub_OO_to)(&A, &B, &R);
    SA(sub_OO_to)(&T, &B, &T);
    snprintf(label, sizeof(label), "%s sub_OO in place", ST_NAME);
    check(same_arrays(&T, &R, ST_NBLK, 0.0), label);
    SA(free)(&T);

    // gem: R = A * B + C (the kernel accumulates onto C); dense mul then sum differ in order.
    SA(gem_OO_to)(&A, &B, &C, &R);
    oarr_mul_OO_to(&A, &B, &D, dhl);
    oarr_sum_OO_to(&D, &C, &D2, dhl);
    snprintf(label, sizeof(label), "%s gem_OO: dense mul + sum", ST_NAME);
    check(same_arrays(&R, &D2, ST_NBLK, TOL_ORDER), label);

    T = SA(copy)(&C);
    SA(gem_OO_to)(&A, &B, &T, &T);
    snprintf(label, sizeof(label), "%s gem_OO onto C in place", ST_NAME);
    check(same_arrays(&T, &R, ST_NBLK, 0.0), label);
    SA(free)(&T);

    T = SA(copy)(&A);
    SA(gem_OO_to)(&T, &B, &C, &T);
    snprintf(label, sizeof(label), "%s gem_OO result is A", ST_NAME);
    check(same_arrays(&T, &R, ST_NBLK, 0.0), label);
    SA(free)(&T);

    SA(gem_oO_to)(&s, &A, &C, &R);
    oarr_mul_oO_to(&sd, &A, &D, dhl);
    oarr_sum_OO_to(&D, &C, &D2, dhl);
    snprintf(label, sizeof(label), "%s gem_oO: dense mul + sum", ST_NAME);
    check(same_arrays(&R, &D2, ST_NBLK, TOL_ORDER), label);

    // Divisions: the static scalar division element by element (bits), dense (tolerance).
    SA(div_OO_to)(&A, &B, &R);
    oarr_div_OO_to(&A, &B, &D, dhl);
    ok = 1;

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&B, i, j);
            g = SA(get_item_ij)(&R, i, j);
            SN(div_oo_to)(&x, &y, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    snprintf(label, sizeof(label), "%s div_OO: static scalar bits, dense", ST_NAME);
    check(ok && same_arrays(&R, &D, ST_NBLK, TOL_ORDER), label);

    SA(div_oO_to)(&s, &A, &R);
    oarr_div_oO_to(&sd, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s div_oO: dense", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, TOL_ORDER), label);

    SA(div_Oo_to)(&A, &s, &R);
    oarr_div_Oo_to(&A, &sd, &D, dhl);
    snprintf(label, sizeof(label), "%s div_Oo: dense", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, TOL_ORDER), label);

    SA(div_rO_to)(r, &A, &R);
    oarr_div_rO_to(r, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s div_rO: dense", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, TOL_ORDER), label);

    SA(div_Or_to)(&A, r, &R);
    oarr_div_Or_to(&A, r, &D, dhl);
    snprintf(label, sizeof(label), "%s div_Or: dense", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, TOL_ORDER), label);

    // darr_t operands (row-major): each element against the static scalar operation.
    ok = 1;

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            rv = Rr.p_data[j + i * 4];
            x = SA(get_item_ij)(&A, i, j);

            SA(sum_RO_to)(&Rr, &A, &R);
            g = SA(get_item_ij)(&R, i, j);
            SN(sum_ro_to)(rv, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

            SA(sub_RO_to)(&Rr, &A, &R);
            g = SA(get_item_ij)(&R, i, j);
            SN(sub_ro_to)(rv, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

            SA(sub_OR_to)(&A, &Rr, &R);
            g = SA(get_item_ij)(&R, i, j);
            SN(sub_or_to)(&x, rv, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

            SA(mul_RO_to)(&Rr, &A, &R);
            g = SA(get_item_ij)(&R, i, j);
            SN(mul_ro_to)(rv, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

            SA(div_RO_to)(&Rr, &A, &R);
            g = SA(get_item_ij)(&R, i, j);
            SN(div_ro_to)(rv, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

            SA(div_OR_to)(&A, &Rr, &R);
            g = SA(get_item_ij)(&R, i, j);
            SN(div_or_to)(&x, rv, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    snprintf(label, sizeof(label), "%s darr_t operands (sum/sub/mul/div RO, OR)", ST_NAME);
    check(ok, label);

    // Truncated sum and difference: the static scalar, element by element, each result element
    // starting from its previous value (here C).
    SA(copy_to)(&C, &R);
    SA(trunc_sum_OO_to)(1, &A, &B, &R);
    ok = 1;

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&B, i, j);
            g = SA(get_item_ij)(&R, i, j);
            z = SA(get_item_ij)(&C, i, j);
            SN(trunc_sum_oo_to)(1, &x, &y, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    SA(copy_to)(&C, &R);
    SA(trunc_sub_OO_to)(1, &A, &B, &R);

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&B, i, j);
            g = SA(get_item_ij)(&R, i, j);
            z = SA(get_item_ij)(&C, i, j);
            SN(trunc_sub_oo_to)(1, &x, &y, &z);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    snprintf(label, sizeof(label), "%s trunc_sum / trunc_sub: static scalar bits", ST_NAME);
    check(ok, label);

    oti_free(&sd);
    oarr_free(&D);
    oarr_free(&D2);
    darr_free(&Rr);
    SA(free)(&A);
    SA(free)(&B);
    SA(free)(&C);
    SA(free)(&R);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Elementwise functions.
static void L(functions)(dhelpl_t dhl){

    SA(t) A = L(rand)(3, 4, 0.2, 0.9), H = L(rand)(2, 3, 1.5, 2.5);

    L(function)("sin", &A, SA(sin_to), SN(sin_to), oarr_sin_to, 1000, dhl);
    L(function)("cos", &A, SA(cos_to), SN(cos_to), oarr_cos_to, 1000, dhl);
    L(function)("tan", &A, SA(tan_to), SN(tan_to), oarr_tan_to, 10, dhl);
    L(function)("exp", &A, SA(exp_to), SN(exp_to), oarr_exp_to, 1000, dhl);
    L(function)("log", &A, SA(log_to), SN(log_to), oarr_log_to, 1000, dhl);
    L(function)("log10", &A, SA(log10_to), SN(log10_to), oarr_log10_to, 10, dhl);
    L(function)("sqrt", &A, SA(sqrt_to), SN(sqrt_to), oarr_sqrt_to, 1000, dhl);
    L(function)("cbrt", &A, SA(cbrt_to), SN(cbrt_to), oarr_cbrt_to, 1000, dhl);
    L(function)("sinh", &A, SA(sinh_to), SN(sinh_to), oarr_sinh_to, 1000, dhl);
    L(function)("cosh", &A, SA(cosh_to), SN(cosh_to), oarr_cosh_to, 1000, dhl);
    L(function)("tanh", &A, SA(tanh_to), SN(tanh_to), oarr_tanh_to, 10, dhl);
    L(function)("asin", &A, SA(asin_to), SN(asin_to), oarr_asin_to, 10, dhl);
    L(function)("acos", &A, SA(acos_to), SN(acos_to), oarr_acos_to, 10, dhl);
    L(function)("atan", &A, SA(atan_to), SN(atan_to), oarr_atan_to, 10, dhl);
    L(function)("asinh", &A, SA(asinh_to), SN(asinh_to), oarr_asinh_to, 10, dhl);
    L(function)("atanh", &A, SA(atanh_to), SN(atanh_to), oarr_atanh_to, 10, dhl);
    L(function)("acosh", &H, SA(acosh_to), SN(acosh_to), oarr_acosh_to, 10, dhl);
    L(function)("pow 3", &A, L(a_pow3), L(s_pow3), L(d_pow3), 1000, dhl);
    L(function)("logb 2", &A, L(a_logb2), L(s_logb2), NULL, 10, dhl);

    SA(free)(&A);
    SA(free)(&H);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A random n x n matrix with a dominant diagonal (well conditioned).
static SA(t) L(square)(uint64_t n){

    SA(t) a = L(rand)(n, n, -0.5, 0.5);
    uint64_t i;

    for (i = 0; i < n; i++){
        oarr_data(&a)[i + i * n] += 3.0 + (double)i;
    }

    return a;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Matrix operations.
static void L(matops)(dhelpl_t dhl){

    char label[160];
    SA(t) A = L(rand)(3, 4, 0.2, 0.9), B = L(rand)(4, 2, 0.2, 0.9), R = SA(zeros)(3, 2);
    SA(t) Tt = SA(zeros)(4, 3), S, Si, T;
    SN(t) det, nrm;
    otinum_t dd = oti_init();
    oarr_t D = oarr_init(), Rd = oarr_init();
    darr_t M = darr_zeros(4, 2), N = darr_zeros(2, 3);
    coeff_t* col;
    uint64_t i, j, n;
    double sum2 = 0.0;

    // matmul runs the dense product: bits.
    SA(matmul_OO_to)(&A, &B, &R);
    oarr_matmul_OO_to(&A, &B, &D, dhl);
    snprintf(label, sizeof(label), "%s matmul_OO: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0) && fixed_layout(&R, ST_K, ST_P), label);

    // Real operands: the same product with a real dense array (nact 0).
    for (i = 0; i < M.size; i++){
        M.p_data[i] = rnd(-1.0, 1.0);
    }

    for (i = 0; i < N.size; i++){
        N.p_data[i] = rnd(-1.0, 1.0);
    }

    col = (coeff_t*)malloc(8 * sizeof(coeff_t));

    for (i = 0; i < 4; i++){
        for (j = 0; j < 2; j++){
            col[i + j * 4] = M.p_data[j + i * 2];
        }
    }

    oarr_from_real_to(col, 4, 2, ST_P, &Rd);
    SA(matmul_OR_to)(&A, &M, &R);
    oarr_matmul_OO_to(&A, &Rd, &D, dhl);
    snprintf(label, sizeof(label), "%s matmul_OR: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);
    free(col);

    col = (coeff_t*)malloc(6 * sizeof(coeff_t));

    for (i = 0; i < 2; i++){
        for (j = 0; j < 3; j++){
            col[i + j * 2] = N.p_data[j + i * 3];
        }
    }

    oarr_from_real_to(col, 2, 3, ST_P, &Rd);
    T = SA(zeros)(2, 4);
    SA(matmul_RO_to)(&N, &A, &T);
    oarr_matmul_OO_to(&Rd, &A, &D, dhl);
    snprintf(label, sizeof(label), "%s matmul_RO: dense bits", ST_NAME);
    check(same_arrays(&T, &D, ST_NBLK, 0.0), label);
    free(col);
    SA(free)(&T);

    SA(transpose_to)(&A, &Tt);
    oarr_transpose_to(&A, &D, dhl);
    snprintf(label, sizeof(label), "%s transpose: dense bits", ST_NAME);
    check(same_arrays(&Tt, &D, ST_NBLK, 0.0), label);

    // det and inv: 1.x closed forms for n <= 3 (tolerance), dense LU for n >= 4 (bits).
    for (n = 1; n <= 5; n++){

        S = L(square)(n);
        Si = SA(zeros)(n, n);

        SA(det_to)(&S, &det);
        oarr_det_to(&S, &dd, dhl);
        snprintf(label, sizeof(label), "%s det n=%d: dense", ST_NAME, (int)n);
        check(L(same_num)(&det, &dd, n >= 4 ? 0.0 : TOL_ORDER), label);

        SA(invert_to)(&S, &Si);
        oarr_inv_to(&S, &D, dhl);
        snprintf(label, sizeof(label), "%s inv n=%d: dense", ST_NAME, (int)n);
        check(same_arrays(&Si, &D, ST_NBLK, n >= 4 ? 0.0 : TOL_ORDER) &&
              fixed_layout(&Si, ST_K, ST_P), label);

        // In place.
        T = SA(copy)(&S);
        SA(invert_to)(&T, &T);
        snprintf(label, sizeof(label), "%s inv n=%d in place", ST_NAME, (int)n);
        check(same_arrays(&T, &Si, ST_NBLK, 0.0), label);
        SA(free)(&T);

        if (n == 3){

            T = SA(copy)(&S);
            SA(transpose_to)(&T, &T);
            oarr_transpose_to(&S, &D, dhl);
            snprintf(label, sizeof(label), "%s transpose in place", ST_NAME);
            check(same_arrays(&T, &D, ST_NBLK, 0.0), label);
            SA(free)(&T);

            // matmul with the result aliasing the left operand (dense swaps in a local buffer).
            T = SA(copy)(&S);
            SA(matmul_OO_to)(&T, &S, &T);
            oarr_matmul_OO_to(&S, &S, &D, dhl);
            snprintf(label, sizeof(label), "%s matmul_OO in place", ST_NAME);
            check(same_arrays(&T, &D, ST_NBLK, 0.0) && fixed_layout(&T, ST_K, ST_P), label);
            SA(free)(&T);

        }

        SA(free)(&S);
        SA(free)(&Si);

    }

    // Dot product (1.x pairs elements by their row-major index; same shapes here).
    T = L(rand)(3, 4, 0.2, 0.9);
    SA(dotproduct_OO_to)(&A, &T, &det);
    oarr_dot_product_OO_to(&A, &T, &dd, dhl);
    snprintf(label, sizeof(label), "%s dotproduct_OO: dense", ST_NAME);
    check(L(same_num)(&det, &dd, TOL_ORDER), label);
    SA(free)(&T);

    // Norm: real part sqrt(sum re^2).
    SA(norm_to)(&A, &nrm);

    for (i = 0; i < oarr_size(&A); i++){
        sum2 += oarr_data(&A)[i] * oarr_data(&A)[i];
    }

    snprintf(label, sizeof(label), "%s norm: real part", ST_NAME);
    check(fabs(((coeff_t*)&nrm)[0] - sqrt(sum2)) <= 1e-12 * sqrt(sum2), label);

    oti_free(&dd);
    oarr_free(&D);
    oarr_free(&Rd);
    darr_free(&M);
    darr_free(&N);
    SA(free)(&A);
    SA(free)(&B);
    SA(free)(&R);
    SA(free)(&Tt);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Element access, slices, creators, truncation and extraction.
static void L(base)(dhelpl_t dhl){

    char label[160];
    SA(t) A = L(rand)(3, 4, 0.2, 0.9), R = SA(zeros)(3, 4), Sl, T;
    SN(t) x, y, z, s = L(rnum)();
    otinum_t dn = oti_init();
    oarr_t D = oarr_init();
    darr_t dr;
    uint64_t i, j;
    imdir_t idx = 0;
    ord_t ord = (ST_P >= 2) ? 2 : 1;
    coeff_t deltas[ST_K];
    int ok = 1;

    // get_item_ij gathers the same coefficients as the dense element access; get_item_i is the 1.x
    // row-major linear index.
    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_i)(&A, j + i * 4);
            oarr_get_item_to(i, j, &A, &dn);
            ok = ok && L(same_num)(&x, &dn, 0.0);
            ok = ok && same_coeffs((coeff_t*)&x, (coeff_t*)&y, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    snprintf(label, sizeof(label), "%s get_item_ij / get_item_i: dense element access", ST_NAME);
    check(ok, label);

    // set_item round trips.
    T = SA(copy)(&A);
    SA(set_item_ij_o)(&s, 2, 1, &T);
    x = SA(get_item_ij)(&T, 2, 1);
    SA(set_item_i_r)(4.5, 6, &T);
    y = SA(get_item_ij)(&T, 1, 2);
    snprintf(label, sizeof(label), "%s set_item_ij_o / set_item_i_r", ST_NAME);
    check(same_coeffs((coeff_t*)&x, (coeff_t*)&s, (uint64_t)ST_NBLK, 1, 1, 0.0) &&
          ((coeff_t*)&y)[0] == 4.5 && ((coeff_t*)&y)[ST_NBLK - 1] == 0.0 &&
          fixed_layout(&T, ST_K, ST_P), label);

    // Slices: A[0:3:2, 1:4] and back.
    Sl = SA(get_slice)(&A, 0, 3, 2, 1, 4, 1);
    ok = oarr_nrows(&Sl) == 2 && oarr_ncols(&Sl) == 3;

    for (i = 0; i < 2 && ok; i++){

        for (j = 0; j < 3; j++){

            x = SA(get_item_ij)(&Sl, i, j);
            y = SA(get_item_ij)(&A, 2 * i, j + 1);
            ok = ok && same_coeffs((coeff_t*)&x, (coeff_t*)&y, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    SA(set_slice_O)(&Sl, 0, 2, 1, 0, 3, 1, &T);
    x = SA(get_item_ij)(&T, 1, 2);
    y = SA(get_item_ij)(&A, 2, 3);
    ok = ok && same_coeffs((coeff_t*)&x, (coeff_t*)&y, (uint64_t)ST_NBLK, 1, 1, 0.0);
    SA(set_slice_r)(-1.0, 0, 3, 1, 3, 4, 1, &T);
    x = SA(get_item_ij)(&T, 2, 3);
    ok = ok && ((coeff_t*)&x)[0] == -1.0;
    snprintf(label, sizeof(label), "%s get_slice / set_slice_O / set_slice_r", ST_NAME);
    check(ok, label);
    SA(free)(&Sl);
    SA(free)(&T);

    // Creators.
    T = SA(eye)(3);
    ok = fixed_layout(&T, ST_K, ST_P);

    for (i = 0; i < 9; i++){
        ok = ok && oarr_data(&T)[i] == ((i % 4 == 0) ? 1.0 : 0.0);
    }

    for (i = 9; i < (uint64_t)(9 * ST_NBLK); i++){
        ok = ok && oarr_data(&T)[i] == 0.0;
    }

    SA(free)(&T);
    T = SA(ones)(2, 3);
    ok = ok && fixed_layout(&T, ST_K, ST_P) && oarr_data(&T)[5] == 1.0;
    ok = ok && oarr_data(&T)[6 * ST_NBLK - 1] == 0.0;
    SA(free)(&T);
    T = SA(copy)(&A);
    ok = ok && same_arrays(&T, &A, ST_NBLK, 0.0);
    SA(free)(&T);
    snprintf(label, sizeof(label), "%s eye / ones / zeros / copy", ST_NAME);
    check(ok, label);

    // Truncation, extraction, orders: dense (the same coefficient selection), each separately.
    SA(set_all_r)(0.0, &R);
    SA(truncate_im_to)(idx, ord, &A, &R);
    oarr_truncate_im_to(idx, ord, &A, &D);
    snprintf(label, sizeof(label), "%s truncate_im: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);
    SA(set_all_r)(0.0, &R);
    SA(get_order_im_to)(1, &A, &R);
    oarr_get_order_im_to(1, &A, &D);
    snprintf(label, sizeof(label), "%s get_order_im: dense bits", ST_NAME);
    check(same_arrays(&R, &D, ST_NBLK, 0.0), label);

    ok = 1;
    SA(set_all_r)(0.0, &R);
    SA(get_im_to)(idx, ord, &A, &R);

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&R, i, j);
            memset(&z, 0, sizeof(z));
            SN(get_im_to_o)(idx, ord, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&y, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    SA(set_all_r)(0.0, &R);
    SA(get_deriv_to)(idx, ord, &A, &R);

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&R, i, j);
            memset(&z, 0, sizeof(z));
            SN(get_deriv_to)(idx, ord, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&y, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    // extract_im / extract_deriv (a different index convention from dense's: the static scalar).
    SA(set_all_r)(0.0, &R);
    SA(extract_im_to)(idx, ord, &A, &R);

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&R, i, j);
            memset(&z, 0, sizeof(z));
            SN(extract_im_to)(idx, ord, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&y, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    SA(set_all_r)(0.0, &R);
    SA(extract_deriv_to)(idx, ord, &A, &R);

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&R, i, j);
            memset(&z, 0, sizeof(z));
            SN(extract_deriv_to)(idx, ord, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&y, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    // get_im / get_deriv to darr_t (row-major).
    dr = SA(get_im)(idx, ord, &A);

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            ok = ok && same_bits(dr.p_data[j + i * 4], SN(get_item)(idx, ord, &x));

        }

    }

    darr_free(&dr);

    for (i = 0; i < ST_K; i++){
        deltas[i] = 0.1 * (double)(i + 1);
    }

    SA(set_all_r)(0.0, &R);
    SA(taylor_integrate_to)(deltas, &A, &R);

    for (i = 0; i < 3; i++){

        for (j = 0; j < 4; j++){

            x = SA(get_item_ij)(&A, i, j);
            y = SA(get_item_ij)(&R, i, j);
            memset(&z, 0, sizeof(z));
            SN(taylor_integrate_to)(deltas, &x, &z);
            ok = ok && same_coeffs((coeff_t*)&y, (coeff_t*)&z, (uint64_t)ST_NBLK, 1, 1, 0.0);

        }

    }

    snprintf(label, sizeof(label), "%s get_im / get_deriv / extract / taylor_integrate: static scalar"
             " bits", ST_NAME);
    check(ok, label);

    snprintf(label, sizeof(label), "%s get_order", ST_NAME);
    check(SA(get_order)(&A) == ST_P, label);

    oti_free(&dn);
    oarr_free(&D);
    SA(free)(&A);
    SA(free)(&R);
    (void)dhl;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Gauss arrays: integrate sum_k w_k * G_k (scalar block kernel) against the static scalar sum.
static void L(gauss)(void){

    char label[160];
    SF(t) G = SF(zeros)(2, 3, 3);
    SFN(t) w = SFN(zeros)(3);
    SA(t) Gk[3], I;
    SN(t) wk[3], acc, x, g, t1;
    uint64_t k, i, j;
    int ok = 1;

    for (k = 0; k < 3; k++){

        Gk[k] = L(rand)(2, 3, 0.2, 0.9);
        wk[k] = L(rnum)();
        SA(copy_to)(&Gk[k], &G.p_data[k]);
        SFN(set_item_k_o)(&wk[k], k, &w);

    }

    I = SF(integrate)(&G, &w);
    ok = fixed_layout(&I, ST_K, ST_P);

    for (i = 0; i < 2; i++){

        for (j = 0; j < 3; j++){

            SN(set_r)(0.0, &acc);

            for (k = 0; k < 3; k++){

                x = SA(get_item_ij)(&Gk[k], i, j);
                SN(mul_oo_to)(&wk[k], &x, &t1);
                SN(sum_oo_to)(&acc, &t1, &acc);

            }

            g = SA(get_item_ij)(&I, i, j);
            ok = ok && same_coeffs((coeff_t*)&g, (coeff_t*)&acc, (uint64_t)ST_NBLK, 1, 1, TOL_ORDER);

        }

    }

    snprintf(label, sizeof(label), "%s Gauss integrate: static scalar sum", ST_NAME);
    check(ok, label);

    for (k = 0; k < 3; k++){
        SA(free)(&Gk[k]);
    }

    SA(free)(&I);
    SF(free)(&G);
    SFN(free)(&w);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void ST_CASE(dhelpl_t dhl){

    L(algebra)(dhl);
    L(functions)(dhl);
    L(matops)(dhl);
    L(base)(dhl);
    L(gauss)();

}
// -------------------------------------------------------------------------------------------------------
