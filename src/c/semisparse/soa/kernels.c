// Semi-sparse SoA arrays: elementwise and matrix block-product kernels.


// *******************************************************************************************************
// Local direction tuples of one order for the rank fallback (NULL for order 0). Caller frees.
static int oarrss_dirs_alloc(bases_t k, ord_t p, bases_t** out){

    ndir_t n = sshelp_ndir_order(k, p);
    bases_t* dirs;

    *out = NULL;

    if (p == 0){
        return OTI_OK;
    }

    dirs = (bases_t*)malloc((size_t)n * p * sizeof(bases_t) + 1);

    if (dirs == NULL){
        return OTI_ERR_MEMORY;
    }

    sshelp_local_dirs(k, p, dirs);
    *out = dirs;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Product-index source for an order pair, including order 0 (identity) and the rank fallback.
typedef struct {
    sshelp_pair_t     pair; ///< Table pair (p, q >= 1).
    sshelp_rank_tab_t  tab; ///< Rank table (fallback only).
    bases_t*        dirs_p; ///< Order-p tuples (fallback only).
    bases_t*        dirs_q; ///< Order-q tuples (fallback only).
    ord_t             p, q; ///< Orders.
} oarrss_pairsrc_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_pairsrc_init(bases_t k, ord_t p, ord_t q, dhelpl_t dhl, oarrss_pairsrc_t* src){

    int st;

    src->p      = p;
    src->q      = q;
    src->dirs_p = NULL;
    src->dirs_q = NULL;
    src->tab.p_c = NULL;
    src->tab.k   = 0;
    src->tab.n   = 0;
    src->pair.p_tab     = NULL;
    src->pair.stride    = 0;
    src->pair.transpose = 0;

    if (p == 0 || q == 0){
        return OTI_OK;
    }

    src->pair = sshelp_get_pair(k, p, q, dhl);

    if (src->pair.p_tab == NULL){

        if (sshelp_rank_tab_init(&src->tab, k, p + q) != SSHELP_OK){
            return OTI_ERR_MEMORY;
        }

        st = oarrss_dirs_alloc(k, p, &src->dirs_p);

        if (st == OTI_OK){
            st = oarrss_dirs_alloc(k, q, &src->dirs_q);
        }

        if (st != OTI_OK){
            sshelp_rank_tab_free(&src->tab);
            free(src->dirs_p);
            free(src->dirs_q);
            src->dirs_p = NULL;
            src->dirs_q = NULL;
            return st;
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Local product index of directions i (order p) and j (order q) within order p + q.
static inline ndir_t oarrss_pairsrc_idx(const oarrss_pairsrc_t* src, ndir_t i, ndir_t j){

    if (src->p == 0){
        return j;
    }

    if (src->q == 0){
        return i;
    }

    if (src->pair.p_tab != NULL){
        return sshelp_pair_idx(&src->pair, i, j);
    }

    return sshelp_prod_rank(&src->dirs_p[i * src->p], src->p, &src->dirs_q[j * src->q], src->q,
                            &src->tab);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrss_pairsrc_free(oarrss_pairsrc_t* src){

    sshelp_rank_tab_free(&src->tab);
    free(src->dirs_p);
    free(src->dirs_q);

    src->dirs_p = NULL;
    src->dirs_q = NULL;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether n reals are all zero.
static int oarrss_all_zero(const coeff_t* x, uint64_t n){

    uint64_t e;

    for (e = 0; e < n; e++){

        if (x[e] != 0.0){
            return 0;
        }

    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarrss_kernel_mul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                           ord_t bhi, bases_t k, ord_t trc, uint64_t m, uint64_t e0, uint64_t e1,
                           coeff_t* R, dhelpl_t dhl){

    oti_basis_map_t ma = {OTI_META_BASES, k, ahi, NULL};
    oti_basis_map_t mb = {OTI_META_BASES, k, bhi, NULL};

    if (e1 <= e0){
        return;
    }

    oti_soa_mul_acc(A + e0, (int64_t)m, &ma, 0, alo, ahi, B + e0, (int64_t)m, &mb, blo, bhi,
                    R + e0, (int64_t)m, k, trc, (int64_t)(e1 - e0), NULL, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_kernel_matmul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                             ord_t bhi, bases_t k, ord_t trc, uint64_t nrows, uint64_t ninner,
                             uint64_t ncols, coeff_t alpha, coeff_t* R, coeff_t* work,
                             dhelpl_t dhl){

    oti_basis_map_t ma = {OTI_META_BASES, k, ahi, NULL};
    oti_basis_map_t mb = {OTI_META_BASES, k, bhi, NULL};

    return oti_soa_matmul_acc(A, (int64_t)(nrows * ninner), &ma, alo, ahi,
                              B, (int64_t)(ninner * ncols), &mb, blo, bhi,
                              k, trc, nrows, ninner, ncols, alpha,
                              R, (int64_t)(nrows * ncols), work, dhl);

}
// -------------------------------------------------------------------------------------------------------
