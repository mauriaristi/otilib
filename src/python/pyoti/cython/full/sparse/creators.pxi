
#*****************************************************************************************************
cpdef e( object hum_dir, bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0):
  """
  e( object hum_dir, bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0)

  This function creates a sotinum with value 1 along the specified imaginary direction
  in a human friendly manner.

  
  :param hum_dir: Object that defines the imaginary direction in a human-friendly manner.
  :type hum_dir: list or int.

  :param nbases: Defines the number of imaignary bases of the number. If not set, it will only 
      allocate memory for a single imaginary direction at the specified order. 
  :type nbases: int, optional. Default nbases=0.

  :param order: Optional. Defines the truncation order of the number. The truncation order is defined 
      as the maximum between the order of the given imaginary direction and the order given
      in this parameter.
  :type order: int, optional. Default order=0.

  :param nip: Defines the number of integration points to create this number. This is useful when
      using this with the Gauss-types for numerical integration parameters. If nip is 0,
      then standard types will be used. If nip > 0, then a scalar gauss type will be created. 
  :type nip: int, optional. Default nip=0.
  
  """
  #***************************************************************************************************
  

  global dhl

  _chk_order(order)

  cdef imdir_t indx_hd
  cdef ord_t order_hd, order_res
  cdef bases_t bases_hd
  cdef object res
  cdef sotinum_t ores
  cdef sotife fres
  
  [indx_hd, order_hd] = _chk_dir(imdir(hum_dir))

  order_res = max( order, order_hd )

  if nip == 0: 

    # Create a sotinum
    ores = soti_createReal(0.0, order_res, dhl)

    # Set the coefficient to 1.
    soti_set_item(1.0, indx_hd, order_hd, &ores, dhl) 

    res = sotinum.create(&ores)

  else:
    
    fres = sotife(0.0, nip, order = order_res, nbases = nbases)

    fesoti_set_im_r( 1.0, indx_hd, order_hd, &fres.num, dhl)

    res = fres

  # end if 

  return res

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cpdef zero( bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0):
  """
  zero( bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0)

  This function creates a scalar OTI with real value 0 and every imaginary coefficient zero.

  :param nbases: Define the number of bases to allocate memory in the resulting number.
  :type  nbases: int, optional. Default nbases=0.

  :param order: Define the truncation order used to allocate memory and control operations with the.
      number.
  :type  order: int, optional. Default order=0.

  :param nip: Number of integration points for creating a gauss scalar type.
  :type  nip: int, optional. Default nip=0.

  """
  #***************************************************************************************************
  

  global dhl

  _chk_order(order)

  cdef object     res
  cdef sotinum_t ores
  cdef sotife    fres

  if nip == 0: 

    # Create a sotinum
    ores = soti_createReal_bases(0.0, nbases, order, dhl)

    res = sotinum.create(&ores)

  else:
    
    fres = sotife(0.0, nip, order = order, nbases = nbases)

    res = fres

  # end if 

  return res

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef one( bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0):
  """
  one( bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0)

  This function creates a scalar OTI with real value 1 and every imaginary coefficient as zero.

  :param nbases: Define the number of bases to allocate memory in the resulting number.
  :type  nbases: int, optional. Default nbases=0.

  :param order: Define the truncation order used to allocate memory and control operations with the.
      number.
  :type  order: int, optional. Default order=0.

  :param nip: Number of integration points for creating a gauss scalar type.
  :type  nip: int, optional. Default nip=0.


  """
  #***************************************************************************************************
  

  global dhl

  _chk_order(order)

  cdef object     res
  cdef sotinum_t ores
  cdef sotife    fres

  if nip == 0: 

    # Create a sotinum
    ores = soti_createReal_bases(1.0, nbases, order, dhl)

    res = sotinum.create(&ores)

  else:
    
    fres = sotife(1.0, nip, order = order, nbases = nbases)

    res = fres

  # end if 

  return res

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef number( coeff_t num, bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0):
  """
  number( coeff_t num, bases_t nbases = 0 , ord_t order = 0, uint64_t nip = 0)

  This function creates a scalar OTI with real value `num` and every imaginary coefficient as zero.

  :param num: Define the number of bases to allocate memory in the resulting number.
  :type  num: float or int.

  :param nbases: Define the number of bases to allocate memory in the resulting number.
  :type  nbases: int, optional. Default nbases=0.

  :param order: Define the truncation order used to allocate memory and control operations with the.
      number.
  :type  order: int, optional. Default order=0.

  :param nip: Number of integration points for creating a gauss scalar type.
  :type  nip: int, optional. Default nip=0.


  """
  #***************************************************************************************************
  

  global dhl

  _chk_order(order)

  cdef object     res
  cdef sotinum_t ores
  cdef sotife    fres

  if nip == 0: 

    # Create a sotinum
    ores = soti_createReal_bases(num, nbases, order, dhl)

    res = sotinum.create(&ores)

  else:
    
    fres = sotife(num, nip, order = order, nbases = nbases)

    res = fres

  # end if 

  return res

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cpdef eye(uint64_t size, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  eye(uint64_t size, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0)

  This function creates an identity matrix of shape: (size,size).

  :param size: dimension of the identity matrix to be created.
  :type  num: int.

  :param nbases: Define the number of bases to allocate memory in the object.
  :type  nbases: int, optional. Default nbases=0.

  :param order: Define the truncation order used to allocate memory in the object.
  :type  order: int, optional. Default order=0.

  :param nip: Number of integration points for creating a gauss scalar type.
  :type  nip: int, optional. Default nip=0.

  """
  global dhl

  _chk_order(order)

  cdef arrso_t   Ores
  cdef fearrso_t Fres

  if nip == 0:

    # This will create an matso.
    Ores = arrso_eye_bases(size,nbases,order,dhl)

    return matso.create(&Ores)

  else:

    # This will create a matsofe
    Fres = fearrso_eye_bases(size,nip,nbases,order,dhl)

    return matsofe.create(&Fres)
  
  # end if 

#-----------------------------------------------------------------------------------------------------



#*****************************************************************************************************
cpdef array( object arr, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  array( object arr, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0)
  
  Create a matrix for OTI numbers, according to the given array parameters.

  


  :param arr: Iterable that represents a 0D, 1D, 2D or 3D array. Can be given as a list of values, 
      numpy.ndarray (of dtype float or int), or a scalar value. According to the shape, it will be 
      created as a `matso` or `matsofe` array.

      .. note::

          If `arr` is defined from a list of values, `arr` can contain float, int or OTI values. 
          Complex values are currently not supported.

  :type  : sotinum, list or numpy.ndarray
  
  :param nbases: Define the number of bases to allocate memory in the object.
  :type  nbases: int, optional. Default nbases=0.

  :param order: Define the truncation order used to allocate memory in the object.
  :type  order: int, optional. Default order=0.

  :param nip: Number of integration points for creating a gauss scalar type.
  :type  nip: int, optional. Default nip=0.

  """
  global dhl

  _chk_order(order)

  cdef uint64_t ncols, nrows, i, j, k
  cdef arrso_t   Oarr
  cdef fearrso_t Farr
  cdef matso     Ores
  cdef matsofe   Fres
  cdef object res
  cdef np.ndarray np_arr
  cdef ndarr_t nd
  cdef double* pdata
  cdef int64_t s0, s1, s2
  cdef int status
  cdef bint is_obj_nd

  tin = type(arr)
  
  if ((tin is matso and nip == 0 and order <= arr.order)
      or (tin is matsofe and (nip == 0 or nip == arr.nip) and order <= arr.order)):

    # A copy keeps the order and the nip of arr: any larger order= or another nip= (contracts 11.7)
    # takes the generic path below.
    return arr.copy()

  elif tin is matsofe and (nip == 0 or nip == arr.nip):

    # A larger order= on a matsofe: a matsofe of that order (and the nip of arr) that receives arr.
    Farr = fearrso_zeros_bases( arr.shape[0], arr.shape[1], arr.nip, nbases, max(order, arr.order), dhl)
    res = matsofe.create(&Farr)
    for i in range(arr.shape[0]):
      for j in range(arr.shape[1]):
        res[i,j] = arr[i,j]
    return res

  elif tin is matsofe:

    raise ValueError(_ndmsg("array_nip", nip, arr.nip))

  else:

    is_obj_nd = isinstance(arr, np.ndarray) and (<np.ndarray>arr).dtype == object
    if (not is_obj_nd
        and (PyObject_CheckBuffer(arr)
             or (hasattr(arr, "__dlpack__") and hasattr(arr, "__dlpack_device__")))):

      nd_init_empty(&nd)
      status = nd_from_object(arr, OTI_F64, 0, &nd)
      _nd_status("array", status)

      try:

        if nip == 0 and nd.ndim >= 3:

          raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))

        elif nd.ndim == 0:

          nrows = 1
          ncols = 1
          pdata = <double*>nd.data

          if nip == 0:

            Oarr = arrso_zeros_bases(nrows, ncols, nbases, order, dhl)
            Ores = matso.create(&Oarr)
            if pdata != NULL:
              arrso_set_item_ij_r(pdata[0], 0, 0, &Ores.arr, dhl)
            Ores._lk = 2
            res = Ores

          else:

            Farr = fearrso_zeros_bases(nrows, ncols, nip, nbases, order, dhl)
            Fres = matsofe.create(&Farr)
            if pdata != NULL:
              fearrso_set_item_ij_r(pdata[0], 0, 0, &Fres.arr, dhl)
            res = Fres

          # end if

        elif nd.ndim == 1:

          nrows = <uint64_t>nd.shape[0]
          ncols = 1
          pdata = <double*>nd.data
          s0 = nd.strides[0]

          if nip == 0:

            Oarr = arrso_zeros_bases(nrows, ncols, nbases, order, dhl)
            Ores = matso.create(&Oarr)
            for i in range(nrows):
              arrso_set_item_i_r(pdata[<int64_t>i * s0], i, &Ores.arr, dhl)
            Ores._lk = 1
            res = Ores

          else:

            Farr = fearrso_zeros_bases(nrows, ncols, nip, nbases, order, dhl)
            Fres = matsofe.create(&Farr)
            for i in range(nrows):
              fearrso_set_item_ij_r(pdata[<int64_t>i * s0], i, 0, &Fres.arr, dhl)
            res = Fres

          # end if

        elif nd.ndim == 2:

          nrows = <uint64_t>nd.shape[0]
          ncols = <uint64_t>nd.shape[1]
          pdata = <double*>nd.data
          s0 = nd.strides[0]
          s1 = nd.strides[1]

          if nip == 0:

            Oarr = arrso_zeros_bases(nrows, ncols, nbases, order, dhl)
            Ores = matso.create(&Oarr)
            for i in range(nrows):
              for j in range(ncols):
                arrso_set_item_ij_r(pdata[<int64_t>i * s0 + <int64_t>j * s1], i, j, &Ores.arr, dhl)
            res = Ores

          else:

            Farr = fearrso_zeros_bases(nrows, ncols, nip, nbases, order, dhl)
            Fres = matsofe.create(&Farr)
            for i in range(nrows):
              for j in range(ncols):
                fearrso_set_item_ij_r(pdata[<int64_t>i * s0 + <int64_t>j * s1], i, j, &Fres.arr, dhl)
            res = Fres

          # end if

        elif nd.ndim == 3:

          # Rule C2: first axis is integration points (nip, nrows, ncols).
          if nip != <uint64_t>nd.shape[0]:
            raise ValueError(_ndmsg("array_nip", nip, nd.shape[0]))
          # end if

          nrows = <uint64_t>nd.shape[1]
          ncols = <uint64_t>nd.shape[2]
          pdata = <double*>nd.data
          s0 = nd.strides[0]
          s1 = nd.strides[1]
          s2 = nd.strides[2]

          Farr = fearrso_zeros_bases(nrows, ncols, nip, nbases, order, dhl)
          Fres = matsofe.create(&Farr)
          for k in range(nip):
            for i in range(nrows):
              for j in range(ncols):
                fearrso_set_item_ijk_r(
                    pdata[<int64_t>k * s0 + <int64_t>i * s1 + <int64_t>j * s2],
                    i, j, k, &Fres.arr, dhl)
          res = Fres

        else:

          raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))

        # end if

      finally:

        nd_release(&nd)

      # end try

      return res

    # end if

    # Try generating a numpy array first (Python scalars, lists, tuples, object-dtype ndarrays).
    np_arr = np.array( arr, dtype=object)

    if nip == 0 and np_arr.ndim >= 3:

      raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))

    elif np_arr.ndim == 0:

      # Input is a scalar, Output shape: [1,1] x nip.
      nrows = 1
      ncols = 1

      try:

        if nip == 0:

          Oarr = arrso_zeros_bases( nrows, ncols, nbases, order, dhl)
          Ores = matso.create(&Oarr)
          Ores[0,0] = np_arr.item(0)
          Ores._lk = 2
          res = Ores

        else:
   
          Farr = fearrso_zeros_bases( nrows, ncols, nip, nbases, order, dhl)
          Fres = matsofe.create(&Farr)
          Fres[0,0] = np_arr.item(0)
          res = Fres

        # end if

      except IndexError as exc:

        raise TypeError(str(exc)) from None

      # end try

    elif np_arr.ndim == 1:

      # Input is a one dimensional array, output shape: [nrows,1]x nip
      nrows = np_arr.shape[0]
      ncols = 1

      try:

        if nip == 0:
        
          Oarr = arrso_zeros_bases( nrows, ncols, nbases, order, dhl)
          Ores = matso.create(&Oarr)
          for i in range(nrows):
            Ores[i,0] =  np_arr[i] # Column vectors.
          # end for 
          Ores._lk = 1
          res = Ores

        else:
   
          Farr = fearrso_zeros_bases( nrows, ncols, nip, nbases, order, dhl)
          Fres = matsofe.create(&Farr)
          for i in range(nrows):
            Fres[i,0] =  np_arr[i] # Column vectors.
          # end for
          res = Fres

        # end if

      except IndexError as exc:

        raise TypeError(str(exc)) from None

      # end try

    elif np_arr.ndim == 2:

      # Input is a two dimensional array, output shape: [nrows,ncols] x nip
      nrows = np_arr.shape[0]
      ncols = np_arr.shape[1]

      try:

        if nip == 0:
        
          Oarr = arrso_zeros_bases( nrows, ncols, nbases, order, dhl)
          Ores = matso.create(&Oarr)
          for i in range(nrows):
            for j in range(ncols):
              
              Ores[i,j] = np_arr[i,j]

            # end for 
          # end for 
          res = Ores

        else:
   
          Farr = fearrso_zeros_bases( nrows, ncols, nip, nbases, order, dhl)
          Fres = matsofe.create(&Farr)
          for i in range(nrows):
            for j in range(ncols):
              
              Fres[i,j] = np_arr[i,j] 

            # end for 
          # end for 
          res = Fres

        # end if

      except IndexError as exc:

        raise TypeError(str(exc)) from None

      # end try

    elif np_arr.ndim == 3:

      # Rule C2: first axis is integration points (nip, nrows, ncols).
      if nip != <uint64_t>np_arr.shape[0]:
        raise ValueError(_ndmsg("array_nip", nip, np_arr.shape[0]))
      # end if

      nrows = np_arr.shape[1]
      ncols = np_arr.shape[2]

      Farr = fearrso_zeros_bases( nrows, ncols, nip, nbases, order, dhl)
      Fres = matsofe.create(&Farr)

      try:

        for k in range(nip):
          for i in range(nrows):
            for j in range(ncols):
              
              Fres.set_ijk( np_arr[k,i,j], i, j, k  ) 

            # end for 
          # end for 
        # end for 

      except IndexError as exc:

        raise TypeError(str(exc)) from None

      # end try
      res = Fres

    else:

      raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))
      
    # end if 
  
  return res

