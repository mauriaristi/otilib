// pthread / POSIX declarations under Release -std=c99 on glibc (not defined on Apple or Windows).
#if !defined(__APPLE__) && !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <pthread.h>

#include "oti/diagonal/semisparse.h"
#include "oti/core/tangent.h"

// Diagonal OTI numbers (PLAN-diagonal.md).
// Compiled as one C99 translation unit with -ffp-contract=off;-fno-wrapv.
// Per-file static prefixes:
//   scalar: dgsm_, dgsb_, dgsa_, dgsf_, dgsu_, dgsr_
//   soa:    dgob_, dgok_, dgoa_, dgol_, dgot_, dgou_, dgor_
//   aos/io/gauss/csr: dgaa_, dgis_, dggs_, dgcs_

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SCALAR FUNCTIONS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "semisparse/scalar/memory.c"
#include "semisparse/scalar/base.c"
#include "semisparse/scalar/algebra.c"
#include "semisparse/scalar/functions.c"
#include "semisparse/scalar/utils.c"
#include "semisparse/scalar/rom_eval.c"

// -------------------------------------------------------------------------------------------------------
// -----------------------------------     SOA FUNCTIONS     ---------------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "semisparse/soa/base.c"
#include "semisparse/soa/kernels_onepass.c"
#include "semisparse/soa/kernels.c"
#include "semisparse/soa/algebra.c"
#include "semisparse/soa/linalg.c"
#include "semisparse/soa/linalg_tier2.c"
#include "semisparse/soa/utils.c"
#include "semisparse/soa/rom_eval.c"

// -------------------------------------------------------------------------------------------------------
// -------------------------     AOS / IO / GAUSS / CSR FUNCTIONS     ------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "semisparse/array/array.c"
#include "semisparse/io/io.c"
#include "semisparse/gauss/gauss.c"
#include "semisparse/csr/csr.c"
