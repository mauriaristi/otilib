

#*****************************************************************************************************
cdef (uint64_t,uint64_t) process_shape(object shape_in):
  """
  PURPOSE: Review if shape can be created as a 2D matrix. (nrows,ncols).

  """
  cdef uint64_t nrows, ncols

  if isinstance(shape_in, int) :

    nrows = shape_in
    ncols = 1

  elif ( len(shape_in) == 1 ):

    nrows = shape_in[0]
    ncols = 1

  elif ( len(shape_in) == 2 ):

    nrows = shape_in[0]
    ncols = shape_in[1]

  else:

    raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))

  # end if 

  return (nrows, ncols)
#-----------------------------------------------------------------------------------------------------


  
  

































#*****************************************************************************************************
cpdef truncate(object humdir, object val, object out = None):
  """
  PURPOSE:  Truncate the imaginary direction of an OTI member.
  
  Supported types:

      -  matso
      -  matsofe
      -  sotinum
      -  sotife
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef matso      O, Ores
  cdef csr_matrix S, Sres
  cdef dmat       R, Rres
  cdef matsofe    F, Fres
  cdef sotinum    o, ores
  cdef coeff_t    r, rres
  cdef sotife     f, fres
  cdef coeff_t   crres
  cdef sotinum_t cores
  cdef fesoti_t  cfres
  cdef darr_t    cRres
  cdef arrso_t   cOres
  cdef fearrso_t cFres
  cdef uint8_t res_flag = 1

  cdef uint64_t i
  cdef object res

  indx, order = _chk_dir(imdir(humdir))

  tval = type(val)

  if out is None:
    res_flag = 0
  # end if 

  _check_math_out("truncate", val, out)
  
  # Scalar Types
  if   tval is sotinum:
    o = val
    if res_flag:
      
      ores = out
      soti_truncate_im_to( indx, order, &o.num, &ores.num, dhl)

    else:

      cores = soti_truncate_im( indx, order, &o.num,  dhl)
      res   = sotinum.create(&cores)

    # end if 
  elif tval is sotife:
    f = val
    if res_flag:
      
      fres = out
      fesoti_truncate_im_to( indx, order, &f.num, &fres.num, dhl)

    else:

      cfres = fesoti_truncate_im( indx, order, &f.num,  dhl)
      res   = sotife.create(&cfres)

    # end if
  # Array Types
  elif tval is matso:
    O = val
    if res_flag:
      
      Ores = _out_matso(out, O)
      arrso_truncate_im_to( indx, order, &O.arr, &Ores.arr, dhl)

    else:

      cOres = arrso_truncate_im( indx, order, &O.arr,  dhl)
      res   = _sk(matso.create(&cOres), O._lk)

    # end if
  elif tval is matsofe:    
    F = val
    if res_flag:

      Fres = out
      fearrso_truncate_im_to( indx, order, &F.arr, &Fres.arr, dhl)

    else:

      cFres = fearrso_truncate_im( indx, order, &F.arr, dhl)
      res   = matsofe.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_truncate_im_to( indx, order, &o.num, &ores.num, dhl)
      # end for 

    else:

      Sres = S.zeros_like()

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_truncate_im_to( indx, order, &o.num, &ores.num, dhl)
      # end for

      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at truncate operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef extract_im(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  matso
      -  matsofe
      -  sotinum
      -  sotife
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef matso      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef matsofe    F, Fres
  cdef sotinum    o, ores
  cdef coeff_t    r, rres
  cdef sotife     f, fres
  cdef coeff_t   crres
  cdef sotinum_t cores
  cdef fesoti_t  cfres
  cdef darr_t    cRres
  cdef arrso_t   cOres
  cdef fearrso_t cFres
  cdef uint8_t res_flag = 1
  cdef int64_t   i 
  cdef object res

  indx, order = _chk_dir(imdir(humdir))

  tval = type(val)

  if out is None:
    res_flag = 0
  # end if 

  _check_math_out("extract_im", val, out)
  
  # Scalar Types
  if   tval is sotinum:
    o = val
    if res_flag:
      
      ores = out
      soti_extract_im_to( indx, order, &o.num, &ores.num, dhl)

    else:

      cores = soti_extract_im( indx, order, &o.num,  dhl)
      res   = sotinum.create(&cores)

    # end if 
  elif tval is sotife:
    f = val
    if res_flag:
      
      fres = out
      fesoti_extract_im_to( indx, order, &f.num, &fres.num, dhl)

    else:

      cfres = fesoti_extract_im( indx, order, &f.num,  dhl)
      res   = sotife.create(&cfres)

    # end if
  # Array Types
  elif tval is matso:
    O = val
    if res_flag:
      
      Ores = _out_matso(out, O)
      arrso_extract_im_to( indx, order, &O.arr, &Ores.arr, dhl)

    else:

      cOres = arrso_extract_im( indx, order, &O.arr,  dhl)
      res   = _sk(matso.create(&cOres), O._lk)

    # end if
  elif tval is matsofe:    
    F = val
    if res_flag:

      Fres = out
      fearrso_extract_im_to( indx, order, &F.arr, &Fres.arr, dhl)

    else:

      cFres = fearrso_extract_im( indx, order, &F.arr, dhl)
      res   = matsofe.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_extract_im_to( indx, order, &o.num, &ores.num, dhl)
      # end for 

    else:

      Sres = S.zeros_like()

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_extract_im_to( indx, order, &o.num, &ores.num, dhl)
      # end for

      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at extract_im operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef extract_deriv(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  matso
      -  matsofe
      -  sotinum
      -  sotife
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef matso      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef matsofe    F, Fres
  cdef sotinum    o, ores
  cdef coeff_t    r, rres
  cdef sotife     f, fres
  cdef coeff_t   crres
  cdef sotinum_t cores
  cdef fesoti_t  cfres
  cdef darr_t    cRres
  cdef arrso_t   cOres
  cdef fearrso_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  indx, order = _chk_dir(imdir(humdir))

  tval = type(val)

  if out is None:
    res_flag = 0
  # end if 

  _check_math_out("extract_deriv", val, out)
  
  # Scalar Types
  if   tval is sotinum:
    o = val
    if res_flag:
      
      ores = out
      soti_extract_deriv_to( indx, order, &o.num, &ores.num, dhl)

    else:

      cores = soti_extract_deriv( indx, order, &o.num,  dhl)
      res   = sotinum.create(&cores)

    # end if 
  elif tval is sotife:
    f = val
    if res_flag:
      
      fres = out
      fesoti_extract_deriv_to( indx, order, &f.num, &fres.num, dhl)

    else:

      cfres = fesoti_extract_deriv( indx, order, &f.num,  dhl)
      res   = sotife.create(&cfres)

    # end if
  # Array Types
  elif tval is matso:
    O = val
    if res_flag:
      
      Ores = _out_matso(out, O)
      arrso_extract_deriv_to( indx, order, &O.arr, &Ores.arr, dhl)

    else:

      cOres = arrso_extract_deriv( indx, order, &O.arr,  dhl)
      res   = _sk(matso.create(&cOres), O._lk)

    # end if
  elif tval is matsofe:    
    F = val
    if res_flag:

      Fres = out
      fearrso_extract_deriv_to( indx, order, &F.arr, &Fres.arr, dhl)

    else:

      cFres = fearrso_extract_deriv( indx, order, &F.arr, dhl)
      res   = matsofe.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_extract_deriv_to( indx, order, &o.num, &ores.num, dhl)
      # end for 

    else:

      Sres = S.zeros_like()

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_extract_deriv_to( indx, order, &o.num, &ores.num, dhl)
      # end for

      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at extract_deriv operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cpdef get_im(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  matso
      -  matsofe
      -  sotinum
      -  sotife
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef matso      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef matsofe    F, Fres
  cdef sotinum    o, ores
  cdef coeff_t    r, rres
  cdef sotife     f, fres
  cdef coeff_t   crres
  cdef sotinum_t cores
  cdef fesoti_t  cfres
  cdef darr_t    cRres
  cdef arrso_t   cOres
  cdef fearrso_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  indx, order = _chk_dir(imdir(humdir))

  tval = type(val)

  if out is None:
    res_flag = 0
  # end if 

  _check_math_out("get_im", val, out)
  
  # Scalar Types
  if   tval is sotinum:
    o = val
    if res_flag:
      
      ores = out
      soti_get_im_to_o( indx, order, &o.num, &ores.num, dhl)

    else:

      cores = soti_get_im_o( indx, order, &o.num,  dhl)
      res   = sotinum.create(&cores)

    # end if 
  elif tval is sotife:
    f = val
    if res_flag:
      
      fres = out
      fesoti_get_im_to( indx, order, &f.num, &fres.num, dhl)

    else:

      cfres = fesoti_get_im( indx, order, &f.num,  dhl)
      res   = sotife.create(&cfres)

    # end if
  # Array Types
  elif tval is matso:
    O = val
    if res_flag:
      
      Ores = _out_matso(out, O)
      arrso_get_im_to( indx, order, &O.arr, &Ores.arr, dhl)

    else:

      cOres = arrso_get_im_o( indx, order, &O.arr,  dhl)
      res   = _sk(matso.create(&cOres), O._lk)

    # end if
  elif tval is matsofe:    
    F = val
    if res_flag:

      Fres = out
      fearrso_get_im_to( indx, order, &F.arr, &Fres.arr, dhl)

    else:

      cFres = fearrso_get_im( indx, order, &F.arr, dhl)
      res   = matsofe.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_get_im_to_o( indx, order, &o.num, &ores.num, dhl)
      # end for 

    else:

      Sres = S.zeros_like()

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_get_im_to_o( indx, order, &o.num, &ores.num, dhl)
      # end for

      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at get_im operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out

#-----------------------------------------------------------------------------------------------------



#*****************************************************************************************************
cpdef get_deriv(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  matso
      -  matsofe
      -  sotinum
      -  sotife
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef matso      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef matsofe    F, Fres
  cdef sotinum    o, ores
  cdef coeff_t    r, rres
  cdef sotife     f, fres
  cdef coeff_t   crres
  cdef sotinum_t cores
  cdef fesoti_t  cfres
  cdef darr_t    cRres
  cdef arrso_t   cOres
  cdef fearrso_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  indx, order = _chk_dir(imdir(humdir))

  tval = type(val)

  if out is None:
    res_flag = 0
  # end if 

  _check_math_out("get_deriv", val, out)
  
  # Scalar Types
  if   tval is sotinum:
    o = val
    if res_flag:
      
      ores = out
      soti_get_deriv_to( indx, order, &o.num, &ores.num, dhl)

    else:

      cores = soti_get_deriv_o( indx, order, &o.num,  dhl)
      res   = sotinum.create(&cores)

    # end if 
  elif tval is sotife:
    f = val
    if res_flag:
      
      fres = out
      fesoti_get_deriv_to( indx, order, &f.num, &fres.num, dhl)

    else:

      cfres = fesoti_get_deriv( indx, order, &f.num,  dhl)
      res   = sotife.create(&cfres)

    # end if
  # Array Types
  elif tval is matso:
    O = val
    if res_flag:
      
      Ores = _out_matso(out, O)
      arrso_get_deriv_to( indx, order, &O.arr, &Ores.arr, dhl)

    else:

      cOres = arrso_get_deriv_o( indx, order, &O.arr,  dhl)
      res   = _sk(matso.create(&cOres), O._lk)

    # end if
  elif tval is matsofe:    
    F = val
    if res_flag:

      Fres = out
      fearrso_get_deriv_to( indx, order, &F.arr, &Fres.arr, dhl)

    else:

      cFres = fearrso_get_deriv( indx, order, &F.arr, dhl)
      res   = matsofe.create(&cFres)

    # end if
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out

      # The holder must have the structure of S: the C routine writes one entry per stored entry.
      if Sres.shape != S.shape:
        raise ValueError(_ndmsg("out_shape", Sres.shape, S.shape))
      # end if

      if Sres.nnz != S.nnz:
        raise ValueError(_ndmsg("out_pattern"))
      # end if

      # ... and its sparsity pattern: the routine writes the entries in the order of S's indices.
      if memcmp(Sres.p_indptr, S.p_indptr, (S.nrows+1)*sizeof(uint64_t)) != 0 or (
         S.nnz > 0 and memcmp(Sres.p_indices, S.p_indices, S.nnz*sizeof(uint64_t)) != 0):
        raise ValueError(_ndmsg("out_pattern"))
      # end if

      # An empty matrix has no entries to differentiate.
      if S.nnz > 0:
        arrso_get_deriv_to( indx, order, &S.arr, &Sres.arr, dhl)
      # end if

    else:

      Sres = S.zeros_like()

      # An empty matrix has no entries to differentiate.
      if S.nnz > 0:
        arrso_get_deriv_to( indx, order, &S.arr, &Sres.arr, dhl)
      # end if

      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at get_deriv operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef get_order_im(ord_t order, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  matso
      -  matsofe
      -  sotinum
      -  sotife
  """
  #***************************************************************************************************
  cdef matso      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef matsofe    F, Fres
  cdef sotinum    o, ores
  cdef coeff_t    r, rres
  cdef sotife     f, fres
  cdef coeff_t   crres
  cdef sotinum_t cores
  cdef fesoti_t  cfres
  cdef darr_t    cRres
  cdef arrso_t   cOres
  cdef fearrso_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  tval = type(val)

  if out is None:
    res_flag = 0
  # end if 

  _check_math_out("get_order_im", val, out)
  
  # Scalar Types
  if   tval is sotinum:
    o = val
    if res_flag:
      
      ores = out
      soti_get_order_im_to( order, &o.num, &ores.num, dhl)

    else:

      cores = soti_get_order_im( order, &o.num,  dhl)
      res   = sotinum.create(&cores)

    # end if 
  elif tval is sotife:
    f = val
    if res_flag:
      
      fres = out
      fesoti_get_order_im_to( order, &f.num, &fres.num, dhl)

    else:

      cfres = fesoti_get_order_im( order, &f.num,  dhl)
      res   = sotife.create(&cfres)

    # end if
  # Array Types
  elif tval is matso:
    O = val
    if res_flag:
      
      Ores = _out_matso(out, O)
      arrso_get_order_im_to( order, &O.arr, &Ores.arr, dhl)

    else:

      cOres = arrso_get_order_im( order, &O.arr,  dhl)
      res   = _sk(matso.create(&cOres), O._lk)

    # end if
  elif tval is matsofe:    
    F = val
    if res_flag:

      Fres = out
      fearrso_get_order_im_to( order, &F.arr, &Fres.arr, dhl)

    else:

      cFres = fearrso_get_order_im( order, &F.arr, dhl)
      res   = matsofe.create(&cFres)

    # end if
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_get_order_im_to( order, &o.num, &ores.num, dhl)
      # end for 

    else:

      Sres = S.zeros_like()

      for i in range(S.data.size):          
        ores = Sres.data[i]
        o    = S.data[i]
        soti_get_order_im_to( order, &o.num, &ores.num, dhl)
      # end for

      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at get_deriv operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out

