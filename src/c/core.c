// pthread / POSIX declarations under -std=c99 on glibc (contracts S23). Not defined on Apple or
// Windows, where _POSIX_C_SOURCE would hide non-POSIX declarations.
#if !defined(__APPLE__) && !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <pthread.h>

#include "oti/core.h"

 

// ----------------------------------------------------------------------------------------------------
// ---------------------------------     DHELP FUNCTIONS  ---------------------------------------------
// ----------------------------------------------------------------------------------------------------

#include "core/base.c"

#include "core/utils.c"

#include "core/save.c"

#include "core/sparse_helper.c"
#include "core/semisparse_helper.c"

#include "core/generation.c"


// ----------------------------------------------------------------------------------------------------
// --------------------------------     END DHELP FUNCTIONS   -----------------------------------------
// ----------------------------------------------------------------------------------------------------


