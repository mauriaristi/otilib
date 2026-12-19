// Semi-sparse SoA arrays: linear algebra (LU, solve, inverse, determinant).


// *******************************************************************************************************
// Allocates nblocks * blocksize reals, checking the byte count. Returns NULL on overflow or failure.
static coeff_t* oarrss_linalg_alloc(uint64_t nblocks, uint64_t blocksize){

    if (blocksize != 0 && nblocks > SIZE_MAX / sizeof(coeff_t) / blocksize){
        return NULL;
    }

    return (coeff_t*)malloc((size_t)(nblocks * blocksize) * sizeof(coeff_t) + 1);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Largest N_p(k) for p in 1..trc (at least 1).
static ndir_t oarrss_linalg_max_ndir(bases_t k, ord_t trc){

    ndir_t n, nmax = 1;
    ord_t p;

    for (p = 1; p <= trc; p++){

        n = sshelp_ndir_order(k, p);
        nmax = (n > nmax) ? n : nmax;

    }

    return nmax;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_lu_factor(const oarrss_t* A, oarrss_lu_t* lu){

    int info = 0, st;
    uint64_t n = oarrss_nrows(A);

    oarrss_init_empty(&lu->A);
    lu->p_ipiv = NULL;

    if (n != oarrss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_LINALG_ERR_SIZE;
    }

    st = oarrss_copy_to(A, &lu->A);

    if (st != OTI_OK){
        oarrss_free(&lu->A);
        return (st == OTI_ERR_MEMORY) ? OTI_LINALG_ERR_MEMORY : st;
    }

    lu->p_ipiv = (int*)malloc((size_t)n * sizeof(int) + 1);

    if (lu->p_ipiv == NULL){
        oarrss_free(&lu->A);
        return OTI_LINALG_ERR_MEMORY;
    }

    if (n > 0){
        oti_dgetrf((int)n, (int)n, oarrss_data(&lu->A), (int)n, lu->p_ipiv, &info);
    }

    return info;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarrss_lu_free(oarrss_lu_t* lu){

    oarrss_free(&lu->A);
    free(lu->p_ipiv);

    lu->p_ipiv = NULL;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Shared solve body; when b_is_eye != 0, solves A X = I without allocating an identity array.
static int oarrss_lu_solve_impl(const oarrss_lu_t* lu, const oarrss_t* b, int b_is_eye,
                                oarrss_t* x, dhelpl_t dhl){

    const oarrss_t* A = &lu->A;
    oarrss_t b_pack;
    const oarrss_t* b_use = b;
    uint64_t n = oarrss_nrows(A), m = b_is_eye ? n : oarrss_ncols(b), sa = n * n, sx = n * m;
    bases_t ka = oarrss_nbases(A), kb = b_is_eye ? 0 : oarrss_nbases(b);
    size_t nb = (size_t)ka + kb;
    bases_t u_stack[128], *p_u = u_stack, *pos_a, *pos_b, nu;
    ord_t trc_a = oarrss_trc_order(A), trc_b = b_is_eye ? 0 : oarrss_trc_order(b);
    ord_t trc = (trc_a > trc_b) ? trc_a : trc_b;
    ord_t act_a = oarrss_act_order(A), act_b = b_is_eye ? 0 : oarrss_act_order(b);
    ord_t atop, act, p, s;
    ndir_t nimag, Np, i;
    coeff_t *X = NULL, *work = NULL;
    const coeff_t* Au;
    ndir_t* map_a_buf = NULL;
    oti_basis_map_t ma = {OTI_META_BASES, ka, 0, NULL};
    oti_basis_map_t mX = {OTI_META_BASES, 0, 0, NULL};
    int status = 0, info = 0, direct_x = 0;

    oarrss_init_empty(&b_pack);

    if (x == NULL || !(x->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if ((!b_is_eye && oarrss_nrows(b) != n) || !oti_lapack_fits(n) || !oti_lapack_fits(m)){
        return OTI_LINALG_ERR_SIZE;
    }

    for (i = 0; i < n; i++){

        if (lu->p_ipiv[i] < 1 || (uint64_t)lu->p_ipiv[i] > n){
            return OTI_LINALG_ERR_PIVOT;
        }

    }

    // Union of the sets (stack for small base counts).
    if (2 * nb > 128){

        p_u = (bases_t*)malloc(2 * nb * sizeof(bases_t));

        if (p_u == NULL){
            return OTI_LINALG_ERR_MEMORY;
        }

    }

    pos_a = p_u + nb;
    pos_b = pos_a + ka;

    if (b_is_eye){

        nu = ka;

        if (ka > 0){
            memcpy(p_u, oarrss_bases(A), (size_t)ka * sizeof(bases_t));
            for (i = 0; i < ka; i++){
                pos_a[i] = (bases_t)i;
            }
        }

    } else {

        nu = sshelp_union_bases(oarrss_bases(A), ka, oarrss_bases(b), kb, p_u, pos_a, pos_b);

    }

    if (sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        status = OTI_LINALG_ERR_SIZE;
        goto cleanup;
    }

    atop = (act_a < trc) ? act_a : trc;
    act  = (atop > 0) ? trc : ((act_b < trc) ? act_b : trc);

    for (p = 1; p <= act; p++){

        if (!oti_lapack_fits(m * sshelp_ndir_order(nu, p))){
            status = OTI_LINALG_ERR_SIZE;
            goto cleanup;
        }

    }

    Au = oarrss_data(A);

    ma.nbases = ka;
    ma.top    = atop;
    mX.nbases = nu;
    mX.top    = trc;

    if (ka > 0 && atop > 0 && !sshelp_is_leading(pos_a, ka)){

        size_t mlen = 0;

        if (oti_soa_basis_map_size(ka, atop, &mlen) != OTI_OK
            || mlen > SIZE_MAX / sizeof(ndir_t)){
            status = OTI_LINALG_ERR_MEMORY;
            goto cleanup;
        }

        map_a_buf = (ndir_t*)malloc(mlen * sizeof(ndir_t));

        if (map_a_buf == NULL
            || oti_soa_fill_basis_map(pos_a, ka, nu, atop, map_a_buf) != OTI_OK){
            status = OTI_LINALG_ERR_MEMORY;
            goto cleanup;
        }

        ma.map = map_a_buf;

    }

    work = oarrss_linalg_alloc(oarrss_linalg_max_ndir(nu, trc), sx);

    // An empty A has no buffer (Au == NULL) without any allocation failing.
    if (work == NULL || (Au == NULL && sa > 0)){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    if (!b_is_eye && !oarrss_block_layout_ok(b, ND_LAYOUT_F)){

        status = oarrss_copy_to(b, &b_pack);

        if (status != OTI_OK){
            goto cleanup;
        }

        b_use = &b_pack;

    }

    // Solve directly into x when x is a non-aliased writeable owning F-compact root or empty.
    direct_x = !oarrss_is_any_view(x) && !oarrss_res_aliases(x, A)
               && (b_is_eye || !oarrss_res_aliases(x, b))
               && (!oarr_owns(x)
                   || (oarrss_trc_order(x) <= trc
                       && !(oarrss_nrows(x) == n && oarrss_ncols(x) == m
                            && oarrss_block_layout_ok(x, ND_LAYOUT_C)
                            && !oarrss_block_layout_ok(x, ND_LAYOUT_F))));

    if (direct_x){

        status = oarrss_reserve(x, nu, n, m, trc);

        if (status == OTI_OK){
            status = oarrss_relayout(x, 0, 0, nu, p_u, trc);
        }

        if (status != OTI_OK){
            goto cleanup;
        }

        oarrss_set_layout_order(x, 1 + (uint64_t)nimag, n, m, ND_LAYOUT_F);
        X = oarrss_data(x);

    } else {

        X = oarrss_linalg_alloc(1 + nimag, sx);

        if (X == NULL){
            status = OTI_LINALG_ERR_MEMORY;
            goto cleanup;
        }

    }

    if (b_is_eye){

        size_t ntot = (size_t)(1 + (uint64_t)nimag) * (size_t)sx;
        uint64_t r;

        if (ntot > 0){
            memset(X, 0, ntot * sizeof(coeff_t));
        }

        for (r = 0; r < n; r++){
            X[r + r * n] = 1.0;
        }

    } else {

        status = oarrss_kernel_expand(b_use, pos_b, nu, trc, X);

        if (status != OTI_OK){
            goto cleanup;
        }

    }

    if (n > 0 && m > 0){

        // Order 0: K_re X_0 = B_0 (Au's real block holds the LU factors).
        oti_dgetrs('N', (int)n, (int)m, Au, (int)n, lu->p_ipiv, X, (int)n, &info);

        for (p = 1; p <= act; p++){

            // X_p = B_p - sum_s K_s X_{p-s}; one order pair per call so only order p is written
            // (the kernel reads the order-(p-s) blocks and writes the order-p ones: disjoint).
            for (s = 1; s <= p && s <= atop; s++){

                status = oti_soa_matmul_acc(Au, (int64_t)sa, &ma, s, s,
                                            X, (int64_t)sx, &mX, p - s, p - s,
                                            nu, trc, n, n, m, -1.0, X, (int64_t)sx, work, dhl);

                if (status != 0){
                    goto cleanup;
                }

            }

            // All order-p right-hand sides at once: an n x (m * N_p) matrix.
            Np = sshelp_ndir_order(nu, p);
            oti_dgetrs('N', (int)n, (int)(m * Np), Au, (int)n, lu->p_ipiv,
                       X + oarrss_block_index(nu, p, 0) * sx, (int)n, &info);

        }

    }

    if (!direct_x){

        // Store (x may alias b; preserve strided views and C-compact same-shape roots).
        status = oarrss_reserve(x, nu, n, m, trc);

        if (status == OTI_OK){
            status = oarrss_relayout(x, 0, 0, nu, p_u, trc);
        }

        if (status != OTI_OK){
            goto cleanup;
        }

        if (oarrss_is_any_view(x)){

            oarrss_write_compact_to_arr(X, ND_LAYOUT_F, 1 + (uint64_t)nimag, n, m, x);

        } else {

            int32_t out_layout = (oarr_owns(x) && oarrss_nrows(x) == n && oarrss_ncols(x) == m
                                  && oarrss_block_layout_ok(x, ND_LAYOUT_C)
                                  && !oarrss_block_layout_ok(x, ND_LAYOUT_F))
                                 ? ND_LAYOUT_C : ND_LAYOUT_F;

            oarrss_set_layout_order(x, 1 + (uint64_t)nimag, n, m, out_layout);
            oarrss_write_compact_to_arr(X, ND_LAYOUT_F, 1 + (uint64_t)nimag, n, m, x);

        }

    }

    oarrss_set_act_order(x, act);

cleanup:

    oarrss_free(&b_pack);

    if (p_u != u_stack){
        free(p_u);
    }

    free(map_a_buf);

    if (!direct_x){
        free(X);
    }

    free(work);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_lu_solve(const oarrss_lu_t* lu, const oarrss_t* b, oarrss_t* x, dhelpl_t dhl){

    return oarrss_lu_solve_impl(lu, b, 0, x, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_solve_to(const oarrss_t* K, const oarrss_t* b, oarrss_t* x, dhelpl_t dhl){

    oarrss_lu_t lu;
    int status = oarrss_lu_factor(K, &lu);

    if (status == 0){
        status = oarrss_lu_solve_impl(&lu, b, 0, x, dhl);
    }

    oarrss_lu_free(&lu);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_inv_to(const oarrss_t* A, oarrss_t* res, dhelpl_t dhl){

    oarrss_lu_t lu;
    int status;

    if (res == NULL || !(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_nrows(A) != oarrss_ncols(A)){
        return OTI_LINALG_ERR_SIZE;
    }

    status = oarrss_lu_factor(A, &lu);

    if (status == 0){
        status = oarrss_lu_solve_impl(&lu, NULL, 1, res, dhl);
    }

    oarrss_lu_free(&lu);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Adds scale * trace of every imaginary block of P (orders lo..trc) to the coefficients of t.
static void oarrss_linalg_trace_acc(const coeff_t* P, uint64_t n, ord_t lo, coeff_t scale,
                                    ssotinum_t* t){

    ndir_t d, d0 = sshelp_order_offset(t->nbases, lo);
    ndir_t nimag = sshelp_ndir_total(t->nbases, t->trc_order);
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

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_det_to(const oarrss_t* A, ssotinum_t* res, dhelpl_t dhl){

    uint64_t n = oarrss_nrows(A), sa = n * n, r;
    oarrss_t A_pack;
    const oarrss_t* A_use = A;
    bases_t k = oarrss_nbases(A);
    ord_t trc = oarrss_trc_order(A), act_a = oarrss_act_order(A);
    ord_t atop = (act_a < trc) ? act_a : trc, mo;
    const coeff_t* ad;
    ndir_t nimag = 0;
    coeff_t *LU = NULL, *M = NULL, *P = NULL, *Q = NULL, *work = NULL, *tmp, det0 = 1.0;
    int *ipiv = NULL, info = 0, status = 0;
    ssotinum_t t = ssoti_init();

    oarrss_init_empty(&A_pack);

    if (oarrss_nrows(A) != oarrss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_LINALG_ERR_SIZE;
    }

    if (sshelp_ndir_total_checked(k, trc, &nimag) != SSHELP_OK || !oti_lapack_fits(n * nimag)){
        return OTI_LINALG_ERR_SIZE;
    }

    if (!oarrss_block_layout_ok(A, ND_LAYOUT_F)){

        status = oarrss_copy_to(A, &A_pack);

        if (status != OTI_OK){
            goto cleanup;
        }

        A_use = &A_pack;

    }

    ad = oarrss_data(A_use);

    LU   = oarrss_linalg_alloc(1, sa);
    ipiv = (int*)malloc((size_t)n * sizeof(int) + 1);

    if (LU == NULL || ipiv == NULL){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    // det of the real part from its LU factors.
    if (sa > 0){
        memcpy(LU, ad, (size_t)sa * sizeof(coeff_t));
    }

    if (n > 0){
        oti_dgetrf((int)n, (int)n, LU, (int)n, ipiv, &info);
    }

    if (info > 0){
        status = info;
        goto cleanup;
    }

    for (r = 0; r < n; r++){

        det0 *= LU[r + r * n];

        if (ipiv[r] != (int)(r + 1)){
            det0 = -det0;
        }

    }

    if (k == 0 || atop == 0 || n == 0){

        ssoti_set_r(det0, res);
        res->trc_order = trc;
        goto cleanup;

    }

    // M = A_re^-1 (A - A_re): imaginary blocks only, all solved with one dgetrs.
    M    = oarrss_linalg_alloc(1 + nimag, sa);
    P    = oarrss_linalg_alloc(1 + nimag, sa);
    Q    = oarrss_linalg_alloc(1 + nimag, sa);
    work = oarrss_linalg_alloc(oarrss_linalg_max_ndir(k, trc), sa);

    if (M == NULL || P == NULL || Q == NULL || work == NULL){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    memset(M, 0, (size_t)sa * sizeof(coeff_t));
    memcpy(M + sa, ad + sa, (size_t)(nimag * sa) * sizeof(coeff_t));
    oti_dgetrs('N', (int)n, (int)(n * nimag), LU, (int)n, ipiv, M + sa, (int)n, &info);

    // t = sum_m (-1)^(m+1) tr(M^m) / m. P holds M^(m-1), with orders m-1 .. trc.
    status = ssoti_create_empty_to(oarrss_bases(A), k, trc, &t);

    if (status != OTI_OK){
        goto cleanup;
    }

    memcpy(P, M, (size_t)((1 + nimag) * sa) * sizeof(coeff_t));
    oarrss_linalg_trace_acc(P, n, 1, 1.0, &t);

    for (mo = 2; mo <= trc; mo++){

        memset(Q, 0, (size_t)((1 + nimag) * sa) * sizeof(coeff_t));
        status = oarrss_kernel_matmul_acc(P, mo - 1, trc, M, 1, atop, k, trc, n, n, n, 1.0, Q,
                                          work, dhl);

        if (status != 0){
            goto cleanup;
        }

        oarrss_linalg_trace_acc(Q, n, mo, ((mo % 2) ? 1.0 : -1.0) / mo, &t);

        tmp = P;
        P   = Q;
        Q   = tmp;

    }

    t.act_order = trc;

    // det = det0 * exp(t).
    status = ssoti_exp_to(&t, res, dhl);

    if (status == OTI_OK){
        status = ssoti_mul_or_to(res, det0, res, dhl);
    }

cleanup:

    oarrss_free(&A_pack);
    ssoti_free(&t);
    free(LU);
    free(ipiv);
    free(M);
    free(P);
    free(Q);
    free(work);

    return status;

}
// -------------------------------------------------------------------------------------------------------
