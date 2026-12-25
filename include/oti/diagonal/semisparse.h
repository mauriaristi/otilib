/**
 * @file semisparse.h
 * @brief Umbrella header for the diagonal semi-sparse OTI C API (`dssotinum_t`, `oarrdss_t`,
 *        `arrdss_t`, `feoarrdss_t`, `lildss_t`, `csrdss_t`).
 *
 * Diagonal OTI numbers truncate all mixed interactions (@f$ e_i e_j = 0 @f$ for @f$ i \neq j @f$)
 * while keeping pure powers up to truncation order @f$ m @f$ in order-major storage
 * (`1 + k * m` slots). Diagonal arithmetic uses zero precomputed multiplication tables and no
 * `dhelpl_t`; only conversions to sparse full types (`*_to_soti*`, `*_to_arrso*`) accept a
 * `dhelpl_t`. All C entry points return an `oti_status` code (or an empty/NaN sentinel on
 * allocating convenience wrappers) and never call `exit()`.
 */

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
