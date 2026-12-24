// Shared raw-block Taylor series evaluation (rom_eval) engine (PLAN-rom_eval-optim.md).
// Unity-included from src/c/dense.c; file-static prefix: dnre_.
// Cross-TU public declarations live in include/oti/dense/soa/kernels.h and are shared with
// src/c/semisparse/ (and later sparse) with zero duplication.
//
// Core algorithmic invariants:
//   - Zero-indirect colex recurrence:
//       p == 1: phi_1(v) = delta[v]
//       p >= 2: phi_p(dst) = phi_{p-1}(idx) * delta[v]
//               for v = 0..k_eff-1, idx = 0..N_{p-1}(v+1)-1 (strictly 1 multiply per monomial).
//   - Zero sshelp_next_dir / sshelp_unrank calls in any inner loop.
//   - Fixed deterministic point tiles (no thread-count dependence) -> bit-identical across threads.
//   - Zero #pragma omp critical.

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define DNRE_BP           64u
#define DNRE_STK_MONOS    512u
#define DNRE_STK_PHI1     1024u
#define DNRE_STK_R2_NP    16u
#define DNRE_TILE_BUDGET  65536u
#define DNRE_NS_PAIR      0.15


// *******************************************************************************************************
// Computes max(N_p(k_eff)) for p in 1..hi.
static uint64_t dnre_max_ndir(bases_t k_eff, ord_t hi){

    uint64_t mx = 0;
    ord_t p;

    for (p = 1; p <= hi; p++){
        uint64_t np = (uint64_t)sshelp_ndir_order(k_eff, p);
        if (np > mx){
            mx = np;
        }
    }

    return mx;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Unravels a flat C-order linear index into multi-index idx[0..ndim-1].
static inline void dnre_unravel(int64_t lin, int32_t ndim, const int64_t* shape, int64_t* idx){

    int32_t ax;

    for (ax = ndim - 1; ax >= 0; ax--){
        int64_t ext = shape[ax];
        idx[ax] = lin % ext;
        lin /= ext;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Computes dot(idx, strides) for ndim axes.
static inline int64_t dnre_offset_of(int32_t ndim, const int64_t* idx, const int64_t* strides){

    int64_t off = 0;
    int32_t ax;

    for (ax = 0; ax < ndim; ax++){
        off += idx[ax] * strides[ax];
    }

    return off;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Advances a C-order multi-index by 1 step.
static inline void dnre_step(int32_t ndim, const int64_t* shape, int64_t* idx){

    int32_t ax;

    for (ax = ndim - 1; ax >= 0; ax--){
        idx[ax]++;
        if (idx[ax] < shape[ax]){
            return;
        }
        idx[ax] = 0;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Product of shape[0..ndim-1] (1 when ndim == 0). Assumes validated shape.
static int64_t dnre_shape_prod(int32_t ndim, const int64_t* shape){

    int64_t n = 1;
    int32_t ax;

    for (ax = 0; ax < ndim; ax++){
        if (shape[ax] == 0){
            return 0;
        }
        n *= shape[ax];
    }

    return n;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
int oti_rom_build_im_map(const bases_t* pos_eff, bases_t k_eff, bases_t k_F, ord_t top,
                         uint64_t* im_map){

    ord_t p;

    if (k_eff == 0 || top == 0){
        return OTI_OK;
    }

    if (pos_eff == NULL || im_map == NULL || k_eff > k_F){
        return OTI_ERR_ARGUMENT;
    }

    if (sshelp_is_leading(pos_eff, k_eff)){

        for (p = 1; p <= top; p++){
            uint64_t np = (uint64_t)sshelp_ndir_order(k_eff, p);
            uint64_t off_eff = (uint64_t)sshelp_order_offset(k_eff, p);
            uint64_t off_F   = (uint64_t)sshelp_order_offset(k_F, p);
            uint64_t d;

            for (d = 0; d < np; d++){
                im_map[off_eff + d] = off_F + d;
            }
        }

        return OTI_OK;

    }

    {
        size_t mlen = 0;
        ndir_t* tmp = NULL;
        int st = oti_soa_basis_map_size(k_eff, top, &mlen);

        if (st != OTI_OK){
            return st;
        }

        tmp = (ndir_t*)malloc(mlen * sizeof(ndir_t));
        if (tmp == NULL){
            return OTI_ERR_MEMORY;
        }

        st = oti_soa_fill_basis_map(pos_eff, k_eff, k_F, top, tmp);
        if (st == OTI_OK){
            for (p = 1; p <= top; p++){
                uint64_t np = (uint64_t)sshelp_ndir_order(k_eff, p);
                uint64_t off_eff = (uint64_t)sshelp_order_offset(k_eff, p);
                uint64_t off_F   = (uint64_t)sshelp_order_offset(k_F, p);
                uint64_t d;

                for (d = 0; d < np; d++){
                    im_map[off_eff + d] = off_F + (uint64_t)tmp[1u + off_eff + d];
                }
            }
        }

        free(tmp);
        return st;
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Generates all monomials phi[0..N_im_eff-1] for one real point delta[0..k_eff-1].
static void dnre_gen_phi_1pt(bases_t k_eff, ord_t top, const coeff_t* deltas, coeff_t* phi){

    ord_t p;
    bases_t v;

    for (v = 0; v < k_eff; v++){
        phi[v] = deltas[v];
    }

    for (p = 2; p <= top; p++){
        const coeff_t* prev = phi + sshelp_order_offset(k_eff, (ord_t)(p - 1));
        coeff_t* cur        = phi + sshelp_order_offset(k_eff, p);
        uint64_t dst = 0;

        for (v = 0; v < k_eff; v++){
            uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
            coeff_t dv = deltas[v];
            uint64_t idx;

            for (idx = 0; idx < nprev; idx++){
                cur[dst++] = prev[idx] * dv;
            }
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Generates all monomials Phi_tile[N_im_eff x bsz] (row-major, stride-1 along j = 0..bsz-1).
static void dnre_gen_phi_tile(bases_t k_eff, ord_t top, const coeff_t* const* D_ptrs,
                              uint64_t t0, uint64_t bsz, coeff_t* Phi_tile){

    ord_t p;
    bases_t v;
    uint64_t j;

    for (v = 0; v < k_eff; v++){
        const coeff_t* dv = D_ptrs[v] + t0;
        coeff_t* dst = Phi_tile + (uint64_t)v * bsz;
        for (j = 0; j < bsz; j++){
            dst[j] = dv[j];
        }
    }

    for (p = 2; p <= top; p++){
        const coeff_t* prev = Phi_tile + (uint64_t)sshelp_order_offset(k_eff, (ord_t)(p - 1)) * bsz;
        coeff_t* cur        = Phi_tile + (uint64_t)sshelp_order_offset(k_eff, p) * bsz;
        uint64_t dst_d = 0;

        for (v = 0; v < k_eff; v++){
            uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
            const coeff_t* dv = D_ptrs[v] + t0;
            uint64_t idx;

            for (idx = 0; idx < nprev; idx++){
                const coeff_t* ps = prev + idx * bsz;
                coeff_t* cd       = cur + dst_d * bsz;
                for (j = 0; j < bsz; j++){
                    cd[j] = ps[j] * dv[j];
                }
                dst_d++;
            }
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Generates order p (p >= 2) monomials into cur[N_p x bsz] from prev[N_{p-1} x bsz].
static void dnre_gen_phi_order_tile(bases_t k_eff, ord_t p, const coeff_t* const* D_ptrs,
                                    uint64_t t0, uint64_t bsz, const coeff_t* prev, coeff_t* cur){

    bases_t v;
    uint64_t dst_d = 0, j;

    for (v = 0; v < k_eff; v++){
        uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
        const coeff_t* dv = D_ptrs[v] + t0;
        uint64_t idx;

        for (idx = 0; idx < nprev; idx++){
            const coeff_t* ps = prev + idx * bsz;
            coeff_t* cd       = cur + dst_d * bsz;
            for (j = 0; j < bsz; j++){
                cd[j] = ps[j] * dv[j];
            }
            dst_d++;
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Kernel R1: scalar F at 1 real point.
coeff_t oti_rom_eval_scalar_real_1pt_core(coeff_t re, const coeff_t* im, const uint64_t* im_map,
                                          bases_t k_eff, ord_t top, const coeff_t* deltas){

    coeff_t stk[2u * DNRE_STK_MONOS];
    coeff_t* buf = stk;
    coeff_t *prev, *cur;
    uint64_t max_prev;
    coeff_t acc = re;
    ord_t p;
    bases_t v;

    if (top == 0 || k_eff == 0){
        return re;
    }

    // Order 1: phi_1(v) = deltas[v] directly.
    for (v = 0; v < k_eff; v++){
        coeff_t c = im[(im_map != NULL) ? im_map[v] : (uint64_t)v];
        if (c != 0.0){
            acc += c * deltas[v];
        }
    }

    if (top == 1){
        return acc;
    }

    max_prev = dnre_max_ndir(k_eff, (ord_t)(top - 1));
    if (max_prev > DNRE_STK_MONOS){
        buf = (coeff_t*)malloc((size_t)(2u * max_prev) * sizeof(coeff_t));
        if (buf == NULL){
            return NAN;
        }
    }

    prev = buf;
    cur  = buf + max_prev;

    for (v = 0; v < k_eff; v++){
        prev[v] = deltas[v];
    }

    for (p = 2; p <= top; p++){
        uint64_t off_p = (uint64_t)sshelp_order_offset(k_eff, p);
        uint64_t dst = 0;
        int is_last = (p == top);

        for (v = 0; v < k_eff; v++){
            uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
            coeff_t dv = deltas[v];
            uint64_t idx;

            if (is_last){
                for (idx = 0; idx < nprev; idx++){
                    coeff_t c = im[(im_map != NULL) ? im_map[off_p + dst] : (off_p + dst)];
                    if (c != 0.0){
                        acc += c * (prev[idx] * dv);
                    }
                    dst++;
                }
            } else {
                for (idx = 0; idx < nprev; idx++){
                    coeff_t m = prev[idx] * dv;
                    coeff_t c = im[(im_map != NULL) ? im_map[off_p + dst] : (off_p + dst)];
                    cur[dst] = m;
                    if (c != 0.0){
                        acc += c * m;
                    }
                    dst++;
                }
            }
        }

        if (!is_last){
            coeff_t* tmp = prev;
            prev = cur;
            cur  = tmp;
        }
    }

    if (buf != stk){
        free(buf);
    }

    return acc;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    coeff_t              re;
    const coeff_t*       C_eff;
    bases_t              k_eff;
    ord_t                top;
    const coeff_t* const* D_ptrs;
    uint64_t             P;
    uint64_t             max_prev;
    coeff_t*             work;
    coeff_t*             out;
} dnre_r2_arg_t;

static int dnre_r2_chunk(void* raw, int64_t chunk, int32_t worker){

    const dnre_r2_arg_t* a = (const dnre_r2_arg_t*)raw;
    uint64_t t0 = (uint64_t)chunk * DNRE_BP;
    uint64_t bsz = a->P - t0;
    coeff_t acc[DNRE_BP];
    coeff_t stk[2u * DNRE_STK_R2_NP * DNRE_BP];
    coeff_t *buf, *prev, *cur;
    bases_t k_eff = a->k_eff, v;
    ord_t top = a->top, p;
    uint64_t j;

    if (bsz > DNRE_BP){
        bsz = DNRE_BP;
    }

    for (j = 0; j < bsz; j++){
        acc[j] = a->re;
    }

    for (v = 0; v < k_eff; v++){
        coeff_t c = a->C_eff[v];
        if (c != 0.0){
            const coeff_t* dv = a->D_ptrs[v] + t0;
            for (j = 0; j < bsz; j++){
                acc[j] += c * dv[j];
            }
        }
    }

    if (top >= 2){
        if (a->work != NULL){
            buf = a->work + (size_t)worker * (2u * (size_t)a->max_prev * DNRE_BP);
        } else {
            buf = stk;
        }
        prev = buf;
        cur  = buf + a->max_prev * DNRE_BP;

        for (v = 0; v < k_eff; v++){
            const coeff_t* dv = a->D_ptrs[v] + t0;
            coeff_t* pd = prev + (uint64_t)v * bsz;
            for (j = 0; j < bsz; j++){
                pd[j] = dv[j];
            }
        }

        for (p = 2; p <= top; p++){
            uint64_t off_p = (uint64_t)sshelp_order_offset(k_eff, p);
            uint64_t dst = 0;
            int is_last = (p == top);

            for (v = 0; v < k_eff; v++){
                uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
                const coeff_t* dv = a->D_ptrs[v] + t0;
                uint64_t idx;

                if (is_last){
                    for (idx = 0; idx < nprev; idx++){
                        coeff_t c = a->C_eff[off_p + dst];
                        if (c != 0.0){
                            const coeff_t* ps = prev + idx * bsz;
                            for (j = 0; j < bsz; j++){
                                acc[j] += c * (ps[j] * dv[j]);
                            }
                        }
                        dst++;
                    }
                } else {
                    for (idx = 0; idx < nprev; idx++){
                        coeff_t c = a->C_eff[off_p + dst];
                        const coeff_t* ps = prev + idx * bsz;
                        coeff_t* cd       = cur + dst * bsz;
                        if (c != 0.0){
                            for (j = 0; j < bsz; j++){
                                coeff_t m = ps[j] * dv[j];
                                cd[j] = m;
                                acc[j] += c * m;
                            }
                        } else {
                            for (j = 0; j < bsz; j++){
                                cd[j] = ps[j] * dv[j];
                            }
                        }
                        dst++;
                    }
                }
            }

            if (!is_last){
                coeff_t* tmp = prev;
                prev = cur;
                cur  = tmp;
            }
        }
    }

    memcpy(a->out + t0, acc, (size_t)bsz * sizeof(coeff_t));
    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Kernel R2: scalar F at P real points.
int oti_rom_eval_scalar_real_pts_core(coeff_t re, const coeff_t* im, const uint64_t* im_map,
                                      bases_t k_eff, ord_t top, const coeff_t* const* D_ptrs,
                                      uint64_t P, coeff_t* out){

    uint64_t t, N_im_eff, max_prev = 0;
    coeff_t c_stk[DNRE_STK_MONOS];
    const coeff_t* C_eff = im;
    coeff_t* c_own = NULL;
    coeff_t* work = NULL;
    int64_t n_tiles;
    int32_t w;
    int st = OTI_OK;

    if (P == 0){
        return OTI_OK;
    }

    if (top == 0 || k_eff == 0){
        for (t = 0; t < P; t++){
            out[t] = re;
        }
        return OTI_OK;
    }

    if (sshelp_ndir_total_checked(k_eff, top, &N_im_eff) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }

    if (im_map != NULL){
        coeff_t* dst = c_stk;
        if (N_im_eff > DNRE_STK_MONOS){
            c_own = (coeff_t*)malloc((size_t)N_im_eff * sizeof(coeff_t));
            if (c_own == NULL){
                return OTI_ERR_MEMORY;
            }
            dst = c_own;
        }
        for (t = 0; t < N_im_eff; t++){
            dst[t] = im[im_map[t]];
        }
        C_eff = dst;
    }

    n_tiles = oti_exec_nchunks((int64_t)P, (int64_t)DNRE_BP);
    w = oti_exec_plan(NULL, (int64_t)P, (int64_t)DNRE_BP, (double)N_im_eff * 0.25);

    if (top >= 2){
        max_prev = dnre_max_ndir(k_eff, (ord_t)(top - 1));
        if (max_prev > DNRE_STK_R2_NP){
            size_t nslots = (w > 1 && n_tiles >= 2) ? (size_t)w : 1u;
            size_t per_w = (size_t)(2u * max_prev * DNRE_BP);
            if (per_w > SIZE_MAX / nslots || (nslots * per_w) > SIZE_MAX / sizeof(coeff_t)){
                free(c_own);
                return OTI_ERR_MEMORY;
            }
            work = (coeff_t*)malloc(nslots * per_w * sizeof(coeff_t));
            if (work == NULL){
                free(c_own);
                return OTI_ERR_MEMORY;
            }
        }
    }

    {
        dnre_r2_arg_t arg;
        arg.re       = re;
        arg.C_eff    = C_eff;
        arg.k_eff    = k_eff;
        arg.top      = top;
        arg.D_ptrs   = D_ptrs;
        arg.P        = P;
        arg.max_prev = max_prev;
        arg.work     = work;
        arg.out      = out;

        if (w > 1 && n_tiles >= 2){
            oti_ctx run_ctx = *oti_ctx_default();
            run_ctx.exec.nthreads = w;
            st = oti_parallel_for(&run_ctx, n_tiles, dnre_r2_chunk, &arg);
        } else {
            st = oti_serial_for(n_tiles, dnre_r2_chunk, &arg);
        }
    }

    free(work);
    free(c_own);
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    const coeff_t*       C_re;
    const coeff_t*       C_im;
    uint64_t             M;
    bases_t              k_eff;
    ord_t                top;
    uint64_t             N_im_eff;
    const coeff_t* const* D_ptrs;
    uint64_t             P;
    uint64_t             bp;
    int                  full_tile;
    size_t               per_worker;
    uint64_t             max_np;
    coeff_t*             work;
    coeff_t*             out;
} dnre_r3_arg_t;

static int dnre_r3_chunk(void* raw, int64_t chunk, int32_t worker){

    const dnre_r3_arg_t* a = (const dnre_r3_arg_t*)raw;
    uint64_t t0 = (uint64_t)chunk * a->bp;
    uint64_t bsz = a->P - t0;
    uint64_t M = a->M, j;
    coeff_t* Phi = a->work + (size_t)worker * a->per_worker;
    coeff_t* Y_tile = a->out + t0 * M;

    if (bsz > a->bp){
        bsz = a->bp;
    }

    for (j = 0; j < bsz; j++){
        memcpy(Y_tile + j * M, a->C_re, (size_t)M * sizeof(coeff_t));
    }

    if (a->full_tile){

        dnre_gen_phi_tile(a->k_eff, a->top, a->D_ptrs, t0, bsz, Phi);
        oti_dgemm('N', 'T', (int)M, (int)bsz, (int)a->N_im_eff, 1.0,
                  a->C_im, (int)M, Phi, (int)bsz, 1.0, Y_tile, (int)M);

    } else {

        coeff_t* prev = Phi;
        coeff_t* cur  = Phi + a->max_np * a->bp;
        ord_t p;
        bases_t v;

        for (v = 0; v < a->k_eff; v++){
            const coeff_t* dv = a->D_ptrs[v] + t0;
            coeff_t* dst = prev + (uint64_t)v * bsz;
            for (j = 0; j < bsz; j++){
                dst[j] = dv[j];
            }
        }

        oti_dgemm('N', 'T', (int)M, (int)bsz, (int)a->k_eff, 1.0,
                  a->C_im, (int)M, prev, (int)bsz, 1.0, Y_tile, (int)M);

        for (p = 2; p <= a->top; p++){
            uint64_t off_p = (uint64_t)sshelp_order_offset(a->k_eff, p);
            uint64_t Np    = (uint64_t)sshelp_ndir_order(a->k_eff, p);
            coeff_t* tmp;

            dnre_gen_phi_order_tile(a->k_eff, p, a->D_ptrs, t0, bsz, prev, cur);
            oti_dgemm('N', 'T', (int)M, (int)bsz, (int)Np, 1.0,
                      a->C_im + off_p * M, (int)M, cur, (int)bsz, 1.0, Y_tile, (int)M);

            tmp  = prev;
            prev = cur;
            cur  = tmp;
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Kernel R3: array F (M elements) at P real points (OUTER: P x M row-major output).
int oti_rom_eval_real_outer_core(const coeff_t* C_re, const coeff_t* C_im, const uint64_t* im_map,
                                 uint64_t M, bases_t k_eff, ord_t top,
                                 const coeff_t* const* D_ptrs, uint64_t P, coeff_t* out){

    ndir_t N_im_eff = 0;
    uint64_t t;
    int st = OTI_OK;

    if (P == 0 || M == 0){
        return OTI_OK;
    }

    if (top == 0 || k_eff == 0){
        for (t = 0; t < P; t++){
            memcpy(out + t * M, C_re, (size_t)M * sizeof(coeff_t));
        }
        return OTI_OK;
    }

    if (M == 1){
        return oti_rom_eval_scalar_real_pts_core(C_re[0], C_im, im_map, k_eff, top, D_ptrs, P, out);
    }

    if (sshelp_ndir_total_checked(k_eff, top, &N_im_eff) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }

    if (P == 1){
        coeff_t phi_stk[DNRE_STK_PHI1];
        coeff_t* phi = phi_stk;
        coeff_t d1_stk[64];
        coeff_t* d1 = d1_stk;
        bases_t v;

        if (k_eff > 64){
            d1 = (coeff_t*)malloc((size_t)k_eff * sizeof(coeff_t));
            if (d1 == NULL){
                return OTI_ERR_MEMORY;
            }
        }
        if ((uint64_t)N_im_eff > DNRE_STK_PHI1){
            phi = (coeff_t*)malloc((size_t)N_im_eff * sizeof(coeff_t));
            if (phi == NULL){
                if (d1 != d1_stk){ free(d1); }
                return OTI_ERR_MEMORY;
            }
        }

        for (v = 0; v < k_eff; v++){
            d1[v] = D_ptrs[v][0];
        }

        dnre_gen_phi_1pt(k_eff, top, d1, phi);
        memcpy(out, C_re, (size_t)M * sizeof(coeff_t));

        if (im_map == NULL && oti_lapack_fits(M) && oti_lapack_fits((uint64_t)N_im_eff)){
            oti_dgemv('N', (int)M, (int)N_im_eff, 1.0, C_im, (int)M, phi, 1, 1.0, out, 1);
        } else {
            uint64_t d, e;
            int use_axpy = (M >= 32 && oti_lapack_fits(M));
            for (d = 0; d < (uint64_t)N_im_eff; d++){
                coeff_t m = phi[d];
                if (m != 0.0){
                    const coeff_t* col = C_im + ((im_map != NULL) ? im_map[d] : d) * M;
                    if (use_axpy){
                        oti_daxpy((int)M, m, col, 1, out, 1);
                    } else {
                        for (e = 0; e < M; e++){
                            out[e] += col[e] * m;
                        }
                    }
                }
            }
        }

        if (phi != phi_stk){ free(phi); }
        if (d1 != d1_stk){ free(d1); }
        return OTI_OK;
    }

    if (im_map != NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (!oti_lapack_fits(M) || !oti_lapack_fits((uint64_t)N_im_eff)){
        return OTI_ERR_SIZE;
    }

    {
        int full_tile = ((uint64_t)N_im_eff <= DNRE_TILE_BUDGET);
        uint64_t max_np = full_tile ? 0u : dnre_max_ndir(k_eff, top);
        uint64_t bp = full_tile
                    ? (DNRE_TILE_BUDGET / (uint64_t)N_im_eff)
                    : (DNRE_TILE_BUDGET / (2u * max_np));
        size_t per_worker, nslots;
        int64_t n_tiles;
        int32_t w;
        coeff_t* work;
        dnre_r3_arg_t arg;

        if (bp > DNRE_BP){ bp = DNRE_BP; }
        if (bp < 1u){ bp = 1u; }
        if (bp > P){ bp = P; }

        per_worker = full_tile
                   ? ((size_t)N_im_eff * (size_t)bp)
                   : (2u * (size_t)max_np * (size_t)bp);

        n_tiles = oti_exec_nchunks((int64_t)P, (int64_t)bp);
        w = oti_exec_plan(NULL, (int64_t)P, (int64_t)bp,
                          (double)M * (double)N_im_eff * DNRE_NS_PAIR);
        nslots = (w > 1 && n_tiles >= 2) ? (size_t)w : 1u;

        if (per_worker > SIZE_MAX / nslots || (nslots * per_worker) > SIZE_MAX / sizeof(coeff_t)){
            return OTI_ERR_MEMORY;
        }
        work = (coeff_t*)malloc(nslots * per_worker * sizeof(coeff_t));
        if (work == NULL){
            return OTI_ERR_MEMORY;
        }

        arg.C_re       = C_re;
        arg.C_im       = C_im;
        arg.M          = M;
        arg.k_eff      = k_eff;
        arg.top        = top;
        arg.N_im_eff   = (uint64_t)N_im_eff;
        arg.D_ptrs     = D_ptrs;
        arg.P          = P;
        arg.bp         = bp;
        arg.full_tile  = full_tile;
        arg.per_worker = per_worker;
        arg.max_np     = max_np;
        arg.work       = work;
        arg.out        = out;

        if (w > 1 && n_tiles >= 2){
            oti_ctx run_ctx = *oti_ctx_default();
            run_ctx.exec.nthreads = w;
            st = oti_parallel_for_blas(&run_ctx, n_tiles, dnre_r3_chunk, &arg);
        } else {
            st = oti_serial_for(n_tiles, dnre_r3_chunk, &arg);
        }

        free(work);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    const coeff_t*       F_data;
    int64_t              F_bstride;
    const int64_t*       F_strides;
    const uint64_t*      im_map;
    bases_t              k_eff;
    ord_t                top;
    const coeff_t* const* D_ptrs;
    const int64_t*       D_strides;
    int32_t              ndim_out;
    const int64_t*       shape_out;
    int64_t              N_tot;
    uint64_t             max_prev;
    coeff_t*             work;
    coeff_t*             out;
} dnre_r4_arg_t;

static int dnre_r4_chunk(void* raw, int64_t chunk, int32_t worker){

    const dnre_r4_arg_t* a = (const dnre_r4_arg_t*)raw;
    int64_t t0 = chunk * (int64_t)DNRE_BP;
    uint64_t bsz = (uint64_t)(a->N_tot - t0);
    int32_t ndim = a->ndim_out;
    bases_t k_eff = a->k_eff, v;
    ord_t top = a->top, p;
    int64_t idx_nd[OTI_ND_MAXDIM];
    int64_t f_off[DNRE_BP];
    coeff_t acc[DNRE_BP];
    coeff_t d_stk[64u * DNRE_BP];
    coeff_t* d_tile = d_stk;
    coeff_t p_stk[2u * DNRE_STK_R2_NP * DNRE_BP];
    coeff_t *pbuf = NULL, *prev = NULL, *cur = NULL;
    uint64_t j;

    if (bsz > DNRE_BP){
        bsz = DNRE_BP;
    }

    if (top > 0 && k_eff > 64){
        d_tile = a->work + (size_t)worker * ((size_t)(k_eff + 2u * a->max_prev) * DNRE_BP);
    }

    // Gather F offsets and delta tile.
    if (ndim == 0){
        f_off[0] = 0;
        for (v = 0; v < k_eff; v++){
            d_tile[(uint64_t)v * bsz] = a->D_ptrs[v][0];
        }
    } else {
        int32_t last = ndim - 1;
        dnre_unravel(t0, ndim, a->shape_out, idx_nd);
        if (idx_nd[last] + (int64_t)bsz <= a->shape_out[last]){
            int64_t f_base = dnre_offset_of(ndim, idx_nd, a->F_strides);
            int64_t f_st   = a->F_strides[last];
            for (j = 0; j < bsz; j++){
                f_off[j] = f_base + (int64_t)j * f_st;
            }
            for (v = 0; v < k_eff; v++){
                const int64_t* dst_st = a->D_strides + (size_t)v * (size_t)ndim;
                int64_t d_base = dnre_offset_of(ndim, idx_nd, dst_st);
                int64_t d_st   = dst_st[last];
                const coeff_t* dp = a->D_ptrs[v] + d_base;
                coeff_t* dt       = d_tile + (uint64_t)v * bsz;
                for (j = 0; j < bsz; j++){
                    dt[j] = dp[(int64_t)j * d_st];
                }
            }
        } else {
            for (j = 0; j < bsz; j++){
                f_off[j] = dnre_offset_of(ndim, idx_nd, a->F_strides);
                for (v = 0; v < k_eff; v++){
                    const int64_t* dst_st = a->D_strides + (size_t)v * (size_t)ndim;
                    d_tile[(uint64_t)v * bsz + j] = a->D_ptrs[v][dnre_offset_of(ndim, idx_nd, dst_st)];
                }
                if (j + 1 < bsz){
                    dnre_step(ndim, a->shape_out, idx_nd);
                }
            }
        }
    }

    for (j = 0; j < bsz; j++){
        acc[j] = a->F_data[f_off[j]];
    }

    if (top > 0 && k_eff > 0){
        for (v = 0; v < k_eff; v++){
            uint64_t src_im = (a->im_map != NULL) ? a->im_map[v] : (uint64_t)v;
            const coeff_t* blk = a->F_data + (1 + (int64_t)src_im) * a->F_bstride;
            const coeff_t* dv  = d_tile + (uint64_t)v * bsz;
            for (j = 0; j < bsz; j++){
                coeff_t c = blk[f_off[j]];
                if (c != 0.0){
                    acc[j] += c * dv[j];
                }
            }
        }

        if (top >= 2){
            if (a->work != NULL && a->max_prev > DNRE_STK_R2_NP){
                size_t d_off = (k_eff > 64) ? (size_t)k_eff * DNRE_BP : 0u;
                pbuf = a->work + (size_t)worker * (((k_eff > 64) ? (size_t)k_eff : 0u)
                       + (size_t)(2u * a->max_prev)) * DNRE_BP + d_off;
            } else {
                pbuf = p_stk;
            }
            prev = pbuf;
            cur  = pbuf + a->max_prev * DNRE_BP;

            memcpy(prev, d_tile, (size_t)k_eff * (size_t)bsz * sizeof(coeff_t));

            for (p = 2; p <= top; p++){
                uint64_t off_p = (uint64_t)sshelp_order_offset(k_eff, p);
                uint64_t dst = 0;
                int is_last = (p == top);

                for (v = 0; v < k_eff; v++){
                    uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
                    const coeff_t* dv = d_tile + (uint64_t)v * bsz;
                    uint64_t idx;

                    for (idx = 0; idx < nprev; idx++){
                        uint64_t src_im = (a->im_map != NULL) ? a->im_map[off_p + dst] : (off_p + dst);
                        const coeff_t* blk = a->F_data + (1 + (int64_t)src_im) * a->F_bstride;
                        const coeff_t* ps  = prev + idx * bsz;

                        if (is_last){
                            for (j = 0; j < bsz; j++){
                                coeff_t c = blk[f_off[j]];
                                if (c != 0.0){
                                    acc[j] += c * (ps[j] * dv[j]);
                                }
                            }
                        } else {
                            coeff_t* cd = cur + dst * bsz;
                            for (j = 0; j < bsz; j++){
                                coeff_t m = ps[j] * dv[j];
                                coeff_t c = blk[f_off[j]];
                                cd[j] = m;
                                if (c != 0.0){
                                    acc[j] += c * m;
                                }
                            }
                        }
                        dst++;
                    }
                }

                if (!is_last){
                    coeff_t* tmp = prev;
                    prev = cur;
                    cur  = tmp;
                }
            }
        }
    }

    memcpy(a->out + t0, acc, (size_t)bsz * sizeof(coeff_t));
    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Kernel R4: array F evaluated elementwise against broadcast real deltas.
int oti_rom_eval_real_elem_core(const coeff_t* F_data, int64_t F_bstride, const int64_t* F_strides,
                                const uint64_t* im_map, bases_t k_eff, ord_t top,
                                const coeff_t* const* D_ptrs, const int64_t* D_strides,
                                int32_t ndim_out, const int64_t* shape_out, coeff_t* out){

    int64_t N_tot = dnre_shape_prod(ndim_out, shape_out);
    uint64_t max_prev = 0;
    size_t per_worker = 0;
    coeff_t* work = NULL;
    int64_t n_tiles;
    int32_t w;
    dnre_r4_arg_t arg;
    int st;

    if (N_tot == 0){
        return OTI_OK;
    }

    n_tiles = oti_exec_nchunks(N_tot, (int64_t)DNRE_BP);
    w = oti_exec_plan(NULL, N_tot, (int64_t)DNRE_BP,
                      (double)(1u + ((k_eff > 0 && top > 0) ? sshelp_ndir_total(k_eff, top) : 0u)) * 0.5);

    if (top > 0 && k_eff > 64){
        per_worker += (size_t)k_eff * DNRE_BP;
    }
    if (top >= 2 && k_eff > 0){
        max_prev = dnre_max_ndir(k_eff, (ord_t)(top - 1));
        if (max_prev > DNRE_STK_R2_NP){
            per_worker += (size_t)(2u * max_prev) * DNRE_BP;
        }
    }

    if (per_worker > 0){
        size_t nslots = (w > 1 && n_tiles >= 2) ? (size_t)w : 1u;
        if (per_worker > SIZE_MAX / nslots || (nslots * per_worker) > SIZE_MAX / sizeof(coeff_t)){
            return OTI_ERR_MEMORY;
        }
        work = (coeff_t*)malloc(nslots * per_worker * sizeof(coeff_t));
        if (work == NULL){
            return OTI_ERR_MEMORY;
        }
    }

    arg.F_data    = F_data;
    arg.F_bstride = F_bstride;
    arg.F_strides = F_strides;
    arg.im_map    = im_map;
    arg.k_eff     = k_eff;
    arg.top       = top;
    arg.D_ptrs    = D_ptrs;
    arg.D_strides = D_strides;
    arg.ndim_out  = ndim_out;
    arg.shape_out = shape_out;
    arg.N_tot     = N_tot;
    arg.max_prev  = max_prev;
    arg.work      = work;
    arg.out       = out;

    if (w > 1 && n_tiles >= 2){
        oti_ctx run_ctx = *oti_ctx_default();
        run_ctx.exec.nthreads = w;
        st = oti_parallel_for(&run_ctx, n_tiles, dnre_r4_chunk, &arg);
    } else {
        st = oti_serial_for(n_tiles, dnre_r4_chunk, &arg);
    }

    free(work);
    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Computes mono_act[0..N_im_eff-1] and max_act over all monomials of orders 1..top.
static ord_t dnre_build_mono_act(bases_t k_eff, ord_t top, const ord_t* D_act, ord_t trc_out,
                                 ord_t* mono_act){

    ord_t max_act = 0, p;
    bases_t v;

    for (v = 0; v < k_eff; v++){
        ord_t a = (D_act[v] < trc_out) ? D_act[v] : trc_out;
        mono_act[v] = a;
        if (a > max_act){
            max_act = a;
        }
    }

    for (p = 2; p <= top; p++){
        const ord_t* prev = mono_act + sshelp_order_offset(k_eff, (ord_t)(p - 1));
        ord_t* cur        = mono_act + sshelp_order_offset(k_eff, p);
        uint64_t dst = 0;

        for (v = 0; v < k_eff; v++){
            uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
            unsigned dv = (unsigned)D_act[v];
            uint64_t idx;

            for (idx = 0; idx < nprev; idx++){
                unsigned sum = (unsigned)prev[idx] + dv;
                ord_t a = (sum < (unsigned)trc_out) ? (ord_t)sum : trc_out;
                cur[dst++] = a;
                if (a > max_act){
                    max_act = a;
                }
            }
        }
    }

    return max_act;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Contracts one order's Phi_cur[N_out_act x (Np * bsz)] with C_slice[M x Np] into out.
static void dnre_oti_contract(const coeff_t* C_slice, const uint64_t* im_map, uint64_t off_p,
                              uint64_t M, uint64_t Np, uint64_t N_out_act,
                              const coeff_t* Phi_slice, uint64_t bsz, uint64_t t0, uint64_t P,
                              coeff_t* out){

    uint64_t b, d, j;
    uint64_t PM = P * M;

    if (M == 1){
        for (b = 0; b < N_out_act; b++){
            const coeff_t* Phi_b = Phi_slice + b * (Np * bsz);
            coeff_t* Y_b = out + b * P + t0;
            for (d = 0; d < Np; d++){
                coeff_t c = C_slice[(im_map != NULL) ? im_map[off_p + d] : d];
                if (c != 0.0){
                    const coeff_t* pd = Phi_b + d * bsz;
                    for (j = 0; j < bsz; j++){
                        Y_b[j] += c * pd[j];
                    }
                }
            }
        }
    } else if (bsz == 1){
        for (b = 0; b < N_out_act; b++){
            const coeff_t* Phi_b = Phi_slice + b * Np;
            coeff_t* Y_b = out + b * PM + t0 * M;
            oti_dgemv('N', (int)M, (int)Np, 1.0, C_slice, (int)M, Phi_b, 1, 1.0, Y_b, 1);
        }
    } else {
        for (b = 0; b < N_out_act; b++){
            const coeff_t* Phi_b = Phi_slice + b * (Np * bsz);
            coeff_t* Y_b = out + b * PM + t0 * M;
            oti_dgemm('N', 'T', (int)M, (int)bsz, (int)Np, 1.0,
                      C_slice, (int)M, Phi_b, (int)bsz, 1.0, Y_b, (int)M);
        }
    }

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    const coeff_t*        C_im;
    const uint64_t*       im_map;
    uint64_t              M;
    bases_t               k_eff;
    ord_t                 top;
    uint64_t              N_im_eff;
    const coeff_t* const* D_ptrs;
    const ord_t*          D_act;
    const ord_t*          mono_act;
    uint64_t              P;
    bases_t               ku;
    ord_t                 trc_out;
    uint64_t              N_out_act;
    uint64_t              bp;
    int                   full_tile;
    uint64_t              max_np;
    size_t                per_worker;
    coeff_t*              work;
    coeff_t*              out;
    dhelpl_t              dhl;
} dnre_o_arg_t;

static int dnre_o_chunk(void* raw, int64_t chunk, int32_t worker){

    const dnre_o_arg_t* a = (const dnre_o_arg_t*)raw;
    uint64_t t0 = (uint64_t)chunk * a->bp;
    uint64_t bsz = a->P - t0;
    uint64_t N_out_act = a->N_out_act;
    bases_t k_eff = a->k_eff, ku = a->ku, v;
    ord_t top = a->top, trc_out = a->trc_out, p;
    coeff_t* buf = a->work + (size_t)worker * a->per_worker;
    oti_basis_map_t id_map;
    uint64_t b;

    if (bsz > a->bp){
        bsz = a->bp;
    }

    id_map.kind   = OTI_META_DENSE;
    id_map.nbases = ku;
    id_map.top    = trc_out;
    id_map.map    = NULL;

    if (a->full_tile){

        uint64_t N_im = a->N_im_eff;
        uint64_t s_phi = N_im * bsz;

        // Order 1: copy blocks 0..nb_v-1 from each D_ptrs[v], zero remaining blocks up to N_out_act.
        for (v = 0; v < k_eff; v++){
            uint64_t nb_v = 1u + (uint64_t)sshelp_ndir_total(ku, a->mono_act[v]);
            for (b = 0; b < nb_v; b++){
                memcpy(buf + (b * N_im + (uint64_t)v) * bsz,
                       a->D_ptrs[v] + b * a->P + t0,
                       (size_t)bsz * sizeof(coeff_t));
            }
            for (b = nb_v; b < N_out_act; b++){
                memset(buf + (b * N_im + (uint64_t)v) * bsz, 0, (size_t)bsz * sizeof(coeff_t));
            }
        }

        // Orders 2..top: colex recurrence via oti_soa_mul_acc.
        for (p = 2; p <= top; p++){
            uint64_t off_prev = (uint64_t)sshelp_order_offset(k_eff, (ord_t)(p - 1));
            uint64_t off_p    = (uint64_t)sshelp_order_offset(k_eff, p);
            uint64_t dst = 0;

            for (v = 0; v < k_eff; v++){
                uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
                ord_t dv_act   = (a->D_act[v] < trc_out) ? a->D_act[v] : trc_out;
                const coeff_t* D_v = a->D_ptrs[v] + t0;
                uint64_t idx;

                for (idx = 0; idx < nprev; idx++){
                    uint64_t d_prev = off_prev + idx;
                    uint64_t d_cur  = off_p + dst;
                    coeff_t* R_ptr  = buf + d_cur * bsz;

                    for (b = 0; b < N_out_act; b++){
                        memset(R_ptr + b * s_phi, 0, (size_t)bsz * sizeof(coeff_t));
                    }

                    oti_soa_mul_acc(buf + d_prev * bsz, (int64_t)s_phi, &id_map, 0, 0,
                                    a->mono_act[d_prev],
                                    D_v, (int64_t)a->P, &id_map, 0, dv_act,
                                    R_ptr, (int64_t)s_phi, ku, trc_out, (int64_t)bsz,
                                    NULL, a->dhl);
                    dst++;
                }
            }
        }

        dnre_oti_contract(a->C_im, a->im_map, 0, a->M, N_im, N_out_act,
                          buf, bsz, t0, a->P, a->out);

    } else {

        uint64_t s_phi = a->max_np * bsz;
        coeff_t* prev = buf;
        coeff_t* cur  = buf + N_out_act * s_phi;

        for (v = 0; v < k_eff; v++){
            uint64_t nb_v = 1u + (uint64_t)sshelp_ndir_total(ku, a->mono_act[v]);
            for (b = 0; b < nb_v; b++){
                memcpy(prev + (b * a->max_np + (uint64_t)v) * bsz,
                       a->D_ptrs[v] + b * a->P + t0,
                       (size_t)bsz * sizeof(coeff_t));
            }
            for (b = nb_v; b < N_out_act; b++){
                memset(prev + (b * a->max_np + (uint64_t)v) * bsz, 0, (size_t)bsz * sizeof(coeff_t));
            }
        }

        // Contract order 1 (stride inside prev is max_np * bsz, active cols = k_eff).
        for (b = 0; b < N_out_act; b++){
            const coeff_t* Phi_b = prev + b * s_phi;
            if (a->M == 1){
                coeff_t* Y_b = a->out + b * a->P + t0;
                uint64_t d, j;
                for (d = 0; d < (uint64_t)k_eff; d++){
                    coeff_t c = a->C_im[(a->im_map != NULL) ? a->im_map[d] : d];
                    if (c != 0.0){
                        const coeff_t* pd = Phi_b + d * bsz;
                        for (j = 0; j < bsz; j++){
                            Y_b[j] += c * pd[j];
                        }
                    }
                }
            } else if (bsz == 1){
                coeff_t* Y_b = a->out + b * (a->P * a->M) + t0 * a->M;
                oti_dgemv('N', (int)a->M, (int)k_eff, 1.0, a->C_im, (int)a->M,
                          Phi_b, 1, 1.0, Y_b, 1);
            } else {
                coeff_t* Y_b = a->out + b * (a->P * a->M) + t0 * a->M;
                oti_dgemm('N', 'T', (int)a->M, (int)bsz, (int)k_eff, 1.0,
                          a->C_im, (int)a->M, Phi_b, (int)bsz, 1.0, Y_b, (int)a->M);
            }
        }

        for (p = 2; p <= top; p++){
            uint64_t off_prev = (uint64_t)sshelp_order_offset(k_eff, (ord_t)(p - 1));
            uint64_t off_p    = (uint64_t)sshelp_order_offset(k_eff, p);
            uint64_t Np       = (uint64_t)sshelp_ndir_order(k_eff, p);
            uint64_t dst = 0;
            coeff_t* tmp;

            for (v = 0; v < k_eff; v++){
                uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
                ord_t dv_act   = (a->D_act[v] < trc_out) ? a->D_act[v] : trc_out;
                const coeff_t* D_v = a->D_ptrs[v] + t0;
                uint64_t idx;

                for (idx = 0; idx < nprev; idx++){
                    coeff_t* R_ptr = cur + dst * bsz;
                    for (b = 0; b < N_out_act; b++){
                        memset(R_ptr + b * s_phi, 0, (size_t)bsz * sizeof(coeff_t));
                    }
                    oti_soa_mul_acc(prev + idx * bsz, (int64_t)s_phi, &id_map, 0, 0,
                                    a->mono_act[off_prev + idx],
                                    D_v, (int64_t)a->P, &id_map, 0, dv_act,
                                    R_ptr, (int64_t)s_phi, ku, trc_out, (int64_t)bsz,
                                    NULL, a->dhl);
                    dst++;
                }
            }

            for (b = 0; b < N_out_act; b++){
                const coeff_t* Phi_b = cur + b * s_phi;
                if (a->M == 1){
                    coeff_t* Y_b = a->out + b * a->P + t0;
                    uint64_t d, j;
                    for (d = 0; d < Np; d++){
                        coeff_t c = a->C_im[(a->im_map != NULL) ? a->im_map[off_p + d] : (off_p + d)];
                        if (c != 0.0){
                            const coeff_t* pd = Phi_b + d * bsz;
                            for (j = 0; j < bsz; j++){
                                Y_b[j] += c * pd[j];
                            }
                        }
                    }
                } else if (bsz == 1){
                    coeff_t* Y_b = a->out + b * (a->P * a->M) + t0 * a->M;
                    oti_dgemv('N', (int)a->M, (int)Np, 1.0, a->C_im + off_p * a->M, (int)a->M,
                              Phi_b, 1, 1.0, Y_b, 1);
                } else {
                    coeff_t* Y_b = a->out + b * (a->P * a->M) + t0 * a->M;
                    oti_dgemm('N', 'T', (int)a->M, (int)bsz, (int)Np, 1.0,
                              a->C_im + off_p * a->M, (int)a->M, Phi_b, (int)bsz, 1.0, Y_b, (int)a->M);
                }
            }

            tmp  = prev;
            prev = cur;
            cur  = tmp;
        }

    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Kernels O1/O2: scalar or M-element array F evaluated at P OTI points (OUTER).
int oti_rom_eval_oti_outer_core(const coeff_t* C_re, const coeff_t* C_im, const uint64_t* im_map,
                                uint64_t M, bases_t k_eff, ord_t top,
                                const coeff_t* const* D_ptrs, const ord_t* D_act, uint64_t P,
                                bases_t ku, ord_t trc_out, coeff_t* out, ord_t* out_act,
                                dhelpl_t dhl){

    ndir_t nimag_out = 0, N_im_eff = 0, nimag_act = 0;
    uint64_t N_out, N_out_act, PM, t;
    ord_t ma_stk[DNRE_STK_MONOS];
    ord_t* mono_act = ma_stk;
    ord_t max_act;
    int st = OTI_OK;

    if (sshelp_ndir_total_checked(ku, trc_out, &nimag_out) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }
    N_out = 1u + (uint64_t)nimag_out;

    if (P == 0 || M == 0){
        if (out_act != NULL){ *out_act = 0; }
        return OTI_OK;
    }

    if (M > UINT64_MAX / P){
        return OTI_ERR_MEMORY;
    }
    PM = P * M;

    // Pre-fill real block with replicated C_re and zero all imaginary blocks.
    for (t = 0; t < P; t++){
        memcpy(out + t * M, C_re, (size_t)M * sizeof(coeff_t));
    }
    if (N_out > 1u){
        memset(out + PM, 0, (size_t)(N_out - 1u) * (size_t)PM * sizeof(coeff_t));
    }

    if (top == 0 || k_eff == 0){
        if (out_act != NULL){ *out_act = 0; }
        return OTI_OK;
    }

    if (M > 1u && im_map != NULL){
        return OTI_ERR_ARGUMENT;
    }

    if (sshelp_ndir_total_checked(k_eff, top, &N_im_eff) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }

    if (M > 1u && (!oti_lapack_fits(M) || !oti_lapack_fits((uint64_t)N_im_eff))){
        return OTI_ERR_SIZE;
    }

    if ((uint64_t)N_im_eff > DNRE_STK_MONOS){
        mono_act = (ord_t*)malloc((size_t)N_im_eff * sizeof(ord_t));
        if (mono_act == NULL){
            return OTI_ERR_MEMORY;
        }
    }

    max_act = dnre_build_mono_act(k_eff, top, D_act, trc_out, mono_act);
    if (out_act != NULL){
        *out_act = max_act;
    }

    sshelp_ndir_total_checked(ku, max_act, &nimag_act);
    N_out_act = 1u + (uint64_t)nimag_act;

    {
        int full_tile = ((uint64_t)N_im_eff <= DNRE_TILE_BUDGET / N_out_act);
        uint64_t max_np = full_tile ? 0u : dnre_max_ndir(k_eff, top);
        uint64_t denom  = full_tile ? ((uint64_t)N_im_eff * N_out_act) : (2u * max_np * N_out_act);
        uint64_t bp     = (denom > 0u && denom <= DNRE_TILE_BUDGET) ? (DNRE_TILE_BUDGET / denom) : 1u;
        size_t per_worker, nslots;
        int64_t n_tiles;
        int32_t w;
        coeff_t* work;
        dnre_o_arg_t arg;

        if (bp > DNRE_BP){ bp = DNRE_BP; }
        if (bp < 1u){ bp = 1u; }
        if (bp > P){ bp = P; }

        per_worker = (size_t)denom * (size_t)bp;
        n_tiles = oti_exec_nchunks((int64_t)P, (int64_t)bp);
        w = oti_exec_plan(NULL, (int64_t)P, (int64_t)bp,
                          (double)N_im_eff * (double)N_out_act * (double)(M + 1u) * DNRE_NS_PAIR);
        nslots = (w > 1 && n_tiles >= 2) ? (size_t)w : 1u;

        if (per_worker > SIZE_MAX / nslots || (nslots * per_worker) > SIZE_MAX / sizeof(coeff_t)){
            if (mono_act != ma_stk){ free(mono_act); }
            return OTI_ERR_MEMORY;
        }
        work = (coeff_t*)malloc(nslots * per_worker * sizeof(coeff_t));
        if (work == NULL){
            if (mono_act != ma_stk){ free(mono_act); }
            return OTI_ERR_MEMORY;
        }

        arg.C_im       = C_im;
        arg.im_map     = im_map;
        arg.M          = M;
        arg.k_eff      = k_eff;
        arg.top        = top;
        arg.N_im_eff   = (uint64_t)N_im_eff;
        arg.D_ptrs     = D_ptrs;
        arg.D_act      = D_act;
        arg.mono_act   = mono_act;
        arg.P          = P;
        arg.ku         = ku;
        arg.trc_out    = trc_out;
        arg.N_out_act  = N_out_act;
        arg.bp         = bp;
        arg.full_tile  = full_tile;
        arg.max_np     = max_np;
        arg.per_worker = per_worker;
        arg.work       = work;
        arg.out        = out;
        arg.dhl        = dhl;

        if (w > 1 && n_tiles >= 2){
            oti_ctx run_ctx = *oti_ctx_default();
            run_ctx.exec.nthreads = w;
            if (M == 1u){
                st = oti_parallel_for(&run_ctx, n_tiles, dnre_o_chunk, &arg);
            } else {
                st = oti_parallel_for_blas(&run_ctx, n_tiles, dnre_o_chunk, &arg);
            }
        } else {
            st = oti_serial_for(n_tiles, dnre_o_chunk, &arg);
        }

        free(work);
    }

    if (mono_act != ma_stk){
        free(mono_act);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
typedef struct {
    const coeff_t*        F_data;
    int64_t               F_bstride;
    const int64_t*        F_strides;
    const uint64_t*       im_map;
    bases_t               k_eff;
    ord_t                 top;
    const coeff_t* const* D_ptrs;
    const int64_t*        D_bstrides;
    const int64_t*        D_strides;
    const ord_t*          D_act;
    const ord_t*          mono_act;
    int32_t               ndim_out;
    const int64_t*        shape_out;
    int64_t               N_tot;
    bases_t               ku;
    ord_t                 trc_out;
    uint64_t              N_out_act;
    uint64_t              bp;
    uint64_t              max_np;
    size_t                per_worker;
    coeff_t*              work;
    coeff_t*              out;
    dhelpl_t              dhl;
} dnre_o3_arg_t;

static int dnre_o3_chunk(void* raw, int64_t chunk, int32_t worker){

    const dnre_o3_arg_t* a = (const dnre_o3_arg_t*)raw;
    int64_t t0 = chunk * (int64_t)a->bp;
    uint64_t bsz = (uint64_t)(a->N_tot - t0);
    int32_t ndim = a->ndim_out;
    bases_t k_eff = a->k_eff, ku = a->ku, v;
    ord_t top = a->top, trc_out = a->trc_out, p;
    uint64_t N_out_act = a->N_out_act, max_np = a->max_np;
    int64_t idx_nd[OTI_ND_MAXDIM];
    int64_t f_off[DNRE_BP];
    coeff_t* buf = a->work + (size_t)worker * a->per_worker;
    coeff_t* d_tile = buf;
    coeff_t* prev = buf + (size_t)k_eff * N_out_act * (size_t)a->bp;
    coeff_t* cur  = prev + (size_t)N_out_act * (size_t)max_np * (size_t)a->bp;
    uint64_t s_phi, j, b;
    oti_basis_map_t id_map;

    if (bsz > a->bp){
        bsz = a->bp;
    }

    s_phi = max_np * bsz;
    id_map.kind   = OTI_META_DENSE;
    id_map.nbases = ku;
    id_map.top    = trc_out;
    id_map.map    = NULL;

    // Gather F offsets and D tiles: d_tile for v is at d_tile + v * (N_out_act * bsz), stride bsz.
    if (ndim == 0){
        f_off[0] = 0;
        for (v = 0; v < k_eff; v++){
            uint64_t nb_v = 1u + (uint64_t)sshelp_ndir_total(ku, a->mono_act[v]);
            coeff_t* dv_buf = d_tile + (uint64_t)v * N_out_act * bsz;
            for (b = 0; b < nb_v; b++){
                dv_buf[b * bsz] = a->D_ptrs[v][(int64_t)b * a->D_bstrides[v]];
            }
            for (b = nb_v; b < N_out_act; b++){
                dv_buf[b * bsz] = 0.0;
            }
        }
    } else {
        dnre_unravel(t0, ndim, a->shape_out, idx_nd);
        for (j = 0; j < bsz; j++){
            f_off[j] = dnre_offset_of(ndim, idx_nd, a->F_strides);
            for (v = 0; v < k_eff; v++){
                const int64_t* dst_st = a->D_strides + (size_t)v * (size_t)ndim;
                int64_t doff = dnre_offset_of(ndim, idx_nd, dst_st);
                uint64_t nb_v = 1u + (uint64_t)sshelp_ndir_total(ku, a->mono_act[v]);
                coeff_t* dv_buf = d_tile + (uint64_t)v * N_out_act * bsz;
                for (b = 0; b < nb_v; b++){
                    dv_buf[b * bsz + j] = a->D_ptrs[v][(int64_t)b * a->D_bstrides[v] + doff];
                }
                for (b = nb_v; b < N_out_act; b++){
                    dv_buf[b * bsz + j] = 0.0;
                }
            }
            if (j + 1 < bsz){
                dnre_step(ndim, a->shape_out, idx_nd);
            }
        }
    }

    // Write real part of F into block 0 of out.
    for (j = 0; j < bsz; j++){
        a->out[t0 + (int64_t)j] = a->F_data[f_off[j]];
    }

    if (top == 0 || k_eff == 0){
        return OTI_OK;
    }

    // Order 1: seed prev and accumulate into out.
    for (v = 0; v < k_eff; v++){
        uint64_t nb_v = 1u + (uint64_t)sshelp_ndir_total(ku, a->mono_act[v]);
        uint64_t src_im = (a->im_map != NULL) ? a->im_map[v] : (uint64_t)v;
        const coeff_t* f_blk = a->F_data + (1 + (int64_t)src_im) * a->F_bstride;
        const coeff_t* dv_buf = d_tile + (uint64_t)v * N_out_act * bsz;

        for (b = 0; b < nb_v; b++){
            const coeff_t* src = dv_buf + b * bsz;
            coeff_t* dst = prev + (b * max_np + (uint64_t)v) * bsz;
            coeff_t* out_b = a->out + (int64_t)b * a->N_tot + t0;
            if (top >= 2){
                memcpy(dst, src, (size_t)bsz * sizeof(coeff_t));
            }
            for (j = 0; j < bsz; j++){
                coeff_t c = f_blk[f_off[j]];
                if (c != 0.0){
                    out_b[j] += c * src[j];
                }
            }
        }
    }

    for (p = 2; p <= top; p++){
        uint64_t off_prev = (uint64_t)sshelp_order_offset(k_eff, (ord_t)(p - 1));
        uint64_t off_p    = (uint64_t)sshelp_order_offset(k_eff, p);
        uint64_t dst_d = 0;
        int is_last = (p == top);

        for (v = 0; v < k_eff; v++){
            uint64_t nprev = (uint64_t)sshelp_ndir_order((bases_t)(v + 1), (ord_t)(p - 1));
            const coeff_t* dv_buf = d_tile + (uint64_t)v * N_out_act * bsz;
            ord_t dv_act = (a->D_act[v] < trc_out) ? a->D_act[v] : trc_out;
            uint64_t idx;

            for (idx = 0; idx < nprev; idx++){
                uint64_t d_cur = off_p + dst_d;
                uint64_t nb_cur = 1u + (uint64_t)sshelp_ndir_total(ku, a->mono_act[d_cur]);
                uint64_t src_im = (a->im_map != NULL) ? a->im_map[d_cur] : d_cur;
                const coeff_t* f_blk = a->F_data + (1 + (int64_t)src_im) * a->F_bstride;
                coeff_t* R_ptr = cur + dst_d * bsz;

                for (b = 0; b < nb_cur; b++){
                    memset(R_ptr + b * s_phi, 0, (size_t)bsz * sizeof(coeff_t));
                }

                oti_soa_mul_acc(prev + idx * bsz, (int64_t)s_phi, &id_map, 0, 0,
                                a->mono_act[off_prev + idx],
                                dv_buf, (int64_t)bsz, &id_map, 0, dv_act,
                                R_ptr, (int64_t)s_phi, ku, trc_out, (int64_t)bsz,
                                NULL, a->dhl);

                for (b = 0; b < nb_cur; b++){
                    const coeff_t* m_ptr = R_ptr + b * s_phi;
                    coeff_t* out_b = a->out + (int64_t)b * a->N_tot + t0;
                    for (j = 0; j < bsz; j++){
                        coeff_t c = f_blk[f_off[j]];
                        if (c != 0.0){
                            out_b[j] += c * m_ptr[j];
                        }
                    }
                }
                dst_d++;
            }
        }

        if (!is_last){
            coeff_t* tmp = prev;
            prev = cur;
            cur  = tmp;
        }
    }

    return OTI_OK;

}
// -------------------------------------------------------------------------------------------------------


// *******************************************************************************************************
// Kernel O3: array F evaluated elementwise against broadcast OTI deltas.
int oti_rom_eval_oti_elem_core(const coeff_t* F_data, int64_t F_bstride, const int64_t* F_strides,
                               const uint64_t* im_map, bases_t k_eff, ord_t top,
                               const coeff_t* const* D_ptrs, const int64_t* D_bstrides,
                               const int64_t* D_strides, const ord_t* D_act, int32_t ndim_out,
                               const int64_t* shape_out, bases_t ku, ord_t trc_out, coeff_t* out,
                               ord_t* out_act, dhelpl_t dhl){

    int64_t N_tot = dnre_shape_prod(ndim_out, shape_out);
    ndir_t nimag_out = 0, N_im_eff = 0, nimag_act = 0;
    uint64_t N_out, N_out_act = 1u, max_np = 1u, denom, bp;
    ord_t ma_stk[DNRE_STK_MONOS];
    ord_t* mono_act = ma_stk;
    ord_t max_act = 0;
    size_t per_worker, nslots;
    int64_t n_tiles;
    int32_t w;
    coeff_t* work;
    dnre_o3_arg_t arg;
    int st;

    if (sshelp_ndir_total_checked(ku, trc_out, &nimag_out) != SSHELP_OK){
        return OTI_ERR_MEMORY;
    }
    N_out = 1u + (uint64_t)nimag_out;

    if (N_tot == 0){
        if (out_act != NULL){ *out_act = 0; }
        return OTI_OK;
    }

    memset(out, 0, (size_t)N_out * (size_t)N_tot * sizeof(coeff_t));

    if (top > 0 && k_eff > 0){
        if (sshelp_ndir_total_checked(k_eff, top, &N_im_eff) != SSHELP_OK){
            return OTI_ERR_MEMORY;
        }
        if ((uint64_t)N_im_eff > DNRE_STK_MONOS){
            mono_act = (ord_t*)malloc((size_t)N_im_eff * sizeof(ord_t));
            if (mono_act == NULL){
                return OTI_ERR_MEMORY;
            }
        }
        max_act = dnre_build_mono_act(k_eff, top, D_act, trc_out, mono_act);
        sshelp_ndir_total_checked(ku, max_act, &nimag_act);
        N_out_act = 1u + (uint64_t)nimag_act;
        max_np = dnre_max_ndir(k_eff, top);
    }

    if (out_act != NULL){
        *out_act = max_act;
    }

    denom = ((uint64_t)k_eff + 2u * max_np) * N_out_act;
    bp = (denom > 0u && denom <= DNRE_TILE_BUDGET) ? (DNRE_TILE_BUDGET / denom) : 1u;
    if (bp > DNRE_BP){ bp = DNRE_BP; }
    if (bp < 1u){ bp = 1u; }
    if ((int64_t)bp > N_tot){ bp = (uint64_t)N_tot; }

    per_worker = (size_t)denom * (size_t)bp;
    n_tiles = oti_exec_nchunks(N_tot, (int64_t)bp);
    w = oti_exec_plan(NULL, N_tot, (int64_t)bp,
                      (double)(1u + (uint64_t)N_im_eff) * (double)N_out_act * 0.5);
    nslots = (w > 1 && n_tiles >= 2) ? (size_t)w : 1u;

    if (per_worker > SIZE_MAX / nslots || (nslots * per_worker) > SIZE_MAX / sizeof(coeff_t)){
        if (mono_act != ma_stk){ free(mono_act); }
        return OTI_ERR_MEMORY;
    }
    work = (coeff_t*)malloc(nslots * per_worker * sizeof(coeff_t));
    if (work == NULL){
        if (mono_act != ma_stk){ free(mono_act); }
        return OTI_ERR_MEMORY;
    }

    arg.F_data     = F_data;
    arg.F_bstride  = F_bstride;
    arg.F_strides  = F_strides;
    arg.im_map     = im_map;
    arg.k_eff      = k_eff;
    arg.top        = top;
    arg.D_ptrs     = D_ptrs;
    arg.D_bstrides = D_bstrides;
    arg.D_strides  = D_strides;
    arg.D_act      = D_act;
    arg.mono_act   = mono_act;
    arg.ndim_out   = ndim_out;
    arg.shape_out  = shape_out;
    arg.N_tot      = N_tot;
    arg.ku         = ku;
    arg.trc_out    = trc_out;
    arg.N_out_act  = N_out_act;
    arg.bp         = bp;
    arg.max_np     = max_np;
    arg.per_worker = per_worker;
    arg.work       = work;
    arg.out        = out;
    arg.dhl        = dhl;

    if (w > 1 && n_tiles >= 2){
        oti_ctx run_ctx = *oti_ctx_default();
        run_ctx.exec.nthreads = w;
        st = oti_parallel_for(&run_ctx, n_tiles, dnre_o3_chunk, &arg);
    } else {
        st = oti_serial_for(n_tiles, dnre_o3_chunk, &arg);
    }

    free(work);
    if (mono_act != ma_stk){
        free(mono_act);
    }

    return st;

}
// -------------------------------------------------------------------------------------------------------
