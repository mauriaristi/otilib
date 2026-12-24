/**
 * @file structures.h
 * @brief Diagonal dense scalar structure (`dotinum_t`) and order-major index helpers.
 */

#ifndef OTI_DIAGONAL_DENSE_SCALAR_STRUCTURES_H
#define OTI_DIAGONAL_DENSE_SCALAR_STRUCTURES_H

// -------------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        -----------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Diagonal dense OTI scalar: nact independent 1-D Taylor series over implicit bases 1..nact.
 *
 * Satisfies e_i * e_j = 0 for all i != j and e_i^(m+1) = 0. No p_bases array is stored; local
 * basis index u in 0..nact-1 corresponds implicitly to global basis u + 1.
 *
 * Storage is ORDER-MAJOR (matching dssotinum_t / oarrdss_t):
 *   - Real coefficient lives in @p re.
 *   - With k = nact and m = trc_order, @p p_im holds at least k * m doubles back to back.
 *   - Order p in 1..m, local basis u in 0..k-1 sits at p_im[(p - 1) * k + u].
 *   - Orders above @p act_order hold zeros.
 */
typedef struct {
    coeff_t          re; ///< Real coefficient.
    coeff_t*       p_im; ///< Order-major: orders 1..trc_order, idx(k, p, u) = (p - 1) * k + u.
    bases_t        nact; ///< Number of implicit active bases (1..nact).
    bases_t    cap_nact; ///< Allocated capacity of p_im, in bases.
    ord_t     act_order; ///< Highest order that may hold nonzeros (<= trc_order).
    ord_t     trc_order; ///< Truncation order (<= _MAXORDER_OTI).
    flag_t         flag; ///< Memory flag: 1 if owning p_im, 0 for a view.
} dotinum_t;             ///< Diagonal dense OTI scalar type.

// -------------------------------------------------------------------------------------------------------
// ------------------------------------    INLINE HELPERS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

/**
 * @brief Offset inside `p_im` for order @p p (1-based) and implicit local basis @p u (0-based).
 *
 * @param[in] nact Number of implicit active bases.
 * @param[in] p    1-based derivative order (`1 <= p <= trc_order`).
 * @param[in] u    0-based local basis index (`0 <= u < nact`, global basis `u + 1`).
 * @return Linear offset `(p - 1) * nact + u`.
 */
static inline size_t doti_im_index(bases_t nact, ord_t p, bases_t u){
    return (size_t)(p - 1u) * (size_t)nact + (size_t)u;
}

/**
 * @brief Checked imaginary coefficient count `nact * trc`.
 *
 * @param[in]  nact Number of implicit active bases.
 * @param[in]  trc  Truncation order.
 * @param[out] out  Product `nact * trc`.
 * @return `OTI_OK` or `OTI_ERR_MEMORY` on `size_t` overflow.
 */
static inline int doti_nimag_checked(bases_t nact, ord_t trc, size_t* out){
    if (nact == 0 || trc == 0){
        *out = 0;
        return OTI_OK;
    }
    if ((size_t)nact > SIZE_MAX / (size_t)trc){
        return OTI_ERR_MEMORY;
    }
    *out = (size_t)nact * (size_t)trc;
    return OTI_OK;
}

#endif
