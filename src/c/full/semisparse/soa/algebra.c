// Semi-sparse SoA arrays: elementwise algebra, functions, matrix products and transpose.
// Conventions in include/oti/semisparse/soa/algebra.h and soa/base.h. Uses the unified SoA block
// kernels (include/oti/dense/soa/kernels.h) with runtime OTI_META_BASES active-set maps, fixed-chunk
// execution via oti_parallel_for() / oti_serial_for(), and nd_iter for non-compact / mixed-layout
// views. Operands are never expanded to the union layout; only the small index buffers (union bases,
// position maps, packed direction maps) live in the thread workspace.


/// Elementwise kernels may run in parallel from this many elements (contracts S27).
#define OARRSS_OMP_MIN_ELEMS 4096

/// Fixed logical chunk of the elementwise kernels, in elements (contracts 5.3).
#define OARRSS_CHUNK_ELEMS OTI_EXEC_CHUNK_ELEMS

/// Estimated serial cost of one block pair per element (ns, one core), matching dense kernels.c.
#define OARRSS_NS_PAIR 0.15

/// Whole-block zero flags of up to this many blocks live on the stack (oarrss_mul_acc_all()).
#define OARRSS_NZ_STACK 512

/// Default tile length (elements) of the strided mul callback.
#define OARRSS_STRIDE_TILE ((int64_t)64)


