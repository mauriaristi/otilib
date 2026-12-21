# Logical shapes, NumPy keys, read-only exports and the growth guard (Phase 7b).
#
# oarrdss and arrdss keep their 2-D C structs until Phase 8; the Python object carries a logical ndim
# (0, 1 or 2, PLAN-ndarray-contracts.md 11.1): a 1-D (n,) array is stored as an n x 1 C array and a
# 0-D () array as 1 x 1. A vector has the same memory order as n x 1 and as 1 x n in both layouts
# (column-major SoA blocks, row-major AoS records), so switching between the two only swaps nrows and
# ncols.
#
# Exports (`.real`, `get_block`) are NumPy views of an oarrdss's native buffer. They are read-only by
# default and tracked in _DG_EXPORTS (weakly, like dense's _BLOCK_EXPORTS, until Phase U moves
# oarrdss onto nd_buffer_t), and every path that relayouts an array (new base labels, a higher
# truncation order, a buffer swap) refuses to run while one is alive (rules G1-G3, 11.6).

import weakref as _weakref
import operator as _operator
import warnings as _warnings
cimport pyoti.real as _real_module
from libc.string cimport memcpy, memcmp
from libc.stdint cimport int64_t


# oti_ctx_check_alloc (the context budget) is declared in pyoti/c_otilib/real_ndarray.pxi.


# The texts come from the one message table (real/ndarray/messages.pxi, included by semisparse.pyx).
_RANK_ERROR = _ndmsg("rank_limit", "pyoti.diagonal", 2)

_GROWTH_ERROR = _ndmsg("grow_live", "bases=..., order=...")


