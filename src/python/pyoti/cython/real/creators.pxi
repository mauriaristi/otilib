#*****************************************************************************************************
cpdef e( object hum_dir, bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0):
  """
  PURPOSE:  To create a sotinum with value 1 at the specified imaginary direction
            in a human friendly manner

  """
  #***************************************************************************************************
  
  cdef object res
  
  # TODO: Support case for when hum_dir is 0, or its imaginary direction is 0.  
  res = number(0.0,nip=nip) 

  return res

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef zero( uint64_t nip = 0):
  """
  PURPOSE:  To create a real scalar with real value 1.

  """
  #***************************************************************************************************
  
  cdef object     res
  cdef dnumfe    fres

  if nip == 0:
    res = 0.0
  else:    
    fres = dnumfe(0.0, nip)
    res = fres
  # end if 

  return res

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef one( uint64_t nip = 0):
  """
  PURPOSE:  To create a real scalar with real value 1.

  """
  #***************************************************************************************************
  
  cdef object     res
  cdef dnumfe    fres

  if nip == 0:
    res = 1.0
  else:    
    fres = dnumfe(1.0, nip)
    res = fres
  # end if 

  return res

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef number( coeff_t num, uint64_t nip = 0):
  """
  PURPOSE:  To create a real with value num 

  """
  #***************************************************************************************************
  
  cdef object     res  
  cdef dnumfe    fres

  if nip == 0: 
    res = num
  else:    
    fres = dnumfe(num, nip)
    res = fres
  # end if 

  return res

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cpdef eye(uint64_t size,   uint64_t nip = 0):
  """
  PURPOSE: Create identity matrix of shape: (size,size).

  """
  

  cdef darr_t   Rres
  cdef fedarr_t Fres

  if nip == 0:

    # This will create an dmat.
    Rres = darr_eye(size)
    return dmat.create(&Rres)

  else:

    # This will create a dmatfe
    Fres = fedarr_eye(size,nip)
    return dmatfe.create(&Fres)
  
  # end if 

#-----------------------------------------------------------------------------------------------------



