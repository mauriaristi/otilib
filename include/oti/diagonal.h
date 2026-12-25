/**
 * @file diagonal.h
 * @brief Umbrella forwarding header including both diagonal semi-sparse and diagonal dense APIs.
 *
 * Includes @ref semisparse.h (`dssotinum_t`, `oarrdss_t`, `arrdss_t`, `feoarrdss_t`,
 * `lildss_t`, `csrdss_t`) and @ref dense.h (`dotinum_t`, `oarrd_t`, `arrdo_t`, `feoarrd_t`,
 * `lild_t`, `csrd_t`). Diagonal OTI algebras satisfy @f$ e_i e_j = 0 @f$ for all @f$ i \neq j @f$
 * with pure powers retained up to truncation order @f$ m @f$ (@f$ 1 + k m @f$ coefficients).
 */

#ifndef OTI_DIAGONAL_COMPAT_H
#define OTI_DIAGONAL_COMPAT_H
#include "oti/diagonal/semisparse.h"
#include "oti/diagonal/dense.h"
#endif
