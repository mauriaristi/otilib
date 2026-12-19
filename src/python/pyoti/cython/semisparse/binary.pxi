# Indexing, assignment and binary-operation dispatch for the array classes (NumPy rules, 7b).
#
# Keys follow NumPy on the logical shape (shape.pxi, pyoti.real.key2d); results of slices are new
# arrays (copies until Phase 8). Assignment broadcasts the value as NumPy does (rule S1, plans of
# pyoti.real.assign_plan): 0 equal shapes, 1 a single element, 2 a row repeated down a 2-D target, 3 a
# column repeated across it. Elementwise operations take equal shapes or a single-element operand.

from libc.string cimport memcmp


# ********************************************************************************************************
cdef object _set_shape(object value, tuple shape):
    """
    Give an array of the right size a logical shape (vectors switch between n x 1 and 1 x n freely).

    Parameters
    ----------
    value : oarrss or arrss
        Freshly built array with ``prod(shape)`` elements.
    shape : tuple
        Logical shape, ndim <= 2.

    Returns
    -------
    oarrss or arrss
        ``value``.
    """

    cdef oarrss soa
    cdef arrss aos

    if len(shape) < 2:

        return _nd(value, len(shape))

    # end if

    if isinstance(value, oarrss):

        soa = value
        oarrss_set_matrix_shape(&soa.arr, shape[0], shape[1])
        soa._ndim = 2

    else:

        aos = value
        aos.arr.nrows = shape[0]
        aos.arr.ncols = shape[1]
        aos._ndim = 2

    # end if

    return value

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _array_binary(oarrss left, object other, str op, bint reverse, object out=None):
    """
    Dispatch an elementwise SoA operation by operand type and side.

    Arrays must have equal logical shapes, or one of them a single element (11.2: broadcasting
    between other shapes is supported by pyoti.dense only).

    Parameters
    ----------
    left : oarrss
        Array operand.
    other : object
        Other array or broadcast scalar.
    op : str
        Addition, subtraction, multiplication, or division.
    reverse : bool
        Whether other appears on the left.
    out : oarrss, optional
        Output holder; written directly in place when compatible.

    Returns
    -------
    oarrss or NotImplemented
        Elementwise result, or ``out`` itself.
    """

    cdef oarrss rhs
    cdef tuple shape
    cdef ssotinum_t elem
    cdef int status

    if isinstance(other, oarrss):

        rhs = other

        if rhs._ndim != left._ndim or oarrss_nrows(&rhs.arr) != oarrss_nrows(&left.arr) or (
                oarrss_ncols(&rhs.arr) != oarrss_ncols(&left.arr)):

            shape = _broadcast_shape(left.shape, rhs.shape)

            if oarrss_size(&rhs.arr) == 1:

                elem = ssoti_init()
                status = oarrss_get_item_to(0, 0, &rhs.arr, &elem)
                _ss_ok(op, status, &elem)
                return _finish(_set_shape(_soa_elementwise(
                    left, ssotinum.wrap(elem), op, reverse), shape), out)

            # end if

            elem = ssoti_init()
            status = oarrss_get_item_to(0, 0, &left.arr, &elem)
            _ss_ok(op, status, &elem)
            return _finish(_set_shape(_soa_elementwise(
                rhs, ssotinum.wrap(elem), op, not reverse), shape), out)

        # end if

    # end if

    return _soa_elementwise(left, other, op, reverse, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_binary(arrss left, object other, str op, bint reverse):
    """
    Dispatch AoS elementwise operations without converting the array to SoA.

    Shapes follow the rule of ``_array_binary``.

    Parameters
    ----------
    left : arrss
        Array operand.
    other : object
        Array or broadcast scalar.
    op : str
        Algebraic operation.
    reverse : bool
        Whether the other operand appears on the left.

    Returns
    -------
    arrss or NotImplemented
        Elementwise result.
    """

    cdef arrss rhs
    cdef tuple shape

    if isinstance(other, arrss):

        rhs = other

        if rhs._ndim != left._ndim or rhs.arr.nrows != left.arr.nrows or (
                rhs.arr.ncols != left.arr.ncols):

            shape = _broadcast_shape(left.shape, rhs.shape)

            if rhs.arr.size == 1:

                return _set_shape(_aos_elementwise(
                    left, ssotinum.wrap(ssoti_copy(&rhs.arr.p_data[0])), op, reverse), shape)

            # end if

            return _set_shape(_aos_elementwise(
                rhs, ssotinum.wrap(ssoti_copy(&left.arr.p_data[0])), op, not reverse), shape)

        # end if

    # end if

    return _aos_elementwise(left, other, op, reverse)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _soa_elementwise(oarrss left, object other, str op, bint reverse, object out=None):
    """
    Run an elementwise SoA operation on operands of equal shapes, or an array and a scalar.

    Parameters
    ----------
    left : oarrss
        Matrix operand.
    other : object
        Other matrix or broadcast scalar.
    op : str
        Addition, subtraction, multiplication, or division.
    reverse : bool
        Whether other appears on the left.
    out : oarrss, optional
        Output holder; written directly in place when compatible.

    Returns
    -------
    oarrss or NotImplemented
        Elementwise result, or ``out`` itself.
    """

    cdef oarrss rhs, soa_out
    cdef ssotinum scalar
    cdef oarrss_t result
    cdef oarrss_t *dst
    cdef bint direct = False
    cdef double rval
    cdef int status = 0
    cdef int op_code

    if op == "add":

        op_code = 0

    elif op == "sub":

        op_code = 1

    elif op == "mul":

        op_code = 2

    else:

        op_code = 3

    # end if

    oarrss_init_empty(&result)

    if isinstance(other, oarrss):

        rhs = other

        if out is not None and _soa_direct_ok(out, left.shape, &left.arr, &rhs.arr):

            soa_out = <oarrss>out
            dst = &soa_out.arr
            direct = True

        else:

            dst = &result

        # end if

        with nogil:

            if op_code == 0:

                status = oarrss_sum_OO_to(&left.arr, &rhs.arr, dst, _dhl)

            elif op_code == 1:

                if reverse:

                    status = oarrss_sub_OO_to(&rhs.arr, &left.arr, dst, _dhl)

                else:

                    status = oarrss_sub_OO_to(&left.arr, &rhs.arr, dst, _dhl)

                # end if

            elif op_code == 2:

                status = oarrss_mul_OO_to(&left.arr, &rhs.arr, dst, _dhl)

            else:

                if reverse:

                    status = oarrss_div_OO_to(&rhs.arr, &left.arr, dst, _dhl)

                else:

                    status = oarrss_div_OO_to(&left.arr, &rhs.arr, dst, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, (ssotinum, sotinum)):

        scalar = other if isinstance(other, ssotinum) else ssotinum(other)

        if scalar.num.nbases == 0 and scalar.num.trc_order == 0:

            scalar = ssotinum(scalar.num.re, order=left.order)

        # end if

        if out is not None and _soa_direct_ok(out, left.shape, &left.arr, NULL) and (
            not _new_labels(oarrss_bases(&left.arr), oarrss_nbases(&left.arr),
                            scalar.num.p_bases, scalar.num.nbases)
            or oarrss_nbases(&(<oarrss>out).arr) == 0
        ):

            soa_out = <oarrss>out
            dst = &soa_out.arr
            direct = True

        else:

            dst = &result

        # end if

        with nogil:

            if op_code == 0:

                status = oarrss_sum_oO_to(&scalar.num, &left.arr, dst, _dhl)

            elif op_code == 1:

                if reverse:

                    status = oarrss_sub_oO_to(&scalar.num, &left.arr, dst, _dhl)

                else:

                    status = oarrss_sub_Oo_to(&left.arr, &scalar.num, dst, _dhl)

                # end if

            elif op_code == 2:

                status = oarrss_mul_oO_to(&scalar.num, &left.arr, dst, _dhl)

            else:

                if reverse:

                    status = oarrss_div_oO_to(&scalar.num, &left.arr, dst, _dhl)

                else:

                    status = oarrss_div_Oo_to(&left.arr, &scalar.num, dst, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, Real):

        rval = float(other)

        if out is not None and _soa_direct_ok(out, left.shape, &left.arr, NULL):

            soa_out = <oarrss>out
            dst = &soa_out.arr
            direct = True

        else:

            dst = &result

        # end if

        with nogil:

            if op_code == 0:

                status = oarrss_sum_rO_to(rval, &left.arr, dst, _dhl)

            elif op_code == 1:

                if reverse:

                    status = oarrss_sub_rO_to(rval, &left.arr, dst, _dhl)

                else:

                    status = oarrss_sub_Or_to(&left.arr, rval, dst, _dhl)

                # end if

            elif op_code == 2:

                status = oarrss_mul_rO_to(rval, &left.arr, dst, _dhl)

            else:

                if reverse:

                    status = oarrss_div_rO_to(rval, &left.arr, dst, _dhl)

                else:

                    status = oarrss_div_Or_to(&left.arr, rval, dst, _dhl)

                # end if

            # end if

        # end with

    else:

        return NotImplemented

    # end if

    if direct:

        _status(op, status)
        return out

    # end if

    _soa_ok(op, status, &result)
    return _finish(_nd(oarrss.wrap(result), left._ndim), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_elementwise(arrss left, object other, str op, bint reverse):
    """
    Run an elementwise AoS operation on operands of equal shapes, or an array and a scalar.

    Parameters
    ----------
    left : arrss
        Array operand.
    other : object
        Array or broadcast scalar.
    op : str
        Algebraic operation.
    reverse : bool
        Whether the other operand appears on the left.

    Returns
    -------
    arrss or NotImplemented
        Elementwise result.
    """

    cdef arrss rhs
    cdef ssotinum scalar
    cdef arrss_t result = arrss_init()
    cdef double rval
    cdef int status = 0
    cdef int op_code

    if op == "add":

        op_code = 0

    elif op == "sub":

        op_code = 1

    elif op == "mul":

        op_code = 2

    else:

        op_code = 3

    # end if

    if isinstance(other, arrss):

        rhs = other

        with nogil:

            if op_code == 0:

                status = arrss_sum_OO_to(&left.arr, &rhs.arr, &result, _dhl)

            elif op_code == 1:

                if reverse:

                    status = arrss_sub_OO_to(&rhs.arr, &left.arr, &result, _dhl)

                else:

                    status = arrss_sub_OO_to(&left.arr, &rhs.arr, &result, _dhl)

                # end if

            elif op_code == 2:

                status = arrss_mul_OO_to(&left.arr, &rhs.arr, &result, _dhl)

            else:

                if reverse:

                    status = arrss_div_OO_to(&rhs.arr, &left.arr, &result, _dhl)

                else:

                    status = arrss_div_OO_to(&left.arr, &rhs.arr, &result, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, (ssotinum, sotinum)):

        scalar = other if isinstance(other, ssotinum) else ssotinum(other)

        if scalar.num.nbases == 0 and scalar.num.trc_order == 0:

            scalar = ssotinum(scalar.num.re, order=left.order)

        # end if

        with nogil:

            if op_code == 0:

                status = arrss_sum_oO_to(&scalar.num, &left.arr, &result, _dhl)

            elif op_code == 1:

                if reverse:

                    status = arrss_sub_oO_to(&scalar.num, &left.arr, &result, _dhl)

                else:

                    status = arrss_sub_Oo_to(&left.arr, &scalar.num, &result, _dhl)

                # end if

            elif op_code == 2:

                status = arrss_mul_oO_to(&scalar.num, &left.arr, &result, _dhl)

            else:

                if reverse:

                    status = arrss_div_oO_to(&scalar.num, &left.arr, &result, _dhl)

                else:

                    status = arrss_div_Oo_to(&left.arr, &scalar.num, &result, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, Real):

        rval = float(other)

        with nogil:

            if op_code == 0:

                status = arrss_sum_rO_to(rval, &left.arr, &result, _dhl)

            elif op_code == 1:

                if reverse:

                    status = arrss_sub_rO_to(rval, &left.arr, &result, _dhl)

                else:

                    status = arrss_sub_Or_to(&left.arr, rval, &result, _dhl)

                # end if

            elif op_code == 2:

                status = arrss_mul_rO_to(rval, &left.arr, &result, _dhl)

            else:

                if reverse:

                    status = arrss_div_rO_to(rval, &left.arr, &result, _dhl)

                else:

                    status = arrss_div_Or_to(&left.arr, rval, &result, _dhl)

                # end if

            # end if

        # end with

    else:

        return NotImplemented

    # end if

    _aos_ok(op, status, &result)
    return _nd(arrss.wrap(result), left._ndim)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _array_real(object a):
    """
    Return the real parts of an array: a read-only view (SoA) or a read-only copy (AoS).

    Parameters
    ----------
    a : oarrss or arrss
        Source array.

    Returns
    -------
    numpy.ndarray
        The array's logical shape. A SoA view is tracked like ``get_block(0)``.
    """

    cdef np.ndarray[np.float64_t, ndim=2] result
    cdef np.ndarray logical
    cdef uint64_t i, j
    cdef oarrss soa
    cdef arrss aos

    if isinstance(a, oarrss):

        soa = a
        return _export_view(soa, oarrss_data(&soa.arr), oarrss_size(&soa.arr), soa.shape, False)

    # end if

    aos = a
    result = np.empty((aos.arr.nrows, aos.arr.ncols), dtype=np.float64)

    for i in range(aos.arr.nrows):

        for j in range(aos.arr.ncols):

            result[i, j] = aos.arr.p_data[j + i * aos.arr.ncols].re

        # end for

    # end for

    logical = result.reshape(aos.shape)
    logical.flags.writeable = False
    return logical

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _array_get_im(object a, object direction, bint deriv):
    """
    Read one direction of every element of an array as a NumPy array (always a copy).

    Parameters
    ----------
    a : oarrss or arrss
        Source array.
    direction : int or list or tuple
        Direction in any pyoti.sparse format, or a rawdir.
    deriv : bool
        Multiply by the derivative factor of the direction.

    Returns
    -------
    numpy.ndarray
        The array's logical shape; zeros for a direction outside the active set.
    """

    cdef tuple pair = _direction(direction)
    cdef np.ndarray[np.float64_t, ndim=2] result
    cdef uint64_t i, j
    cdef arrss aos
    cdef double factor = _deriv_factor(pair[0], pair[1]) if deriv else 1.0

    if isinstance(a, oarrss):

        try:

            result = np.array(_block_writeable(a, pair[0], pair[1]), dtype=np.float64, order="C")

        except KeyError:

            result = np.zeros((oarrss_nrows(&(<oarrss>a).arr), oarrss_ncols(&(<oarrss>a).arr)),
                              dtype=np.float64)

        # end try

        if deriv:

            result = result * factor

        # end if

        return result.reshape(a.shape)

    # end if

    aos = a
    result = np.empty((aos.arr.nrows, aos.arr.ncols), dtype=np.float64)

    for i in range(aos.arr.nrows):

        for j in range(aos.arr.ncols):

            result[i, j] = ssoti_get_item(pair[0], pair[1], &aos.arr.p_data[j + i * aos.arr.ncols])
            result[i, j] *= factor

        # end for

    # end for

    return result.reshape(aos.shape)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _array_set_im(object a, object value, object direction, bint deriv) except *:
    """
    Set one direction of every element of an array from a real value or array.

    Writes go through the internal writable path, never through the public read-only exports.

    Parameters
    ----------
    a : oarrss or arrss
        Target array; its active set grows to hold the direction's bases.
    value : float or array_like
        Real scalar, or array broadcastable to the array's logical shape.
    direction : int or list or tuple
        Direction in any pyoti.sparse format, or a rawdir.
    deriv : bool
        Treat ``value`` as derivatives instead of coefficients.

    Raises
    ------
    BufferError
        The direction needs new labels or a higher order while a view of the array is alive.
    """

    cdef tuple pair = _direction(direction)
    cdef oarrss soa
    cdef arrss aos
    cdef np.ndarray[np.float64_t, ndim=2] data
    cdef np.ndarray[np.uint16_t, ndim=1] labels
    cdef object logical
    cdef uint64_t i, j, rows, cols
    cdef double factor = _deriv_factor(pair[0], pair[1]) if deriv else 1.0
    cdef bases_t *lbl_ptr
    cdef bases_t nlbl
    cdef int status

    logical = np.empty(a.shape, dtype=np.float64)
    logical[...] = np.asarray(value, dtype=np.float64) / factor

    if isinstance(a, oarrss):

        soa = a
        rows = oarrss_nrows(&soa.arr)
        cols = oarrss_ncols(&soa.arr)
        data = np.ascontiguousarray(logical.reshape(rows, cols))

        if pair[1] == 0:

            _block_writeable(soa, 0, 0)[...] = data
            return

        # end if

        labels = np.asarray(sorted(set(_unrank(pair[0], pair[1]))), dtype=np.uint16)
        lbl_ptr = <bases_t *>labels.data
        nlbl = <bases_t>len(labels)
        _check_ss_growth(soa, lbl_ptr, nlbl, pair[1])
        _raise_soa_order(soa, pair[1])

        with nogil:

            status = oarrss_add_bases(lbl_ptr, nlbl, &soa.arr)

        # end with

        _status("add_bases", status)
        _block_writeable(soa, pair[0], pair[1])[...] = data

        if pair[1] > oarrss_act_order(&soa.arr):

            oarrss_set_act_order(&soa.arr, pair[1])

        # end if

        return

    # end if

    aos = a
    rows = aos.arr.nrows
    cols = aos.arr.ncols
    data = np.ascontiguousarray(logical.reshape(rows, cols))

    for i in range(rows):

        for j in range(cols):

            status = ssoti_set_item(data[i, j], pair[0], pair[1],
                                    &aos.arr.p_data[j + i * aos.arr.ncols])
            _status("set_im", status)

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef list _array_active_bases(object a):
    """
    List the active bases of an array (the union over the elements for AoS).

    Parameters
    ----------
    a : oarrss or arrss
        Source array.

    Returns
    -------
    list of int
        Sorted basis labels.
    """

    cdef arrss aos
    cdef uint64_t index
    cdef bases_t u
    cdef set labels

    if isinstance(a, oarrss):

        return list(a.active_bases)

    # end if

    aos = a
    labels = set()

    for index in range(aos.arr.size):

        for u in range(aos.arr.p_data[index].nbases):

            labels.add(aos.arr.p_data[index].p_bases[u])

        # end for

    # end for

    return sorted([int(x) for x in labels])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _copy_strided(coeff_t *dst, Py_ssize_t dst_nrows, Py_ssize_t dr0, Py_ssize_t drs,
                        Py_ssize_t dc0, Py_ssize_t dcs, const coeff_t *src, Py_ssize_t src_nrows,
                        Py_ssize_t sr0, Py_ssize_t srs, Py_ssize_t sc0, Py_ssize_t scs,
                        Py_ssize_t nr, Py_ssize_t nc) noexcept nogil:
    """
    Copy an nr x nc block between two column-major matrices with independent strides.

    Parameters
    ----------
    dst : coeff_t *
        Destination matrix (one direction block).
    dst_nrows : int
        Rows of the destination matrix.
    dr0, drs, dc0, dcs : int
        First row, row step, first column and column step of the destination block.
    src : coeff_t *
        Source matrix.
    src_nrows : int
        Rows of the source matrix.
    sr0, srs, sc0, scs : int
        First row, row step, first column and column step of the source block.
    nr, nc : int
        Rows and columns copied.
    """

    cdef Py_ssize_t ii, jj
    cdef coeff_t *d
    cdef const coeff_t *s

    for jj in range(nc):

        d = dst + (dc0 + jj * dcs) * dst_nrows + dr0
        s = src + (sc0 + jj * scs) * src_nrows + sr0

        for ii in range(nr):

            d[ii * drs] = s[ii * srs]

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _copy_linear(coeff_t *dst, Py_ssize_t dst_nrows, Py_ssize_t dr0, Py_ssize_t drs,
                       Py_ssize_t dc0, Py_ssize_t dcs, const coeff_t *src, Py_ssize_t s_r,
                       Py_ssize_t s_c, Py_ssize_t nr, Py_ssize_t nc) noexcept nogil:
    """
    Fill an nr x nc block of a column-major matrix from linear source strides (0 repeats a value).

    Element (ii, jj) of the block receives ``src[ii * s_r + jj * s_c]``.

    Parameters
    ----------
    dst : coeff_t *
        Destination matrix (one direction block).
    dst_nrows : int
        Rows of the destination matrix.
    dr0, drs, dc0, dcs : int
        First row, row step, first column and column step of the destination block.
    src : coeff_t *
        Source coefficients.
    s_r, s_c : int
        Source steps along the block's rows and columns.
    nr, nc : int
        Rows and columns written.
    """

    cdef Py_ssize_t ii, jj
    cdef coeff_t *d

    for jj in range(nc):

        d = dst + (dc0 + jj * dcs) * dst_nrows + dr0

        for ii in range(nr):

            d[ii * drs] = src[ii * s_r + jj * s_c]

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bases_t *_positions_c(const bases_t *big, bases_t nbig, const bases_t *small, bases_t nsmall):
    """
    Locate every base of a sorted subset inside a sorted superset (caller frees the result).

    Parameters
    ----------
    big : bases_t *
        Sorted superset labels.
    nbig : int
        Superset size.
    small : bases_t *
        Sorted subset labels; every one must appear in the superset.
    nsmall : int
        Subset size.

    Returns
    -------
    bases_t *
        Malloc'd positions, or NULL when the subset is empty.
    """

    cdef bases_t *positions
    cdef bases_t i, j = 0

    if nsmall == 0:

        return NULL

    # end if

    positions = <bases_t *>malloc(nsmall * sizeof(bases_t))

    if positions == NULL:

        raise MemoryError()

    # end if

    for i in range(nsmall):

        while j < nbig and big[j] < small[i]:

            j += 1

        # end while

        positions[i] = j

    # end for

    return positions

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _soa_getitem(oarrss a, object key):
    """
    Read an element or a block of a SoA array with NumPy's basic indexing (rule I1).

    Parameters
    ----------
    a : oarrss
        Source array.
    key : int or slice or Ellipsis or tuple
        Basic key on the logical shape.

    Returns
    -------
    ssotinum or oarrss
        Element copy for one integer per axis, otherwise a new array holding the selection (a copy
        until Phase 8).
    """

    cdef tuple res = _key(key, a._ndim, oarrss_nrows(&a.arr), oarrss_ncols(&a.arr))
    cdef Py_ssize_t r0 = res[0], rs = res[1], rn = res[2], c0 = res[3], cs = res[4], cn = res[5]
    cdef Py_ssize_t block
    cdef uint64_t nblocks
    cdef oarrss result

    if res[6] is None:

        return ssotinum.wrap(oarrss_get_item(r0, c0, &a.arr))

    # end if

    result = oarrss.wrap(oarrss_zeros(oarrss_bases(&a.arr), oarrss_nbases(&a.arr), rn, cn,
                                      oarrss_trc_order(&a.arr)))

    if rn * cn > 0:

        nblocks = 1 + sshelp_ndir_total(oarrss_nbases(&a.arr), oarrss_trc_order(&a.arr))

        with nogil:

            for block in range(nblocks):

                _copy_strided(oarrss_data(&result.arr) + block * oarrss_size(&result.arr),
                              rn, 0, 1, 0, 1,
                              oarrss_data(&a.arr) + block * oarrss_size(&a.arr),
                              oarrss_nrows(&a.arr), r0, rs, c0, cs, rn, cn)

            # end for

        # end with

    # end if

    oarrss_set_act_order(&result.arr, oarrss_act_order(&a.arr))
    return _set_shape(result, res[6])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _semisparse_value(object value):
    """
    Bring an assigned value to a real, an ssotinum, a real NumPy array or a semi-sparse array.

    Parameters
    ----------
    value : object
        Real, sparse or semi-sparse scalar or array, NumPy array, or nested list.

    Returns
    -------
    float or ssotinum or numpy.ndarray or oarrss or arrss
        Value ready for assignment (logical shapes kept).
    """

    cdef object data

    if isinstance(value, Real) or isinstance(value, ssotinum):

        return value

    elif isinstance(value, sotinum):

        return ssotinum(value)

    elif isinstance(value, (oarrss, arrss)):

        return value

    elif isinstance(value, matso):

        return oarrss.from_sparse(value)

    elif isinstance(value, np.ndarray) and value.dtype != object:

        return np.asarray(value, dtype=np.float64)

    elif isinstance(value, (np.ndarray, list, tuple)):

        return array(value)

    # end if

    raise TypeError("expected a real, a scalar or an array of OTI numbers")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _soa_fill_scalar(oarrss a, ssotinum scalar, Py_ssize_t r0, Py_ssize_t rs, Py_ssize_t rn,
                          Py_ssize_t c0, Py_ssize_t cs, Py_ssize_t cn) except -1:
    """
    Write one semi-sparse scalar into every element of a block of a SoA array.

    Parameters
    ----------
    a : oarrss
        Target array; it grows to the scalar's labels and order (refused with live exports).
    scalar : ssotinum
        Value.
    r0, rs, rn, c0, cs, cn : int
        Start, step and count of the block's rows and columns.
    """

    cdef Py_ssize_t size, block, ii, jj
    cdef uint64_t nblocks
    cdef coeff_t *buffer = NULL
    cdef bases_t *positions = NULL
    cdef ord_t top
    cdef int status

    _check_ss_growth(a, scalar.num.p_bases, scalar.num.nbases, scalar.num.trc_order)
    _raise_soa_order(a, scalar.num.trc_order)

    with nogil:

        status = oarrss_add_bases(scalar.num.p_bases, scalar.num.nbases, &a.arr)

    # end with

    _status("add_bases", status)
    nblocks = 1 + sshelp_ndir_total(oarrss_nbases(&a.arr), oarrss_trc_order(&a.arr))
    size = oarrss_size(&a.arr)
    buffer = <coeff_t *>malloc(nblocks * sizeof(coeff_t))

    if buffer == NULL:

        raise MemoryError()

    # end if

    try:

        positions = _positions_c(oarrss_bases(&a.arr), oarrss_nbases(&a.arr),
                                 scalar.num.p_bases, scalar.num.nbases)
        buffer[0] = scalar.num.re

        if nblocks > 1:

            with nogil:

                status = ssoti_kernel_expand(&scalar.num, positions, oarrss_nbases(&a.arr),
                                             oarrss_trc_order(&a.arr), buffer + 1)

            # end with

            _status("setitem", status)

        # end if

        with nogil:

            for block in range(nblocks):

                for jj in range(cn):

                    for ii in range(rn):

                        oarrss_data(&a.arr)[block * size + (c0 + jj * cs) * oarrss_nrows(&a.arr)
                                            + r0 + ii * rs] = buffer[block]

                    # end for

                # end for

            # end for

        # end with

    finally:

        free(buffer)
        free(positions)

    # end try

    top = (scalar.num.act_order if scalar.num.act_order < oarrss_trc_order(&a.arr)
           else oarrss_trc_order(&a.arr))

    if top > oarrss_act_order(&a.arr):

        oarrss_set_act_order(&a.arr, top)

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _soa_setitem(oarrss a, object key, object value) except -1:
    """
    Assign an element or a block of a SoA array with NumPy's rules (S1 broadcasting, S2 snapshot).

    Writing into a root grows it (truncation order and labels rise to the value's, existing entries
    are zero-extended) while no export of it is alive (G1); otherwise a growth raises BufferError.

    Parameters
    ----------
    a : oarrss
        Target array.
    key : int or slice or Ellipsis or tuple
        Basic key on the logical shape.
    value : object
        Real, scalar, array of OTI numbers or real NumPy array, broadcastable to the selection.
    """

    cdef tuple res = _key(key, a._ndim, oarrss_nrows(&a.arr), oarrss_ncols(&a.arr))
    cdef Py_ssize_t r0 = res[0], rs = res[1], rn = res[2], c0 = res[3], cs = res[4], cn = res[5]
    cdef Py_ssize_t nrows = oarrss_nrows(&a.arr)
    cdef Py_ssize_t size, block, ii, jj, s_r, s_c
    cdef tuple tshape = () if res[6] is None else res[6]
    cdef uint64_t nblocks
    cdef ssotinum scalar
    cdef oarrss source
    cdef coeff_t *buffer = NULL
    cdef const coeff_t *table
    cdef bases_t *positions = NULL
    cdef bint same_set
    cdef ord_t top
    cdef type kind = type(value)
    cdef int plan = 0
    cdef double[:, ::1] full
    cdef int status

    if res[6] is None:

        if kind is ssotinum:

            scalar = value
            _check_ss_growth(a, scalar.num.p_bases, scalar.num.nbases, scalar.num.trc_order)
            _raise_soa_order(a, scalar.num.trc_order)
            status = oarrss_set_item(&scalar.num, r0, c0, &a.arr)
            _status("setitem", status)
            return 0

        # end if

        if kind is float or kind is int:

            status = oarrss_set_item_r(value, r0, c0, &a.arr)
            _status("setitem", status)
            return 0

        # end if

    # end if

    value = _semisparse_value(value)

    if isinstance(value, np.ndarray):

        # Real values: NumPy broadcasts them (S1); the imaginary blocks of the selection become zero.
        data = np.empty(tshape, dtype=np.float64)
        data[...] = value
        full = np.ascontiguousarray(data.reshape(rn, cn))
        size = oarrss_size(&a.arr)
        nblocks = 1 + sshelp_ndir_total(oarrss_nbases(&a.arr), oarrss_trc_order(&a.arr))

        for jj in range(cn):

            for ii in range(rn):

                oarrss_data(&a.arr)[(c0 + jj * cs) * nrows + r0 + ii * rs] = full[ii, jj]

                for block in range(1, nblocks):

                    oarrss_data(&a.arr)[block * size + (c0 + jj * cs) * nrows + r0 + ii * rs] = 0.0

                # end for

            # end for

        # end for

        return 0

    # end if

    if isinstance(value, arrss):

        value = value.to_soa()

    # end if

    if isinstance(value, oarrss):

        source = value
        plan = _assign_plan(source.shape, tshape)

        if plan == 1:

            value = ssotinum.wrap(oarrss_get_item(0, 0, &source.arr))

        # end if

    # end if

    if rn * cn == 0:

        return 0

    # end if

    if isinstance(value, Real):

        size = oarrss_size(&a.arr)
        nblocks = 1 + sshelp_ndir_total(oarrss_nbases(&a.arr), oarrss_trc_order(&a.arr))

        for block in range(nblocks):

            for jj in range(cn):

                for ii in range(rn):

                    oarrss_data(&a.arr)[block * size + (c0 + jj * cs) * nrows + r0 + ii * rs] = (
                        <double>value if block == 0 else 0.0)

                # end for

            # end for

        # end for

        return 0

    # end if

    if isinstance(value, ssotinum):

        return _soa_fill_scalar(a, value, r0, rs, rn, c0, cs, cn)

    # end if

    # S2: a value sharing the target's buffer is read as a snapshot.
    if source is a or (oarrss_data(&source.arr) != NULL
                       and oarrss_data(&source.arr) == oarrss_data(&a.arr)):

        source = source.copy()

    # end if

    if plan == 0:

        s_r = 1
        s_c = rn

    elif plan == 2:

        s_r = 0
        s_c = 1

    else:

        s_r = 1
        s_c = 0

    # end if

    _check_ss_growth(a, oarrss_bases(&source.arr), oarrss_nbases(&source.arr),
                     oarrss_trc_order(&source.arr))
    _raise_soa_order(a, oarrss_trc_order(&source.arr))

    with nogil:

        status = oarrss_add_bases(oarrss_bases(&source.arr), oarrss_nbases(&source.arr), &a.arr)

    # end with

    _status("add_bases", status)
    nblocks = 1 + sshelp_ndir_total(oarrss_nbases(&a.arr), oarrss_trc_order(&a.arr))
    size = oarrss_size(&a.arr)
    same_set = (oarrss_nbases(&source.arr) == oarrss_nbases(&a.arr)
                and oarrss_trc_order(&source.arr) == oarrss_trc_order(&a.arr)
                and (oarrss_nbases(&a.arr) == 0
                     or memcmp(oarrss_bases(&source.arr), oarrss_bases(&a.arr),
                               oarrss_nbases(&a.arr) * sizeof(bases_t)) == 0))

    if same_set:

        table = oarrss_data(&source.arr)

    else:

        buffer = <coeff_t *>malloc(nblocks * oarrss_size(&source.arr) * sizeof(coeff_t))

        if buffer == NULL:

            raise MemoryError()

        # end if

        positions = _positions_c(oarrss_bases(&a.arr), oarrss_nbases(&a.arr),
                                 oarrss_bases(&source.arr), oarrss_nbases(&source.arr))

        with nogil:

            status = oarrss_kernel_expand(&source.arr, positions, oarrss_nbases(&a.arr),
                                          oarrss_trc_order(&a.arr), buffer)

        # end with

        if status != 0:

            free(buffer)
            free(positions)
            _status("setitem", status)

        # end if

        table = buffer

    # end if

    try:

        with nogil:

            for block in range(nblocks):

                _copy_linear(oarrss_data(&a.arr) + block * size, nrows, r0, rs, c0, cs,
                             table + block * oarrss_size(&source.arr), s_r, s_c, rn, cn)

            # end for

        # end with

    finally:

        free(buffer)
        free(positions)

    # end try

    top = (oarrss_act_order(&source.arr) if oarrss_act_order(&source.arr) < oarrss_trc_order(&a.arr)
           else oarrss_trc_order(&a.arr))

    if top > oarrss_act_order(&a.arr):

        oarrss_set_act_order(&a.arr, top)

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_getitem(arrss a, object key):
    """
    Read an element or a block of an AoS array with NumPy's basic indexing (rule I1).

    Parameters
    ----------
    a : arrss
        Source array.
    key : int or slice or Ellipsis or tuple
        Basic key on the logical shape.

    Returns
    -------
    ssotinum or arrss
        Element copy for one integer per axis, otherwise a new array holding copies of the block.
    """

    cdef tuple res = _key(key, a._ndim, a.arr.nrows, a.arr.ncols)
    cdef Py_ssize_t r0 = res[0], rs = res[1], rn = res[2], c0 = res[3], cs = res[4], cn = res[5]
    cdef Py_ssize_t ii, jj
    cdef arrss result
    cdef int status = 0

    if res[6] is None:

        return ssotinum.wrap(ssoti_copy(arrss_get_item_ptr(r0, c0, &a.arr)))

    # end if

    result = arrss.wrap(arrss_zeros(rn, cn, 0))

    with nogil:

        for ii in range(rn):

            for jj in range(cn):

                status = arrss_set_item(arrss_get_item_ptr(r0 + ii * rs, c0 + jj * cs, &a.arr),
                                        ii, jj, &result.arr)

                if status != 0:

                    break

                # end if

            # end for

            if status != 0:

                break

            # end if

        # end for

    # end with

    _status("getitem", status)
    return _set_shape(result, res[6])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _aos_setitem(arrss a, object key, object value) except -1:
    """
    Assign an element or a block of an AoS array with NumPy's rules (S1 broadcasting, S2 snapshot).

    Every assigned element becomes a copy of the value, with the value's truncation order.

    Parameters
    ----------
    a : arrss
        Target array.
    key : int or slice or Ellipsis or tuple
        Basic key on the logical shape.
    value : object
        Real, scalar, array of OTI numbers or real NumPy array, broadcastable to the selection.
    """

    cdef tuple res = _key(key, a._ndim, a.arr.nrows, a.arr.ncols)
    cdef Py_ssize_t r0 = res[0], rs = res[1], rn = res[2], c0 = res[3], cs = res[4], cn = res[5]
    cdef Py_ssize_t ii, jj, s_r, s_c
    cdef tuple tshape = () if res[6] is None else res[6]
    cdef ssotinum scalar
    cdef arrss source
    cdef int plan
    cdef double[:, ::1] full
    cdef int status = 0

    if res[6] is None and type(value) is ssotinum:

        scalar = value
        status = arrss_set_item(&scalar.num, r0, c0, &a.arr)
        _status("setitem", status)
        return 0

    # end if

    value = _semisparse_value(value)

    if isinstance(value, np.ndarray):

        data = np.empty(tshape, dtype=np.float64)
        data[...] = value
        full = np.ascontiguousarray(data.reshape(rn, cn))

        for ii in range(rn):

            for jj in range(cn):

                arrss_set_item_r(full[ii, jj], r0 + ii * rs, c0 + jj * cs, &a.arr)

            # end for

        # end for

        return 0

    # end if

    if isinstance(value, oarrss):

        value = value.to_aos()

    # end if

    if isinstance(value, arrss):

        source = value
        plan = _assign_plan(source.shape, tshape)

        if plan == 1:

            value = ssotinum.wrap(ssoti_copy(&source.arr.p_data[0]))

        else:

            if source is a:

                source = source.copy()

            # end if

            # AoS records are row-major: equal shapes copy in that order.
            s_r = cn if plan == 0 else (0 if plan == 2 else 1)
            s_c = 1 if plan != 3 else 0

            with nogil:

                for ii in range(rn):

                    for jj in range(cn):

                        status = arrss_set_item(&source.arr.p_data[ii * s_r + jj * s_c],
                                                r0 + ii * rs, c0 + jj * cs, &a.arr)

                        if status != 0:

                            break

                        # end if

                    # end for

                    if status != 0:

                        break

                    # end if

                # end for

            # end with

            _status("setitem", status)
            return 0

        # end if

    # end if

    if isinstance(value, Real):

        for ii in range(rn):

            for jj in range(cn):

                arrss_set_item_r(value, r0 + ii * rs, c0 + jj * cs, &a.arr)

            # end for

        # end for

        return 0

    # end if

    scalar = value

    with nogil:

        for ii in range(rn):

            for jj in range(cn):

                status = arrss_set_item(&scalar.num, r0 + ii * rs, c0 + jj * cs, &a.arr)

                if status != 0:

                    break

                # end if

            # end for

            if status != 0:

                break

            # end if

        # end for

    # end with

    _status("setitem", status)
    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _soa_matmul(oarrss lhs, oarrss rhs, object out=None):
    """
    Matrix product with ``numpy.matmul``'s rules for 1-D operands (I3).

    A 1-D left operand is a row and a 1-D right operand a column; the promoted axes are removed, so two
    vectors give an OTI scalar.

    Parameters
    ----------
    lhs, rhs : oarrss
        Factors of ndim 1 or 2.
    out : oarrss, optional
        Output holder; written directly in place when compatible.

    Returns
    -------
    oarrss or ssotinum
        Product, or ``out`` itself.
    """

    cdef oarrss left = _as_row(lhs) if lhs._ndim == 1 else lhs
    cdef oarrss soa_out
    cdef oarrss_t result
    cdef oarrss product
    cdef tuple rshape
    cdef int status

    if lhs._ndim == 0 or rhs._ndim == 0:

        raise ValueError(_ndmsg("matmul_zero_d", 0 if lhs._ndim == 0 else 1))

    # end if

    if oarrss_ncols(&left.arr) != oarrss_nrows(&rhs.arr):

        raise ValueError(_ndmsg("not_aligned", lhs.shape, rhs.shape, oarrss_ncols(&left.arr),
                                0 if lhs._ndim == 1 else 1, oarrss_nrows(&rhs.arr), 0))

    # end if

    if out is not None and not (lhs._ndim == 1 and rhs._ndim == 1):

        if lhs._ndim == 1 or rhs._ndim == 1:

            rshape = ((oarrss_ncols(&rhs.arr),) if lhs._ndim == 1
                      else (oarrss_nrows(&left.arr),))

        else:

            rshape = (oarrss_nrows(&left.arr), oarrss_ncols(&rhs.arr))

        # end if

        if _soa_direct_ok(out, rshape, &left.arr, &rhs.arr):

            soa_out = <oarrss>out

            with nogil:

                status = oarrss_matmul_OO_to(&left.arr, &rhs.arr, &soa_out.arr, _dhl)

            # end with

            _status("matmul", status)

            if lhs._ndim == 1:

                oarrss_set_matrix_shape(&soa_out.arr, rshape[0], 1)

            # end if

            return out

        # end if

    # end if

    oarrss_init_empty(&result)

    with nogil:

        status = oarrss_matmul_OO_to(&left.arr, &rhs.arr, &result, _dhl)

    # end with

    _soa_ok("matmul", status, &result)
    product = oarrss.wrap(result)

    if lhs._ndim == 1 and rhs._ndim == 1:

        return _finish(ssotinum.wrap(oarrss_get_item(0, 0, &product.arr)), out)

    # end if

    if lhs._ndim == 1 or rhs._ndim == 1:

        return _finish(_nd(product, 1), out)

    # end if

    return _finish(product, out)

# end function
# --------------------------------------------------------------------------------------------------------
