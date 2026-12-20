#ifndef OTI_ONUMM3N2_ARRAY_STRUCTURES_H
#define OTI_ONUMM3N2_ARRAY_STRUCTURES_H

#include "oti/dense.h"

// ----------------------------------------------------------------------------------------------------
// --------------------------------------      STRUCTURES        --------------------------------------
// ----------------------------------------------------------------------------------------------------

// Static array, k = 3, p = 2: a fixed-(k, p) dense SoA array (PLAN-ndarray.md Phase 10
// item 3). It is an oarr_t (include/oti/dense/soa/structures.h) with nact = 3 and trc_order =
// 2 fixed, 10 blocks of nrows x ncols elements (F order inside a block), block 0 the
// real part and the directions in dense colex order (the field order of onumm3n2_t). Read its layout
// with the oarr_* accessors (oarr_nrows(), oarr_ncols(), oarr_size(), oarr_data(), oarr_bstride());
// element access gathers a onumm3n2_t (oarrm3n2_get_item_ij()). The functions of this module keep
// act_order = trc_order on every array they create or write. Ownership is that of oarr_t: every
// creator and every value-returning function returns an owning array, released by oarrm3n2_free().
typedef oarr_t oarrm3n2_t;                ///< Fixed-(k, p) dense SoA static array type.

// ----------------------------------------------------------------------------------------------------
// -------------------------------------    END STRUCTURES      ---------------------------------------
// ----------------------------------------------------------------------------------------------------

#endif