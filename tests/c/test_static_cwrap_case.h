/* One combination of tests/c/test_static_cwrap.c: included with ST_K and ST_P defined; defines
 * cw_<K>n<P>(). No include guard on purpose. */

#ifndef CW_CASE_MACROS
#define CW_CASE_MACROS
#define CW_P5_(a, b, c, d, e) a##b##c##d##_##e
#define CW_P5(a, b, c, d, e) CW_P5_(a, b, c, d, e)
#define CW_P4_(a, b, c, d) a##b##c##d
#define CW_P4(a, b, c, d) CW_P4_(a, b, c, d)
#define CA(x) CW_P5(oarrm, ST_K, n, ST_P, x)
#define CN(x) CW_P5(onumm, ST_K, n, ST_P, x)
#define CL(x) CW_P5(cw, ST_K, n, ST_P, x)
#define CW_CASE CW_P4(cw_, ST_K, n, ST_P)
#define CW_STR_(x) #x
#define CW_STR(x) CW_STR_(x)
#define CW_NAME "m" CW_STR(ST_K) "n" CW_STR(ST_P)
#define CW_NBLK ((int64_t)(sizeof(CN(t)) / sizeof(coeff_t)))
#endif

// The BIND(C) wrappers of cwrapm<K>n<P> (Fortran arguments by reference).
void CA(sin_f)(CA(t)* lhs, CA(t)* res);
void CA(cos_f)(CA(t)* lhs, CA(t)* res);
void CA(tan_f)(CA(t)* lhs, CA(t)* res);
void CA(sinh_f)(CA(t)* lhs, CA(t)* res);
void CA(cosh_f)(CA(t)* lhs, CA(t)* res);
void CA(tanh_f)(CA(t)* lhs, CA(t)* res);
void CA(exp_f)(CA(t)* lhs, CA(t)* res);
void CA(log_f)(CA(t)* lhs, CA(t)* res);
void CA(atan_f)(CA(t)* lhs, CA(t)* res);
void CA(asin_f)(CA(t)* lhs, CA(t)* res);
void CA(acos_f)(CA(t)* lhs, CA(t)* res);
void CA(sqrt_f)(CA(t)* lhs, CA(t)* res);
void CA(pow_f)(CA(t)* lhs, double* exponent, CA(t)* res);
void CA(mul_aa_f)(CA(t)* lhs, CA(t)* rhs, CA(t)* res);
void CA(div_aa_f)(CA(t)* lhs, CA(t)* rhs, CA(t)* res);

typedef void (*CL(unary_t))(CA(t)*, CA(t)*);


// *******************************************************************************************************
// A random static array (nrows x ncols, 70 elements: more than one Fortran chunk of 64).
static CA(t) CL(rand)(void){

    CA(t) a = CA(zeros)(7, 10);
    uint64_t i, d;

    for (d = 0; d < (uint64_t)CW_NBLK; d++){
        for (i = 0; i < oarr_size(&a); i++){
            oarr_data(&a)[d * oarr_bstride(&a) + i] = (d == 0) ? rnd(0.2, 0.9) : rnd(-0.3, 0.3);
        }
    }

    return a;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// One unary wrapper vs the C static array function; out of place and in place.
static void CL(unary)(const char* name, CA(t)* a, CL(unary_t) wf, CL(unary_t) wc){

    char label[128];
    CA(t) rf = CA(zeros)(7, 10), rc = CA(zeros)(7, 10), in = CA(copy)(a);

    wf(a, &rf);
    wc(a, &rc);
    snprintf(label, sizeof(label), "%s %s_f: C static", CW_NAME, name);
    check(same_arrays(&rf, &rc, CW_NBLK, TOL_FC), label);

    wf(&in, &in);
    snprintf(label, sizeof(label), "%s %s_f in place", CW_NAME, name);
    check(same_arrays(&in, &rf, CW_NBLK, 0.0), label);

    CA(free)(&rf);
    CA(free)(&rc);
    CA(free)(&in);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void CW_CASE(void){

    char label[128];
    CA(t) a = CL(rand)(), b = CL(rand)(), rf = CA(zeros)(7, 10), rc = CA(zeros)(7, 10), in;
    double e = 2.5;

    CL(unary)("sin", &a, CA(sin_f), CA(sin_to));
    CL(unary)("cos", &a, CA(cos_f), CA(cos_to));
    CL(unary)("tan", &a, CA(tan_f), CA(tan_to));
    CL(unary)("sinh", &a, CA(sinh_f), CA(sinh_to));
    CL(unary)("cosh", &a, CA(cosh_f), CA(cosh_to));
    CL(unary)("tanh", &a, CA(tanh_f), CA(tanh_to));
    CL(unary)("exp", &a, CA(exp_f), CA(exp_to));
    CL(unary)("log", &a, CA(log_f), CA(log_to));
    CL(unary)("atan", &a, CA(atan_f), CA(atan_to));
    CL(unary)("asin", &a, CA(asin_f), CA(asin_to));
    CL(unary)("acos", &a, CA(acos_f), CA(acos_to));
    CL(unary)("sqrt", &a, CA(sqrt_f), CA(sqrt_to));

    CA(pow_f)(&a, &e, &rf);
    CA(pow_to)(&a, e, &rc);
    snprintf(label, sizeof(label), "%s pow_f: C static", CW_NAME);
    check(same_arrays(&rf, &rc, CW_NBLK, TOL_FC), label);

    CA(mul_aa_f)(&a, &b, &rf);
    CA(mul_OO_to)(&a, &b, &rc);
    snprintf(label, sizeof(label), "%s mul_aa_f: C static (block kernel)", CW_NAME);
    check(same_arrays(&rf, &rc, CW_NBLK, TOL_FC), label);

    in = CA(copy)(&a);
    CA(mul_aa_f)(&in, &b, &in);
    snprintf(label, sizeof(label), "%s mul_aa_f in place", CW_NAME);
    check(same_arrays(&in, &rf, CW_NBLK, 0.0), label);
    CA(free)(&in);

    CA(div_aa_f)(&a, &b, &rf);
    CA(div_OO_to)(&a, &b, &rc);
    snprintf(label, sizeof(label), "%s div_aa_f: C static", CW_NAME);
    check(same_arrays(&rf, &rc, CW_NBLK, TOL_FC), label);

    in = CA(copy)(&b);
    CA(div_aa_f)(&a, &in, &in);
    snprintf(label, sizeof(label), "%s div_aa_f result is rhs", CW_NAME);
    check(same_arrays(&in, &rf, CW_NBLK, 0.0), label);
    CA(free)(&in);

    CA(free)(&a);
    CA(free)(&b);
    CA(free)(&rf);
    CA(free)(&rc);

}
// -------------------------------------------------------------------------------------------------------
