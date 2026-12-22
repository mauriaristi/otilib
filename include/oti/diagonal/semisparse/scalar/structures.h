/**
 * @file structures.h
 * @brief Diagonal semi-sparse scalar structure (`dssotinum_t`) and order-major/colex helpers.
 */

#ifndef OTI_DIAGONAL_SCALAR_STRUCTURES_H
#define OTI_DIAGONAL_SCALAR_STRUCTURES_H

// -------------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        -----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Diagonal semi-sparse OTI scalar: k independent 1-D truncated Taylor series sharing re.
 *
 * Satisfies e_i * e_j = 0 for all i != j and e_i^(m+1) = 0.
 *
 * Storage is ORDER-MAJOR (locked in by PLAN-diagonal.md Phase 0):
 *   - Real coefficient lives in @p re.
 *   - With k = nbases and m = trc_order, @p p_im holds k * m doubles back to back.
 *   - Order p in 1..m, local basis u in 0..k-1 sits at p_im[(p - 1) * k + u].
 *   - Orders above @p act_order hold zeros.
 *
 * Total imaginary slots = k * trc_order (linear in k and m). When k == 0 the number is real and
 * p_im / p_bases may be NULL. When p_bases == NULL && nbases > 0, the scalar uses implicit dense
 * bases 1..nbases (reserved for diagonal dense, Phase 5).
 */
typedef struct {
    coeff_t          re; ///< Real coefficient.
    coeff_t*       p_im; ///< Order-major: orders 1..trc_order, idx(k, p, u) = (p - 1) * k + u.
    bases_t*    p_bases; ///< Sorted active global bases, length nbases (NULL if k==0 or dense).
    bases_t      nbases; ///< Number of active bases (k).
    bases_t   cap_bases; ///< Allocated capacity of p_bases and p_im, in bases.
    ord_t     act_order; ///< Highest order that may hold nonzeros (<= trc_order).
    ord_t     trc_order; ///< Truncation order (<= _MAXORDER_OTI).
    flag_t         flag; ///< Memory flag: 1 if owning p_im and p_bases, 0 for a view.
} dssotinum_t;           ///< Diagonal semi-sparse OTI scalar type.

// -------------------------------------------------------------------------------------------------------
// ------------------------------------    INLINE HELPERS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Offset inside p_im for order @p p (1-based) and local basis @p u (0-based).
 */
static inline size_t dssoti_im_index(bases_t k, ord_t p, bases_t u){
    return (size_t)(p - 1u) * (size_t)k + (size_t)u;
}

/**
 * @brief Checked imaginary coefficient count k * trc (returns OTI_OK or OTI_ERR_MEMORY on overflow).
 */
static inline int dssoti_nimag_checked(bases_t k, ord_t trc, size_t* out){
    if (k == 0 || trc == 0){
        *out = 0;
        return OTI_OK;
    }
    if ((size_t)k > SIZE_MAX / (size_t)trc){
        return OTI_ERR_MEMORY;
    }
    *out = (size_t)k * (size_t)trc;
    return OTI_OK;
}

/**
 * @brief Closed-form global colex index of pure direction e_base^order (zero dhelp lookup).
 *
 * By the hockey-stick identity on sshelp_rank(u, ..., u):
 *   rank(u, ..., u) = C(u + order, order) - 1, where u = base - 1.
 *
 * @return OTI_OK, OTI_ERR_INDEX (base == 0 or order == 0), or OTI_ERR_SIZE (64-bit binomial overflow).
 */
static inline int dssoti_pure_global_index(bases_t base, ord_t order, imdir_t* gidx){
    uint64_t u, c;

    if (base == 0 || order == 0){
        return OTI_ERR_INDEX;
    }
    if (order == 1){
        *gidx = (imdir_t)(base - 1u);
        return OTI_OK;
    }

    u = (uint64_t)(base - 1u);
    if (u > UINT64_MAX - (uint64_t)order){
        return OTI_ERR_SIZE;
    }
    c = sshelp_comb(u + (uint64_t)order, (uint64_t)order);
    if (c == SSHELP_COMB_OVERFLOW || c == 0){
        return OTI_ERR_SIZE;
    }

    *gidx = (imdir_t)(c - 1u);
    return OTI_OK;
}

/**
 * @brief Exact inverse of dssoti_pure_global_index(): checks if global (gidx, order) is pure e_b^p.
 *
 * @return 1 if (gidx, order) is a pure direction e_b^order with 1 <= b <= 65535 (writes *base),
 *         0 otherwise (mixed cross-term or base label > 65535).
 */
static inline int dssoti_global_to_pure_base(imdir_t gidx, ord_t order, bases_t* base){
    uint64_t lo, hi, target;

    if (order == 0){
        return 0;
    }
    if (order == 1){
        if (gidx > 65534u){
            return 0;
        }
        *base = (bases_t)(gidx + 1u);
        return 1;
    }
    if (gidx == UINT64_MAX){
        return 0;
    }

    target = (uint64_t)gidx + 1u;
    lo = 0;
    hi = 65534u;

    while (lo <= hi){
        uint64_t mid = lo + (hi - lo) / 2u;
        uint64_t c   = sshelp_comb(mid + (uint64_t)order, (uint64_t)order);

        if (c == target){
            *base = (bases_t)(mid + 1u);
            return 1;
        }
        if (c == SSHELP_COMB_OVERFLOW || c > target){
            if (mid == 0){
                break;
            }
            hi = mid - 1u;
        } else {
            lo = mid + 1u;
        }
    }

    return 0;
}

// -------------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ------------------------------------------
// -------------------------------------------------------------------------------------------------------

#endif
