include "algebra_utils/add.pxi"
include "algebra_utils/sub.pxi"
include "algebra_utils/mul.pxi"
include "algebra_utils/div.pxi"



#*****************************************************************************************************
cpdef sum(object lhs, object rhs, object out = None):
  """
  PURPOSE:  Addition between two objects.
  """
  #***************************************************************************************************
  global dhl
  
  cdef uint8_t res_flag = 1
  cdef object res = None

  tlhs = type(lhs)

  if out is None:
    res_flag = 0
  # end if 

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _out_overlap(out, lhs, rhs, 1):
    _out_store(out, sum(lhs, rhs))
    return out
  # end if

  if   tlhs is dnumfe:
    res = __add__fX__(lhs, rhs, out = out)
  elif tlhs is dmatfe:
    res = __add__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __add__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __add__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported add operation between {0} and {1}.".format(tlhs,type(rhs)))
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef sub(object lhs, object rhs, object out = None):
  """
  PURPOSE:  Subtraction between two objects.
  """
  #***************************************************************************************************
  global dhl
  
  cdef uint8_t res_flag = 1
  cdef object res = None

  tlhs = type(lhs)

  if out is None:
    res_flag = 0
  # end if 

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _out_overlap(out, lhs, rhs, 1):
    _out_store(out, sub(lhs, rhs))
    return out
  # end if

  if   tlhs is dnumfe:
    res = __sub__fX__(lhs, rhs, out = out)
  elif tlhs is dmatfe:
    res = __sub__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __sub__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __sub__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported sub operation between {0} and {1}.".format(tlhs,type(rhs)))
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef mul(object lhs, object rhs, object out = None):
  """
  PURPOSE:  Multiplication between two objects.
  """
  #***************************************************************************************************
  global dhl
  
  cdef uint8_t res_flag = 1
  cdef object res = None

  tlhs = type(lhs)

  if out is None:
    res_flag = 0
  # end if 

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _out_overlap(out, lhs, rhs, 1):
    _out_store(out, mul(lhs, rhs))
    return out
  # end if

  if   tlhs is dnumfe:
    res = __mul__fX__(lhs, rhs, out = out)
  elif tlhs is dmatfe:
    res = __mul__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __mul__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __mul__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported mul operation between {0} and {1}.".format(tlhs,type(rhs)))
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef div(object lhs, object rhs, object out = None):
  """
  PURPOSE:  Divition between two objects.
  """
  #***************************************************************************************************
  global dhl
  
  cdef uint8_t res_flag = 1
  cdef object res = None

  tlhs = type(lhs)

  if out is None:
    res_flag = 0
  # end if 

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _out_overlap(out, lhs, rhs, 1):
    _out_store(out, div(lhs, rhs))
    return out
  # end if

  if   tlhs is dnumfe:
    res = __div__fX__(lhs, rhs, out = out)
  elif tlhs is dmatfe:
    res = __div__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __div__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __div__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported div operation between {0} and {1}.".format(tlhs,type(rhs)))
  # end if 

  if res_flag == 0:
    return res
  # end if 

  return out
#-----------------------------------------------------------------------------------------------------
