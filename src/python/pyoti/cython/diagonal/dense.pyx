# cython: language_level=3
# cython: c_api_binop_methods=False
"""
Bind diagonal dense scalars (dotinum), SoA/AoS arrays (domat/arrdo), Gauss-point types
(dotife/domatfe), CSR/LIL matrices, and FEM helpers to Python.

All C values returned here are owned by their Python wrappers.
"""

cimport cython
import numpy as np
cimport numpy as np
from libc.stdint cimport int32_t, int64_t, uint8_t, uint64_t, INT64_MAX
from pyoti.c_otilib cimport *
from pyoti.core cimport dHelp, get_cython_dHelp
from pyoti.core import expand_imdir as _expand_direction
from pyoti.full.sparse cimport sotinum, matso
from pyoti.full.semisparse cimport ssotinum, oarrss
from pyoti.full.dense cimport otinum, omat
from pyoti.diagonal.semisparse cimport dssotinum, oarrdss
from numbers import Real
import operator as _operator
from math import comb


# _dhl is used ONLY by to_sparse() conversions (diagonal -> sparse).
cdef dHelp _helper = get_cython_dHelp()
cdef dhelpl_t _dhl = _helper.dhl


# Generic ndarray/buffer/DLPack producers and the shared message table.
include "../real/ndarray/base.pxi"
include "../real/ndarray/messages.pxi"
include "dense/utils.pxi"
include "dense/ndarray.pxi"
include "dense/shape.pxi"
include "dense/scalar/base.pxi"
include "dense/soa/base.pxi"
include "dense/aos/base.pxi"
include "dense/binary.pxi"
include "dense/linalg.pxi"
include "dense/creators.pxi"
include "dense/algebra.pxi"
include "dense/math.pxi"
include "dense/order.pxi"
include "dense/io.pxi"
include "dense/gauss/base.pxi"
include "dense/csr/base.pxi"
include "dense/fem/base.pxi"
