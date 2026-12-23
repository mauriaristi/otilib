// Semi-sparse SoA arrays: linear algebra (LU, solve, inverse, determinant, 7c stacks & Bird's det).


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
    uint64_t n;

    if (A == NULL || lu == NULL || oarrss_check_kind(A) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    oarrss_init_empty(&lu->A);
    lu->p_ipiv = NULL;

    n = oarrss_nrows(A);

    if (oarrss_ndim(A) != 2 || n != oarrss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_LINALG_ERR_SIZE;
    }

    {
        oarrss_shape_t Sa = oarrss_shape_f(A);
        st = oarrss_pack(A, &Sa, &lu->A);
    }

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

        if (info < 0){
            oarrss_lu_free(lu);
            return OTI_ERR_ARGUMENT;
        }

    }

    return info;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarrss_lu_free(oarrss_lu_t* lu){

    if (lu == NULL){
        return;
    }

    oarrss_free(&lu->A);
    free(lu->p_ipiv);

    lu->p_ipiv = NULL;

}
// -------------------------------------------------------------------------------------------------------


static int oarrss_solve_nd(const oarrss_t* K, const oarrss_t* b, oarrss_t* x, dhelpl_t dhl);
static int oarrss_inv_nd(const oarrss_t* A, oarrss_t* res, dhelpl_t dhl);


