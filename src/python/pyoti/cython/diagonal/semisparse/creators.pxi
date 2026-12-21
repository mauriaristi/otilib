# Creators: e, zero, one, number, zeros, ones, eye, array.
#
# Calls follow pyoti.sparse; shapes follow NumPy (rule C1, 7b): an int or a 1-tuple gives a 1-D array,
# 1-D data a 1-D array, a scalar or () a 0-D array (ndim <= 2 until Phase 8). ``zeros(bases=)``
# reserves the labels (the view-stable layout) and ``nbases=K`` is capacity only: room for K labels is
# allocated but no label is reserved (decision A1). Scalar creators accept nbases and ignore it. A
# positive nip builds a Gauss-point type through the hooks _fe_zeros / _fe_scalar
# (diagonal/gauss/base.pxi), whose shapes keep the 1.x matrix rule (11.8).


# ********************************************************************************************************
cdef object _reserve_creation(object result, object nbases, object bases):
    """
    Apply the ``bases=`` labels and the ``nbases=`` capacity of an array creator.

    Parameters
    ----------
    result : oarrdss
        Freshly created array (no view can exist yet).
    nbases : int
        Base capacity to allocate (no label is reserved).
    bases : iterable of int
        Labels to add to the active set.

    Returns
    -------
    oarrdss
        ``result``.
    """

    cdef oarrdss soa = result
    cdef list active = _bases(bases)
    cdef np.ndarray[np.uint16_t, ndim=1] labels
    cdef bases_t *lbl_ptr
    cdef bases_t nlbl
    cdef int status
    cdef bases_t cap_b
    cdef uint64_t nr, nc
    cdef ord_t trc

    if active:

        labels = np.asarray(active, dtype=np.uint16)
        _check_alloc((1 + <uint64_t>len(set(active).union(soa.active_bases))
                      * <uint64_t>oarrdss_trc_order(&soa.arr)) * oarrdss_size(&soa.arr) * 8)
        lbl_ptr = <bases_t *>labels.data
        nlbl = <bases_t>len(active)

        with nogil:

            status = oarrdss_add_bases(lbl_ptr, nlbl, &soa.arr)

        # end with

        _status("add_bases", status)

    # end if

    if nbases > oarrdss_cap_bases(&soa.arr):

        if nbases > 65535:

            raise ValueError("nbases must be at most 65535")

        # end if

        _check_alloc((1 + <uint64_t>nbases * <uint64_t>oarrdss_trc_order(&soa.arr))
                     * oarrdss_size(&soa.arr) * 8)
        cap_b = <bases_t>nbases
        nr = oarrdss_nrows(&soa.arr)
        nc = oarrdss_ncols(&soa.arr)
        trc = oarrdss_trc_order(&soa.arr)

        with nogil:

            status = oarrdss_reserve(&soa.arr, cap_b, nr, nc, trc)

        # end with

        _status("reserve", status)

    # end if

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _check_creation(object nbases, object order, object nip) except *:
    """
    Validate the common arguments of the creators.

    Parameters
    ----------
    nbases : int
        Capacity hint of the sparse API; must be nonnegative.
    order : int
        Truncation order, 0 to 150 (_MAXORDER_OTI).
    nip : int
        Number of integration points, nonnegative.
    """

    if nbases < 0 or nip < 0:

        raise ValueError("nbases and nip must be nonnegative")

    # end if

    if order < 0 or order > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def e(hum_dir, nbases=0, order=0, nip=0):
    """
    Create a diagonal number with value 1 along an imaginary direction.

    Same call as ``pyoti.sparse.e`` and the static modules' ``e``. The active set is the distinct
    bases of the direction, and the truncation order is the larger of ``order`` and the order of
    the direction, so the coefficient is never dropped.

    Parameters
    ----------
    hum_dir : int or list or tuple
        Direction in any format ``pyoti.sparse`` accepts (a base label, a list of bases, exponent
        pairs such as ``[[1, 2]]``), or a ``rawdir(index, order)``.
    nbases : int
        Accepted for compatibility with ``pyoti.sparse.e``; diagonal numbers grow their active
        set on demand, so it has no effect.
    order : int
        Minimum truncation order.
    nip : int
        Number of integration points. With ``nip > 0`` the Gauss-point scalar is built by the
        ``_fe_scalar`` hook.

    Returns
    -------
    dssotinum
        The imaginary unit along ``hum_dir``.

    Examples
    --------
    >>> x = e([1, 2], order=3)
    >>> x.get_im([1, 2]), x.order, x.active_bases
    (1.0, 3, (1, 2))
    """

    cdef tuple pair
    cdef dssotinum_t raw_unit
    cdef dssotinum unit
    cdef imdir_t d_idx
    cdef ord_t d_ord, d_trc
    cdef bases_t pure_base = 0
    cdef int status

    _check_creation(nbases, order, nip)
    pair = _direction(hum_dir)
    d_idx = <imdir_t>pair[0]
    d_ord = <ord_t>pair[1]
    d_trc = <ord_t>order

    if d_ord > 0 and dssoti_global_to_pure_base(d_idx, d_ord, &pure_base) != 1:

        raise ValueError("diagonal OTI does not support mixed imaginary directions")

    # end if

    raw_unit = dssoti_init()

    with nogil:

        status = dssoti_e_to(d_idx, d_ord, d_trc, &raw_unit)

    # end with

    _dss_ok("e", status, &raw_unit)
    unit = dssotinum.wrap(raw_unit)

    if nip != 0:

        return _fe_scalar(unit, [], unit.num.trc_order, nip)

    # end if

    return unit

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def number(num, nbases=0, order=0, nip=0):
    """
    Create a scalar with real value ``num`` and no imaginary coefficients.

    Parameters
    ----------
    num : float
        Real value.
    nbases : int
        Capacity hint of the sparse API; no effect here.
    order : int
        Truncation order.
    nip : int
        Number of integration points; a positive value builds a Gauss-point scalar.

    Returns
    -------
    dssotinum
        The scalar.
    """

    _check_creation(nbases, order, nip)

    if nip != 0:

        return _fe_scalar(float(num), [], order, nip)

    # end if

    return dssotinum(float(num), order=order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def zero(nbases=0, order=0, nip=0):
    """
    Create a scalar with value 0.

    Parameters
    ----------
    nbases : int
        Capacity hint of the sparse API; no effect here.
    order : int
        Truncation order.
    nip : int
        Number of integration points; a positive value builds a Gauss-point scalar.

    Returns
    -------
    dssotinum
        Zero.
    """

    return number(0.0, nbases, order, nip)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def one(nbases=0, order=0, nip=0):
    """
    Create a scalar with value 1.

    Parameters
    ----------
    nbases : int
        Capacity hint of the sparse API; no effect here.
    order : int
        Truncation order.
    nip : int
        Number of integration points; a positive value builds a Gauss-point scalar.

    Returns
    -------
    dssotinum
        One.
    """

    return number(1.0, nbases, order, nip)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def zeros(shape_in, nbases=0, order=0, nip=0, bases=(), layout="F"):
    """
    Create a zero SoA array, optionally over a given active basis set.

    The argument order matches ``pyoti.sparse.zeros``; ``bases`` and ``layout`` are diagonal
    extras.

    Parameters
    ----------
    shape_in : int or tuple of int
        NumPy shape (0 to 31 dimensions). With ``nip > 0``, matrix shape of a Gauss array.
    nbases : int
        Base capacity (no label is reserved; use ``bases`` for that).
    order : int
        Truncation order.
    nip : int
        Number of integration points; a positive value builds a Gauss-point array.
    bases : iterable of int
        Strictly increasing global basis labels of the initial active set (reserved).
    layout : str
        ``'F'`` (default) or ``'C'``: memory order inside each coefficient block.

    Returns
    -------
    oarrdss
        Zero array.
    """

    cdef tuple dims
    cdef int32_t lay
    cdef oarrdss result
    cdef bases_t stack_lbl[64]
    cdef bases_t *lbl_ptr
    cdef bases_t nlbl
    cdef int nlbl_i
    cdef list active
    cdef np.ndarray[np.uint16_t, ndim=1] labels

    # Fast path: the common (rows, columns) call without a basis set.
    if nip == 0 and nbases == 0 and layout == "F" and type(shape_in) is tuple and (
        type(bases) is tuple and len(<tuple>bases) == 0
    ):

        dims = <tuple>shape_in

        if len(dims) == 2 and type(dims[0]) is int and type(dims[1]) is int and (
            dims[0] >= 0 and dims[1] >= 0 and 0 <= order <= _MAXORDER_OTI
        ):

            return _soa_zeros_nd(dims, NULL, 0, order, ND_LAYOUT_F)

        # end if

    # end if

    _check_creation(nbases, order, nip)

    if nip != 0:

        return _fe_zeros(_process_shape(shape_in), list(bases), order, nip)

    # end if

    lay = _layout_of(layout)
    dims = _shape_of(shape_in)
    nlbl_i = _bases_to_buf(bases, stack_lbl, 64)

    if nlbl_i >= 0:

        lbl_ptr = stack_lbl if nlbl_i > 0 else NULL
        nlbl = <bases_t>nlbl_i
        result = _soa_zeros_nd(dims, lbl_ptr, nlbl, <ord_t>order, lay)

    else:

        active = _bases(bases)
        labels = np.asarray(active, dtype=np.uint16)
        lbl_ptr = <bases_t *>labels.data if active else NULL
        nlbl = <bases_t>len(active)
        result = _soa_zeros_nd(dims, lbl_ptr, nlbl, <ord_t>order, lay)

    # end if

    if nbases > oarrdss_cap_bases(&result.arr):

        return _reserve_creation(result, nbases, ())

    # end if

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def ones(shape_in, nbases=0, order=0, nip=0, layout="F"):
    """
    Create a SoA array whose elements are all 1.

    Parameters
    ----------
    shape_in : int or tuple of int
        Shape as in ``zeros`` (NumPy's rule; Gauss arrays keep the 1.x rule).
    nbases : int
        Base capacity (no label is reserved).
    order : int
        Truncation order.
    nip : int
        Number of integration points; a positive value builds a Gauss-point array.
    layout : str
        ``'F'`` (default) or ``'C'``.

    Returns
    -------
    oarrdss
        Array of ones.
    """

    cdef tuple dims
    cdef object result
    cdef uint64_t i, j
    cdef int32_t lay

    _check_creation(nbases, order, nip)

    if nip != 0:

        dims = _process_shape(shape_in)

        result = _fe_zeros(dims, [], order, nip)

        for i in range(dims[0]):

            for j in range(dims[1]):

                result[i, j] = 1.0

            # end for

        # end for

        return result

    # end if

    lay = _layout_of(layout)
    dims = _shape_of(shape_in)
    result = _soa_zeros_nd(dims, NULL, 0, order, lay)
    if oarrdss_size(&(<oarrdss>result).arr) > 0:
        _block_writeable(result, 0, 0)[...] = 1.0
    return _reserve_creation(result, nbases, ())

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def eye(size, nbases=0, order=0, nip=0, layout="F", bases=()):
    """
    Create an identity matrix of shape (size, size).

    Parameters
    ----------
    size : int
        Dimension.
    nbases : int
        Base capacity (no label is reserved).
    order : int
        Truncation order.
    nip : int
        Number of integration points; a positive value builds a Gauss-point array.
    layout : str
        ``'F'`` (default) or ``'C'``.
    bases : iterable of int
        Strictly increasing global basis labels of the initial active set (reserved).

    Returns
    -------
    oarrdss
        Identity matrix.
    """

    cdef object result
    cdef uint64_t i
    cdef int32_t lay

    _check_creation(nbases, order, nip)

    if size < 0:

        raise ValueError("size must be nonnegative")

    # end if

    if nip != 0:

        result = _fe_zeros((size, size), list(bases), order, nip)

        for i in range(size):

            result[i, i] = 1.0

        # end for

        return result

    # end if

    lay = _layout_of(layout)
    result = _soa_zeros_nd((size, size), NULL, 0, order, lay)
    if size > 0:
        np.fill_diagonal(_block_writeable(result, 0, 0), 1.0)
    return _reserve_creation(result, nbases, bases)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def empty(shape_in, nbases=0, order=0, bases=(), layout="F"):
    """
    Create an uninitialized (zero-filled) diagonal SoA array of any shape.
    """

    return zeros(shape_in, nbases=nbases, order=order, nip=0, bases=bases, layout=layout)


def full(shape_in, fill_value, nbases=0, order=0, bases=(), layout="F"):
    """
    Create a diagonal SoA array filled with ``fill_value``.
    """

    cdef oarrdss result = zeros(shape_in, nbases=nbases, order=order, nip=0, bases=bases,
                               layout=layout)
    result[...] = fill_value
    return result


def array(arr, nbases=0, order=0, nip=0, layout="F"):
    """
    Create a SoA array from a scalar, a (nested) list or a NumPy array of reals and OTI scalars.

    Shapes follow NumPy (contracts 11.2 C1): a scalar gives a 0-D array, 1-D input a 1-D array,
    nested lists their nesting depth (0 to 31). ``array(x)`` alone never builds a Gauss array.
    With ``nip > 0`` a Gauss array is built (a 3-D input has shape ``(nip, nrows, ncols)``, with
    the first axis carrying the integration points; ``nip`` must equal ``shape[0]``).
    """

    cdef np.ndarray values, reals
    cdef object result, dims
    cdef oarrdss_t native
    cdef dssotinum s_res
    cdef int32_t lay = _layout_of(layout)
    cdef ord_t top = order
    cdef oarrdss out
    cdef uint64_t i, j, k
    cdef int status

    _check_creation(nbases, order, nip)

    if nip == 0:

        if nbases >= 0 and 0 <= order <= _MAXORDER_OTI and lay == ND_LAYOUT_F:

            result = _array_from_lists(arr, order)

            if result is not None:

                return _reserve_creation(result, nbases, ())

            # end if

        # end if

        if isinstance(arr, oarrdss):

            out = (<oarrdss>arr).copy()

        elif isinstance(arr, arrdss):

            return (<arrdss>arr).copy()

        elif isinstance(arr, matso):

            out = oarrdss.from_sparse(arr)

        elif isinstance(arr, (dssotinum, sotinum)):

            oarrdss_init_empty(&native)
            s_res = arr if isinstance(arr, dssotinum) else dssotinum(arr)

            with nogil:

                status = oarrdss_from_dssoti_to(&s_res.num, &native)

            # end with

            _soa_ok("array", status, &native)
            out = oarrdss.wrap(native)

        else:

            try:

                reals = np.asarray(arr, dtype=np.float64)

            except (TypeError, ValueError):

                reals = None

            # end try

            if reals is not None:

                out = _soa_from_numpy(reals, order, lay)

            else:

                values = np.array(arr, dtype=object)

                for item in values.flat:

                    if isinstance(item, dssotinum) and (<dssotinum>item).num.trc_order > top:

                        top = (<dssotinum>item).num.trc_order

                    elif not isinstance(item, (Real, dssotinum, sotinum)):

                        raise TypeError("array: elements must be reals or OTI scalars, not {}".format(
                            type(item).__name__))

                    # end if

                # end for

                out = _soa_zeros_nd(tuple(np.shape(values)), NULL, 0, top, lay)

                for index in np.ndindex(np.shape(values)):

                    out[index] = values[index]

                # end for

            # end if

        # end if

        if order > oarrdss_trc_order(&out.arr):

            _raise_soa_order(out, order)

        # end if

        return _reserve_creation(out, nbases, ())

    # end if

    # Gauss arrays (Rule C2): first axis carries integration points for 3-D input.
    values = np.array(arr, dtype=object)

    if values.ndim == 0:

        dims = (1, 1)
        values = values.reshape(1, 1)

    elif values.ndim == 1:

        dims = (values.shape[0], 1)
        values = values.reshape(values.shape[0], 1)

    elif values.ndim == 2:

        dims = (values.shape[0], values.shape[1])

    elif values.ndim == 3:

        if nip != values.shape[0]:

            raise ValueError(_ndmsg("array_nip", nip, values.shape[0]))

        # end if

        dims = (values.shape[1], values.shape[2])

    else:

        raise ValueError("Error: Can not create an array of such dimensions.")

    # end if

    result = _fe_zeros(dims, [], order, nip)

    for i in range(dims[0]):

        for j in range(dims[1]):

            if values.ndim == 3:

                for k in range(nip):

                    result.set_ijk(values[k, i, j], i, j, k)

                # end for

            else:

                result[i, j] = values[i, j]

            # end if

        # end for

    # end for

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _array_from_lists(object arr, ord_t order):
    """
    Build a SoA matrix straight from a (nested) list of reals and OTI scalars.

    Parameters
    ----------
    arr : list or tuple
        A list of numbers (a 1-D array) or a list of equally long lists of numbers (a matrix).
    order : int
        Minimum truncation order.

    Returns
    -------
    oarrdss or None
        The matrix, or None when the input is not such a list (the general path then handles it).
    """

    cdef Py_ssize_t nr, nc, i, j
    cdef bint nested
    cdef ord_t top = order
    cdef object row, item
    cdef type kind
    cdef oarrdss result
    cdef dssotinum scalar
    cdef object rows
    cdef int status

    if not isinstance(arr, (list, tuple)) or len(arr) == 0:

        return None

    # end if

    nr = len(arr)
    nested = isinstance(arr[0], (list, tuple))
    nc = len(arr[0]) if nested else 1

    if nc == 0:

        return None

    # end if

    rows = arr

    for i in range(nr):

        row = rows[i]

        if nested:

            if not isinstance(row, (list, tuple)) or len(row) != nc:

                return None

            # end if

        # end if

        for j in range(nc):

            item = row[j] if nested else row
            kind = type(item)

            if kind is float or kind is int:

                continue

            # end if

            if kind is dssotinum:

                if (<dssotinum>item).num.trc_order > top:

                    top = (<dssotinum>item).num.trc_order

                # end if

            elif isinstance(item, Real):

                continue

            else:

                return None

            # end if

        # end for

    # end for

    result = oarrdss.wrap(oarrdss_zeros(NULL, 0, nr, nc, top))

    for i in range(nr):

        row = rows[i]

        for j in range(nc):

            item = row[j] if nested else row

            if type(item) is dssotinum:

                scalar = item
                status = oarrdss_set_item(&scalar.num, i, j, &result.arr)
                _status("array", status)

            else:

                oarrdss_data(&result.arr)[i + j * nr] = item

            # end if

        # end for

    # end for

    return result if nested else _nd(result, 1)

# end function
# --------------------------------------------------------------------------------------------------------
