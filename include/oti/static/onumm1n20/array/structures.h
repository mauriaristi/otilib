#ifndef OTI_ONUMM1N20_ARRAY_STRUCTURES_H
#define OTI_ONUMM1N20_ARRAY_STRUCTURES_H

#include "oti/dense.h"

// ----------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        --------------------------------------
// ----------------------------------------------------------------------------------------------------

// Static array, k = 1, p = 20: a fixed-(k, p) dense SoA array (PLAN-ndarray.md Phase 10
// item 3). It is an oarr_t (include/oti/dense/soa/structures.h) with nact = 1 and trc_order =
// 20 fixed, 21 blocks of nrows x ncols elements (F order inside a block), block 0 the
// real part and the directions in dense colex order (the field order of onumm1n20_t). Read its layout
// with the oarr_* accessors (oarr_nrows(), oarr_ncols(), oarr_size(), oarr_data(), oarr_bstride());
// element access gathers a onumm1n20_t (oarrm1n20_get_item_ij()). The functions of this module keep
// act_order = trc_order on every array they create or write. Ownership is that of oarr_t: every
// creator and every value-returning function returns an owning array, released by oarrm1n20_free().
typedef oarr_t oarrm1n20_t;                ///< Fixed-(k, p) dense SoA static array type.

// ----------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ---------------------------------------
// ----------------------------------------------------------------------------------------------------

#endif