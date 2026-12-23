/* Matrix inverse of the dense and semi-sparse SoA arrays, and the tangent solves behind it
 * (include/oti/core/tangent.h): A0 X_p = R_p by a product with A0^{-1}, or by dgetrs for the columns that
 * cancel.
 *
 * The oracle is the residual, A X - I against |A| |X|, which must stay at rounding level at every
 * condition number. Without the cancellation check it grows with cond(A0) when A_p = A0 D (D diagonal),
 * so random A_p alone would not find a missing check.
 *
 * Also the inverse used by the determinants, which is accepted only up to a condition number, and the
 * determinants of both engines. */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "oti/core/lapack.h"
#include "oti/core/tangent.h"
#include "oti/dense.h"
#include "oti/semisparse.h"

#define CHECK(c, name) do { if (!(c)){ \
    fprintf(stderr, "FAILED: %s (line %d)\n", name, __LINE__); n_failed++; } } while (0)

static int n_failed = 0;
static uint64_t g_seed = 88172645463325252ULL;
static dhelpl_t dhl;


// *******************************************************************************************************
// Uniform in (-1, 1).
static double rnd(void){

    g_seed ^= g_seed << 13;
    g_seed ^= g_seed >> 7;
    g_seed ^= g_seed << 17;

    return (double)(g_seed >> 11) / 4503599627370496.0 - 1.0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Rank-one matrix plus a graded diagonal: cond(A0) grows as 100^lev. A large first row (big_row) makes
// the first column of A0^{-1} small.
static void fill_real(coeff_t* A, uint64_t n, int lev, int big_row){

    uint64_t i, j;

    for (j = 0; j < n; j++){
        for (i = 0; i < n; i++){
            double g = (i == j) ? 40.0 * pow(10.0, -2.0 * lev) * (double)(i + 1) : 0.0;
            A[i + j * n] = (1.0 + g) * ((big_row && i == 0) ? 1073741824.0 : 1.0);
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// One column A0 v (v random), which cancels in A0^{-1} r, or a random one.
static void fill_col(const coeff_t* A0, uint64_t n, int cancels, coeff_t* r){

    uint64_t i, l;

    for (i = 0; i < n; i++){
        r[i] = cancels ? 0.0 : rnd();
    }

    for (l = 0; cancels && l < n; l++){
        double v = rnd();
        for (i = 0; i < n; i++){
            r[i] += A0[i + l * n] * v;
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// oti_tangent_solve() on its own. pat 0: no column cancels; 1: every third; 2: all; 3: all from the
// second order on. Solving in place with a small workspace must give the bits of solving
// from a separate block.
static void test_solve(void){

    const uint64_t ns[] = {1, 2, 3, 5, 8, 9, 15, 16, 17, 33};
    size_t in;
    int lev, pat, ord;

    for (in = 0; in < sizeof(ns) / sizeof(ns[0]); in++){
        for (lev = 0; lev < 5; lev++){
            for (pat = 0; pat < 4; pat++){

                const uint64_t n = ns[in], ncol = 6 * n;
                const size_t nr = (size_t)(n * ncol);
                coeff_t* buf = (coeff_t*)calloc(3 * (size_t)(n * n) + 5 * nr, sizeof(coeff_t));
                coeff_t *A0 = buf, *lu = A0 + n * n, *X0 = lu + n * n, *R = X0 + n * n;
                coeff_t *R2 = R + nr, *X = R2 + nr, *Y = X + nr, *Z = Y + nr;
                int* ipiv = (int*)malloc((size_t)n * sizeof(int));
                oti_tangent_t t, u, v;
                double na0;
                uint64_t i, j, l;
                int info = 0;

                fill_real(A0, n, lev, 0);
                memcpy(lu, A0, (size_t)(n * n) * sizeof(coeff_t));
                oti_dgetrf((int)n, (int)n, lu, (int)n, ipiv, &info);

                for (i = 0; i < n; i++){
                    X0[i + i * n] = 1.0;
                }

                oti_dgetrs('N', (int)n, (int)n, lu, (int)n, ipiv, X0, (int)n, &info);
                na0 = oti_tangent_norm1(A0, 1, (int64_t)n, n);
                CHECK(fabs(na0 - oti_tangent_norm1(A0, (int64_t)n, 1, n)) <= 1e-14 * na0,
                      "norm of a symmetric matrix");

                oti_tangent_init(&t, n, lu, ipiv, X0, na0, OTI_TANGENT_GROWTH, ncol);
                oti_tangent_init(&u, n, lu, ipiv, X0, na0, OTI_TANGENT_GROWTH, n);
                oti_tangent_init(&v, n, lu, ipiv, X0, na0, OTI_TANGENT_GROWTH, n);
                v.use_lu = 1;                       // As without memory for the workspace.

                for (ord = 0; ord < 2; ord++){

                    for (j = 0; j < ncol; j++){
                        fill_col(A0, n, pat == 2 || (pat == 1 && j % 3 == 0) || (pat == 3 && ord == 1),
                                 R + j * n);
                    }

                    memcpy(R2, R, nr * sizeof(coeff_t));
                    memcpy(Y, R, nr * sizeof(coeff_t));
                    memcpy(Z, R, nr * sizeof(coeff_t));
                    CHECK(oti_tangent_solve(&t, ncol, R2, X) == 0, "solve");
                    CHECK(oti_tangent_solve(&u, ncol, Y, Y) == 0, "solve in place");
                    CHECK(oti_tangent_solve(&v, ncol, Z, Z) == 0, "solve without workspace");
                    CHECK(memcmp(X, Y, nr * sizeof(coeff_t)) == 0 || (n > 15 && t.nx0 == 0.0),
                          "in place equals separate");

                    for (j = 0; j < ncol; j++){

                        double rx = 0.0, rz = 0.0, s = 0.0;

                        for (i = 0; i < n; i++){

                            double a = -R[i + j * n], b = a, c = fabs(a);

                            for (l = 0; l < n; l++){
                                a += A0[i + l * n] * X[l + j * n];
                                b += A0[i + l * n] * Z[l + j * n];
                                c += fabs(A0[i + l * n] * X[l + j * n]);
                            }

                            rx = fmax(rx, fabs(a));
                            rz = fmax(rz, fabs(b));
                            s  = fmax(s, c);

                        }

                        CHECK(rx <= 8e-15 * s, "residual of a column");
                        CHECK(rz <= 8e-15 * s, "residual of dgetrs");

                    }

                }

                // dgetrs takes over only when most columns cancel.
                CHECK(pat != 0 || lev < 1 || lev > 1 || !t.use_lu, "no early switch to dgetrs");
                CHECK(pat != 2 || lev < 3 || n < 3 || t.use_lu, "all cancelled: dgetrs");

                oti_tangent_free(&t);
                oti_tangent_free(&u);
                oti_tangent_free(&v);
                free(ipiv);
                free(buf);

            }
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A_1 .. of a dense array over k bases at order m. kind 0: random; 1: every column of A0 D cancels; 2:
// C A0 with some columns A0 v in C, so part of the columns cancel; 3: the three in turn over the
// directions.
static void fill_imag(oarr_t* A, ord_t act, int kind){

    uint64_t n = oarr_nrows(A), nn = n * n, i, j, l, b;
    uint64_t nb = 1 + sshelp_ndir_total(oarr_nact(A), act);
    coeff_t* A0 = oarr_data(A);
    coeff_t* C = (coeff_t*)malloc((size_t)nn * sizeof(coeff_t));

    for (b = 1; b < nb; b++){

        coeff_t* B = A0 + b * nn;
        int kd = (kind == 3) ? (int)(b % 3) : kind;

        memset(B, 0, (size_t)nn * sizeof(coeff_t));

        for (j = 0; j < n; j++){
            fill_col(A0, n, kd == 2 && j % 3 == 0, C + j * n);
        }

        for (j = 0; j < n; j++){
            double d = rnd();
            for (i = 0; i < n; i++){
                if (kd == 0){ B[i + j * n] = C[i + j * n]; }
                if (kd == 1){ B[i + j * n] = A0[i + j * n] * d; }
                for (l = 0; kd == 2 && l < n; l++){ B[i + j * n] += C[i + l * n] * A0[l + j * n]; }
            }
        }

    }

    oarr_set_act_order(A, act);
    free(C);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Largest entry of A X - I relative to |A| |X|, over all orders.
static double residual(const oarr_t* A, const oarr_t* X){

    uint64_t n = oarr_nrows(A), i, sz = (1 + sshelp_ndir_total(oarr_nact(A), oarr_trc_order(A))) * n * n;
    oarr_t P = oarr_init(), Q = oarr_init(), Aa = oarr_init(), Xa = oarr_init();
    double worst = 0.0;

    CHECK(oarr_copy_to(A, &Aa) == OTI_OK && oarr_copy_to(X, &Xa) == OTI_OK, "copy");

    for (i = 0; i < sz; i++){
        oarr_data(&Aa)[i] = fabs(oarr_data(&Aa)[i]);
        oarr_data(&Xa)[i] = fabs(oarr_data(&Xa)[i]);
    }

    CHECK(oarr_matmul_OO_to(A, X, &P, dhl) == OTI_OK, "A X");
    CHECK(oarr_matmul_OO_to(&Aa, &Xa, &Q, dhl) == OTI_OK, "|A| |X|");

    for (i = 0; i < sz; i++){
        double r = fabs(oarr_data(&P)[i] - ((i < n * n && i % (n + 1) == 0) ? 1.0 : 0.0));
        if (!(r <= worst * oarr_data(&Q)[i])){ worst = r / oarr_data(&Q)[i]; }
    }

    oarr_free(&P); oarr_free(&Q); oarr_free(&Aa); oarr_free(&Xa);

    return worst;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// inv of both engines: residual at rounding level, the same bits in both, the real part of solve(A, I),
// the result layout, inversion in place, and 2^s scaling (no overflow or underflow in the check).
static void test_inv(void){

    const uint64_t ns[] = {1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 33};
    const bases_t bs[4] = {2, 3, 5, 9};
    const int es[] = {-900, 500};
    size_t in;
    int lev, kind, e;

    for (in = 0; in < sizeof(ns) / sizeof(ns[0]); in++){
        for (lev = 0; lev < 5; lev++){
            for (kind = 0; kind < 4; kind++){

                const uint64_t n = ns[in];
                const ord_t m = (ord_t)(1 + (in + (size_t)lev + (size_t)kind) % 3);
                const ord_t act = (m == 3 && kind == 0) ? 2 : m;
                const bases_t k = (bases_t)(1 + (lev + kind) % 4);
                const uint64_t sz = (1 + sshelp_ndir_total(k, m)) * n * n;
                oarr_t A = oarr_init(), X = oarr_init(), Id = oarr_init(), Y = oarr_init();
                oarrss_t S = oarrss_zeros(bs, k, n, n, m), T = oarrss_init();
                uint64_t i;

                CHECK(oarr_zeros_to(k, n, n, m, &A) == OTI_OK, "zeros");
                CHECK(oarr_zeros_to(0, n, n, 0, &Id) == OTI_OK, "zeros");

                for (i = 0; i < n; i++){
                    oarr_data(&Id)[i + i * n] = 1.0;
                }

                fill_real(oarr_data(&A), n, lev, (int)(in % 2));
                fill_imag(&A, act, kind);

                CHECK(oarr_inv_to(&A, &X, dhl) == OTI_OK, "dense inv");
                CHECK(oarr_nact(&X) == k && oarr_trc_order(&X) == m && oarr_act_order(&X) == m, "layout");
                CHECK(residual(&A, &X) <= 1e-14, "residual of inv");

                CHECK(oarr_solve_to(&A, &Id, &Y, dhl) == OTI_OK, "solve");
                CHECK(residual(&A, &Y) <= 1e-14, "residual of solve");
                CHECK(memcmp(oarr_data(&X), oarr_data(&Y), (size_t)(n * n) * sizeof(coeff_t)) == 0,
                      "real part");

                memcpy(oarrss_data(&S), oarr_data(&A), (size_t)sz * sizeof(coeff_t));
                oarrss_set_act_order(&S, act);
                CHECK(oarrss_inv_to(&S, &T, dhl) == OTI_OK, "semi-sparse inv");
                CHECK(memcmp(oarrss_data(&T), oarr_data(&X), (size_t)sz * sizeof(coeff_t)) == 0,
                      "semi-sparse equals dense");
                CHECK(oarrss_nbases(&T) == k && oarrss_act_order(&T) == m, "semi-sparse layout");
                CHECK(oarrss_inv_to(&S, &S, dhl) == OTI_OK, "semi-sparse in place");
                CHECK(memcmp(oarrss_data(&S), oarr_data(&X), (size_t)sz * sizeof(coeff_t)) == 0,
                      "semi-sparse in place");

                for (e = 0; e < 2; e++){

                    int same = 1;

                    CHECK(oarr_copy_to(&A, &Y) == OTI_OK, "copy");

                    for (i = 0; i < sz; i++){
                        oarr_data(&Y)[i] = ldexp(oarr_data(&A)[i], es[e]);
                    }

                    CHECK(oarr_inv_to(&Y, &Y, dhl) == OTI_OK, "scaled, in place");

                    for (i = 0; i < sz; i++){
                        same = same && oarr_data(&Y)[i] == ldexp(oarr_data(&X)[i], -es[e]);
                    }

                    CHECK(same, "inv(2^s A) == 2^-s inv(A)");

                }

                oarr_free(&A); oarr_free(&X); oarr_free(&Id); oarr_free(&Y);
                oarrss_free(&S); oarrss_free(&T);

            }
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A NaN in one direction does not reach the directions that do not depend on it. A singular real part is
// reported as dgetrf does.
static void test_special(void){

    uint64_t n, i;
    int lev;

    for (n = 3; n <= 17; n += 7){
        for (lev = 0; lev < 3; lev++){

            oarr_t A = oarr_init(), X = oarr_init(), Y = oarr_init();
            int nan1 = 1, close2 = 1;

            CHECK(oarr_zeros_to(2, n, n, 1, &A) == OTI_OK, "zeros");
            fill_real(oarr_data(&A), n, lev, 0);
            fill_imag(&A, 1, 0);
            CHECK(oarr_inv_to(&A, &X, dhl) == OTI_OK, "inv");
            oarr_data(&A)[n * n + 1] = NAN;
            CHECK(oarr_inv_to(&A, &Y, dhl) == OTI_OK, "inv with NaN");

            for (i = 0; i < n * n; i++){
                double x = oarr_data(&X)[2 * n * n + i], y = oarr_data(&Y)[2 * n * n + i];
                nan1   = nan1 && isnan(oarr_data(&Y)[n * n + i]);
                close2 = close2 && fabs(x - y) <= 1e-6 * oti_tangent_norm1(oarr_data(&X) + 2 * n * n, 1,
                                                                          (int64_t)n, n);
            }

            CHECK(nan1, "NaN fills its own direction");
            CHECK(close2, "NaN stays out of the other direction");

            for (i = 0; i < n; i++){
                oarr_data(&A)[i + n] = oarr_data(&A)[i] = 0.0;
            }

            CHECK(oarr_inv_to(&A, &Y, dhl) > 0, "singular real part");
            oarr_free(&A); oarr_free(&X); oarr_free(&Y);

        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// oti_tangent_inverse accepts A0 exactly when cond_1(A0) <= OTI_TANGENT_DET_COND, on both sides of the limit
// and with NaN; the inverse it returns is accurate, and det gives the same bits in both engines.
static void test_det(void){

    const bases_t bs[4] = {2, 3, 5, 9};
    uint64_t n, i;
    int c, info, accepted = 0, rejected = 0;

    for (n = 4; n <= 40; n += 1 + n / 8){
        for (c = 0; c < 60; c++){

            const uint64_t nn = n * n;
            const ord_t m = (ord_t)(1 + c % 4);
            const uint64_t sz = (1 + sshelp_ndir_total(4, m)) * nn;
            coeff_t* w = (coeff_t*)malloc((size_t)(5 * nn) * sizeof(coeff_t));
            coeff_t *LU = w, *X = w + nn, *inv = w + 2 * nn, *inv_t = w + 3 * nn, *A0;
            int* ipiv = (int*)malloc((size_t)n * sizeof(int));
            oarr_t A = oarr_init();
            oarrss_t S = oarrss_zeros(bs, 4, n, n, m);
            otinum_t d = oti_init();
            ssotinum_t e = ssoti_init();
            double cond;
            int ok;

            CHECK(oarr_zeros_to(4, n, n, m, &A) == OTI_OK, "zeros");
            A0 = oarr_data(&A);

            for (i = 0; i < sz; i++){ A0[i] = rnd(); }
            for (i = 0; i < n; i++){ A0[i + i * n] += (c % 2) * 0.05 * (c % 10) * (double)n; }

            memcpy(LU, A0, (size_t)nn * sizeof(coeff_t));
            oti_dgetrf((int)n, (int)n, LU, (int)n, ipiv, &info);
            memset(X, 0, (size_t)nn * sizeof(coeff_t));
            for (i = 0; i < n; i++){ X[i + i * n] = 1.0; }
            oti_dgetrs('N', (int)n, (int)n, LU, (int)n, ipiv, X, (int)n, &info);
            cond = oti_tangent_norm1(A0, 1, (int64_t)n, n) * oti_tangent_norm1(X, 1, (int64_t)n, n);

            ok = oti_tangent_inverse(A0, LU, ipiv, n, inv, inv_t);
            CHECK(ok == (cond <= OTI_TANGENT_DET_COND), "accepted by condition number");
            accepted += ok;
            rejected += !ok;

            for (i = 0; ok && i < nn; i++){
                CHECK(inv[i] == inv_t[(i % n) * n + i / n], "transpose");
                CHECK(fabs(inv[i] - X[i]) <= 1e-12 * oti_tangent_norm1(X, 1, (int64_t)n, n), "inverse");
            }

            oarr_set_act_order(&A, m);
            memcpy(oarrss_data(&S), A0, (size_t)sz * sizeof(coeff_t));
            oarrss_set_act_order(&S, m);
            CHECK(oarr_det_to(&A, &d, dhl) == OTI_OK && oarrss_det_to(&S, &e, dhl) == OTI_OK, "det");
            CHECK(d.re == e.re && memcmp(d.p_im, e.p_im, (size_t)(sz / nn - 1) * sizeof(coeff_t)) == 0,
                  "semi-sparse det equals dense");

            LU[nn - 1] = NAN;
            CHECK(!oti_tangent_inverse(A0, LU, ipiv, n, inv, inv_t), "NaN is rejected");

            free(w);
            free(ipiv);
            oarr_free(&A);
            oarrss_free(&S);
            oti_free(&d);
            ssoti_free(&e);

        }
    }

    CHECK(accepted > 100 && rejected > 100, "both sides of the limit");

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int main(void){

    dhelp_load("", &dhl);

    test_solve();
    test_inv();
    test_special();
    test_det();

    dhelp_free(&dhl);

    printf("%s: %d failed\n", (n_failed == 0) ? "OK" : "FAILED", n_failed);

    return n_failed != 0;

}
// -------------------------------------------------------------------------------------------------------
