# cython: language_level=3
# cython: c_api_binop_methods=False
"""
Bind diagonal semi-sparse scalars, SoA/AoS arrays, Gauss-point types, CSR/LIL matrices,
and FEM helpers to Python.

All C values returned here are owned by their Python wrappers.
"""

cimport cython
import numpy as np
cimport numpy as np
from libc.stdint cimport int32_t, int64_t, uint8_t, uint64_t, INT64_MAX
from pyoti.c_otilib cimport *
from pyoti.core cimport dHelp, get_cython_dHelp
from pyoti.core import expand_imdir as _expand_direction
from pyoti.sparse cimport sotinum, matso
from pyoti.semisparse cimport ssotinum, oarrss
from pyoti.dense cimport otinum, omat
from numbers import Real
import operator as _operator
from math import comb


# _dhl is used ONLY by to_sparse() conversions (diagonal -> sparse).
cdef dHelp _helper = get_cython_dHelp()
cdef dhelpl_t _dhl = _helper.dhl


# Generic ndarray/buffer/DLPack producers and the shared message table.
include "real/ndarray/base.pxi"
include "real/ndarray/messages.pxi"
include "diagonal/utils.pxi"
include "diagonal/ndarray.pxi"
include "diagonal/shape.pxi"
include "diagonal/scalar/base.pxi"
include "diagonal/soa/base.pxi"
include "diagonal/aos/base.pxi"
include "diagonal/binary.pxi"
include "diagonal/linalg.pxi"
include "diagonal/creators.pxi"
include "diagonal/algebra.pxi"
include "diagonal/math.pxi"
include "diagonal/order.pxi"
include "diagonal/io.pxi"
include "diagonal/gauss/base.pxi"
include "diagonal/csr/base.pxi"
include "diagonal/fem/base.pxi"
