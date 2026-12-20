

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

    raise ValueError(" Can't create matrix with more than 2 dimensions.")

  # end if 

  return (nrows, ncols)
#-----------------------------------------------------------------------------------------------------

  
  

#*****************************************************************************************************
cpdef truncate(object humdir, object val, object out = None):
  """
  PURPOSE:  Truncate the imaginary direction of an OTI member.
  
  Supported types:

      -  omatm10n2
      -  feomatm10n2
      -  onumm10n2
      -  feonumm10n2
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef omatm10n2      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef feomatm10n2    F, Fres
  cdef onumm10n2    o, ores
  cdef coeff_t    r, rres
  cdef feonumm10n2     f, fres
  cdef coeff_t   crres
  cdef onumm10n2_t cores
  cdef feonumm10n2_t  cfres
  cdef darr_t    cRres
  cdef oarrm10n2_t   cOres
  cdef feoarrm10n2_t cFres
  cdef uint8_t res_flag = 1

  cdef uint64_t i
  cdef object res

  indx, order = imdir(humdir)

  tval = type(val)

  if tval is omatm10n2:
    if out is not None:
      out[...] = _wrap_dense_result(omat.truncate(val, humdir))
      return out
    return _wrap_dense_result(omat.truncate(val, humdir))

  if out is None:
    res_flag = 0
  # end if 
  
  # Scalar Types
  if   tval is onumm10n2:
    o = val
    if res_flag:
      
      ores = out
      onumm10n2_truncate_im_to( indx, order, &o.num, &ores.num)

    else:

      cores = onumm10n2_truncate_im( indx, order, &o.num)
      res   = onumm10n2.create(&cores)

    # end if 
  elif tval is feonumm10n2:
    f = val
    if res_flag:
      
      fres = out
      feonumm10n2_truncate_im_to( indx, order, &f.num, &fres.num)

    else:

      cfres = feonumm10n2_truncate_im( indx, order, &f.num)
      res   = feonumm10n2.create(&cfres)

    # end if
  # Array Types
  elif tval is omatm10n2:
    O = val
    if res_flag:
      
      Ores = out
      oarrm10n2_truncate_im_to( indx, order, &O.arr, &Ores.arr)

    else:

      cOres = oarrm10n2_truncate_im( indx, order, &O.arr)
      res   = omatm10n2.create(&cOres)

    # end if
  elif tval is feomatm10n2:    
    F = val
    if res_flag:

      Fres = out
      feoarrm10n2_truncate_im_to( indx, order, &F.arr, &Fres.arr)

    else:

      cFres = feoarrm10n2_truncate_im( indx, order, &F.arr)
      res   = feomatm10n2.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out
      oarrm10n2_truncate_im_to( indx, order, &S.arr, &Sres.arr)

    else:

      Sres = S.zeros_like()
      oarrm10n2_truncate_im_to( indx, order, &S.arr, &Sres.arr)
      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at truncate operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef extract_im(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  omatm10n2
      -  feomatm10n2
      -  onumm10n2
      -  feonumm10n2
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef omatm10n2      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef feomatm10n2    F, Fres
  cdef onumm10n2    o, ores
  cdef coeff_t    r, rres
  cdef feonumm10n2     f, fres
  cdef coeff_t   crres
  cdef onumm10n2_t cores
  cdef feonumm10n2_t  cfres
  cdef darr_t    cRres
  cdef oarrm10n2_t   cOres
  cdef feoarrm10n2_t cFres
  cdef uint8_t res_flag = 1
  cdef int64_t   i 
  cdef object res

  indx, order = imdir(humdir)

  tval = type(val)

  if tval is omatm10n2:
    if out is not None:
      out[...] = _wrap_dense_result(omat.extract_im(val, humdir))
      return out
    return _wrap_dense_result(omat.extract_im(val, humdir))

  if out is None:
    res_flag = 0
  # end if 
  
  # Scalar Types
  if   tval is onumm10n2:
    o = val
    if res_flag:
      
      ores = out
      onumm10n2_extract_im_to( indx, order, &o.num, &ores.num)

    else:

      cores = onumm10n2_extract_im( indx, order, &o.num)
      res   = onumm10n2.create(&cores)

    # end if 
  elif tval is feonumm10n2:
    f = val
    if res_flag:
      
      fres = out
      feonumm10n2_extract_im_to( indx, order, &f.num, &fres.num)

    else:

      cfres = feonumm10n2_extract_im( indx, order, &f.num)
      res   = feonumm10n2.create(&cfres)

    # end if
  # Array Types
  elif tval is omatm10n2:
    O = val
    if res_flag:
      
      Ores = out
      oarrm10n2_extract_im_to( indx, order, &O.arr, &Ores.arr)

    else:

      cOres = oarrm10n2_extract_im( indx, order, &O.arr)
      res   = omatm10n2.create(&cOres)

    # end if
  elif tval is feomatm10n2:    
    F = val
    if res_flag:

      Fres = out
      feoarrm10n2_extract_im_to( indx, order, &F.arr, &Fres.arr)

    else:

      cFres = feoarrm10n2_extract_im( indx, order, &F.arr)
      res   = feomatm10n2.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out
      oarrm10n2_extract_im_to( indx, order, &S.arr, &Sres.arr)

    else:

      Sres = S.zeros_like()
      oarrm10n2_extract_im_to( indx, order, &S.arr, &Sres.arr)
      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at extract_im operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef extract_deriv(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  omatm10n2
      -  feomatm10n2
      -  onumm10n2
      -  feonumm10n2
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef omatm10n2      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef feomatm10n2    F, Fres
  cdef onumm10n2    o, ores
  cdef coeff_t    r, rres
  cdef feonumm10n2     f, fres
  cdef coeff_t   crres
  cdef onumm10n2_t cores
  cdef feonumm10n2_t  cfres
  cdef darr_t    cRres
  cdef oarrm10n2_t   cOres
  cdef feoarrm10n2_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  indx, order = imdir(humdir)

  tval = type(val)

  if tval is omatm10n2:
    if out is not None:
      out[...] = _wrap_dense_result(omat.extract_deriv(val, humdir))
      return out
    return _wrap_dense_result(omat.extract_deriv(val, humdir))

  if out is None:
    res_flag = 0
  # end if 
  
  # Scalar Types
  if   tval is onumm10n2:
    o = val
    if res_flag:
      
      ores = out
      onumm10n2_extract_deriv_to( indx, order, &o.num, &ores.num)

    else:

      cores = onumm10n2_extract_deriv( indx, order, &o.num)
      res   = onumm10n2.create(&cores)

    # end if 
  elif tval is feonumm10n2:
    f = val
    if res_flag:
      
      fres = out
      feonumm10n2_extract_deriv_to( indx, order, &f.num, &fres.num)

    else:

      cfres = feonumm10n2_extract_deriv( indx, order, &f.num)
      res   = feonumm10n2.create(&cfres)

    # end if
  # Array Types
  elif tval is omatm10n2:
    O = val
    if res_flag:
      
      Ores = out
      oarrm10n2_extract_deriv_to( indx, order, &O.arr, &Ores.arr)

    else:

      cOres = oarrm10n2_extract_deriv( indx, order, &O.arr)
      res   = omatm10n2.create(&cOres)

    # end if
  elif tval is feomatm10n2:    
    F = val
    if res_flag:

      Fres = out
      feoarrm10n2_extract_deriv_to( indx, order, &F.arr, &Fres.arr)

    else:

      cFres = feoarrm10n2_extract_deriv( indx, order, &F.arr)
      res   = feomatm10n2.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out
      oarrm10n2_extract_deriv_to( indx, order, &S.arr, &Sres.arr)

    else:

      Sres = S.zeros_like()
      oarrm10n2_extract_deriv_to( indx, order, &S.arr, &Sres.arr)
      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at extract_deriv operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef get_im(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  omatm10n2
      -  feomatm10n2
      -  onumm10n2
      -  feonumm10n2
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef omatm10n2      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef feomatm10n2    F, Fres
  cdef onumm10n2    o, ores
  cdef coeff_t    r, rres
  cdef feonumm10n2     f, fres
  cdef coeff_t   crres
  cdef onumm10n2_t cores
  cdef feonumm10n2_t  cfres
  cdef darr_t    cRres
  cdef oarrm10n2_t   cOres
  cdef feoarrm10n2_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  indx, order = imdir(humdir)

  tval = type(val)

  if tval is omatm10n2:
    return omat.get_im(val, humdir)

  if out is None:
    res_flag = 0
  # end if 
  
  # Scalar Types
  if   tval is onumm10n2:
    o = val
    if res_flag:
      
      ores = out
      onumm10n2_get_im_to_o( indx, order, &o.num, &ores.num)

    else:

      cores = onumm10n2_get_im_o( indx, order, &o.num)
      res   = onumm10n2.create(&cores)

    # end if 
  elif tval is feonumm10n2:
    f = val
    if res_flag:
      
      fres = out
      feonumm10n2_get_im_to( indx, order, &f.num, &fres.num)

    else:

      cfres = feonumm10n2_get_im( indx, order, &f.num)
      res   = feonumm10n2.create(&cfres)

    # end if
  # Array Types
  elif tval is omatm10n2:
    O = val
    if res_flag:
      
      Ores = out
      oarrm10n2_get_im_to( indx, order, &O.arr, &Ores.arr)

    else:

      cOres = oarrm10n2_get_im_o( indx, order, &O.arr)
      res   = omatm10n2.create(&cOres)

    # end if
  elif tval is feomatm10n2:    
    F = val
    if res_flag:

      Fres = out
      feoarrm10n2_get_im_to( indx, order, &F.arr, &Fres.arr)

    else:

      cFres = feoarrm10n2_get_im( indx, order, &F.arr)
      res   = feomatm10n2.create(&cFres)

    # end if 
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out
      oarrm10n2_get_im_to( indx, order, &S.arr, &Sres.arr)

    else:

      Sres = S.zeros_like()
      oarrm10n2_get_im_to( indx, order, &S.arr, &Sres.arr)
      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at get_im operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef get_deriv(object humdir, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  omatm10n2
      -  feomatm10n2
      -  onumm10n2
      -  feonumm10n2
  """
  #***************************************************************************************************
  cdef imdir_t indx
  cdef ord_t   order
  cdef omatm10n2      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef feomatm10n2    F, Fres
  cdef onumm10n2    o, ores
  cdef coeff_t    r, rres
  cdef feonumm10n2     f, fres
  cdef coeff_t   crres
  cdef onumm10n2_t cores
  cdef feonumm10n2_t  cfres
  cdef darr_t    cRres
  cdef oarrm10n2_t   cOres
  cdef feoarrm10n2_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  indx, order = imdir(humdir)

  tval = type(val)

  if tval is omatm10n2:
    return omat.get_deriv(val, humdir)

  if out is None:
    res_flag = 0
  # end if 
  
  # Scalar Types
  if   tval is onumm10n2:
    o = val
    if res_flag:
      
      ores = out
      onumm10n2_get_deriv_to( indx, order, &o.num, &ores.num)

    else:

      cores = onumm10n2_get_deriv_o( indx, order, &o.num)
      res   = onumm10n2.create(&cores)

    # end if 
  elif tval is feonumm10n2:
    f = val
    if res_flag:
      
      fres = out
      feonumm10n2_get_deriv_to( indx, order, &f.num, &fres.num)

    else:

      cfres = feonumm10n2_get_deriv( indx, order, &f.num)
      res   = feonumm10n2.create(&cfres)

    # end if
  # Array Types
  elif tval is omatm10n2:
    O = val
    if res_flag:
      
      Ores = out
      oarrm10n2_get_deriv_to( indx, order, &O.arr, &Ores.arr)

    else:

      cOres = oarrm10n2_get_deriv_o( indx, order, &O.arr)
      res   = omatm10n2.create(&cOres)

    # end if
  elif tval is feomatm10n2:    
    F = val
    if res_flag:

      Fres = out
      feoarrm10n2_get_deriv_to( indx, order, &F.arr, &Fres.arr)

    else:

      cFres = feoarrm10n2_get_deriv( indx, order, &F.arr)
      res   = feomatm10n2.create(&cFres)

    # end if
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out
      oarrm10n2_get_deriv_to( indx, order, &S.arr, &Sres.arr)

    else:

      Sres = S.zeros_like()
      oarrm10n2_get_deriv_to( indx, order, &S.arr, &Sres.arr)
      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at get_deriv operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef get_order_im(ord_t order, object val, object out = None):
  """
  PURPOSE:  Extract imaginary direction of the given type.
  
  Supported types:

      -  omatm10n2
      -  feomatm10n2
      -  onumm10n2
      -  feonumm10n2
  """
  #***************************************************************************************************
  cdef omatm10n2      O, Ores
  cdef csr_matrix  S, Sres
  cdef dmat       R, Rres
  cdef feomatm10n2    F, Fres
  cdef onumm10n2    o, ores
  cdef coeff_t    r, rres
  cdef feonumm10n2     f, fres
  cdef coeff_t   crres
  cdef onumm10n2_t cores
  cdef feonumm10n2_t  cfres
  cdef darr_t    cRres
  cdef oarrm10n2_t   cOres
  cdef feoarrm10n2_t cFres
  cdef uint8_t res_flag = 1
  cdef object res

  tval = type(val)

  if out is None:
    res_flag = 0
  # end if 
  
  # Scalar Types
  if   tval is onumm10n2:
    o = val
    if res_flag:
      
      ores = out
      onumm10n2_get_order_im_to( order, &o.num, &ores.num)

    else:

      cores = onumm10n2_get_order_im( order, &o.num)
      res   = onumm10n2.create(&cores)

    # end if 
  elif tval is feonumm10n2:
    f = val
    if res_flag:
      
      fres = out
      feonumm10n2_get_order_im_to( order, &f.num, &fres.num)

    else:

      cfres = feonumm10n2_get_order_im( order, &f.num)
      res   = feonumm10n2.create(&cfres)

    # end if
  # Array Types
  elif tval is omatm10n2:
    O = val
    if res_flag:
      
      Ores = out
      oarrm10n2_get_order_im_to( order, &O.arr, &Ores.arr)

    else:

      cOres = oarrm10n2_get_order_im( order, &O.arr)
      res   = omatm10n2.create(&cOres)

    # end if
  elif tval is feomatm10n2:    
    F = val
    if res_flag:

      Fres = out
      feoarrm10n2_get_order_im_to( order, &F.arr, &Fres.arr)

    else:

      cFres = feoarrm10n2_get_order_im( order, &F.arr)
      res   = feomatm10n2.create(&cFres)

    # end if
  elif tval is csr_matrix:
    S = val
    if res_flag:
      
      Sres = out
      oarrm10n2_get_order_im_to( order, &S.arr, &Sres.arr)

    else:

      Sres = S.zeros_like()
      oarrm10n2_get_order_im_to( order, &S.arr, &Sres.arr)
      res = Sres 

    # end if 
  else:
    raise TypeError("Unsupported types at get_deriv operation.")    
  # end if 

  if res_flag == 0:
    return res
  # end if 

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
cpdef save(object arr, object filename):
  """
  Save a static array in 'OTD' v2 format via pyoti.dense.save.
  """
  _dense.save(arr, filename)
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef read(object filename):
  """
  Read an 'OTD' file via pyoti.dense.read and project onto fixed (k=10, p=2).
  """
  return _wrap_dense_result(_dense.read(filename))
#-----------------------------------------------------------------------------------------------------
