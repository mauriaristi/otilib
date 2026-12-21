/* Tests of real ndarray tensor contractions and Kronecker product:
 * nd_tensordot(_to), N-D nd_dot(_to), nd_kron(_to), nd_einsum(_to). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <oti/real/ndarray.h>

static int n_passed = 0;
static int n_failed = 0;

static void check(int cond, const char* msg){
    if (cond){
        n_passed++;
    } else {
        fprintf(stderr, "FAILED: %s\n", msg);
        n_failed++;
    }
}

static int close_val(double a, double b, double tol){
    return isfinite(a) && isfinite(b) && fabs(a - b) <= tol * (1.0 + fabs(b));
}

static double get_lin(const ndarr_t* a, int64_t idx){
    return ((const double*)a->data)[idx];
}

static void fill_seq(ndarr_t* a, double start, double step){
    int64_t n = 1;
    int32_t i;
    double* p = (double*)a->data;
    for (i = 0; i < a->ndim; i++){ n *= a->shape[i]; }
    for (int64_t k = 0; k < n; k++){ p[k] = start + step * (double)k; }
}

static void test_tensordot(void){
    ndarr_t a, b, r, out, v;
    int64_t sa[3] = {2, 3, 4}, sb[3] = {3, 4, 2}, sc[2] = {2, 2};
    nd_init_empty(&a); nd_init_empty(&b); nd_init_empty(&r); nd_init_empty(&out);

    check(nd_alloc(NULL, OTI_F64, 3, sa, ND_LAYOUT_C, 0, &a) == OTI_OK, "alloc a (2,3,4)");
    check(nd_alloc(NULL, OTI_F64, 3, sb, ND_LAYOUT_C, 0, &b) == OTI_OK, "alloc b (3,4,2)");
    fill_seq(&a, 1.0, 0.5);
    fill_seq(&b, -2.0, 0.25);

    /* naxes = 2, default (last 2 of a with first 2 of b) -> (2, 2) */
    check(nd_tensordot(NULL, &a, &b, 2, NULL, NULL, &r) == OTI_OK && r.ndim == 2 &&
          r.shape[0] == 2 && r.shape[1] == 2, "tensordot default naxes=2 shape");
    {
        int ok = 1;
        for (int i = 0; i < 2; i++){
            for (int l = 0; l < 2; l++){
                double s = 0.0;
                for (int j = 0; j < 3; j++){
                    for (int k = 0; k < 4; k++){
                        s += get_lin(&a, (i * 3 + j) * 4 + k) * get_lin(&b, (j * 4 + k) * 2 + l);
                    }
                }
                if (!close_val(get_lin(&r, i * 2 + l), s, 1e-12)){ ok = 0; }
            }
        }
        check(ok, "tensordot default naxes=2 values");
    }
    nd_release(&r);

    /* explicit axes with negative index: contract axis 0 of a (2) with axis -1 of b (2) -> (3,4,3,4) */
    {
        int32_t ax_a[1] = {0}, ax_b[1] = {-1};
        check(nd_tensordot(NULL, &a, &b, 1, ax_a, ax_b, &r) == OTI_OK && r.ndim == 4 &&
              r.shape[0] == 3 && r.shape[1] == 4 && r.shape[2] == 3 && r.shape[3] == 4,
              "tensordot explicit neg axis shape");
        double expect = get_lin(&a, (0 * 3 + 1) * 4 + 2) * get_lin(&b, (2 * 4 + 3) * 2 + 0)
                      + get_lin(&a, (1 * 3 + 1) * 4 + 2) * get_lin(&b, (2 * 4 + 3) * 2 + 1);
        check(close_val(get_lin(&r, ((1 * 4 + 2) * 3 + 2) * 4 + 3), expect, 1e-12),
              "tensordot explicit neg axis value");
        nd_release(&r);
    }

    /* full contraction -> rank 0 */
    {
        int32_t ax_a[3] = {0, 1, 2}, ax_b[3] = {2, 0, 1};
        check(nd_tensordot(NULL, &a, &b, 3, ax_a, ax_b, &r) == OTI_OK && r.ndim == 0,
              "tensordot full contraction rank 0");
        double s = 0.0;
        for (int i = 0; i < 2; i++){
            for (int j = 0; j < 3; j++){
                for (int k = 0; k < 4; k++){
                    s += get_lin(&a, (i * 3 + j) * 4 + k) * get_lin(&b, (j * 4 + k) * 2 + i);
                }
            }
        }
        check(close_val(get_lin(&r, 0), s, 1e-12), "tensordot full contraction value");
        nd_release(&r);
    }

    /* naxes = 0 outer product */
    {
        ndarr_t x, y;
        int64_t s2[1] = {2}, s3[1] = {3};
        nd_init_empty(&x); nd_init_empty(&y);
        nd_alloc(NULL, OTI_F64, 1, s2, ND_LAYOUT_C, 0, &x);
        nd_alloc(NULL, OTI_F64, 1, s3, ND_LAYOUT_C, 0, &y);
        fill_seq(&x, 2.0, 1.0); fill_seq(&y, 4.0, 1.0);
        check(nd_tensordot(NULL, &x, &y, 0, NULL, NULL, &r) == OTI_OK && r.ndim == 2 &&
              r.shape[0] == 2 && r.shape[1] == 3 &&
              close_val(get_lin(&r, 0), 8.0, 1e-12) && close_val(get_lin(&r, 5), 18.0, 1e-12),
              "tensordot naxes=0 outer product");
        nd_release(&r); nd_release(&x); nd_release(&y);
    }

    /* non-contiguous transpose view + tensordot_to overlap */
    check(nd_view_transpose(&a, 3, (int32_t[]){2, 0, 1}, &v) == OTI_OK, "view transpose");
    {
        int32_t ax_a[1] = {0}, ax_b[1] = {1};
        check(nd_tensordot(NULL, &v, &b, 1, ax_a, ax_b, &r) == OTI_OK && r.ndim == 4 &&
              r.shape[0] == 2 && r.shape[1] == 3 && r.shape[2] == 3 && r.shape[3] == 2,
              "tensordot transposed view");
        nd_release(&r);
    }

    check(nd_alloc(NULL, OTI_F64, 2, sc, ND_LAYOUT_C, 0, &out) == OTI_OK, "alloc out (2,2)");
    check(nd_tensordot_to(NULL, &a, &b, 2, NULL, NULL, &out) == OTI_OK, "tensordot_to");
    /* self-overlap: m = a[0] (2x2), out = m */
    {
        ndarr_t m;
        int64_t sm[2] = {2, 2};
        nd_init_empty(&m);
        nd_alloc(NULL, OTI_F64, 2, sm, ND_LAYOUT_C, 0, &m);
        fill_seq(&m, 1.0, 1.0);
        check(nd_tensordot_to(NULL, &m, &m, 1, NULL, NULL, &m) == OTI_OK &&
              close_val(get_lin(&m, 0), 7.0, 1e-12) &&
              close_val(get_lin(&m, 1), 10.0, 1e-12) &&
              close_val(get_lin(&m, 2), 15.0, 1e-12) &&
              close_val(get_lin(&m, 3), 22.0, 1e-12),
              "tensordot_to self-overlap");
        nd_release(&m);
    }

    /* error cases */
    check(nd_tensordot(NULL, &a, &b, -1, NULL, NULL, &r) == OTI_ERR_ARGUMENT, "tensordot naxes<0");
    check(nd_tensordot(NULL, &a, &b, 1, (int32_t[]){0}, NULL, &r) == OTI_ERR_ARGUMENT, "tensordot one NULL");
    check(nd_tensordot(NULL, &a, &b, 1, (int32_t[]){5}, (int32_t[]){0}, &r) == OTI_ERR_INDEX, "tensordot bad idx");
    check(nd_tensordot(NULL, &a, &b, 2, (int32_t[]){0, 0}, (int32_t[]){0, 1}, &r) == OTI_ERR_ARGUMENT, "tensordot dup");
    check(nd_tensordot(NULL, &a, &b, 1, NULL, NULL, &r) == OTI_ERR_SHAPE, "tensordot mismatch (4 vs 3)");

    nd_release(&out); nd_release(&b); nd_release(&a);
}

