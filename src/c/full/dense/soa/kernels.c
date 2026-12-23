// Dense SoA arrays: elementwise and matrix block-product kernels (include/oti/dense/soa/algebra.h).
// Template: src/c/semisparse/soa/kernels.c.
//
// The kernels take each operand with its own nact: an operand over ka <= k bases is a prefix of the
// result layout over k bases (its order-p direction i is direction i of the result layout), so it is
// read in place at its own block offsets and never expanded. Product indices come from
// sshelp_get_pair() over the result's k (global table sub-block, cached local table), or the rank of
// the merged tuples when no table is available. Unity-included from src/c/dense.c: static helpers
// carry the dnok_ prefix.

#include "oti/full/dense/soa/kernels.h"

/// Elementwise kernels may run in parallel (oti_parallel_for(), disjoint element ranges with all their
/// blocks) from this many elements: the per-loop floor of the OTI products (contracts S27).
#define DNOK_OMP_MIN_ELEMS 4096

/// Fixed logical chunk of the elementwise kernels, in elements (contracts 5.3): the serial and the
/// parallel paths run the same chunks, so the values do not depend on the number of workers.
#define DNOK_CHUNK_ELEMS OTI_EXEC_CHUNK_ELEMS

/// Estimated serial cost of one block pair per element (ns, one core): one multiply-add on contiguous
/// data (the elementwise floor NDE_NS_ARITH of the ndarray kernels).
#define DNOK_NS_PAIR 0.15

/// Whole-block zero flags of up to this many blocks live on the stack (dnok_mul_acc_all()).
#define DNOK_NZ_STACK 512

/// Elements per tile of oti_soa_div(): short tiles keep the blocks of small layouts in cache, while
/// layouts of more than DNOK_DIV_BLOCKS blocks run faster in whole chunks (measured on an M4 Pro).
/// The reciprocals 1 / B_0 of a tile live on the stack.
#define DNOK_DIV_TILE 128
#define DNOK_DIV_TILE_MAX DNOK_CHUNK_ELEMS
#define DNOK_DIV_BLOCKS 64

/// Runs of up to this many elements zero a whole order at once in dnok_div_real().
#define DNOK_DIV_SHORT 64


