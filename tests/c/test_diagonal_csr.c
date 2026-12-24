/* Tests for diagonal LIL / CSR sparse matrices (include/oti/diagonal/csr/csr.h). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <oti/oti.h>
#include <oti/diagonal.h>

static int n_failed = 0;
static uint64_t g_rng = 0xD1A60C5A11223344ULL;

static const bases_t SET_A[2] = {1, 2};
static const bases_t SET_B[4] = {1, 2, 3, 4};
static const bases_t SET_C[2] = {1, 3};
static const bases_t SET_D[2] = {2, 4};
static const bases_t SET_E[2] = {3, 4};

static void check(int cond, const char* name){
    if (!cond){
        fprintf(stderr, "FAILED: %s\n", name);
        n_failed++;
    } else {
        printf("passed: %s\n", name);
    }
}

static coeff_t rng_val(void){
    g_rng = g_rng * 6364136223846793005ULL + 1442695040888963407ULL;
    return ((double)(g_rng >> 11) / 9007199254740992.0) * 2.0 - 1.0 + 1e-3;
}

static int approx(coeff_t a, coeff_t b, double tol){
    double s = fmax(1.0, fmax(fabs(a), fabs(b)));
    return fabs(a - b) <= tol * s;
}

static dssotinum_t make_scalar(coeff_t re, const bases_t* bases, bases_t k, ord_t trc){
    dssotinum_t x = dssoti_create_empty(bases, k, trc);
    ord_t p;
    bases_t u;
    x.re = re;
    for (p = 1; p <= trc; p++){
        for (u = 0; u < k; u++){
            x.p_im[dssoti_im_index(k, p, u)] = 0.4 * rng_val();
        }
    }
    x.act_order = (k > 0) ? trc : 0;
    return x;
}

static oarrdss_t make_soa(const bases_t* bases, bases_t k, uint64_t nr, uint64_t nc, ord_t trc){
    oarrdss_t a = oarrdss_zeros(bases, k, nr, nc, trc);
    uint64_t nb = 1, i, n;
    (void)oarrdss_nblocks_checked(k, trc, &nb);
    n = nb * oarrdss_size(&a);
    for (i = 0; i < n; i++){
        oarrdss_data(&a)[i] = rng_val();
    }
    oarrdss_set_act_order(&a, (k > 0) ? trc : 0);
    return a;
}

static int soa_approx(const oarrdss_t* a, const oarrdss_t* b, double tol){
    uint64_t nr = oarrdss_nrows(a), nc = oarrdss_ncols(a), i, j;
    dssotinum_t ea = dssoti_init(), eb = dssoti_init();
    int ok = (oarrdss_nrows(b) == nr && oarrdss_ncols(b) == nc);
    for (i = 0; i < nr && ok; i++){
        for (j = 0; j < nc && ok; j++){
            bases_t u;
            ord_t p, maxo;
            oarrdss_get_item_to(i, j, a, &ea);
            oarrdss_get_item_to(i, j, b, &eb);
            if (!approx(ea.re, eb.re, tol)){ ok = 0; break; }
            maxo = (ea.trc_order > eb.trc_order) ? ea.trc_order : eb.trc_order;
            for (p = 1; p <= maxo && ok; p++){
                for (u = 0; u < ea.nbases && ok; u++){
                    if (!approx(dssoti_get_item_base(ea.p_bases[u], p, &ea),
                                dssoti_get_item_base(ea.p_bases[u], p, &eb), tol)){ ok = 0; }
                }
                for (u = 0; u < eb.nbases && ok; u++){
                    if (!approx(dssoti_get_item_base(eb.p_bases[u], p, &ea),
                                dssoti_get_item_base(eb.p_bases[u], p, &eb), tol)){ ok = 0; }
                }
            }
        }
    }
    dssoti_free(&ea);
    dssoti_free(&eb);
    return ok;
}

static void test_lil_and_check(void){
    lildss_t lil = lildss_init(20, 20), lil2 = lildss_init(1, 1);
    dssotinum_t v1 = make_scalar(2.0, SET_A, 2, 3);
    dssotinum_t v2 = make_scalar(3.0, SET_D, 2, 2);
    dssotinum_t sum = dssoti_init();
    oarrdss_t blk = make_soa(SET_A, 2, 2, 2, 3);
    oarrdss_t val = oarrdss_init(), dense = oarrdss_init();
    uint64_t rows[2] = {1, 1}, cols[2] = {2, 3}, badr[2] = {1, 99};
    uint64_t i, j;
    int64_t *idx, *ptr;
    csrdss_t K;

    check(lildss_get(&lil, 3, 4) == NULL, "lil_get_missing");
    check(lildss_set(&lil, 3, 4, &v1) == CSRDSS_OK, "lil_set");
    check(lildss_get(&lil, 3, 4)->re == 2.0, "lil_get_set");
    check(lildss_add(&lil, 3, 4, &v2) == CSRDSS_OK, "lil_add");
    dssoti_sum_oo_to(&v1, &v2, &sum);
    check(dssoti_is_equal(lildss_get(&lil, 3, 4), &sum, 1e-14), "lil_add_exact");
    check(lildss_set_r(&lil, 3, 4, 5.5) == CSRDSS_OK
          && lildss_get(&lil, 3, 4)->nbases == 0 && lildss_get(&lil, 3, 4)->re == 5.5,
          "lil_set_r_replaces");

    // add_block with repeated row + rollback check on out-of-range row
    check(lildss_add_block(&lil, badr, 2, cols, 2, &blk) == CSRDSS_ERR_INDEX, "lil_add_block_oob");
    check(lildss_add_block(&lil, rows, 2, cols, 2, &blk) == CSRDSS_OK, "lil_add_block_dup_row");
    check(lildss_add_block(&lil, rows, 2, cols, 2, &blk) == CSRDSS_OK, "lil_add_block_inplace");

    // Hash table growth (>200 entries) + explicit zero kept
    for (i = 0; i < 15; i++){
        for (j = 0; j < 15; j++){
            lildss_set_r(&lil, i, j, (i == j) ? 0.0 : (double)(i * 15 + j));
        }
    }
    check(lil.nnz == 225, "lil_hash_growth_225");
    check(lildss_copy_to(&lil, &lil2) == CSRDSS_OK && lil2.nnz == lil.nnz, "lil_copy_to");
    check(lildss_trc_order(&lil2) == 0, "lil_trc_order");

    // Build CSR and check sorting + duplicate-column check + to_dense
    idx = (int64_t*)malloc((size_t)lil.nnz * sizeof(int64_t));
    ptr = (int64_t*)malloc((size_t)(lil.nrows + 1) * sizeof(int64_t));
    check(lildss_to_csr(&lil, &val, idx, ptr) == CSRDSS_OK, "lil_to_csr");
    K.p_val = &val; K.p_indices = idx; K.p_indptr = ptr; K.nrows = lil.nrows; K.ncols = lil.ncols;
    check(csrdss_check(&K) == CSRDSS_OK, "csr_check_ok");
    check(csrdss_to_dense(&K, &dense) == OTI_OK && oarrdss_nrows(&dense) == 20, "csr_to_dense");

    // Corrupt CSR checks
    ptr[0] = 1;
    check(csrdss_check(&K) == CSRDSS_ERR_INDEX, "csr_check_bad_indptr0");
    ptr[0] = 0; idx[0] = 999;
    check(csrdss_check(&K) == CSRDSS_ERR_INDEX, "csr_check_bad_col");

    // Duplicate column entries sum in to_dense
    {
        oarrdss_t dv = make_soa(SET_A, 2, 2, 1, 2);
        int64_t didx[2] = {1, 1}, dptr[3] = {0, 2, 2};
        csrdss_t Kd = {&dv, didx, dptr, 2, 2};
        oarrdss_t dd = oarrdss_init();
        check(csrdss_check(&Kd) == CSRDSS_OK && csrdss_to_dense(&Kd, &dd) == OTI_OK
              && approx(oarrdss_data(&dd)[2], oarrdss_data(&dv)[0] + oarrdss_data(&dv)[1], 1e-14),
              "csr_dup_cols_sum");
        oarrdss_free(&dv); oarrdss_free(&dd);
    }

    free(idx); free(ptr);
    oarrdss_free(&val); oarrdss_free(&dense); oarrdss_free(&blk);
    dssoti_free(&v1); dssoti_free(&v2); dssoti_free(&sum);
    lildss_free(&lil); lildss_free(&lil2);
}

static lildss_t make_system(uint64_t n, const bases_t* bases, bases_t k, ord_t trc){
    lildss_t lil = lildss_init(n, n);
    uint64_t i, j;
    for (i = 0; i < n; i++){
        for (j = (i >= 2) ? i - 2 : 0; j <= i + 2 && j < n; j++){
            if (i == j && i % 2 == 0){
                lildss_set_r(&lil, i, j, 10.0 + rng_val());
            } else {
                dssotinum_t v = make_scalar((i == j) ? 10.0 + rng_val() : rng_val(), bases, k, trc);
                lildss_set(&lil, i, j, &v);
                dssoti_free(&v);
            }
        }
    }
    return lil;
}

static void test_matmul_and_solve(void){
    static const struct { const bases_t* bk; bases_t kk; const bases_t* bx; bases_t kx; ord_t tk; ord_t tx; const char* tag; } SC[4] = {
        {SET_A, 2, SET_A, 2, 3, 3, "same"},
        {SET_A, 2, SET_B, 4, 3, 3, "leading"},
        {SET_C, 2, SET_D, 2, 4, 2, "interleaved_mixed_ord"},
        {SET_A, 2, SET_E, 2, 2, 4, "disjoint_mixed_ord"},
    };
    dhelpl_t dhl;
    int si;
    uint64_t n = 10, m = 3;

    dhelp_load("", &dhl);
    for (si = 0; si < 4; si++){
        lildss_t lil = make_system(n, SC[si].bk, SC[si].kk, SC[si].tk);
        oarrdss_t Kval = oarrdss_init(), Kdense = oarrdss_init();
        oarrdss_t X = make_soa(SC[si].bx, SC[si].kx, n, m, SC[si].tx);
        oarrdss_t Xc = oarrdss_init(), Y = oarrdss_init(), Yref = oarrdss_init();
        int64_t* idx = (int64_t*)malloc((size_t)lil.nnz * sizeof(int64_t));
        int64_t* ptr = (int64_t*)malloc((size_t)(n + 1) * sizeof(int64_t));
        csrdss_t K;
        char msg[128];

        lildss_to_csr(&lil, &Kval, idx, ptr);
        K.p_val = &Kval; K.p_indices = idx; K.p_indptr = ptr; K.nrows = n; K.ncols = n;
        csrdss_to_dense(&K, &Kdense);

        // matmul vs dense oarrdss_matmul_OO_to (including C-order X and alias res == X)
        snprintf(msg, sizeof(msg), "csr_matmul_%s", SC[si].tag);
        check(csrdss_matmul_to(&K, &X, &Y) == CSRDSS_OK
              && oarrdss_matmul_OO_to(&Kdense, &X, &Yref) == OTI_OK
              && soa_approx(&Y, &Yref, 1e-12), msg);

        oarrdss_reshape_copy_to(&X, 2, (int64_t[]){n, m}, ND_LAYOUT_C, &Xc);
        check(csrdss_matmul_to(&K, &Xc, &Y) == CSRDSS_OK && soa_approx(&Y, &Yref, 1e-12),
              "csr_matmul_c_order_x");
        check(csrdss_matmul_to(&K, &Xc, &Xc) == CSRDSS_OK && soa_approx(&Xc, &Yref, 1e-12),
              "csr_matmul_alias_x");

        // Compare against pure-direction csrss_matmul_to oracle
        {
            oarrss_t sKval = oarrss_init(), sX = oarrss_init(), sY = oarrss_init();
            oarrdss_t proj = oarrdss_init();
            csrss_t sK;
            oarrdss_to_oarrss_to(&Kval, &sKval);
            oarrdss_to_oarrss_to(&X, &sX);
            sK.p_val = &sKval; sK.p_indices = idx; sK.p_indptr = ptr; sK.nrows = n; sK.ncols = n;
            check(csrss_matmul_to(&sK, &sX, &sY, dhl) == CSRSS_OK
                  && oarrdss_from_oarrss_to(&sY, &proj) == OTI_OK
                  && soa_approx(&Yref, &proj, 1e-12), "csr_matmul_vs_csrss_oracle");
            oarrss_free(&sKval); oarrss_free(&sX); oarrss_free(&sY); oarrdss_free(&proj);
        }

        // Order-by-order linear solve using csrdss_solve_init + csrdss_solve_rhs
        {
            oarrdss_t u = oarrdss_init(), uref = oarrdss_init();
            coeff_t* lu = (coeff_t*)malloc((size_t)(n * n) * sizeof(coeff_t));
            int* ipiv = (int*)malloc((size_t)n * sizeof(int));
            int info = 0;
            ord_t trc, p;
            bases_t ku;
            uint64_t sz = n * m;

            memcpy(lu, oarrdss_data(&Kdense), (size_t)(n * n) * sizeof(coeff_t));
            oti_dgetrf((int)n, (int)n, lu, (int)n, ipiv, &info);
            check(info == 0 && csrdss_solve_init(&K, &X, &u) == CSRDSS_OK, "csr_solve_init");
            trc = oarrdss_trc_order(&u);
            ku  = oarrdss_nbases(&u);

            // Order 0 solve
            oti_dgetrs('N', (int)n, (int)m, lu, (int)n, ipiv, oarrdss_data(&u), (int)n, &info);
            for (p = 1; p <= trc; p++){
                check(csrdss_solve_rhs(&K, &u, p) == CSRDSS_OK, "csr_solve_rhs");
                oti_dgetrs('N', (int)n, (int)(ku * m), lu, (int)n, ipiv,
                           oarrdss_data(&u) + oarrdss_order_offset(ku, p) * sz, (int)n, &info);
            }
            oarrdss_solve_to(&Kdense, &X, &uref);
            snprintf(msg, sizeof(msg), "csr_solve_vs_dense_%s", SC[si].tag);
            check(info == 0 && soa_approx(&u, &uref, 1e-11), msg);

            // Error checks on solve_rhs
            {
                oarrdss_t u_c = oarrdss_init();
                oarrdss_reshape_copy_to(&u, 2, (int64_t[]){n, m}, ND_LAYOUT_C, &u_c);
                check(csrdss_solve_rhs(&K, &u, 0) == CSRDSS_ERR_ORDER, "csr_solve_rhs_ord0");
                check(csrdss_solve_rhs(&K, &u, (ord_t)(trc + 1)) == CSRDSS_ERR_ORDER, "csr_solve_rhs_ord_hi");
                check(csrdss_solve_rhs(&K, &u_c, 1) == OTI_ERR_LAYOUT, "csr_solve_rhs_noncanon");
                oarrdss_free(&u_c);
            }
            u.blocks.flags &= ~ND_WRITEABLE;
            check(csrdss_solve_rhs(&K, &u, 1) == OTI_ERR_READONLY, "csr_solve_rhs_readonly");
            u.blocks.flags |= ND_WRITEABLE;
            {
                oarrdss_t small_u = oarrdss_zeros(SET_D, 2, n, m, trc);
                if (si == 0){
                    check(csrdss_solve_rhs(&K, &small_u, 1) == CSRDSS_ERR_SET, "csr_solve_rhs_bad_set");
                }
                oarrdss_free(&small_u);
            }

            free(lu); free(ipiv);
            oarrdss_free(&u); oarrdss_free(&uref);
        }

        free(idx); free(ptr);
        oarrdss_free(&Kval); oarrdss_free(&Kdense);
        oarrdss_free(&X); oarrdss_free(&Xc); oarrdss_free(&Y); oarrdss_free(&Yref);
        lildss_free(&lil);
    }
    dhelp_free(&dhl);
}

int main(void){
    test_lil_and_check();
    test_matmul_and_solve();
    printf("test_diagonal_csr: %d failure(s)\n", n_failed);
    return (n_failed == 0) ? 0 : 1;
}
