"""
Cython-visible diagonal dense scalar, AoS/SoA arrays, LU, Gauss, and CSR types.
"""

from pyoti.c_otilib cimport dotinum_t, arrdo_t, oarrd_t, oarrd_lu_t, feoarrd_t, lild_t
from libc.stdint cimport uint64_t


cdef class dotinum:
    cdef dotinum_t num
    @staticmethod
    cdef dotinum wrap(dotinum_t value)


cdef class domat:
    cdef oarrd_t arr
    cdef int _ndim
    cdef object __weakref__
    @staticmethod
    cdef domat wrap(oarrd_t value)


cdef class arrdo:
    cdef arrdo_t arr
    cdef int _ndim
    @staticmethod
    cdef arrdo wrap(arrdo_t value)


cdef class _LU:
    cdef oarrd_lu_t factor


# Gauss-point types: a common base holding one feoarrd_t.
cdef class _ddfe:
    cdef feoarrd_t fe
    cdef object __weakref__


cdef class dotife(_ddfe):
    pass


cdef class domatfe(_ddfe):
    pass


# OTI sparse matrices: one pattern, one nnz x 1 SoA value array; a triplet builder.
cdef class csr_matrix:
    cdef domat _val
    cdef object _indices
    cdef object _indptr
    cdef uint64_t _nrows
    cdef uint64_t _ncols


cdef class lil_matrix:
    cdef lild_t lil
