"""
Cython-visible diagonal semi-sparse scalar, AoS/SoA arrays, LU, Gauss, and CSR types.
"""

from pyoti.c_otilib cimport dssotinum_t, arrdss_t, oarrdss_t, oarrdss_lu_t, feoarrdss_t, lildss_t
from libc.stdint cimport uint64_t


cdef class dssotinum:
    cdef dssotinum_t num
    @staticmethod
    cdef dssotinum wrap(dssotinum_t value)


cdef class oarrdss:
    cdef oarrdss_t arr
    cdef int _ndim
    cdef object __weakref__
    @staticmethod
    cdef oarrdss wrap(oarrdss_t value)


cdef class arrdss:
    cdef arrdss_t arr
    cdef int _ndim
    @staticmethod
    cdef arrdss wrap(arrdss_t value)


cdef class _LU:
    cdef oarrdss_lu_t factor


# Gauss-point types: a common base holding one feoarrdss_t.
cdef class _dssfe:
    cdef feoarrdss_t fe
    cdef object __weakref__


cdef class dssotife(_dssfe):
    pass


cdef class oarrdssfe(_dssfe):
    pass


# OTI sparse matrices: one pattern, one nnz x 1 SoA value array; a triplet builder.
cdef class csr_matrix:
    cdef oarrdss _val
    cdef object _indices
    cdef object _indptr
    cdef uint64_t _nrows
    cdef uint64_t _ncols


cdef class lil_matrix:
    cdef lildss_t lil