// *******************************************************************************************************
// Overlap check between `res` and `x` (contracts 3.2): ND_SHARE_NONE, ND_SHARE_EXACT, or ND_SHARE_MAYBE.
static inline int oarrss_may_alias(const oarrss_t* res, const oarrss_t* x){

    if (res == NULL || x == NULL || oarrss_data(res) == NULL || oarrss_data(x) == NULL){
        return ND_SHARE_NONE;
    }

    if (res == x){
        return ND_SHARE_EXACT;
    }

    return nd_may_share_memory(&res->blocks, &x->blocks);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static inline int oarrss_res_aliases(const oarrss_t* res, const oarrss_t* x){

    return oarrss_may_alias(res, x) != ND_SHARE_NONE;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Call-local coefficient buffer (freed by the caller before it returns); sets *out = NULL for ncoef == 0.
static int oarrss_scratch_alloc(size_t ncoef, coeff_t** out){

    coeff_t* p_buf;

    *out = NULL;

    if (ncoef == 0){
        return OTI_OK;
    }

    if (ncoef > SIZE_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    p_buf = (coeff_t*)malloc(ncoef * sizeof(coeff_t));

    if (p_buf == NULL){
        return OTI_ERR_MEMORY;
    }

    *out = p_buf;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when `res` is non-NULL and writeable (ND_WRITEABLE).
static inline int oarrss_res_writeable_a(const oarrss_t* res){

    return res != NULL && (res->blocks.flags & ND_WRITEABLE);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Overflow-safe size_t product a * b * c. Returns 1 on success, 0 on overflow.
static inline int oarrss_checked_mul3(size_t a, size_t b, size_t c, size_t* out){

    if (b != 0 && a > SIZE_MAX / b){
        return 0;
    }

    a *= b;

    if (c != 0 && a > SIZE_MAX / c){
        return 0;
    }

    *out = a * c;

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Shapes `res` as a result over `nu` bases (`p_u`), truncation order `trc`, element shape S (S->layout),
// preserving its buffer, capacity, and any higher pre-reserved trc_order on a same-shape owning `res`.
static int oarrss_result_begin_s(oarrss_t* res, const bases_t* p_u, bases_t nu, ord_t trc,
                                 const oarrss_shape_t* S, coeff_t** out){

    ord_t eff_trc = trc;
    uint64_t m = 0;
    int st;

    st = oarrss_shape_size_s(S, &m);

    if (st != OTI_OK){
        return st;
    }

    if (oarr_owns(res) && oarrss_shape_is(res, S) && oarrss_trc_order(res) > trc){
        eff_trc = oarrss_trc_order(res);
    }

    st = oarrss_result_shape_s(res, p_u, nu, S, eff_trc, NULL);

    if (st != OTI_OK){
        return st;
    }

    if (eff_trc > trc && m > 0){

        uint64_t b0 = 1 + (uint64_t)sshelp_ndir_total(nu, trc);
        uint64_t b1 = 1 + (uint64_t)sshelp_ndir_total(nu, eff_trc);

        if (b1 > b0){
            memset(oarrss_data(res) + b0 * m, 0, (size_t)(b1 - b0) * (size_t)m * sizeof(coeff_t));
        }

    }

    *out = oarrss_data(res);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_result_begin_l(oarrss_t* res, const bases_t* p_u, bases_t nu, ord_t trc,
                                 uint64_t nrows, uint64_t ncols, int32_t layout, coeff_t** out){

    oarrss_shape_t S = oarrss_shape2(nrows, ncols, layout);

    return oarrss_result_begin_s(res, p_u, nu, trc, &S, out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_result_begin(oarrss_t* res, const bases_t* p_u, bases_t nu, ord_t trc,
                               uint64_t nrows, uint64_t ncols, coeff_t** out){

    return oarrss_result_begin_l(res, p_u, nu, trc, nrows, ncols, ND_LAYOUT_F, out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Marks `res` as holding a finished result computed in its own buffer by oarrss_result_begin*().
static void oarrss_result_end(oarrss_t* res, ord_t act){

    oarrss_set_act_order(res, act);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when the compact fast path applies for inputs sharing compact `layout` (F or C):
// same-shape owning destinations preserve `layout` when compatible; new/reshaped results keep it.
static inline int oarrss_res_compact_ok(const oarrss_t* res, int32_t layout,
                                        const oarrss_shape_t* S){

    if (layout == OARRSS_LAYOUT_NONE){
        return 0;
    }

    if (oarrss_is_any_view(res)){
        return oarrss_block_layout_ok(res, layout);
    }

    if (oarr_owns(res) && oarrss_shape_is(res, S)){
        return oarrss_block_layout_ok(res, layout);
    }

    return 1;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Builds an n-D element-only ndarr_t view over `a`'s element shape S and strides (for nd_iter).
static void oarrss_elem_desc(const oarrss_t* a, int wr, ndarr_t* out){

    int32_t d, sdim = oarrss_ndim(a);

    nd_init_empty(out);
    out->data  = a->blocks.data;
    out->dtype = OTI_F64;
    out->buf   = a->blocks.buf;
    out->ndim  = sdim;

    for (d = 0; d < sdim; d++){
        out->shape[d]   = a->blocks.shape[1 + d];
        out->strides[d] = a->blocks.strides[1 + d];
    }

    out->flags = wr ? (a->blocks.flags & ND_WRITEABLE) : 0;
    nd_update_flags(out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Builds an n-D element-only F-order descriptor over a freshly allocated flat buffer `ptr` of shape S.
static void oarrss_elem_desc_buf(coeff_t* ptr, const oarrss_shape_t* S, ndarr_t* out){

    int64_t st = 1;
    int32_t e, d;

    nd_init_empty(out);
    out->data  = (void*)ptr;
    out->dtype = OTI_F64;
    out->ndim  = S->sdim;

    for (e = 0; e < S->sdim; e++){
        d = (S->layout == ND_LAYOUT_C) ? S->sdim - 1 - e : e;
        out->shape[d]   = (int64_t)S->ext[d];
        out->strides[d] = st;
        st *= (int64_t)S->ext[d];
    }

    out->flags = ND_WRITEABLE;
    nd_update_flags(out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Copies a compact (F or C) buffer of (nblocks, *S) into a possibly strided destination `res`.
static void oarrss_scatter_compact_to(const coeff_t* src, int32_t layout, bases_t k, ord_t trc,
                                      const oarrss_shape_t* S, oarrss_t* res){

    uint64_t nblocks = 1 + (uint64_t)sshelp_ndir_total(k, trc);

    oarrss_write_compact_to_arr_s(src, layout, nblocks, S, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Packed basis-map helpers for the unified SoA kernels (include/oti/dense/soa/kernels.h).
static int oarrss_basis_map_len(bases_t k_src, ord_t top, size_t* out){

    *out = 0;

    if (k_src == 0 || top == 0){
        return OTI_OK;
    }

    return oti_soa_basis_map_size(k_src, top, out);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_basis_map_build(const bases_t* pos, bases_t k_src, bases_t ku, ord_t top,
                                  ndir_t* dst, oti_basis_map_t* out){

    int st;

    out->kind   = OTI_META_BASES;
    out->nbases = k_src;
    out->top    = top;
    out->map    = NULL;

    if (k_src == 0 || top == 0 || sshelp_is_leading(pos, k_src)){
        return OTI_OK;
    }

    st = oti_soa_fill_basis_map(pos, k_src, ku, top, dst);

    if (st != OTI_OK){
        return st;
    }

    out->map = dst;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Packs a semi-sparse scalar into a contiguous coefficient array covering orders 0..top (caller frees
// *out if it is not `stack`).
static int oarrss_scalar_pack(const ssotinum_t* num, ord_t top, coeff_t* stack, size_t nstack,
                              coeff_t** out){

    ndir_t nimag = 0;
    size_t len;
    coeff_t* p_c = stack;
    int st;

    if (num->nbases > 0 && top > 0){

        st = ssoti_nimag_checked(num->nbases, top, &nimag);

        if (st != OTI_OK){
            return st;
        }

    }

    len = 1 + (size_t)nimag;

    if (len > nstack){

        st = oarrss_scratch_alloc(len, &p_c);

        if (st != OTI_OK){
            return st;
        }

    }

    p_c[0] = num->re;

    if (nimag > 0){
        memcpy(p_c + 1, num->p_im, (size_t)nimag * sizeof(coeff_t));
    }

    *out = p_c;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Fixed-chunk parallel driver matching dnok_for() in src/c/dense/soa/kernels.c: runs identical
// OARRSS_CHUNK_ELEMS chunks in serial or parallel so results do not depend on worker count.
static void oarrss_for(uint64_t m, double ns, oti_chunk_fn fn, void* arg){

    int64_t nch = oti_exec_nchunks((int64_t)m, OARRSS_CHUNK_ELEMS);

    if (m >= OARRSS_OMP_MIN_ELEMS && nch >= 2){

        int32_t w = oti_exec_plan(NULL, (int64_t)m, OARRSS_CHUNK_ELEMS, ns);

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
// Number of block pairs (i, j) oti_soa_mul_acc() visits per element (cost model of oti_exec_plan()).
static double oarrss_pair_count(bases_t ka, ord_t alo, ord_t ahi, bases_t kb, ord_t blo, ord_t bhi,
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
// Arguments of oti_soa_mul_acc() for the fixed element chunks of oarrss_mul_acc_all().
typedef struct {
    const coeff_t*          A;
    const coeff_t*          B;
    coeff_t*                R;
    const uint8_t*         nz; ///< Nonzero blocks of A (product), or as in oti_soa_div(), or NULL.
    const oti_basis_map_t* ma;
    const oti_basis_map_t* mb;
    uint64_t                m;
    dhelpl_t              dhl;
    bases_t                 k;
    int               a_bcast;
    ord_t            alo, ahi;
    ord_t            blo, bhi;
    ord_t                 trc;
} oarrss_mul_job_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_mul_chunk(void* arg, int64_t chunk, int32_t worker){

    const oarrss_mul_job_t* j = (const oarrss_mul_job_t*)arg;
    uint64_t e0 = (uint64_t)chunk * OARRSS_CHUNK_ELEMS, e1 = e0 + OARRSS_CHUNK_ELEMS;
    int64_t sm = (int64_t)j->m;

    (void)worker;

    if (e1 > j->m){
        e1 = j->m;
    }

    oti_soa_mul_acc(j->a_bcast ? j->A : j->A + e0, j->a_bcast ? 1 : sm, j->ma, j->a_bcast,
                    j->alo, j->ahi, j->B + e0, sm, j->mb, j->blo, j->bhi, j->R + e0, sm,
                    j->k, j->trc, (int64_t)(e1 - e0), j->nz, j->dhl);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_div_chunk(void* arg, int64_t chunk, int32_t worker){

    const oarrss_mul_job_t* j = (const oarrss_mul_job_t*)arg;
    uint64_t e0 = (uint64_t)chunk * OARRSS_CHUNK_ELEMS, e1 = e0 + OARRSS_CHUNK_ELEMS;
    int64_t sm = (int64_t)j->m;

    (void)worker;

    if (e1 > j->m){
        e1 = j->m;
    }

    oti_soa_div(j->a_bcast ? j->A : j->A + e0, j->a_bcast ? 1 : sm, j->ma, j->a_bcast, j->ahi,
                j->B + e0, sm, j->mb, j->bhi, j->R + e0, sm, j->k, j->trc, (int64_t)(e1 - e0),
                j->nz, j->dhl);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Unified oti_soa_mul_acc() over all m elements in fixed chunks with whole-block zero flags on A.
static void oarrss_mul_acc_all(const coeff_t* A, const oti_basis_map_t* ma, int a_bcast,
                               ord_t alo, ord_t ahi, const coeff_t* B, const oti_basis_map_t* mb,
                               ord_t blo, ord_t bhi, bases_t k, ord_t trc, uint64_t m, coeff_t* R,
                               dhelpl_t dhl){

    oarrss_mul_job_t j;
    uint8_t nz_stack[OARRSS_NZ_STACK], *nz = NULL;
    ord_t top = (ahi + blo <= trc) ? ahi : (ord_t)(trc - blo);
    uint64_t nb = 0;

    if (!a_bcast && m > 0 && alo + blo <= trc){

        ndir_t nimag = 0;

        if (sshelp_ndir_total_checked(ma->nbases, top, &nimag) == SSHELP_OK){

            nb = 1 + (uint64_t)nimag;
            nz = (nb <= OARRSS_NZ_STACK) ? nz_stack : (uint8_t*)malloc((size_t)nb);

            if (nz != NULL){
                oti_soa_block_nz(A, (int64_t)m, m, oarrss_block_index(ma->nbases, alo, 0), nb, nz);
            }

        }

    }

    j.A = A;   j.ma = ma; j.a_bcast = a_bcast; j.alo = alo; j.ahi = ahi; j.nz = nz;
    j.B = B;   j.mb = mb; j.blo = blo;         j.bhi = bhi;
    j.k = k;   j.trc = trc; j.m = m;           j.R = R;     j.dhl = dhl;

    oarrss_for(m, OARRSS_NS_PAIR * oarrss_pair_count(ma->nbases, alo, ahi, mb->nbases, blo, bhi, trc),
               oarrss_mul_chunk, &j);

    if (nz != nz_stack){
        free(nz);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// oti_soa_div() over all m elements in the same fixed chunks, with the zero-block flags it takes.
static void oarrss_div_all(const coeff_t* A, const oti_basis_map_t* ma, int a_bcast, ord_t ahi,
                           const coeff_t* B, const oti_basis_map_t* mb, ord_t bhi, bases_t k, ord_t trc,
                           uint64_t m, coeff_t* R, dhelpl_t dhl){

    oarrss_mul_job_t j;
    uint8_t nz_stack[OARRSS_NZ_STACK], *nz = NULL;

    if (bhi > 0 || !a_bcast){

        uint64_t nb = 1 + (uint64_t)((bhi > 0) ? sshelp_ndir_total(mb->nbases, bhi)
                                               : sshelp_ndir_total(ma->nbases, ahi));

        nz = (nb <= OARRSS_NZ_STACK) ? nz_stack : (uint8_t*)malloc((size_t)nb);

        if (nz != NULL){
            oti_soa_block_nz((bhi > 0) ? B : A, (int64_t)m, m, 1, nb, nz);
        }

    }

    j.A = A;   j.ma = ma; j.a_bcast = a_bcast; j.alo = 0; j.ahi = ahi; j.nz = nz;
    j.B = B;   j.mb = mb; j.blo = 0;           j.bhi = bhi;
    j.k = k;   j.trc = trc; j.m = m;           j.R = R;   j.dhl = dhl;

    oarrss_for(m, OARRSS_NS_PAIR * oarrss_pair_count(mb->nbases, 0, bhi, k, 0, trc, trc),
               oarrss_div_chunk, &j);

    if (nz != nz_stack){
        free(nz);
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// R = sa * A + sb * B over union (k, trc) for a contiguous run of `n` elements (stride `es` inside each
// block, 1 on the compact path). Zero operand expansion: non-prefix operands scatter through ma->map /
// mb->map. When both maps are non-NULL the caller guarantees R does not alias A or B.
static void oarrss_axpby_run(coeff_t sa, const coeff_t* A, int64_t ba, int64_t ea,
                             const oti_basis_map_t* ma, int a_bcast,
                             coeff_t sb, const coeff_t* B, int64_t bb, int64_t eb,
                             const oti_basis_map_t* mb, bases_t k, ord_t trc,
                             coeff_t* R, int64_t br, int64_t er, int64_t n){

    bases_t ka = ma->nbases, kb = mb->nbases;
    ord_t atop = ma->top, btop = mb->top, p;
    const ndir_t* map_a = ma->map;
    const ndir_t* map_b = mb->map;
    int64_t x;

    if (n <= 0){
        return;
    }

    for (p = 0; p <= trc; p++){

        ndir_t Nr = (p == 0) ? 1 : sshelp_ndir_order(k, p);
        ndir_t Na = (p == 0) ? 1 : ((p <= atop && ka > 0) ? sshelp_ndir_order(ka, p) : 0);
        ndir_t Nb = (p == 0) ? 1 : ((p <= btop && kb > 0) ? sshelp_ndir_order(kb, p) : 0);
        int64_t r0 = (int64_t)oarrss_block_index(k, p, 0);
        int64_t a0 = (Na > 0) ? (int64_t)oarrss_block_index(ka, p, 0) : 0;
        int64_t b0 = (Nb > 0) ? (int64_t)oarrss_block_index(kb, p, 0) : 0;
        ndir_t i, j;

        if (p == 0){

            if (a_bcast){

                coeff_t av = sa * A[0];

                for (x = 0; x < n; x++){
                    R[x * er] = av + sb * B[x * eb];
                }

            } else {

                for (x = 0; x < n; x++){
                    R[x * er] = sa * A[x * ea] + sb * B[x * eb];
                }

            }

            continue;

        }

        if (map_a == NULL && map_b == NULL){

            ndir_t Nn = (Na < Nb) ? Na : Nb, Nx = (Na > Nb) ? Na : Nb;

            for (i = 0; i < Nr; i++){

                coeff_t* Ri = R + (r0 + (int64_t)i) * br;
                const coeff_t* Ai = (i < Na) ? A + (a0 + (int64_t)i) * ba : NULL;
                const coeff_t* Bi = (i < Nb) ? B + (b0 + (int64_t)i) * bb : NULL;

                if (i < Nn){

                    if (a_bcast){

                        coeff_t av = sa * Ai[0];

                        for (x = 0; x < n; x++){
                            Ri[x * er] = av + sb * Bi[x * eb];
                        }

                    } else {

                        for (x = 0; x < n; x++){
                            Ri[x * er] = sa * Ai[x * ea] + sb * Bi[x * eb];
                        }

                    }

                } else if (i < Nx && i < Na){

                    if (a_bcast){

                        coeff_t av = sa * Ai[0];

                        for (x = 0; x < n; x++){
                            Ri[x * er] = av;
                        }

                    } else {

                        for (x = 0; x < n; x++){
                            Ri[x * er] = sa * Ai[x * ea];
                        }

                    }

                } else if (i < Nx){

                    for (x = 0; x < n; x++){
                        Ri[x * er] = sb * Bi[x * eb];
                    }

                } else {

                    for (x = 0; x < n; x++){
                        Ri[x * er] = 0.0;
                    }

                }

            }

        } else if (map_a == NULL){

            // Write/scale A first so R == A stays alias-safe, then scatter-add B.
            for (i = 0; i < Na; i++){

                coeff_t* Ri = R + (r0 + (int64_t)i) * br;

                if (a_bcast){

                    coeff_t av = sa * A[a0 + (int64_t)i];

                    for (x = 0; x < n; x++){
                        Ri[x * er] = av;
                    }

                } else {

                    const coeff_t* Ai = A + (a0 + (int64_t)i) * ba;

                    for (x = 0; x < n; x++){
                        Ri[x * er] = sa * Ai[x * ea];
                    }

                }

            }

            for (i = Na; i < Nr; i++){

                coeff_t* Ri = R + (r0 + (int64_t)i) * br;

                for (x = 0; x < n; x++){
                    Ri[x * er] = 0.0;
                }

            }

            for (j = 0; j < Nb; j++){

                coeff_t* Rj = R + (r0 + (int64_t)map_b[b0 + (int64_t)j]) * br;
                const coeff_t* Bj = B + (b0 + (int64_t)j) * bb;

                for (x = 0; x < n; x++){
                    Rj[x * er] += sb * Bj[x * eb];
                }

            }

        } else if (map_b == NULL){

            // Write/scale B first so R == B stays alias-safe, then scatter-add A.
            for (j = 0; j < Nb; j++){

                coeff_t* Rj = R + (r0 + (int64_t)j) * br;
                const coeff_t* Bj = B + (b0 + (int64_t)j) * bb;

                for (x = 0; x < n; x++){
                    Rj[x * er] = sb * Bj[x * eb];
                }

            }

            for (j = Nb; j < Nr; j++){

                coeff_t* Rj = R + (r0 + (int64_t)j) * br;

                for (x = 0; x < n; x++){
                    Rj[x * er] = 0.0;
                }

            }

            for (i = 0; i < Na; i++){

                coeff_t* Ri = R + (r0 + (int64_t)map_a[a0 + (int64_t)i]) * br;

                if (a_bcast){

                    coeff_t av = sa * A[a0 + (int64_t)i];

                    for (x = 0; x < n; x++){
                        Ri[x * er] += av;
                    }

                } else {

                    const coeff_t* Ai = A + (a0 + (int64_t)i) * ba;

                    for (x = 0; x < n; x++){
                        Ri[x * er] += sa * Ai[x * ea];
                    }

                }

            }

        } else {

            // Both operands remapped (caller ensures R does not alias A or B).
            for (i = 0; i < Nr; i++){

                coeff_t* Ri = R + (r0 + (int64_t)i) * br;

                for (x = 0; x < n; x++){
                    Ri[x * er] = 0.0;
                }

            }

            for (i = 0; i < Na; i++){

                coeff_t* Ri = R + (r0 + (int64_t)map_a[a0 + (int64_t)i]) * br;

                if (a_bcast){

                    coeff_t av = sa * A[a0 + (int64_t)i];

                    for (x = 0; x < n; x++){
                        Ri[x * er] = av;
                    }

                } else {

                    const coeff_t* Ai = A + (a0 + (int64_t)i) * ba;

                    for (x = 0; x < n; x++){
                        Ri[x * er] = sa * Ai[x * ea];
                    }

                }

            }

            for (j = 0; j < Nb; j++){

                coeff_t* Rj = R + (r0 + (int64_t)map_b[b0 + (int64_t)j]) * br;
                const coeff_t* Bj = B + (b0 + (int64_t)j) * bb;

                for (x = 0; x < n; x++){
                    Rj[x * er] += sb * Bj[x * eb];
                }

            }

        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// nd_iter callback for strided / mixed-layout linear combinations.
typedef struct {
    const coeff_t*          p_a;
    const oti_basis_map_t*   ma;
    const oti_basis_map_t*   mb;
    coeff_t              sa, sb;
    int64_t          ba, bb, br;
    bases_t                   k;
    ord_t                   trc;
    int                 a_bcast;
} oarrss_axpby_strided_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_axpby_strided_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    const oarrss_axpby_strided_t* j = (const oarrss_axpby_strided_t*)arg;
    int64_t ss = (int64_t)sizeof(coeff_t);

    if (j->a_bcast){

        oarrss_axpby_run(j->sa, j->p_a, 1, 0, j->ma, 1,
                         j->sb, (const coeff_t*)ptrs[0], j->bb, bstrides[0] / ss, j->mb,
                         j->k, j->trc, (coeff_t*)ptrs[1], j->br, bstrides[1] / ss, n);

    } else {

        oarrss_axpby_run(j->sa, (const coeff_t*)ptrs[0], j->ba, bstrides[0] / ss, j->ma, 0,
                         j->sb, (const coeff_t*)ptrs[1], j->bb, bstrides[1] / ss, j->mb,
                         j->k, j->trc, (coeff_t*)ptrs[2], j->br, bstrides[2] / ss, n);

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when `res` can receive an in-place axpby overwriting `x` safely (exact alias, same shape,
// same layout over the union, leading prefix, matching compact layout).
static inline int oarrss_axpby_alias_ok(const oarrss_t* res, const oarrss_t* x,
                                        const oti_basis_map_t* mx, bases_t nu, ord_t trc,
                                        const oarrss_shape_t* S, int32_t layout){

    int sh = oarrss_may_alias(res, x);

    if (sh == ND_SHARE_NONE){
        return 1;
    }

    return sh == ND_SHARE_EXACT && mx->map == NULL && mx->nbases == nu
           && oarrss_trc_order(x) >= trc && oarrss_nbases(res) == nu
           && oarrss_trc_order(res) == trc
           && oarrss_shape_is(res, S) && oarrss_shape_is(x, S)
           && (layout != OARRSS_LAYOUT_NONE) && oarrss_block_layout_ok(res, layout);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// True when two arrays share identical active bases and canonical owning F-compact layout.
static inline int oarrss_same_bases_canon(const oarrss_t* a, const oarrss_t* b){

    bases_t ka;

    if ((a->flags & (OARR_CANON | OARR_VIEW)) != OARR_CANON
        || (b->flags & (OARR_CANON | OARR_VIEW)) != OARR_CANON){
        return 0;
    }

    ka = oarrss_nbases(a);

    if (ka != oarrss_nbases(b)){
        return 0;
    }

    return ka == 0 || memcmp(oarrss_bases(a), oarrss_bases(b), (size_t)ka * sizeof(bases_t)) == 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Shared driver for OO and oO linear combinations (res = sa * A + sb * B), full n-D + broadcasting.
static int oarrss_axpby_driver(coeff_t sa, const ssotinum_t* num, const oarrss_t* a,
                               coeff_t sb, const oarrss_t* b, oarrss_t* res){

    sshelp_ws_t* ws = ssoti_ws();
    int a_bcast = (num != NULL);
    bases_t ka, kb;
    ord_t ta, tb, aa, ab;
    uint64_t sz = 0, nblocks = 0;
    oarrss_shape_t S;
    size_t nb, len_a = 0, len_b = 0, needR = 0;
    bases_t *p_u = NULL, *pos_a = NULL, *pos_b = NULL, nu;
    ord_t trc, atop, btop, act;
    ndir_t nimag = 0;
    oti_basis_map_t ma = {OTI_META_BASES, 0, 0, NULL};
    oti_basis_map_t mb = {OTI_META_BASES, 0, 0, NULL};
    coeff_t c_stack[128], *p_c = c_stack, *p_r = NULL, *p_tmp = NULL;
    int32_t layout;
    int direct, fast, same_shape, same_canon, st = OTI_OK;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (b == NULL || (!a_bcast && a == NULL)
        || (!a_bcast && oarrss_check_kind(a) != OTI_OK)
        || oarrss_check_kind(b) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_axpby_driver(sa, num, a, sb, b, &local);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    ka = a_bcast ? num->nbases : oarrss_nbases(a);
    kb = oarrss_nbases(b);
    ta = a_bcast ? num->trc_order : oarrss_trc_order(a);
    tb = oarrss_trc_order(b);
    aa = a_bcast ? num->act_order : oarrss_act_order(a);
    ab = oarrss_act_order(b);
    nb = (size_t)ka + kb;

    if (a_bcast){
        S = oarrss_shape_of(b);
        same_shape = 1;
    } else {
        const oarrss_t* ops_s[2] = {a, b};
        st = oarrss_bcast_shape(2, ops_s, &S);
        if (st != OTI_OK){
            return st;
        }
        same_shape = oarrss_same_shape(a, b);
    }

    trc    = (ta > tb) ? ta : tb;
    atop   = (aa < ta) ? aa : ta;
    btop   = (ab < tb) ? ab : tb;
    act    = (aa > ab) ? aa : ab;
    ma.nbases = ka;  ma.top = atop;
    mb.nbases = kb;  mb.top = btop;

    same_canon = !a_bcast && same_shape && oarrss_same_bases_canon(a, b);

    if (same_canon){

        nu     = ka;
        p_u    = (bases_t*)oarrss_bases(a);
        layout = ND_LAYOUT_F;
        st     = oarrss_layout_size(nu, trc, &S, 0, &nblocks, &sz, &needR);

        if (st != OTI_OK){
            return st;
        }

    } else {

        st = oarrss_basis_map_len(ka, atop, &len_a);

        if (st == OTI_OK){
            st = oarrss_basis_map_len(kb, btop, &len_b);
        }

        if (st != OTI_OK){
            return st;
        }

        if (len_a > SIZE_MAX - len_b){
            return OTI_ERR_MEMORY;
        }

        st = ssoti_ws_need(ws, 0, len_a + len_b, 2 * nb + 1);

        if (st != OTI_OK){
            return st;
        }

        p_u   = ws->p_bases;
        pos_a = ws->p_bases + nb;
        pos_b = pos_a + ka;

        nu = sshelp_union_bases(a_bcast ? num->p_bases : oarrss_bases(a), ka,
                                oarrss_bases(b), kb, p_u, pos_a, pos_b);
        st = oarrss_layout_size(nu, trc, &S, 0, &nblocks, &sz, &needR);

        if (st == OTI_OK){
            st = oarrss_basis_map_build(pos_a, ka, nu, atop, ws->p_map, &ma);
        }

        if (st == OTI_OK){
            st = oarrss_basis_map_build(pos_b, kb, nu, btop, ws->p_map + len_a, &mb);
        }

        if (st != OTI_OK){
            return st;
        }

        layout = same_shape
                 ? (a_bcast ? oarrss_compact_layout(b) : oarrss_shared_layout(a, b))
                 : OARRSS_LAYOUT_NONE;

    }

    (void)nimag;

    if (a_bcast){

        st = oarrss_scalar_pack(num, atop, c_stack, 128, &p_c);

        if (st != OTI_OK){
            return st;
        }

    }

    S.layout = (layout == ND_LAYOUT_C) ? ND_LAYOUT_C : ND_LAYOUT_F;
    direct   = (a_bcast || oarrss_axpby_alias_ok(res, a, &ma, nu, trc, &S, layout))
               && oarrss_axpby_alias_ok(res, b, &mb, nu, trc, &S, layout);
    fast     = same_shape && oarrss_res_compact_ok(res, layout, &S);

    if (direct && fast){

        if (same_canon && (res->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON
            && oarrss_shape_is(res, &S)
            && oarrss_nbases(res) == nu && oarrss_trc_order(res) == trc
            && (nu == 0 || memcmp(oarrss_bases(res), p_u, (size_t)nu * sizeof(bases_t)) == 0)){
            p_r = oarrss_data(res);
        } else {
            st = oarrss_result_begin_s(res, p_u, nu, trc, &S, &p_r);
        }

    } else if (!direct){

        st  = oarrss_scratch_alloc(needR, &p_tmp);
        p_r = p_tmp;

    } else {

        S.layout = ND_LAYOUT_F;
        st = oarrss_result_begin_s(res, p_u, nu, trc, &S, &p_r);

    }

    if (st != OTI_OK){
        goto cleanup;
    }

    if (sz > 0){

        if (fast){

            oarrss_axpby_run(sa, a_bcast ? p_c : oarrss_data(a), a_bcast ? 1 : (int64_t)sz,
                             a_bcast ? 0 : 1, &ma, a_bcast,
                             sb, oarrss_data(b), (int64_t)sz, 1, &mb,
                             nu, trc, p_r, (int64_t)sz, 1, (int64_t)sz);

        } else {

            ndarr_t da, db, dr;
            const ndarr_t* ops[3];
            int32_t flags[3];
            nd_iter_t it;
            oarrss_axpby_strided_t job;
            int32_t nop = a_bcast ? 2 : 3;

            if (direct){
                oarrss_elem_desc(res, 1, &dr);
            } else {
                oarrss_elem_desc_buf(p_r, &S, &dr);
            }

            oarrss_elem_desc(b, 0, &db);

            if (a_bcast){

                ops[0] = &db;  flags[0] = ND_ITER_IN;
                ops[1] = &dr;  flags[1] = ND_ITER_OUT;

            } else {

                oarrss_elem_desc(a, 0, &da);
                ops[0] = &da;  flags[0] = ND_ITER_IN;
                ops[1] = &db;  flags[1] = ND_ITER_IN;
                ops[2] = &dr;  flags[2] = ND_ITER_OUT;

            }

            st = nd_iter_init(&it, nop, ops, flags, ND_ITER_ORDER_K);

            if (st != OTI_OK){
                goto cleanup;
            }

            job.p_a     = a_bcast ? p_c : NULL;
            job.ma      = &ma;
            job.mb      = &mb;
            job.sa      = sa;
            job.sb      = sb;
            job.ba      = a_bcast ? 1 : oarrss_bstride(a);
            job.bb      = oarrss_bstride(b);
            job.br      = direct ? oarrss_bstride(res) : (int64_t)sz;
            job.k       = nu;
            job.trc     = trc;
            job.a_bcast = a_bcast;

            st = nd_iter_run(&it, 0, it.size, oarrss_axpby_strided_cb, &job);

            if (st != OTI_OK){
                goto cleanup;
            }

        }

    }

    if (!direct){

        coeff_t* p_dst = NULL;

        st = oarrss_result_begin_s(res, p_u, nu, trc, &S, &p_dst);

        if (st == OTI_OK && needR > 0){
            memcpy(p_dst, p_tmp, needR * sizeof(coeff_t));
        }

        if (st != OTI_OK){
            goto cleanup;
        }

    }

    oarrss_result_end(res, act);

cleanup:

    if (a_bcast && p_c != c_stack){
        free(p_c);
    }

    free(p_tmp);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// nd_iter callback for strided / mixed-layout elementwise product or quotient (64-element tiles).
typedef struct {
    const coeff_t*          p_a;
    const oti_basis_map_t*   ma;
    const oti_basis_map_t*   mb;
    const uint8_t*           nz; ///< Nonzero blocks of A (product), or as in oti_soa_div(), or NULL.
    int64_t          ba, bb, br;
    uint64_t    nba, nbb, nbr;
    bases_t                   k;
    ord_t        atop, btop, trc;
    int            a_bcast, div;
    dhelpl_t                dhl;
    coeff_t*                 ta;
    coeff_t*                 tb;
    coeff_t*                 tr;
} oarrss_mul_strided_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_mul_strided_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    const oarrss_mul_strided_t* j = (const oarrss_mul_strided_t*)arg;
    int64_t ss = (int64_t)sizeof(coeff_t), off = 0, step, e;
    int64_t ea = j->a_bcast ? 0 : bstrides[0] / ss;
    int64_t eb = j->a_bcast ? bstrides[0] / ss : bstrides[1] / ss;
    int64_t er = j->a_bcast ? bstrides[1] / ss : bstrides[2] / ss;
    const coeff_t* src_a = j->a_bcast ? j->p_a : (const coeff_t*)ptrs[0];
    const coeff_t* src_b = j->a_bcast ? (const coeff_t*)ptrs[0] : (const coeff_t*)ptrs[1];
    coeff_t* dst_r = j->a_bcast ? (coeff_t*)ptrs[1] : (coeff_t*)ptrs[2];
    uint64_t b;

    while (off < n){

        step = n - off;

        if (step > OARRSS_STRIDE_TILE){
            step = OARRSS_STRIDE_TILE;
        }

        if (!j->a_bcast){

            for (b = 0; b < j->nba; b++){

                const coeff_t* pa = src_a + (int64_t)b * j->ba + off * ea;
                coeff_t* pt = j->ta + (int64_t)b * step;

                for (e = 0; e < step; e++){
                    pt[e] = pa[e * ea];
                }

            }

        }

        for (b = 0; b < j->nbb; b++){

            const coeff_t* pb = src_b + (int64_t)b * j->bb + off * eb;
            coeff_t* pt = j->tb + (int64_t)b * step;

            for (e = 0; e < step; e++){
                pt[e] = pb[e * eb];
            }

        }

        if (j->div){

            oti_soa_div(j->a_bcast ? j->p_a : j->ta, j->a_bcast ? 1 : step, j->ma, j->a_bcast,
                        j->atop, j->tb, step, j->mb, j->btop, j->tr, step, j->k, j->trc, step,
                        j->nz, j->dhl);

        } else {

            memset(j->tr, 0, (size_t)j->nbr * (size_t)step * sizeof(coeff_t));
            oti_soa_mul_acc(j->a_bcast ? j->p_a : j->ta, j->a_bcast ? 1 : step, j->ma, j->a_bcast,
                            0, j->atop, j->tb, step, j->mb, 0, j->btop,
                            j->tr, step, j->k, j->trc, step, j->nz, j->dhl);

        }

        for (b = 0; b < j->nbr; b++){

            const coeff_t* pt = j->tr + (int64_t)b * step;
            coeff_t* pr = dst_r + (int64_t)b * j->br + off * er;

            for (e = 0; e < step; e++){
                pr[e * er] = pt[e];
            }

        }

        off += step;

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_nz_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    const coeff_t* p = (const coeff_t*)ptrs[0];
    int64_t step = bstrides[0] / (int64_t)sizeof(coeff_t), i;

    (void)arg;

    for (i = 0; i < n; i++){
        if (p[i * step] != 0.0){
            return 1;
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Whole-array nonzero flags over blocks 0..nb-1 of an arbitrary-rank strided / broadcast array.
static void oarrss_block_nz_strided(const oarrss_t* a, uint64_t nb, uint8_t* nz){

    ndarr_t da;
    const ndarr_t* ops[1];
    int32_t flags[1] = {ND_ITER_IN};
    nd_iter_t it;
    int64_t sb = a->blocks.strides[0];
    const coeff_t* ad = oarrss_data(a);
    uint64_t b;

    if (nb == 0){
        return;
    }

    if (oarrss_size(a) == 0){
        memset(nz, 0, (size_t)nb);
        return;
    }

    oarrss_elem_desc(a, 0, &da);
    ops[0] = &da;

    if (nd_iter_init(&it, 1, ops, flags, ND_ITER_ORDER_K) != OTI_OK){
        memset(nz, 1, (size_t)nb);
        return;
    }

    for (b = 0; b < nb; b++){
        it.data[0] = (char*)(ad + (int64_t)b * sb);
        nz[b]      = (nd_iter_run(&it, 0, it.size, oarrss_nz_cb, NULL) != OTI_OK) ? 1 : 0;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Shared driver for OO and oO elementwise products, and quotients when `div` is nonzero (zero operand
// expansion, full n-D + bcast).
static int oarrss_mul_driver(const ssotinum_t* num, const oarrss_t* a, const oarrss_t* b, int div,
                             oarrss_t* res, dhelpl_t dhl){

    sshelp_ws_t* ws = ssoti_ws();
    int a_bcast = (num != NULL);
    bases_t ka, kb;
    ord_t ta, tb, aa, ab;
    uint64_t sz = 0, nblocks = 0;
    oarrss_shape_t S;
    size_t nb, len_a = 0, len_b = 0, needR = 0;
    bases_t *p_u = NULL, *pos_a = NULL, *pos_b = NULL, nu;
    ord_t trc, aact, bact, atop, btop, act;
    oti_basis_map_t ma = {OTI_META_BASES, 0, 0, NULL};
    oti_basis_map_t mb = {OTI_META_BASES, 0, 0, NULL};
    coeff_t c_stack[128], *p_c = c_stack, *p_r = NULL, *p_tmp = NULL;
    int32_t layout;
    int direct, fast, same_shape, same_canon, st = OTI_OK;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (b == NULL || (!a_bcast && a == NULL)
        || (!a_bcast && oarrss_check_kind(a) != OTI_OK)
        || oarrss_check_kind(b) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_mul_driver(num, a, b, div, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    ka = a_bcast ? num->nbases : oarrss_nbases(a);
    kb = oarrss_nbases(b);
    ta = a_bcast ? num->trc_order : oarrss_trc_order(a);
    tb = oarrss_trc_order(b);
    aa = a_bcast ? num->act_order : oarrss_act_order(a);
    ab = oarrss_act_order(b);
    nb = (size_t)ka + kb;

    if (a_bcast){
        S = oarrss_shape_of(b);
        same_shape = 1;
    } else {
        const oarrss_t* ops_s[2] = {a, b};
        st = oarrss_bcast_shape(2, ops_s, &S);
        if (st != OTI_OK){
            return st;
        }
        same_shape = oarrss_same_shape(a, b);
    }

    trc  = (ta > tb) ? ta : tb;
    aact = (aa < ta) ? aa : ta;
    bact = (ab < tb) ? ab : tb;
    atop = (aact < trc) ? aact : trc;
    btop = (bact < trc) ? bact : trc;
    ma.nbases = ka;  ma.top = atop;
    mb.nbases = kb;  mb.top = btop;

    same_canon = !a_bcast && same_shape && oarrss_same_bases_canon(a, b);

    if (same_canon){

        nu     = ka;
        p_u    = (bases_t*)oarrss_bases(a);
        layout = ND_LAYOUT_F;
        st     = oarrss_layout_size(nu, trc, &S, 0, &nblocks, &sz, &needR);

        if (st != OTI_OK){
            return st;
        }

    } else {

        st = oarrss_basis_map_len(ka, atop, &len_a);

        if (st == OTI_OK){
            st = oarrss_basis_map_len(kb, btop, &len_b);
        }

        if (st != OTI_OK){
            return st;
        }

        if (len_a > SIZE_MAX - len_b){
            return OTI_ERR_MEMORY;
        }

        st = ssoti_ws_need(ws, 0, len_a + len_b, 2 * nb + 1);

        if (st != OTI_OK){
            return st;
        }

        p_u   = ws->p_bases;
        pos_a = ws->p_bases + nb;
        pos_b = pos_a + ka;

        nu = sshelp_union_bases(a_bcast ? num->p_bases : oarrss_bases(a), ka,
                                oarrss_bases(b), kb, p_u, pos_a, pos_b);
        st = oarrss_layout_size(nu, trc, &S, 0, &nblocks, &sz, &needR);

        if (st == OTI_OK){
            st = oarrss_basis_map_build(pos_a, ka, nu, atop, ws->p_map, &ma);
        }

        if (st == OTI_OK){
            st = oarrss_basis_map_build(pos_b, kb, nu, btop, ws->p_map + len_a, &mb);
        }

        if (st != OTI_OK){
            return st;
        }

        layout = same_shape
                 ? (a_bcast ? oarrss_compact_layout(b) : oarrss_shared_layout(a, b))
                 : OARRSS_LAYOUT_NONE;

    }

    if (a_bcast){

        st = oarrss_scalar_pack(num, atop, c_stack, 128, &p_c);

        if (st != OTI_OK){
            return st;
        }

    }

    S.layout = (layout == ND_LAYOUT_C) ? ND_LAYOUT_C : ND_LAYOUT_F;
    direct   = (a_bcast || !oarrss_res_aliases(res, a)) && !oarrss_res_aliases(res, b);
    fast     = same_shape && oarrss_res_compact_ok(res, layout, &S);

    if (direct && fast){

        if (same_canon && (res->flags & (OARR_CANON | OARR_VIEW)) == OARR_CANON
            && oarrss_shape_is(res, &S)
            && oarrss_nbases(res) == nu && oarrss_trc_order(res) == trc
            && (nu == 0 || memcmp(oarrss_bases(res), p_u, (size_t)nu * sizeof(bases_t)) == 0)){
            p_r = oarrss_data(res);
        } else {
            st = oarrss_result_begin_s(res, p_u, nu, trc, &S, &p_r);
        }

    } else if (!direct){

        st  = oarrss_scratch_alloc(needR, &p_tmp);
        p_r = p_tmp;

    } else {

        S.layout = ND_LAYOUT_F;
        st = oarrss_result_begin_s(res, p_u, nu, trc, &S, &p_r);

    }

    if (st != OTI_OK){
        goto cleanup;
    }

    if (sz > 0){

        if (fast){

            if (div){

                oarrss_div_all(a_bcast ? p_c : oarrss_data(a), &ma, a_bcast, atop, oarrss_data(b), &mb,
                               btop, nu, trc, sz, p_r, dhl);

            } else {

                memset(p_r, 0, needR * sizeof(coeff_t));
                oarrss_mul_acc_all(a_bcast ? p_c : oarrss_data(a), &ma, a_bcast, 0, atop,
                                   oarrss_data(b), &mb, 0, btop, nu, trc, sz, p_r, dhl);

            }

        } else {

            ndarr_t da, db, dr;
            const ndarr_t* ops[3];
            int32_t flags[3];
            nd_iter_t it;
            oarrss_mul_strided_t job;
            uint64_t nba = a_bcast ? 0 : (1 + (uint64_t)sshelp_ndir_total(ka, atop));
            uint64_t nbb = 1 + (uint64_t)sshelp_ndir_total(kb, btop);
            uint64_t nbr = nblocks;
            int64_t tile = ((int64_t)sz < OARRSS_STRIDE_TILE) ? (int64_t)sz : OARRSS_STRIDE_TILE;
            coeff_t* tbuf = NULL;
            size_t tlen = 0;
            uint8_t nz_stack[OARRSS_NZ_STACK], *nz = NULL;
            int32_t nop = a_bcast ? 2 : 3;

            if (!oarrss_checked_mul3((size_t)(nba + nbb + nbr), (size_t)tile, 1, &tlen)){
                st = OTI_ERR_MEMORY;
                goto cleanup;
            }

            st = oarrss_scratch_alloc(tlen, &tbuf);

            if (st != OTI_OK){
                goto cleanup;
            }

            if (direct){
                oarrss_elem_desc(res, 1, &dr);
            } else {
                oarrss_elem_desc_buf(p_r, &S, &dr);
            }

            oarrss_elem_desc(b, 0, &db);

            if (a_bcast){
                ops[0] = &db;  flags[0] = ND_ITER_IN;
                ops[1] = &dr;  flags[1] = ND_ITER_OUT;
            } else {
                oarrss_elem_desc(a, 0, &da);
                ops[0] = &da;  flags[0] = ND_ITER_IN;
                ops[1] = &db;  flags[1] = ND_ITER_IN;
                ops[2] = &dr;  flags[2] = ND_ITER_OUT;
            }

            st = nd_iter_init(&it, nop, ops, flags, ND_ITER_ORDER_K);

            if (st != OTI_OK){
                free(tbuf);
                goto cleanup;
            }

            if (!a_bcast || (div && btop > 0)){

                int of_b = div && btop > 0;
                uint64_t nbz = of_b ? nbb : nba;

                nz = (nbz <= OARRSS_NZ_STACK) ? nz_stack : (uint8_t*)malloc((size_t)nbz);

                if (nz != NULL){
                    oarrss_block_nz_strided(of_b ? b : a, nbz, nz);
                }

            }

            job.p_a     = a_bcast ? p_c : NULL;
            job.ma      = &ma;
            job.mb      = &mb;
            job.nz      = nz;
            job.ba      = a_bcast ? 1 : oarrss_bstride(a);
            job.bb      = oarrss_bstride(b);
            job.br      = direct ? oarrss_bstride(res) : (int64_t)sz;
            job.nba     = nba;
            job.nbb     = nbb;
            job.nbr     = nbr;
            job.k       = nu;
            job.atop    = atop;
            job.btop    = btop;
            job.trc     = trc;
            job.a_bcast = a_bcast;
            job.div     = div;
            job.dhl     = dhl;
            job.ta      = tbuf;
            job.tb      = tbuf + (size_t)nba * (size_t)tile;
            job.tr      = job.tb + (size_t)nbb * (size_t)tile;

            st = nd_iter_run(&it, 0, it.size, oarrss_mul_strided_cb, &job);

            if (nz != nz_stack){
                free(nz);
            }

            free(tbuf);

            if (st != OTI_OK){
                goto cleanup;
            }

        }

    }

    if (!direct){

        coeff_t* p_dst = NULL;

        st = oarrss_result_begin_s(res, p_u, nu, trc, &S, &p_dst);

        if (st == OTI_OK && needR > 0){
            memcpy(p_dst, p_tmp, needR * sizeof(coeff_t));
        }

        if (st != OTI_OK){
            goto cleanup;
        }

    }

    // A quotient has every order, unless the divisor has no active derivatives.
    act = (div && btop > 0) ? trc : (ord_t)(((unsigned)atop + btop > 255) ? 255 : (atop + btop));

    oarrss_result_end(res, act);

cleanup:

    if (a_bcast && p_c != c_stack){
        free(p_c);
    }

    free(p_tmp);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     ELEMENTWISE     -------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarrss_sum_OO_to(const oarrss_t* arr1, const oarrss_t* arr2, oarrss_t* res, dhelpl_t dhl){

    (void)dhl;
    return oarrss_axpby_driver(1.0, NULL, arr1, 1.0, arr2, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sum_oO_to(const ssotinum_t* num, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    (void)dhl;
    return oarrss_axpby_driver(1.0, num, NULL, 1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    int     kind;
    coeff_t val;
} oarrss_upd_job_t;
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_upd_cb(void* arg, int64_t n, char* const* ptrs, const int64_t* bstrides){

    const oarrss_upd_job_t* j = (const oarrss_upd_job_t*)arg;
    coeff_t* p = (coeff_t*)ptrs[0];
    int64_t step = bstrides[0] / (int64_t)sizeof(coeff_t), i;

    if (j->kind == 0){
        for (i = 0; i < n; i++){
            p[i * step] += j->val;
        }
    } else if (j->kind == 1){
        for (i = 0; i < n; i++){
            p[i * step] *= j->val;
        }
    } else {
        for (i = 0; i < n; i++){
            p[i * step] = -p[i * step];
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Applies a scalar update (kind 0: +=val on block 0, 1: *=val all blocks, 2: negate all blocks) to res,
// respecting arbitrary n-D strides when res is a non-compact view.
static void oarrss_update_res_inplace(oarrss_t* res, int kind, coeff_t val){

    uint64_t sz = oarrss_size(res);
    uint64_t nb = (kind == 0) ? 1 : (1 + (uint64_t)sshelp_ndir_total(oarrss_nbases(res),
                                                                     oarrss_trc_order(res)));
    coeff_t* rd = oarrss_data(res);

    if (sz == 0){
        return;
    }

    if (oarrss_compact_layout(res) != OARRSS_LAYOUT_NONE){

        size_t n = (size_t)nb * (size_t)sz, i;

        if (kind == 0){
            for (i = 0; i < (size_t)sz; i++){
                rd[i] += val;
            }
        } else if (kind == 1){
            for (i = 0; i < n; i++){
                rd[i] *= val;
            }
        } else {
            for (i = 0; i < n; i++){
                rd[i] = -rd[i];
            }
        }

    } else {

        ndarr_t dr;
        const ndarr_t* ops[1];
        int32_t flags[1] = {ND_ITER_OUT};
        nd_iter_t it;
        oarrss_upd_job_t job;
        int64_t sb = res->blocks.strides[0];
        uint64_t b;

        oarrss_elem_desc(res, 1, &dr);
        ops[0] = &dr;

        if (nd_iter_init(&it, 1, ops, flags, ND_ITER_ORDER_K) != OTI_OK){
            return;
        }

        job.kind = kind;
        job.val  = val;

        for (b = 0; b < nb; b++){
            it.data[0] = (char*)(rd + (int64_t)b * sb);
            (void)nd_iter_run(&it, 0, it.size, oarrss_upd_cb, &job);
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sum_rO_to(coeff_t val, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    int st;

    (void)dhl;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_sum_rO_to(val, arr1, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_copy_to(arr1, res);

    if (st == OTI_OK){
        oarrss_update_res_inplace(res, 0, val);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sub_OO_to(const oarrss_t* arr1, const oarrss_t* arr2, oarrss_t* res, dhelpl_t dhl){

    (void)dhl;
    return oarrss_axpby_driver(1.0, NULL, arr1, -1.0, arr2, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sub_oO_to(const ssotinum_t* num, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    (void)dhl;
    return oarrss_axpby_driver(1.0, num, NULL, -1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sub_rO_to(coeff_t val, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    int st;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_sub_rO_to(val, arr1, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_neg_to(arr1, res, dhl);

    if (st == OTI_OK){
        oarrss_update_res_inplace(res, 0, val);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sub_Oo_to(const oarrss_t* arr1, const ssotinum_t* num, oarrss_t* res, dhelpl_t dhl){

    (void)dhl;
    return oarrss_axpby_driver(-1.0, num, NULL, 1.0, arr1, res);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sub_Or_to(const oarrss_t* arr1, coeff_t val, oarrss_t* res, dhelpl_t dhl){

    int st;

    (void)dhl;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_sub_Or_to(arr1, val, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_copy_to(arr1, res);

    if (st == OTI_OK){
        oarrss_update_res_inplace(res, 0, -val);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_mul_OO_to(const oarrss_t* arr1, const oarrss_t* arr2, oarrss_t* res, dhelpl_t dhl){

    return oarrss_mul_driver(NULL, arr1, arr2, 0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_mul_oO_to(const ssotinum_t* num, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_mul_driver(num, NULL, arr1, 0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_mul_rO_to(coeff_t val, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    int st;

    (void)dhl;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_mul_rO_to(val, arr1, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_copy_to(arr1, res);

    if (st == OTI_OK){
        oarrss_update_res_inplace(res, 1, val);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// num / b or a / b. The inverse of `b` is truncated at the order of `b`, so with a numerator of higher
// truncation order the quotient is the numerator times that truncated inverse; else it is direct.
static int oarrss_div(const ssotinum_t* num, const oarrss_t* a, const oarrss_t* b, oarrss_t* res,
                      dhelpl_t dhl){

    ssotinum_t one = ssoti_init();
    oarrss_t inv;
    int st;

    one.re = 1.0;

    if ((num == NULL && (a == NULL || oarrss_check_kind(a) != OTI_OK))
        || b == NULL || oarrss_check_kind(b) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (((num != NULL) ? num->trc_order : oarrss_trc_order(a)) <= oarrss_trc_order(b)
        || oarrss_act_order(b) == 0){
        return oarrss_mul_driver(num, a, b, 1, res, dhl);
    }

    oarrss_init_empty(&inv);
    st = oarrss_mul_driver(&one, NULL, b, 1, &inv, dhl);

    if (st == OTI_OK){
        st = oarrss_mul_driver(num, a, &inv, 0, res, dhl);
    }

    oarrss_free(&inv);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_div_OO_to(const oarrss_t* arr1, const oarrss_t* arr2, oarrss_t* res, dhelpl_t dhl){

    return oarrss_div(NULL, arr1, arr2, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_div_oO_to(const ssotinum_t* num, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_div(num, NULL, arr1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_div_rO_to(coeff_t val, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    ssotinum_t num = ssoti_init();

    num.re = val;

    return oarrss_div(&num, NULL, arr1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_div_Oo_to(const oarrss_t* arr1, const ssotinum_t* num, oarrss_t* res, dhelpl_t dhl){

    ssotinum_t inv = ssoti_init();
    int st = ssoti_pow_to(num, -1.0, &inv, dhl);

    if (st == OTI_OK){
        st = oarrss_mul_oO_to(&inv, arr1, res, dhl);
    }

    ssoti_free(&inv);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_div_Or_to(const oarrss_t* arr1, coeff_t val, oarrss_t* res, dhelpl_t dhl){

    return oarrss_mul_rO_to(1.0 / val, arr1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_neg_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    int st;

    (void)dhl;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_neg_to(arr1, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    st = oarrss_copy_to(arr1, res);

    if (st == OTI_OK){
        oarrss_update_res_inplace(res, 2, 0.0);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     FUNCTIONS     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
int oarrss_feval_to(const coeff_t* derivs, const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    bases_t k;
    ord_t trc, act, i;
    ndir_t nimag = 0;
    uint64_t m;
    oarrss_shape_t S;
    const coeff_t* ad;
    size_t nblock, nbuf;
    int32_t layout, src_layout;
    coeff_t *P, *Q, *R, *tmp, *p_buf = NULL, factor = 1.0;
    oti_basis_map_t m_id;
    int direct, st;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (arr1 == NULL || (derivs == NULL && oarrss_size(arr1) > 0)
        || oarrss_check_kind(arr1) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_feval_to(derivs, arr1, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    k          = oarrss_nbases(arr1);
    trc        = oarrss_trc_order(arr1);
    act        = oarrss_act_order(arr1);
    m          = oarrss_size(arr1);
    S          = oarrss_shape_of(arr1);
    ad         = oarrss_data(arr1);
    layout     = oarrss_compact_layout(arr1);
    src_layout = (layout == OARRSS_LAYOUT_NONE) ? ND_LAYOUT_F : layout;

    st = ssoti_nimag_checked(k, trc, &nimag);

    if (st != OTI_OK){
        return st;
    }

    // Non-compact strided view: pack to F-compact once (preserving n-D shape S).
    if (layout == OARRSS_LAYOUT_NONE){

        oarrss_t packed;

        oarrss_init_empty(&packed);
        S.layout = ND_LAYOUT_F;
        st       = oarrss_pack(arr1, &S, &packed);

        if (st == OTI_OK){
            st = oarrss_feval_to(derivs, &packed, res, dhl);
        }

        oarrss_free(&packed);
        return st;

    }

    S.layout = src_layout;
    direct   = !oarrss_res_aliases(res, arr1) && oarrss_res_compact_ok(res, src_layout, &S);

    if (k == 0 || act == 0 || trc == 0 || m == 0){

        coeff_t* rd = NULL;
        ndir_t nimag_res;
        uint64_t e;

        st = oarrss_result_begin_s(res, oarrss_bases(arr1), k, trc, &S, &rd);

        if (st != OTI_OK){
            return st;
        }

        nimag_res = sshelp_ndir_total(oarrss_nbases(res), oarrss_trc_order(res));

        for (e = 0; e < m; e++){
            rd[e] = derivs[e];
        }

        if (nimag_res > 0 && m > 0){
            memset(rd + m, 0, (size_t)nimag_res * m * sizeof(coeff_t));
        }

        oarrss_set_act_order(res, 0);
        return OTI_OK;

    }

    if (!oarrss_checked_mul3((size_t)(1 + (uint64_t)nimag), (size_t)m, 1, &nblock)
        || !oarrss_checked_mul3(nblock, (size_t)(2 + !direct), 1, &nbuf)){
        return OTI_ERR_MEMORY;
    }

    st = oarrss_scratch_alloc(nbuf, &p_buf);

    if (st != OTI_OK){
        return st;
    }

    if (direct){

        st = oarrss_result_begin_s(res, oarrss_bases(arr1), k, trc, &S, &R);

        if (st != OTI_OK){
            free(p_buf);
            return st;
        }

        P = p_buf;

    } else {

        R = p_buf;
        P = p_buf + nblock;

    }

    Q = P + nblock;
    memcpy(P, ad, nblock * sizeof(coeff_t));

    {
        size_t b, nblocks = nblock / m;
        uint64_t e;

        for (b = 1; b < nblocks; b++){
            for (e = 0; e < m; e++){
                R[b * m + e] = derivs[m + e] * P[b * m + e];
            }
        }
    }

    m_id.kind   = OTI_META_BASES;
    m_id.nbases = k;
    m_id.top    = act;
    m_id.map    = NULL;

    for (i = 2; i <= trc; i++){

        ord_t lo = (ord_t)(i - 1);
        ord_t hi = ((unsigned)(i - 1) * act < trc) ? (ord_t)((i - 1) * act) : trc;
        const coeff_t* d_i = derivs + (size_t)i * m;
        uint64_t start_block;

        factor *= i;

        memset(Q, 0, nblock * sizeof(coeff_t));
        m_id.top = hi;
        {
            oti_basis_map_t m_a = {OTI_META_BASES, k, act, NULL};
            oarrss_mul_acc_all(P, &m_id, 0, lo, hi, ad, &m_a, 1, act, k, trc, m, Q, dhl);
        }

        start_block = 1 + sshelp_order_offset(k, i);

        {
            size_t b, nblocks = nblock / m;
            uint64_t e;

            for (b = start_block; b < nblocks; b++){
                for (e = 0; e < m; e++){
                    R[b * m + e] += (d_i[e] / factor) * Q[b * m + e];
                }
            }
        }

        tmp = P;
        P   = Q;
        Q   = tmp;

    }

    if (!direct){

        uint64_t e;
        coeff_t* rd = NULL;

        st = oarrss_result_begin_s(res, oarrss_bases(arr1), k, trc, &S, &rd);

        if (st == OTI_OK){

            memcpy(rd + m, R + m, (nblock - m) * sizeof(coeff_t));

            for (e = 0; e < m; e++){
                rd[e] = derivs[e];
            }

        }

    } else {

        uint64_t e;
        coeff_t* rd = oarrss_data(res);

        for (e = 0; e < m; e++){
            rd[e] = derivs[e];
        }

    }

    if (st == OTI_OK){
        oarrss_result_end(res, trc);
    }

    free(p_buf);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Per-element derivatives f(re_e), ..., f^(trc)(re_e) for a simple der_r_* function. Caller frees.
static int oarrss_derivs_alloc(const oarrss_t* arr1, void (*fn)(coeff_t, ord_t, coeff_t*),
                               coeff_t** out){

    uint64_t e, m = oarrss_size(arr1);
    ord_t trc = oarrss_trc_order(arr1), i;
    const coeff_t* ad = oarrss_data(arr1);
    coeff_t* derivs = NULL;
    coeff_t tmp[_MAXORDER_OTI + 1];
    size_t len = 0;

    if (trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    if (!oarrss_checked_mul3((size_t)(trc + 1), (size_t)m, 1, &len)){
        return OTI_ERR_MEMORY;
    }

    if (len > SIZE_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    derivs = (coeff_t*)malloc(len * sizeof(coeff_t) + 1);

    if (derivs == NULL){
        return OTI_ERR_MEMORY;
    }

    for (e = 0; e < m; e++){

        fn(ad[e], trc, tmp);

        for (i = 0; i <= trc; i++){
            derivs[(size_t)i * m + e] = tmp[i];
        }

    }

    *out = derivs;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_derivs_alloc_pow(const oarrss_t* arr1, coeff_t e_exp, coeff_t** out){

    uint64_t e, m = oarrss_size(arr1);
    ord_t trc = oarrss_trc_order(arr1), i;
    const coeff_t* ad = oarrss_data(arr1);
    coeff_t* derivs = NULL;
    coeff_t tmp[_MAXORDER_OTI + 1];
    size_t len = 0;

    if (trc > _MAXORDER_OTI){
        return OTI_ERR_INDEX;
    }

    if (!oarrss_checked_mul3((size_t)(trc + 1), (size_t)m, 1, &len)){
        return OTI_ERR_MEMORY;
    }

    if (len > SIZE_MAX / sizeof(coeff_t)){
        return OTI_ERR_MEMORY;
    }

    derivs = (coeff_t*)malloc(len * sizeof(coeff_t) + 1);

    if (derivs == NULL){
        return OTI_ERR_MEMORY;
    }

    for (e = 0; e < m; e++){

        der_r_pow(ad[e], e_exp, trc, tmp);

        for (i = 0; i <= trc; i++){
            derivs[(size_t)i * m + e] = tmp[i];
        }

    }

    *out = derivs;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Evaluates a simple der_r_* function, packing a non-compact view once before calling feval.
static int oarrss_fn_to(const oarrss_t* arr1, void (*fn)(coeff_t, ord_t, coeff_t*),
                        oarrss_t* res, dhelpl_t dhl){

    coeff_t* derivs = NULL;
    int st;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (arr1 == NULL || oarrss_check_kind(arr1) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_compact_layout(arr1) == OARRSS_LAYOUT_NONE){

        oarrss_t src;

        oarrss_init_empty(&src);
        st = oarrss_copy_to(arr1, &src);

        if (st == OTI_OK){
            st = oarrss_derivs_alloc(&src, fn, &derivs);
        }

        if (st == OTI_OK){
            st = oarrss_feval_to(derivs, &src, res, dhl);
        }

        free(derivs);
        oarrss_free(&src);

        return st;

    }

    st = oarrss_derivs_alloc(arr1, fn, &derivs);

    if (st == OTI_OK){
        st = oarrss_feval_to(derivs, arr1, res, dhl);
    }

    free(derivs);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_exp_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_exp, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_log_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_log, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_log10_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_log10, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sqrt_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_sqrt, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_pow_to(const oarrss_t* arr1, coeff_t e, oarrss_t* res, dhelpl_t dhl){

    coeff_t* derivs = NULL;
    int st;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (arr1 == NULL || oarrss_check_kind(arr1) != OTI_OK || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_compact_layout(arr1) == OARRSS_LAYOUT_NONE){

        oarrss_t src;

        oarrss_init_empty(&src);
        st = oarrss_copy_to(arr1, &src);

        if (st == OTI_OK){
            st = oarrss_derivs_alloc_pow(&src, e, &derivs);
        }

        if (st == OTI_OK){
            st = oarrss_feval_to(derivs, &src, res, dhl);
        }

        free(derivs);
        oarrss_free(&src);

        return st;

    }

    st = oarrss_derivs_alloc_pow(arr1, e, &derivs);

    if (st == OTI_OK){
        st = oarrss_feval_to(derivs, arr1, res, dhl);
    }

    free(derivs);

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_cbrt_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_pow_to(arr1, 1.0 / 3.0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sin_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_sin, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_cos_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_cos, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_tan_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_tan, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_asin_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_asin, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_acos_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_acos, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_atan_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_atan, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_sinh_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_sinh, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_cosh_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_cosh, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_tanh_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_tanh, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_asinh_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_asinh, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_acosh_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_acosh, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_atanh_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_atanh, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_erf_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    return oarrss_fn_to(arr1, der_r_erf, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------     BATCHED DRIVER (7c)     -----------------------------------------
// -------------------------------------------------------------------------------------------------------
// Stacked matmul / solve / inv / det run the 2-D function matrix by matrix in chunks of whole
// matrices through oti_parallel_for_blas() (BLAS kept serial inside workers), so results are
// bit-identical across thread counts and the first failing matrix in C order decides the status.

/// Most chunks of one batched call.
#define OARRSS_BATCH_MAX_CHUNKS 64

typedef int (*oarrss_core_fn)(const oarrss_t* const* x, oarrss_t* res, ssotinum_t* num,
                              const void* arg, dhelpl_t dhl);

typedef struct {
    int32_t ncore;
    int64_t shape[2];
    int64_t strides[2];
    int64_t bst[OARRSS_MAX_SDIM];
} oarrss_part_t;

typedef struct {
    oarrss_core_fn fn;
    const void* arg;
    dhelpl_t dhl;
    const oarrss_t* x[2];
    oarrss_part_t xp[2];
    int32_t nin;
    int32_t bdim;
    int64_t bshape[OARRSS_MAX_SDIM];
    int64_t nbatch;
    int64_t group;
    oarrss_t* res;
    oarrss_part_t rp;
    int32_t rmap[2];
    int number;
    int atomic;
    ord_t* act;
} oarrss_batch_t;


// *******************************************************************************************************
static void oarrss_part(const oarrss_t* x, int32_t ncore, int promote, int32_t bdim,
                        const int64_t* bshape, oarrss_part_t* part){

    int32_t nd = oarrss_ndim(x), xb = nd - ncore, d, e;

    part->ncore = (promote != 0) ? 2 : ncore;

    if (promote < 0){

        part->shape[0]   = 1;
        part->strides[0] = 0;
        part->shape[1]   = oarrss_shape(x, nd - 1);
        part->strides[1] = x->blocks.strides[nd];

    } else if (promote > 0){

        part->shape[0]   = oarrss_shape(x, nd - 1);
        part->strides[0] = x->blocks.strides[nd];
        part->shape[1]   = 1;
        part->strides[1] = 0;

    } else {

        for (d = 0; d < ncore; d++){
            part->shape[d]   = oarrss_shape(x, xb + d);
            part->strides[d] = x->blocks.strides[1 + xb + d];
        }

    }

    for (d = 0; d < bdim; d++){

        e = d - (bdim - xb);

        if (e < 0 || (oarrss_shape(x, e) == 1 && bshape[d] != 1)){
            part->bst[d] = 0;
        } else {
            part->bst[d] = x->blocks.strides[1 + e];
        }

    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_batch_bcast(const oarrss_t* x, int32_t nb, int32_t* bdim, int64_t* bshape){

    int32_t d, e, n = (nb > *bdim) ? nb : *bdim;
    int64_t tmp[OARRSS_MAX_SDIM];

    for (d = 0; d < n; d++){

        int64_t a = (d - (n - *bdim) >= 0) ? bshape[d - (n - *bdim)] : 1;
        int64_t b;

        e = d - (n - nb);
        b = (e >= 0) ? oarrss_shape(x, e) : 1;

        if (a != b && a != 1 && b != 1){
            return OTI_ERR_SIZE;
        }

        tmp[d] = (a == 1) ? b : a;

    }

    for (d = 0; d < n; d++){
        bshape[d] = tmp[d];
    }

    *bdim = n;

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrss_core_view(const oarrss_t* x, const oarrss_part_t* part, int64_t off, int wr,
                             oarrss_t* v){

    int32_t d;

    v->blocks.data       = (x->blocks.data == NULL) ? NULL : (void*)((coeff_t*)x->blocks.data + off);
    v->blocks.ndim       = 1 + part->ncore;
    v->blocks.dtype      = OTI_F64;
    v->blocks.reserved   = 0;
    v->blocks.buf        = x->blocks.buf;
    v->blocks.flags      = wr ? ND_WRITEABLE : 0;
    v->blocks.shape[0]   = x->blocks.shape[0];
    v->blocks.strides[0] = x->blocks.strides[0];

    for (d = 0; d < part->ncore; d++){
        v->blocks.shape[1 + d]   = part->shape[d];
        v->blocks.strides[1 + d] = part->strides[d];
    }

    nd_update_flags(&v->blocks);
    v->meta  = x->meta;
    v->cap   = 0;
    v->flags = 0;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_canon_core(const oarrss_t* v){

    int32_t d;
    int64_t st = 1;

    for (d = 1; d < v->blocks.ndim; d++){

        if (v->blocks.shape[d] == 0){
            return 1;
        }

        if (v->blocks.shape[d] > 1 && v->blocks.strides[d] != st){
            return 0;
        }

        st *= v->blocks.shape[d];

    }

    return v->blocks.shape[0] <= 1 || v->blocks.strides[0] == st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_gather_core(const oarrss_t* v, oarrss_t* g){

    oarrss_shape_t S = oarrss_shape_f(v);
    ord_t trc = oarrss_trc_order(v), act = oarrss_act_order(v);
    int st = oarrss_result_shape_s(g, oarrss_bases(v), oarrss_nbases(v), &S, trc, NULL);

    if (st != OTI_OK){
        return st;
    }

    oarrss_set_act_order(g, (act < trc) ? act : trc);

    if (oarrss_size(g) == 0){
        return OTI_OK;
    }

    return nd_assign(NULL, &v->blocks, &g->blocks);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static void oarrss_put_num(oarrss_t* res, int64_t roff, const ssotinum_t* num){

    uint64_t nb = (uint64_t)res->blocks.shape[0], b;
    int64_t sb = res->blocks.strides[0];
    coeff_t* d = oarrss_data(res) + roff;

    if (d == NULL || nb == 0){
        return;
    }

    d[0] = num->re;

    for (b = 1; b < nb; b++){
        d[(int64_t)b * sb] = num->p_im[b - 1];
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_batch_chunk(void* arg, int64_t chunk, int32_t worker){

    const oarrss_batch_t* B = (const oarrss_batch_t*)arg;
    int64_t t, r, t0 = chunk * B->group, t1 = t0 + B->group, idx[OARRSS_MAX_SDIM], off, roff;
    oarrss_t v[2], g[2], out, dst;
    const oarrss_t* in[2];
    ssotinum_t num = ssoti_init();
    ord_t act = 0, a;
    int32_t i, d;
    int status = OTI_OK;

    (void)worker;

    if (t1 > B->nbatch){
        t1 = B->nbatch;
    }

    oarrss_init_empty(&g[0]);
    oarrss_init_empty(&g[1]);
    oarrss_init_empty(&out);

    for (t = t0; t < t1 && status == OTI_OK; t++){

        for (r = t, d = B->bdim - 1; d >= 0; d--){
            idx[d] = r % B->bshape[d];
            r     /= B->bshape[d];
        }

        for (i = 0; i < B->nin && status == OTI_OK; i++){

            for (off = 0, d = 0; d < B->bdim; d++){
                off += idx[d] * B->xp[i].bst[d];
            }

            oarrss_core_view(B->x[i], &B->xp[i], off, 0, &v[i]);

            if (oarrss_canon_core(&v[i])){
                in[i] = &v[i];
            } else {
                status = oarrss_gather_core(&v[i], &g[i]);
                in[i]  = &g[i];
            }

        }

        if (status == OTI_OK){
            status = B->fn(in, &out, &num, B->arg, B->dhl);
        }

        if (status != OTI_OK){
            break;
        }

        for (roff = 0, d = 0; d < B->bdim; d++){
            roff += idx[d] * B->rp.bst[d];
        }

        if (B->number){

            if (num.nbases != oarrss_nbases(B->res) || num.trc_order != oarrss_trc_order(B->res)){
                status = OTI_ERR_ARGUMENT;
                break;
            }

            oarrss_put_num(B->res, roff, &num);
            a = (num.act_order < num.trc_order) ? num.act_order : num.trc_order;

        } else {

            if (oarrss_nbases(&out) != oarrss_nbases(B->res)
                || oarrss_trc_order(&out) != oarrss_trc_order(B->res)){
                status = OTI_ERR_ARGUMENT;
                break;
            }

            oarrss_core_view(B->res, &B->rp, roff, 1, &dst);

            if (oarrss_size(&out) > 0){
                status = nd_assign(NULL, &out.blocks, &dst.blocks);
            }

            a = oarrss_act_order(&out);

        }

        act = (a > act) ? a : act;

    }

    B->act[chunk] = act;

    oarrss_free(&g[0]);
    oarrss_free(&g[1]);
    oarrss_free(&out);
    ssoti_free(&num);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_batch_run(oarrss_batch_t* B, int32_t rdim, const int64_t* rshape,
                            const bases_t* p_u, bases_t nu, ord_t trc, double ns_item,
                            oarrss_t* res){

    oarrss_shape_t S;
    oarrss_t local;
    oarrss_t* R = res;
    ord_t act_stack[OARRSS_BATCH_MAX_CHUNKS], act = 0;
    int64_t nch, c;
    int32_t d, i;
    int status, alias = 0, stage;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    S.sdim   = rdim;
    S.layout = ND_LAYOUT_F;

    for (d = 0; d < rdim; d++){
        S.ext[d] = (uint64_t)rshape[d];
    }

    for (i = 0; i < B->nin; i++){
        alias = alias || oarrss_res_aliases(res, B->x[i])
                || (res->blocks.buf != NULL && res->blocks.buf == B->x[i]->blocks.buf);
    }

    stage = !oarrss_res_direct(res) || alias || (B->atomic && oarr_owns(res));

    if (stage){
        oarrss_init_empty(&local);
        R = &local;
    }

    status = oarrss_result_shape_s(R, p_u, nu, &S, trc, NULL);

    if (status != OTI_OK){
        if (stage){
            oarrss_free(&local);
        }
        return status;
    }

    B->res = R;

    for (d = 0; d < B->bdim; d++){
        B->rp.bst[d] = (B->bshape[d] == 1) ? 0 : R->blocks.strides[1 + d];
    }

    for (d = 0; d < B->rp.ncore; d++){
        B->rp.strides[d] = (B->rmap[d] < 0) ? 0 : R->blocks.strides[1 + B->rmap[d]];
    }

    nch      = (B->nbatch + OARRSS_BATCH_MAX_CHUNKS - 1) / OARRSS_BATCH_MAX_CHUNKS;
    B->group = (nch > 0) ? nch : 1;
    nch      = (B->nbatch + B->group - 1) / B->group;
    B->act   = act_stack;

    if (nch >= 2 && !oti_exec_in_parallel()
        && oti_exec_plan(NULL, B->nbatch, B->group, ns_item) >= 2){

        oti_ctx run = *oti_ctx_default();

        run.exec.nthreads = oti_exec_plan(NULL, B->nbatch, B->group, ns_item);
        status = oti_parallel_for_blas(&run, nch, oarrss_batch_chunk, B);

    } else if (nch > 0){

        status = oti_serial_for(nch, oarrss_batch_chunk, B);

    }

    if (status == OTI_OK){

        for (c = 0; c < nch; c++){
            act = (B->act[c] > act) ? B->act[c] : act;
        }

        oarrss_set_act_order(R, (act < trc) ? act : trc);

        if (stage){
            status = oarrss_store(&local, res);
        }

    } else if (stage){

        oarrss_free(&local);

    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static double oarrss_batch_ns(uint64_t n, bases_t k, ord_t trc){

    double nb = (double)(1 + (uint64_t)sshelp_ndir_total(k, trc));

    return 500.0 + OARRSS_NS_PAIR * (double)n * (double)n * (double)(n + 1) * nb;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_matmul_2d(const oarrss_t* arr1, const oarrss_t* arr2, int par, oarrss_t* res,
                            dhelpl_t dhl);


// *******************************************************************************************************
static int oarrss_core_matmul(const oarrss_t* const* x, oarrss_t* res, ssotinum_t* num,
                              const void* arg, dhelpl_t dhl){

    (void)num;
    (void)arg;

    return oarrss_matmul_2d(x[0], x[1], 0, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
static int oarrss_matmul_nd(const oarrss_t* a, const oarrss_t* b, oarrss_t* res, dhelpl_t dhl){

    oarrss_batch_t B;
    int32_t na = oarrss_ndim(a), nb = oarrss_ndim(b), rdim = 0, d;
    int64_t rshape[OARRSS_MAX_SDIM + 1], m, ka, kb, n, big;
    bases_t k1 = oarrss_nbases(a), k2 = oarrss_nbases(b), nu;
    bases_t u_stack[128], *p_u = u_stack;
    ord_t trc = (oarrss_trc_order(a) > oarrss_trc_order(b)) ? oarrss_trc_order(a)
                                                            : oarrss_trc_order(b);
    int status;

    if (a == NULL || b == NULL || res == NULL
        || oarrss_check_kind(a) != OTI_OK || oarrss_check_kind(b) != OTI_OK
        || oarrss_check_kind(res) != OTI_OK){
        return OTI_ERR_ARGUMENT;
    }

    if (na < 1 || nb < 1){
        return OTI_LINALG_ERR_SIZE;
    }

    m  = (na == 1) ? 1 : oarrss_shape(a, na - 2);
    ka = oarrss_shape(a, na - 1);
    kb = (nb == 1) ? oarrss_shape(b, 0) : oarrss_shape(b, nb - 2);
    n  = (nb == 1) ? 1 : oarrss_shape(b, nb - 1);

    if (ka != kb){
        return OTI_LINALG_ERR_SIZE;
    }

    B.bdim = 0;

    if (oarrss_batch_bcast(a, (na == 1) ? 0 : na - 2, &B.bdim, B.bshape) != OTI_OK
        || oarrss_batch_bcast(b, (nb == 1) ? 0 : nb - 2, &B.bdim, B.bshape) != OTI_OK){
        return OTI_LINALG_ERR_SIZE;
    }

    for (B.nbatch = 1, d = 0; d < B.bdim; d++){
        rshape[rdim++] = B.bshape[d];
        B.nbatch      *= B.bshape[d];
    }

    if (na > 1){
        rshape[rdim++] = m;
    }

    if (nb > 1){
        rshape[rdim++] = n;
    }

    if (rdim > OARRSS_MAX_SDIM){
        return OTI_LINALG_ERR_SIZE;
    }

    if ((size_t)k1 + (size_t)k2 > 128){
        p_u = (bases_t*)malloc(((size_t)k1 + (size_t)k2) * sizeof(bases_t));
        if (p_u == NULL){
            return OTI_LINALG_ERR_MEMORY;
        }
    }

    nu = sshelp_union_bases(oarrss_bases(a), k1, oarrss_bases(b), k2, p_u, NULL, NULL);

    B.fn     = oarrss_core_matmul;
    B.arg    = NULL;
    B.dhl    = dhl;
    B.nin    = 2;
    B.x[0]   = a;
    B.x[1]   = b;
    B.number = 0;
    B.atomic = 0;

    oarrss_part(a, (na == 1) ? 1 : 2, (na == 1) ? -1 : 0, B.bdim, B.bshape, &B.xp[0]);
    oarrss_part(b, (nb == 1) ? 1 : 2, (nb == 1) ? 1 : 0, B.bdim, B.bshape, &B.xp[1]);

    B.rp.ncore    = 2;
    B.rp.shape[0] = m;
    B.rp.shape[1] = n;
    B.rmap[0]     = (na > 1) ? B.bdim : -1;
    B.rmap[1]     = (nb > 1) ? B.bdim + ((na > 1) ? 1 : 0) : -1;

    big    = (m > n) ? m : n;
    big    = (ka > big) ? ka : big;
    status = oarrss_batch_run(&B, rdim, rshape, p_u, nu, trc,
                              oarrss_batch_ns((uint64_t)big, nu, trc), res);

    if (p_u != u_stack){
        free(p_u);
    }

    return status;

}
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ---------------------------------------     MATRIX PRODUCTS     ---------------------------------------
// -------------------------------------------------------------------------------------------------------

// *******************************************************************************************************
// Two matrices (other ranks: oarrss_matmul_nd()). par: the columns may be computed in parallel (a matmul
// of the user; the library's own products stay serial).
static int oarrss_matmul_2d(const oarrss_t* arr1, const oarrss_t* arr2, int par, oarrss_t* res,
                            dhelpl_t dhl){

    sshelp_ws_t* ws = ssoti_ws();
    oarrss_t a_pack, b_pack;
    const oarrss_t *a_use = arr1, *b_use = arr2;
    bases_t k1, k2, *p_u, *pos_a, *pos_b, nu;
    ord_t t1, t2, a1, a2, trc, aact, bact, atop, btop, act, q;
    const coeff_t *d1, *d2;
    size_t nb, len_a = 0, len_b = 0, needR = 0, needWork = 0, needBuf = 0;
    ndir_t nimag, maxNq;
    oti_basis_map_t ma = {OTI_META_BASES, 0, 0, NULL};
    oti_basis_map_t mb = {OTI_META_BASES, 0, 0, NULL};
    coeff_t *R = NULL, *work, *p_buf = NULL;
    uint64_t nrows, ninner, ncols;
    int32_t sh_layout, src_layout = ND_LAYOUT_F, out_layout = ND_LAYOUT_F;
    int status = OTI_OK, direct, use_c_cc = 0, done = 0;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (arr1 == NULL || arr2 == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (oarrss_ndim(arr1) != 2 || oarrss_ndim(arr2) != 2){
        return oarrss_matmul_nd(arr1, arr2, res, dhl);
    }

    nrows  = oarrss_nrows(arr1);
    ninner = oarrss_ncols(arr1);
    ncols  = oarrss_ncols(arr2);

    oarrss_init_empty(&a_pack);
    oarrss_init_empty(&b_pack);

    if (ninner != oarrss_nrows(arr2)){
        return OTI_LINALG_ERR_SIZE;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        status = oarrss_matmul_2d(arr1, arr2, par, &local, dhl);

        if (status == OTI_OK){
            status = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return status;

    }

    sh_layout = oarrss_shared_layout(arr1, arr2);

    if (sh_layout == ND_LAYOUT_C){

        // Zero-pack C @ C via (A B)^T = B^T A^T (each C-compact matrix is F-compact transposed).
        use_c_cc   = 1;
        src_layout = ND_LAYOUT_C;

    } else if (sh_layout != ND_LAYOUT_F){

        if (!oarrss_block_layout_ok(arr1, ND_LAYOUT_F)){
            oarrss_shape_t S1 = oarrss_shape_f(arr1);
            status = oarrss_pack(arr1, &S1, &a_pack);
            if (status != OTI_OK){
                goto cleanup;
            }
            a_use = &a_pack;
        }

        if (!oarrss_block_layout_ok(arr2, ND_LAYOUT_F)){
            oarrss_shape_t S2 = oarrss_shape_f(arr2);
            status = oarrss_pack(arr2, &S2, &b_pack);
            if (status != OTI_OK){
                goto cleanup;
            }
            b_use = &b_pack;
        }

    }

    k1 = oarrss_nbases(a_use);  k2 = oarrss_nbases(b_use);
    t1 = oarrss_trc_order(a_use); t2 = oarrss_trc_order(b_use);
    a1 = oarrss_act_order(a_use); a2 = oarrss_act_order(b_use);
    d1 = oarrss_data(a_use);    d2 = oarrss_data(b_use);
    nb = (size_t)k1 + k2;

    trc  = (t1 > t2) ? t1 : t2;
    aact = (a1 < t1) ? a1 : t1;
    bact = (a2 < t2) ? a2 : t2;
    atop = (aact < trc) ? aact : trc;
    btop = (bact < trc) ? bact : trc;

    if (nrows > 0 && ncols > 0){

        int fits = use_c_cc
                   ? oti_soa_matmul_fits(k1, 0, atop, ncols, ninner, nrows)
                   : oti_soa_matmul_fits(k2, 0, btop, nrows, ninner, ncols);

        if (fits != OTI_OK){
            status = OTI_LINALG_ERR_SIZE;
            goto cleanup;
        }

    }

    status = oarrss_basis_map_len(k1, atop, &len_a);

    if (status == OTI_OK){
        status = oarrss_basis_map_len(k2, btop, &len_b);
    }

    if (status != OTI_OK){
        goto cleanup;
    }

    if (len_a > SIZE_MAX - len_b){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    status = ssoti_ws_need(ws, 0, len_a + len_b, 2 * nb + 1);

    if (status != OTI_OK){
        goto cleanup;
    }

    p_u   = ws->p_bases;
    pos_a = ws->p_bases + nb;
    pos_b = pos_a + k1;

    nu = sshelp_union_bases(oarrss_bases(a_use), k1, oarrss_bases(b_use), k2, p_u, pos_a, pos_b);

    if (sshelp_ndir_total_checked(nu, trc, &nimag) != SSHELP_OK){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    status = oarrss_basis_map_build(pos_a, k1, nu, atop, ws->p_map, &ma);

    if (status == OTI_OK){
        status = oarrss_basis_map_build(pos_b, k2, nu, btop, ws->p_map + len_a, &mb);
    }

    if (status != OTI_OK){
        goto cleanup;
    }

    maxNq = 0;

    if (use_c_cc){
        for (q = 0; q <= atop; q++){
            ndir_t Nq = sshelp_ndir_order(k1, q);
            if (Nq > maxNq){ maxNq = Nq; }
            if (q == atop){ break; }
        }
    } else {
        for (q = 0; q <= btop; q++){
            ndir_t Nq = sshelp_ndir_order(k2, q);
            if (Nq > maxNq){ maxNq = Nq; }
            if (q == btop){ break; }
        }
    }

    if (!oarrss_checked_mul3((size_t)(1 + nimag), (size_t)nrows, (size_t)ncols, &needR)){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    if ((use_c_cc ? (btop > 0 || ma.map != NULL) : (atop > 0 || mb.map != NULL))
        && !oarrss_checked_mul3((size_t)nrows, (size_t)ncols, (size_t)maxNq, &needWork)){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    if (!oarr_owns(res) && !oarrss_is_any_view(res)){
        out_layout = src_layout;
    } else if ((oarr_owns(res) || oarrss_is_any_view(res))
               && oarrss_nrows(res) == nrows && oarrss_ncols(res) == ncols
               && oarrss_block_layout_ok(res, ND_LAYOUT_C)
               && !oarrss_block_layout_ok(res, ND_LAYOUT_F)){
        out_layout = ND_LAYOUT_C;
    }

    {
        oarrss_shape_t Sm = oarrss_shape2(nrows, ncols, src_layout);

        direct = !oarrss_res_aliases(res, a_use) && !oarrss_res_aliases(res, b_use)
                 && (src_layout == out_layout)
                 && oarrss_res_compact_ok(res, src_layout, &Sm);
    }

    if (!direct && needR > SIZE_MAX - needWork){
        status = OTI_LINALG_ERR_MEMORY;
        goto cleanup;
    }

    needBuf = (direct ? 0 : needR) + needWork;
    status = oarrss_scratch_alloc(needBuf, &p_buf);

    if (status != OTI_OK){
        goto cleanup;
    }

    if (direct){

        status = oarrss_result_begin_l(res, p_u, nu, trc, nrows, ncols, out_layout, &R);

        if (status != OTI_OK){
            goto cleanup;
        }

        work = p_buf;

    } else {

        R    = p_buf;
        work = R + needR;

    }

    par = par && oti_soa_matmul_cols_try(nrows, ninner, ncols);

    if (par && use_c_cc){
        status = oti_soa_matmul_cols(d2, (int64_t)(ninner * ncols), &mb, btop,
                                     d1, (int64_t)(nrows * ninner), &ma, atop, nu, trc, ncols, ninner,
                                     nrows, R, (needWork > 0) ? work : NULL, dhl, &done);
    } else if (par){
        status = oti_soa_matmul_cols(d1, (int64_t)(nrows * ninner), &ma, atop,
                                     d2, (int64_t)(ninner * ncols), &mb, btop, nu, trc, nrows, ninner,
                                     ncols, R, (needWork > 0) ? work : NULL, dhl, &done);
    }

    if (!done && needR > 0){
        memset(R, 0, needR * sizeof(coeff_t));
    }

    if (done){
        // R holds the product, or status its error.
    } else if (use_c_cc){
        status = oti_soa_matmul_acc(d2, (int64_t)(ninner * ncols), &mb, 0, btop,
                                    d1, (int64_t)(nrows * ninner), &ma, 0, atop,
                                    nu, trc, ncols, ninner, nrows, 1.0,
                                    R, (int64_t)(nrows * ncols), work, dhl);
    } else {
        status = oti_soa_matmul_acc(d1, (int64_t)(nrows * ninner), &ma, 0, atop,
                                    d2, (int64_t)(ninner * ncols), &mb, 0, btop,
                                    nu, trc, nrows, ninner, ncols, 1.0,
                                    R, (int64_t)(nrows * ncols), work, dhl);
    }

    if (status != 0){
        goto cleanup;
    }

    if (!direct){

        oarrss_shape_t Sr = oarrss_shape2(nrows, ncols, out_layout);

        if (src_layout != out_layout){

            coeff_t* p_dst = NULL;

            status = oarrss_result_begin_s(res, p_u, nu, trc, &Sr, &p_dst);

            if (status == OTI_OK){
                oarrss_scatter_compact_to(p_buf, src_layout, nu, trc, &Sr, res);
            }

        } else {

            coeff_t* p_dst = NULL;

            status = oarrss_result_begin_s(res, p_u, nu, trc, &Sr, &p_dst);

            if (status == OTI_OK && needR > 0){
                memcpy(p_dst, p_buf, needR * sizeof(coeff_t));
            }

        }

        if (status != OTI_OK){
            goto cleanup;
        }

    }

    act = (ord_t)(((unsigned)atop + btop > 255) ? 255 : (atop + btop));

    oarrss_result_end(res, act);

cleanup:

    free(p_buf);
    oarrss_free(&a_pack);
    oarrss_free(&b_pack);

    return status;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_matmul_OO_to(const oarrss_t* arr1, const oarrss_t* arr2, oarrss_t* res, dhelpl_t dhl){

    return oarrss_matmul_2d(arr1, arr2, 1, res, dhl);

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oarrss_transpose_to(const oarrss_t* arr1, oarrss_t* res, dhelpl_t dhl){

    bases_t k;
    ord_t trc, act;
    ndir_t nimag;
    size_t nblocks, ncoef = 0, b;
    uint64_t nrows, ncols, size, r, c;
    const coeff_t* ad;
    int64_t sb, s1, s2;
    int direct, st = OTI_OK;
    coeff_t *T = NULL, *p_buf = NULL;

    (void)dhl;

    if (!oarrss_res_writeable_a(res)){
        return OTI_ERR_READONLY;
    }

    if (arr1 == NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (!oarrss_res_direct(res)){

        oarrss_t local;

        oarrss_init_empty(&local);
        st = oarrss_transpose_to(arr1, &local, dhl);

        if (st == OTI_OK){
            st = oarrss_store(&local, res);
        } else {
            oarrss_free(&local);
        }

        return st;

    }

    // Arbitrary rank (0, 1, 3..31): reverse all element axes via a retained view and copy.
    if (oarrss_ndim(arr1) != 2){

        oarrss_t tv;

        oarrss_init_empty(&tv);
        st = oarrss_view_transpose(arr1, 0, NULL, &tv);

        if (st == OTI_OK){
            st = oarrss_copy_to(&tv, res);
        }

        oarrss_free(&tv);
        return st;

    }

    k       = oarrss_nbases(arr1);
    trc     = oarrss_trc_order(arr1);
    act     = oarrss_act_order(arr1);
    nimag   = sshelp_ndir_total(k, trc);
    nblocks = 1 + nimag;
    nrows   = oarrss_nrows(arr1);
    ncols   = oarrss_ncols(arr1);
    size    = oarrss_size(arr1);
    ad      = oarrss_data(arr1);
    sb      = arr1->blocks.strides[0];
    s1      = arr1->blocks.strides[1];
    s2      = arr1->blocks.strides[2];

    if (!oarrss_checked_mul3(nblocks, (size_t)size, 1, &ncoef)){
        return OTI_ERR_MEMORY;
    }

    {
        oarrss_shape_t St = oarrss_shape2(ncols, nrows, ND_LAYOUT_F);

        direct = !oarrss_res_aliases(res, arr1)
                 && oarrss_res_compact_ok(res, ND_LAYOUT_F, &St);
    }

    if (direct){

        st = oarrss_result_begin(res, oarrss_bases(arr1), k, trc, ncols, nrows, &T);

        if (st != OTI_OK){
            return st;
        }

    } else {

        st = oarrss_scratch_alloc(ncoef, &p_buf);

        if (st != OTI_OK){
            return st;
        }

        T = p_buf;

    }

    for (b = 0; b < nblocks; b++){

        const coeff_t* src = ad + (int64_t)b * sb;
        coeff_t* dst = T + b * size;

        for (r = 0; r < nrows; r++){

            for (c = 0; c < ncols; c++){
                dst[c + r * ncols] = src[(int64_t)r * s1 + (int64_t)c * s2];
            }

        }

    }

    if (!direct){

        st = oarrss_result_begin(res, oarrss_bases(arr1), k, trc, ncols, nrows, &T);

        if (st == OTI_OK && ncoef > 0){
            memcpy(T, p_buf, ncoef * sizeof(coeff_t));
        }

        free(p_buf);

        if (st != OTI_OK){
            return st;
        }

    }

    oarrss_result_end(res, act);

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------
