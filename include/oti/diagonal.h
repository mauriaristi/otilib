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
#include "oti/sparse.h"
#include "oti/dense.h"
#include "oti/dense/soa/kernels.h"
#include "oti/semisparse.h"

#ifdef __cplusplus
extern "C" {
#endif

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SCALAR DECLARATIONS     -----------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "diagonal/scalar/structures.h"
#include "diagonal/scalar/base.h"
#include "diagonal/scalar/algebra.h"
#include "diagonal/scalar/functions.h"
#include "diagonal/scalar/utils.h"

// -------------------------------------------------------------------------------------------------------
// -----------------------------------     SOA DECLARATIONS     ------------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "diagonal/soa/structures.h"
#include "diagonal/soa/base.h"
#include "diagonal/soa/algebra.h"
#include "diagonal/soa/linalg.h"
#include "diagonal/soa/utils.h"

// -------------------------------------------------------------------------------------------------------
// ---------------------------     AOS / IO / GAUSS / CSR DECLARATIONS     -------------------------------
// -------------------------------------------------------------------------------------------------------

#include "diagonal/array/array.h"
#include "diagonal/io/io.h"
#include "diagonal/gauss/gauss.h"
#include "diagonal/csr/csr.h"

#ifdef __cplusplus
}
#endif

#endif
