// pthread / POSIX declarations under Release -std=c99 on glibc (not defined on Apple or Windows).
#if !defined(__APPLE__) && !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <pthread.h>

#include "oti/diagonal.h"

// Diagonal OTI numbers (PLAN-diagonal.md).
// Compiled as one C99 translation unit with -ffp-contract=off;-fno-wrapv.
// Per-file static prefixes: dgsm_, dgsb_, dgsa_, dgsf_, dgsu_, dgsr_.

// -------------------------------------------------------------------------------------------------------
// ---------------------------------     SCALAR FUNCTIONS     --------------------------------------------
// -------------------------------------------------------------------------------------------------------

#include "diagonal/scalar/memory.c"
#include "diagonal/scalar/base.c"
#include "diagonal/scalar/algebra.c"
#include "diagonal/scalar/functions.c"
#include "diagonal/scalar/utils.c"
#include "diagonal/scalar/rom_eval.c"
