#-----------------------------------------------------------------------------------------------------
# One table of error and warning messages for pyoti.dense, pyoti.sparse, pyoti.semisparse and
# pyoti.real (PLAN-ndarray-contracts.md 11; PLAN-ndarray.md Phase 7; W5 `py`).
#
# The exception TYPE of every bad key, shape or operation is the same in the four algebras; this file
# makes the TEXT the same. The four extension modules `include` this file (it needs nothing but Python),
# so each carries its own copy of the table and none imports another.
#
#   _ndmsg(key, *args)   the text of table entry `key`, filled with `args`. A tuple argument (a shape)
#                        is printed as NumPy prints it: "(3,)", "(3,4)", "()"; the one exception is
#                        out_shape, whose text is pyoti's own (1.x wording, no NumPy message exists for
#                        every function) and keeps Python's "(3, 4)".
#
# Wording is NumPy's wherever NumPy has a message for the situation. The entries that say "pyoti" name a
# limit NumPy does not have: the 2-D types (sparse, semisparse, real) support no advanced indexing, no
# None / newaxis, and broadcasting only between equal shapes, scalars and single elements.
#
# Keys (the exception that carries them in brackets):
#   index_oob        [IndexError]   an integer index outside its axis
#   too_many         [IndexError]   more indices than dimensions
#   ellipsis         [IndexError]   a second ellipsis in a key
#   key_type_nd      [IndexError]   a key item that is no index at all (a float, a string, ...)
#   key_adv_2d       [IndexError]   an array, list or mask as an index of a 2-D type
#   key_bool_2d      [IndexError]   a boolean index on a 2-D type
#   negative_dims    [ValueError]   a negative extent in a shape
#   reshape_size     [ValueError]   a reshape to a shape of another size
#   reshape_unknown  [ValueError]   a reshape with two -1
#   step_zero        [ValueError]   a slice with step 0
#   rank_limit       [ValueError]   a shape or key that needs more dimensions than the type has
#   assign_bcast     [ValueError]   an assigned value that does not broadcast to its target
#   operand_bcast    [ValueError]   operands of an operation that do not broadcast (dense)
#   operand_bcast_2d [ValueError]   the same, for the 2-D types
#   out_shape        [ValueError]   an out= array whose shape is not the result's
#   array_nip        [ValueError]   array() of a Gauss array with another nip=
#   out_pattern      [ValueError]   a csr out= holder whose sparsity pattern is not the operand's
#   out_type         [TypeError]    an out= argument that is not an array of the result's type
#   dlpack_copy      [TypeError]    a copy= argument of __dlpack__ that is not None, True or False
#   order_limit      [ValueError]   a truncation order above the C limit (_MAXORDER_OTI)
#   header_reserved  [ValueError]   a v2 file header with a nonzero reserved byte
#   not_aligned      [ValueError]   the inner dimensions of dot / matmul / solve differ (solve: the
#                                   rows of the right-hand side)
#   matmul_zero_d    [ValueError]   a 0-D operand of matmul / @
#   size_mismatch    [ValueError]   dot_product of operands with another number of elements
#   solve_zero_d     [ValueError]   a 0-D right-hand side of solve
#   zero_len         [TypeError]    len() of a 0-D array
#   zero_iter        [TypeError]    iter() of a 0-D array
#   read_only        [ValueError]   a write into a read-only array
#   grow_live        [BufferError]  growing an array whose buffer has live views or exports
#   linalg_zero_d    [LinAlgError]  inv / det / solve of a 0-D or 1-D array
#   linalg_square    [LinAlgError]  inv / det of a matrix that is not square
#   linalg_singular  [LinAlgError]  the real part is singular (NumPy's "Singular matrix")
#   deprecated_shape [Deprecation]  nrows / ncols
#-----------------------------------------------------------------------------------------------------


# Entries whose shapes print as Python tuples.
_NDMSG_PYSHAPE = frozenset(["out_shape"])