#-----------------------------------------------------------------------------------------------------



#*****************************************************************************************************
cpdef zeros( object shape_in, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  PURPOSE: Create matrix filled with zeroes of shape: (nrows,ncols).

  """
  global dhl

  _chk_order(order)
  cdef uint64_t ncols, nrows
  cdef uint8_t kind
  cdef arrso_t Ores
  cdef fearrso_t Fres
  
  nrows, ncols, kind = process_shape_k(shape_in)

  if nip == 0:

    # This will create an matso.
    Ores = arrso_zeros_bases(nrows,ncols,nbases,order,dhl)
    return _sk(matso.create(&Ores), kind)

  else:

    # This will create a matsofe
    Fres = fearrso_zeros_bases(nrows,ncols,nip,nbases,order,dhl)

    return matsofe.create(&Fres)
  
  # end if 

#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef ones( object shape_in, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  PURPOSE: Create matrix filled with ones of shape: (nrows,ncols).

  """
  global dhl

  _chk_order(order)
  cdef uint64_t ncols, nrows
  cdef uint8_t kind
  cdef arrso_t Ores
  cdef fearrso_t Fres
  
  nrows, ncols, kind = process_shape_k(shape_in)


  if nip == 0:

    # This will create an matso.
    Ores = arrso_ones_bases(nrows,ncols,nbases,order,dhl)
    return _sk(matso.create(&Ores), kind)

  else:

    # This will create a matsofe
    Fres = fearrso_ones_bases(nrows,ncols,nip,nbases,order,dhl)
           # fearrso_ones_bases(nrows,ncols,nip,nbases,order,dhl)

    return matsofe.create(&Fres)
  
  # end if 
  
#-----------------------------------------------------------------------------------------------------