#*****************************************************************************************************
cdef inline coeff_t _obj_to_coeff(object v) except? -1.0:
  if isinstance(v, (complex, np.complexfloating)):
    raise TypeError("cannot convert complex value to real float64")
  if isinstance(v, (dict, list, tuple, set)):
    raise TypeError("cannot convert {} to real float64".format(type(v).__name__))
  return float(v)

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef array( object arr,   uint64_t nip = 0):
  """
  PURPOSE: Create a matrix for OTI algebra, according to the given array values.

  Array can be:
    - Scalar
    - 0D array
    - 1D array
    - 2D array or
    - 3D array (only when nip > 0, Rule C2: axis 0 is integration points)
    - Any buffer / DLPack producer (zero-copy import before copy into dmat/dmatfe)

  They can contain real values. No complex values are supported yet.

  """


  cdef uint64_t ncols, nrows, i, j, k
  cdef darr_t   Rarr
  cdef fedarr_t Farr
  cdef dmat     Rres
  cdef dmatfe   Fres
  cdef ndarr_t  nd, dst, dst_view
  cdef int64_t  sh[2]
  cdef int32_t  ax[2]
  cdef int      status
  cdef object   res
  cdef np.ndarray np_arr

  tin = type(arr)

  if tin is dmat:

    if nip == 0:
      return arr.copy()
    # end if

    Rres = arr
    Farr = fedarr_zeros(<uint64_t>Rres.nd.shape[0], <uint64_t>Rres.nd.shape[1], nip)
    fedarr_set_R(&Rres.nd, &Farr)
    return dmatfe.create(&Farr)

  elif tin is dmatfe and (nip == 0 or nip == arr.nip):

    # A copy keeps the nip of arr: another nip= is rejected below.
    return arr.copy()

  elif tin is dmatfe:

    raise ValueError(_ndmsg("array_nip", nip, arr.nip))

  # end if

  # Buffer / DLPack fast path (skip object-dtype NumPy arrays; handle them below).
  if not (isinstance(arr, np.ndarray) and (<np.ndarray>arr).dtype == object):

    if PyObject_CheckBuffer(arr) or (hasattr(arr, "__dlpack__") and hasattr(arr, "__dlpack_device__")):

      nd_init_empty(&nd)
      nd_init_empty(&dst)
      nd_init_empty(&dst_view)
      fedarr_init_empty(&Farr)

      try:

        status = nd_from_object(arr, OTI_F64, 0, &nd)
        _nd_status("array", status)

        if nd.ndim == 0:

          if nip == 0:

            sh[0] = 1
            sh[1] = 1
            _nd_status("array", nd_empty(_nd_ctx, 2, sh, ND_LAYOUT_C, &dst))
            (<double*>dst.data)[0] = (<double*>nd.data)[0]
            return dmat.create_view(&dst, 2)

          else:

            Farr = fedarr_zeros(1, 1, nip)
            fedarr_set_R(&nd, &Farr)
            return dmatfe.create(&Farr)

          # end if

        elif nd.ndim == 1:

          nrows = <uint64_t>nd.shape[0]

          if nip == 0:

            sh[0] = nd.shape[0]
            sh[1] = 1
            _nd_status("array", nd_empty(_nd_ctx, 2, sh, ND_LAYOUT_C, &dst))
            if nrows > 0:
              ax[0] = 1
              _nd_status("array", nd_view_squeeze(&dst, 1, ax, &dst_view), &dst)
              with nogil:
                status = nd_assign(_nd_ctx, &nd, &dst_view)
              # end with
              _nd_status("array", status, &dst)
            # end if
            return dmat.create_view(&dst, 1)

          else:

            Farr = fedarr_zeros(nrows, 1, nip)
            fedarr_set_R(&nd, &Farr)
            return dmatfe.create(&Farr)

          # end if

        elif nd.ndim == 2:

          nrows = <uint64_t>nd.shape[0]
          ncols = <uint64_t>nd.shape[1]

          if nip == 0:

            with nogil:
              status = nd_copy(_nd_ctx, &nd, ND_LAYOUT_C, &dst)
            # end with
            _nd_status("array", status, &nd)
            return dmat.create_view(&dst, 0)

          else:

            Farr = fedarr_zeros(nrows, ncols, nip)
            fedarr_set_R(&nd, &Farr)
            return dmatfe.create(&Farr)

          # end if

        elif nd.ndim == 3:

          # Rule C2: rank-3 requires nip > 0 with axis 0 = integration points.
          if nip == 0:

            raise ValueError(_ndmsg("rank_limit", "pyoti.real", 2))

          # end if

          if <uint64_t>nd.shape[0] != nip:

            raise ValueError(_ndmsg("array_nip", nip, nd.shape[0]))

          # end if

          nrows = <uint64_t>nd.shape[1]
          ncols = <uint64_t>nd.shape[2]
          Farr = fedarr_zeros(nrows, ncols, nip)

          if nip > 0 and nrows > 0 and ncols > 0:

            with nogil:
              status = nd_assign(_nd_ctx, &nd, &Farr.nd)
            # end with
            _nd_status("array", status, &Farr.nd)

          # end if

          return dmatfe.create(&Farr)

        else:

          raise ValueError(_ndmsg("rank_limit", "pyoti.real", 2))

        # end if

      finally:

        nd_release(&dst_view)
        nd_release(&dst)
        nd_release(&nd)
        fedarr_free(&Farr)

      # end try

    # end if

  # end if

  # Fallback: Python lists, tuples, scalars, or object-dtype NumPy arrays.
  np_arr = np.array( arr, dtype=object)

  if   np_arr.ndim == 0:

    # Input is a scalar, Output shape: [1,1] x nip.
    nrows = 1
    ncols = 1

    if nip == 0:

      Rarr = darr_zeros( nrows, ncols)
      Rres = dmat.create(&Rarr)
      Rres[0,0] = _obj_to_coeff(np_arr.item(0))
      Rres._lk = 2
      res = Rres

    else:

      Farr = fedarr_zeros( nrows, ncols, nip)
      Fres = dmatfe.create(&Farr)
      Fres[0,0] = _obj_to_coeff(np_arr.item(0))
      res = Fres

    # end if

  elif np_arr.ndim == 1:

    # Input is a one dimensional array, output shape: [nrows,1]x nip
    nrows = np_arr.shape[0]
    ncols = 1

    if nip == 0:

      Rarr = darr_zeros( nrows, ncols)
      Rres = dmat.create(&Rarr)
      for i in range(nrows):
        Rres[i,0] = _obj_to_coeff(np_arr[i]) # Column vectors.
      # end for
      Rres._lk = 1
      res = Rres

    else:

      Farr = fedarr_zeros( nrows, ncols, nip)
      Fres = dmatfe.create(&Farr)
      for i in range(nrows):
        Fres[i,0] = _obj_to_coeff(np_arr[i]) # Column vectors.
      # end for
      res = Fres

    # end if

  elif np_arr.ndim == 2:

    # Input is a two dimensional array, output shape: [nrows,ncols] x nip
    nrows = np_arr.shape[0]
    ncols = np_arr.shape[1]

    if nip == 0:

      Rarr = darr_zeros( nrows, ncols)
      Rres = dmat.create(&Rarr)
      for i in range(nrows):
        for j in range(ncols):

          Rres[i,j] = _obj_to_coeff(np_arr[i,j])

        # end for
      # end for
      res = Rres

    else:

      Farr = fedarr_zeros( nrows, ncols, nip)
      Fres = dmatfe.create(&Farr)
      for i in range(nrows):
        for j in range(ncols):

          Fres[i,j] = _obj_to_coeff(np_arr[i,j])

        # end for
      # end for
      res = Fres

    # end if

  elif np_arr.ndim == 3:

    # Rule C2: rank-3 requires nip > 0 with axis 0 = integration points.
    if nip == 0:

      raise ValueError(_ndmsg("rank_limit", "pyoti.real", 2))

    # end if

    if <uint64_t>np_arr.shape[0] != nip:

      raise ValueError(_ndmsg("array_nip", nip, np_arr.shape[0]))

    # end if

    nrows = np_arr.shape[1]
    ncols = np_arr.shape[2]

    Farr = fedarr_zeros( nrows, ncols, nip)
    Fres = dmatfe.create(&Farr)

    for k in range(nip):
      for i in range(nrows):
        for j in range(ncols):

          Fres.set_ijk( _obj_to_coeff(np_arr[k,i,j]), i, j, k  )

        # end for
      # end for
    # end for
    res = Fres

  else:

    raise ValueError(_ndmsg("rank_limit", "pyoti.real", 2))

  # end if

  return res

