include "algebra_utils/add.pxi"
include "algebra_utils/sub.pxi"
include "algebra_utils/mul.pxi"
include "algebra_utils/div.pxi"

#*****************************************************************************************************
cpdef sum(object lhs, object rhs, object out = None):
  """
  Addition between two objects.
  """
  cdef object res = None
  tlhs = type(lhs)
  trhs = type(rhs)

  if (tlhs is {arr_pytype} or trhs is {arr_pytype}) and (
      tlhs is not {fearr_pytype} and trhs is not {fearr_pytype}
      and tlhs is not {fenum_pytype} and trhs is not {fenum_pytype}):
    res = _static_binary("sum", lhs, rhs, out=out)
    if res is NotImplemented:
      raise TypeError("Unsupported add operation between {{0}} and {{1}}.".format(tlhs, trhs))
    return res

  if tlhs is {num_pytype}:
    res = __add__oX__(lhs, rhs, out = out)
  elif tlhs is {fenum_pytype}:
    res = __add__fX__(lhs, rhs, out = out)
  elif tlhs is {arr_pytype}:
    res = __add__OX__(lhs, rhs, out = out)
  elif tlhs is {fearr_pytype}:
    res = __add__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __add__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __add__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported add operation between {{0}} and {{1}}.".format(tlhs, trhs))

  if out is None:
    return res
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef sub(object lhs, object rhs, object out = None):
  """
  Subtraction between two objects.
  """
  cdef object res = None
  tlhs = type(lhs)
  trhs = type(rhs)

  if (tlhs is {arr_pytype} or trhs is {arr_pytype}) and (
      tlhs is not {fearr_pytype} and trhs is not {fearr_pytype}
      and tlhs is not {fenum_pytype} and trhs is not {fenum_pytype}):
    res = _static_binary("sub", lhs, rhs, out=out)
    if res is NotImplemented:
      raise TypeError("Unsupported sub operation between {{0}} and {{1}}.".format(tlhs, trhs))
    return res

  if tlhs is {num_pytype}:
    res = __sub__oX__(lhs, rhs, out = out)
  elif tlhs is {fenum_pytype}:
    res = __sub__fX__(lhs, rhs, out = out)
  elif tlhs is {arr_pytype}:
    res = __sub__OX__(lhs, rhs, out = out)
  elif tlhs is {fearr_pytype}:
    res = __sub__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __sub__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __sub__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported sub operation between {{0}} and {{1}}.".format(tlhs, trhs))

  if out is None:
    return res
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef mul(object lhs, object rhs, object out = None):
  """
  Multiplication between two objects.
  """
  cdef object res = None
  tlhs = type(lhs)
  trhs = type(rhs)

  if (tlhs is {arr_pytype} or trhs is {arr_pytype}) and (
      tlhs is not {fearr_pytype} and trhs is not {fearr_pytype}
      and tlhs is not {fenum_pytype} and trhs is not {fenum_pytype}):
    res = _static_binary("mul", lhs, rhs, out=out)
    if res is NotImplemented:
      raise TypeError("Unsupported mul operation between {{0}} and {{1}}.".format(tlhs, trhs))
    return res

  if tlhs is {num_pytype}:
    res = __mul__oX__(lhs, rhs, out = out)
  elif tlhs is {fenum_pytype}:
    res = __mul__fX__(lhs, rhs, out = out)
  elif tlhs is {arr_pytype}:
    res = __mul__OX__(lhs, rhs, out = out)
  elif tlhs is {fearr_pytype}:
    res = __mul__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __mul__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __mul__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported mul operation between {{0}} and {{1}}.".format(tlhs, trhs))

  if out is None:
    return res
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef div(object lhs, object rhs, object out = None):
  """
  Division between two objects.
  """
  cdef object res = None
  tlhs = type(lhs)
  trhs = type(rhs)

  if (tlhs is {arr_pytype} or trhs is {arr_pytype}) and (
      tlhs is not {fearr_pytype} and trhs is not {fearr_pytype}
      and tlhs is not {fenum_pytype} and trhs is not {fenum_pytype}):
    res = _static_binary("div", lhs, rhs, out=out)
    if res is NotImplemented:
      raise TypeError("Unsupported div operation between {{0}} and {{1}}.".format(tlhs, trhs))
    return res

  if tlhs is {num_pytype}:
    res = __div__oX__(lhs, rhs, out = out)
  elif tlhs is {fenum_pytype}:
    res = __div__fX__(lhs, rhs, out = out)
  elif tlhs is {arr_pytype}:
    res = __div__OX__(lhs, rhs, out = out)
  elif tlhs is {fearr_pytype}:
    res = __div__FX__(lhs, rhs, out = out)
  elif tlhs is dmat:
    res = __div__RX__(lhs, rhs, out = out)
  elif tlhs in number_types:
    res = __div__rX__(lhs, rhs, out = out)
  else:
    raise TypeError("Unsupported div operation between {{0}} and {{1}}.".format(tlhs, trhs))

  if out is None:
    return res
#-----------------------------------------------------------------------------------------------------

#*****************************************************************************************************
cpdef trunc_sub(ord_t order, {arr_pytype} Olhs, {arr_pytype} Orhs, {arr_pytype} out = None):
  """
  Truncated subtraction between two {arr_pytype} arrays.
  """
  cdef {arr_pytype} Ores

  if out is None:
    return _adopt_omat(_dense.trunc_sub(order, Olhs, Orhs))

  Ores = out
  {arr_func}_trunc_sub_OO_to(order, &Olhs.arr, &Orhs.arr, &Ores.arr)
  return out
#-----------------------------------------------------------------------------------------------------
