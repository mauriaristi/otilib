// Dense SoA linear algebra (PLAN-dense-update.md): LU, solve, inverse, determinant through the oti_d*
// LAPACK wrappers (include/oti/dense/soa/linalg.h).
//
// Owner: WP3 (dense-port). Unity-included from src/c/dense.c, so every static helper here carries the
// prefix dnol_ (all dense sources share one translation unit).


// *******************************************************************************************************
// Allocates nblocks * blocksize reals, checking the byte count and the dense byte budget. Returns NULL
// on overflow, above the budget, or on failure
// (and never NULL for a zero count, so that NULL means failure).
static coeff_t* dnol_alloc(uint64_t nblocks, uint64_t blocksize){

    if (blocksize != 0 && nblocks > SIZE_MAX / sizeof(coeff_t) / blocksize){
        return NULL;
    }

    // A scratch buffer far above the byte budget is refused before anything is written to it.
    if (dnsm_budget(nblocks * blocksize) != DN_OK){
        return NULL;
    }

    return (coeff_t*)malloc((size_t)(nblocks * blocksize) * sizeof(coeff_t) + 1);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A call-local buffer of nbytes from the calling thread's scratch arena (nd_alloc(ND_ALLOC_SCRATCH),
// the 7a allocation fix): *p gets its memory, `hold` keeps it until nd_release(hold), which must run on
// this thread before the call returns. coeff_bytes > 0 also charges that many coefficient bytes to the
// dense byte budget (dnsm_budget()). DN_ERR_MEMORY on a failure (hold left empty).
static int dnol_scratch(size_t nbytes, size_t coeff_bytes, ndarr_t* hold, void** p){

    int64_t len = (nbytes > 0) ? (int64_t)nbytes : 1;

    nd_init_empty(hold);
    *p = NULL;

    if (nbytes > (size_t)INT64_MAX || (coeff_bytes > 0 && dnsm_budget(coeff_bytes / sizeof(coeff_t))
                                                         != DN_OK)){
        return DN_ERR_MEMORY;
    }

    if (nd_alloc(NULL, OTI_U8, 1, &len, ND_LAYOUT_C, ND_ALLOC_SCRATCH, hold) != OTI_OK){
        return DN_ERR_MEMORY;
    }

    *p = hold->data;

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Call-local scratch buffer for nblocks * blocksize reals, with overflow and dense byte-budget checks.
static int dnol_scratch_reals(uint64_t nblocks, uint64_t blocksize, ndarr_t* hold, coeff_t** p){

    void* vp = NULL;
    size_t nbytes;
    int status;

    nd_init_empty(hold);
    *p = NULL;

    if (blocksize != 0 && nblocks > SIZE_MAX / sizeof(coeff_t) / blocksize){
        return DN_ERR_MEMORY;
    }

    nbytes = (size_t)(nblocks * blocksize) * sizeof(coeff_t);
    status = dnol_scratch(nbytes, nbytes, hold, &vp);

    if (status == DN_OK){
        *p = (coeff_t*)vp;
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// A call-local canonical array over (nact, trc) of element shape S on the scratch arena (meta in its
// extra zone): for the arrays that never leave a call (inv's identity, solve's LU copy). Released by
// oarr_free() on this thread. The contents are unspecified.
static int dnol_scratch_array(bases_t nact, const dnob_shape_t* S, ord_t trc, oarr_t* res){

    uint64_t size;
    size_t need;
    int status;

    oarr_init_empty(res);

    if (dnob_shape_size_s(S, &size) != DN_OK || dnob_nreals(nact, trc, size, &need) != DN_OK
        || dnob_layout_ok(dnob_nblocks(nact, trc), S) != DN_OK){
        return DN_ERR_MEMORY;
    }

    status = dnob_new_owned_f(res, need, nact, trc, ND_ALLOC_SCRATCH);

    if (status != DN_OK){
        return status;
    }

    res->cap = nact;
    dnob_set_layout(res, dnob_nblocks(nact, trc), S);

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// LU factorization of a canonical square matrix on the scratch arena: lu->A a scratch copy of A, the
// pivots in `ipiv_hold` (released with dnol_lu_scratch_free()). Returns as oarr_lu_factor().
static int dnol_lu_scratch(const oarr_t* A, oarr_lu_t* lu, ndarr_t* ipiv_hold){

    dnob_shape_t S = dnob_shape_of(A);
    size_t n;
    int info = 0, status;
    void* p;

    oarr_init_empty(&lu->A);
    lu->p_ipiv = NULL;
    nd_init_empty(ipiv_hold);
    S.layout   = ND_LAYOUT_F;

    status = dnol_scratch_array(oarr_nact(A), &S, oarr_trc_order(A), &lu->A);

    if (status != DN_OK){
        return status;
    }

    n = dnob_used(A);

    if (n > 0){
        memcpy(oarr_data(&lu->A), oarr_data(A), n * sizeof(coeff_t));
    }

    oarr_set_act_order(&lu->A, oarr_act_order(A));

    status = dnol_scratch((size_t)oarr_nrows(A) * sizeof(int), 0, ipiv_hold, &p);

    if (status != DN_OK){
        return status;
    }

    lu->p_ipiv = (int*)p;

    if (oarr_nrows(A) > 0){

        oti_dgetrf((int)oarr_nrows(A), (int)oarr_nrows(A), oarr_data(&lu->A), (int)oarr_nrows(A),
                   lu->p_ipiv, &info);

        if (info < 0){
            return DN_ERR_ARGUMENT;
        }

    }

    return info;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Releases a dnol_lu_scratch() factorization.
static void dnol_lu_scratch_free(oarr_lu_t* lu, ndarr_t* ipiv_hold){

    oarr_free(&lu->A);
    nd_release(ipiv_hold);
    lu->p_ipiv = NULL;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether the product a * b fits the LAPACK integers, without wrapping around in uint64_t.
static int dnol_fits_prod(uint64_t a, uint64_t b){

    return oti_lapack_fits(a) && (a == 0 || b <= UINT64_MAX / a) && oti_lapack_fits(a * b);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Largest N_p(k) for p in 1..trc (at least 1).
static ndir_t dnol_max_ndir(bases_t k, ord_t trc){

    ndir_t n, nmax = 1;
    ord_t p;

    for (p = 1; p <= trc; p++){

        n    = sshelp_ndir_order(k, p);
        nmax = (n > nmax) ? n : nmax;

    }

    return nmax;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_lu_factor(const oarr_t* A, oarr_lu_t* lu){

    if (dnob_check_kind(A) != DN_OK){
        return DN_ERR_ARGUMENT;
    }

    DNOB_IN1(A, NULL, oarr_lu_factor(c_.in[0], lu));

    int info = 0, status;

    if (lu == NULL){
        return DN_ERR_ARGUMENT;
    }

    oarr_init_empty(&lu->A);
    lu->p_ipiv = NULL;

    if (A == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (!dnob_is_matrix(A) || oarr_nrows(A) != oarr_ncols(A) || !oti_lapack_fits(oarr_nrows(A))){
        return DN_ERR_SIZE;
    }

    status = oarr_copy_to(A, &lu->A);

    if (status != DN_OK){
        return status;
    }

    lu->p_ipiv = (int*)malloc((size_t)oarr_nrows(A) * sizeof(int) + 1);

    if (lu->p_ipiv == NULL){
        return DN_ERR_MEMORY;
    }

    if (oarr_nrows(A) > 0){

        oti_dgetrf((int)oarr_nrows(A), (int)oarr_nrows(A), oarr_data(&lu->A), (int)oarr_nrows(A),
                   lu->p_ipiv, &info);

        if (info < 0){
            return DN_ERR_ARGUMENT;
        }

    }

    return info;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarr_lu_free(oarr_lu_t* lu){

    if (lu == NULL){
        return;
    }

    oarr_free(&lu->A);
    free(lu->p_ipiv);

    lu->p_ipiv = NULL;

}
// -------------------------------------------------------------------------------------------------------


// The batched paths of oarr_solve_to() / oarr_inv_to() (defined below).
static int dnol_solve_nd(const oarr_t* K, const oarr_t* b, oarr_t* x, dhelpl_t dhl);
static int dnol_inv_nd(const oarr_t* A, oarr_t* res, dhelpl_t dhl);


// *******************************************************************************************************
// Tells whether writing `x` could change `y`: the same array, the same data, or the same buffer (a
// temporary view such as oarr_view_matrix() holds no reference, so sharing is not always counted).
static inline int dnol_shares(const oarr_t* x, const oarr_t* y){

    return x == y || dnoa_aliases(x, y) || (x->blocks.buf != NULL && x->blocks.buf == y->blocks.buf);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Solves A x = b order by order with a factorization `lu` of A (lu->A canonical, real block = LU
// factors):
// b is a canonical array of shape (n,) or (n, m), or NULL for the n x n identity over no bases at A's
// truncation order (oarr_inv_to(): no identity array is built). na0 is then the 1-norm of A's real block
// (else unused), and the higher orders use the tangent solves of oti/core/tangent.h. x gets b's shape
// ((n, n) for the identity) over max(nact) bases at max(trc). The solution is computed in x's buffer, or
// in a call-local one when x shares memory with b or lu->A. Returns DN_OK, a DN_ERR_* status or info > 0
// (a zero pivot: the real part is singular).
static int dnol_lu_solve(const oarr_lu_t* lu, const oarr_t* b, double na0, oarr_t* x, dhelpl_t dhl){

    const oarr_t* A = &lu->A;
    uint64_t n = oarr_nrows(A), m, sa, sx, i;
    bases_t nu;
    ord_t trc, atop, act, p, s, act_b;
    ndir_t nimag, Np;
    size_t nreals;
    dnob_shape_t S;
    coeff_t *Aexp = NULL, *X = NULL, *work = NULL, *Xp;
    const coeff_t* Au;
    oti_tangent_t tg = {0};
    int status = DN_OK, info = 0, local;

    // b's shape: a vector (m = 1, x is (n,)), a matrix (m columns), or the identity (m = n).
    if (b == NULL){
        m = n;
    } else if (oarr_ndim(b) == 1){
        m = 1;
    } else {
        m = oarr_ncols(b);
    }

    if (!dnob_is_matrix(A) || (b != NULL && oarr_ndim(b) != 1 && !dnob_is_matrix(b))
        || oarr_nrows(A) != oarr_ncols(A) || (b != NULL && oarr_nrows(b) != n) || !oti_lapack_fits(n)
        || !oti_lapack_fits(m)){
        return DN_ERR_SIZE;
    }

    if (n > 0 && lu->p_ipiv == NULL){
        return DN_ERR_ARGUMENT;
    }

    for (i = 0; i < n; i++){

        if (lu->p_ipiv[i] < 1 || (uint64_t)lu->p_ipiv[i] > n){
            return DN_ERR_PIVOT;
        }

    }

    // A factorization of a singular matrix: info > 0 as dgetrf gives it (the first zero pivot, 1-based).
    for (i = 0; i < n; i++){

        if (oarr_data(A)[i + i * n] == 0.0){
            return (int)(i + 1);
        }

    }

    sa    = n * n;
    sx    = n * m;
    act_b = (b != NULL) ? oarr_act_order(b) : 0;
    nu    = (b != NULL && oarr_nact(b) > oarr_nact(A)) ? oarr_nact(b) : oarr_nact(A);
    trc   = (b != NULL && oarr_trc_order(b) > oarr_trc_order(A)) ? oarr_trc_order(b)
                                                                 : oarr_trc_order(A);

    if (sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        return DN_ERR_MEMORY;
    }

    atop = (oarr_act_order(A) < trc) ? oarr_act_order(A) : trc;
    act  = (atop > 0) ? trc : ((act_b < trc) ? act_b : trc);

    // The solution and the expanded A go through the dense byte budget (dnob_nreals()) before anything
    // is allocated or zero-filled.
    if (dnob_nreals(nu, trc, sx, &nreals) != DN_OK ||
        (atop != 0 && oarr_nact(A) != nu && dnob_nreals(nu, trc, sa, &nreals) != DN_OK)){
        return DN_ERR_MEMORY;
    }

    for (p = 1; p <= act; p++){

        if (!dnol_fits_prod(m, sshelp_ndir_order(nu, p))){
            return DN_ERR_SIZE;
        }

    }

    if (b == NULL){
        S = dnob_shape2(n, n);
    } else {
        S = dnob_shape_f(b);
    }

    bases_t rk = nu;
    ord_t rtrc = trc;

    // X starts as b in the layout over nu bases and is solved in place order by order: x's own buffer
    // unless x shares memory with an operand or is compact in C order.
    local = (b != NULL && dnol_shares(x, b)) || dnol_shares(x, A)
            || (oarr_owns(x) && dnob_shape_is(x, &S) && !dnob_block_layout_ok(x, ND_LAYOUT_F));

    if (local){

        X = dnol_alloc(1 + nimag, sx);

    } else {

        status = dnob_out_shape_s(x, nu, &S, trc, &rk, &rtrc, NULL);

        if (status != DN_OK){
            return status;
        }

        X = oarr_data(x);

    }

    // The scratch of the order recurrence only when there is one.
    if (atop > 0 && act > 0){
        work = dnol_alloc(dnol_max_ndir(nu, trc), sx);
    }

    if (atop == 0 || oarr_nact(A) == nu){
        Au = oarr_data(A);                     // A is used in place (only its real block when atop = 0).
    } else {
        Aexp = dnol_alloc(1 + nimag, sa);
        Au   = Aexp;
    }

    // An empty A has no buffer (Au == NULL) without any allocation failing; an empty x neither.
    if ((X == NULL && sx > 0) || (atop > 0 && act > 0 && work == NULL) || (Au == NULL && sa > 0)){
        status = DN_ERR_MEMORY;
        goto cleanup;
    }

    if (Aexp != NULL){
        oarr_kernel_expand(A, nu, trc, Aexp);
    }

    if (sx > 0){

        if (b != NULL){

            oarr_kernel_expand(b, nu, trc, X);

        } else {

            // The identity over no bases expanded to (nu, trc): its real block, every other block zero.
            memset(X, 0, (size_t)((1 + nimag) * sx) * sizeof(coeff_t));

            for (i = 0; i < n; i++){
                X[i + i * n] = 1.0;
            }

        }

    }

    if (n > 0 && m > 0){

        // Order 0: K_re X_0 = B_0 (Au's real block holds the LU factors).
        oti_dgetrs('N', (int)n, (int)m, Au, (int)n, lu->p_ipiv, X, (int)n, &info);

        if (b == NULL && act > 0){
            oti_tangent_init(&tg, n, Au, lu->p_ipiv, X, na0, OTI_TANGENT_GROWTH,
                             oti_tangent_cols(n, n * dnol_max_ndir(nu, act)));
        }

        for (p = 1; p <= act; p++){

            // X_p = B_p - sum_s K_s X_{p-s}; one order pair per call so only order p is written
            // (the kernel reads the order-(p-s) blocks and writes the order-p ones: disjoint).
            for (s = 1; s <= p && s <= atop; s++){

                status = oarr_kernel_matmul_acc(Au, s, s, X, p - s, p - s, nu, trc, n, n, m, -1.0, X,
                                                work, dhl);

                if (status != DN_OK){
                    goto cleanup;
                }

            } // end for

            // All order-p right-hand sides at once: an n x (m * N_p) matrix.
            Np = sshelp_ndir_order(nu, p);
            Xp = X + oarr_block_index(nu, p, 0) * sx;

            if (b == NULL){
                info = oti_tangent_solve(&tg, m * Np, Xp, Xp);
            } else {
                oti_dgetrs('N', (int)n, (int)(m * Np), Au, (int)n, lu->p_ipiv, Xp, (int)n, &info);
            }

        } // end for

    } // end if

    // Store a call-local solution (x may alias b or be C-compact), keeping a fitting reservation.
    if (local){

        if (oarr_owns(x) && dnob_shape_is(x, &S) && oarr_nact(x) >= nu && oarr_trc_order(x) >= trc
            && dnob_compact_layout(x) != DNOB_LAYOUT_NONE){

            oarr_t tmp;

            oarr_init_empty(&tmp);
            status = dnob_result_shape_s(&tmp, nu, &S, trc, NULL);

            if (status == DN_OK){

                if (sx > 0){
                    memcpy(oarr_data(&tmp), X, (size_t)((1 + nimag) * sx) * sizeof(coeff_t));
                }

                oarr_set_act_order(&tmp, (atop == 0 && act_b == 0) ? 0 : trc);
                status = oarr_assign_to(&tmp, x);

            }

            oarr_free(&tmp);

            if (status != DN_OK){
                goto cleanup;
            }

        } else {

            status = dnob_result_shape_s(x, nu, &S, trc, NULL);

            if (status != DN_OK){
                goto cleanup;
            }

            if (sx > 0){
                memcpy(oarr_data(x), X, (size_t)((1 + nimag) * sx) * sizeof(coeff_t));
            }

        }

    } else if (rk > nu || rtrc > trc){

        dnob_expand_inplace(X, nu, trc, rk, rtrc, sx);

    }

    // Conventions: trc (0 for a real result).
    oarr_set_act_order(x, (atop == 0 && act_b == 0) ? 0 : trc);

cleanup:

    oti_tangent_free(&tg);

    if (local){
        free(X);
    }

    free(work);
    free(Aexp);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_lu_solve(const oarr_lu_t* lu, const oarr_t* b, oarr_t* x, dhelpl_t dhl){

    DNOB_IN1(b, x, oarr_lu_solve(lu, c_.in[0], c_.res, dhl));

    if (lu == NULL || b == NULL || x == NULL){
        return DN_ERR_ARGUMENT;
    }

    return dnol_lu_solve(lu, b, 0.0, x, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_solve_to(const oarr_t* K, const oarr_t* b, oarr_t* x, dhelpl_t dhl){

    // Stacked matrices or right-hand sides: the batched path (7c).
    if (K != NULL && b != NULL && x != NULL && (!dnob_is_matrix(K) || oarr_ndim(b) > 2)){
        return dnol_solve_nd(K, b, x, dhl);
    }

    DNOB_IN2(K, b, x, oarr_solve_to(c_.in[0], c_.in[1], c_.res, dhl));

    oarr_lu_t lu;
    ndarr_t ipiv;
    int status;

    if (K == NULL || b == NULL || x == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (!dnob_is_matrix(K) || oarr_nrows(K) != oarr_ncols(K) || !oti_lapack_fits(oarr_nrows(K))){
        return DN_ERR_SIZE;
    }

    // The LU copy and the pivots never leave the call: the scratch arena (the 7a allocation fix).
    status = dnol_lu_scratch(K, &lu, &ipiv);

    if (status == DN_OK){
        status = dnol_lu_solve(&lu, b, 0.0, x, dhl);
    }

    dnol_lu_scratch_free(&lu, &ipiv);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_inv_to(const oarr_t* A, oarr_t* res, dhelpl_t dhl){

    // Stacked matrices: the batched path (7c).
    if (A != NULL && res != NULL && oarr_ndim(A) > 2){
        return dnol_inv_nd(A, res, dhl);
    }

    DNOB_IN1(A, res, oarr_inv_to(c_.in[0], c_.res, dhl));

    oarr_lu_t lu;
    ndarr_t ipiv;
    double na0;
    int status;

    if (A == NULL || res == NULL){
        return DN_ERR_ARGUMENT;
    }

    if (!dnob_is_matrix(A) || oarr_nrows(A) != oarr_ncols(A) || !oti_lapack_fits(oarr_nrows(A))){
        return DN_ERR_SIZE;
    }

    na0 = oti_tangent_norm1(oarr_data(A), 1, (int64_t)oarr_nrows(A), oarr_nrows(A));

    // Solved against the identity without building one.
    status = dnol_lu_scratch(A, &lu, &ipiv);

    if (status == DN_OK){
        status = dnol_lu_solve(&lu, NULL, na0, res, dhl);
    }

    dnol_lu_scratch_free(&lu, &ipiv);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Adds scale * trace of every imaginary block of P (orders lo..trc) to the coefficients of t (which has
// the same layout as P: coefficient d of t is block 1 + d of P).
static void dnol_trace_acc(const coeff_t* P, uint64_t n, ord_t lo, coeff_t scale, otinum_t* t){

    ndir_t d, d0 = sshelp_order_offset(t->nact, lo);
    ndir_t nimag = sshelp_ndir_total(t->nact, t->trc_order);
    uint64_t r, sa = n * n;
    const coeff_t* Pd;
    coeff_t tr;

    for (d = d0; d < nimag; d++){

        Pd = P + (1 + d) * sa;
        tr = 0.0;

        for (r = 0; r < n; r++){
            tr += Pd[r + r * n];
        }

        t->p_im[d] += scale * tr;

    } // end for

}
// -------------------------------------------------------------------------------------------------------


/// Most blocks of a determinant whose closed-form or trace scratch lives on the stack.
#define DNOL_DET_STACK 256

// *******************************************************************************************************
// Transposes nblocks column-major n x n matrices in place from src into dst so tr(A * B) becomes a
// contiguous dot product over sa = n * n reals.
static void dnol_transpose_blocks(const coeff_t* src, uint64_t n, ndir_t nblocks, coeff_t* dst){

    uint64_t sa = n * n, r, c;
    ndir_t b;

    for (b = 0; b < nblocks; b++){

        const coeff_t* sb = src + (size_t)b * sa;
        coeff_t* db       = dst + (size_t)b * sa;

        for (c = 0; c < n; c++){

            for (r = 0; r < n; r++){
                db[c + r * n] = sb[r + c * n];
            }

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Final trace step of dnol_det_lu(): accumulates scale * tr(P_{p_ord, i} * M_{1, j}) into order
// p_ord + 1 of t, using the transposed order-1 blocks M1T (k blocks of size n * n). When sym_m1 is
// nonzero (trc == 2, p_ord == 1, P == M), only j >= i is computed.
static void dnol_trace_mul_acc(const coeff_t* P, const coeff_t* M1T, uint64_t n, bases_t k,
                               ord_t p_ord, coeff_t scale, int sym_m1, otinum_t* t, dhelpl_t dhl){

    uint64_t sa = n * n, bp, bpq, e;
    ndir_t Np = sshelp_ndir_order(k, p_ord), i, j;
    dnok_pairsrc_t src;
    bases_t ui[256], uj[1];

    if (Np == 0 || k == 0){
        return;
    }

    bp  = oarr_block_index(k, p_ord, 0);
    bpq = oarr_block_index(k, (ord_t)(p_ord + 1), 0);
    src = dnok_pairsrc_init(k, p_ord, 1, dhl);

    if (sym_m1){

        for (i = 0; i < k; i++){

            const coeff_t* Pi = P + (size_t)(1 + i) * sa;

            if (dnok_all_zero(Pi, sa)){
                continue;
            }

            ui[0] = (bases_t)i;

            for (j = i; j < k; j++){

                const coeff_t* M1Tj = M1T + (size_t)j * sa;
                coeff_t tr = 0.0;
                coeff_t w  = (j == i) ? scale : 2.0 * scale;

                uj[0] = (bases_t)j;

                for (e = 0; e < sa; e++){
                    tr += Pi[e] * M1Tj[e];
                }

                t->p_im[(bpq - 1) + dnok_pair_idx(&src, i, ui, j, uj)] += w * tr;

            }

        }

    } else {

        dnok_tuple_reset(ui, p_ord);

        for (i = 0; i < Np; i++){

            const coeff_t* Pi = P + (size_t)(bp + i) * sa;

            if (!dnok_all_zero(Pi, sa)){

                for (j = 0; j < k; j++){

                    const coeff_t* M1Tj = M1T + (size_t)j * sa;
                    coeff_t tr = 0.0;

                    uj[0] = (bases_t)j;

                    for (e = 0; e < sa; e++){
                        tr += Pi[e] * M1Tj[e];
                    }

                    t->p_im[(bpq - 1) + dnok_pair_idx(&src, i, ui, j, uj)] += scale * tr;

                }

            }

            if (src.fallback){
                sshelp_next_dir(ui, p_ord, k);
            }

        }

    }

    dnok_pairsrc_free(&src);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// det of a canonical square matrix, n >= 1, by the real LU (singular='error'): det(A_re) and the
// per-order recurrences, A = A_re (I + M) with M = A_re^-1 (A - A_re) imaginary only, so
// det A = det(A_re) exp(sum_{m=1..trc} (-1)^(m+1) tr(M^m) / m), exact at the truncation order. det(A_re)
// is NumPy's slogdet rule (contracts 9.4, S20): sign * exp(sum log|u_ii|), so det(A).real equals
// numpy.linalg.det(A.real). Returns info > 0 when the real part is exactly singular.
static int dnol_det_lu(const oarr_t* A, otinum_t* res, dhelpl_t dhl){

    uint64_t n, sa, r;
    bases_t k;
    ord_t trc, atop, mo;
    ndir_t nimag = 0, nimag_a = 0, d;
    coeff_t *LU = NULL, *M = NULL, *P = NULL, *Q = NULL, *work = NULL, *M1T = NULL, *tmp, det0;
    const coeff_t* Pcur;
    coeff_t sign = 1.0, logabs = 0.0;
    coeff_t t_stack[DNOL_DET_STACK];
    int *ipiv = NULL, info = 0, status = DN_OK, t_heap = 0;
    otinum_t t = oti_init();
    ndarr_t lu_hold, ipiv_hold, m_hold, p_hold, q_hold, work_hold, m1t_hold;
    void* vp = NULL;

    nd_init_empty(&lu_hold);
    nd_init_empty(&ipiv_hold);
    nd_init_empty(&m_hold);
    nd_init_empty(&p_hold);
    nd_init_empty(&q_hold);
    nd_init_empty(&work_hold);
    nd_init_empty(&m1t_hold);

    n   = oarr_nrows(A);
    sa  = n * n;
    k   = oarr_nact(A);
    trc = oarr_trc_order(A);

    atop = (oarr_act_order(A) < trc) ? oarr_act_order(A) : trc;

    if (sshelp_ndir_total_checked(k, trc, &nimag) != SSHELP_OK){
        return DN_ERR_MEMORY;
    }

    nimag_a = sshelp_ndir_total(k, atop);           // imaginary blocks that can be nonzero.

    if (!dnol_fits_prod(n, nimag_a)){
        return DN_ERR_SIZE;
    }

    // The LU copy of the real part and the pivots never leave the call: the scratch arena.
    if (sa > SIZE_MAX / sizeof(coeff_t)
        || dnol_scratch((size_t)sa * sizeof(coeff_t), (size_t)sa * sizeof(coeff_t), &lu_hold, &vp)
           != DN_OK
        || (LU = (coeff_t*)vp, dnol_scratch((size_t)n * sizeof(int), 0, &ipiv_hold, &vp)) != DN_OK){
        status = DN_ERR_MEMORY;
        goto cleanup;
    }

    ipiv = (int*)vp;

    // det of the real part from its LU factors.
    if (sa > 0){
        memcpy(LU, oarr_data(A), (size_t)sa * sizeof(coeff_t));
    }

    if (n > 0){

        oti_dgetrf((int)n, (int)n, LU, (int)n, ipiv, &info);

        if (info != 0){
            status = (info > 0) ? info : DN_ERR_ARGUMENT;
            goto cleanup;
        }

    }

    // det0 by nd_slogdet's rule (contracts S20, 9.4; critic W2 finding 3): sign * exp(sum log|u_ii|),
    // summed in index order, so that det(omat).real equals numpy.linalg.det, also on diag(1e200, 1e200,
    // 1e-200, 1e-200) where the plain product of the pivots overflows. No pivot is zero here (info 0).
    for (r = 0; r < n; r++){

        coeff_t u = LU[r + r * n];

        if (ipiv[r] != (int)(r + 1)){
            sign = -sign;
        }

        if (u < 0.0){
            sign = -sign;
        }

        logabs += log(fabs(u));

    } // end for

    det0 = (n == 0) ? 1.0 : sign * exp(logabs);

    if (k == 0 || atop == 0 || n == 0){

        // No imaginary part: a real determinant over the matrix's bases (never dropped).
        status = oti_create_empty_to(k, trc, res);

        if (status == DN_OK){
            res->re = det0;
        }

        goto cleanup;

    }

    // M = A_re^-1 (A - A_re): imaginary blocks only, all solved with one dgetrs.
    status = dnol_scratch_reals(1 + nimag, sa, &m_hold, &M);

    if (status != DN_OK){
        goto cleanup;
    }

    memset(M, 0, (size_t)sa * sizeof(coeff_t));
    memcpy(M + sa, oarr_data(A) + sa, (size_t)(nimag_a * sa) * sizeof(coeff_t));

    if (nimag > nimag_a){
        memset(M + (1 + nimag_a) * sa, 0, (size_t)((nimag - nimag_a) * sa) * sizeof(coeff_t));
    }

    oti_dgetrs('N', (int)n, (int)(n * nimag_a), LU, (int)n, ipiv, M + sa, (int)n, &info);

    // t = sum_m (-1)^(m+1) tr(M^m) / m (stack-backed up to DNOL_DET_STACK imaginary entries).
    if (nimag <= DNOL_DET_STACK){

        memset(t_stack, 0, (size_t)nimag * sizeof(coeff_t));
        t.re        = 0.0;
        t.p_im      = t_stack;
        t.nbases    = k;
        t.nact      = k;
        t.trc_order = trc;
        t.act_order = 0;

    } else {

        status = oti_create_empty_to(k, trc, &t);

        if (status != DN_OK){
            goto cleanup;
        }

        t_heap = 1;

    }

    dnol_trace_acc(M, n, 1, 1.0, &t);

    if (trc == 1){

        // First order: det0 * exp(t) = det0 * (1 + t).
        status = oti_create_empty_to(k, trc, res);

        if (status == DN_OK){

            res->re = det0;

            for (d = 0; d < nimag; d++){
                res->p_im[d] = det0 * t.p_im[d];
            }

            res->act_order = 1;

        }

        goto cleanup;

    } else if (trc == 2){

        status = dnol_scratch_reals(k, sa, &m1t_hold, &M1T);

        if (status != DN_OK){
            goto cleanup;
        }

        dnol_transpose_blocks(M + sa, n, k, M1T);
        dnol_trace_mul_acc(M, M1T, n, k, 1, -0.5, 1, &t, dhl);

    } else {

        status = dnol_scratch_reals(1 + nimag, sa, &q_hold, &Q);

        if (status == DN_OK){
            status = dnol_scratch_reals(dnol_max_ndir(k, trc), sa, &work_hold, &work);
        }

        if (status == DN_OK){
            status = dnol_scratch_reals(k, sa, &m1t_hold, &M1T);
        }

        if (status == DN_OK && trc >= 4){
            status = dnol_scratch_reals(1 + nimag, sa, &p_hold, &P);
        }

        if (status != DN_OK){
            goto cleanup;
        }

        Pcur = M;

        for (mo = 2; mo < trc; mo++){

            memset(Q, 0, (size_t)((1 + nimag) * sa) * sizeof(coeff_t));
            status = oarr_kernel_matmul_acc(Pcur, (ord_t)(mo - 1), trc, M, 1, atop, k, trc, n, n,
                                            n, 1.0, Q, work, dhl);

            if (status != DN_OK){
                goto cleanup;
            }

            dnol_trace_acc(Q, n, mo, ((mo % 2) ? 1.0 : -1.0) / mo, &t);

            if (mo + 1 < trc){

                if (Pcur == M){
                    Pcur = Q;
                    Q    = P;
                } else {
                    tmp  = (coeff_t*)Pcur;
                    Pcur = Q;
                    Q    = tmp;
                }

            } else {

                Pcur = Q;

            }

        } // end for

        dnol_transpose_blocks(M + sa, n, k, M1T);
        dnol_trace_mul_acc(Pcur, M1T, n, k, (ord_t)(trc - 1),
                           ((trc % 2) ? 1.0 : -1.0) / trc, 0, &t, dhl);

    }

    t.act_order = trc;

    // det = det0 * exp(t).
    status = oti_exp_to(&t, res, dhl);

    if (status == DN_OK){
        status = oti_mul_or_to(res, det0, res, dhl);
    }

cleanup:

    if (t_heap){
        oti_free(&t);
    }
    nd_release(&lu_hold);
    nd_release(&ipiv_hold);
    nd_release(&m_hold);
    nd_release(&p_hold);
    nd_release(&q_hold);
    nd_release(&work_hold);
    nd_release(&m1t_hold);

    return status;

}
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// One term R[out] += s * (x * y) of dnol_products(): one element x of an array (block stride sx) times
// one element y (block stride sy), sign s = +1 or -1.
typedef struct {
    const coeff_t* x; ///< First factor, block 0.
    const coeff_t* y; ///< Second factor, block 0.
    int64_t       sx; ///< Block stride of x.
    int64_t       sy; ///< Block stride of y.
    coeff_t        s; ///< Sign.
    int32_t      out; ///< Output array.
} dnol_term_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// R[out] (each over (k, trc), block stride 1) += the truncated OTI products of the terms, in ONE pass
// over the order pairs (p <= ax, q <= ay, p + q <= trc) and their direction pairs, as dnok_mul_acc()
// visits them: the product index (dnok_pairsrc_*, the elementwise kernel's source) is set up once per
// order pair and looked up once per direction pair for every term, so a closed form pays no per-product
// setup (W5 fix round 4; the 7c version called the kernel once per product).
static void dnol_products(const dnol_term_t* T, int32_t nt, coeff_t* const* R, bases_t k, ord_t trc,
                          ord_t ax, ord_t ay, dhelpl_t dhl){

    ord_t p, q;
    ndir_t i, j, Np, Nq;
    int64_t bp, bq, bpq, r;
    int32_t t;
    dnok_pairsrc_t src;
    bases_t ui[256], uj[256];

    for (p = 0; p <= ax && p <= trc; p++){

        Np = sshelp_ndir_order(k, p);
        bp = (int64_t)oarr_block_index(k, p, 0);

        for (q = 0; q <= ay && p + q <= trc; q++){

            Nq  = sshelp_ndir_order(k, q);
            bq  = (int64_t)oarr_block_index(k, q, 0);
            bpq = (int64_t)oarr_block_index(k, (ord_t)(p + q), 0);

            if (Np == 0 || Nq == 0){
                continue;
            }

            src = dnok_pairsrc_init(k, p, q, dhl);
            dnok_tuple_reset(ui, p);

            for (i = 0; i < Np; i++){

                dnok_tuple_reset(uj, q);

                for (j = 0; j < Nq; j++){

                    r = bpq + (int64_t)dnok_pair_idx(&src, i, ui, j, uj);

                    for (t = 0; t < nt; t++){

                        R[T[t].out][r] += T[t].s * (T[t].x[(bp + (int64_t)i) * T[t].sx]
                                                    * T[t].y[(bq + (int64_t)j) * T[t].sy]);

                    }

                    if (src.fallback){
                        sshelp_next_dir(uj, q, k);
                    }

                }

                if (src.fallback){
                    sshelp_next_dir(ui, p, k);
                }

            }

            dnok_pairsrc_free(&src);

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Sets one term of dnol_products().
static inline void dnol_term(dnol_term_t* T, const coeff_t* x, int64_t sx, const coeff_t* y, int64_t sy,
                             coeff_t s, int32_t out){

    T->x   = x;
    T->sx  = sx;
    T->y   = y;
    T->sy  = sy;
    T->s   = s;
    T->out = out;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Writes the coefficients d (nb blocks: the real part, then the directions) of a determinant over
// (k, trc) into res; act_order is trc, or 0 for a real result (the LU path's rule).
static int dnol_det_store(const coeff_t* d, bases_t k, ord_t trc, ord_t atop, otinum_t* res){

    uint64_t nb = dnob_nblocks(k, trc);
    int status = oti_create_empty_to(k, trc, res);

    if (status != DN_OK){
        return status;
    }

    res->re = d[0];

    if (nb > 1){
        memcpy(res->p_im, d + 1, (size_t)(nb - 1) * sizeof(coeff_t));
    }

    res->act_order = (k == 0 || atop == 0) ? 0 : trc;

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// The singular test of the n <= 3 closed forms, taken only when their real determinant is exactly 0 (an
// underflow or a cancellation as well as a singular real part): dgetrf on a copy of the n x n real part,
// element (r, c) at a[(r + c n) step], the test the LU path makes (an exactly zero pivot). Returns its
// info: 0 when the real part is not singular (the closed form's value stands), else the 1-based pivot.
static int dnol_small_info(const coeff_t* a, int64_t step, uint64_t n){

    coeff_t lu[9];
    int ipiv[3], info = 0;
    uint64_t e;

    for (e = 0; e < n * n; e++){
        lu[e] = a[(int64_t)e * step];
    }

    oti_dgetrf((int)n, (int)n, lu, (int)n, ipiv, &info);

    return info;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// det of a canonical n x n matrix, 1 <= n <= 3, by the division-free closed forms (the cofactor
// expansion along the first row), for OARR_DET_ERROR (its only caller). n = 2 is one pass of
// dnol_products() (a00 a11 - a01 a10); n = 3 two: the three minors C_c = a1c1 a2c2 - a1c2 a2c1
// (c1 = c + 1, c2 = c + 2 mod 3), then det = sum_c a0c C_c. Scratch on the stack up to DNOL_DET_STACK
// blocks. An exactly singular real part is the LU's info > 0 with res untouched, as at n >= 4
// (decision 2026-11-14 (1)): when the closed form's real determinant is exactly 0, dnol_small_info()
// decides; a nonsingular real part whose determinant underflowed (diag(1e-200, 1e-200)) keeps its value.
static int dnol_det_closed(const oarr_t* A, otinum_t* res, dhelpl_t dhl){

    uint64_t n = oarr_nrows(A), nb, b;
    int64_t m = (int64_t)(n * n);
    int32_t c, c1, c2;
    bases_t k = oarr_nact(A);
    ord_t trc = oarr_trc_order(A), atop, ac;
    const coeff_t* a = oarr_data(A);
    coeff_t stack[4 * DNOL_DET_STACK], *buf = stack, *R[3];
    dnol_term_t T[6];
    int status;

    atop = (oarr_act_order(A) < trc) ? oarr_act_order(A) : trc;
    nb   = dnob_nblocks(k, trc);

    if (nb > DNOL_DET_STACK){

        buf = dnol_alloc(4, nb);

        if (buf == NULL){
            return DN_ERR_MEMORY;
        }

    }

    memset(buf, 0, (size_t)(4 * nb) * sizeof(coeff_t));
    R[0] = buf;

    if (n == 1){

        // a00, every block.
        for (b = 0; b < nb; b++){
            buf[b] = a[(int64_t)b * m];
        }

    } else if (n == 2){

        // a00 a11 - a01 a10 (element (r, c) at r + c n).
        dnol_term(&T[0], a, m, a + 3, m, 1.0, 0);
        dnol_term(&T[1], a + 2, m, a + 1, m, -1.0, 0);
        dnol_products(T, 2, R, k, trc, atop, atop, dhl);

    } else {

        // The minors into buf + (1 + c) nb, then the expansion into buf.
        for (c = 0; c < 3; c++){

            c1 = (c + 1) % 3;
            c2 = (c + 2) % 3;
            R[c] = buf + (1 + c) * nb;
            dnol_term(&T[2 * c], a + 1 + 3 * c1, m, a + 2 + 3 * c2, m, 1.0, c);
            dnol_term(&T[2 * c + 1], a + 1 + 3 * c2, m, a + 2 + 3 * c1, m, -1.0, c);

        }

        dnol_products(T, 6, R, k, trc, atop, atop, dhl);
        ac = (2 * (unsigned)atop < trc) ? (ord_t)(2 * atop) : trc;

        for (c = 0; c < 3; c++){
            dnol_term(&T[c], a + 3 * c, m, R[c], 1, 1.0, 0);
        }

        R[0] = buf;
        dnol_products(T, 3, R, k, trc, atop, ac, dhl);

    }

    // buf[0] is det(A_re), already computed: one comparison; only an exact 0 takes the LU's test, whose
    // info > 0 leaves res untouched.
    if (buf[0] != 0.0 || (status = dnol_small_info(a, 1, n)) == 0){
        status = dnol_det_store(buf, k, trc, atop, res);
    }

    if (buf != stack){
        free(buf);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// det of a canonical n x n matrix, n >= 1, by Bird's division-free algorithm (Bird 2011, "A simple
// division-free algorithm for computing determinants"; valid in any commutative ring, so in the
// truncated OTI algebra): F_1 = A, F_{i+1} = mu(F_i) A for i = 1 .. n - 1, det A = (-1)^(n-1) (F_n)_00,
// where mu(X) keeps the strict upper triangle of X, has -(X_{i+1,i+1} + ... + X_{n-1,n-1}) on the
// diagonal and zeros below. mu is linear, so it is applied block by block; each product is one OTI
// matrix product on the per-order dgemm path (oarr_matmul_OO_to()). Defined whatever the real part.
static int dnol_det_bird(const oarr_t* A, otinum_t* res, dhelpl_t dhl){

    uint64_t n = oarr_nrows(A), it, i, j, b, nb;
    int64_t m = (int64_t)(n * n);
    bases_t k = oarr_nact(A);
    ord_t trc = oarr_trc_order(A), atop = (oarr_act_order(A) < trc) ? oarr_act_order(A) : trc;
    dnob_shape_t S = dnob_shape2(n, n);
    oarr_t F, M;
    coeff_t *Fb, *Mb, s;
    ndir_t nimag, d;
    int status;

    oarr_init_empty(&F);
    oarr_init_empty(&M);

    status = oarr_copy_to(A, &F);

    for (it = 1; it < n && status == DN_OK; it++){

        status = dnob_result_shape_s(&M, oarr_nact(&F), &S, oarr_trc_order(&F), NULL);

        if (status != DN_OK){
            break;
        }

        nb = dnob_nblocks(oarr_nact(&F), oarr_trc_order(&F));

        for (b = 0; b < nb; b++){

            Fb = oarr_data(&F) + (int64_t)b * m;
            Mb = oarr_data(&M) + (int64_t)b * m;

            for (j = 0; j < n; j++){

                for (i = 0; i < n; i++){
                    Mb[i + j * n] = (i < j) ? Fb[i + j * n] : 0.0;
                }

            }

            // Diagonal: minus the sum of the later diagonal entries (0.0 - s keeps +0 for an empty sum).
            for (s = 0.0, i = n; i-- > 0; ){

                Mb[i + i * n] = 0.0 - s;
                s += Fb[i + i * n];

            }

        }

        oarr_set_act_order(&M, oarr_act_order(&F));
        status = oarr_matmul_OO_to(&M, A, &F, dhl);

    }

    if (status == DN_OK){
        status = oarr_get_item_to(0, 0, &F, res);
    }

    if (status == DN_OK){

        // (-1)^(n-1); 0.0 - x keeps an exact zero coefficient +0.
        if (n % 2 == 0){

            nimag   = sshelp_ndir_total(res->nact, res->trc_order);
            res->re = 0.0 - res->re;

            for (d = 0; d < nimag; d++){
                res->p_im[d] = 0.0 - res->p_im[d];
            }

        }

        res->act_order = (k == 0 || atop == 0) ? 0 : trc;

    }

    oarr_free(&F);
    oarr_free(&M);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_det_ex_to(const oarr_t* A, int32_t singular, otinum_t* res, dhelpl_t dhl){

    DNOB_IN1(A, NULL, oarr_det_ex_to(c_.in[0], singular, res, dhl));

    uint64_t n;
    int status;

    if (A == NULL || res == NULL || (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT)){
        return DN_ERR_ARGUMENT;
    }

    n = oarr_nrows(A);

    if (!dnob_is_matrix(A) || oarr_nrows(A) != oarr_ncols(A) || !oti_lapack_fits(n)){
        return DN_ERR_SIZE;
    }

    // The empty product: 1 over the matrix's layout (bases never dropped).
    if (n == 0){

        status = oti_create_empty_to(oarr_nact(A), oarr_trc_order(A), res);

        if (status == DN_OK){
            res->re = 1.0;
        }

        return status;

    }

    if (singular == OARR_DET_EXACT){
        return dnol_det_bird(A, res, dhl);
    }

    if (n <= 3){
        return dnol_det_closed(A, res, dhl);
    }

    return dnol_det_lu(A, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_det_to(const oarr_t* A, otinum_t* res, dhelpl_t dhl){

    return oarr_det_ex_to(A, OARR_DET_ERROR, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------     BATCHED SOLVE, INV, DET (7c)     -----------------------------------
// -------------------------------------------------------------------------------------------------------
// The 2-D functions above over the batch axes, through the batched driver of soa/algebra.c
// (dnoa_batch_run(): parallel over whole matrices, the first failing matrix in C order decides).

// *******************************************************************************************************
// The 2-D functions of the batched calls.
static int dnol_core_solve(const oarr_t* const* x, oarr_t* res, otinum_t* num, const void* arg,
                           dhelpl_t dhl){

    (void)num;
    (void)arg;

    return oarr_solve_to(x[0], x[1], res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnol_core_inv(const oarr_t* const* x, oarr_t* res, otinum_t* num, const void* arg,
                         dhelpl_t dhl){

    (void)num;
    (void)arg;

    return oarr_inv_to(x[0], res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnol_core_det(const oarr_t* const* x, oarr_t* res, otinum_t* num, const void* arg,
                         dhelpl_t dhl){

    (void)res;

    return oarr_det_ex_to(x[0], *(const int32_t*)arg, num, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Shape checks of a stack of square matrices (..., n, n) and its batch (bdim, bshape, nbatch): DN_OK or
// DN_ERR_SIZE.
static int dnol_square_batch(const oarr_t* A, dnoa_batch_t* B, int64_t* n){

    int32_t nd = oarr_ndim(A), d;

    if (nd < 2 || oarr_shape(A, nd - 1) != oarr_shape(A, nd - 2)
        || !oti_lapack_fits((uint64_t)oarr_shape(A, nd - 1))){
        return DN_ERR_SIZE;
    }

    *n     = oarr_shape(A, nd - 1);
    B->bdim = 0;

    if (dnoa_batch_bcast(A, nd - 2, &B->bdim, B->bshape) != DN_OK){
        return DN_ERR_SIZE;
    }

    for (B->nbatch = 1, d = 0; d < B->bdim; d++){
        B->nbatch *= B->bshape[d];
    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// oarr_solve_to() over batch axes: K (..., n, n); b (n,) is one vector for every matrix (NumPy 2), x
// (..., n); otherwise b (..., n, m) and the batch axes broadcast, x (bcast(...), n, m).
static int dnol_solve_nd(const oarr_t* K, const oarr_t* b, oarr_t* x, dhelpl_t dhl){

    DNOB_IN1(NULL, x, dnol_solve_nd(K, b, c_.res, dhl));

    dnoa_batch_t B;
    int64_t n, m, rshape[DNOB_MAX_SDIM + 1];
    int32_t bd = oarr_ndim(b), rdim = 0, d;
    bases_t k = (oarr_nact(K) > oarr_nact(b)) ? oarr_nact(K) : oarr_nact(b);
    ord_t trc = (oarr_trc_order(K) > oarr_trc_order(b)) ? oarr_trc_order(K) : oarr_trc_order(b);

    if (dnol_square_batch(K, &B, &n) != DN_OK || bd < 1 || oarr_shape(b, (bd == 1) ? 0 : bd - 2) != n){
        return DN_ERR_SIZE;
    }

    m = (bd == 1) ? 1 : oarr_shape(b, bd - 1);

    if (bd > 2 && dnoa_batch_bcast(b, bd - 2, &B.bdim, B.bshape) != DN_OK){
        return DN_ERR_SIZE;
    }

    for (B.nbatch = 1, d = 0; d < B.bdim; d++){

        rshape[rdim++] = B.bshape[d];
        B.nbatch      *= B.bshape[d];

    }

    rshape[rdim++] = n;

    if (bd > 1){
        rshape[rdim++] = m;
    }

    if (rdim > DNOB_MAX_SDIM || !oti_lapack_fits((uint64_t)m)){
        return DN_ERR_SIZE;
    }

    B.fn     = dnol_core_solve;
    B.arg    = NULL;
    B.dhl    = dhl;
    B.nin    = 2;
    B.x[0]   = K;
    B.x[1]   = b;
    B.number = 0;
    B.atomic = 0;

    dnoa_part(K, 2, 0, B.bdim, B.bshape, &B.xp[0]);
    dnoa_part(b, (bd == 1) ? 1 : 2, 0, B.bdim, B.bshape, &B.xp[1]);

    B.rp.ncore    = (bd == 1) ? 1 : 2;
    B.rp.shape[0] = n;
    B.rp.shape[1] = m;
    B.rmap[0]     = B.bdim;
    B.rmap[1]     = B.bdim + 1;

    return dnoa_batch_run(&B, rdim, rshape, k, trc, dnoa_batch_ns((uint64_t)n, k, trc), x);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// oarr_inv_to() over batch axes: (..., n, n) -> (..., n, n).
static int dnol_inv_nd(const oarr_t* A, oarr_t* res, dhelpl_t dhl){

    DNOB_IN1(NULL, res, dnol_inv_nd(A, c_.res, dhl));

    dnoa_batch_t B;
    int64_t n, rshape[DNOB_MAX_SDIM + 1];
    int32_t d;

    if (dnol_square_batch(A, &B, &n) != DN_OK){
        return DN_ERR_SIZE;
    }

    for (d = 0; d < B.bdim; d++){
        rshape[d] = B.bshape[d];
    }

    rshape[B.bdim]     = n;
    rshape[B.bdim + 1] = n;

    B.fn     = dnol_core_inv;
    B.arg    = NULL;
    B.dhl    = dhl;
    B.nin    = 1;
    B.x[0]   = A;
    B.x[1]   = NULL;
    B.number = 0;
    B.atomic = 0;

    dnoa_part(A, 2, 0, B.bdim, B.bshape, &B.xp[0]);

    B.rp.ncore    = 2;
    B.rp.shape[0] = n;
    B.rp.shape[1] = n;
    B.rmap[0]     = B.bdim;
    B.rmap[1]     = B.bdim + 1;

    return dnoa_batch_run(&B, B.bdim + 2, rshape, oarr_nact(A), oarr_trc_order(A),
                          dnoa_batch_ns((uint64_t)n, oarr_nact(A), oarr_trc_order(A)), res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_det_nd_to(const oarr_t* A, int32_t singular, oarr_t* res, dhelpl_t dhl){

    dnoa_batch_t B;
    int64_t n;

    if (A == NULL || res == NULL || (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT)){
        return DN_ERR_ARGUMENT;
    }

    if (!(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    DNOB_IN1(NULL, res, oarr_det_nd_to(A, singular, c_.res, dhl));

    if (dnol_square_batch(A, &B, &n) != DN_OK){
        return DN_ERR_SIZE;
    }

    B.fn     = dnol_core_det;
    B.arg    = &singular;
    B.dhl    = dhl;
    B.nin    = 1;
    B.x[0]   = A;
    B.x[1]   = NULL;
    B.number = 1;
    B.atomic = 1;

    dnoa_part(A, 2, 0, B.bdim, B.bshape, &B.xp[0]);

    B.rp.ncore = 0;
    B.rmap[0]  = -1;
    B.rmap[1]  = -1;

    return dnoa_batch_run(&B, B.bdim, B.bshape, oarr_nact(A), oarr_trc_order(A),
                          dnoa_batch_ns((uint64_t)n, oarr_nact(A), oarr_trc_order(A)), res);

}
// -------------------------------------------------------------------------------------------------------
