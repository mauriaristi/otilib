#ifndef OTI_SEMISPARSE_SOA_STRUCTURES_H
#define OTI_SEMISPARSE_SOA_STRUCTURES_H

// Unified semi-sparse SoA array type (PLAN-ndarray.md Phase U, Milestone 3):
// oarrss_t is oarr_t with meta->kind == OTI_META_BASES (sorted global labels in meta->bases).
// Block 0 is the real part; order-p local direction i is block 1 + sshelp_order_offset(k, p) + i.
// Every block is an nrows x ncols column-major matrix (element (r, c) at r + c*nrows).

#include "oti/core/meta.h"
#include "oti/full/dense/soa/structures.h"

// -------------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        -----------------------------------------
// -------------------------------------------------------------------------------------------------------

typedef oarr_t    oarrss_t;    ///< Unified semi-sparse SoA OTI array type (OTI_META_BASES).
typedef oarr_lu_t oarrss_lu_t; ///< Unified semi-sparse SoA LU factorization type.

// -------------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ------------------------------------------
// -------------------------------------------------------------------------------------------------------


/**
 * @name Semi-sparse SoA accessors
 * Read the layout of an oarrss_t from its blocks descriptor and its OTI_META_BASES meta.
 * Valid on owning arrays, views and oarrss_init() (which reads as a 0 x 0 real array of order 0).
 * @{
 */

static inline coeff_t* oarrss_data(const oarrss_t* a){
    return oarr_data(a);
}

static inline ndarr_t* oarrss_blocks(oarrss_t* a){
    return oarr_blocks(a);
}

static inline const bases_t* oarrss_bases(const oarrss_t* a){
    return (a->meta != NULL && a->meta->kind == OTI_META_BASES) ? a->meta->bases : NULL;
}

static inline bases_t oarrss_nbases(const oarrss_t* a){
    return oarr_nact(a);
}

static inline bases_t oarrss_cap_bases(const oarrss_t* a){
    return oarr_capacity(a);
}

static inline ord_t oarrss_trc_order(const oarrss_t* a){
    return oarr_trc_order(a);
}

static inline ord_t oarrss_act_order(const oarrss_t* a){
    return oarr_act_order(a);
}

static inline void oarrss_set_act_order(oarrss_t* a, ord_t act){
    if (a->meta != NULL){
        ord_t trc = (ord_t)a->meta->trc_order;
        oarr_set_act_order(a, (act < trc) ? act : trc);
    }
}

static inline int32_t oarrss_ndim(const oarrss_t* a){
    return oarr_ndim(a);
}

static inline int64_t oarrss_shape(const oarrss_t* a, int32_t d){
    return oarr_shape(a, d);
}

static inline uint64_t oarrss_nrows(const oarrss_t* a){
    return oarr_nrows(a);
}

static inline uint64_t oarrss_ncols(const oarrss_t* a){
    return oarr_ncols(a);
}

static inline uint64_t oarrss_size(const oarrss_t* a){
    return oarr_size(a);
}

static inline int64_t oarrss_bstride(const oarrss_t* a){
    return oarr_bstride(a);
}

static inline int oarrss_is_view(const oarrss_t* a){
    return oarr_is_view(a);
}

static inline int oarrss_owns(const oarrss_t* a){
    return oarr_owns(a);
}

/**
 * @brief Relabels a compact F-order matrix array to nrows x ncols (same element count).
 */
static inline void oarrss_set_matrix_shape(oarrss_t* a, uint64_t nrows, uint64_t ncols){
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

/**
 * @brief Initializes @p arr in place to an empty 0 x 0 array (no 560-byte struct return copy).
 */
static inline void oarrss_init_empty(oarrss_t* arr){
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

/**
 * @brief Builds a non-owning temporary matrix view over @p src (no retain; oarrss_free() resets it).
 *
 * Preserves @p src's strides when the shape matches; otherwise lays out an F-compact nrows x ncols
 * view over the same data (used by Gauss products on reinterpreted shapes).
 */
static inline void oarrss_view_temp(const oarrss_t* src, uint64_t nrows, uint64_t ncols,
                                    oarrss_t* view){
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
// -------------------------------------------------------------------------------------------------------

#endif