# ********************************************************************************************************
cdef tuple _creator_dims(object shape):
    """
    Turn a creator's shape argument into the logical ndim and the 2-D C dimensions (rule C1).

    Parameters
    ----------
    shape : int or tuple of int
        An int or a 1-tuple gives a 1-D array, a 2-tuple a 2-D array and ``()`` a 0-D array.

    Returns
    -------
    tuple
        ``(ndim, nrows, ncols)``.

    Raises
    ------
    ValueError
        More than two dimensions, or a negative extent.
    """

    cdef tuple dims

    if isinstance(shape, (int, np.integer)):

        dims = (1, int(shape), 1)

    else:

        shape = tuple(shape)

        if len(shape) == 0:

            dims = (0, 1, 1)

        elif len(shape) == 1:

            dims = (1, _operator.index(shape[0]), 1)

        elif len(shape) == 2:

            dims = (2, _operator.index(shape[0]), _operator.index(shape[1]))

        else:

            raise ValueError(_RANK_ERROR)

        # end if

    # end if

    if dims[1] < 0 or dims[2] < 0:

        raise ValueError(_ndmsg("negative_dims"))

    # end if

    return dims

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _lshape(int ndim, uint64_t nrows, uint64_t ncols):
    """
    Logical shape of a 2-D C struct of the given logical ndim.

    Parameters
    ----------
    ndim : int
        Logical ndim (0, 1 or 2).
    nrows, ncols : int
        C dimensions.

    Returns
    -------
    tuple
        ``(nrows, ncols)``, ``(nrows,)`` or ``()``.
    """

    if ndim == 2:

        return (nrows, ncols)

    elif ndim == 1:

        return (nrows,)

    # end if

    return ()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _nd(object value, int ndim):
    """
    Reshape a freshly built 2-D array to logical ndim 0 or 1 (vectors stored as columns).
    """

    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef tuple shape

    if ndim >= 2:

        return value

    # end if

    shape = value.shape

    if len(shape) == ndim:

        return value

    # end if

    if ndim == 0:

        if value.size == 1:

            if isinstance(value, oarrdss):

                _soa_relabel(<oarrdss>value, ())

            elif isinstance(value, arrdss):

                _status("reshape", arrdss_reshape(0, dims, &(<arrdss>value).arr))

            # end if

        # end if

    elif ndim == 1:

        dims[0] = value.size

        if isinstance(value, oarrdss):

            _soa_relabel(<oarrdss>value, (value.size,))

        elif isinstance(value, arrdss):

            _status("reshape", arrdss_reshape(1, dims, &(<arrdss>value).arr))

        # end if

    # end if

    return value

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _same_nd(object result, object like):
    """
    Return ``result`` directly (n-D C arrays already carry their exact shape).
    """

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _ndim_of(object value):
    """
    Logical ndim of a diagonal array, ``len(shape)`` of anything else with a shape.
    """

    if isinstance(value, oarrdss):

        return oarrdss_ndim(&(<oarrdss>value).arr)

    elif isinstance(value, arrdss):

        return arrdss_ndim(&(<arrdss>value).arr)

    # end if

    return len(value.shape)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _key(object key, int ndim, uint64_t nrows, uint64_t ncols):
    """
    Resolve a NumPy basic key on a logical shape of ndim <= 2 (rule I1; shared ``pyoti.real.key2d``).

    An integer drops its axis, a slice keeps it, one ``...`` expands, negative integers count from
    the end; ``None`` raises ``ValueError`` (rank limit of 2 until Phase 8), anything else that is not
    an integer, a slice or an ellipsis raises ``IndexError``.

    Parameters
    ----------
    key : object
        Index key.
    ndim : int
        Logical ndim of the indexed array.
    nrows, ncols : int
        C dimensions.

    Returns
    -------
    tuple
        ``(r0, rs, rn, c0, cs, cn, shape)``: start, step and count of the selected C rows and
        columns, and the logical result shape (None for one integer per axis: a scalar element).
    """

    cdef tuple res = _real_module.key2d(key, ndim, nrows, ncols if ndim == 2 else 1,
                                        "pyoti.diagonal")

    return (res[0], res[2], len(range(res[0], res[1], res[2])),
            res[3], res[5], len(range(res[3], res[4], res[5])), res[6])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _assign_plan(tuple vshape, tuple tshape) except -1:
    """
    How a value of one shape fills a target of another (rule S1; shared ``pyoti.real.assign_plan``).

    Parameters
    ----------
    vshape : tuple
        Logical shape of the value.
    tshape : tuple
        Logical shape of the selection (ndim <= 2).

    Returns
    -------
    int
        0 equal shapes (element order shared), 1 a single element, 2 a row repeated down a 2-D
        target, 3 a column repeated across it.

    Raises
    ------
    ValueError
        NumPy would refuse the assignment.
    """

    return _real_module.assign_plan(vshape, tshape)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _broadcast_shape(tuple left, tuple right):
    """
    Shape of an elementwise result in pyoti.diagonal: equal shapes, or one single-element operand.

    Parameters
    ----------
    left, right : tuple
        Logical operand shapes.

    Returns
    -------
    tuple
        NumPy's broadcast shape.

    Raises
    ------
    ValueError
        Any other combination (11.2): mixing ``(n,)`` and ``(n, 1)`` never builds ``(n, n)`` here.
    """

    cdef tuple shape

    if left == right:

        return left

    # end if

    if np.prod(left, dtype=np.int64) == 1 or np.prod(right, dtype=np.int64) == 1:

        shape = tuple(np.broadcast_shapes(left, right))

        if len(shape) <= 2:

            return shape

        # end if

    # end if

    raise ValueError(_ndbcast(left, right, "pyoti.diagonal"))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _check_alloc(object nbytes) except -1:
    """
    Check a requested buffer size against the execution context's allocation budget.

    Parameters
    ----------
    nbytes : int
        Requested bytes (a Python int, so it cannot overflow).

    Raises
    ------
    MemoryError
        The request exceeds the budget (or int64).
    """

    if nbytes > 9223372036854775807 or oti_ctx_check_alloc(NULL, <int64_t>nbytes) != 0:

        raise MemoryError("the requested diagonal array ({} bytes) exceeds the allocation "
                          "budget".format(nbytes))

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Exports are tracked natively by nd_buffer_t (Phase 8); _DG_EXPORTS is retired.


