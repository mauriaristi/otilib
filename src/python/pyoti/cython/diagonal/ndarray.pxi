# n-D arrays, NumPy indexing, views and read-only exports of the diagonal SoA class (Phase 8).
#
# PLAN-ndarray-contracts.md section 11 (11.2 shapes, 11.3 indexing, 11.4 views, 11.5 assignment, 11.6
# growth, 11.11 exports) and 7.2-7.5; C side: include/oti/diagonal/soa/base.h.
#
#   _shape_of(value)              NumPy shape of a creator argument (int -> (n,), tuple, ())
#   _layout_of(layout)            'F' / 'C' -> ND_LAYOUT_F / ND_LAYOUT_C
#   _soa_zeros_nd(shape, ...)     zero oarrdss of any shape, with a layout reservation (nbases=)
#   _parse_key(key, ...)          a Python key -> nd_index_t items (ints, slices, None, ..., arrays)
#   _soa_getitem / _soa_setitem   NumPy rules: scalars for full integer keys, views for basic keys,
#                                 copies for advanced keys; assignment broadcasts (S1), snapshots (S2)
#                                 and follows the growth rule (G1)
#   _soa_export(a, block, w)      one coefficient block as a NumPy array that pins the buffer
#                                 (read-only unless w; the buffer's export count fixes the layout)
#   _key_check / _assign_fail     a failed key or assignment -> the message table below

import operator as _operator
import warnings as _warnings
from cpython.long cimport PyLong_AsLongLongAndOverflow


# The messages of a bad key or assignment value come from the one table of the four algebras
# (real/ndarray/messages.pxi: NumPy's texts). A bad boolean mask or index array keeps NumPy's own text.

# Saturation of an integer key component (C3): 2**62 is beyond every extent, so a huge slice bound or
# step selects what NumPy's clipping selects and a huge index stays out of range.
cdef int64_t _KEY_HUGE = 4611686018427387904


# ********************************************************************************************************
cdef tuple _shape_of(object shape):
    """
    Normalize a creator shape the way NumPy does.

    Parameters
    ----------
    shape : int or sequence of int
        An int gives a 1-D shape; a sequence its extents; ``()`` a 0-D shape.

    Returns
    -------
    tuple of int
        The shape.

    Raises
    ------
    ValueError
        A negative extent, or more than 31 axes.
    TypeError
        An extent that is not an integer.
    """

    cdef tuple dims

    if type(shape) is tuple and len(<tuple>shape) == 2:

        dims = <tuple>shape

        if type(dims[0]) is int and type(dims[1]) is int:

            if dims[0] < 0 or dims[1] < 0:

                raise ValueError(_ndmsg("negative_dims"))

            # end if

            return dims

        # end if

    elif type(shape) is int:

        if shape < 0:

            raise ValueError(_ndmsg("negative_dims"))

        # end if

        return (shape,)

    # end if

    if isinstance(shape, (int, np.integer)) and not isinstance(shape, (bool, np.bool_)):

        dims = (_operator.index(shape),)

    else:

        dims = tuple(_operator.index(x) for x in shape)

    # end if

    if len(dims) > OTI_ND_MAXDIM - 1:

        raise ValueError(_ndmsg("rank_limit", "pyoti.diagonal", OTI_ND_MAXDIM - 1))

    # end if

    for x in dims:

        if x < 0:

            raise ValueError(_ndmsg("negative_dims"))

        # end if

    # end for

    return dims

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _deprecated_dim(tuple shape, int axis):
    """
    ``nrows`` / ``ncols`` of an array (deprecated in 2.0.0, contracts 11.2): the 1.x values for
    ndim <= 2 (1-D: n x 1; 0-D: 1 x 1).

    Parameters
    ----------
    shape : tuple of int
        Shape of the array.
    axis : int
        0 for nrows, 1 for ncols.

    Returns
    -------
    int
        The value.

    Raises
    ------
    AttributeError
        For an array of more than two dimensions (use ``shape``).
    """

    _warnings.warn(_ndmsg("deprecated_shape", "nrows" if axis == 0 else "ncols"), DeprecationWarning,
                   stacklevel=3)

    if len(shape) > 2:

        raise AttributeError("nrows / ncols are not defined for arrays of more than two dimensions; "
                             "use shape")

    # end if

    if len(shape) == 2:

        return shape[axis]

    # end if

    if len(shape) == 1 and axis == 0:

        return shape[0]

    # end if

    return 1

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int32_t _layout_of(object layout) except -1:
    """
    Memory-layout keyword of the creators (``layout=``, decision 9).

    Parameters
    ----------
    layout : str
        ``'F'`` (column-major inside each block, the SoA default) or ``'C'``.

    Returns
    -------
    int
        ND_LAYOUT_F or ND_LAYOUT_C.
    """

    if layout == "F" or layout == "f":

        return ND_LAYOUT_F

    # end if

    if layout == "C" or layout == "c":

        return ND_LAYOUT_C

    # end if

    raise ValueError("layout must be 'C' or 'F', not {!r}".format(layout))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrdss _soa_zeros_nd(tuple shape, const bases_t* bases, bases_t nact, ord_t order, int32_t layout=ND_LAYOUT_F):
    """
    Create a zero SoA array of any shape over the bases 1..nact (a layout reservation, contracts 7.5).

    Parameters
    ----------
    shape : tuple of int
        Element shape.
    nact : int
        Number of active bases of the layout.
    order : int
        Truncation order.
    layout : int
        ND_LAYOUT_F or ND_LAYOUT_C.

    Returns
    -------
    oarrdss
        Zero array.
    """

    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef oarrdss result
    cdef int32_t d, ndim = len(shape)
    cdef int status

    for d in range(ndim):

        dims[d] = shape[d]

    # end for

    result = oarrdss.__new__(oarrdss)

    with nogil:

        status = oarrdss_zeros_nd_to(bases, nact, ndim, dims, layout, order, &result.arr)

    # end with

    _soa_ok("zeros", status, &result.arr)
    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrdss _soa_from_numpy(object data, ord_t order, int32_t layout=ND_LAYOUT_F):
    """
    Build a real SoA array (no bases) from a real array of any shape (a copy).

    Parameters
    ----------
    data : array_like
        Real values.
    order : int
        Truncation order.
    layout : int
        ND_LAYOUT_F or ND_LAYOUT_C.

    Returns
    -------
    oarrdss
        The array, of the input's shape.
    """

    cdef np.ndarray values = np.asarray(data, dtype=np.float64)
    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef int64_t strides[OTI_ND_MAXDIM]
    cdef ndarr_t view
    cdef oarrdss result
    cdef int32_t d, ndim = values.ndim
    cdef int status

    if ndim > OTI_ND_MAXDIM - 1:

        raise ValueError(_ndmsg("rank_limit", "pyoti.diagonal", OTI_ND_MAXDIM - 1))

    # end if

    # Any strides (in elements) are fine; a byte stride that is not a multiple of 8 is not.
    if any(st % 8 != 0 for st in (<object>values).strides):

        values = values.copy(order="C")

    # end if

    for d in range(ndim):

        dims[d]    = values.shape[d]
        strides[d] = values.strides[d] // 8

    # end for

    nd_init_empty(&view)
    _status("array", nd_wrap_trusted(<void *>values.data if values.size > 0 else NULL, OTI_F64, ndim,
                                     dims, strides, 0, &view))
    result = oarrdss.__new__(oarrdss)

    with nogil:

        status = oarrdss_from_real_nd_to(&view, order, layout, &result.arr)

    # end with

    _soa_ok("array", status, &result.arr)
    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef class _KeyArray:
    """
    An index array of a key (int64 indices or a uint8 mask) and the descriptor that borrows it.
    """

    cdef ndarr_t desc
    cdef object data

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef _KeyArray _key_array(object obj):
    """
    Wrap an advanced index (integer array, boolean mask, list, boolean scalar) for nd_index_t.

    Parameters
    ----------
    obj : object
        Index object.

    Returns
    -------
    _KeyArray
        Holder whose ``desc`` describes the index.
    """

    cdef _KeyArray holder = _KeyArray.__new__(_KeyArray)
    cdef np.ndarray values = np.asarray(obj)
    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef int64_t strides[OTI_ND_MAXDIM]
    cdef int32_t d, dtype

    if values.dtype == np.bool_:

        values = np.ascontiguousarray(values, dtype=np.uint8)
        dtype  = OTI_U8

    elif values.size == 0 and values.dtype != np.int64:

        # An empty list is an empty integer index (NumPy).
        values = np.ascontiguousarray(values, dtype=np.int64)
        dtype  = OTI_I64

    elif np.issubdtype(values.dtype, np.integer):

        values = np.ascontiguousarray(values, dtype=np.int64)
        dtype  = OTI_I64

    else:

        raise IndexError("arrays used as indices must be of integer (or boolean) type")

    # end if

    if values.ndim > OTI_ND_MAXDIM:

        raise IndexError("index array has too many dimensions")

    # end if

    for d in range(values.ndim):

        dims[d]    = values.shape[d]
        strides[d] = values.strides[d] // values.itemsize

    # end for

    holder.data = values
    nd_init_empty(&holder.desc)
    _status("index", nd_wrap_trusted(<void *>values.data if values.size > 0 else NULL, dtype, values.ndim,
                                     dims, strides, 0, &holder.desc))
    return holder

