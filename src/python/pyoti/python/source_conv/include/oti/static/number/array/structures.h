#ifndef OTI_{module_name_upper}_ARRAY_STRUCTURES_H
#define OTI_{module_name_upper}_ARRAY_STRUCTURES_H

#include "oti/dense.h"

// ----------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        --------------------------------------
// ----------------------------------------------------------------------------------------------------

// Static array, k = {nbases}, p = {oti_order}: a fixed-(k, p) dense SoA array (PLAN-ndarray.md Phase 10
// item 3). It is an oarr_t (include/oti/dense/soa/structures.h) with nact = {nbases} and trc_order =
// {oti_order} fixed, {nblocks} blocks of nrows x ncols elements (F order inside a block), block 0 the
// real part and the directions in dense colex order (the field order of {num_type}). Read its layout
// with the oarr_* accessors (oarr_nrows(), oarr_ncols(), oarr_size(), oarr_data(), oarr_bstride());
// element access gathers a {num_type} ({arr_func}_get_item_ij()). The functions of this module keep
// act_order = trc_order on every array they create or write. Ownership is that of oarr_t: every
// creator and every value-returning function returns an owning array, released by {arr_func}_free().
typedef oarr_t {arr_type};                ///< Fixed-(k, p) dense SoA static array type.

// ----------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ---------------------------------------
// ----------------------------------------------------------------------------------------------------

#endif