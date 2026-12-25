#ifndef OTI_SPARSE_SCALAR_STRUCTURES_H
#define OTI_SPARSE_SCALAR_STRUCTURES_H

#include <stddef.h>

// ----------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        --------------------------------------
// ----------------------------------------------------------------------------------------------------

// typedef struct {
//     coeff_t          re; ///< Real coefficient.
//     coeff_t**      p_im; ///< Array with all imaginary coefficients per order.
// } soticoef_t;            ///< Sparse OTI number type

typedef struct {
    coeff_t          re; ///< Real coefficient.
    coeff_t**      p_im; ///< Array with all imaginary coefficients per order.
    imdir_t**     p_idx; ///< Directions associated to each coefficient per order.
    ndir_t*       p_nnz; ///< Number of non zero coefficients per order.
    ndir_t*      p_size; ///< Allocated size per order.
    ord_t     act_order; ///< Actual order of the number.
    ord_t     trc_order; ///< Truncation order of the number.
    flag_t         flag; ///< Memory flag.
} sotinum_t;             ///< Sparse OTI number type.

#if defined(__cplusplus)
static_assert(sizeof(sotinum_t) % sizeof(coeff_t) == 0,
              "sotinum_t size must be a multiple of sizeof(coeff_t)");
static_assert(offsetof(sotinum_t, re) == 0,
              "sotinum_t.re must be at offset 0");
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
_Static_assert(sizeof(sotinum_t) % sizeof(coeff_t) == 0,
               "sotinum_t size must be a multiple of sizeof(coeff_t)");
_Static_assert(offsetof(sotinum_t, re) == 0,
               "sotinum_t.re must be at offset 0");
#else
typedef char oti_sotinum_stride_check[(sizeof(sotinum_t) % sizeof(coeff_t) == 0) ? 1 : -1];
typedef char oti_sotinum_re_offset_check[(offsetof(sotinum_t, re) == 0) ? 1 : -1];
#endif


typedef struct {
    coeff_t          re; ///< Real coefficient.
    coeff_t**      p_im; ///< Array with all imaginary coefficients per order.
    imdir_t**     p_idx; ///< Directions associated to each coefficient per order.
    ndir_t*       p_nnz; ///< Number of non zero coefficients per order.
} somin_t;               ///< Minimal sparse OTI number type. 

typedef struct {
    sotinum_t*   p_data; ///< Temporal list.
    ndir_t        nTmps; ///< Number of temporals.
} sotmpl_t;               ///< Direction helper specific for Sparse OTI type.


// ----------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ---------------------------------------
// ----------------------------------------------------------------------------------------------------

#endif