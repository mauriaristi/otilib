#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <oti/oti.h>

int main(void) {
    oarrm1n3_t x, f;
    onumm1n3_t x0, f0;
    double tol = 1e-10;

    x = oarrm1n3_ones(3, 3);
    f = oarrm1n3_createEmpty(3, 3);

    /* Static arrays are fixed-(k, p) dense SoA arrays: element access gathers / scatters. */
    x0 = oarrm1n3_get_item_i(&x, 0);
    x0.e1 = 1.0;
    oarrm1n3_set_item_i_o(&x0, 0, &x);

    /* f = sqrt(x) */
    oarrm1n3_sqrt_to(&x, &f);
    f0 = oarrm1n3_get_item_i(&f, 0);

    /* For x = 1.0 + eps, sqrt(x) = 1.0 + 0.5*eps */
    if (fabs(f0.r - 1.0) > tol) {
        fprintf(stderr, "Array test failed on real part: got %g, expected 1.0\n", f0.r);
        return 1;
    }
    if (fabs(f0.e1 - 0.5) > tol) {
        fprintf(stderr, "Array test failed on 1st derivative: got %g, expected 0.5\n", f0.e1);
        return 1;
    }

    oarrm1n3_free(&x);
    oarrm1n3_free(&f);

    printf("C array tests passed successfully.\n");
    return 0;
}