_NDMSG = {
  "index_oob":        "index {} is out of bounds for axis {} with size {}",
  "too_many":         "too many indices for array: array is {}-dimensional, but {} were indexed",
  "ellipsis":         "an index can only have a single ellipsis ('...')",
  "key_type_nd":      "only integers, slices (`:`), ellipsis (`...`), numpy.newaxis (`None`) and "
                      "integer or boolean arrays are valid indices",
  "key_adv_2d":       "{} arrays do not support advanced indexing (an array, list or mask as an index): "
                      "it is supported by pyoti.dense only",
  "key_bool_2d":      "boolean indices are not supported by {} arrays",
  "negative_dims":    "negative dimensions are not allowed",
  "reshape_size":     "cannot reshape array of size {} into shape {}",
  "reshape_unknown":  "can only specify one unknown dimension",
  "step_zero":        "slice step cannot be zero",
  "rank_limit":       "{} arrays have at most {} dimensions",
  "assign_bcast":     "could not broadcast input array from shape {} into shape {}",
  "operand_bcast":    "operands could not be broadcast together with shapes {} {}",
  "operand_bcast_2d": "operands could not be broadcast together with shapes {} {}: {} broadcasts equal "
                      "shapes, scalars and single elements; broadcasting between other shapes is "
                      "supported by pyoti.dense only",
  "out_shape":        "out has shape {}, expected {}",
  "out_type":         "out must be a {}, got {}",
  "array_nip":        "nip={} differs from the nip of the array ({})",
  "out_pattern":      "out must have the sparsity pattern (indptr and indices) of the operand",
  "dlpack_copy":      "copy must be None, True or False, got {}",
  "order_limit":      "order must be between 0 and {}",
  "header_reserved":  "{}: corrupt file (reserved header bytes {} are not zero)",
  "not_aligned":      "shapes {} and {} not aligned: {} (dim {}) != {} (dim {})",
  "matmul_zero_d":    "matmul: Input operand {} does not have enough dimensions (has 0, gufunc core with "
                      "signature (n?,k),(k,m?)->(n?,m?) requires 1)",
  "solve_zero_d":     "solve: Input operand 1 does not have enough dimensions (has 0, gufunc core with "
                      "signature (m,m),(m,n)->(m,n) requires 2)",
  "size_mismatch":    "{}: operands have different sizes, shapes {} and {}.",
  "zero_len":         "len() of unsized object",
  "zero_iter":        "iteration over a 0-d array",
  "read_only":        "assignment destination is read-only",
  "grow_live":        "cannot grow an array with live block views or exports; size it first with "
                      "A.reserve({}) or create it with nbases= / bases= / order=",
  "linalg_zero_d":    "{}-dimensional array given. Array must be at least two-dimensional",
  "linalg_square":    "Last 2 dimensions of the array must be square",
  "linalg_singular":  "Singular matrix: the real part of the matrix is singular",
  "deprecated_shape": "{} is deprecated since pyoti 2.0.0; use shape",
}


#*****************************************************************************************************
def _ndshape(object shape):
  """
  PURPOSE:      Print a shape as NumPy does: "(3,)", "(3,4)", "()".

  PARAMETERS:   shape   A tuple (or any iterable) of extents.

  RETURNS:      str
  """
  #***************************************************************************************************

  cdef tuple dims = tuple(shape)

  if len(dims) == 1:

    return "({},)".format(dims[0])

  # end if

  return "(" + ",".join([str(n) for n in dims]) + ")"

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
def _ndmsg(str key, *args):
  """
  PURPOSE:      The text of an entry of the message table.

  PARAMETERS:   key    Entry name (see the list at the top of this file).
                args   Values for the {} fields; a tuple is printed with _ndshape.

  RETURNS:      str
  """
  #***************************************************************************************************

  cdef list vals = []
  cdef object a
  cdef bint compact = key not in _NDMSG_PYSHAPE

  for a in args:

    if compact and type(a) is tuple:

      vals.append(_ndshape(a))

    else:

      vals.append(a)

    # end if

  # end for

  return (<str>_NDMSG[key]).format(*vals)

#-----------------------------------------------------------------------------------------------------


#*****************************************************************************************************
def _ndbcast(object lshape, object rshape, str modname):
  """
  PURPOSE:      The message for two operand shapes a 2-D type refuses to combine: NumPy's own text when
                NumPy cannot broadcast them either, else the text of the 2-D limit.

  PARAMETERS:   lshape, rshape   Logical shapes of the operands.
                modname          Module name ("pyoti.sparse", ...).

  RETURNS:      str
  """
  #***************************************************************************************************

  try:

    np.broadcast_shapes(tuple(lshape), tuple(rshape))

  except ValueError:

    return _ndmsg("operand_bcast", tuple(lshape), tuple(rshape))

  # end try

  return _ndmsg("operand_bcast_2d", tuple(lshape), tuple(rshape), modname)

#-----------------------------------------------------------------------------------------------------
