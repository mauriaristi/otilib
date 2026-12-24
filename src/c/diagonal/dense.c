// pthread / POSIX declarations under Release -std=c99 on glibc (not defined on Apple or Windows).
#if !defined(__APPLE__) && !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "oti/diagonal/dense.h"

// Diagonal dense OTI numbers (PLAN-diagonal.md Phase 5).
// Compiled as one C99 translation unit with -ffp-contract=off;-fno-wrapv.
// Dedicated compact scalar dotinum_t (no p_bases; k_u = max(k_a, k_b) zero-merge).
// Reuses 100% of oarrdss_* SoA/linalg/tier2/rom_eval/gauss/csr kernels with OTI_META_DIAG_DENSE.

#include "dense/scalar/scalar.c"
#include "dense/soa/soa.c"
#include "dense/aos/aos.c"
#include "dense/io/io.c"
#include "dense/gauss/gauss.c"
#include "dense/csr/csr.c"
