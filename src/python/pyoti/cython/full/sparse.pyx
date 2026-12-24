

# Append directives
include "common/directives.pxi"

# Append included libraries
include "sparse/include.pxi"

# One table of messages for the four algebras (real/ndarray/messages.pxi).
include "real/ndarray/messages.pxi"

# Real ndarray Python boundary (nd_from_object, nd_to_numpy, _nd_status, ...).
from libc.stdint cimport int32_t, int64_t, INT64_MAX
include "real/ndarray/base.pxi"





#      SCALAR.
# Base functions.
include "sparse/scalar/base.pxi"

# Utilities.
include "sparse/scalar/utils.pxi"

# Math functions.
include "sparse/scalar/math.pxi"

# Gauss array
include "sparse/scalar/gauss.pxi"






#           ARRAY
# Append base class.
include "sparse/array/base.pxi"

# Math operations.
include "sparse/array/math.pxi"

include "sparse/array/math_to.pxi"


# Utilities.
include "sparse/array/utils.pxi"
include "sparse/array/io_v2.pxi"

# Gauss capabilities.
include "sparse/array/gauss.pxi"

# # Append base OTI class. - > Base to create OTI number with other characteristics.
# include "sparse/generic.pxi"













#     SPARSE ARRAY
# Append base class.
include "sparse/sprarray/lil/base.pxi"

include "sparse/sprarray/csr/base.pxi"

include "sparse/sprarray/csc/base.pxi"












# Shape validation (raise ValueError before the C core would exit()).
include "sparse/array/checks.pxi"

# Common functions.
include "sparse/creators.pxi"

include "sparse/utils.pxi"

include "sparse/rom_eval.pxi"

include "sparse/math.pxi"

include "sparse/linalg.pxi"

include "sparse/algebra.pxi"







# FEM helper
include "sparse/fem/base.pxi"



