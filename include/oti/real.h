#ifndef OTI_REAL_H
#define OTI_REAL_H
// ----------------------------------------------------------------------------------------------------
// ---------------------------------     EXTERNAL LIBRARIES     ---------------------------------------
// ----------------------------------------------------------------------------------------------------

#include "oti/comm.h"
#include <math.h>





// Derivatives of real functions.
#include "real/derivatives.h"

// Array structures (must precede oti/real/ndarray.h because compat_darr.h needs darr_t).
#include "real/array/structures.h"

// n-dimensional double arrays (PLAN-ndarray.md; src/c/real_ndarray.c).
#include "oti/real/ndarray.h"

// Gauss Scalar.
#include "real/scalar/gauss/structures.h"
#include "real/scalar/gauss/base.h"
#include "real/scalar/gauss/algebra.h"
#include "real/scalar/gauss/functions.h"
#include "real/scalar/gauss/utils.h"

// Array Class.
#include "real/array/base.h"
#include "real/array/algebra.h"
#include "real/array/functions.h"
#include "real/array/utils.h"

// Gauss Array.
#include "real/array/gauss/structures.h"
#include "real/array/gauss/base.h"
#include "real/array/gauss/algebra.h"
#include "real/array/gauss/functions.h"
#include "real/array/gauss/utils.h"







#endif
