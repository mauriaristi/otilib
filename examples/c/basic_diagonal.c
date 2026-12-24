#include <math.h>
#include <stdio.h>
#include <oti/diagonal.h>

int main(void) {
    int status;
    const ord_t order = 4;

    /* ------------------------------------------------------------------
     * 1. Diagonal semi-sparse scalar (dssotinum_t): zero dhelpl_t needed
     * ------------------------------------------------------------------ */
    dssotinum_t x = dssoti_init();
    dssotinum_t y = dssoti_init();
    dssotinum_t prod = dssoti_init();
    dssotinum_t f = dssoti_init();

    status = dssoti_e_base_to(1, 1, order, &x);
    if (status != OTI_OK) return 1;
    x.re = 0.5;

    status = dssoti_e_base_to(2, 1, order, &y);
    if (status != OTI_OK) return 1;
    y.re = 2.0;

    status = dssoti_mul_oo_to(&x, &y, &prod);
    if (status != OTI_OK) return 1;

    status = dssoti_sin_to(&prod, &f);
    if (status != OTI_OK) return 1;

    printf("Diagonal semi-sparse: f = sin((0.5 + e_1) * (2.0 + e_2)), order = %u\n",
           (unsigned)order);
    printf("  f(0.5, 2.0)   = %.12f (exact: %.12f)\n", f.re, sin(1.0));
    printf("  df/dx_1       = %.12f (exact: %.12f)\n",
           dssoti_get_deriv_base(1, 1, &f), 2.0 * cos(1.0));
    printf("  d^4f/dx_1^4   = %.12f (exact: %.12f)\n",
           dssoti_get_deriv_base(1, 4, &f), 16.0 * sin(1.0));
    printf("  nbases = %u, slots = %u\n",
           (unsigned)f.nbases, (unsigned)(1u + (unsigned)f.nbases * (unsigned)f.trc_order));

    dssoti_free(&x);
    dssoti_free(&y);
    dssoti_free(&prod);
    dssoti_free(&f);

    /* ------------------------------------------------------------------
     * 2. Diagonal dense scalar (dotinum_t): implicit bases 1..nact
     * ------------------------------------------------------------------ */
    dotinum_t z = doti_init();
    dotinum_t g = doti_init();

    status = doti_e_base_to(1, 1, order, &z);
    if (status != OTI_OK) return 1;
    z.re = 1.0;

    status = doti_exp_to(&z, &g);
    if (status != OTI_OK) return 1;

    printf("Diagonal dense: g = exp(1.0 + e_1), order = %u\n", (unsigned)order);
    printf("  g(1.0)        = %.12f (exact: %.12f)\n", g.re, exp(1.0));
    printf("  d^4g/dx_1^4   = %.12f (exact: %.12f)\n",
           doti_get_deriv_base(1, 4, &g), exp(1.0));

    doti_free(&z);
    doti_free(&g);

    return 0;
}
