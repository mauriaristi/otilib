/**
 * @file structures.h
 * @brief Unified diagonal SoA array type (`oarrdss_t`, `oarrdss_lu_t`) and order-major helpers.
 */

#ifndef OTI_DIAGONAL_SOA_STRUCTURES_H
#define OTI_DIAGONAL_SOA_STRUCTURES_H

// Diagonal semi-sparse / dense SoA array type (PLAN-diagonal.md Phase 2):
// oarrdss_t is oarr_t with meta->kind == OTI_META_DIAG_BASES (sorted global labels in meta->bases)
// or OTI_META_DIAG_DENSE (implicit bases 1..nbases, meta->bases == NULL).
//
// ORDER-MAJOR layout (locked in by Phase 0):
//   - Total blocks: nblocks = 1 + k * trc (checked against overflow).
//   - Block 0 is the real part.
//   - Order p in 1..trc, local basis u in 0..k-1 sits at block 1 + (p - 1) * k + u.
//   - Every order-p slice is contiguous: k blocks starting at 1 + (p - 1) * k.
//   - Every block is an nrows x ncols column-major matrix (element (r, c) at r + c*nrows) for
//     canonical (OARR_CANON) roots, or an arbitrary n-D slice of blocks (nblocks, *S).

#include "oti/core/meta.h"
#include "oti/full/dense/soa/structures.h"

// -------------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        -----------------------------------------
// -------------------------------------------------------------------------------------------------------

typedef oarr_t    oarrdss_t;    ///< Unified diagonal SoA OTI array (DIAG_BASES / DIAG_DENSE).
typedef oarr_lu_t oarrdss_lu_t; ///< Diagonal SoA LU factorization (real LU + pivots + imag blocks).

// -------------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ------------------------------------------
// -------------------------------------------------------------------------------------------------------


/**
 * @name Diagonal SoA layout indexing
 * @{
 */

/**
 * @brief Block number of order @p p (1-based) and local basis @p u (0-based); order 0 is block 0.
 */
static inline uint64_t oarrdss_block_index(bases_t k, ord_t p, bases_t u){
    return (p == 0) ? 0u : (1u + (uint64_t)(p - 1u) * (uint64_t)k + (uint64_t)u);
}

/**
 * @brief First block number of order @p p slice (length @p k for p >= 1, length 1 for p == 0).
 */
static inline uint64_t oarrdss_order_offset(bases_t k, ord_t p){
    return (p == 0) ? 0u : (1u + (uint64_t)(p - 1u) * (uint64_t)k);
}

/**
 * @brief Checked total block count 1 + k * trc (OTI_OK or OTI_ERR_SIZE on overflow).
 */
static inline int oarrdss_nblocks_checked(bases_t k, ord_t trc, uint64_t* out){
    if (k == 0 || trc == 0){
        *out = 1u;
        return OTI_OK;
    }
    if ((uint64_t)k > (UINT64_MAX - 1u) / (uint64_t)trc){
        return OTI_ERR_SIZE;
    }
    *out = 1u + (uint64_t)k * (uint64_t)trc;
    return OTI_OK;
}

/** @} */


/**
 * @name Diagonal SoA accessors
 * @{
 */

static inline coeff_t* oarrdss_data(const oarrdss_t* a){
    return oarr_data(a);
}

static inline ndarr_t* oarrdss_blocks(oarrdss_t* a){
    return oarr_blocks(a);
}

static inline const bases_t* oarrdss_bases(const oarrdss_t* a){
    return (a->meta != NULL && a->meta->kind == OTI_META_DIAG_BASES) ? a->meta->bases : NULL;
}

static inline int oarrdss_is_dense(const oarrdss_t* a){
    return (a != NULL && a->meta != NULL && a->meta->kind == OTI_META_DIAG_DENSE);
}

static inline bases_t oarrdss_nbases(const oarrdss_t* a){
    return oarr_nact(a);
}

static inline bases_t oarrdss_cap_bases(const oarrdss_t* a){
    return oarr_capacity(a);
}

static inline ord_t oarrdss_trc_order(const oarrdss_t* a){
    return oarr_trc_order(a);
}