static void test_nd_dot(void){
    ndarr_t a, b, v, sc, r, out;
    int64_t sa[3] = {2, 3, 4}, sb[3] = {5, 4, 2}, sv[1] = {4};
    nd_init_empty(&a); nd_init_empty(&b); nd_init_empty(&v);
    nd_init_empty(&sc); nd_init_empty(&r); nd_init_empty(&out);

    nd_alloc(NULL, OTI_F64, 3, sa, ND_LAYOUT_C, 0, &a);
    nd_alloc(NULL, OTI_F64, 3, sb, ND_LAYOUT_C, 0, &b);
    nd_alloc(NULL, OTI_F64, 1, sv, ND_LAYOUT_C, 0, &v);
    nd_alloc(NULL, OTI_F64, 0, NULL, ND_LAYOUT_C, 0, &sc);
    fill_seq(&a, 1.0, 1.0); fill_seq(&b, 0.5, 0.5); fill_seq(&v, 1.0, 1.0);
    ((double*)sc.data)[0] = 3.0;

    /* 3D . 3D -> (2,3,5,2) */
    check(nd_dot(NULL, &a, &b, &r) == OTI_OK && r.ndim == 4 &&
          r.shape[0] == 2 && r.shape[1] == 3 && r.shape[2] == 5 && r.shape[3] == 2,
          "nd_dot 3D.3D shape");
    {
        double s = 0.0;
        for (int k = 0; k < 4; k++){
            s += get_lin(&a, (1 * 3 + 2) * 4 + k) * get_lin(&b, (3 * 4 + k) * 2 + 1);
        }
        check(close_val(get_lin(&r, ((1 * 3 + 2) * 5 + 3) * 2 + 1), s, 1e-12),
              "nd_dot 3D.3D value");
    }
    nd_release(&r);

    /* 3D . 1D -> (2,3) */
    check(nd_dot(NULL, &a, &v, &r) == OTI_OK && r.ndim == 2 &&
          r.shape[0] == 2 && r.shape[1] == 3 &&
          close_val(get_lin(&r, 0), 1*1 + 2*2 + 3*3 + 4*4, 1e-12),
          "nd_dot 3D.1D");
    nd_release(&r);

    /* 0D . 3D -> (2,3,4) */
    check(nd_dot(NULL, &sc, &a, &r) == OTI_OK && r.ndim == 3 &&
          close_val(get_lin(&r, 0), 3.0, 1e-12) && close_val(get_lin(&r, 23), 72.0, 1e-12),
          "nd_dot 0D.3D");
    nd_release(&r);

    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){2, 3}, ND_LAYOUT_C, 0, &out);
    check(nd_dot_to(NULL, &a, &v, &out) == OTI_OK && close_val(get_lin(&out, 0), 30.0, 1e-12),
          "nd_dot_to 3D.1D");

    nd_release(&out); nd_release(&sc); nd_release(&v); nd_release(&b); nd_release(&a);
}

