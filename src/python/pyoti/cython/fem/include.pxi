
#-----------------------------------------------------------------------------------------------------
#---------------------------------   EXTERNAL LIBRARIES IMPORTS     ----------------------------------
#-----------------------------------------------------------------------------------------------------
from pyoti.c_otilib cimport *  
cimport cython

from pyoti.core import   number_types, dHelp
from pyoti.core cimport  c_ptr_to_np_1darray_double, ZERO, ONE
from pyoti.core cimport  c_ptr_to_np_2darray_double
from pyoti.core cimport  get_cython_dHelp, dHelp, imdir

from pyoti.real import  dmat
from pyoti.real cimport dmat

import  pyoti.real as r
cimport pyoti.real as r

import  pyoti.full.sparse as soti
cimport pyoti.full.sparse as soti

from pyoti.full.dense import  omat, otinum
from pyoti.full.dense cimport omat, otinum

from pyoti.full.sparse  import e
from pyoti.full.sparse  import sotinum, matso, sotife, matsofe, get_deriv
from pyoti.full.sparse  import zeros, array, ones, eye, truncate, one, zero, number
from pyoti.full.sparse  import det, norm, inv, dot, transpose, sqrt, pow, mul, sum, sub, div
from pyoti.full.sparse  import gauss_integrate, dot_product

# from pyoti.full.sparse cimport e
from pyoti.full.sparse cimport sotinum, matso, sotife, matsofe, get_deriv
from pyoti.full.sparse cimport zeros, array, ones, eye, truncate, one, zero, number
from pyoti.full.sparse cimport det, norm, inv, dot, transpose, sqrt, pow, mul, sum, sub, div
from pyoti.full.sparse cimport gauss_integrate, dot_product



import  numpy as np
cimport numpy as np

#-----------------------------------------------------------------------------------------------------
#---------------------------------   EXTERNAL LIBRARIES IMPORTS     ----------------------------------
#-----------------------------------------------------------------------------------------------------



cdef dHelp h = get_cython_dHelp()
cdef dhelpl_t dhl = h.dhl