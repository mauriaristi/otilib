# Shape validation for array operations.
#
# The C core checks array dimensions too, but on failure it prints a message and calls exit(),
# which terminates the Python interpreter. These helpers validate the shapes in the bindings
# first and raise ValueError instead.


#*****************************************************************************************************
cdef object _array_shape(object obj):
  """
  PURPOSE:  Shape of an array operand, or None for scalars and other non-array objects.
  """
  #***************************************************************************************************

  tobj = type(obj)

  if tobj is matso or tobj is matsofe or tobj is dmat or tobj is csr_matrix:
    return obj.shape
  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _array_phys(object obj):
  """
  PURPOSE:  (nrows, ncols) of the 2-D struct of an array operand (a 1-D (n,) is n x 1, a 0-D () is 1 x 1),
            or None for scalars and other non-array objects.
  """
  #***************************************************************************************************

  cdef matso O
  cdef dmat  R

  tobj = type(obj)

  if tobj is matso:

    O = obj

    return (O.arr.nrows, O.arr.ncols)

  elif tobj is dmat:

    R = obj

    return (R.nd.shape[0], R.nd.shape[1])

  elif tobj is matsofe or tobj is csr_matrix:

    return obj.shape

  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _array_nip(object obj):
  """
  PURPOSE:  Number of integration points of a Gauss (FE) operand, or None for other objects.
  """
  #***************************************************************************************************

  tobj = type(obj)

  if tobj is matsofe or tobj is sotife:
    return obj.nip
  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_nip(str op, object lhs, object rhs):
  """
  PURPOSE:  Check that two Gauss (FE) objects have the same number of integration points. Non-FE
            objects broadcast over the integration points.
  """
  #***************************************************************************************************

  cdef object lnip = _array_nip(lhs)
  cdef object rnip = _array_nip(rhs)

  if lnip is not None and rnip is not None and lnip != rnip:
    raise ValueError("{0}: operands have different numbers of integration points ({1} and {2})."
                     .format(op, lnip, rnip))
  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_out_shape(str op, object out, object shape):
  """
  PURPOSE:  Check that an out= holder matches the shape of the result (shape None: scalar result).
  """
  #***************************************************************************************************

  cdef object oshape

  if out is None:
    return None
  # end if

  oshape = _array_shape(out)

  # Rule S1b: an out whose shape is the result shape with extra leading axes of extent 1 is accepted
  # (the caller works on a view of out without those axes, see _out_matso).
  if oshape is not None and shape is not None and len(oshape) > len(shape) and (
      oshape[len(oshape) - len(shape):] == shape and
      all(n == 1 for n in oshape[:len(oshape) - len(shape)])):

    return None

  # end if

  if oshape != shape:


    if shape is None:
      raise ValueError("{0}: out must be a scalar holder, got an array of shape {1}.".format(
        op, oshape))
    elif oshape is None:
      raise ValueError("{0}: out must be an array of shape {1}, got {2}.".format(
        op, shape, type(out).__name__))
    else:
      raise ValueError(_ndmsg("out_shape", oshape, shape))
    # end if

  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_out_phys(str op, object out, object shape):
  """
  PURPOSE:  Check that an out= holder of a matrix product is stored as the 2-D struct of the result.
  """
  #***************************************************************************************************

  cdef object oshape = _array_phys(out)

  if out is not None and oshape != shape:

    if oshape is None:
      raise ValueError("{0}: out must be an array of shape {1}, got {2}.".format(
        op, shape, type(out).__name__))
    # end if

    raise ValueError(_ndmsg("out_shape", oshape, shape))

  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_elementwise(str op, object lhs, object rhs, object out = None,
                               bint allow_single = False):
  """
  PURPOSE:  Check the operands (and out=) of an elementwise operation; scalars broadcast. A 2-D C struct
            broadcasts only between equal logical shapes and scalars (11.2); with allow_single an array
            with a single element also acts as a scalar (the operators handle it).
  """
  #***************************************************************************************************

  cdef object lshape = _array_shape(lhs)
  cdef object rshape = _array_shape(rhs)
  cdef object pl, pr

  if lshape is not None and rshape is not None and lshape != rshape:

    pl = _array_phys(lhs)
    pr = _array_phys(rhs)

    if not (allow_single and (pl[0]*pl[1] == 1 or pr[0]*pr[1] == 1)):

      raise ValueError(_ndbcast(lshape, rshape, "pyoti.sparse"))

    # end if

  # end if


  if out is not None and type(lhs) in number_types and type(rhs) in number_types:
    raise TypeError("{0}: the result of two reals is a float; out= is not supported.".format(op))
  # end if

  _check_nip(op, lhs, rhs)
  _check_out_shape(op, out, lshape if lshape is not None else rshape)

  if out is not None:
    _check_nip(op, lhs, out)
    _check_nip(op, rhs, out)
  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_matmul(str op, object lhs, object rhs, object out = None, object ldisp = None):
  """
  PURPOSE:  Check the operands (and out=) of a matrix product lhs @ rhs.
  """
  #***************************************************************************************************

  cdef object lshape = _array_phys(lhs)
  cdef object rshape = _array_phys(rhs)

  if lshape is None or rshape is None:
    _check_nip(op, lhs, rhs)
    return None
  # end if

  if lshape[1] != rshape[0]:
    # The logical shapes the caller passed (a 1-D operand is stored n x 1 or 1 x n): ldisp is the
    # operand as the caller gave it when lhs is its row view.
    if ldisp is None:
      ldisp = lhs
    # end if

    raise ValueError(_ndmsg("not_aligned", _array_shape(ldisp), _array_shape(rhs), lshape[1],
                            0 if _lkind(ldisp) == 1 else 1, rshape[0], 0))
  # end if

  _check_out_phys(op, out, (lshape[0], rshape[1]))
  _check_nip(op, lhs, rhs)
  _check_nip(op, lhs, out)
  _check_nip(op, rhs, out)

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_same_size(str op, object lhs, object rhs, object out = None):
  """
  PURPOSE:  Check that two array operands hold the same number of elements (e.g. dot_product,
            which pairs the flattened arrays, so (1, n) and (n, 1) are compatible).
  """
  #***************************************************************************************************

  cdef object lshape = _array_phys(lhs)
  cdef object rshape = _array_phys(rhs)

  if lshape is not None and rshape is not None and (
      lshape[0] * lshape[1] != rshape[0] * rshape[1]):
    raise ValueError(_ndmsg("size_mismatch", op, lshape, rshape))
  # end if

  _check_nip(op, lhs, rhs)
  _check_nip(op, lhs, out)
  _check_nip(op, rhs, out)

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_math_out(str op, object val, object out):
  """
  PURPOSE:  Check the out= holder of an elementwise function of one operand.
  """
  #***************************************************************************************************

  if out is None:
    return None
  # end if

  if type(val) in number_types:
    raise TypeError("{0}: the result for a real input is a float; out= is not supported.".format(op))
  # end if

  _check_out_shape(op, out, _array_shape(val))
  _check_nip(op, val, out)

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_slice_assign(object value, int64_t starti, int64_t stopi, int64_t stepi,
                                int64_t startj, int64_t stopj, int64_t stepj):
  """
  PURPOSE:  Check that an array assigned to a slice has exactly the slice's shape.
  """
  #***************************************************************************************************

  cdef object shape = (len(range(starti, stopi, stepi)), len(range(startj, stopj, stepj)))

  if value.shape != shape:
    raise ValueError(_ndmsg("assign_bcast", tuple(value.shape), shape))
  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _check_square(str op, object arr):
  """
  PURPOSE:  Check that an array operand is square.
  """
  #***************************************************************************************************

  cdef object shape = _array_phys(arr)
  cdef uint8_t lk = _lkind(arr)

  # NumPy's own texts and type (numpy.linalg.LinAlgError is a ValueError subclass): one table for the
  # four algebras (build-orch/w4-notes/py-ss.md, fix round 2).
  if lk == 2:
    raise np.linalg.LinAlgError(_ndmsg("linalg_zero_d", 0))
  elif lk == 1:
    raise np.linalg.LinAlgError(_ndmsg("linalg_zero_d", 1))
  elif shape is not None and shape[0] != shape[1]:
    raise np.linalg.LinAlgError(_ndmsg("linalg_square"))
  # end if

  return None

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef matso _out_matso(object out, matso like):
  """
  PURPOSE:  The holder of an out= argument for a result that has the shape of `like` (rule S1b): out
            itself when its shape is the result shape, or a matso of the result shape over out's
            elements (a non-owning header) when out's shape is the result shape with extra leading axes
            of extent 1. The caller still returns the original out.
  """
  #***************************************************************************************************

  cdef matso O
  cdef arrso_t hdr

  if type(out) is not matso:

    raise TypeError("out must be a matso, got {}".format(type(out).__name__))

  # end if

  O = out

  if O._lk == like._lk and O.arr.nrows == like.arr.nrows and O.arr.ncols == like.arr.ncols:

    return O

  # end if

  _check_out_shape("out", out, like.shape)

  hdr = O.arr
  hdr.nrows = like.arr.nrows
  hdr.ncols = like.arr.ncols

  return _sk(matso.create(&hdr, 0), like._lk)

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef sotinum _vec_item(matso a, uint64_t i):
  """
  PURPOSE:  Element i of a vector given as a 1-D (n,) or a (n, 1) matso (both are stored as a column): an
            OTI scalar copy.
  """
  #***************************************************************************************************

  cdef sotinum_t ores

  ores = arrso_get_item_i( &a.arr, i, dhl)

  return sotinum.create(&ores, FLAGS = 0).copy()

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef int _sp_shares(object out, object a, bint exact_ok) except -1:
  """
  PURPOSE:  True when out is, or shares memory with, the operand a (contracts 3.4). A dmat out shares
            through the memory of its descriptor (partial sharing always; exact sharing when the
            operation cannot run in place, exact_ok = 0); a matso or matsofe out through its element
            array. Exact sharing of an elementwise operation runs in place.
  """
  #***************************************************************************************************

  cdef int share

  if type(out) is dmat:

    if type(a) is dmat:

      share = nd_may_share_memory(&(<dmat>out).nd, &(<dmat>a).nd)

      return share == ND_SHARE_MAYBE or (share == ND_SHARE_EXACT and not exact_ok)

    # end if

  elif type(out) is matso:

    return (not exact_ok) and type(a) is matso and (<matso>out).arr.p_data == (<matso>a).arr.p_data

  elif type(out) is matsofe:

    return (not exact_ok) and type(a) is matsofe and (<matsofe>out).arr.p_data == (<matsofe>a).arr.p_data

  # end if

  return 0

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef int _sp_overlap(object out, object a, object b, bint exact_ok) except -1:
  """
  PURPOSE:  True when out= must receive its result through a temporary (contracts 3.4): out shares
            memory with an operand. A dmat out takes the checks of the disjoint path (contiguous,
            writeable) first.
  """
  #***************************************************************************************************

  if out is None:

    return 0

  # end if

  if _sp_shares(out, a, exact_ok) or _sp_shares(out, b, exact_ok):

    if type(out) is dmat:

      (<dmat>out)._check_out()

    # end if

    return 1

  # end if

  return 0

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
cdef object _sp_store(str op, object out, object res):
  """
  PURPOSE:  Copy the result res, computed in a temporary, into out= (its shape is checked as the
            disjoint path does). Returns out.
  """
  #***************************************************************************************************

  if _array_shape(res) is None:

    raise ValueError("out= is not supported for the inner product of two 1-d matrices")

  # end if

  _check_out_shape(op, out, _array_shape(res))

  if type(out) is dmat:

    _dmat_out_shape(out, (<dmat>res).shape).set(res)

  else:

    out.set(res)

  # end if

  return out

#-----------------------------------------------------------------------------------------------------
