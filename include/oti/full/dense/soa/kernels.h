#ifndef OTI_DENSE_SOA_KERNELS_H
#define OTI_DENSE_SOA_KERNELS_H

// -------------------------------------------------------------------------------------------------------
// Unified dense / semi-sparse SoA block kernels (PLAN-ndarray.md Phase U, Milestone 2).
//
// Shared across translation units (src/c/dense.c and src/c/semisparse.c). Deliberately kept outside
// tools/gen_dense_pxi.py's header list so dense*.pxi stays unchanged.
//
// Runtime active-set policy: each operand carries an oti_basis_map_t describing its basis layout
// relative to the union basis set U of size k:
//   - kind == OTI_META_DENSE, or a leading prefix of U (sshelp_is_leading()): map == NULL, so local
//     direction index i of order p equals union direction index i (zero indirection).
//   - kind == OTI_META_BASES with a non-prefix subset of U: map holds packed local-to-union direction
//     indices across orders 0..top (map[0] = 0; order p >= 1 starts at 1 + sshelp_order_offset(nbases,
//     p)). Operand coefficient blocks are read in place at their local offsets and never expanded.
// -------------------------------------------------------------------------------------------------------

#include <stddef.h>
#include <stdint.h>

#include "oti/core/meta.h"
#include "oti/core/semisparse.h"
#include "oti/core/status.h"