// *******************************************************************************************************
// Product-index source for an (order p, order q) pair over k bases, order 0 included (identity).
// When neither the global table nor the local cache covers the pair, the kernels rank the merged
// direction tuples, which they track alongside the indices (no tuple lists are allocated).
typedef struct {
    sshelp_pair_t     pair; ///< Table pair (p, q >= 1); p_tab NULL for the rank fallback.
    sshelp_rank_tab_t  tab; ///< Binomial table of the fallback; p_c NULL means binomials on the fly.
    ord_t             p, q; ///< Orders.
    int           fallback; ///< Nonzero when products are ranked (p, q >= 1 and no table).
} dnok_pairsrc_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static dnok_pairsrc_t dnok_pairsrc_init(bases_t k, ord_t p, ord_t q, dhelpl_t dhl){

    dnok_pairsrc_t src;

    src.p        = p;
    src.q        = q;
    src.fallback = 0;
    src.tab.p_c  = NULL;
    src.tab.k    = 0;
    src.tab.n    = 0;
    src.pair.p_tab     = NULL;
    src.pair.stride    = 0;
    src.pair.transpose = 0;

    if (p == 0 || q == 0){
        return src;
    }

    src.pair = sshelp_get_pair(k, p, q, dhl);

    if (src.pair.p_tab == NULL){

        src.fallback = 1;

        // Without the (small) binomial table the ranks are computed with sshelp_comb(): slower,
        // same result, so an allocation failure here needs no status.
        if (sshelp_rank_tab_init(&src.tab, k, (ord_t)(p + q)) != SSHELP_OK){
            src.tab.p_c = NULL;
        }

    }

    return src;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void dnok_pairsrc_free(dnok_pairsrc_t* src){

    sshelp_rank_tab_free(&src->tab);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Index within order p + q of the product of direction i (tuple ui, order p) and direction j (tuple
// uj, order q). The tuples are only read in the rank fallback.
static inline ndir_t dnok_pair_idx(const dnok_pairsrc_t* src, ndir_t i, const bases_t* ui, ndir_t j,
                                   const bases_t* uj){

    ndir_t r = 0;
    ord_t a = 0, b = 0, t = 0;
    bases_t v;

    if (src->p == 0){
        return j;
    }

    if (src->q == 0){
        return i;
    }

    if (!src->fallback){
        return sshelp_pair_idx(&src->pair, i, j);
    }

    // Merge the sorted tuples and rank: term t is C(v + t, t + 1) (sshelp_prod_rank()).
    while (a < src->p || b < src->q){

        if (b == src->q || (a < src->p && ui[a] <= uj[b])){
            v = ui[a++];
        } else {
            v = uj[b++];
        }

        r += (src->tab.p_c != NULL) ? src->tab.p_c[(size_t)t * src->tab.k + v]
                                    : sshelp_comb((uint64_t)v + t, (uint64_t)t + 1);
        t++;

    }

    return r;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Resets a direction tuple to the first direction of its order.
static inline void dnok_tuple_reset(bases_t* u, ord_t p){

    ord_t i;

    for (i = 0; i < p; i++){
        u[i] = 0;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Tells whether n reals are all zero.
static inline int dnok_all_zero(const coeff_t* x, uint64_t n){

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
int oti_soa_basis_map_size(bases_t k_src, ord_t top, size_t* len){

    ndir_t nimag;

    if (len == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (sshelp_ndir_total_checked(k_src, top, &nimag) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }

    *len = 1 + (size_t)nimag;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_soa_fill_basis_map(const bases_t* pos, bases_t k_src, bases_t k_union, ord_t top, ndir_t* dst){

    sshelp_rank_tab_t tab;
    bases_t u[256];
    ord_t p;

    if (k_src == 0 || top == 0 || (pos != NULL && sshelp_is_leading(pos, k_src))){
        return OTI_OK;
    }

    if (pos == NULL || dst == NULL){
        return OTI_ERR_ARGUMENT;
    }

    dst[0] = 0;

    if (sshelp_rank_tab_init(&tab, k_union, top) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }

    for (p = 1; p <= top; p++){
        sshelp_remap_order(k_src, pos, p, &tab, dst + 1 + sshelp_order_offset(k_src, p), u);
    }

    sshelp_rank_tab_free(&tab);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Unified elementwise block product with runtime active-set maps (include/oti/dense/soa/kernels.h).
// Branches once per (p, q) order pair on whether either operand needs a basis map, so the dense and
// leading-prefix path runs with zero map indirection. Whole-block zero-skip stays (decision 2026-11-14
// (3)): an all-zero A block is skipped as a whole, so 0 * inf and 0 * NaN give 0 there, never NaN.
void oti_soa_mul_acc(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, int a_bcast,
                     ord_t alo, ord_t ahi, const coeff_t* B, int64_t sb, const oti_basis_map_t* mb,
                     ord_t blo, ord_t bhi, coeff_t* R, int64_t sr, bases_t k, ord_t trc, int64_t n,
                     const uint8_t* anz, dhelpl_t dhl){
    DN_ASSERT_NN(A); DN_ASSERT_NN(ma); DN_ASSERT_NN(B); DN_ASSERT_NN(mb); DN_ASSERT_NN(R);

    bases_t ka = ma->nbases, kb = mb->nbases;
    const ndir_t* map_a = (ma->kind == OTI_META_BASES) ? ma->map : NULL;
    const ndir_t* map_b = (mb->kind == OTI_META_BASES) ? mb->map : NULL;
    ord_t p, q;
    ndir_t i, j, ui_idx, uj_idx, Np, Nq;
    uint64_t bp, bq, bpq;
    int64_t e;
    const coeff_t *Ai, *Bj;
    coeff_t* Rd;
    dnok_pairsrc_t src;
    bases_t ui[256], uj[256];

    if (n <= 0){
        return;
    }

    for (p = alo; p <= ahi && p + blo <= trc; p++){

        const ndir_t* mpa = (map_a != NULL && p > 0) ? map_a : NULL;

        // Block offsets once per order (direction i of order p: block bp + i).
        Np = sshelp_ndir_order(ka, p);
        bp = oarr_block_index(ka, p, 0);

        for (q = blo; q <= bhi && p + q <= trc; q++){

            const ndir_t* mpb = (map_b != NULL && q > 0) ? map_b : NULL;

            Nq  = sshelp_ndir_order(kb, q);
            bq  = oarr_block_index(kb, q, 0);
            bpq = oarr_block_index(k, (ord_t)(p + q), 0);

            if (Np == 0 || Nq == 0){
                continue;
            }

            src = dnok_pairsrc_init(k, p, q, dhl);

            if (mpa == NULL && mpb == NULL){

                // Fast path: dense or leading-prefix operands (no index indirection).
                dnok_tuple_reset(ui, p);

                for (i = 0; i < Np; i++){

                    if (a_bcast){

                        coeff_t a = A[(int64_t)(bp + i) * sa];

                        if (a != 0.0){

                            dnok_tuple_reset(uj, q);

                            for (j = 0; j < Nq; j++){

                                Bj = B + (int64_t)(bq + j) * sb;
                                Rd = R + (int64_t)(bpq + dnok_pair_idx(&src, i, ui, j, uj)) * sr;

                                for (e = 0; e < n; e++){
                                    Rd[e] += a * Bj[e];
                                }

                                if (src.fallback){
                                    sshelp_next_dir(uj, q, k);
                                }

                            }

                        }

                    } else {

                        Ai = A + (int64_t)(bp + i) * sa;

                        if ((anz != NULL) ? anz[bp + i] : !dnok_all_zero(Ai, (uint64_t)n)){

                            dnok_tuple_reset(uj, q);

                            for (j = 0; j < Nq; j++){

                                Bj = B + (int64_t)(bq + j) * sb;
                                Rd = R + (int64_t)(bpq + dnok_pair_idx(&src, i, ui, j, uj)) * sr;

                                for (e = 0; e < n; e++){
                                    Rd[e] += Ai[e] * Bj[e];
                                }

                                if (src.fallback){
                                    sshelp_next_dir(uj, q, k);
                                }

                            }

                        }

                    }

                    if (src.fallback){
                        sshelp_next_dir(ui, p, k);
                    }

                }

            } else {

                // Remapped path: read local blocks (bp + i, bq + j), map to union indices (ui, uj).
                for (i = 0; i < Np; i++){

                    ui_idx = (mpa != NULL) ? mpa[bp + i] : i;

                    if (a_bcast){

                        coeff_t a = A[(int64_t)(bp + i) * sa];

                        if (a != 0.0){

                            if (src.fallback && p > 0){
                                sshelp_unrank(ui_idx, p, ui);
                            }

                            dnok_tuple_reset(uj, q);

                            for (j = 0; j < Nq; j++){

                                uj_idx = (mpb != NULL) ? mpb[bq + j] : j;

                                if (src.fallback && q > 0 && mpb != NULL){
                                    sshelp_unrank(uj_idx, q, uj);
                                }

                                Bj = B + (int64_t)(bq + j) * sb;
                                Rd = R + (int64_t)(bpq + dnok_pair_idx(&src, ui_idx, ui, uj_idx, uj))
                                         * sr;

                                for (e = 0; e < n; e++){
                                    Rd[e] += a * Bj[e];
                                }

                                if (src.fallback && mpb == NULL){
                                    sshelp_next_dir(uj, q, k);
                                }

                            }

                        }

                    } else {

                        Ai = A + (int64_t)(bp + i) * sa;

                        if ((anz != NULL) ? anz[bp + i] : !dnok_all_zero(Ai, (uint64_t)n)){

                            if (src.fallback && p > 0){
                                sshelp_unrank(ui_idx, p, ui);
                            }

                            dnok_tuple_reset(uj, q);

                            for (j = 0; j < Nq; j++){

                                uj_idx = (mpb != NULL) ? mpb[bq + j] : j;

                                if (src.fallback && q > 0 && mpb != NULL){
                                    sshelp_unrank(uj_idx, q, uj);
                                }

                                Bj = B + (int64_t)(bq + j) * sb;
                                Rd = R + (int64_t)(bpq + dnok_pair_idx(&src, ui_idx, ui, uj_idx, uj))
                                         * sr;

                                for (e = 0; e < n; e++){
                                    Rd[e] += Ai[e] * Bj[e];
                                }

                                if (src.fallback && mpb == NULL){
                                    sshelp_next_dir(uj, q, k);
                                }

                            }

                        }

                    }

                }

            }

            dnok_pairsrc_free(&src);

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void dnok_mul_acc(const coeff_t* A, int64_t sa, bases_t ka, int a_bcast, ord_t alo, ord_t ahi,
                         const coeff_t* B, int64_t sb, bases_t kb, ord_t blo, ord_t bhi, coeff_t* R,
                         int64_t sr, bases_t k, ord_t trc, int64_t n, const uint8_t* anz, dhelpl_t dhl){

    oti_basis_map_t ma = {OTI_META_DENSE, ka, ahi, NULL};
    oti_basis_map_t mb = {OTI_META_DENSE, kb, bhi, NULL};

    oti_soa_mul_acc(A, sa, &ma, a_bcast, alo, ahi, B, sb, &mb, blo, bhi, R, sr, k, trc, n, anz, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Zeroes `nb` consecutive blocks of n elements with block stride sq.
static inline void dnok_zero_blocks(coeff_t* Q, int64_t sq, ndir_t nb, int64_t n){

    ndir_t i;

    if (sq == n){

        memset(Q, 0, (size_t)nb * (size_t)n * sizeof(coeff_t));

        return;

    }

    for (i = 0; i < nb; i++){
        memset(Q + (int64_t)i * sq, 0, (size_t)n * sizeof(coeff_t));
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// oti_soa_div() for a divisor without active derivatives: the nonzero blocks of A over B_0. Short or
// remapped runs zero a whole order first; long ones write each block once.
static void dnok_div_real(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, int a_bcast, ord_t ahi,
                          const coeff_t* B0, coeff_t* Q, int64_t sq, bases_t k, ord_t trc, int64_t n,
                          const uint8_t* nz){

    const ndir_t* map = (ma->kind == OTI_META_BASES) ? ma->map : NULL;
    int zero_first = map != NULL || n <= DNOK_DIV_SHORT;
    int64_t e;
    unsigned p;

    for (e = 0; e < n; e++){
        Q[e] = (a_bcast ? A[0] : A[e]) / B0[e];
    }

    for (p = 1; p <= trc; p++){

        ndir_t Np = sshelp_ndir_order(k, (ord_t)p), i;
        ndir_t Na = (p <= ahi) ? sshelp_ndir_order(ma->nbases, (ord_t)p) : 0;
        uint64_t ba = (Na > 0) ? oarr_block_index(ma->nbases, (ord_t)p, 0) : 0;
        coeff_t* Qp = Q + (int64_t)oarr_block_index(k, (ord_t)p, 0) * sq;

        i = zero_first ? 0 : Na;
        dnok_zero_blocks(Qp + (int64_t)i * sq, sq, Np - i, n);

        for (i = 0; i < Na; i++){

            coeff_t* q = Qp + (int64_t)((map != NULL) ? map[ba + i] : i) * sq;
            const coeff_t* a = A + (int64_t)(ba + i) * sa;

            if (a_bcast ? (a[0] != 0.0) : ((nz != NULL) ? nz[ba + i] : !dnok_all_zero(a, (uint64_t)n))){

                for (e = 0; e < n; e++){
                    q[e] = (a_bcast ? a[0] : a[e]) / B0[e];
                }

            } else if (!zero_first){

                memset(q, 0, (size_t)n * sizeof(coeff_t));

            }

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Direct quotient Q = A / B, order by order (include/oti/full/dense/soa/kernels.h). The products only
// accumulate, so order p holds -A_p + sum_s B_s Q_{p-s} until the final scaling by -1 / B_0.
void oti_soa_div(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, int a_bcast, ord_t ahi,
                 const coeff_t* B, int64_t sb, const oti_basis_map_t* mb, ord_t bhi, coeff_t* Q,
                 int64_t sq, bases_t k, ord_t trc, int64_t n, const uint8_t* nz, dhelpl_t dhl){
    DN_ASSERT_NN(A); DN_ASSERT_NN(ma); DN_ASSERT_NN(B); DN_ASSERT_NN(mb); DN_ASSERT_NN(Q);

    const ndir_t* map_a = (ma->kind == OTI_META_BASES) ? ma->map : NULL;
    const ndir_t* map_b = (mb->kind == OTI_META_BASES) ? mb->map : NULL;
    oti_basis_map_t mq = {OTI_META_BASES, k, trc, NULL};
    int64_t tile = (sshelp_ndir_total(k, trc) < DNOK_DIV_BLOCKS) ? DNOK_DIV_TILE : DNOK_DIV_TILE_MAX;
    coeff_t inv[DNOK_DIV_TILE_MAX];
    int64_t e0, e, t;
    unsigned p, s;

    if (bhi == 0){

        dnok_div_real(A, sa, ma, a_bcast, ahi, B, Q, sq, k, trc, n, nz);

        return;

    }

    for (e0 = 0; e0 < n; e0 += t){

        const coeff_t* At = a_bcast ? A : A + e0;
        const coeff_t* Bt = B + e0;
        coeff_t* Q0 = Q + e0;

        t = (n - e0 < tile) ? (n - e0) : tile;

        for (e = 0; e < t; e++){
            Q0[e]  = (a_bcast ? At[0] : At[e]) / Bt[e];
            inv[e] = 1.0 / Bt[e];
        }

        for (p = 1; p <= trc; p++){

            ndir_t Np = sshelp_ndir_order(k, (ord_t)p), i;
            ndir_t Na = (p <= ahi) ? sshelp_ndir_order(ma->nbases, (ord_t)p) : 0;
            ndir_t Nb = (p <= bhi) ? sshelp_ndir_order(mb->nbases, (ord_t)p) : 0;
            uint64_t ba = (Na > 0) ? oarr_block_index(ma->nbases, (ord_t)p, 0) : 0;
            uint64_t bb = (Nb > 0) ? oarr_block_index(mb->nbases, (ord_t)p, 0) : 0;
            coeff_t* Qp = Q0 + (int64_t)oarr_block_index(k, (ord_t)p, 0) * sq;

            // -A_p, and zero in the directions A does not have.
            i = (map_a == NULL) ? Na : 0;
            dnok_zero_blocks(Qp + (int64_t)i * sq, sq, Np - i, t);

            for (i = 0; i < Na; i++){

                coeff_t* q = Qp + (int64_t)((map_a != NULL) ? map_a[ba + i] : i) * sq;
                const coeff_t* a = At + (int64_t)(ba + i) * sa;

                for (e = 0; e < t; e++){
                    q[e] = -(a_bcast ? a[0] : a[e]);
                }

            }

            // B_p Q_0, then the other terms of the sum.
            for (i = 0; i < Nb; i++){

                coeff_t* q = Qp + (int64_t)((map_b != NULL) ? map_b[bb + i] : i) * sq;
                const coeff_t* b = Bt + (int64_t)(bb + i) * sb;

                if ((nz != NULL) ? nz[bb + i] : !dnok_all_zero(b, (uint64_t)t)){

                    for (e = 0; e < t; e++){
                        q[e] += b[e] * Q0[e];
                    }

                }

            }

            for (s = 1; s < p && s <= bhi; s++){
                oti_soa_mul_acc(Bt, sb, mb, 0, (ord_t)s, (ord_t)s, Q0, sq, &mq, (ord_t)(p - s),
                                (ord_t)(p - s), Q0, sq, k, trc, t, nz, dhl);
            }

            // 0.0 - x instead of -x: a zero coefficient stays +0.0.
            for (i = 0; i < Np; i++){

                coeff_t* q = Qp + (int64_t)i * sq;

                for (e = 0; e < t; e++){
                    q[e] = 0.0 - q[e] * inv[e];
                }

            }

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oti_soa_block_nz(const coeff_t* X, int64_t sx, uint64_t n, uint64_t b0, uint64_t b1,
                      uint8_t* nz){
    DN_ASSERT_NN(X); DN_ASSERT_NN(nz);

    uint64_t b;

    for (b = 0; b < b0; b++){
        nz[b] = 0;
    }

    for (b = b0; b < b1; b++){
        nz[b] = (uint8_t)!dnok_all_zero(X + (int64_t)b * sx, n);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void dnok_block_nz(const coeff_t* X, int64_t sx, uint64_t n, uint64_t b0, uint64_t b1,
                          uint8_t* nz){

    oti_soa_block_nz(X, sx, n, b0, b1, nz);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Number of block pairs (i, j) dnok_mul_acc() visits per element: its cost model (oti_exec_plan()).
static double dnok_pair_count(bases_t ka, ord_t alo, ord_t ahi, bases_t kb, ord_t blo, ord_t bhi,
                              ord_t trc){

    double n = 0.0;
    unsigned p, q;

    for (p = alo; p <= ahi && p + blo <= trc; p++){

        double Np = (double)sshelp_ndir_order(ka, (ord_t)p);

        for (q = blo; q <= bhi && p + q <= trc; q++){
            n += Np * (double)sshelp_ndir_order(kb, (ord_t)q);
        }

    }

    return n;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Runs fn over the fixed DNOK_CHUNK_ELEMS-element chunks of m elements (contracts 5.3, 5.8; S27): in
// parallel, with the worker count of oti_exec_plan() for ns nanoseconds per element, when that is
// >= 2 and m reaches DNOK_OMP_MIN_ELEMS; serially otherwise (also inside an enclosing parallel
// region). Each chunk is a range of complete elements with all their blocks, and both paths run the
// same chunks, so results are bit-identical for every worker count.
static void dnok_for(uint64_t m, double ns, oti_chunk_fn fn, void* arg){

    int64_t nch = oti_exec_nchunks((int64_t)m, DNOK_CHUNK_ELEMS);

    if (m >= DNOK_OMP_MIN_ELEMS && nch >= 2){

        int32_t w = oti_exec_plan(NULL, (int64_t)m, DNOK_CHUNK_ELEMS, ns);

        if (w >= 2){

            oti_ctx run = *oti_ctx_default();

            run.exec.nthreads = w;
            (void)oti_parallel_for(&run, nch, fn, arg);

            return;

        }

    }

    (void)oti_serial_for(nch, fn, arg);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Arguments of dnok_mul_acc() for the chunks of dnok_mul_acc_all().
typedef struct {
    const coeff_t* A; ///< First operand blocks (or the broadcast scalar's coefficients).
    const coeff_t* B; ///< Second operand blocks.
    coeff_t*       R; ///< Result blocks.
    const uint8_t*  nz; ///< Whole-block nonzero flags: A (product) or as in oti_soa_div(), or NULL.
    uint64_t       m; ///< Block stride of A (unless broadcast), B and R, and number of elements.
    dhelpl_t     dhl; ///< Direction helper.
    bases_t       ka; ///< nact of A.
    bases_t       kb; ///< nact of B.
    bases_t        k; ///< nact of the result.
    int      a_bcast; ///< A is a scalar broadcast over the elements.
    ord_t   alo, ahi; ///< Orders of A.
    ord_t   blo, bhi; ///< Orders of B.
    ord_t        trc; ///< Result truncation order.
} dnok_mul_job_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnok_mul_chunk(void* arg, int64_t chunk, int32_t worker){

    const dnok_mul_job_t* j = (const dnok_mul_job_t*)arg;
    uint64_t e0 = (uint64_t)chunk * DNOK_CHUNK_ELEMS, e1 = e0 + DNOK_CHUNK_ELEMS;
    int64_t sm = (int64_t)j->m;

    (void)worker;

    if (e1 > j->m){
        e1 = j->m;
    }

    dnok_mul_acc(j->a_bcast ? j->A : j->A + e0, j->a_bcast ? 1 : sm, j->ka, j->a_bcast, j->alo, j->ahi,
                 j->B + e0, sm, j->kb, j->blo, j->bhi, j->R + e0, sm, j->k, j->trc, (int64_t)(e1 - e0),
                 j->nz, j->dhl);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// dnok_mul_acc() over all m elements, in the fixed element chunks of dnok_for(), with the whole-block
// zero predicate of A computed once (a stack table for up to DNOK_NZ_STACK blocks; if a larger table
// cannot be allocated, each chunk tests its own run, the 1.x multithreaded behaviour).
static void dnok_mul_acc_all(const coeff_t* A, bases_t ka, int a_bcast, ord_t alo, ord_t ahi,
                             const coeff_t* B, bases_t kb, ord_t blo, ord_t bhi, bases_t k,
                             ord_t trc, uint64_t m, coeff_t* R, dhelpl_t dhl){

    dnok_mul_job_t j;
    uint8_t nz_stack[DNOK_NZ_STACK], *nz = NULL;
    ord_t top = (ahi + blo <= trc) ? ahi : (ord_t)(trc - blo);
    uint64_t nb = 0;

    if (!a_bcast && m > 0 && alo + blo <= trc){

        nb = dnob_nblocks(ka, top);
        nz = (nb <= DNOK_NZ_STACK) ? nz_stack : (uint8_t*)malloc((size_t)nb);

        if (nz != NULL){
            dnok_block_nz(A, (int64_t)m, m, oarr_block_index(ka, alo, 0), nb, nz);
        }

    }

    j.A = A;   j.ka = ka;   j.a_bcast = a_bcast;   j.alo = alo;   j.ahi = ahi;   j.nz = nz;
    j.B = B;   j.kb = kb;   j.blo = blo;           j.bhi = bhi;
    j.k = k;   j.trc = trc; j.m = m;               j.R = R;       j.dhl = dhl;

    dnok_for(m, DNOK_NS_PAIR * dnok_pair_count(ka, alo, ahi, kb, blo, bhi, trc), dnok_mul_chunk, &j);

    if (nz != nz_stack){
        free(nz);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnok_div_chunk(void* arg, int64_t chunk, int32_t worker){

    const dnok_mul_job_t* j = (const dnok_mul_job_t*)arg;
    uint64_t e0 = (uint64_t)chunk * DNOK_CHUNK_ELEMS, e1 = e0 + DNOK_CHUNK_ELEMS;
    int64_t sm = (int64_t)j->m;
    oti_basis_map_t ma = {OTI_META_DENSE, j->ka, j->ahi, NULL};
    oti_basis_map_t mb = {OTI_META_DENSE, j->kb, j->bhi, NULL};

    (void)worker;

    if (e1 > j->m){
        e1 = j->m;
    }

    oti_soa_div(j->a_bcast ? j->A : j->A + e0, j->a_bcast ? 1 : sm, &ma, j->a_bcast, j->ahi, j->B + e0,
                sm, &mb, j->bhi, j->R + e0, sm, j->k, j->trc, (int64_t)(e1 - e0), j->nz, j->dhl);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// oti_soa_div() over all m elements for leading-prefix operands, chunked and planned as
// dnok_mul_acc_all(). Writes orders 0..trc of R; blocks above trc are left as they are.
static void dnok_div_all(const coeff_t* A, bases_t ka, int a_bcast, ord_t ahi, const coeff_t* B,
                         bases_t kb, ord_t bhi, bases_t k, ord_t trc, uint64_t m, coeff_t* R,
                         dhelpl_t dhl){

    dnok_mul_job_t j;
    uint8_t nz_stack[DNOK_NZ_STACK], *nz = NULL;
    ord_t top = (bhi < trc) ? bhi : trc;

    if (top > 0 || !a_bcast){

        uint64_t nb = (top > 0) ? dnob_nblocks(kb, top) : dnob_nblocks(ka, (ahi < trc) ? ahi : trc);

        nz = (nb <= DNOK_NZ_STACK) ? nz_stack : (uint8_t*)malloc((size_t)nb);

        if (nz != NULL){
            dnok_block_nz((top > 0) ? B : A, (int64_t)m, m, 1, nb, nz);
        }

    }

    j.A = A;   j.ka = ka;   j.a_bcast = a_bcast;   j.alo = 0;   j.ahi = ahi;   j.nz = nz;
    j.B = B;   j.kb = kb;   j.blo = 0;             j.bhi = top;
    j.k = k;   j.trc = trc; j.m = m;               j.R = R;     j.dhl = dhl;

    dnok_for(m, DNOK_NS_PAIR * dnok_pair_count(kb, 0, top, k, 0, trc, trc), dnok_div_chunk, &j);

    if (nz != nz_stack){
        free(nz);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
void oarr_kernel_mul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                         ord_t bhi, bases_t k, ord_t trc, uint64_t m, uint64_t e0, uint64_t e1,
                         coeff_t* R, dhelpl_t dhl){
    DN_ASSERT_NN(A); DN_ASSERT_NN(B); DN_ASSERT_NN(R);

    if (e1 <= e0){
        return;
    }

    dnok_mul_acc(A + e0, (int64_t)m, k, 0, alo, ahi, B + e0, (int64_t)m, k, blo, bhi, R + e0, (int64_t)m,
                 k, trc, (int64_t)(e1 - e0), NULL, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Size checks of a matrix block product: every dimension handed to oti_dgemm as an int, including the
// column count ncols * N_q(kb) of each order of B in [blo, bhi].
int oti_soa_matmul_fits(bases_t kb, ord_t blo, ord_t bhi, uint64_t nrows, uint64_t ninner,
                        uint64_t ncols){

    ord_t q;

    if (!oti_lapack_fits(nrows) || !oti_lapack_fits(ninner) || !oti_lapack_fits(ncols)){
        return DN_ERR_SIZE;
    }

    for (q = blo; q <= bhi; q++){

        ndir_t Nq = sshelp_ndir_order(kb, q);

        if (ncols != 0 && Nq > UINT64_MAX / ncols){
            return DN_ERR_SIZE;
        }

        if (!oti_lapack_fits(ncols * Nq)){
            return DN_ERR_SIZE;
        }

        // Stop before q wraps around at the top of ord_t.
        if (q == bhi){
            break;
        }

    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnok_matmul_fits(bases_t kb, ord_t blo, ord_t bhi, uint64_t nrows, uint64_t ninner,
                            uint64_t ncols){

    return oti_soa_matmul_fits(kb, blo, bhi, nrows, ninner, ncols);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Unified matrix block product with runtime active-set maps (include/oti/dense/soa/kernels.h).
int oti_soa_matmul_acc(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, ord_t alo, ord_t ahi,
                       const coeff_t* B, int64_t sb, const oti_basis_map_t* mb, ord_t blo, ord_t bhi,
                       bases_t k, ord_t trc, uint64_t nrows, uint64_t ninner, uint64_t ncols,
                       coeff_t alpha, coeff_t* R, int64_t sr, coeff_t* work, dhelpl_t dhl){
    DN_ASSERT_NN(A);
    DN_ASSERT_NN(ma);
    DN_ASSERT_NN(B);
    DN_ASSERT_NN(mb);
    DN_ASSERT_NN(R);

    bases_t ka = ma->nbases, kb = mb->nbases;
    const ndir_t* map_a = (ma->kind == OTI_META_BASES) ? ma->map : NULL;
    const ndir_t* map_b = (mb->kind == OTI_META_BASES) ? mb->map : NULL;
    ord_t p, q;
    ndir_t i, j, ui_idx, uj_idx, Np, Nq;
    uint64_t e, ma_sz = nrows * ninner, mr = nrows * ncols, bp, bq, bpq;
    const coeff_t *Ai, *Bq;
    coeff_t *Rd, *Wj;
    dnok_pairsrc_t src;
    bases_t ui[256], uj[256];
    int status;

    if (nrows == 0 || ncols == 0){
        return DN_OK;
    }

    status = oti_soa_matmul_fits(kb, blo, bhi, nrows, ninner, ncols);

    if (status != DN_OK){
        return status;
    }

    // The order-q blocks of B are read, and those of R written, as one F matrix of ncols * N_q
    // columns: their block strides must be the matrix sizes; A's blocks are column-major nrows x
    // ninner matrices at any stride from that size.
    if (sa < (int64_t)ma_sz || sb != (int64_t)(ninner * ncols) || sr != (int64_t)mr){
        return DN_ERR_ARGUMENT;
    }

    // An empty inner dimension adds nothing (dgemm would only scale by beta).
    if (ninner == 0){
        return DN_OK;
    }

    for (p = alo; p <= ahi && p + blo <= trc; p++){

        const ndir_t* mpa = (map_a != NULL && p > 0) ? map_a : NULL;

        Np = sshelp_ndir_order(ka, p);
        bp = oarr_block_index(ka, p, 0);

        for (q = blo; q <= bhi && p + q <= trc; q++){

            const ndir_t* mpb = (map_b != NULL && q > 0) ? map_b : NULL;

            Nq  = sshelp_ndir_order(kb, q);
            bq  = oarr_block_index(kb, q, 0);
            Bq  = B + (int64_t)bq * sb;
            bpq = oarr_block_index(k, (ord_t)(p + q), 0);

            if (Nq == 0 || Np == 0){
                continue;
            }

            src = dnok_pairsrc_init(k, p, q, dhl);
            dnok_tuple_reset(ui, p);

            for (i = 0; i < Np; i++){

                Ai = A + (int64_t)(bp + i) * sa;

                if (dnok_all_zero(Ai, ma_sz)){

                    if (src.fallback && mpa == NULL){
                        sshelp_next_dir(ui, p, k);
                    }

                    continue;

                }

                ui_idx = (mpa != NULL) ? mpa[bp + i] : i;

                if (p == 0 && mpb == NULL){

                    // Identity product index and contiguous B blocks in R: direct dgemm.
                    Rd = R + (int64_t)bpq * sr;
                    oti_dgemm('N', 'N', (int)nrows, (int)(ncols * Nq), (int)ninner, alpha, Ai,
                              (int)nrows, Bq, (int)ninner, 1.0, Rd, (int)nrows);

                } else if (p == 0){

                    // B is a non-prefix subset of U: multiply into scratch and scatter per block.
                    oti_dgemm('N', 'N', (int)nrows, (int)(ncols * Nq), (int)ninner, alpha, Ai,
                              (int)nrows, Bq, (int)ninner, 0.0, work, (int)nrows);

                    for (j = 0; j < Nq; j++){

                        Wj = work + j * mr;
                        Rd = R + (int64_t)(bpq + mpb[bq + j]) * sr;

                        for (e = 0; e < mr; e++){
                            Rd[e] += Wj[e];
                        }

                    }

                } else if (q == 0){

                    // Single real block of B: direct dgemm into union block ui_idx of order p.
                    Rd = R + (int64_t)(bpq + ui_idx) * sr;
                    oti_dgemm('N', 'N', (int)nrows, (int)ncols, (int)ninner, alpha, Ai,
                              (int)nrows, Bq, (int)ninner, 1.0, Rd, (int)nrows);

                } else {

                    // A_i x [B_0 ... B_{Nq-1}] into scratch, then scatter-add each block.
                    oti_dgemm('N', 'N', (int)nrows, (int)(ncols * Nq), (int)ninner, alpha, Ai,
                              (int)nrows, Bq, (int)ninner, 0.0, work, (int)nrows);

                    if (src.fallback && mpa != NULL){
                        sshelp_unrank(ui_idx, p, ui);
                    }

                    dnok_tuple_reset(uj, q);

                    for (j = 0; j < Nq; j++){

                        uj_idx = (mpb != NULL) ? mpb[bq + j] : j;

                        if (src.fallback && mpb != NULL){
                            sshelp_unrank(uj_idx, q, uj);
                        }

                        Wj = work + j * mr;
                        Rd = R + (int64_t)(bpq + dnok_pair_idx(&src, ui_idx, ui, uj_idx, uj)) * sr;

                        for (e = 0; e < mr; e++){
                            Rd[e] += Wj[e];
                        }

                        if (src.fallback && mpb == NULL){
                            sshelp_next_dir(uj, q, k);
                        }

                    }

                }

                if (src.fallback && mpa == NULL){
                    sshelp_next_dir(ui, p, k);
                }

            }

            dnok_pairsrc_free(&src);

        }

    }

    return DN_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int dnok_matmul_acc(const coeff_t* A, int64_t sa, bases_t ka, ord_t alo, ord_t ahi,
                           const coeff_t* B, int64_t sb, bases_t kb, ord_t blo, ord_t bhi, bases_t k,
                           ord_t trc, uint64_t nrows, uint64_t ninner, uint64_t ncols, coeff_t alpha,
                           coeff_t* R, int64_t sr, coeff_t* work, dhelpl_t dhl){

    oti_basis_map_t ma = {OTI_META_DENSE, ka, ahi, NULL};
    oti_basis_map_t mb = {OTI_META_DENSE, kb, bhi, NULL};

    return oti_soa_matmul_acc(A, sa, &ma, alo, ahi, B, sb, &mb, blo, bhi, k, trc, nrows, ninner, ncols,
                              alpha, R, sr, work, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarr_kernel_matmul_acc(const coeff_t* A, ord_t alo, ord_t ahi, const coeff_t* B, ord_t blo,
                           ord_t bhi, bases_t k, ord_t trc, uint64_t nrows, uint64_t ninner,
                           uint64_t ncols, coeff_t alpha, coeff_t* R, coeff_t* work,
                           dhelpl_t dhl){
    DN_ASSERT_NN(A); DN_ASSERT_NN(B); DN_ASSERT_NN(R);

    return dnok_matmul_acc(A, (int64_t)(nrows * ninner), k, alo, ahi, B, (int64_t)(ninner * ncols), k,
                           blo,
                           bhi, k, trc, nrows, ninner, ncols, alpha, R, (int64_t)(nrows * ncols), work,
                           dhl);

}
// -------------------------------------------------------------------------------------------------------