static void test_kron(void){
    ndarr_t a, b, r, v1, m2;
    nd_init_empty(&a); nd_init_empty(&b); nd_init_empty(&r);
    nd_init_empty(&v1); nd_init_empty(&m2);

    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){2, 2}, ND_LAYOUT_C, 0, &a);
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){2, 3}, ND_LAYOUT_C, 0, &b);
    fill_seq(&a, 1.0, 1.0); /* [[1,2],[3,4]] */
    fill_seq(&b, 1.0, 1.0); /* [[1,2,3],[4,5,6]] */

    check(nd_kron(NULL, &a, &b, &r) == OTI_OK && r.ndim == 2 &&
          r.shape[0] == 4 && r.shape[1] == 6, "kron 2D shape");
    check(close_val(get_lin(&r, 0), 1.0, 1e-12) &&
          close_val(get_lin(&r, 3), 2.0, 1e-12) &&
          close_val(get_lin(&r, 3 * 6 + 5), 24.0, 1e-12), "kron 2D values");
    nd_release(&r);

    /* mismatched ranks: (2,) kron (2,3) -> (2,6) */
    nd_alloc(NULL, OTI_F64, 1, (int64_t[]){2}, ND_LAYOUT_C, 0, &v1);
    fill_seq(&v1, 10.0, 10.0); /* [10, 20] */
    check(nd_kron(NULL, &v1, &b, &r) == OTI_OK && r.ndim == 2 &&
          r.shape[0] == 2 && r.shape[1] == 6 &&
          close_val(get_lin(&r, 0), 10.0, 1e-12) &&
          close_val(get_lin(&r, 3), 20.0, 1e-12) &&
          close_val(get_lin(&r, 6 + 5), 120.0, 1e-12), "kron 1D x 2D");
    nd_release(&r);

    /* 0D kron 2D */
    nd_alloc(NULL, OTI_F64, 0, NULL, ND_LAYOUT_C, 0, &m2);
    ((double*)m2.data)[0] = 5.0;
    check(nd_kron(NULL, &m2, &a, &r) == OTI_OK && r.ndim == 2 &&
          close_val(get_lin(&r, 3), 20.0, 1e-12), "kron 0D x 2D");
    nd_release(&r);

    nd_release(&m2); nd_release(&v1); nd_release(&b); nd_release(&a);
}