#-----------------------------------------------------------------------------------------------------





#*****************************************************************************************************
cdef (uint64_t,uint64_t,uint8_t) process_shape_k(object shape_in):
  """
  PURPOSE: The (nrows, ncols) of the 2-D struct and the logical shape kind of a NumPy shape: an int or a
           1-tuple is 1-D (kind 1, stored n x 1), () is 0-D (kind 2, stored 1 x 1), a 2-tuple is 2-D.
  """

  cdef uint64_t nrows, ncols
  cdef uint8_t  kind = 0
  cdef object   extent

  for extent in ((shape_in,) if isinstance(shape_in, (int, np.integer)) else shape_in):

    # A float extent is a TypeError, as in NumPy ("'float' object cannot be interpreted as an integer").
    if _op.index(extent) < 0:

      raise ValueError(_ndmsg("negative_dims"))

    # end if

  # end for

  if isinstance(shape_in, (int, np.integer)):

    nrows = shape_in
    ncols = 1
    kind  = 1

  elif ( len(shape_in) == 0 ):

    nrows = 1
    ncols = 1
    kind  = 2

  elif ( len(shape_in) == 1 ):

    nrows = shape_in[0]
    ncols = 1
    kind  = 1

  elif ( len(shape_in) == 2 ):

    nrows = shape_in[0]
    ncols = shape_in[1]

  else:

    raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))

  # end if

  return (nrows, ncols, kind)
#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef inline uint64_t binSearch_list(list a, uint64_t x):
  """
  PURPOSE:   Binary search in a sorted list. List is assumed to contain 64 bit integers.

  INPUTS:
      - a: List to search in
      - x: Value to search for

  OUTPUTS:
  
      - j: int
          Index at value (if present), or at the point to which
          it can be inserted maintaining order.

  """
  #***************************************************************************************************

  cdef uint64_t hi = len(a)
  cdef uint64_t lo = 0
  cdef uint64_t mid, v

  while lo < hi:

    mid = lo + (hi - lo) // 2

    v = a[mid]

    if v < x:

      lo = mid + 1

    else:

      hi = mid

    # end if

  # end while

  return lo

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
def set_printoptions(float_format="g", terms_print = 4):
  """
  PURPOSE:   Set the print options for OTI numbers.

  INPUTS:
      - float_format: (Default "g") Define the print format for t
      - terms_print: (Default 4) Number of terms to print.

  In order to reset the values to defaults, just call set_printoptions() with no arguments.

  """
  #***************************************************************************************************

  global floatFormat, termsPrint

  floatFormat = float_format
  termsPrint  = terms_print
#-----------------------------------------------------------------------------------------------------


floatFormat= "g"
termsPrint = 4