static inline ord_t oarrdss_act_order(const oarrdss_t* a){
    return oarr_act_order(a);
}

static inline void oarrdss_set_act_order(oarrdss_t* a, ord_t act){
    if (a->meta != NULL){
        ord_t trc = (ord_t)a->meta->trc_order;
        oarr_set_act_order(a, (act < trc) ? act : trc);
    }
}

static inline int32_t oarrdss_ndim(const oarrdss_t* a){
    return oarr_ndim(a);
}

static inline int64_t oarrdss_shape(const oarrdss_t* a, int32_t d){
    return oarr_shape(a, d);
}

static inline uint64_t oarrdss_nrows(const oarrdss_t* a){
    return oarr_nrows(a);
}

static inline uint64_t oarrdss_ncols(const oarrdss_t* a){
    return oarr_ncols(a);
}

static inline uint64_t oarrdss_size(const oarrdss_t* a){
    return oarr_size(a);
}

static inline int64_t oarrdss_bstride(const oarrdss_t* a){
    return oarr_bstride(a);
}

static inline int oarrdss_is_view(const oarrdss_t* a){
    return oarr_is_view(a);
}

static inline int oarrdss_owns(const oarrdss_t* a){
    return oarr_owns(a);
}

static inline void oarrdss_set_matrix_shape(oarrdss_t* a, uint64_t nrows, uint64_t ncols){
    a->blocks.ndim       = 3;
    a->blocks.shape[1]   = (int64_t)nrows;
    a->blocks.shape[2]   = (int64_t)ncols;
    a->blocks.strides[1] = 1;
    a->blocks.strides[2] = (int64_t)nrows;
    a->blocks.strides[0] = (int64_t)(nrows * ncols);
    nd_update_flags(&a->blocks);

    if (oarr_owns(a)){
        a->flags |= OARR_CANON;
    } else {
        a->flags &= ~OARR_CANON;
    }
}

static inline void oarrdss_init_empty(oarrdss_t* arr){
    arr->blocks.data       = NULL;
    arr->blocks.ndim       = 3;
    arr->blocks.dtype      = OTI_F64;
    arr->blocks.flags      = ND_C_CONTIG | ND_F_CONTIG | ND_WRITEABLE;
    arr->blocks.reserved   = 0;
    arr->blocks.buf        = NULL;
    arr->blocks.shape[0]   = 1;
    arr->blocks.shape[1]   = 0;
    arr->blocks.shape[2]   = 0;
    arr->blocks.strides[0] = 0;
    arr->blocks.strides[1] = 1;
    arr->blocks.strides[2] = 0;
    arr->meta              = NULL;
    arr->cap               = 0;
    arr->flags             = 0;
}

static inline void oarrdss_view_temp(const oarrdss_t* src, uint64_t nrows, uint64_t ncols,
                                     oarrdss_t* view){
    int32_t d;

    view->blocks.data     = src->blocks.data;
    view->blocks.dtype    = OTI_F64;
    view->blocks.buf      = src->blocks.buf;
    view->blocks.flags    = (src->blocks.flags & ND_WRITEABLE);
    view->blocks.reserved = 0;
    view->meta            = src->meta;
    view->cap             = src->cap;
    view->flags           = OARR_VIEW;
    view->blocks.ndim     = 3;

    if (src->blocks.ndim == 3 && (uint64_t)src->blocks.shape[1] == nrows
        && (uint64_t)src->blocks.shape[2] == ncols){
        for (d = 0; d < 3; d++){
            view->blocks.shape[d]   = src->blocks.shape[d];
            view->blocks.strides[d] = src->blocks.strides[d];
        }
    } else {
        view->blocks.shape[0]   = src->blocks.shape[0];
        view->blocks.shape[1]   = (int64_t)nrows;
        view->blocks.shape[2]   = (int64_t)ncols;
        view->blocks.strides[1] = 1;
        view->blocks.strides[2] = (int64_t)nrows;
        view->blocks.strides[0] = (int64_t)(nrows * ncols);
    }

    nd_update_flags(&view->blocks);
}

/** @} */

#endif