static void test_einsum(void){
    ndarr_t a, b, t4, m2, u, v, r, out;
    nd_init_empty(&a); nd_init_empty(&b); nd_init_empty(&t4); nd_init_empty(&m2);
    nd_init_empty(&u); nd_init_empty(&v); nd_init_empty(&r); nd_init_empty(&out);

    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){3, 3}, ND_LAYOUT_C, 0, &a);
    fill_seq(&a, 1.0, 1.0); /* [[1,2,3],[4,5,6],[7,8,9]] */

    /* trace */
    check(nd_einsum(NULL, "ii->", &a, NULL, &r) == OTI_OK && r.ndim == 0 &&
          close_val(get_lin(&r, 0), 15.0, 1e-12), "einsum trace ii->");
    nd_release(&r);

    /* diagonal */
    check(nd_einsum(NULL, "ii->i", &a, NULL, &r) == OTI_OK && r.ndim == 1 &&
          r.shape[0] == 3 && close_val(get_lin(&r, 0), 1.0, 1e-12) &&
          close_val(get_lin(&r, 1), 5.0, 1e-12) && close_val(get_lin(&r, 2), 9.0, 1e-12),
          "einsum diag ii->i");
    nd_release(&r);

    /* transpose */
    check(nd_einsum(NULL, "ij->ji", &a, NULL, &r) == OTI_OK && r.ndim == 2 &&
          close_val(get_lin(&r, 1), 4.0, 1e-12) && close_val(get_lin(&r, 3), 2.0, 1e-12),
          "einsum transpose ij->ji");
    nd_release(&r);

    /* row sum */
    check(nd_einsum(NULL, "ij->i", &a, NULL, &r) == OTI_OK && r.ndim == 1 &&
          close_val(get_lin(&r, 0), 6.0, 1e-12) && close_val(get_lin(&r, 2), 24.0, 1e-12),
          "einsum sum ij->i");
    nd_release(&r);

    /* matmul explicit and implicit */
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){3, 2}, ND_LAYOUT_C, 0, &b);
    fill_seq(&b, 1.0, 1.0);
    check(nd_einsum(NULL, "ij,jk->ik", &a, &b, &r) == OTI_OK && r.ndim == 2 &&
          r.shape[0] == 3 && r.shape[1] == 2 &&
          close_val(get_lin(&r, 0), 1*1 + 2*3 + 3*5, 1e-12) &&
          close_val(get_lin(&r, 5), 7*2 + 8*4 + 9*6, 1e-12), "einsum ij,jk->ik");
    nd_release(&r);

    check(nd_einsum(NULL, "ij,jk", &a, &b, &r) == OTI_OK && r.ndim == 2 &&
          close_val(get_lin(&r, 0), 22.0, 1e-12) &&
          close_val(get_lin(&r, 5), 100.0, 1e-12), "einsum implicit ij,jk");
    nd_release(&r);

    /* inner and outer */
    nd_alloc(NULL, OTI_F64, 1, (int64_t[]){3}, ND_LAYOUT_C, 0, &u);
    nd_alloc(NULL, OTI_F64, 1, (int64_t[]){3}, ND_LAYOUT_C, 0, &v);
    fill_seq(&u, 1.0, 1.0); fill_seq(&v, 4.0, 1.0);
    check(nd_einsum(NULL, "i,i->", &u, &v, &r) == OTI_OK && r.ndim == 0 &&
          close_val(get_lin(&r, 0), 32.0, 1e-12), "einsum inner i,i->");
    nd_release(&r);

    check(nd_einsum(NULL, "i,j->ij", &u, &v, &r) == OTI_OK && r.ndim == 2 &&
          close_val(get_lin(&r, 0), 4.0, 1e-12) && close_val(get_lin(&r, 8), 18.0, 1e-12),
          "einsum outer i,j->ij");
    nd_release(&r);

    /* 4D stiffness-strain contraction ijkl,kl->ij */
    nd_alloc(NULL, OTI_F64, 4, (int64_t[]){2, 2, 2, 2}, ND_LAYOUT_C, 0, &t4);
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){2, 2}, ND_LAYOUT_C, 0, &m2);
    fill_seq(&t4, 0.5, 0.5); fill_seq(&m2, 1.0, 1.0);
    check(nd_einsum(NULL, "ijkl,kl->ij", &t4, &m2, &r) == OTI_OK && r.ndim == 2 &&
          r.shape[0] == 2 && r.shape[1] == 2, "einsum ijkl,kl->ij shape");
    {
        int ok = 1;
        for (int i = 0; i < 2; i++){
            for (int j = 0; j < 2; j++){
                double s = 0.0;
                for (int k = 0; k < 2; k++){
                    for (int l = 0; l < 2; l++){
                        s += get_lin(&t4, ((i * 2 + j) * 2 + k) * 2 + l) * get_lin(&m2, k * 2 + l);
                    }
                }
                if (!close_val(get_lin(&r, i * 2 + j), s, 1e-12)){ ok = 0; }
            }
        }
        check(ok, "einsum ijkl,kl->ij values");
    }
    nd_release(&r);

    /* batched ellipsis */
    {
        ndarr_t ba, bb;
        nd_init_empty(&ba); nd_init_empty(&bb);
        nd_alloc(NULL, OTI_F64, 3, (int64_t[]){2, 3, 3}, ND_LAYOUT_C, 0, &ba);
        nd_alloc(NULL, OTI_F64, 3, (int64_t[]){2, 3, 2}, ND_LAYOUT_C, 0, &bb);
        fill_seq(&ba, 1.0, 0.5); fill_seq(&bb, 1.0, 0.25);
        check(nd_einsum(NULL, "...ij,...jk->...ik", &ba, &bb, &r) == OTI_OK && r.ndim == 3 &&
              r.shape[0] == 2 && r.shape[1] == 3 && r.shape[2] == 2,
              "einsum batched ...ij,...jk->...ik shape");
        double s = 0.0;
        for (int k = 0; k < 3; k++){
            s += get_lin(&ba, (1 * 3 + 2) * 3 + k) * get_lin(&bb, (1 * 3 + k) * 2 + 1);
        }
        check(close_val(get_lin(&r, (1 * 3 + 2) * 2 + 1), s, 1e-12),
              "einsum batched value");
        nd_release(&r); nd_release(&ba); nd_release(&bb);
    }

    /* einsum_to with overlap */
    nd_alloc(NULL, OTI_F64, 2, (int64_t[]){3, 3}, ND_LAYOUT_C, 0, &out);
    nd_assign(NULL, &a, &out);
    check(nd_einsum_to(NULL, "ij->ji", &out, NULL, &out) == OTI_OK &&
          close_val(get_lin(&out, 1), 4.0, 1e-12) && close_val(get_lin(&out, 3), 2.0, 1e-12),
          "einsum_to self-overlap transpose");

    /* error cases */
    check(nd_einsum(NULL, "ij,jk->ix", &a, &b, &r) == OTI_ERR_ARGUMENT, "einsum unknown out label");
    check(nd_einsum(NULL, "ijk->i", &a, NULL, &r) == OTI_ERR_SHAPE, "einsum rank mismatch");
    check(nd_einsum(NULL, "ij->ji", &a, &b, &r) == OTI_ERR_ARGUMENT, "einsum arity mismatch");

    nd_release(&out); nd_release(&v); nd_release(&u); nd_release(&m2);
    nd_release(&t4); nd_release(&b); nd_release(&a);
}

int main(void){
    test_tensordot();
    test_nd_dot();
    test_kron();
    test_einsum();

    printf("test_real_ndarray_tensor: %d passed, %d failed\n", n_passed, n_failed);
    return n_failed == 0 ? 0 : 1;
}
