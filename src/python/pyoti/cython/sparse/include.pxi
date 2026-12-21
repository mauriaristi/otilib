
#-----------------------------------------------------------------------------------------------------
#---------------------------------   EXTERNAL LIBRARIES IMPORTS     ----------------------------------
#-----------------------------------------------------------------------------------------------------

import numpy as np                  # General numerical library
import warnings
import operator as _op
from numbers import Real
cimport numpy as np                 # C-level functions of numpy
from pyoti.c_otilib cimport *       # OTI lib in C.
cimport cython                      #



import scipy.sparse as sci_spr
from scipy.linalg.lapack import dgetrf as _dgetrf


from libc.stdlib cimport malloc,free      # import memory managment functions.
from libc.stdlib cimport realloc          #    "              "
from libc.string cimport memset, memcpy, memcmp


from pyoti.core import   number_types, dHelp, imdir, print_capabilities
from pyoti.core cimport  ZERO, ONE, get_cython_dHelp, dHelp, imdir, is_integer
from pyoti.core cimport  c_ptr_to_np_1darray_double, c_ptr_to_np_1darray_uint64 
from pyoti.core cimport  c_ptr_to_np_1darray_uint8, error_function


import  pyoti.real as r
cimport pyoti.real as r

from pyoti.real import  dmat
from pyoti.real cimport dmat
from pyoti.real cimport key2d, assign_plan, gauss_key, reshape_shape
from pyoti.real cimport _dmat_out, _dmat_out_shape


# The logical shape kind of a dmat result: the result takes the kind of the operand it follows.
cdef inline object _dmat_like(dmat d, dmat like):
  d._lk = like._lk
  return d

#-----------------------------------------------------------------------------------------------------
#---------------------------------   EXTERNAL LIBRARIES IMPORTS     ----------------------------------
#-----------------------------------------------------------------------------------------------------



cdef dHelp h = get_cython_dHelp()
cdef dhelpl_t dhl = h.dhl

# set_python_error_function(error_function)


# The C stack tuples hold _MAXORDER_OTI + 1 orders: the limit of every order and direction order.
cdef extern from "oti/comm.h":

  cdef enum:
    _MAXORDER_OTI


cdef int _chk_order(object order) except -1:
  # Raise ValueError when an order is outside 0.._MAXORDER_OTI.
  if order < 0 or order > _MAXORDER_OTI:
    raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))
  return 0


cdef object _chk_dir(object pair):
  # Check the order of a parsed direction (imdir result) and return the pair.
  _chk_order(pair[1])
  return pair


cdef inline bint _is_real_ndarray(object obj):
  # Return True for a real numeric numpy.ndarray (floating, integer or bool).
  cdef object dt
  if not isinstance(obj, np.ndarray):
    return False
  dt = (<np.ndarray>obj).dtype
  return (np.issubdtype(dt, np.floating)
          or np.issubdtype(dt, np.integer)
          or np.issubdtype(dt, np.bool_))


cdef object _sp_from_real_ndarray(object arr):
  # Convert a real numeric numpy.ndarray (ndim <= 2) to a matso, or raise ValueError.
  cdef np.ndarray a = <np.ndarray>arr
  if a.ndim > 2:
    raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))
  return array(np.asarray(a, dtype=np.float64))


cdef object _sp_fe_from_real_ndarray(object arr, uint64_t nip):
  # Convert a real numeric numpy.ndarray (ndim <= 2) to a matsofe repeated across nip points.
  cdef np.ndarray a = np.asarray(arr, dtype=np.float64)
  cdef uint64_t nrows, ncols, i, j
  cdef fearrso_t Farr
  cdef matsofe Fres
  if a.ndim > 2:
    raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))
  if a.ndim == 0:
    nrows, ncols = 1, 1
    a = a.reshape(1, 1)
  elif a.ndim == 1:
    nrows, ncols = a.shape[0], 1
    a = a.reshape(nrows, 1)
  else:
    nrows, ncols = a.shape[0], a.shape[1]
  Farr = fearrso_zeros_bases(nrows, ncols, nip, 0, 0, dhl)
  Fres = matsofe.create(&Farr)
  for i in range(nrows):
    for j in range(ncols):
      Fres[i, j] = a[i, j]
  return Fres
