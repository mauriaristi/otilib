# Index parsing, operand conversion and binary-operation dispatch for the array classes. Owner: WP8a.
#
# The omat / arro class bodies (WP8b) call these helpers: _indices, _array_binary, _aos_binary,
# _normalize_value, _array_real, _array_get_im, _array_set_im, _array_active_bases, _aos_getitem,
# _aos_setitem, _soa_from_real, _soa_from_matso, _to_soa, _to_aos. The SoA indexing (NumPy rules,
# views) is in dense/ndarray.pxi (Phase 7b).

from cpython.slice cimport PySlice_Unpack, PySlice_AdjustIndices


# ********************************************************************************************************
cdef tuple _indices(object key, uint64_t rows, uint64_t cols):
    """
    Check and normalize two-dimensional element indices.

    Parameters
    ----------
    key : object
        Pair of Python indices.
    rows : int
        Row count.
    cols : int
        Column count.

    Returns
    -------
    tuple
        Nonnegative row and column indices.
    """

    if not isinstance(key, tuple) or len(key) != 2 or any(
        not isinstance(index, int) for index in key
    ):

        raise TypeError("expected (row, column) integer indices")

    # end if

    row, col = key
    row = row + rows if row < 0 else row
    col = col + cols if col < 0 else col

    if not (0 <= row < rows and 0 <= col < cols):

        raise IndexError("matrix index out of bounds")

    # end if

    return row, col

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef omat _soa_from_real(np.ndarray data, ord_t order):
    """
    Build a SoA matrix (no active bases) from a real matrix.

    Parameters
    ----------
    data : numpy.ndarray
        Two-dimensional real matrix.
    order : int
        Truncation order.

    Returns
    -------
    omat
        The matrix.
    """

    cdef np.ndarray[np.float64_t, ndim=2, mode="fortran"] fdata = np.asfortranarray(
        data, dtype=np.float64)
    cdef omat native = omat.__new__(omat)
    cdef coeff_t *p_data = <coeff_t *>fdata.data if fdata.size > 0 else NULL
    cdef uint64_t nr = fdata.shape[0]
    cdef uint64_t nc = fdata.shape[1]
    cdef int status

    with nogil:

        status = oarr_from_real_to(p_data, nr, nc, order, &native.arr)

    # end with

    _soa_ok("from_real", status, &native.arr)
    return native

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef omat _soa_from_matso(matso value):
    """
    Convert a sparse matrix into a dense SoA matrix.

    Parameters
    ----------
    value : matso
        Sparse matrix.

    Returns
    -------
    omat
        Dense matrix over the bases 1..(largest base present).
    """

    cdef omat native = omat.__new__(omat)
    cdef omat result
    cdef tuple shape
    cdef int status

    with nogil:

        status = oarr_from_arrso_to(&value.arr, &native.arr, _dhl)

    # end with

    _soa_ok("from_sparse", status, &native.arr)
    result = native

    # A matso keeps a logical shape over its 2-D C struct (contracts 11.1): (n,) is stored n x 1 and
    # () as 1 x 1; the dense array takes the logical shape.
    shape = tuple(value.shape)

    if len(shape) < 2 and result.shape != shape:

        _soa_relabel(result, shape)

    # end if

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef omat _to_soa(object value):
    """
    Return a SoA matrix holding the values of an AoS or SoA matrix.

    Parameters
    ----------
    value : omat or arro
        Source matrix.

    Returns
    -------
    omat
        The matrix itself when it already is SoA, otherwise a converted copy.
    """

    cdef oarr_t native
    cdef arro src
    cdef int status

    if isinstance(value, omat):

        return value

    # end if

    src = value
    oarr_init_empty(&native)

    with nogil:

        status = arro_to_oarr(&src.arr, &native)

    # end with

    _soa_ok("to_soa", status, &native)
    return omat.wrap(native)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef arro _to_aos(object value):
    """
    Return an AoS matrix holding the values of an AoS or SoA matrix.

    Parameters
    ----------
    value : omat or arro
        Source matrix.

    Returns
    -------
    arro
        The matrix itself when it already is AoS, otherwise a converted copy.
    """

    cdef arro_t native
    cdef omat src
    cdef int status

    if isinstance(value, arro):

        return value

    # end if

    src = value
    native = arro_init()

    with nogil:

        status = arro_from_oarr(&src.arr, &native)

    # end with

    _aos_ok("to_aos", status, &native)
    return arro.wrap(native)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _array_binary(omat left, object other, str op, bint reverse, object out=None):
    """
    Dispatch an elementwise SoA operation by operand type and side.

    When ``out`` is an ``omat``, the C ``_to`` kernel writes straight into it (no temporary, no
    buffer swap; buffer pointer, layout and reservation are preserved when it fits).

    Parameters
    ----------
    left : omat
        Matrix operand.
    other : object
        Other matrix or broadcast scalar.
    op : str
        Addition, subtraction, multiplication, or division.
    reverse : bool
        Whether other appears on the left.
    out : object, optional
        Output holder.

    Returns
    -------
    omat or NotImplemented
        Elementwise result (``out`` itself when it is given).
    """

    cdef omat rhs
    cdef otinum scalar
    cdef omat result
    cdef bint direct = out is not None and isinstance(out, omat)
    cdef tuple rshape
    cdef bint is_num
    cdef int op_id
    cdef coeff_t rval
    cdef int status

    if op == "add":

        op_id = 0

    elif op == "sub":

        op_id = 1

    elif op == "mul":

        op_id = 2

    else:

        op_id = 3

    # end if

    # Checking the builtin types first avoids the slow abstract-class check (numbers.Real).
    is_num = isinstance(other, (float, int))

    if not is_num and _is_real_ndarray(other):

        other = _soa_from_numpy(other, 0)

    # end if

    if isinstance(other, omat):

        # The shapes broadcast (NumPy rules) in C; DN_ERR_SIZE (ValueError) when they cannot.
        rhs = other

        if direct:

            if left.shape == rhs.shape:

                rshape = left.shape

            else:

                try:

                    rshape = np.broadcast_shapes(left.shape, rhs.shape)

                except ValueError:

                    raise ValueError(_ndmsg("operand_bcast", *((rhs.shape, left.shape) if reverse
                                                              else (left.shape, rhs.shape)))) from None

                # end try

            # end if

            result = _soa_out_target(<omat>out, rshape)

        else:

            result = omat.__new__(omat)

        # end if

        with nogil:

            if op_id == 0:

                status = oarr_sum_OO_to(&left.arr, &rhs.arr, &result.arr, _dhl)

            elif op_id == 1:

                if reverse:

                    status = oarr_sub_OO_to(&rhs.arr, &left.arr, &result.arr, _dhl)

                else:

                    status = oarr_sub_OO_to(&left.arr, &rhs.arr, &result.arr, _dhl)

                # end if

            elif op_id == 2:

                status = oarr_mul_OO_to(&left.arr, &rhs.arr, &result.arr, _dhl)

            else:

                if reverse:

                    status = oarr_div_OO_to(&rhs.arr, &left.arr, &result.arr, _dhl)

                else:

                    status = oarr_div_OO_to(&left.arr, &rhs.arr, &result.arr, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, (otinum, sotinum)):

        scalar = other if isinstance(other, otinum) else otinum(other)
        result = _soa_out_target(<omat>out, left.shape) if direct else omat.__new__(omat)

        with nogil:

            if op_id == 0:

                status = oarr_sum_oO_to(&scalar.num, &left.arr, &result.arr, _dhl)

            elif op_id == 1:

                if reverse:

                    status = oarr_sub_oO_to(&scalar.num, &left.arr, &result.arr, _dhl)

                else:

                    status = oarr_sub_Oo_to(&left.arr, &scalar.num, &result.arr, _dhl)

                # end if

            elif op_id == 2:

                status = oarr_mul_oO_to(&scalar.num, &left.arr, &result.arr, _dhl)

            else:

                if reverse:

                    status = oarr_div_oO_to(&scalar.num, &left.arr, &result.arr, _dhl)

                else:

                    status = oarr_div_Oo_to(&left.arr, &scalar.num, &result.arr, _dhl)

                # end if

            # end if

        # end with

    elif is_num or isinstance(other, Real):

        rval = other
        result = _soa_out_target(<omat>out, left.shape) if direct else omat.__new__(omat)

        with nogil:

            if op_id == 0:

                status = oarr_sum_rO_to(rval, &left.arr, &result.arr, _dhl)

            elif op_id == 1:

                if reverse:

                    status = oarr_sub_rO_to(rval, &left.arr, &result.arr, _dhl)

                else:

                    status = oarr_sub_Or_to(&left.arr, rval, &result.arr, _dhl)

                # end if

            elif op_id == 2:

                status = oarr_mul_rO_to(rval, &left.arr, &result.arr, _dhl)

            else:

                if reverse:

                    status = oarr_div_rO_to(rval, &left.arr, &result.arr, _dhl)

                else:

                    status = oarr_div_Or_to(&left.arr, rval, &result.arr, _dhl)

                # end if

            # end if

        # end with

    else:

        return NotImplemented

    # end if

    if status == DN_ERR_SIZE and isinstance(other, omat):

        # The shapes do not broadcast (NumPy's text; the C status carries no shapes).
        if not direct:

            oarr_free(&result.arr)

        # end if

        raise ValueError(_ndmsg("operand_bcast", *((other.shape, left.shape) if reverse
                                                  else (left.shape, other.shape))))

    # end if

    if direct:

        _status(op, status)
        return out

    # end if

    _soa_ok(op, status, &result.arr)
    return _finish(result, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_binary(arro left, object other, str op, bint reverse):
    """
    Dispatch AoS elementwise operations without converting the array to SoA.

    Parameters
    ----------
    left : arro
        Array operand.
    other : object
        Array or broadcast scalar.
    op : str
        Algebraic operation.
    reverse : bool
        Whether the other operand appears on the left.

    Returns
    -------
    arro or NotImplemented
        Elementwise result.
    """

    cdef arro rhs
    cdef otinum scalar
    cdef arro_t result = arro_init()
    cdef tuple shape
    cdef bint is_num
    cdef int op_id
    cdef coeff_t rval
    cdef int status

    if op == "add":

        op_id = 0

    elif op == "sub":

        op_id = 1

    elif op == "mul":

        op_id = 2

    else:

        op_id = 3

    # end if

    # Checking the builtin types first avoids the slow abstract-class check (numbers.Real).
    is_num = isinstance(other, (float, int))

    if not is_num and _is_real_ndarray(other):

        other = _to_aos(_soa_from_numpy(other, 0))

    # end if

    if isinstance(other, arro):

        rhs = other

        # NumPy broadcasting (7c): an operand of another shape is expanded to the common shape (copies
        # of its elements: AoS elements keep their own orders), then the equal-shape C kernel runs.
        if left.shape != rhs.shape:

            try:

                shape = np.broadcast_shapes(tuple(left.shape), tuple(rhs.shape))

            except ValueError:

                shapes = ((tuple(rhs.shape), tuple(left.shape)) if reverse
                          else (tuple(left.shape), tuple(rhs.shape)))
                raise ValueError(_ndmsg("operand_bcast", *shapes)) from None

            # end try

            if tuple(left.shape) != shape:

                left = _aos_gather(left, np.broadcast_to(_aos_grid(left), shape))

            # end if

            if tuple(rhs.shape) != shape:

                rhs = _aos_gather(rhs, np.broadcast_to(_aos_grid(rhs), shape))

            # end if

        # end if

        with nogil:

            if op_id == 0:

                status = arro_sum_OO_to(&left.arr, &rhs.arr, &result, _dhl)

            elif op_id == 1:

                if reverse:

                    status = arro_sub_OO_to(&rhs.arr, &left.arr, &result, _dhl)

                else:

                    status = arro_sub_OO_to(&left.arr, &rhs.arr, &result, _dhl)

                # end if

            elif op_id == 2:

                status = arro_mul_OO_to(&left.arr, &rhs.arr, &result, _dhl)

            else:

                if reverse:

                    status = arro_div_OO_to(&rhs.arr, &left.arr, &result, _dhl)

                else:

                    status = arro_div_OO_to(&left.arr, &rhs.arr, &result, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, (otinum, sotinum)):

        scalar = other if isinstance(other, otinum) else otinum(other)

        with nogil:

            if op_id == 0:

                status = arro_sum_oO_to(&scalar.num, &left.arr, &result, _dhl)

            elif op_id == 1:

                if reverse:

                    status = arro_sub_oO_to(&scalar.num, &left.arr, &result, _dhl)

                else:

                    status = arro_sub_Oo_to(&left.arr, &scalar.num, &result, _dhl)

                # end if

            elif op_id == 2:

                status = arro_mul_oO_to(&scalar.num, &left.arr, &result, _dhl)

            else:

                if reverse:

                    status = arro_div_oO_to(&scalar.num, &left.arr, &result, _dhl)

                else:

                    status = arro_div_Oo_to(&left.arr, &scalar.num, &result, _dhl)

                # end if

            # end if

        # end with

    elif is_num or isinstance(other, Real):

        rval = other

        with nogil:

            if op_id == 0:

                status = arro_sum_rO_to(rval, &left.arr, &result, _dhl)

            elif op_id == 1:

                if reverse:

                    status = arro_sub_rO_to(rval, &left.arr, &result, _dhl)

                else:

                    status = arro_sub_Or_to(&left.arr, rval, &result, _dhl)

                # end if

            elif op_id == 2:

                status = arro_mul_rO_to(rval, &left.arr, &result, _dhl)

            else:

                if reverse:

                    status = arro_div_rO_to(rval, &left.arr, &result, _dhl)

                else:

                    status = arro_div_Or_to(&left.arr, rval, &result, _dhl)

                # end if

            # end if

        # end with

    else:

        return NotImplemented

    # end if

    _aos_ok(op, status, &result)
    return arro.wrap(result)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _normalize_value(object value, uint64_t nr, uint64_t nc, bint soa):
    """
    Bring a value assigned to a matrix slice to a real, an otinum or an array of the matrix layout.

    Parameters
    ----------
    value : object
        Real, sparse or dense scalar, sparse or dense array, or real NumPy array.
    nr : int
        Rows of the target slice.
    nc : int
        Columns of the target slice.
    soa : bool
        Whether the target is a SoA array (otherwise AoS).

    Returns
    -------
    float or otinum or omat or arro
        Value ready for assignment.
    """

    cdef object data

    if isinstance(value, Real) or isinstance(value, otinum):

        return value

    # end if

    if isinstance(value, sotinum):

        return otinum(value)

    # end if

    if isinstance(value, matso):

        value = _soa_from_matso(value)

    elif isinstance(value, np.ndarray):

        data = np.asarray(value, dtype=np.float64)

        if data.ndim == 0:

            return float(data)

        # end if

        if data.ndim == 1 and data.size == nr * nc:

            data = data.reshape(nr, nc)

        # end if

        if data.ndim != 2:

            raise ValueError("a real array must be one- or two-dimensional")

        # end if

        value = _soa_from_real(data, 0)

    # end if

    if soa and isinstance(value, arro):

        return _to_soa(value)

    # end if

    if not soa and isinstance(value, omat):

        return _to_aos(value)

    # end if

    if isinstance(value, (omat, arro)):

        return value

    # end if

    raise TypeError("expected a real, a scalar or an array of OTI numbers")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _array_real(object a):
    """
    The real parts of an array: a read-only NumPy view for SoA (contracts 11.11), a copy for AoS.

    Parameters
    ----------
    a : omat or arro
        Source array.

    Returns
    -------
    numpy.ndarray
        Real coefficients, of the array's shape.
    """

    cdef arro aos

    if isinstance(a, omat):

        return _soa_export(<omat>a, 0, False)

    # end if

    # AoS: a read-only strided view of the `re` fields (contracts 11.4; the store is pinned while it
    # lives, and it is never a writable export, critic W3 finding 5).
    aos = a
    return nd_to_numpy(arro_elems(&aos.arr), 0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int64_t _soa_block_of(omat a, tuple pair):
    """
    Block index of a direction in a SoA array's layout, or -1 when the direction is outside it (a
    base above nact, or an order above the truncation order).

    Parameters
    ----------
    a : omat
        Array.
    pair : tuple
        (global index, order) of the direction.

    Returns
    -------
    int
        Block index, or -1.
    """

    cdef uint64_t index = pair[0]
    cdef ord_t order = pair[1]

    if order > oarr_trc_order(&a.arr):

        return -1

    # end if

    if order > 0 and index >= <uint64_t>comb(oarr_nact(&a.arr) + order - 1, order):

        return -1

    # end if

    return oarr_block_index(oarr_nact(&a.arr), order, index)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _array_get_im(object a, object direction, bint deriv):
    """
    Read one direction of every element of an array as a NumPy array (always a copy, 11.4).

    Parameters
    ----------
    a : omat or arro
        Source array.
    direction : int or list or tuple
        Direction in any pyoti.sparse format, or a rawdir.
    deriv : bool
        Multiply by the derivative factor of the direction.

    Returns
    -------
    numpy.ndarray
        Array of the array's shape; zeros for a direction outside the active bases.
    """

    cdef tuple pair = _direction(direction)
    cdef np.ndarray[np.float64_t, ndim=2] result
    cdef np.ndarray values
    cdef uint64_t i, j
    cdef int64_t block
    cdef arro aos
    cdef double factor = _deriv_factor(pair[0], pair[1]) if deriv else 1.0

    if isinstance(a, omat):

        block = _soa_block_of(<omat>a, pair)

        if block < 0:

            return np.zeros(a.shape, dtype=np.float64)

        # end if

        values = np.array(_soa_export(<omat>a, block, False), dtype=np.float64, order="C")

        if deriv:

            values *= factor

        # end if

        return values

    # end if

    aos = a
    result = np.empty((arro_nrows(&aos.arr), arro_ncols(&aos.arr)), dtype=np.float64)
    cdef imdir_t idx = pair[0]
    cdef ord_t d_ord = pair[1]
    cdef uint64_t nr = arro_nrows(&aos.arr)
    cdef uint64_t nc = arro_ncols(&aos.arr)
    cdef coeff_t *p_res = <coeff_t *>result.data

    with nogil:

        for i in range(nr):

            for j in range(nc):

                p_res[i * nc + j] = oti_get_item(idx, d_ord, &arro_data(&aos.arr)[j + i * nc]) * factor

            # end for

        # end for

    # end with

    return result.reshape(aos.shape)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _array_set_im(object a, object value, object direction, bint deriv) except *:
    """
    Set one direction of every element of an array from a real value or array.

    Parameters
    ----------
    a : omat or arro
        Target array; a SoA root nobody shares grows its truncation order and its active bases to
        hold the direction (contracts 11.6 G1); a view or a root with live views or exports must
        already hold it (BufferError).
    value : float or array_like
        Real scalar, or real values broadcasting to the array's shape (an OTI array gives its real
        part).
    direction : int or list or tuple
        Direction in any pyoti.sparse format, or a rawdir.
    deriv : bool
        Treat ``value`` as derivatives instead of coefficients.
    """

    cdef tuple pair = _direction(direction)
    cdef omat soa
    cdef arro aos
    cdef np.ndarray[np.float64_t, ndim=2] data
    cdef np.ndarray values
    cdef uint64_t i, j, rows, cols
    cdef bases_t need
    cdef double factor = _deriv_factor(pair[0], pair[1]) if deriv else 1.0

    if isinstance(value, (omat, arro)):

        value = value.real

    # end if

    if isinstance(a, omat):

        soa = a

        if not soa.FLAGS & 1:

            raise ValueError("this array is a view of another object and cannot be modified")

        # end if

        values = np.broadcast_to(np.asarray(value, dtype=np.float64) / factor, soa.shape)

        if pair[1] > 0:

            need = _unrank(pair[0], pair[1])[-1]
            _status("set_im", oarr_grow_layout(&soa.arr, max(need, oarr_nact(&soa.arr)),
                                               max(pair[1], oarr_trc_order(&soa.arr))))

        # end if

        # The internal writable path (11.11); the setter raises act itself.
        _block_writeable(soa, _soa_block_of(soa, pair))[...] = values

        if pair[1] > 0:

            oarr_raise_act(&soa.arr, pair[1])

        # end if

        return

    # end if

    rows, cols = arro_nrows(&(<arro>a).arr), arro_ncols(&(<arro>a).arr)
    data = np.ascontiguousarray(np.broadcast_to(np.asarray(value, dtype=np.float64) / factor,
                                                a.shape).reshape((rows, cols)))
    aos = a
    cdef imdir_t idx = pair[0]
    cdef ord_t d_ord = pair[1]
    cdef coeff_t *p_data = <coeff_t *>data.data
    cdef int status = DN_OK

    with nogil:

        for i in range(rows):

            for j in range(cols):

                status = oti_set_item(p_data[i * cols + j], idx, d_ord,
                                      &arro_data(&aos.arr)[j + i * cols])

                if status != DN_OK:

                    break

                # end if

            # end for

            if status != DN_OK:

                break

            # end if

        # end for

    # end with

    _status("set_im", status)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef list _array_active_bases(object a):
    """
    List the active bases of an array (the largest count over the elements for AoS).

    Parameters
    ----------
    a : omat or arro
        Source array.

    Returns
    -------
    list of int
        The labels ``[1, ..., nact]``.
    """

    cdef arro aos
    cdef uint64_t index
    cdef bases_t top

    if isinstance(a, omat):

        return list(range(1, oarr_nact(&(<omat>a).arr) + 1))

    # end if

    aos = a
    top = 0

    for index in range(arro_size(&aos.arr)):

        if arro_data(&aos.arr)[index].nact > top:

            top = arro_data(&aos.arr)[index].nact

        # end if

    # end for

    return list(range(1, top + 1))

# end function
# --------------------------------------------------------------------------------------------------------
