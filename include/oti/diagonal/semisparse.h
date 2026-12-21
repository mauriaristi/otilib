#ifndef OTI_DIAGONAL_H
#define OTI_DIAGONAL_H

// Diagonal OTI numbers (PLAN-diagonal.md): truncated interactions e_i * e_j = 0 for all i != j.
// Phase 1: diagonal semi-sparse scalar type (dssotinum_t). Zero precomputed multiplication tables
// in diagonal arithmetic; closed-form hockey-stick conversions to/from full OTI types.

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     EXTERNAL LIBRARIES     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "oti/core.h"
#include "oti/real.h"
#include "oti/full/sparse.h"
#include "oti/full/dense.h"
#include "oti/full/dense/soa/kernels.h"
#include "oti/full/semisparse.h"

#ifdef __cplusplus
extern "C" {
#endif

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SCALAR DECLARATIONS     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "semisparse/scalar/structures.h"
#include "semisparse/scalar/base.h"
#include "semisparse/scalar/algebra.h"
#include "semisparse/scalar/functions.h"
#include "semisparse/scalar/utils.h"

// -------------------------------------------------------------------------------------------------------
// -----------------------------------     SOA DECLARATIONS     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "semisparse/soa/structures.h"
#include "semisparse/soa/base.h"
#include "semisparse/soa/algebra.h"
#include "semisparse/soa/linalg.h"
#include "semisparse/soa/utils.h"

// -------------------------------------------------------------------------------------------------------
// ---------------------------     AOS / IO / GAUSS / CSR DECLARATIONS     -------------------------------
// -------------------------------------------------------------------------------------------------------

#include "semisparse/array/array.h"
#include "semisparse/io/io.h"
#include "semisparse/gauss/gauss.h"
#include "semisparse/csr/csr.h"

#ifdef __cplusplus
}
#endif

#endif
