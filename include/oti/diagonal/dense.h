/**
 * @file dense.h
 * @brief Umbrella header for the diagonal dense OTI C API (`dotinum_t`, `oarrd_t`, `arrdo_t`,
 *        `feoarrd_t`, `lild_t`, `csrd_t`).
 *
 * Pairs the compact `dotinum_t` scalar (no `p_bases` array; implicit contiguous bases `1..nact`)
 * with zero-duplication SoA, Gauss-point, and CSR wrappers backed by the shared
 * `OTI_META_DIAG_DENSE` kernels in `diagonal/semisparse`.
 */

#ifndef OTI_DIAGONAL_DENSE_H
#define OTI_DIAGONAL_DENSE_H

// Diagonal dense OTI numbers (PLAN-diagonal.md Phase 5): dedicated compact scalar dotinum_t
// (no p_bases array; implicit bases 1..nact) and zero-duplication SoA/Gauss/CSR wrappers over
// the shared OTI_META_DIAG_DENSE kernels in diagonal/semisparse.

#include "oti/diagonal/semisparse.h"

#ifdef __cplusplus
extern "C" {
#endif

#include "dense/scalar/structures.h"
#include "dense/scalar/base.h"
#include "dense/scalar/algebra.h"
#include "dense/scalar/functions.h"
#include "dense/scalar/utils.h"

#include "dense/soa/soa.h"
#include "dense/aos/aos.h"
#include "dense/io/io.h"
#include "dense/gauss/gauss.h"
#include "dense/csr/csr.h"

#ifdef __cplusplus
}
#endif

#endif