# end function
# --------------------------------------------------------------------------------------------------------


# Flags of _parse_key: the key has an advanced item; every item is an integer; a boolean scalar.
cdef enum:
    _KEY_ADVANCED = 1
    _KEY_ALL_INT = 2
    _KEY_BOOL0 = 4

cdef enum:
    _MAX_KEY = 64


# ********************************************************************************************************
cdef inline int64_t _key_i64(object value) except? -1:
    """
    An integer key component as int64, saturated at +-2**62 (C3; no OverflowError).

    Parameters
    ----------
    value : int
        A Python integer (``operator.index`` already applied).

    Returns
    -------
    int
        The value, or +-2**62 when it is beyond.
    """

    cdef int overflow = 0
    cdef long long v = PyLong_AsLongLongAndOverflow(value, &overflow)

    if overflow > 0 or v > _KEY_HUGE:

        return _KEY_HUGE

    # end if

    if overflow < 0 or v < -_KEY_HUGE:

        return -_KEY_HUGE

    # end if

    return v

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef inline bint _is_bool0(object obj):
    """
    Tell whether a key item is a boolean scalar (NumPy: a 0-D mask, a new axis of extent 1 or 0).

    Parameters
    ----------
    obj : object
        Key item.

    Returns
    -------
    bool
        True for ``True``, ``False``, ``numpy.bool_`` and a 0-D boolean array.
    """

    return isinstance(obj, (bool, np.bool_)) or (
        isinstance(obj, np.ndarray) and (<np.ndarray>obj).ndim == 0 and obj.dtype == np.bool_)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef Py_ssize_t _key_axes(object obj):
    """
    The number of array axes a key item (not an ellipsis) consumes, by NumPy's rules.

    Parameters
    ----------
    obj : object
        Key item.

    Returns
    -------
    int
        0 for None and a boolean scalar, the mask's ndim for a boolean array, 1 otherwise.
    """

    cdef np.ndarray values

    if obj is None or _is_bool0(obj):

        return 0

    # end if

    if isinstance(obj, (list, np.ndarray)):

        values = np.asarray(obj)
        return values.ndim if values.dtype == np.bool_ else 1

    # end if

    return 1

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _key_stand(tuple shape):
    """
    A zero-stride NumPy stand-in of an array shape (no allocation): NumPy indexes it with its own rules.

    Parameters
    ----------
    shape : tuple of int
        Array shape.

    Returns
    -------
    numpy.ndarray
        Read-only uint8 array of that shape.
    """

    return np.lib.stride_tricks.as_strided(np.zeros(1, dtype=np.uint8), shape=shape,
                                           strides=(0,) * len(shape), writeable=False)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _key_check(tuple shape, object key, bint arrays=True) except -1:
    """
    Raise the message-table IndexError for the first fault of a key on an array of ``shape``.

    Only called after a native index call failed (no cost on the success path). Integers are checked
    here (a huge one included, with the axis it indexes); masks and index arrays by NumPy on a stand-in.

    Parameters
    ----------
    shape : tuple of int
        Shape of the indexed array.
    key : object
        The key (its items already passed _parse_key).
    arrays : bool
        Also let NumPy check the masks and index arrays (False: the basic items only).

    Returns
    -------
    int
        0 when no fault is found (the caller raises its native status).

    Raises
    ------
    IndexError
        Two ellipses, too many indices, an integer out of range, or a bad mask / index array.
    """

    cdef tuple parts = key if type(key) is tuple else (key,)
    cdef Py_ssize_t nd = len(shape)
    cdef Py_ssize_t used = 0
    cdef Py_ssize_t nell = 0
    cdef Py_ssize_t ax = 0
    cdef bint advanced = False

    for obj in parts:

        if obj is Ellipsis:

            nell += 1

        else:

            used += _key_axes(obj)
            advanced = advanced or (isinstance(obj, (list, np.ndarray)) and not _is_bool0(obj))

        # end if

    # end for

    if nell > 1:

        raise IndexError(_ndmsg("ellipsis"))

    # end if

    if used > nd:

        raise IndexError(_ndmsg("too_many", nd, used))

    # end if

    for obj in parts:

        if obj is Ellipsis:

            ax += nd - used

        elif obj is None or isinstance(obj, (slice, list, np.ndarray, bool, np.bool_)):

            ax += _key_axes(obj)

        else:

            try:

                index = _operator.index(obj)

            except TypeError:

                return 0    # not an index: the caller's own error

            # end try

            if index < -shape[ax] or index >= shape[ax]:

                raise IndexError(_ndmsg("index_oob", index, ax, shape[ax]))

            # end if

            ax += 1

        # end if

    # end for

    if advanced and arrays:

        _key_stand(shape)[key]

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _key_fail(tuple shape, object key, str operation, int status) except -1:
    """
    Raise the exception of a failed native index call: the message table for a key fault, else the
    native status.

    Parameters
    ----------
    shape : tuple of int
        Shape of the indexed array.
    key : object
        The key.
    operation : str
        Name of the operation.
    status : int
        Native status (not OTI_OK).
    """

    if status == OTI_ERR_INDEX or status == OTI_ERR_SIZE or status == OTI_ERR_SHAPE:

        _key_check(shape, key)

    # end if

    _status(operation, status)
    return -1

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _assign_fail(tuple shape, object key, tuple vshape, int status) except -1:
    """
    Raise the exception of a failed assignment ``A[key] = value``: a key fault or a value that does not
    broadcast to ``A[key]`` gets the message table's text, anything else the native status.

    Parameters
    ----------
    shape : tuple of int
        Shape of the target array.
    key : object
        The key.
    vshape : tuple of int
        Shape of the value.
    status : int
        Native status (not OTI_OK).
    """

    if status == OTI_ERR_INDEX:

        _key_check(shape, key)

    elif status == OTI_ERR_SIZE or status == OTI_ERR_SHAPE:

        _key_check(shape, key)
        raise ValueError(_ndmsg("assign_bcast", tuple(vshape), tuple(np.shape(_key_stand(shape)[key]))))

    # end if

    _status("setitem", status)
    return -1

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _bool_key(tuple shape, object key):
    """
    Rewrite a key with boolean scalars as NumPy reads it: each one is a new axis of extent 1 (True) or 0
    (False) at its place, an advanced index (the result is a copy).

    The array is viewed with a unit axis inserted at the place of each boolean (a basic key), and each
    boolean becomes the index array [0] or [] on its unit axis.

    Parameters
    ----------
    shape : tuple of int
        Shape of the indexed array.
    key : object
        The key (at least one boolean scalar).

    Returns
    -------
    tuple
        ``(view_key, new_key)``.
    """

    cdef tuple parts = key if type(key) is tuple else (key,)
    cdef Py_ssize_t nd = len(shape)
    cdef Py_ssize_t used = 0
    cdef Py_ssize_t ax = 0
    cdef Py_ssize_t i
    cdef list at = []
    cdef list new = []
    cdef list view = []

    # The basic items against the array's own axes (a bad index array fails on the view, by NumPy).
    _key_check(shape, key, False)

    for obj in parts:

        if obj is not Ellipsis:

            used += _key_axes(obj)

        # end if

    # end for

    for obj in parts:

        if _is_bool0(obj):

            at.append(ax)
            new.append(np.zeros(1 if obj else 0, dtype=np.int64))
            continue

        # end if

        new.append(obj)
        ax += (nd - used) if obj is Ellipsis else _key_axes(obj)

    # end for

    for i in range(nd + 1):

        view.extend([None] * at.count(i))

        if i < nd:

            view.append(slice(None))

        # end if

    # end for

    return tuple(view), tuple(new)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int32_t _parse_key(object key, nd_index_t* items, list holders, int* flags) except -1:
    """
    Turn a NumPy key into nd_index_t items (basic: integers, slices, None, one Ellipsis; advanced:
    integer arrays, boolean masks, lists, boolean scalars).

    Parameters
    ----------
    key : object
        The key of ``A[key]``.
    items : nd_index_t *
        At least 64 items.
    holders : list
        Receives the index arrays the items borrow (keep it alive while the items are used).
    flags : int *
        _KEY_ADVANCED, _KEY_ALL_INT and _KEY_BOOL0 (a boolean scalar: the caller uses _bool_key) bits.

    Returns
    -------
    int
        Number of items.

    Raises
    ------
    IndexError
        A float, string or other key that is not an index (NumPy), or more than 64 items.
    """

    cdef tuple parts
    cdef int32_t n = 0
    cdef nd_index_t* item
    cdef _KeyArray holder

    flags[0] = _KEY_ALL_INT

    if type(key) is tuple:

        parts = <tuple>key

    else:

        parts = (key,)

    # end if

    if len(parts) > _MAX_KEY:

        raise IndexError("too many indices for array")

    # end if

    for obj in parts:

        item       = &items[n]
        item.has   = 0
        item.start = 0
        item.stop  = 0
        item.step  = 0
        item.arr   = NULL

        if type(obj) is int:

            item.kind  = ND_IDX_INT
            item.start = _key_i64(obj)
            n += 1
            continue

        # end if

        flags[0] &= ~_KEY_ALL_INT

        if obj is None:

            item.kind = ND_IDX_NEWAXIS

        elif obj is Ellipsis:

            item.kind = ND_IDX_ELLIPSIS

        elif isinstance(obj, slice):

            item.kind = ND_IDX_SLICE

            try:

                # Saturated components select what NumPy's clipping selects (C3).
                if (<slice>obj).start is not None:

                    item.has  |= ND_HAS_START
                    item.start = _key_i64(_operator.index((<slice>obj).start))

                # end if

                if (<slice>obj).stop is not None:

                    item.has |= ND_HAS_STOP
                    item.stop = _key_i64(_operator.index((<slice>obj).stop))

                # end if

                if (<slice>obj).step is not None:

                    item.has |= ND_HAS_STEP
                    item.step = _key_i64(_operator.index((<slice>obj).step))

                    if item.step == 0:

                        raise ValueError(_ndmsg("step_zero"))

                    # end if

                # end if

            except TypeError:

                raise IndexError("slice indices must be integers or None or have an __index__ method")

            # end try

        elif _is_bool0(obj):

            # A boolean scalar: the caller rewrites the key (_bool_key); a placeholder item here.
            item.kind = ND_IDX_NEWAXIS
            flags[0] |= _KEY_BOOL0 | _KEY_ADVANCED

        elif isinstance(obj, (list, np.ndarray)):

            holder = _key_array(obj)
            holders.append(holder)
            item.kind = ND_IDX_ARRAY
            item.arr  = &holder.desc
            flags[0] |= _KEY_ADVANCED

        else:

            try:

                item.start = _key_i64(_operator.index(obj))

            except TypeError:

                raise IndexError(_ndmsg("key_type_nd"))

            # end try

            item.kind = ND_IDX_INT
            flags[0] |= _KEY_ALL_INT

        # end if

        n += 1

    # end for

    # _KEY_ALL_INT survives only when no other kind of item was seen.
    for d in range(n):

        if items[d].kind != ND_IDX_INT:

            flags[0] &= ~_KEY_ALL_INT
            break

        # end if

    # end for

    return n

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _soa_getitem(oarrdss a, object key):
    """
    ``A[key]`` with NumPy's rules (contracts 11.3 I1, 11.4 V1): one integer per axis gives an OTI
    scalar (a copy), a basic key gives a view sharing the array's buffer and layout, a key with an
    advanced item gives a copy.

    Parameters
    ----------
    a : oarrdss
        Source array.
    key : object
        Index key.

    Returns
    -------
    dssotinum or oarrdss
        Scalar copy, view or copy.

    Raises
    ------
    IndexError
        A bad key, with the message table's text (_key_check).
    """

    cdef nd_index_t items[_MAX_KEY]
    cdef int64_t index[OTI_ND_MAXDIM]
    cdef list holders = []
    cdef int flags, status
    cdef int32_t n, d
    cdef dssotinum element
    cdef oarrdss result

    n = _parse_key(key, items, holders, &flags)

    if flags & _KEY_BOOL0:

        # A boolean scalar (F13): a unit axis viewed in, then indexed with [0] or [] (a copy).
        view_key, new_key = _bool_key(a.shape, key)
        return _soa_getitem(<oarrdss>_soa_getitem(a, view_key), new_key)

    # end if

    if (flags & _KEY_ALL_INT) and n == oarrdss_ndim(&a.arr):

        for d in range(n):

            index[d] = items[d].start

        # end for

        element = dssotinum.__new__(dssotinum)
        status  = oarrdss_get_elem_to(&a.arr, n, index, &element.num)

        if status != OTI_OK:

            _key_fail(a.shape, key, "getitem", status)

        # end if

        return element

    # end if

    # The C call writes the copy or the retained view straight into the result object.
    result = oarrdss.__new__(oarrdss)

    if flags & _KEY_ADVANCED:

        with nogil:

            status = oarrdss_index_get_to(&a.arr, n, items, &result.arr)

        # end with

    else:

        status = oarrdss_view_index(&a.arr, n, items, &result.arr)

    # end if

    if status != OTI_OK:

        oarrdss_free(&result.arr)
        _key_fail(a.shape, key, "getitem", status)

    # end if

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrdss _soa_value(object value):
    """
    The value of an assignment as an oarrdss (anything an oarrdss can be built from).

    Parameters
    ----------
    value : object
        oarrdss, arrdss, matso, NumPy array, nested list, or OTI scalar of another algebra.

    Returns
    -------
    oarrdss
        The value (the object itself when it already is an oarrdss).
    """

    if isinstance(value, oarrdss):

        return value

    # end if

    if isinstance(value, arrdss):

        return value.to_soa()

    # end if

    if isinstance(value, matso):

        return oarrdss.from_sparse(value)

    # end if

    if isinstance(value, sotinum):

        return _soa_value(dssotinum(value))

    # end if

    if isinstance(value, np.ndarray) and value.dtype != object:

        return _soa_from_numpy(value, 0)

    # end if

    if isinstance(value, _dssfe):

        raise TypeError("a Gauss value cannot be assigned into a plain array; use get_ip / set_ip")

    # end if

    return array(value)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _soa_setitem(oarrdss a, object key, object value) except -1:
    """
    ``A[key] = value`` with NumPy's rules (contracts 11.5): the value broadcasts to the shape
    ``A[key]`` has (S1; leading axes of extent 1 dropped), an overlapping value is a snapshot (S2),
    and the growth rule G1 applies: a root nobody shares grows to hold the value's truncation order
    and bases, a view or a root with live views or exports must already hold them (BufferError).

    Parameters
    ----------
    a : oarrdss
        Target array (root or view).
    key : object
        Index key.
    value : object
        Real, OTI scalar, array (dense, AoS, sparse, NumPy) or nested list.

    Raises
    ------
    IndexError
        A bad key (_key_check).
    ValueError
        A value that does not broadcast to ``A[key]`` (the message table's text).
    """

    cdef nd_index_t items[_MAX_KEY]
    cdef list holders = []
    cdef int flags, status
    cdef int32_t n
    cdef type kind = type(value)
    cdef oarrdss source
    cdef dssotinum s_val
    cdef coeff_t r_val

    if not (oarrdss_blocks(&a.arr).flags & ND_WRITEABLE):

        raise ValueError(_ndmsg("read_only"))

    # end if

    n = _parse_key(key, items, holders, &flags)

    if flags & _KEY_BOOL0:

        return _soa_bool_setitem(a, key, value)

    # end if

    if kind is float or kind is int:

        r_val = value

        with nogil:

            status = oarrdss_index_set_r(&a.arr, n, items, r_val)

        # end with

    elif kind is dssotinum:

        s_val = value

        with nogil:

            status = oarrdss_index_set_o(&a.arr, n, items, &s_val.num)

        # end with

    elif isinstance(value, Real) and not isinstance(value, np.ndarray):

        r_val = float(value)

        with nogil:

            status = oarrdss_index_set_r(&a.arr, n, items, r_val)

        # end with

    else:

        source = _soa_value(value)

        with nogil:

            status = oarrdss_index_set(&a.arr, n, items, &source.arr)

        # end with

        if status != OTI_OK:

            _assign_fail(a.shape, key, source.shape, status)

        # end if

        return 0

    # end if

    if status != OTI_OK:

        _assign_fail(a.shape, key, (), status)

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _soa_bool_setitem(oarrdss a, object key, object value) except -1:
    """
    ``A[key] = value`` for a key with boolean scalars (F13, NumPy): written through the view of
    _bool_key. The target grows first (rule G1), since a write through a view cannot grow it.

    Parameters
    ----------
    a : oarrdss
        Target array.
    key : object
        Index key with at least one boolean scalar.
    value : object
        Assignment value.
    """

    cdef ord_t trc = oarrdss_trc_order(&a.arr)
    cdef oarrdss source
    cdef set base_set = set(oarrdss_bases(&a.arr)[i] for i in range(oarrdss_nbases(&a.arr)))
    cdef np.ndarray[np.uint16_t, ndim=1] labels
    cdef const bases_t *bptr = NULL
    cdef bases_t k
    cdef int status

    view_key, new_key = _bool_key(a.shape, key)

    if isinstance(value, dssotinum):

        base_set.update((<dssotinum>value).num.p_bases[i] for i in range((<dssotinum>value).num.nbases))
        trc = max(trc, (<dssotinum>value).num.trc_order)

    elif not isinstance(value, Real) or isinstance(value, np.ndarray):

        source = _soa_value(value)
        value  = source
        base_set.update(oarrdss_bases(&source.arr)[i] for i in range(oarrdss_nbases(&source.arr)))
        trc    = max(trc, oarrdss_trc_order(&source.arr))

    # end if

    labels = np.asarray(sorted(base_set), dtype=np.uint16)
    k = <bases_t>len(labels)
    bptr = <bases_t *>labels.data if k > 0 else NULL

    with nogil:

        status = oarrdss_grow_layout(&a.arr, bptr, k, trc)

    # end with

    _status("setitem", status)
    return _soa_setitem(<oarrdss>_soa_getitem(a, view_key), new_key, value)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _arr_export(oarrdss_t* arr, int64_t block, bint writeable):
    """
    One coefficient block of a dense C array as a NumPy array sharing its memory (contracts 11.11).

    The array pins the buffer (an export): while it lives the layout of the root is fixed (growth
    raises BufferError). Read-only unless ``writeable``.

    Parameters
    ----------
    arr : oarrdss_t *
        Source array (root, view, or the embedded array of a Gauss value).
    block : int
        Block index (0: the real part).
    writeable : bool
        Writable export (internal writers, ``get_block(..., writeable=True)``).

    Returns
    -------
    numpy.ndarray
        Array of the element shape, with the array's strides.
    """

    cdef ndarr_t desc = oarrdss_blocks(arr)[0]
    cdef int32_t d

    desc.flags &= ~(ND_RETAINED | ND_EXPORTED)

    if desc.data != NULL:

        desc.data = <void *>(<coeff_t *>desc.data + block * desc.strides[0])

    # end if

    for d in range(desc.ndim - 1):

        desc.shape[d]   = desc.shape[d + 1]
        desc.strides[d] = desc.strides[d + 1]

    # end for

    desc.ndim -= 1
    nd_update_flags(&desc)
    return nd_to_numpy(&desc, 1 if writeable else 0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _soa_export(oarrdss a, int64_t block, bint writeable):
    """
    One coefficient block of a SoA array as a NumPy array sharing its memory (_arr_export()).

    Parameters
    ----------
    a : oarrdss
        Source array.
    block : int
        Block index (0: the real part).
    writeable : bool
        Writable export.

    Returns
    -------
    numpy.ndarray
        Array of the element shape, with the array's strides.
    """

    return _arr_export(&a.arr, block, writeable)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _block_writeable_idx(oarrdss a, int64_t block):
    """
    The internal writable path (contracts 11.11): a writable export of one block for library setters,
    never returned to users. The caller sets act_order itself.

    Parameters
    ----------
    a : oarrdss
        Array.
    block : int
        Block index.

    Returns
    -------
    numpy.ndarray
        Writable view of the block.
    """

    return _soa_export(a, block, True)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _soa_iter(oarrdss a):
    """
    Iterate over the first axis (contracts 11.3 I2): views of ndim - 1 for an n-D array, OTI scalars
    for a 1-D array.

    Parameters
    ----------
    a : oarrdss
        Array with ndim >= 1.

    Yields
    ------
    oarrdss or dssotinum
        ``a[0], a[1], ...``.
    """

    for i in range(oarrdss_shape(&a.arr, 0)):

        yield _soa_getitem(a, i)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _reshape_check(oarrdss a, tuple target) except -1:
    """
    Check a reshape target against the size of the array, with NumPy's messages (one -1 allowed).

    Parameters
    ----------
    a : oarrdss
        Array.
    target : tuple of int
        New shape.

    Returns
    -------
    int
        0.
    """

    cdef int64_t known = 1
    cdef int64_t size = oarrdss_size(&a.arr)
    cdef int32_t unknown = 0
    cdef object extent

    for extent in target:

        if extent == -1:

            unknown += 1

        elif extent < 0:

            raise ValueError(_ndmsg("negative_dims"))

        else:

            known *= extent

        # end if

    # end for

    if unknown > 1:

        raise ValueError(_ndmsg("reshape_unknown"))

    # end if

    if (unknown == 1 and (known == 0 or size % known != 0)) or (unknown == 0 and known != size):

        raise ValueError(_ndmsg("reshape_size", size, target))

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrdss _soa_reshape(oarrdss a, object shape, object order):
    """
    ``A.reshape(shape)``: a view when the strides allow it, else a copy (contracts 11.4).

    Parameters
    ----------
    a : oarrdss
        Array.
    shape : int or tuple of int
        New shape (one -1 allowed).
    order : str
        Index order, ``'C'`` (default) or ``'F'``.

    Returns
    -------
    oarrdss
        View or copy.
    """

    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef tuple target
    cdef int32_t d, ndim, layout = _layout_of(order)
    cdef oarrdss result
    cdef int status

    if isinstance(shape, (int, np.integer)):

        target = (_operator.index(shape),)

    else:

        target = tuple(_operator.index(x) for x in shape)

    # end if

    ndim = len(target)

    if ndim > OTI_ND_MAXDIM - 1:

        raise ValueError(_ndmsg("rank_limit", "pyoti.diagonal", OTI_ND_MAXDIM - 1))

    # end if

    _reshape_check(a, target)

    for d in range(ndim):

        dims[d] = target[d]

    # end for

    result = oarrdss.__new__(oarrdss)
    status = oarrdss_view_reshape(&a.arr, ndim, dims, layout, &result.arr)

    if status == OTI_OK:

        return result

    # end if

    if status != OTI_ERR_LAYOUT:

        _soa_ok("reshape", status, &result.arr)

    # end if

    with nogil:

        status = oarrdss_reshape_copy_to(&a.arr, ndim, dims, layout, &result.arr)

    # end with

    _soa_ok("reshape", status, &result.arr)
    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _soa_relabel(oarrdss a, tuple shape) except -1:
    """
    Give a fresh root (a `_to` result, compact in F order) a new shape of the same size in place.

    Parameters
    ----------
    a : oarrdss
        Fresh root.
    shape : tuple of int
        New shape.
    """

    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef int32_t d

    for d in range(len(shape)):

        dims[d] = shape[d]

    # end for

    _status("reshape", oarrdss_reshape_root(&a.arr, len(shape), dims))
    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _soa_matmul(oarrdss a, oarrdss b, bint dot_rules, object out=None):
    """
    ``a @ b`` with numpy.matmul's rules (contracts 11.3 I3): a 1-D left operand is a row, a 1-D right
    operand a column, and the promoted axis is removed (1-D @ 1-D is an OTI scalar); batch axes
    broadcast. With ``dot_rules`` (numpy.dot) a 0-D operand multiplies and ndim > 2 is refused.

    Parameters
    ----------
    a, b : oarrdss
        Operands.
    dot_rules : bool
        numpy.dot instead of numpy.matmul.
    out : object, optional
        Output holder.

    Returns
    -------
    oarrdss or dssotinum
        The product (``out`` itself when it is given).
    """

    cdef int32_t na = oarrdss_ndim(&a.arr), nb = oarrdss_ndim(&b.arr)
    cdef int64_t ka, kb
    cdef oarrdss r
    cdef tuple ash, bsh, bcast, rshape
    cdef bint direct
    cdef int status

    if na == 0 or nb == 0:

        if dot_rules:

            return _array_binary(a, b, "mul", False, out)

        # end if

        raise ValueError(_ndmsg("matmul_zero_d", 0 if na == 0 else 1))

    # end if

    if dot_rules and (na > 2 or nb > 2):

        raise ValueError("dot: arrays of more than two dimensions are not supported; use matmul")

    # end if

    # The inner extents of the promoted operands (a 1-D a is a row, a 1-D b a column), read in C.
    ka = oarrdss_shape(&a.arr, na - 1)
    kb = oarrdss_shape(&b.arr, 0 if nb == 1 else nb - 2)

    # The shapes the caller passed, not the promoted ones (NumPy's message).
    if ka != kb:

        raise ValueError(_ndmsg("not_aligned", tuple(a.shape), tuple(b.shape), ka, na - 1, kb,
                                0 if nb == 1 else nb - 2))

    # end if

    # Batch axes broadcast as in NumPy (its error text), then one C call over the whole batch (7c).
    if na > 2 or nb > 2:

        bcast = np.broadcast_shapes(tuple(a.shape)[:-2] if na > 1 else (),
                                    tuple(b.shape)[:-2] if nb > 1 else ())

    else:

        bcast = ()

    # end if

    direct = out is not None and isinstance(out, oarrdss) and not (na == 1 and nb == 1)

    if direct:

        if na == 2 and nb == 2:

            r = <oarrdss>out

            if (oarrdss_ndim(&r.arr) == 2
                and oarrdss_shape(&r.arr, 0) == oarrdss_shape(&a.arr, 0)
                and oarrdss_shape(&r.arr, 1) == oarrdss_shape(&b.arr, 1)
                and (oarrdss_blocks(&r.arr).flags & ND_WRITEABLE)
                and not oarrdss_is_shared(&r.arr)
                and not _soa_has_extra_bases(r, &a.arr, &b.arr)):

                with nogil:

                    status = oarrdss_matmul_OO_to(&a.arr, &b.arr, &r.arr)

                # end with

                _status("matmul", status)
                return out

            # end if

        else:

            ash = a.shape
            bsh = b.shape

            if na == 1:

                rshape = bcast + (bsh[-1],)

            elif nb == 1:

                rshape = bcast + (ash[-2],)

            else:

                rshape = bcast + (ash[-2], bsh[-1])

            # end if

            if _soa_direct_ok(out, rshape, &a.arr, &b.arr):

                r = <oarrdss>out

                with nogil:

                    status = oarrdss_matmul_OO_to(&a.arr, &b.arr, &r.arr)

                # end with

                _status("matmul", status)
                return out

            # end if

        # end if

    # end if

    r = oarrdss.__new__(oarrdss)

    with nogil:

        status = oarrdss_matmul_OO_to(&a.arr, &b.arr, &r.arr)

    # end with

    _soa_ok("matmul", status, &r.arr)

    # 1-D @ 1-D: the C result is 0-D; NumPy gives a scalar.
    if na == 1 and nb == 1:

        return _finish(r[()], out)

    # end if

    return _finish(r, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _soa_solve(oarrdss K, oarrdss b, object out=None):
    """
    ``solve(K, b)`` with NumPy 2's ``linalg.solve`` rule (contracts 11.3): a 1-D ``b`` is one vector
    broadcast against the batch axes of K (result (..., n)); otherwise ``b`` is (..., n, k) and the
    batch axes broadcast (result (..., n, k)).

    Parameters
    ----------
    K : oarrdss
        Matrices (..., n, n).
    b : oarrdss
        Right-hand side.
    out : object, optional
        Output holder.

    Returns
    -------
    oarrdss
        Solution (``out`` itself when it is given).
    """

    cdef int32_t kd = oarrdss_ndim(&K.arr), bd = oarrdss_ndim(&b.arr)
    cdef bint vector = bd == 1
    cdef bint direct = out is not None and isinstance(out, oarrdss)
    cdef int64_t n
    cdef oarrdss r
    cdef tuple bcast, rshape
    cdef int status

    # NumPy's LinAlgError texts (inv's checks): fewer than two dimensions, or not square.
    _square_check("solve", kd, oarrdss_shape(&K.arr, kd - 2) if kd >= 2 else 0,
                  oarrdss_shape(&K.arr, kd - 1) if kd >= 2 else 0)

    if bd == 0:

        raise ValueError(_ndmsg("solve_zero_d"))

    # end if

    # One system, the common case (the pattern of inv): shapes read in C, one C call.
    if kd == 2 and bd <= 2:

        n = oarrdss_shape(&K.arr, 0)

        if oarrdss_shape(&b.arr, 0) != n:

            raise ValueError(_ndmsg("not_aligned", tuple(K.shape), tuple(b.shape), n, kd - 1,
                                    oarrdss_shape(&b.arr, 0), 0))

        # end if

        if direct and _soa_direct_ok(out, b.shape, &K.arr, &b.arr):

            r = <oarrdss>out

            with nogil:

                status = oarrdss_solve_to(&K.arr, &b.arr, &r.arr)

            # end with

            _status("solve", status)
            return out

        # end if

        # A 1-D b is one vector (NumPy 2): the C solve keeps its shape, so the result is (n,).
        r = oarrdss.__new__(oarrdss)

        with nogil:

            status = oarrdss_solve_to(&K.arr, &b.arr, &r.arr)

        # end with

        _soa_ok("solve", status, &r.arr)
        return _finish(r, out)

    # end if

    # Stacks (7c): one C call, batched over whole matrices. The rows are checked here for NumPy's
    # message, the batch axes by NumPy's own broadcast (its text) before the C call.
    n = oarrdss_shape(&K.arr, kd - 1)

    if oarrdss_shape(&b.arr, 0 if vector else bd - 2) != n:

        raise ValueError(_ndmsg("not_aligned", tuple(K.shape), tuple(b.shape), n, kd - 1,
                                oarrdss_shape(&b.arr, 0 if vector else bd - 2), 0 if vector else bd - 2))

    # end if

    if not vector:

        bcast = np.broadcast_shapes(tuple(K.shape)[:-2], tuple(b.shape)[:-2])

    else:

        bcast = tuple(K.shape)[:-2]

    # end if

    if direct:

        rshape = (bcast + (n,)) if vector else (bcast + (n, b.shape[-1]))

        if _soa_direct_ok(out, rshape, &K.arr, &b.arr):

            r = <oarrdss>out

            with nogil:

                status = oarrdss_solve_to(&K.arr, &b.arr, &r.arr)

            # end with

            _status("solve", status)
            return out

        # end if

    # end if

    r = oarrdss.__new__(oarrdss)

    with nogil:

        status = oarrdss_solve_to(&K.arr, &b.arr, &r.arr)

    # end with

    _soa_ok("solve", status, &r.arr)
    return _finish(r, out)

# end function
# --------------------------------------------------------------------------------------------------------


#-----------------------------------------------------------------------------------------------------
#--------------------------------------   AoS (arrdss)   ---------------------------------------------
#-----------------------------------------------------------------------------------------------------
# NumPy indexing of the AoS class (contracts 11.1, 11.4: slices are COPIES): a key selects positions of
# an index grid np.arange(size).reshape(shape) (NumPy's own rules, advanced keys included); the selected
# elements are copied. Full integer keys are an O(1) fast path.


# ********************************************************************************************************
cdef int64_t _aos_flat(arrdss a, object key) except -2:
    """
    The flat (row-major) position of a full integer key, or -1 when the key is not one integer per axis.

    Parameters
    ----------
    a : arrdss
        Array.
    key : object
        Index key.

    Returns
    -------
    int
        Position, or -1.

    Raises
    ------
    IndexError
        An integer out of range.
    """

    cdef tuple parts = key if type(key) is tuple else (key,)
    cdef int32_t d, ndim = arrdss_ndim(&a.arr)
    cdef int64_t flat = 0, i, n

    if len(parts) != ndim:

        return -1

    # end if

    for d in range(ndim):

        if type(parts[d]) is not int:

            return -1

        # end if

    # end for

    for d in range(ndim):

        n = arrdss_shape(&a.arr, d)
        i = _key_i64(parts[d])

        if i < 0:

            i += n

        # end if

        if i < 0 or i >= n:

            raise IndexError(_ndmsg("index_oob", parts[d], d, n))

        # end if

        flat = flat * n + i

    # end for

    return flat

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef arrdss _aos_gather(arrdss a, object positions):
    """
    A new AoS array of the shape of ``positions`` holding copies of the elements at those flat positions.

    Parameters
    ----------
    a : arrdss
        Source array.
    positions : numpy.ndarray
        Integer array of flat positions.

    Returns
    -------
    arrdss
        The copy.
    """

    cdef np.ndarray flat = np.ascontiguousarray(np.ravel(positions), dtype=np.int64)
    cdef tuple shape = tuple(np.shape(positions))
    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef const int64_t[::1] pos = flat
    cdef arrdss_t native
    arrdss_init_empty(&native)
    cdef arrdss result
    cdef Py_ssize_t e, n_pos
    cdef int32_t d, ndim = len(shape)
    cdef const int64_t *p_pos
    cdef int status = OTI_OK

    for d in range(ndim):

        dims[d] = shape[d]

    # end for

    with nogil:

        status = arrdss_zeros_nd_to(ndim, dims, 0, &native)

    # end with

    _aos_ok("getitem", status, &native)
    result = arrdss.wrap(native)
    n_pos = pos.shape[0]
    p_pos = &pos[0] if n_pos > 0 else NULL

    with nogil:

        for e in range(n_pos):

            status = dssoti_copy_to(&arrdss_data(&a.arr)[p_pos[e]], &arrdss_data(&result.arr)[e])

            if status != OTI_OK:

                break

            # end if

        # end for

    # end with

    _status("getitem", status)
    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_grid(arrdss a):
    """
    The index grid of an AoS array: np.arange(size).reshape(shape).

    Parameters
    ----------
    a : arrdss
        Array.

    Returns
    -------
    numpy.ndarray
        Flat positions in the array's shape.
    """

    return np.arange(arrdss_size(&a.arr), dtype=np.int64).reshape(a.shape)

# end function
# --------------------------------------------------------------------------------------------------------


# A one-byte buffer under the stride-only index grid of _aos_positions() (its memory is never read).
_AOS_FAKE = np.zeros(1, dtype=np.int8)


# ********************************************************************************************************
cdef bint _aos_basic(object key):
    """
    Tell whether a key is basic (integers, slices, ``None``, ``...``): no index arrays, masks or bools.

    Parameters
    ----------
    key : object
        Index key.

    Returns
    -------
    bool
        True for a basic key.
    """

    cdef tuple parts = key if type(key) is tuple else (key,)

    for part in parts:

        if part is None or part is Ellipsis or type(part) is slice or type(part) is int:

            continue

        # end if

        if isinstance(part, np.integer):

            continue

        # end if

        return False

    # end for

    return True

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_positions(arrdss a, object key):
    """
    The flat (row-major) positions an index key selects in an AoS array, NumPy's rules and errors.

    A basic key costs the size of its result (critic W4 finding 15): NumPy applies it to a stride-only
    grid (a one-byte buffer with the array's row-major strides in positions, never read), and the
    positions are the view's offset plus its strides. Other keys select from the full index grid.

    Parameters
    ----------
    a : arrdss
        Array.
    key : object
        Index key.

    Returns
    -------
    numpy.ndarray or int
        Positions in the result's shape, or one position for a scalar result.
    """

    cdef tuple shape = tuple(a.shape)
    cdef tuple parts
    cdef list strides = []
    cdef int64_t step = 1, base
    cdef int32_t d
    cdef bint ellipsis

    if not _aos_basic(key):

        return _aos_grid(a)[key]

    # end if

    for d in range(len(shape) - 1, -1, -1):

        strides.insert(0, step)
        step *= shape[d]

    # end for

    parts = key if type(key) is tuple else (key,)
    ellipsis = any(part is Ellipsis for part in parts)
    grid = np.lib.stride_tricks.as_strided(_AOS_FAKE, shape=shape, strides=tuple(strides),
                                           writeable=False)

    # An Ellipsis keeps a full integer key a 0-d view (NumPy would give a scalar otherwise).
    view = grid[key if ellipsis else parts + (Ellipsis,)]
    base = view.__array_interface__["data"][0] - _AOS_FAKE.__array_interface__["data"][0]

    if view.ndim == 0 and not ellipsis:

        return base

    # end if

    positions = np.full((), base, dtype=np.int64)

    for d in range(view.ndim):

        positions = positions[..., None] + np.arange(view.shape[d], dtype=np.int64) * view.strides[d]

    # end for

    return positions

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_getitem(arrdss a, object key):
    """
    ``A[key]`` of an AoS array with NumPy's rules; the result is a copy (contracts 11.4).

    Parameters
    ----------
    a : arrdss
        Source array.
    key : object
        Index key.

    Returns
    -------
    dssotinum or arrdss
        Element copy for a full integer key, otherwise a new array of copies.
    """

    cdef int64_t flat = _aos_flat(a, key)
    cdef dssotinum element
    cdef object positions

    if flat >= 0:

        element = dssotinum.__new__(dssotinum)
        _status("getitem", dssoti_copy_to(&arrdss_data(&a.arr)[flat], &element.num))
        return element

    # end if

    try:

        positions = _aos_positions(a, key)

    except (TypeError, ValueError, OverflowError, IndexError) as error:

        # The message table first (an integer out of range, a huge one included), else NumPy's text.
        _key_check(a.shape, key)
        raise IndexError(str(error))

    # end try

    if np.ndim(positions) == 0 and not isinstance(positions, np.ndarray):

        element = dssotinum.__new__(dssotinum)
        _status("getitem", dssoti_copy_to(&arrdss_data(&a.arr)[<int64_t>positions], &element.num))
        return element

    # end if

    return _aos_gather(a, positions)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _aos_setitem(arrdss a, object key, object value) except -1:
    """
    ``A[key] = value`` of an AoS array with NumPy's rules: the value broadcasts to the selected shape
    (leading axes of extent 1 dropped), an array value is copied first (snapshot), and every selected
    element becomes a copy of its value element (with that value's truncation order and bases).

    Parameters
    ----------
    a : arrdss
        Target array.
    key : object
        Index key.
    value : object
        Real, OTI scalar, or array (AoS, SoA, NumPy, list).
    """

    cdef int64_t flat = _aos_flat(a, key)
    cdef dssotinum scalar
    cdef arrdss source
    cdef object positions, vpos
    cdef np.ndarray flat_pos, flat_val
    cdef const int64_t[::1] pos
    cdef const int64_t[::1] vp
    cdef tuple vshape
    cdef Py_ssize_t e, n_pos
    cdef const int64_t *p_pos
    cdef const int64_t *p_vp
    cdef int status = OTI_OK

    if not (arrdss_elems(&a.arr).flags & ND_WRITEABLE):

        raise ValueError(_ndmsg("read_only"))

    # end if

    if isinstance(value, (Real, sotinum)) and not isinstance(value, np.ndarray):

        value = dssotinum(value)

    # end if

    if flat >= 0 and isinstance(value, dssotinum):

        _status("setitem", dssoti_copy_to(&(<dssotinum>value).num, &arrdss_data(&a.arr)[flat]))
        return 0

    # end if

    try:

        positions = np.asarray(_aos_positions(a, key))

    except (TypeError, ValueError, OverflowError, IndexError) as error:

        # The message table first (an integer out of range, a huge one included), else NumPy's text.
        _key_check(a.shape, key)
        raise IndexError(str(error))

    # end try

    flat_pos = np.ascontiguousarray(positions.ravel(), dtype=np.int64)
    pos = flat_pos

    if isinstance(value, dssotinum):

        scalar = value
        n_pos = pos.shape[0]
        p_pos = &pos[0] if n_pos > 0 else NULL

        with nogil:

            for e in range(n_pos):

                status = dssoti_copy_to(&scalar.num, &arrdss_data(&a.arr)[p_pos[e]])

                if status != OTI_OK:

                    break

                # end if

            # end for

        # end with

        _status("setitem", status)
        return 0

    # end if

    # An array value: an AoS copy (a snapshot, also when it is the target itself), broadcast by NumPy's
    # rule to the selected shape.
    source = _soa_value(value).to_aos() if not isinstance(value, arrdss) else (<arrdss>value).copy()
    vshape = source.shape

    while len(vshape) > positions.ndim and vshape[0] == 1:

        vshape = vshape[1:]

    # end while

    try:

        vpos = np.broadcast_to(np.arange(arrdss_size(&source.arr), dtype=np.int64).reshape(vshape),
                               positions.shape)

    except ValueError:

        raise ValueError(_ndmsg("assign_bcast", tuple(source.shape), tuple(positions.shape)))

    # end try

    flat_val = np.ascontiguousarray(np.ravel(vpos), dtype=np.int64)
    vp = flat_val
    n_pos = pos.shape[0]
    p_pos = &pos[0] if n_pos > 0 else NULL
    p_vp = &vp[0] if n_pos > 0 else NULL

    with nogil:

        for e in range(n_pos):

            status = dssoti_copy_to(&arrdss_data(&source.arr)[p_vp[e]], &arrdss_data(&a.arr)[p_pos[e]])

            if status != OTI_OK:

                break

            # end if

        # end for

    # end with

    _status("setitem", status)
    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _aos_iter(arrdss a):
    """
    Iterate over the first axis of an AoS array (copies; OTI scalars for a 1-D array).

    Parameters
    ----------
    a : arrdss
        Array with ndim >= 1.

    Yields
    ------
    arrdss or dssotinum
        ``a[0], a[1], ...``.
    """

    for i in range(arrdss_shape(&a.arr, 0)):

        yield _aos_getitem(a, i)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------
