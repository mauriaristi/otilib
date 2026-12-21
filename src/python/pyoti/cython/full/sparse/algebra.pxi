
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

  if out is None and _shapes_differ(lhs, rhs):

    # A single-element array acts as a scalar, as in the operators (anything else is a ValueError).
    _check_elementwise("sum", lhs, rhs, None, True)

    return _matso_mixed(_op.add, lhs, rhs)

  # end if

  _check_elementwise("sum", lhs, rhs, out)

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _sp_overlap(out, lhs, rhs, 1):
    return _sp_store("sum", out, sum(lhs, rhs))
  # end if

  if out is None:
    res_flag = 0
  # end if 

  if   tlhs is sotinum:
    res = __add__oX__(lhs, rhs, out = out)
  elif tlhs is sotife:
    res = __add__fX__(lhs, rhs, out = out)
  elif tlhs is matso:
    res = __add__OX__(lhs, rhs, out = out)
  elif tlhs is matsofe:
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

  if out is None and _shapes_differ(lhs, rhs):

    # A single-element array acts as a scalar, as in the operators (anything else is a ValueError).
    _check_elementwise("sub", lhs, rhs, None, True)

    return _matso_mixed(_op.sub, lhs, rhs)

  # end if

  _check_elementwise("sub", lhs, rhs, out)

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _sp_overlap(out, lhs, rhs, 1):
    return _sp_store("sub", out, sub(lhs, rhs))
  # end if

  if out is None:
    res_flag = 0
  # end if 

  if   tlhs is sotinum:
    res = __sub__oX__(lhs, rhs, out = out)
  elif tlhs is sotife:
    res = __sub__fX__(lhs, rhs, out = out)
  elif tlhs is matso:
    res = __sub__OX__(lhs, rhs, out = out)
  elif tlhs is matsofe:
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

  if out is None and _shapes_differ(lhs, rhs):

    # A single-element array acts as a scalar, as in the operators (anything else is a ValueError).
    _check_elementwise("mul", lhs, rhs, None, True)

    return _matso_mixed(_op.mul, lhs, rhs)

  # end if

  _check_elementwise("mul", lhs, rhs, out)

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _sp_overlap(out, lhs, rhs, 1):
    return _sp_store("mul", out, mul(lhs, rhs))
  # end if

  if out is None:
    res_flag = 0
  # end if 

  if   tlhs is sotinum:
    res = __mul__oX__(lhs, rhs, out = out)
  elif tlhs is sotife:
    res = __mul__fX__(lhs, rhs, out = out)
  elif tlhs is matso:
    res = __mul__OX__(lhs, rhs, out = out)
  elif tlhs is matsofe:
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

  if out is None and _shapes_differ(lhs, rhs):

    # A single-element array acts as a scalar, as in the operators (anything else is a ValueError).
    _check_elementwise("div", lhs, rhs, None, True)

    return _matso_mixed(_op.truediv, lhs, rhs)

  # end if

  _check_elementwise("div", lhs, rhs, out)

  # Overlap of out= with an operand (contracts 3.4): through a temporary.
  if out is not None and _sp_overlap(out, lhs, rhs, 1):
    return _sp_store("div", out, div(lhs, rhs))
  # end if

  if out is None:
    res_flag = 0
  # end if 

  if   tlhs is sotinum:
    res = __div__oX__(lhs, rhs, out = out)
  elif tlhs is sotife:
    res = __div__fX__(lhs, rhs, out = out)
  elif tlhs is matso:
    res = __div__OX__(lhs, rhs, out = out)
  elif tlhs is matsofe:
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


#*****************************************************************************************************
cpdef trunc_sub(ord_t order, matso Olhs, matso Orhs, matso out = None):
  """
  PURPOSE:  Subtraction between two objects.
  """
  #***************************************************************************************************
  global dhl

  _check_elementwise("trunc_sub", Olhs, Orhs, out)
  
  cdef uint8_t res_flag = 1
  cdef object res = None
  cdef arrso_t   cOres
  # tlhs = type(lhs)

  if out is None:
    res_flag = 0
  # end if 

  if res_flag:    
    arrso_trunc_sub_OO_to( order, &Olhs.arr, &Orhs.arr, &out.arr, dhl )
  else:
    cOres = arrso_empty_like( &Olhs.arr, dhl )
    arrso_trunc_sub_OO_to( order, &Olhs.arr, &Orhs.arr, &cOres, dhl )
    res = _sk( matso.create( &cOres ), Olhs._lk )
  # end if

  # if   tlhs is onumm2n10:
  #   res = __sub__oX__(lhs, rhs, out = out)
  # elif tlhs is feonumm2n10:
  #   res = __sub__fX__(lhs, rhs, out = out)
  # elif tlhs is omatm2n10:
  #   res = __sub__OX__(lhs, rhs, out = out)
  # elif tlhs is feomatm2n10:
  #   res = __sub__FX__(lhs, rhs, out = out)
  # elif tlhs is dmat:
  #   res = __sub__RX__(lhs, rhs, out = out)
  # elif tlhs in number_types:
  #   res = __sub__rX__(lhs, rhs, out = out)
  # else:
  #   raise TypeError("Unsupported sub operation between {0} and {1}.".format(tlhs,type(rhs)))
  # # end if 

  if res_flag == 0:
    return res
  # end if 

  return out
#-----------------------------------------------------------------------------------------------------