#-----------------------------------------------------------------------------------------------------



#*****************************************************************************************************
cpdef zeros( object shape_in, uint64_t nip = 0):
  """
  PURPOSE: Create matrix filled with zeroes of shape: (nrows,ncols).

  """
  
  cdef uint64_t ncols, nrows
  cdef uint8_t kind
  cdef darr_t Rres
  cdef fedarr_t Fres
  
  nrows, ncols, kind = process_shape_k(shape_in)

  if nip == 0:

    # This will create an dmat.
    Rres = darr_zeros(nrows,ncols)

    return _dmat_k(dmat.create(&Rres), kind)

  else:

    # This will create a dmatfe
    Fres = fedarr_zeros(nrows,ncols,nip)

    return dmatfe.create(&Fres)
  
  # end if 

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef ones( object shape_in, uint64_t nip = 0):
  """
  PURPOSE: Create matrix filled with ones of shape: (nrows,ncols).

  """
  
  cdef uint64_t ncols, nrows
  cdef uint8_t kind
  cdef darr_t Rres
  cdef fedarr_t Fres
  
  nrows, ncols, kind = process_shape_k(shape_in)

  if nip == 0:

    # This will create an dmat.
    Rres = darr_ones(nrows,ncols)

    return _dmat_k(dmat.create(&Rres), kind)

  else:

    # This will create a dmatfe
    Fres = fedarr_ones(nrows,ncols,nip)
           # fedarr_ones(nrows,ncols,nip)

    return dmatfe.create(&Fres)
  
  # end if 
  
#-----------------------------------------------------------------------------------------------------