#ifdef __cplusplus
extern "C" {
#endif

// -------------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        -----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Runtime active-set map of one SoA operand relative to the union basis set U.
 */
typedef struct {
    int32_t       kind; ///< OTI_META_DENSE (0) or OTI_META_BASES (1).
    bases_t     nbases; ///< Operand's basis count (ka / kb), <= k.
    ord_t          top; ///< Highest order covered by @p map (<= operand trc_order).
    const ndir_t*  map; ///< Packed local-to-union direction indices, or NULL for identity prefix.
} oti_basis_map_t;

// -------------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ------------------------------------------
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Computes the length (in ndir_t entries) of a packed basis map covering orders 0..top.
 *
 * @param[in]  k_src Source basis count.
 * @param[in]  top   Highest order to map.
 * @param[out] len   Number of ndir_t entries required (1 + sshelp_ndir_total(k_src, top)).
 *
 * @return OTI_OK, or OTI_ERR_MEMORY on count overflow.
 */
int oti_soa_basis_map_size(bases_t k_src, ord_t top, size_t* len);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Fills a packed local-to-union direction index map for orders 0..top.
 *
 * When k_src == 0, top == 0, or sshelp_is_leading(pos, k_src) is true, returns OTI_OK without writing
 * @p dst (the caller passes map == NULL).
 *
 * @param[in]  pos     Position of each source base in the union (from sshelp_union_bases()), len k_src.
 * @param[in]  k_src   Source basis count.
 * @param[in]  k_union Union basis count.
 * @param[in]  top     Highest order to map.
 * @param[out] dst     Destination buffer of length from oti_soa_basis_map_size().
 *
 * @return OTI_OK, OTI_ERR_ARGUMENT (NULL when non-leading), or OTI_ERR_MEMORY (rank table alloc).
 */
int oti_soa_fill_basis_map(const bases_t* pos, bases_t k_src, bases_t k_union, ord_t top, ndir_t* dst);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Computes whole-block nonzero flags nz[b] = 1 if block b of X holds any nonzero in n elements.
 *
 * Entries below b0 are cleared to 0.
 *
 * @param[in]  X  Block 0 pointer.
 * @param[in]  sx Block stride in reals.
 * @param[in]  n  Elements per block.
 * @param[in]  b0 First block index to scan.
 * @param[in]  b1 One past the last block index to scan.
 * @param[out] nz Output flag array, length at least b1.
 */
void oti_soa_block_nz(const coeff_t* X, int64_t sx, uint64_t n, uint64_t b0, uint64_t b1, uint8_t* nz);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Unified elementwise SoA block product, accumulated into R over (k, trc), for a run of n elems.
 *
 * Reads A and B in place at their own local block offsets (mapping local directions through ma->map
 * and mb->map when non-NULL). Whole-block zero-skip is preserved (0 * inf in a skipped block gives 0).
 *
 * @param[in]     A       Operand A block 0 pointer (or broadcast scalar coeffs when a_bcast != 0).
 * @param[in]     sa      Block stride of A in reals (1 when a_bcast != 0).
 * @param[in]     ma      Active-set map of A relative to U (not NULL).
 * @param[in]     a_bcast Nonzero when A is a single scalar broadcast over the n elements.
 * @param[in]     alo     First order of A.
 * @param[in]     ahi     Last order of A.
 * @param[in]     B       Operand B block 0 pointer.
 * @param[in]     sb      Block stride of B in reals.
 * @param[in]     mb      Active-set map of B relative to U (not NULL).
 * @param[in]     blo     First order of B.
 * @param[in]     bhi     Last order of B.
 * @param[in,out] R       Result block 0 pointer over (k, trc).
 * @param[in]     sr      Block stride of R in reals.
 * @param[in]     k       Union basis count.
 * @param[in]     trc     Result truncation order.
 * @param[in]     n       Number of contiguous elements in this run.
 * @param[in]     anz     Optional whole-array nonzero flags of A (local block indices), or NULL.
 * @param[in]     dhl     Direction helper list.
 */
void oti_soa_mul_acc(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, int a_bcast,
                     ord_t alo, ord_t ahi, const coeff_t* B, int64_t sb, const oti_basis_map_t* mb,
                     ord_t blo, ord_t bhi, coeff_t* R, int64_t sr, bases_t k, ord_t trc, int64_t n,
                     const uint8_t* anz, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Elementwise SoA quotient Q = A / B over (k, trc), for a run of n elements.
 *
 * Solves B Q = A order by order: Q_0 = A_0 / B_0 and
 * Q_p = (A_p - sum_{s=1..p} B_s Q_{p-s}) / B_0. Orders 0..trc of Q are written (not accumulated);
 * directions and orders missing from A or B count as zero. All-zero blocks are skipped (0 * inf gives 0
 * there): those of B, or those of A when B has no active derivatives (bhi = 0). Q must not overlap A or B.
 *
 * @param[in]  A       Numerator block 0 pointer (or scalar coefficients when a_bcast != 0).
 * @param[in]  sa      Block stride of A in reals (1 when a_bcast != 0).
 * @param[in]  ma      Active-set map of A relative to the k result bases (not NULL).
 * @param[in]  a_bcast Nonzero when A is a single scalar broadcast over the n elements.
 * @param[in]  ahi     Last order of A.
 * @param[in]  B       Denominator block 0 pointer.
 * @param[in]  sb      Block stride of B in reals.
 * @param[in]  mb      Active-set map of B relative to the k result bases (not NULL).
 * @param[in]  bhi     Last order of B.
 * @param[out] Q       Result block 0 pointer over (k, trc).
 * @param[in]  sq      Block stride of Q in reals.
 * @param[in]  k       Result basis count.
 * @param[in]  trc     Result truncation order.
 * @param[in]  n       Number of contiguous elements in this run.
 * @param[in]  nz      Optional whole-array nonzero flags (local block indices) of B, or of A when bhi = 0,
 *                     or NULL.
 * @param[in]  dhl     Direction helper list.
 */
void oti_soa_div(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, int a_bcast, ord_t ahi,
                 const coeff_t* B, int64_t sb, const oti_basis_map_t* mb, ord_t bhi, coeff_t* Q,
                 int64_t sq, bases_t k, ord_t trc, int64_t n, const uint8_t* nz, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Checks whether matrix block-product dimensions fit LAPACK int arguments.
 *
 * @param[in] kb     Basis count of operand B.
 * @param[in] blo    First order of B.
 * @param[in] bhi    Last order of B.
 * @param[in] nrows  Rows of A and R.
 * @param[in] ninner Columns of A / rows of B.
 * @param[in] ncols  Columns of B and R.
 *
 * @return OTI_OK or OTI_ERR_SIZE.
 */
int oti_soa_matmul_fits(bases_t kb, ord_t blo, ord_t bhi, uint64_t nrows, uint64_t ninner,
                        uint64_t ncols);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Unified matrix SoA block product, accumulated into R over (k, trc) via BLAS dgemm.
 *
 * Reads A and B in place at their own local block offsets (mapping local directions through ma->map
 * and mb->map when non-NULL). When p == 0 and mb->map != NULL, multiplies into @p work and scatters
 * into R at union indices; when mb->map == NULL, multiplies straight into R (if its blocks are
 * contiguous). Zero-blocks of A are skipped.
 *
 * @param[in]     A      Operand A block 0 pointer (column-major nrows x ninner matrices).
 * @param[in]     sa     Block stride of A in reals (>= nrows * ninner).
 * @param[in]     ma     Active-set map of A relative to U (not NULL).
 * @param[in]     alo    First order of A.
 * @param[in]     ahi    Last order of A.
 * @param[in]     B      Operand B block 0 pointer (column-major ninner x ncols matrices).
 * @param[in]     sb     Block stride of B in reals (== ninner * ncols).
 * @param[in]     mb     Active-set map of B relative to U (not NULL).
 * @param[in]     blo    First order of B.
 * @param[in]     bhi    Last order of B.
 * @param[in]     k      Union basis count.
 * @param[in]     trc    Result truncation order.
 * @param[in]     nrows  Rows of A and R.
 * @param[in]     ninner Columns of A / rows of B.
 * @param[in]     ncols  Columns of B and R.
 * @param[in]     alpha  Scalar multiplier.
 * @param[in,out] R      Result block 0 pointer over (k, trc) (column-major nrows x ncols matrices).
 * @param[in]     sr     Block stride of R in reals (>= nrows * ncols).
 * @param[in,out] work   Scratch of nrows * ncols * max_{q in [blo, bhi]} N_q(mb->nbases) reals
 *                       (may be NULL when ahi == 0, mb->map == NULL and sr == nrows * ncols, or when empty).
 * @param[in]     dhl    Direction helper list.
 *
 * @return OTI_OK, OTI_ERR_SIZE (LAPACK int bounds), or OTI_ERR_ARGUMENT (strides).
 */
int oti_soa_matmul_acc(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, ord_t alo, ord_t ahi,
                       const coeff_t* B, int64_t sb, const oti_basis_map_t* mb, ord_t blo, ord_t bhi,
                       bases_t k, ord_t trc, uint64_t nrows, uint64_t ninner, uint64_t ncols,
                       coeff_t alpha, coeff_t* R, int64_t sr, coeff_t* work, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


/// Least rows, inner dimension and columns of a product for oti_soa_matmul_cols(): thinner ones stay serial.
#define OTI_SOA_MATMUL_COLS_MIN 16


/**
 * @brief Cheap test before oti_soa_matmul_cols(), which would refuse a product this rejects.
 *
 * @param[in] nrows  Rows of A and R.
 * @param[in] ninner Columns of A / rows of B.
 * @param[in] ncols  Columns of B and R.
 *
 * @return 1 if every dimension is large enough, else 0.
 */
static inline int oti_soa_matmul_cols_try(uint64_t nrows, uint64_t ninner, uint64_t ncols){
    return nrows >= OTI_SOA_MATMUL_COLS_MIN && ninner >= OTI_SOA_MATMUL_COLS_MIN
           && ncols >= OTI_SOA_MATMUL_COLS_MIN;
}
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Matrix product R = A * B over (k, trc) with ranges of its columns in parallel, when that is faster.
 *
 * Runs on the threads of the default context (OpenMP: OMP_NUM_THREADS) with BLAS serial in the workers.
 * An estimate decides; when it says no (small, thin or very large products, one thread, inside a parallel
 * region), or without memory for a copy of B, it leaves R alone and sets @p p_done to 0: the caller then
 * zeroes R and calls oti_soa_matmul_acc(). Both ways add the same products in the same order; the last digits
 * can differ on x86, where the rounding of dgemm depends on how a product is split.
 *
 * @param[in]     A      As in oti_soa_matmul_acc().
 * @param[in]     sa     As in oti_soa_matmul_acc().
 * @param[in]     ma     As in oti_soa_matmul_acc().
 * @param[in]     ahi    Last order of A (orders start at 0).
 * @param[in]     B      As in oti_soa_matmul_acc().
 * @param[in]     sb     Block stride of B in reals (>= ninner * ncols).
 * @param[in]     mb     As in oti_soa_matmul_acc().
 * @param[in]     bhi    Last order of B (orders start at 0).
 * @param[in]     k      Union basis count.
 * @param[in]     trc    Result truncation order.
 * @param[in]     nrows  Rows of A and R.
 * @param[in]     ninner Columns of A / rows of B.
 * @param[in]     ncols  Columns of B and R.
 * @param[out]    R      Result blocks over (k, trc), nrows * ncols reals each, contiguous; overwritten.
 * @param[in,out] work   Scratch as in oti_soa_matmul_acc(), or NULL to allocate it if needed.
 * @param[in]     dhl    Direction helper list.
 * @param[out]    p_done 1 if R holds the product, 0 if the caller must compute it.
 *
 * @return As oti_soa_matmul_acc().
 */
int oti_soa_matmul_cols(const coeff_t* A, int64_t sa, const oti_basis_map_t* ma, ord_t ahi,
                        const coeff_t* B, int64_t sb, const oti_basis_map_t* mb, ord_t bhi, bases_t k,
                        ord_t trc, uint64_t nrows, uint64_t ninner, uint64_t ncols, coeff_t* R,
                        coeff_t* work, dhelpl_t dhl, int* p_done);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Scratch blocks of oti_soa_logdet(), each of n * n reals.
 *
 * @param[in] k   Number of bases (k >= 1).
 * @param[in] act Highest order of A that can be nonzero (1 <= act <= trc).
 * @param[in] trc Truncation order.
 *
 * @return The number of blocks.
 */
uint64_t oti_soa_logdet_blocks(bases_t k, ord_t act, ord_t trc);
// -------------------------------------------------------------------------------------------------------


/**
 * @brief Imaginary coefficients of log(det A) = log(det A0) + L, given the LU factors of the real block.
 *
 * Shared by the dense and semi-sparse determinants. With E the operator that multiplies order p by p,
 * E log(det A) = tr(A^{-1} E A). With M_q = A0^{-1} A_q and I + S = (I + M)^{-1}:
 *   S_p = -M_p - sum_{s=1}^{p-1} M_s S_{p-s}
 *   L_p = tr(M_p) + (1/p) sum_{q=1}^{p-1} q tr(S_{p-q} M_q)
 * so the highest order needs only traces. M_q is a product with A0^{-1}, or dgetrs when
 * oti_tangent_inverse() rejects A0 or A has few blocks.
 *
 * @param[in]     A    Contiguous column-major n x n blocks, real block first.
 * @param[in]     n    Matrix size (n >= 1; n times the blocks of orders 1..act fits a LAPACK int).
 * @param[in]     k    Number of bases (k >= 1).
 * @param[in]     act  Highest order of A that can be nonzero (1 <= act <= trc).
 * @param[in]     trc  Truncation order.
 * @param[in]     lu   LU factors of the real block.
 * @param[in]     ipiv Pivots of dgetrf.
 * @param[in,out] buf  Scratch of oti_soa_logdet_blocks() blocks.
 * @param[out]    L    Coefficients of orders 1..trc.
 * @param[in]     dhl  Direction helper list.
 *
 * @return OTI_OK, or the status of oti_soa_matmul_acc().
 */
int oti_soa_logdet(const coeff_t* A, uint64_t n, bases_t k, ord_t act, ord_t trc, const coeff_t* lu,
                   const int* ipiv, coeff_t* buf, coeff_t* L, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// ------------------   SHARED RESIDUAL-BASED TIER-2 SOLVERS & KRONECKER   -------------------------------
// -------------------------------------------------------------------------------------------------------
// Raw canonical column-major SoA engines shared by dense (oarr_*_to) and semi-sparse (oarrss_*_to).
// All inputs are compact F-order blocks over (k, trc) (block stride = matrix element count).
// Residual-based lifting follows 2025_IJNME.pdf (Steps I-IV): order-0 real solve, once-factored
// real tangent, and order-by-order real multi-RHS solves for p = 1..trc.

int oti_soa_eigh_core(const coeff_t* A, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                      int32_t lower, int32_t eigvals_only, double tol,
                      coeff_t* W, coeff_t* V, dhelpl_t dhl);

int oti_soa_geigh_core(const coeff_t* K, const coeff_t* M, uint64_t n, bases_t k, ord_t trc,
                       ord_t act_K, ord_t act_M, int32_t lower,
                       const int64_t* subset_idx, int64_t n_subset, int32_t eigvals_only,
                       double tol, coeff_t* W, coeff_t* V, dhelpl_t dhl);

int oti_soa_qr_core(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                    double tol, coeff_t* Q, coeff_t* R, dhelpl_t dhl);

int oti_soa_lstsq_core(const coeff_t* A, const coeff_t* b, uint64_t m, uint64_t n, uint64_t nrhs,
                       bases_t k, ord_t trc, ord_t act_A, ord_t act_b, double tol,
                       coeff_t* X, dhelpl_t dhl);

int oti_soa_svd_core(const coeff_t* A, uint64_t m, uint64_t n, bases_t k, ord_t trc, ord_t act_A,
                     int32_t compute_uv, double tol,
                     coeff_t* U, coeff_t* S, coeff_t* Vt, dhelpl_t dhl);

int oti_soa_kron_core(const coeff_t* A, int32_t ndim_a, const int64_t* sh_a, const int64_t* st_a,
                      int64_t blk_a, const oti_basis_map_t* ma, ord_t act_a,
                      const coeff_t* B, int32_t ndim_b, const int64_t* sh_b, const int64_t* st_b,
                      int64_t blk_b, const oti_basis_map_t* mb, ord_t act_b,
                      coeff_t* R, int64_t blk_r, bases_t k, ord_t trc, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------


// -------------------------------------------------------------------------------------------------------
// -------------------------   SHARED ROM EVALUATION ENGINE (PLAN-rom_eval-optim.md)   -------------------
// -------------------------------------------------------------------------------------------------------
// Raw-block Taylor series evaluation kernels (R1-R4, O1-O3) shared by dense and semi-sparse.
// All kernels use active-variable-pruned colex recurrence (zero sshelp_next_dir / unrank in inner
// loops), fixed point tiles for thread determinism, and BLAS3 dgemm for multi-point array sweeps.

enum {
    OTI_ROM_OUTER       = 0, ///< Output shape: S_pts + S_F (batch-first).
    OTI_ROM_ELEMENTWISE = 1  ///< Output shape: broadcast(S_F, S_pts).
};

/**
 * @brief Builds a map from 0-based imaginary index in (k_eff, 1..top) to (k_F, 1..top).
 *
 * Caller allocates @p im_map with sshelp_ndir_total(k_eff, top) entries. Needed whenever
 * k_eff < k_F (even when pos_eff is a leading prefix, order offsets differ for p >= 2).
 */
int oti_rom_build_im_map(const bases_t* pos_eff, bases_t k_eff, bases_t k_F, ord_t top,
                         uint64_t* im_map);

/** @brief Kernel R1: scalar F evaluated at 1 real point (zero heap alloc for small orders). */
coeff_t oti_rom_eval_scalar_real_1pt_core(coeff_t re, const coeff_t* im, const uint64_t* im_map,
                                          bases_t k_eff, ord_t top, const coeff_t* deltas);

/** @brief Kernel R2: scalar F evaluated at P real points (L1-tiled ping-pong colex + parallel). */
int oti_rom_eval_scalar_real_pts_core(coeff_t re, const coeff_t* im, const uint64_t* im_map,
                                      bases_t k_eff, ord_t top, const coeff_t* const* D_ptrs,
                                      uint64_t P, coeff_t* out);

/**
 * @brief Kernel R3: M-element array F evaluated at P real points (OUTER: P x M row-major output).
 *
 * @p im_map may be non-NULL for zero-copy pruned evaluation when P == 1 or M == 1; when P > 1 and
 * M > 1, @p C_im must be compact M x N_im_eff (col-major blocks) and @p im_map must be NULL.
 */
int oti_rom_eval_real_outer_core(const coeff_t* C_re, const coeff_t* C_im, const uint64_t* im_map,
                                 uint64_t M, bases_t k_eff, ord_t top,
                                 const coeff_t* const* D_ptrs, uint64_t P, coeff_t* out);

/** @brief Kernel R4: array F evaluated elementwise against broadcast real deltas (nd_iter). */
int oti_rom_eval_real_elem_core(const coeff_t* F_data, int64_t F_bstride, const int64_t* F_strides,
                                const uint64_t* im_map, bases_t k_eff, ord_t top,
                                const coeff_t* const* D_ptrs, const int64_t* D_strides,
                                int32_t ndim_out, const int64_t* shape_out, coeff_t* out);

/**
 * @brief Kernels O1/O2: scalar or M-element array F evaluated at P OTI points (OUTER).
 *
 * Each D_ptrs[v] points to block 0 of a SoA OTI array of length P over (ku, trc_out) with block
 * stride P. @p out receives (1 + nimag_out) blocks of (P * M) reals. When M > 1, @p C_im must be
 * compact M x N_im_eff and @p im_map must be NULL; when M == 1, @p im_map may be non-NULL.
 */
int oti_rom_eval_oti_outer_core(const coeff_t* C_re, const coeff_t* C_im, const uint64_t* im_map,
                                uint64_t M, bases_t k_eff, ord_t top,
                                const coeff_t* const* D_ptrs, const ord_t* D_act, uint64_t P,
                                bases_t ku, ord_t trc_out, coeff_t* out, ord_t* out_act,
                                dhelpl_t dhl);

/** @brief Kernel O3: array F evaluated elementwise against broadcast OTI deltas. */
int oti_rom_eval_oti_elem_core(const coeff_t* F_data, int64_t F_bstride, const int64_t* F_strides,
                               const uint64_t* im_map, bases_t k_eff, ord_t top,
                               const coeff_t* const* D_ptrs, const int64_t* D_bstrides,
                               const int64_t* D_strides, const ord_t* D_act, int32_t ndim_out,
                               const int64_t* shape_out, bases_t ku, ord_t trc_out, coeff_t* out,
                               ord_t* out_act, dhelpl_t dhl);
// -------------------------------------------------------------------------------------------------------

#ifdef __cplusplus
}
#endif

#endif
