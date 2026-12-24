
# Dependencies
include "c_otilib/dependencies.pxi"
include "c_otilib/types.pxi"

# Library version.
include "c_otilib/version.pxi"

# include "c_otilib/enums.pxi"

include "c_otilib/core.pxi"
include "c_otilib/real.pxi"
# Real ndarray (PLAN-ndarray.md, Phase 4): generated from include/oti/real/ndarray/*.h and
# include/oti/core/{status,exec}.h by tools/gen_dense_pxi.py.
# Moved before real_gauss.pxi and sparse.pxi in Phase 9 so both can use ndarr_t.
include "c_otilib/real_ndarray.pxi"
include "c_otilib/real_gauss.pxi"
include "c_otilib/sparse.pxi"
include "c_otilib/semisparse.pxi"
include "c_otilib/semisparse_utils.pxi"
include "c_otilib/semisparse_io.pxi"
include "c_otilib/semisparse_gauss.pxi"
include "c_otilib/semisparse_csr.pxi"

# Dense (PLAN-dense-update.md): after sparse and semi-sparse, whose types its declarations use.
# Generated from include/oti/dense/**/*.h by tools/gen_dense_pxi.py.
include "c_otilib/dense.pxi"
include "c_otilib/dense_utils.pxi"
include "c_otilib/dense_io.pxi"
include "c_otilib/dense_gauss.pxi"
include "c_otilib/dense_csr.pxi"

# Diagonal (PLAN-diagonal.md): after real_ndarray, sparse, semisparse, and dense.
# Generated from include/oti/diagonal/**/*.h by tools/gen_diagonal_pxi.py.
include "c_otilib/diagonal.pxi"
include "c_otilib/diagonal_utils.pxi"
include "c_otilib/diagonal_io.pxi"
include "c_otilib/diagonal_gauss.pxi"
include "c_otilib/diagonal_csr.pxi"
include "c_otilib/diagonal_dense.pxi"

# Static algebras.
include "c_otilib/static.pxi"


# FEM
include "c_otilib/fem.pxi"