# ********************************************************************************************************
cdef bint _new_labels(const bases_t *have, bases_t nhave, const bases_t *want, bases_t nwant):
    """
    Whether a sorted label set holds a label that another sorted set lacks.
    """

    cdef bases_t i, j = 0

    for i in range(nwant):

        while j < nhave and have[j] < want[i]:

            j += 1

        # end while

        if j == nhave or have[j] != want[i]:

            return True

        # end if

    # end for

    return False

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _block_writeable(oarrdss value, uint64_t index, ord_t order):
    """
    Internal writable path: a writable export of one direction block via nd_to_numpy.
    """

    cdef int64_t block = _local_block_idx(&value.arr, index, order)

    if block < 0:

        if oarrdss_size(&value.arr) == 0:

            return np.empty(value.shape, dtype=np.float64)

        # end if

        raise KeyError("direction is not in the array's active set")

    # end if

    return _soa_export(value, block, True)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bint _same_layout(const oarrdss_t *a, const oarrdss_t *b):
    """
    Whether two SoA arrays have the same C dimensions, labels and truncation order.

    Parameters
    ----------
    a, b : oarrdss_t *
        Arrays.

    Returns
    -------
    bool
        True when one's blocks can be copied over the other's.
    """

    return (oarrdss_size(a) == oarrdss_size(b) and oarrdss_nbases(a) == oarrdss_nbases(b)
            and oarrdss_trc_order(a) == oarrdss_trc_order(b)
            and (oarrdss_nbases(a) == 0 or memcmp(oarrdss_bases(a), oarrdss_bases(b),
                                                 oarrdss_nbases(a) * sizeof(bases_t)) == 0))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrdss _as_row(oarrdss value):
    """
    Copy a 1-D array into a 1 x n C array (the left operand of a 1-D product, rule I3).

    Parameters
    ----------
    value : oarrdss
        Vector (stored n x 1).

    Returns
    -------
    oarrdss
        2-D copy of shape (1, n).
    """

    cdef oarrdss row = oarrdss.wrap(oarrdss_copy(&value.arr))

    oarrdss_set_matrix_shape(&row.arr, 1, oarrdss_nrows(&row.arr))
    return row

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _warn_nrows(str name) except -1:
    """
    Warn that ``nrows`` / ``ncols`` are deprecated (11.14 item 10).

    Parameters
    ----------
    name : str
        Attribute name.
    """

    _warnings.warn(_ndmsg("deprecated_shape", name), DeprecationWarning, stacklevel=3)
    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _sparse_like(object value, int ndim):
    """
    Give a matso converted from a diagonal array the array's logical ndim.

    Parameters
    ----------
    value : matso
        Converted matrix (2-D C struct).
    ndim : int
        Logical ndim of the diagonal source.

    Returns
    -------
    matso
        ``value``.
    """

    if ndim == 2 or len(value.shape) == ndim:

        return value

    # end if

    # matso keeps its logical shape kind in _lk from 7b: 0 (nrows, ncols), 1 (n,) stored n x 1, 2 ().
    (<matso>value)._lk = 1 if ndim == 1 else 2
    return value

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _check_square(object value) except -1:
    """
    Raise NumPy's ``LinAlgError`` unless an array is a square matrix (``inv``, ``det``; F5).

    The messages are NumPy's (``numpy.linalg.inv``), shared with pyoti.dense and pyoti.sparse.
    ``LinAlgError`` is a ``ValueError``, so 1.x code that catches ``ValueError`` still works.

    Parameters
    ----------
    value : oarrdss or arrdss
        Array.

    Returns
    -------
    int
        0.
    """

    cdef int ndim = _ndim_of(value)
    cdef tuple shape

    if ndim < 2:

        raise np.linalg.LinAlgError(_ndmsg("linalg_zero_d", ndim))

    # end if

    shape = value.shape

    if shape[0] != shape[1]:

        raise np.linalg.LinAlgError(_ndmsg("linalg_square"))

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------
