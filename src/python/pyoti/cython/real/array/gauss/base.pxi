

# ::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::
# ::::::::::::::::::::::::::::::::::     CLASS  dmatfe    :::::::::::::::::::::::::::::::::::::::::::
# ::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::
@cython.freelist(32)
cdef class dmatfe:
  #---------------------------------------------------------------------------------------------------
  #------------------------------------   DEFINITION OF ATTRIBUTES   ---------------------------------
  #---------------------------------------------------------------------------------------------------
  
  #                                --->      Look in dense.pxd    <---

  # Tell NumPy to defer binary ops to dmatfe's reflected methods (matching dmat/matso/matsofe).
  __array_ufunc__ = None

  #---------------------------------------------------------------------------------------------------  


  #***************************************************************************************************
  def __cinit__(self, *args, **kwargs):
    """
    PURPOSE:      Allocation hook: the descriptor starts empty.
    """
    #*************************************************************************************************

    fedarr_init_empty(&self.arr)

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  
  def __init__(self, shape, uint64_t nip): 
    """
    PURPOSE:      Python level constructor of the dmatfe class.

    DESCRIPTION:  Creates a new matrix, reserving memory Assumes coefficient values to be all zeroes.
                 
    """
    #*************************************************************************************************
    
    
    cdef uint64_t i,j
    cdef ord_t ordi

    fedarr_free(&self.arr)

    #
    if (isinstance(shape, tuple)):

      ndim = len(shape)
            
      if( ndim == 1 ):
      
        self.arr = fedarr_zeros(shape[0], 1, nip) 
      
      elif(ndim == 2):

        self.arr = fedarr_zeros(shape[0], shape[1], nip) 

      else:

        raise ValueError("Cant create dmatfe for dimensions greater than 2.")
      
      # end if   
       
    elif(isinstance(shape,int)):

      self.arr = fedarr_zeros(shape, 1, nip)

    else:

      raise ValueError("Input should be either tuple or integer.")

    # end if 
    
    self.FLAGS = 1



  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  def __dealloc__(self): 
    """
    PURPOSE:      Destructor of the class.                   
    """
    #*************************************************************************************************
    
    if self.FLAGS == 1:
    
      fedarr_free(&self.arr)

    # end if 
    
  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  @property
  def nip(self): 
    """
    PURPOSE:     Return the number of integration points. 
    """
    #*************************************************************************************************

    return fedarr_nip(&self.arr)

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  @property
  def shape(self): 
    """
    PURPOSE:      Return the shape of the stored matrix. 
    """
    #*************************************************************************************************

    return (fedarr_nrows(&self.arr), fedarr_ncols(&self.arr))

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  @property
  def real(self):
    """
    PURPOSE:      Get a numpy array with all coefficients in the real direction.

    """
    #*************************************************************************************************

    return self.copy()

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  @property
  def real_numpy(self):
    """
    PURPOSE:      Get a numpy array with all coefficients in the real direction.

    """
    #*************************************************************************************************

    cdef np.ndarray[coeff_t, ndim=3] tmp
    cdef uint64_t i, j, k
    cdef uint64_t nrows = fedarr_nrows(&self.arr)
    cdef uint64_t ncols = fedarr_ncols(&self.arr)
    cdef uint64_t nip = fedarr_nip(&self.arr)
    cdef coeff_t soti_tmp

    tmp = np.empty( (nrows, ncols, nip) , dtype = np.float64)

    for k in range(nip):
      for i in range(nrows):
        for j in range(ncols):
          
          soti_tmp = fedarr_get_item_ijk(&self.arr, i, j, k);
          tmp[i,j,k] = soti_tmp
        
        # end for
      # end for
    # end for

    return tmp

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  @staticmethod
  cdef dmatfe create(fedarr_t* arr, uint8_t FLAGS = 1):
    """
    PURPOSE:      C-level constructor of the class. Use this when creating objects within 
                  Cython
                  
    """
    #*************************************************************************************************

    # create new empty object:
    cdef dmatfe res = <dmatfe> dmatfe.__new__(dmatfe)

    if FLAGS & 1:

      nd_move(&arr.nd, &res.arr.nd)
      res.FLAGS = 1

    elif arr.nd.buf != NULL:

      _nd_status("dmatfe", nd_view_retain(&arr.nd, &res.arr.nd), &arr.nd)
      res.FLAGS = 1

    else:

      fedarr_init_empty(&res.arr)
      res.FLAGS = 0

    # end if

    return res

  #--------------------------------------------------------------------------------------------------- 

  #*************************************************************************************************** 
  def short_repr(self):
    """
    PURPOSE:      A short representation of the object.
  
    """
    #*************************************************************************************************

    

    out =  "dmatfe< "
    out += "nip: "+str(self.nip)+ ", "
    out += "re:\n"
    # first print the real part:
    out += repr( self.real )

    out += ">"

    return out

  #--------------------------------------------------------------------------------------------------- 

  #*************************************************************************************************** 
  def long_repr(self):
    """
    PURPOSE:      A short representation of the object.
  
    """
    #*************************************************************************************************

    

    cdef np.ndarray[uint64_t, ndim=1] tmp 

    out =  "dmatfe< "
    out += "shape: "+str(self.shape)+ ", "
    out += "re:\n"
    # first print the real part:
    out += repr( self.real )

    out += ">"

    return out

  #---------------------------------------------------------------------------------------------------

  #*************************************************************************************************** 
  def list_repr(self):
    """
    PURPOSE:      A short representation of the object.
  
    """
    #*************************************************************************************************

    

    cdef uint64_t i
    cdef dmat tmp

    out =  "dmatfe< "
    out += "nip: "+str(self.nip)+ ", \n"

    for i in range(self.nip):

      out += "(Integration point - {0:d}) \n".format(i)
      out += "-------------------------\n"
      
      tmp = self.get_ip( i )
      
      out += tmp.__str__()
      
      out += "\n"
      out += "-------------------------\n"
     
    # end for 

    out += ">"

    return out

  #---------------------------------------------------------------------------------------------------

  #*************************************************************************************************** 
  def __repr__(self):
    """
    PURPOSE:      Representation of the object.
  
    """
    #*************************************************************************************************

    
  
    cdef coeff_t d_num

    out  = self.list_repr()

    return out

  #--------------------------------------------------------------------------------------------------- 
  

  #***************************************************************************************************
  def __str__(self):
    """
    PURPOSE:      Create a string representation of the object.    
    """
    #*************************************************************************************************

    out  = self.list_repr()

    return out

  #---------------------------------------------------------------------------------------------------  



  #***************************************************************************************************
  def  __getitem__(self, val):
    """
    PURPOSE: Get the value of an element of the item.
    """
    #*************************************************************************************************

    val = gauss_key(val, fedarr_nrows(&self.arr), fedarr_ncols(&self.arr))

    cdef coeff_t ores
    cdef fednum_t  fres
    cdef fedarr_t Fres
    cdef object res = None
    cdef int64_t starti, stopi, stepi
    cdef int64_t startj, stopj, stepj

    tval = type(val)
    
    if tval == int:
      
      # This is a slice
      if val < fedarr_nrows(&self.arr):
        
        starti, stopi, stepi = slice( val, val+1, None).indices( fedarr_nrows(&self.arr) )
        startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

        Fres = fedarr_get_slice( &self.arr, starti, stopi, stepi, startj, stopj, stepj)
        res  = dmatfe.create(&Fres)

      else:

        raise IndexError("Index out of bounds.")

      # end if 

    #   ores = arrso_get_item_ij( &self.arr, val[0], val[1])
    #   res  = sotinum.create( &ores, FLAGS = 0 )

    elif tval == slice: #slice of multiple items
      
      # print(val)
      # This is a slice
      starti, stopi, stepi = val.indices( fedarr_nrows(&self.arr) )
      startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

      # print("i: ( {0}, {1}, {2})".format(starti, stopi, stepi) )
      # print("j: ( {0}, {1}, {2})".format(startj, stopj, stepj) )

      Fres = fedarr_get_slice( &self.arr, starti, stopi, stepi, startj, stopj, stepj)
      res  = dmatfe.create(&Fres)
    
    elif tval == tuple:
      
      if len(val) == 2:

        tval0 = type(val[0])
        tval1 = type(val[1])

        if   tval0 == int and tval1 == int:
          
          # print("Case 1")
          if val[0] < fedarr_nrows(&self.arr) and val[1] < fedarr_ncols(&self.arr):
          
            fres = fedarr_get_item_ij( &self.arr, val[0], val[1])
            res  = dnumfe.create( &fres )
          
          else:

            raise IndexError("Index out of bounds.")

          # end if 

        elif tval0 == int and tval1 == slice:

          # print("Case 2")
          if val[0] < fedarr_nrows(&self.arr):

            starti, stopi, stepi = slice(val[0], val[0]+1, None).indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

            Fres = fedarr_get_slice( &self.arr, starti, stopi, stepi, startj, stopj, stepj)
            res  = dmatfe.create(&Fres)  

          else:

            raise IndexError("Index out of bounds.")

          # end if 

        elif tval0 == slice and tval1 == int:

          # print("Case 3")
          if val[1] < fedarr_ncols(&self.arr):

            starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = slice(val[1], val[1]+1, None).indices( fedarr_ncols(&self.arr) )

            Fres = fedarr_get_slice( &self.arr, starti, stopi, stepi, startj, stopj, stepj)
            res  = dmatfe.create(&Fres)  

          else:

            raise IndexError("Index out of bounds.")

          # end if 


        elif tval0 == slice and tval1 == slice:

          # print("Case 3")
          starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
          startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

          Fres = fedarr_get_slice( &self.arr, starti, stopi, stepi, startj, stopj, stepj)
          res  = dmatfe.create(&Fres) 

        else:

          raise IndexError("ERROR: double index ( , ) only integers, slices (`:`) are valid indices")

        # end if 

      else:

        raise IndexError("ERROR: Getting integration points by index is not yet supported.")

      # end if 

    else:

      raise IndexError("ERROR: only integers, slices (`:`) are valid indices")

    # end if

    return res

  #---------------------------------------------------------------------------------------------------  


  #***************************************************************************************************
  def __setitem__(self, indices, value):
    """
    PURPOSE: Set an element of the item to the specified value.
    """
    #*************************************************************************************************
    
    indices = gauss_key(indices, fedarr_nrows(&self.arr), fedarr_ncols(&self.arr))


    tvalue = type(value)

    if   ( tvalue == dnumfe ):

      self.__setitem__f( indices, value )

    elif ( tvalue == dmat ):

      self.__setitem__R( indices, value )

    elif ( tvalue == dmatfe ):

      self.__setitem__F( indices, value )

    elif ( tvalue in number_types ):

      self.__setitem__r( indices, value )

    else:
      raise IndexError("ERROR: Cant set item of type {0} in dmatfe object.".format(tvalue))
    # end if 

  #--------------------------------------------------------------------------------------------------- 

  #***************************************************************************************************
  cdef __setitem__r(self, object val, coeff_t value):
    """
    PURPOSE: Set item from real value.
    """
    #*************************************************************************************************
    

    tval = type(val)

    if tval == int:
      
      # This is a slice
      if val < fedarr_nrows(&self.arr):
        
        starti, stopi, stepi = slice( val, val+1, None).indices( fedarr_nrows(&self.arr) )
        startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

        fedarr_set_slice_r( value, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
        
      else:
        raise IndexError("Index out of bounds.")
      # end if 

    elif tval == slice: #slice of multiple items
      
      # This is a slice
      starti, stopi, stepi = val.indices( fedarr_nrows(&self.arr) )
      startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

      fedarr_set_slice_r( value, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
    
    elif tval == tuple:
      
      if len(val) == 2:

        tval0 = type(val[0])
        tval1 = type(val[1])

        if ( tval0 == int and tval1 == int ):
          
          if val[0] < fedarr_nrows(&self.arr) and val[1] < fedarr_ncols(&self.arr):
          
            fedarr_set_item_ij_r( value, val[0], val[1], &self.arr)
            
          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == int and tval1 == slice):

          if val[0] < fedarr_nrows(&self.arr):

            starti, stopi, stepi = slice(val[0], val[0]+1, None).indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_r( value, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == int):

          if val[1] < fedarr_ncols(&self.arr):

            starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = slice(val[1], val[1]+1, None).indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_r(value, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == slice):

          starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
          startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

          fedarr_set_slice_r( value, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

        else:
          raise IndexError("ERROR: double index ( , ) only integers, slices (`:`) are valid indices")
        # end if 

      else:
        raise IndexError("ERROR: Getting integration points by index is not yet supported.")
      # end if 

    else:
      raise IndexError("ERROR: only integers, slices (`:`) are valid indices")
    # end if

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  cdef __setitem__f(self,  object val, dnumfe value):
    """
    PURPOSE: Set item from dnumfe value.
    """
    #*************************************************************************************************
    

    tval = type(val)

    if tval == int:
      
      # This is a slice
      if val < fedarr_nrows(&self.arr):
        
        starti, stopi, stepi = slice( val, val+1, None).indices( fedarr_nrows(&self.arr) )
        startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

        fedarr_set_slice_f( &value.num, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
        
      else:
        raise IndexError("Index out of bounds.")
      # end if 

    elif tval == slice: #slice of multiple items
      
      # This is a slice
      starti, stopi, stepi = val.indices( fedarr_nrows(&self.arr) )
      startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

      fedarr_set_slice_f( &value.num, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
    
    elif tval == tuple:
      
      if len(val) == 2:

        tval0 = type(val[0])
        tval1 = type(val[1])

        if ( tval0 == int and tval1 == int ):
          
          if val[0] < fedarr_nrows(&self.arr) and val[1] < fedarr_ncols(&self.arr):
          
            fedarr_set_item_ij_f( &value.num, val[0], val[1], &self.arr)
            
          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == int and tval1 == slice):

          if val[0] < fedarr_nrows(&self.arr):

            starti, stopi, stepi = slice(val[0], val[0]+1, None).indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_f( &value.num, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == int):

          if val[1] < fedarr_ncols(&self.arr):

            starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = slice(val[1], val[1]+1, None).indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_f( &value.num, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == slice):

          starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
          startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

          fedarr_set_slice_f( &value.num, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

        else:
          raise IndexError("ERROR: double index ( , ) only integers, slices (`:`) are valid indices")
        # end if 

      else:
        raise IndexError("ERROR: Getting integration points by index is not yet supported.")
      # end if 

    else:
      raise IndexError("ERROR: only integers, slices (`:`) are valid indices")
    # end if


  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  cdef __setitem__F(self,  object val, dmatfe value):
    """
    PURPOSE: Set item from dmatfe value.
    """
    #*************************************************************************************************
    

    tval = type(val)

    if tval == int:
      
      # This is a slice
      if val < fedarr_nrows(&self.arr):
        
        starti, stopi, stepi = slice( val, val+1, None).indices( fedarr_nrows(&self.arr) )
        startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

        fedarr_set_slice_F( &value.arr, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
        
      else:
        raise IndexError("Index out of bounds.")
      # end if 

    elif tval == slice: #slice of multiple items
      
      # This is a slice
      starti, stopi, stepi = val.indices( fedarr_nrows(&self.arr) )
      startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

      fedarr_set_slice_F( &value.arr, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
    
    elif tval == tuple:
      
      if len(val) == 2:

        tval0 = type(val[0])
        tval1 = type(val[1])

        if (tval0 == int and tval1 == slice):

          if val[0] < fedarr_nrows(&self.arr):

            starti, stopi, stepi = slice(val[0], val[0]+1, None).indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_F( &value.arr, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == int):

          if val[1] < fedarr_ncols(&self.arr):

            starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = slice(val[1], val[1]+1, None).indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_F( &value.arr, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == slice):

          starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
          startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

          fedarr_set_slice_F( &value.arr, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

        else:
          raise IndexError("ERROR: double index ( , ) only integers, slices (`:`) are valid indices")
        # end if 

      else:
        raise IndexError("ERROR: Getting integration points by index is not yet supported.")
      # end if 

    else:
      raise IndexError("ERROR: only integers, slices (`:`) are valid indices")
    # end if

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  cdef __setitem__R(self,  object val, dmat value):
    """
    PURPOSE: Set item from dmatfe value.
    """
    #*************************************************************************************************

    # end if

    tval = type(val)

    if tval == int:

      # This is a slice
      if val < fedarr_nrows(&self.arr):

        starti, stopi, stepi = slice( val, val+1, None).indices( fedarr_nrows(&self.arr) )
        startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

        fedarr_set_slice_R( &value.nd, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
        
      else:
        raise IndexError("Index out of bounds.")
      # end if 

    elif tval == slice: #slice of multiple items
      
      # This is a slice
      starti, stopi, stepi = val.indices( fedarr_nrows(&self.arr) )
      startj, stopj, stepj = slice(None, None, None).indices( fedarr_ncols(&self.arr) )

      fedarr_set_slice_R( &value.nd, starti, stopi, stepi, startj, stopj, stepj, &self.arr)
    
    elif tval == tuple:
      
      if len(val) == 2:

        tval0 = type(val[0])
        tval1 = type(val[1])

        if (tval0 == int and tval1 == slice):

          if val[0] < fedarr_nrows(&self.arr):

            starti, stopi, stepi = slice(val[0], val[0]+1, None).indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_R( &value.nd, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == int):

          if val[1] < fedarr_ncols(&self.arr):

            starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
            startj, stopj, stepj = slice(val[1], val[1]+1, None).indices( fedarr_ncols(&self.arr) )

            fedarr_set_slice_R( &value.nd, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

          else:
            raise IndexError("Index out of bounds.")
          # end if 

        elif (tval0 == slice and tval1 == slice):

          starti, stopi, stepi = val[0].indices( fedarr_nrows(&self.arr) )
          startj, stopj, stepj = val[1].indices( fedarr_ncols(&self.arr) )

          fedarr_set_slice_R( &value.nd, starti, stopi, stepi, startj, stopj, stepj, &self.arr)

        else:
          raise IndexError("ERROR: double index ( , ) only integers, slices (`:`) are valid indices")
        # end if 

      else:
        raise IndexError("ERROR: Getting integration points by index is not yet supported.")
      # end if 

    else:
      raise IndexError("ERROR: only integers, slices (`:`) are valid indices")
    # end if

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  def copy(self):
    """
    PURPOSE: Copy to a new object.
    """
    #*************************************************************************************************
    
    cdef fedarr_t res = fedarr_copy(&self.arr)

    return dmatfe.create(&res)
  #---------------------------------------------------------------------------------------------------


  #***************************************************************************************************
  def __neg__(self):
    """
    PURPOSE: Negation overload.
    """
    #*************************************************************************************************
    
    cdef fedarr_t res = fedarr_neg(&self.arr)

    return dmatfe.create(&res)
  #---------------------------------------------------------------------------------------------------




  #***************************************************************************************************
  def __add__(self, other):
    """
    PURPOSE: Addition overload.
    """
    #*************************************************************************************************
    
    
    
    cdef fedarr_t res 
    cdef dmatfe Flhs,Frhs
    cdef dnumfe  flhs,frhs
    cdef dmat    Dlhs,Drhs
    cdef coeff_t rlhs,rrhs

    if _is_real_ndarray(self):
      self = _dmat_from_real_ndarray(self)
    elif _is_real_ndarray(other):
      other = _dmat_from_real_ndarray(other)
    # end if
    
    tlhs = type(self)
    trhs = type(other)
    
    if (tlhs == trhs):     # FF

      Flhs = self
      Frhs = other

      res = fedarr_sum_FF(&Flhs.arr,&Frhs.arr)

    elif (tlhs == dnumfe): # fF

      flhs = self
      Frhs = other

      res = fedarr_sum_fF(&flhs.num,&Frhs.arr)

    elif (trhs == dnumfe): # Ff

      Flhs = self
      frhs = other

      res = fedarr_sum_fF(&frhs.num,&Flhs.arr)

    elif ( tlhs  == dmat ):

      Dlhs = self
      Frhs = other

      res = fedarr_sum_RF(&Dlhs.nd,&Frhs.arr)

    elif ( trhs  == dmat ):

      Flhs = self
      Drhs = other

      res = fedarr_sum_RF(&Drhs.nd,&Flhs.arr)

    elif (tlhs in number_types): # rF
      
      Frhs = other
      res = fedarr_sum_rF(self, &Frhs.arr)

    elif (trhs in number_types): # Fr
        
      Flhs = self
      res = fedarr_sum_rF(other, &Flhs.arr)

    else:

      return NotImplemented

    # end if 
      
    return dmatfe.create(&res)

  #---------------------------------------------------------------------------------------------------  


  #***************************************************************************************************
  def __iadd__(self, other):
    """
    PURPOSE: Inplace addition overload.
    """
    #*************************************************************************************************

    return self + other

  #---------------------------------------------------------------------------------------------------  


  #***************************************************************************************************
  def __sub__(self, other):
    """
    PURPOSE: Subtraction overload.
    """
  #***************************************************************************************************
    
    
    
    cdef fedarr_t res 
    cdef dmatfe Flhs,Frhs
    cdef dnumfe  flhs,frhs
    cdef dmat    Dlhs,Drhs

    if _is_real_ndarray(self):
      self = _dmat_from_real_ndarray(self)
    elif _is_real_ndarray(other):
      other = _dmat_from_real_ndarray(other)
    # end if
    
    tlhs = type(self)
    trhs = type(other)
    
    if (tlhs == trhs):     # FF

      Flhs = self
      Frhs = other

      res = fedarr_sub_FF(&Flhs.arr,&Frhs.arr)

    elif (tlhs == dnumfe): # fF

      flhs = self
      Frhs = other

      res = fedarr_sub_fF(&flhs.num,&Frhs.arr)

    elif (trhs == dnumfe): # Ff

      Flhs = self
      frhs = other

      res = fedarr_sub_Ff(&Flhs.arr,&frhs.num)

    elif ( tlhs  == dmat ):

      Dlhs = self
      Frhs = other

      res = fedarr_sub_RF(&Dlhs.nd,&Frhs.arr)

    elif ( trhs  == dmat ):

      Flhs = self
      Drhs = other

      res = fedarr_sub_FR(&Flhs.arr,&Drhs.nd)
    
    elif (tlhs in number_types): # rF
      
      Frhs = other
      res = fedarr_sub_rF(self, &Frhs.arr)

    elif (trhs in number_types): # Fr
        
      Flhs = self
      res = fedarr_sub_Fr( &Flhs.arr, other)

    else:

      return NotImplemented

    # end if 
      
    return dmatfe.create(&res)

  #-----------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  def __isub__(self, other_in):
    """
    PURPOSE: Inplace subtraction overload.
    """
    #*************************************************************************************************
  
    return self - other_in

  #---------------------------------------------------------------------------------------------------  


  #***************************************************************************************************
  def __mul__(self, other):
    """ 
    PURPOSE: Multiplication overload.
    """
    #*************************************************************************************************
    
    
    
    cdef fedarr_t res 
    cdef dmatfe Flhs,Frhs
    cdef dnumfe  flhs,frhs
    cdef dmat    Dlhs,Drhs

    if _is_real_ndarray(self):
      self = _dmat_from_real_ndarray(self)
    elif _is_real_ndarray(other):
      other = _dmat_from_real_ndarray(other)
    # end if
    
    tlhs = type(self)
    trhs = type(other)
    
    if (tlhs == trhs):     # FF

      Flhs = self
      Frhs = other

      res = fedarr_mul_FF(&Flhs.arr,&Frhs.arr)

    elif (tlhs == dnumfe): # fF

      flhs = self
      Frhs = other

      res = fedarr_mul_fF(&flhs.num,&Frhs.arr)

    elif (trhs == dnumfe): # Ff

      Flhs = self
      frhs = other

      res = fedarr_mul_fF(&frhs.num,&Flhs.arr)

    elif ( tlhs  == dmat ):

      Dlhs = self
      Frhs = other

      res = fedarr_mul_RF(&Dlhs.nd,&Frhs.arr)

    elif ( trhs  == dmat ):

      Flhs = self
      Drhs = other

      res = fedarr_mul_RF(&Drhs.nd,&Flhs.arr)
    
    elif (tlhs in number_types): # rF
      
      Frhs = other
      res = fedarr_mul_rF(self, &Frhs.arr)

    elif (trhs in number_types): # Fr
        
      Flhs = self
      res = fedarr_mul_rF(other, &Flhs.arr)

    else:

      return NotImplemented

    # end if 
      
    return dmatfe.create(&res)

  #---------------------------------------------------------------------------------------------------  


  #***************************************************************************************************
  def __imul__(self, other_in):
    """
    PURPOSE: Inplace multiplication overload.
    """
    #*************************************************************************************************

    return self * other_in

  #---------------------------------------------------------------------------------------------------  


  #***************************************************************************************************
  def __truediv__(self, other):
    """
    PURPOSE: Division overload.
    """
    #*************************************************************************************************
    
    
    
    cdef fedarr_t res 
    cdef dmatfe Flhs,Frhs
    cdef dnumfe  flhs,frhs
    cdef dmat    Dlhs,Drhs

    if _is_real_ndarray(self):
      self = _dmat_from_real_ndarray(self)
    elif _is_real_ndarray(other):
      other = _dmat_from_real_ndarray(other)
    # end if
    
    tlhs = type(self)
    trhs = type(other)
    
    if (tlhs == trhs):     # FF

      Flhs = self
      Frhs = other

      res = fedarr_div_FF(&Flhs.arr,&Frhs.arr)

    elif (tlhs == dnumfe): # fF

      flhs = self
      Frhs = other

      res = fedarr_div_fF(&flhs.num,&Frhs.arr)

    elif (trhs == dnumfe): # Ff

      Flhs = self
      frhs = other

      res = fedarr_div_Ff(&Flhs.arr,&frhs.num)

    elif ( tlhs  == dmat ): # RF

      Dlhs = self
      Frhs = other

      res = fedarr_div_RF(&Dlhs.nd,&Frhs.arr)

    elif ( trhs  == dmat ): # FR

      Flhs = self
      Drhs = other

      res = fedarr_div_FR(&Flhs.arr,&Drhs.nd)

    elif (tlhs in number_types): # rF
      
      Frhs = other
      res = fedarr_div_rF(self, &Frhs.arr)

    elif (trhs in number_types): # Fr
        
      Flhs = self
      res = fedarr_div_Fr( &Flhs.arr, other)

    else:

      return NotImplemented

    # end if 
      
    return dmatfe.create(&res)

  #-----------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  def __matmul__(self, other):
    """
    PURPOSE: Matrix multiplication overload (self @ other).
    """
    #*************************************************************************************************

    if _is_real_ndarray(self):
      self = _dmat_from_real_ndarray(self)
    elif _is_real_ndarray(other):
      other = _dmat_from_real_ndarray(other)
    # end if

    if ((type(self) is dmatfe or type(self) is dmat)
        and (type(other) is dmatfe or type(other) is dmat)):

      return dot(self, other)

    # end if

    return NotImplemented

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  def __pow__(self, n,z):
    """
    PURPOSE:      Power function overload

    res = self ** n

    """
    #*************************************************************************************************
    
    

    cdef fedarr_t res 
    cdef dmatfe S = self

    res = fedarr_pow( &S.arr, n)
    
    return dmatfe.create(&res)

  #---------------------------------------------------------------------------------------------------  

  #***************************************************************************************************
  cpdef set_ijk(self, coeff_t rrhs, uint64_t i, uint64_t j, uint64_t k):
    """
    PURPOSE:  Sets from another value.
    """
    #*************************************************************************************************
    
    fedarr_set_item_ijk_r( rrhs, i, j, k, &self.arr)
    
  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  cpdef set(self, object rhs):
    """
    PURPOSE:  Sets from another value.
    """
    #*************************************************************************************************
    

    cdef dnumfe  frhs
    cdef coeff_t rrhs

    cdef dmatfe Frhs
    cdef dmat    Rrhs

    trhs = type(rhs)

    if trhs is dnumfe:

      frhs = rhs
      fedarr_set_f( &frhs.num, &self.arr)      

    elif trhs is dmat:

      Rrhs = rhs
      fedarr_set_R( &Rrhs.nd, &self.arr)   

    elif trhs is dmatfe:

      Frhs = rhs
      fedarr_set_F( &Frhs.arr, &self.arr)   

    else:

      try:
      
        rrhs = rhs
        fedarr_set_r( rrhs, &self.arr)      
      
      except:
      
        raise ValueError("Supported values are real scalar, sotinum and dnumfe.")

      # end try

    # end if 

  #---------------------------------------------------------------------------------------------------


  #***************************************************************************************************
  def gauss_integrate(self, dnumfe w  ):
    """
    PURPOSE: Get the corresponding derivative of the system.
    """
    #*************************************************************************************************

    cdef ndarr_t ndres
    cdef int64_t sh[2]

    sh[0] = <int64_t>fedarr_nrows(&self.arr)
    sh[1] = <int64_t>fedarr_ncols(&self.arr)

    nd_init_empty(&ndres)
    try:
      _nd_status("gauss_integrate", nd_empty(_nd_ctx, 2, sh, ND_LAYOUT_C, &ndres))
      fedarr_integrate_to( &self.arr, &w.num, &ndres)
      return dmat.create_view(&ndres, 0)
    finally:
      nd_release(&ndres)
    # end try

  #---------------------------------------------------------------------------------------------------

  #***************************************************************************************************
  cpdef  get_ip( self, int64_t ip):
    """
    PURPOSE:      Get an Integration point.

    """
    #*************************************************************************************************

    cdef ndarr_t ndres
    cdef int64_t sh[2]
    cdef int64_t n = <int64_t>fedarr_nip(&self.arr)

    if (ip < 0):

      ip += n

    # end if

    if (ip >= n or ip < 0 ):

      raise IndexError("Index out of bounds for ip ({0:d}) and nip ({1:d}).".format(ip,n))

    # end if

    sh[0] = <int64_t>fedarr_nrows(&self.arr)
    sh[1] = <int64_t>fedarr_ncols(&self.arr)

    nd_init_empty(&ndres)
    try:
      _nd_status("get_ip", nd_empty(_nd_ctx, 2, sh, ND_LAYOUT_C, &ndres))
      fedarr_get_item_k_to( &self.arr, <uint64_t>ip, &ndres)
      return dmat.create_view(&ndres, 0)
    finally:
      nd_release(&ndres)
    # end try

  #---------------------------------------------------------------------------------------------------


  #***************************************************************************************************
  cpdef  get_item_ij( self, int64_t i, int64_t j, dnumfe out=None):
    """
    PURPOSE:      Get an item from dmatfe array.

    """
    #*************************************************************************************************
    

    cdef fednum_t res;

    if ( i >= fedarr_nrows(&self.arr) or  j >= fedarr_ncols(&self.arr) ):
      raise IndexError("Index out of bounds for ({0:d},{1:d}) and shape {2}.".format(i,j,self.shape))
    # end if
    
    if out is None:

      res = fedarr_get_item_ij( &self.arr, i, j)
      return dnumfe.create(&res)

    else:

      fedarr_get_item_ij_to(  &self.arr, i,  j, &out.num)
      
    # end if 

  #---------------------------------------------------------------------------------------------------


  


# ::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::
# :::::::::::::::::::::::::::::::::::: END OF CLASS dmatfe ::::::::::::::::::::::::::::::::::::::::::
# ::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::