// *******************************************************************************************************
// Shared solve body; when b_is_eye != 0, solves A X = I without allocating an identity array;
// na0 is then the 1-norm of A's real block (else unused) and the higher orders use the tangent solves of
// oti/core/tangent.h.
// Accepts 2-D b (n, m) or 1-D b (n,) (NumPy 2's linalg.solve rule). Leaves x untouched on singular LU.
static int oarrss_lu_solve_impl(const oarrss_lu_t* lu, const oarrss_t* b, int b_is_eye,
                                double na0, oarrss_t* x, dhelpl_t dhl){

    const oarrss_t* A = &lu->A;
    oarrss_t b_pack;
    const oarrss_t* b_use = b;
    uint64_t n = oarrss_nrows(A), m, sa = n * n, sx;
    bases_t ka = oarrss_nbases(A), kb = b_is_eye ? 0 : oarrss_nbases(b);
    size_t nb = (size_t)ka + kb;
    bases_t u_stack[128], *p_u = u_stack, *pos_a, *pos_b, nu;
    ord_t trc_a = oarrss_trc_order(A), trc_b = b_is_eye ? 0 : oarrss_trc_order(b);
    ord_t trc = (trc_a > trc_b) ? trc_a : trc_b;
    ord_t act_a = oarrss_act_order(A), act_b = b_is_eye ? 0 : oarrss_act_order(b);
    ord_t atop, act, p, s;
    ndir_t nimag, Np, i;
    oarrss_shape_t S;
    coeff_t *X = NULL, *work = NULL, *Xp;
    const coeff_t* Au;
    oti_tangent_t tg = {0};
    ndir_t* map_a_buf = NULL;
    oti_basis_map_t ma = {OTI_META_BASES, ka, 0, NULL};
    oti_basis_map_t mX = {OTI_META_BASES, 0, 0, NULL};
    int status = 0, info = 0, direct_x = 0;

    if (x == NULL || !(x->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (!b_is_eye && b == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (b_is_eye){
        m = n;
        S = oarrss_shape2(n, n, ND_LAYOUT_F);
    } else if (oarrss_ndim(b) == 1){
        m = 1;
        S = oarrss_shape_f(b);
    } else if (oarrss_ndim(b) == 2){
        m = oarrss_ncols(b);
        S = oarrss_shape2(n, m, ND_LAYOUT_F);
    } else {
        return OTI_LINALG_ERR_SIZE;
    }

    sx = n * m;

    if (oarrss_ndim(A) != 2 || oarrss_nrows(A) != oarrss_ncols(A)
        || (!b_is_eye && oarrss_nrows(b) != n) || !oti_lapack_fits(n) || !oti_lapack_fits(m)){
        return OTI_LINALG_ERR_SIZE;
    }

    if (n > 0 && lu->p_ipiv == NULL){
        return OTI_ERR_ARGUMENT;
    }

    for (i = 0; i < n; i++){
        if (lu->p_ipiv[i] < 1 || (uint64_t)lu->p_ipiv[i] > n){
            return OTI_LINALG_ERR_PIVOT;
        }
    }

    for (i = 0; i < n; i++){
        if (oarrss_data(A)[i + i * n] == 0.0){
            return (int)(i + 1);
        }
    }

    if (!oarrss_res_direct(x)){

        oarrss_t local;

        oarrss_init_empty(&local);
        status = oarrss_lu_solve_impl(lu, b, b_is_eye, na0, &local, dhl);

        if (status == OTI_OK){
            status = oarrss_store(&local, x);
        } else {
            oarrss_free(&local);
        }

        return status;

    }

    oarrss_init_empty(&b_pack);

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

    if (work == NULL || (Au == NULL && sa > 0)){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    if (!b_is_eye && !oarrss_block_layout_ok(b, ND_LAYOUT_F)){

        oarrss_shape_t Sb = oarrss_shape_f(b);

        status = oarrss_pack(b, &Sb, &b_pack);

        if (status != OTI_OK){
            goto cleanup;
        }

        b_use = &b_pack;

    }

    direct_x = !oarrss_res_aliases(x, A) && (b_is_eye || !oarrss_res_aliases(x, b))
               && (!oarr_owns(x)
                   || (oarrss_trc_order(x) <= trc
                       && !(oarrss_shape_is(x, &S)
                            && oarrss_block_layout_ok(x, ND_LAYOUT_C)
                            && !oarrss_block_layout_ok(x, ND_LAYOUT_F))));

    if (direct_x){

        status = oarrss_result_shape_s(x, p_u, nu, &S, trc, NULL);

        if (status != OTI_OK){
            goto cleanup;
        }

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

        oti_dgetrs('N', (int)n, (int)m, Au, (int)n, lu->p_ipiv, X, (int)n, &info);

        if (b_is_eye && act > 0){
            oti_tangent_init(&tg, n, Au, lu->p_ipiv, X, na0, OTI_TANGENT_GROWTH,
                             oti_tangent_cols(n, n * oarrss_linalg_max_ndir(nu, act)));
        }

        for (p = 1; p <= act; p++){

            for (s = 1; s <= p && s <= atop; s++){

                status = oti_soa_matmul_acc(Au, (int64_t)sa, &ma, s, s,
                                            X, (int64_t)sx, &mX, p - s, p - s,
                                            nu, trc, n, n, m, -1.0, X, (int64_t)sx, work, dhl);

                if (status != 0){
                    goto cleanup;
                }

            }

            Np = sshelp_ndir_order(nu, p);
            Xp = X + oarrss_block_index(nu, p, 0) * sx;

            if (b_is_eye){
                info = oti_tangent_solve(&tg, m * Np, Xp, Xp);
            } else {
                oti_dgetrs('N', (int)n, (int)(m * Np), Au, (int)n, lu->p_ipiv, Xp, (int)n, &info);
            }

        }

    }

    if (!direct_x){

        oarrss_shape_t Sr = S;

        if (oarr_owns(x) && oarrss_shape_is(x, &S)
            && oarrss_block_layout_ok(x, ND_LAYOUT_C)
            && !oarrss_block_layout_ok(x, ND_LAYOUT_F)){
            Sr.layout = ND_LAYOUT_C;
        }

        status = oarrss_result_shape_s(x, p_u, nu, &Sr, trc, NULL);

        if (status != OTI_OK){
            goto cleanup;
        }

        oarrss_write_compact_to_arr_s(X, ND_LAYOUT_F, 1 + (uint64_t)nimag, &S, x);

    }

    oarrss_set_act_order(x, act);

cleanup:

    oti_tangent_free(&tg);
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

    if (lu == NULL || b == NULL || x == NULL){
        return OTI_ERR_ARGUMENT;
    }

    return oarrss_lu_solve_impl(lu, b, 0, 0.0, x, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_solve_to(const oarrss_t* K, const oarrss_t* b, oarrss_t* x, dhelpl_t dhl){

    oarrss_lu_t lu;
    int status;

    if (K == NULL || b == NULL || x == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_ndim(K) != 2 || oarrss_ndim(b) > 2){
        return oarrss_solve_nd(K, b, x, dhl);
    }

    status = oarrss_lu_factor(K, &lu);

    if (status == 0){
        status = oarrss_lu_solve_impl(&lu, b, 0, 0.0, x, dhl);
    }

    oarrss_lu_free(&lu);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_inv_to(const oarrss_t* A, oarrss_t* res, dhelpl_t dhl){

    oarrss_lu_t lu;
    double na0;
    int status;

    if (res == NULL || !(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (A == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_ndim(A) > 2){
        return oarrss_inv_nd(A, res, dhl);
    }

    if (oarrss_ndim(A) != 2 || oarrss_nrows(A) != oarrss_ncols(A)){
        return OTI_LINALG_ERR_SIZE;
    }

    na0 = oti_tangent_norm1(oarrss_data(A), A->blocks.strides[1], A->blocks.strides[2], oarrss_nrows(A));
    status = oarrss_lu_factor(A, &lu);

    if (status == 0){
        status = oarrss_lu_solve_impl(&lu, NULL, 1, na0, res, dhl);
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
// Singular check for n <= 3 closed forms (only invoked when the real determinant is exactly 0).
static int oarrss_linalg_small_info(const coeff_t* a, int64_t step, uint64_t n){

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


/// Most blocks of a determinant whose closed-form scratch (four arrays) lives on the stack.
#define OARRSS_DET_STACK 256

typedef struct {
    const coeff_t* x;
    const coeff_t* y;
    int64_t sx;
    int64_t sy;
    coeff_t s;
    int32_t out;
} oarrss_term_t;


// *******************************************************************************************************
static inline void oarrss_set_term(oarrss_term_t* T, const coeff_t* x, int64_t sx,
                                   const coeff_t* y, int64_t sy, coeff_t s, int32_t out){

    T->x   = x;
    T->sx  = sx;
    T->y   = y;
    T->sy  = sy;
    T->s   = s;
    T->out = out;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_linalg_products(const oarrss_term_t* T, int32_t nt, coeff_t* const* R,
                                  bases_t k, ord_t trc, ord_t ax, ord_t ay, dhelpl_t dhl){

    ord_t p, q;
    ndir_t i, j, Np, Nq;
    int64_t bp, bq, bpq, r;
    int32_t t;
    oarrss_pairsrc_t src;
    int st;

    for (p = 0; p <= ax && p <= trc; p++){

        Np = sshelp_ndir_order(k, p);
        bp = (int64_t)oarrss_block_index(k, p, 0);

        for (q = 0; q <= ay && p + q <= trc; q++){

            Nq  = sshelp_ndir_order(k, q);
            bq  = (int64_t)oarrss_block_index(k, q, 0);
            bpq = (int64_t)oarrss_block_index(k, (ord_t)(p + q), 0);

            if (Np == 0 || Nq == 0){
                continue;
            }

            st = oarrss_pairsrc_init(k, p, q, dhl, &src);

            if (st != OTI_OK){
                return OTI_LINALG_ERR_MEMORY;
            }

            for (i = 0; i < Np; i++){

                for (j = 0; j < Nq; j++){

                    r = bpq + (int64_t)oarrss_pairsrc_idx(&src, i, j);

                    for (t = 0; t < nt; t++){
                        R[T[t].out][r] += T[t].s * (T[t].x[(bp + (int64_t)i) * T[t].sx]
                                                    * T[t].y[(bq + (int64_t)j) * T[t].sy]);
                    }

                }

            }

            oarrss_pairsrc_free(&src);

        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_det_store(const coeff_t* d, const bases_t* bases, bases_t k, ord_t trc,
                            ord_t atop, ssotinum_t* res){

    uint64_t nb = 1 + (uint64_t)sshelp_ndir_total(k, trc);
    int st = ssoti_create_empty_to(bases, k, trc, res);

    if (st != OTI_OK){
        return st;
    }

    res->re = d[0];

    if (nb > 1){
        memcpy(res->p_im, d + 1, (size_t)(nb - 1) * sizeof(coeff_t));
    }

    res->act_order = (k == 0 || atop == 0) ? 0 : trc;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Closed-form det (n = 1..3) for OARR_DET_ERROR: exact-zero real det consults dgetrf.
static int oarrss_det_closed(const oarrss_t* A, ssotinum_t* res, dhelpl_t dhl){

    uint64_t n = oarrss_nrows(A), nb, b;
    int64_t m = (int64_t)(n * n);
    int32_t c, c1, c2;
    bases_t k = oarrss_nbases(A);
    ord_t trc = oarrss_trc_order(A), act_a = oarrss_act_order(A);
    ord_t atop = (act_a < trc) ? act_a : trc, ac;
    const coeff_t* a = oarrss_data(A);
    coeff_t stack[4 * OARRSS_DET_STACK], *buf = stack, *R[3];
    oarrss_term_t T[6];
    int status = OTI_OK;

    nb = 1 + (uint64_t)sshelp_ndir_total(k, trc);

    if (nb > OARRSS_DET_STACK){
        buf = oarrss_linalg_alloc(4, nb);
        if (buf == NULL){
            return OTI_LINALG_ERR_MEMORY;
        }
    }

    memset(buf, 0, (size_t)(4 * nb) * sizeof(coeff_t));
    R[0] = buf;

    if (n == 1){

        for (b = 0; b < nb; b++){
            buf[b] = a[(int64_t)b * m];
        }

    } else if (n == 2){

        oarrss_set_term(&T[0], a, m, a + 3, m, 1.0, 0);
        oarrss_set_term(&T[1], a + 2, m, a + 1, m, -1.0, 0);
        status = oarrss_linalg_products(T, 2, R, k, trc, atop, atop, dhl);

    } else {

        for (c = 0; c < 3; c++){
            c1 = (c + 1) % 3;
            c2 = (c + 2) % 3;
            R[c] = buf + (1 + c) * nb;
            oarrss_set_term(&T[2 * c], a + 1 + 3 * c1, m, a + 2 + 3 * c2, m, 1.0, c);
            oarrss_set_term(&T[2 * c + 1], a + 1 + 3 * c2, m, a + 2 + 3 * c1, m, -1.0, c);
        }

        status = oarrss_linalg_products(T, 6, R, k, trc, atop, atop, dhl);

        if (status == OTI_OK){
            ac = (2 * (unsigned)atop < trc) ? (ord_t)(2 * atop) : trc;
            for (c = 0; c < 3; c++){
                oarrss_set_term(&T[c], a + 3 * c, m, R[c], 1, 1.0, 0);
            }
            R[0] = buf;
            status = oarrss_linalg_products(T, 3, R, k, trc, atop, ac, dhl);
        }

    }

    if (status == OTI_OK && (buf[0] != 0.0 || (status = oarrss_linalg_small_info(a, 1, n)) == 0)){
        status = oarrss_det_store(buf, oarrss_bases(A), k, trc, atop, res);
    }

    if (buf != stack){
        free(buf);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Transposes nblocks column-major n x n matrices from src into dst so tr(A * B) becomes a contiguous
// dot product over sa = n * n reals.
static void oarrss_linalg_transpose_blocks(const coeff_t* src, uint64_t n, ndir_t nblocks, coeff_t* dst){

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
// Final trace step of oarrss_det_lu(): accumulates scale * tr(P_{p_ord, i} * M_{1, j}) into order
// p_ord + 1 of t, using the transposed order-1 blocks M1T (k blocks of size n * n). When sym_m1 is
// nonzero (trc == 2, p_ord == 1, P == M), only j >= i is computed.
static int oarrss_linalg_trace_mul_acc(const coeff_t* P, const coeff_t* M1T, uint64_t n, bases_t k,
                                       ord_t p_ord, coeff_t scale, int sym_m1, ssotinum_t* t,
                                       dhelpl_t dhl){

    uint64_t sa = n * n, bp, bpq, e;
    ndir_t Np = sshelp_ndir_order(k, p_ord), i, j;
    oarrss_pairsrc_t src;
    int status;

    if (Np == 0 || k == 0){
        return OTI_OK;
    }

    bp  = oarrss_block_index(k, p_ord, 0);
    bpq = oarrss_block_index(k, (ord_t)(p_ord + 1), 0);
    status = oarrss_pairsrc_init(k, p_ord, 1, dhl, &src);

    if (status != OTI_OK){
        return status;
    }

    if (sym_m1){

        for (i = 0; i < k; i++){

            const coeff_t* Pi = P + (size_t)(1 + i) * sa;

            if (oarrss_all_zero(Pi, sa)){
                continue;
            }

            for (j = i; j < k; j++){

                const coeff_t* M1Tj = M1T + (size_t)j * sa;
                coeff_t tr = 0.0;
                coeff_t w  = (j == i) ? scale : 2.0 * scale;

                for (e = 0; e < sa; e++){
                    tr += Pi[e] * M1Tj[e];
                }

                t->p_im[(bpq - 1) + oarrss_pairsrc_idx(&src, i, j)] += w * tr;

            }

        }

    } else {

        for (i = 0; i < Np; i++){

            const coeff_t* Pi = P + (size_t)(bp + i) * sa;

            if (!oarrss_all_zero(Pi, sa)){

                for (j = 0; j < k; j++){

                    const coeff_t* M1Tj = M1T + (size_t)j * sa;
                    coeff_t tr = 0.0;

                    for (e = 0; e < sa; e++){
                        tr += Pi[e] * M1Tj[e];
                    }

                    t->p_im[(bpq - 1) + oarrss_pairsrc_idx(&src, i, j)] += scale * tr;

                }

            }

        }

    }

    oarrss_pairsrc_free(&src);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// LU det (n >= 4) for OARR_DET_ERROR with NumPy's slogdet rule sign * exp(sum log|u_ii|).
static int oarrss_det_lu(const oarrss_t* A, ssotinum_t* res, dhelpl_t dhl){

    uint64_t n = oarrss_nrows(A), sa = n * n, r;
    bases_t k = oarrss_nbases(A);
    ord_t trc = oarrss_trc_order(A), act_a = oarrss_act_order(A);
    ord_t atop = (act_a < trc) ? act_a : trc, mo;
    const coeff_t* ad = oarrss_data(A);
    ndir_t nimag = 0, nimag_a = 0, d;
    coeff_t *LU = NULL, *M = NULL, *P_buf = NULL, *Q_buf = NULL, *work = NULL, *M1T = NULL;
    coeff_t *Qcur, *tmp;
    const coeff_t* Pcur;
    coeff_t sign = 1.0, logabs = 0.0, det0;
    int *ipiv = NULL, info = 0, status = 0;
    ssotinum_t t = ssoti_init();

    if (sshelp_ndir_total_checked(k, trc, &nimag) != SSHELP_OK){
        return OTI_LINALG_ERR_SIZE;
    }

    nimag_a = sshelp_ndir_total(k, atop);

    if (!oti_lapack_fits(n * nimag_a)){
        return OTI_LINALG_ERR_SIZE;
    }

    LU   = oarrss_linalg_alloc(1, sa);
    ipiv = (int*)malloc((size_t)n * sizeof(int) + 1);

    if (LU == NULL || ipiv == NULL){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    if (sa > 0){
        memcpy(LU, ad, (size_t)sa * sizeof(coeff_t));
    }

    if (n > 0){
        oti_dgetrf((int)n, (int)n, LU, (int)n, ipiv, &info);
        if (info != 0){
            status = (info > 0) ? info : OTI_ERR_ARGUMENT;
            goto cleanup;
        }
    }

    for (r = 0; r < n; r++){
        coeff_t u = LU[r + r * n];
        if (ipiv[r] != (int)(r + 1)){
            sign = -sign;
        }
        if (u < 0.0){
            sign = -sign;
        }
        logabs += log(fabs(u));
    }

    det0 = (n == 0) ? 1.0 : sign * exp(logabs);

    if (k == 0 || atop == 0 || n == 0){
        status = ssoti_create_empty_to(oarrss_bases(A), k, trc, res);
        if (status == OTI_OK){
            res->re = det0;
        }
        goto cleanup;
    }

    M = oarrss_linalg_alloc(1 + nimag, sa);

    if (M == NULL){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    memset(M, 0, (size_t)sa * sizeof(coeff_t));
    memcpy(M + sa, ad + sa, (size_t)(nimag_a * sa) * sizeof(coeff_t));

    if (nimag > nimag_a){
        memset(M + (1 + nimag_a) * sa, 0, (size_t)((nimag - nimag_a) * sa) * sizeof(coeff_t));
    }

    oti_dgetrs('N', (int)n, (int)(n * nimag_a), LU, (int)n, ipiv, M + sa, (int)n, &info);

    status = ssoti_create_empty_to(oarrss_bases(A), k, trc, &t);

    if (status != OTI_OK){
        goto cleanup;
    }

    oarrss_linalg_trace_acc(M, n, 1, 1.0, &t);

    if (trc == 1){

        // First order: det0 * exp(t) = det0 * (1 + t).
        status = ssoti_create_empty_to(oarrss_bases(A), k, trc, res);

        if (status == OTI_OK){
            res->re = det0;
            for (d = 0; d < nimag; d++){
                res->p_im[d] = det0 * t.p_im[d];
            }
            res->act_order = 1;
        }

        goto cleanup;

    } else if (trc == 2){

        M1T = oarrss_linalg_alloc(k, sa);

        if (M1T == NULL){
            status = OTI_LINALG_ERR_MEMORY;
            goto cleanup;
        }

        oarrss_linalg_transpose_blocks(M + sa, n, k, M1T);
        status = oarrss_linalg_trace_mul_acc(M, M1T, n, k, 1, -0.5, 1, &t, dhl);

        if (status != OTI_OK){
            goto cleanup;
        }

    } else {

        Q_buf = oarrss_linalg_alloc(1 + nimag, sa);
        work  = oarrss_linalg_alloc(oarrss_linalg_max_ndir(k, trc), sa);
        M1T   = oarrss_linalg_alloc(k, sa);

        if (trc >= 4){
            P_buf = oarrss_linalg_alloc(1 + nimag, sa);
        }

        if (Q_buf == NULL || work == NULL || M1T == NULL || (trc >= 4 && P_buf == NULL)){
            status = OTI_LINALG_ERR_MEMORY;
            goto cleanup;
        }

        Pcur = M;
        Qcur = Q_buf;

        for (mo = 2; mo < trc; mo++){

            memset(Qcur, 0, (size_t)((1 + nimag) * sa) * sizeof(coeff_t));
            status = oarrss_kernel_matmul_acc(Pcur, (ord_t)(mo - 1), trc, M, 1, atop, k, trc, n, n,
                                              n, 1.0, Qcur, work, dhl);

            if (status != 0){
                goto cleanup;
            }

            oarrss_linalg_trace_acc(Qcur, n, mo, ((mo % 2) ? 1.0 : -1.0) / mo, &t);

            if (mo + 1 < trc){
                if (Pcur == M){
                    Pcur = Qcur;
                    Qcur = P_buf;
                } else {
                    tmp  = (coeff_t*)Pcur;
                    Pcur = Qcur;
                    Qcur = tmp;
                }
            } else {
                Pcur = Qcur;
            }

        }

        oarrss_linalg_transpose_blocks(M + sa, n, k, M1T);
        status = oarrss_linalg_trace_mul_acc(Pcur, M1T, n, k, (ord_t)(trc - 1),
                                             ((trc % 2) ? 1.0 : -1.0) / trc, 0, &t, dhl);

        if (status != OTI_OK){
            goto cleanup;
        }

    }

    t.act_order = trc;

    status = ssoti_exp_to(&t, res, dhl);

    if (status == OTI_OK){
        status = ssoti_mul_or_to(res, det0, res, dhl);
    }

cleanup:

    ssoti_free(&t);
    free(LU);
    free(ipiv);
    free(M);
    free(P_buf);
    free(Q_buf);
    free(work);
    free(M1T);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Bird's division-free determinant over A's active bases with exact power-of-two row scaling
// (frexp/ldexp; zero rounding error on finite normal entries; skips zero and non-finite rows).
static int oarrss_det_bird(const oarrss_t* A, ssotinum_t* res, dhelpl_t dhl){

    uint64_t n = oarrss_nrows(A), it, i, j, b, nb;
    int64_t m = (int64_t)(n * n), total_exp = 0;
    bases_t k = oarrss_nbases(A);
    ord_t trc = oarrss_trc_order(A), act_a = oarrss_act_order(A);
    ord_t atop = (act_a < trc) ? act_a : trc;
    oarrss_shape_t S = oarrss_shape2(n, n, ND_LAYOUT_F);
    oarrss_t As, F, M;
    coeff_t *Fb, *Mb, s;
    ndir_t nimag, d;
    int status, scale_ok = 1;
    int* row_exp = NULL;

    oarrss_init_empty(&As);
    oarrss_init_empty(&F);
    oarrss_init_empty(&M);

    status = oarrss_copy_to(A, &As);

    if (status != OTI_OK){
        return status;
    }

    nb = 1 + (uint64_t)sshelp_ndir_total(k, trc);
    row_exp = (int*)calloc((size_t)n + 1, sizeof(int));

    if (row_exp == NULL){
        oarrss_free(&As);
        return OTI_LINALG_ERR_MEMORY;
    }

    // Power-of-two row scaling: row r scaled by 2^(-row_exp[r]) keeps max entry in [0.5, 1.0).
    for (i = 0; i < n; i++){

        double max_abs = 0.0;
        int finite = 1;

        for (b = 0; b < nb && finite; b++){
            const coeff_t* Ab = oarrss_data(&As) + (int64_t)b * m;
            for (j = 0; j < n; j++){
                double v = Ab[i + j * n];
                if (!isfinite(v)){
                    finite = 0;
                    break;
                }
                if (fabs(v) > max_abs){
                    max_abs = fabs(v);
                }
            }
        }

        if (finite && max_abs > 0.0){
            int e = 0;
            (void)frexp(max_abs, &e);
            row_exp[i] = e;
            total_exp += e;
        }

    }

    if (total_exp > (int64_t)(INT_MAX / 2) || total_exp < (int64_t)(INT_MIN / 2)){
        scale_ok = 0;
        total_exp = 0;
    }

    if (scale_ok && total_exp != 0){
        for (b = 0; b < nb; b++){
            coeff_t* Ab = oarrss_data(&As) + (int64_t)b * m;
            for (j = 0; j < n; j++){
                for (i = 0; i < n; i++){
                    if (row_exp[i] != 0){
                        Ab[i + j * n] = ldexp(Ab[i + j * n], -row_exp[i]);
                    }
                }
            }
        }
    }

    free(row_exp);
    status = oarrss_copy_to(&As, &F);

    for (it = 1; it < n && status == OTI_OK; it++){

        status = oarrss_result_shape_s(&M, oarrss_bases(&F), oarrss_nbases(&F), &S,
                                       oarrss_trc_order(&F), NULL);

        if (status != OTI_OK){
            break;
        }

        nb = 1 + (uint64_t)sshelp_ndir_total(oarrss_nbases(&F), oarrss_trc_order(&F));

        for (b = 0; b < nb; b++){

            Fb = oarrss_data(&F) + (int64_t)b * m;
            Mb = oarrss_data(&M) + (int64_t)b * m;

            for (j = 0; j < n; j++){
                for (i = 0; i < n; i++){
                    Mb[i + j * n] = (i < j) ? Fb[i + j * n] : 0.0;
                }
            }

            for (s = 0.0, i = n; i-- > 0; ){
                Mb[i + i * n] = 0.0 - s;
                s += Fb[i + i * n];
            }

        }

        oarrss_set_act_order(&M, oarrss_act_order(&F));
        status = oarrss_matmul_OO_to(&M, &As, &F, dhl);

    }

    if (status == OTI_OK){
        status = oarrss_get_item_to(0, 0, &F, res);
    }

    if (status == OTI_OK){

        nimag = sshelp_ndir_total(res->nbases, res->trc_order);

        if (n % 2 == 0){
            res->re = 0.0 - res->re;
            for (d = 0; d < nimag; d++){
                res->p_im[d] = 0.0 - res->p_im[d];
            }
        }

        if (total_exp != 0){
            res->re = ldexp(res->re, (int)total_exp);
            for (d = 0; d < nimag; d++){
                res->p_im[d] = ldexp(res->p_im[d], (int)total_exp);
            }
        }

        res->act_order = (k == 0 || atop == 0) ? 0 : trc;

    }

    oarrss_free(&As);
    oarrss_free(&F);
    oarrss_free(&M);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_det_ex_to(const oarrss_t* A, int32_t singular, ssotinum_t* res, dhelpl_t dhl){

    oarrss_t A_pack;
    const oarrss_t* A_use = A;
    uint64_t n;
    int status;

    if (A == NULL || res == NULL || (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT)){
        return OTI_ERR_ARGUMENT;
    }

    n = oarrss_nrows(A);

    if (oarrss_ndim(A) != 2 || n != oarrss_ncols(A) || !oti_lapack_fits(n)){
        return OTI_LINALG_ERR_SIZE;
    }

    if (n == 0){
        status = ssoti_create_empty_to(oarrss_bases(A), oarrss_nbases(A), oarrss_trc_order(A),
                                       res);
        if (status == OTI_OK){
            res->re = 1.0;
        }
        return status;
    }

    oarrss_init_empty(&A_pack);

    if (!oarrss_block_layout_ok(A, ND_LAYOUT_F)){
        oarrss_shape_t Sa = oarrss_shape_f(A);
        status = oarrss_pack(A, &Sa, &A_pack);
        if (status != OTI_OK){
            return status;
        }
        A_use = &A_pack;
    }

    if (singular == OARR_DET_EXACT){
        status = oarrss_det_bird(A_use, res, dhl);
    } else if (n <= 3){
        status = oarrss_det_closed(A_use, res, dhl);
    } else {
        status = oarrss_det_lu(A_use, res, dhl);
    }

    oarrss_free(&A_pack);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_det_to(const oarrss_t* A, ssotinum_t* res, dhelpl_t dhl){

    return oarrss_det_ex_to(A, OARR_DET_ERROR, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------------------     BATCHED SOLVE, INV, DET (7c)     -----------------------------------
// -------------------------------------------------------------------------------------------------------

static int oarrss_core_solve(const oarrss_t* const* x, oarrss_t* res, ssotinum_t* num,
                             const void* arg, dhelpl_t dhl){

    (void)num;
    (void)arg;

    return oarrss_solve_to(x[0], x[1], res, dhl);

}


static int oarrss_core_inv(const oarrss_t* const* x, oarrss_t* res, ssotinum_t* num,
                           const void* arg, dhelpl_t dhl){

    (void)num;
    (void)arg;

    return oarrss_inv_to(x[0], res, dhl);

}


static int oarrss_core_det(const oarrss_t* const* x, oarrss_t* res, ssotinum_t* num,
                           const void* arg, dhelpl_t dhl){

    (void)res;

    return oarrss_det_ex_to(x[0], *(const int32_t*)arg, num, dhl);

}


static int oarrss_square_batch(const oarrss_t* A, oarrss_batch_t* B, int64_t* n){

    int32_t nd = oarrss_ndim(A), d;

    if (nd < 2 || oarrss_shape(A, nd - 1) != oarrss_shape(A, nd - 2)
        || !oti_lapack_fits((uint64_t)oarrss_shape(A, nd - 1))){
        return OTI_LINALG_ERR_SIZE;
    }

    *n      = oarrss_shape(A, nd - 1);
    B->bdim = 0;

    if (oarrss_batch_bcast(A, nd - 2, &B->bdim, B->bshape) != OTI_OK){
        return OTI_LINALG_ERR_SIZE;
    }

    for (B->nbatch = 1, d = 0; d < B->bdim; d++){
        B->nbatch *= B->bshape[d];
    }

    return OTI_OK;

}


// *******************************************************************************************************
static int oarrss_solve_nd(const oarrss_t* K, const oarrss_t* b, oarrss_t* x, dhelpl_t dhl){

    oarrss_batch_t B;
    int64_t n, m, rshape[OARRSS_MAX_SDIM + 1];
    int32_t bd = oarrss_ndim(b), rdim = 0, d;
    bases_t k1 = oarrss_nbases(K), k2 = oarrss_nbases(b), nu;
    bases_t u_stack[128], *p_u = u_stack;
    ord_t trc = (oarrss_trc_order(K) > oarrss_trc_order(b)) ? oarrss_trc_order(K)
                                                            : oarrss_trc_order(b);
    int status;

    if (!oarrss_res_writeable_a(x)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_square_batch(K, &B, &n) != OTI_OK || bd < 1
        || oarrss_shape(b, (bd == 1) ? 0 : bd - 2) != n){
        return OTI_LINALG_ERR_SIZE;
    }

    m = (bd == 1) ? 1 : oarrss_shape(b, bd - 1);

    if (bd > 2 && oarrss_batch_bcast(b, bd - 2, &B.bdim, B.bshape) != OTI_OK){
        return OTI_LINALG_ERR_SIZE;
    }

    for (B.nbatch = 1, d = 0; d < B.bdim; d++){
        rshape[rdim++] = B.bshape[d];
        B.nbatch      *= B.bshape[d];
    }

    rshape[rdim++] = n;

    if (bd > 1){
        rshape[rdim++] = m;
    }

    if (rdim > OARRSS_MAX_SDIM || !oti_lapack_fits((uint64_t)m)){
        return OTI_LINALG_ERR_SIZE;
    }

    if ((size_t)k1 + (size_t)k2 > 128){
        p_u = (bases_t*)malloc(((size_t)k1 + (size_t)k2) * sizeof(bases_t));
        if (p_u == NULL){
            return OTI_LINALG_ERR_MEMORY;
        }
    }

    nu = sshelp_union_bases(oarrss_bases(K), k1, oarrss_bases(b), k2, p_u, NULL, NULL);

    B.fn     = oarrss_core_solve;
    B.arg    = NULL;
    B.dhl    = dhl;
    B.nin    = 2;
    B.x[0]   = K;
    B.x[1]   = b;
    B.number = 0;
    B.atomic = 0;

    oarrss_part(K, 2, 0, B.bdim, B.bshape, &B.xp[0]);
    oarrss_part(b, (bd == 1) ? 1 : 2, 0, B.bdim, B.bshape, &B.xp[1]);

    B.rp.ncore    = (bd == 1) ? 1 : 2;
    B.rp.shape[0] = n;
    B.rp.shape[1] = m;
    B.rmap[0]     = B.bdim;
    B.rmap[1]     = B.bdim + 1;

    status = oarrss_batch_run(&B, rdim, rshape, p_u, nu, trc,
                              oarrss_batch_ns((uint64_t)n, nu, trc), x);

    if (p_u != u_stack){
        free(p_u);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_inv_nd(const oarrss_t* A, oarrss_t* res, dhelpl_t dhl){

    oarrss_batch_t B;
    int64_t n, rshape[OARRSS_MAX_SDIM + 1];
    int32_t d;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_square_batch(A, &B, &n) != OTI_OK){
        return OTI_LINALG_ERR_SIZE;
    }

    for (d = 0; d < B.bdim; d++){
        rshape[d] = B.bshape[d];
    }

    rshape[B.bdim]     = n;
    rshape[B.bdim + 1] = n;

    B.fn     = oarrss_core_inv;
    B.arg    = NULL;
    B.dhl    = dhl;
    B.nin    = 1;
    B.x[0]   = A;
    B.x[1]   = NULL;
    B.number = 0;
    B.atomic = 0;

    oarrss_part(A, 2, 0, B.bdim, B.bshape, &B.xp[0]);

    B.rp.ncore    = 2;
    B.rp.shape[0] = n;
    B.rp.shape[1] = n;
    B.rmap[0]     = B.bdim;
    B.rmap[1]     = B.bdim + 1;

    return oarrss_batch_run(&B, B.bdim + 2, rshape, oarrss_bases(A), oarrss_nbases(A),
                            oarrss_trc_order(A),
                            oarrss_batch_ns((uint64_t)n, oarrss_nbases(A), oarrss_trc_order(A)),
                            res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_det_nd_to(const oarrss_t* A, int32_t singular, oarrss_t* res, dhelpl_t dhl){

    oarrss_batch_t B;
    int64_t n;

    if (A == NULL || res == NULL || (singular != OARR_DET_ERROR && singular != OARR_DET_EXACT)){
        return OTI_ERR_ARGUMENT;
    }

    if (!(res->blocks.flags & ND_WRITEABLE)){
        return OTI_ERR_READONLY;
    }

    if (oarrss_square_batch(A, &B, &n) != OTI_OK){
        return OTI_LINALG_ERR_SIZE;
    }

    B.fn     = oarrss_core_det;
    B.arg    = &singular;
    B.dhl    = dhl;
    B.nin    = 1;
    B.x[0]   = A;
    B.x[1]   = NULL;
    B.number = 1;
    B.atomic = 1;

    oarrss_part(A, 2, 0, B.bdim, B.bshape, &B.xp[0]);

    B.rp.ncore = 0;
    B.rmap[0]  = -1;
    B.rmap[1]  = -1;

    return oarrss_batch_run(&B, B.bdim, B.bshape, oarrss_bases(A), oarrss_nbases(A),
                            oarrss_trc_order(A),
                            oarrss_batch_ns((uint64_t)n, oarrss_nbases(A), oarrss_trc_order(A)),
                            res);

}
// -------------------------------------------------------------------------------------------------------
