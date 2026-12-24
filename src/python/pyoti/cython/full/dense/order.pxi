# Order and derivative plumbing, truncated products, rom_eval, interp1d, inv_block. Owner: WP9.
#
# Module functions keep the names and signatures of pyoti.sparse (template: semisparse/order.pxi).
# The kernels are in C (src/c/dense/{scalar,soa}/utils.c); AoS arrays run the scalar kernels per
# element, or go through the SoA layout for matrix products. A dense number is over the bases
# 1..nact and its numbering is the global one, so global layouts are direct (a direction beyond a
# layout is skipped) and rom_eval takes one delta per base 1..nact. Methods of the classes
# (rom_eval*, get_all_ims, get_all_derivs, extract_im, extract_deriv) delegate to the functions
# below. The sparse trunc_matmul kernel is exposed as trunc_dot, its pyoti.sparse name.


# ********************************************************************************************************
cdef omat _order_to_soa(object value, str op):
    """
    Return a SoA view of an array operand: SoA as is, AoS converted, real arrays copied.

    Parameters
    ----------
    value : omat or arro or array_like
        Array operand.
    op : str
        Operation name, for error messages.

    Returns
    -------
    omat
        SoA array (the operand itself when it already is one).
    """

    cdef object real

    if isinstance(value, (omat, arro)):

        return _to_soa(value)

    # end if

    if isinstance(value, (np.ndarray, list, tuple)):

        real = np.asarray(value, dtype=np.float64)

        # NumPy shapes (contracts 11.2): a 1-D input stays 1-D.
        return _soa_from_numpy(real, 0)

    # end if

    raise TypeError("{0}: unsupported operand type {1}".format(op, type(value).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _order_width(ord_t order, bases_t max_base):
    """
    Number of global order-``order`` directions over bases 1..max_base, at least 1.

    Parameters
    ----------
    order : int
        Direction order.
    max_base : int
        Largest base label in use (0 when none).

    Returns
    -------
    int
        C(max_base + order - 1, order), or 1 when ``order`` or ``max_base`` is 0 (the sparse
        get_order_im_array() width of an empty order).
    """

    if order == 0 or max_base == 0:

        return 1

    # end if

    return comb(max_base + order - 1, order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _order_check_bytes(object nreals, str op) except -1:
    """
    Refuse an output buffer above the dense byte budget before NumPy allocates it.

    Parameters
    ----------
    nreals : int
        Number of reals of the buffer.
    op : str
        Operation name, for error messages.

    Raises
    ------
    MemoryError
        If ``8 * nreals`` exceeds ``dn_max_bytes()`` (OTI_DENSE_MAX_MB, default the physical memory).
    """

    if nreals * 8 > dn_max_bytes():

        raise MemoryError("{0}: the result needs {1} bytes, above the dense budget of {2} bytes "
                          "(OTI_DENSE_MAX_MB)".format(op, nreals * 8, dn_max_bytes()))

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bases_t _order_aos_nact(arro value):
    """
    Largest nact over the elements of an AoS array.

    Parameters
    ----------
    value : arro
        Array.

    Returns
    -------
    int
        Largest number of active bases (0 for an empty or real array).
    """

    cdef bases_t top = 0
    cdef uint64_t e

    for e in range(arro_size(&value.arr)):

        if arro_data(&value.arr)[e].nact > top:

            top = arro_data(&value.arr)[e].nact

        # end if

    # end for

    return top

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef arro _order_aos_zeros(uint64_t nrows, uint64_t ncols, str op):
    """
    Allocate a real zero AoS array (truncation order 0) to hold per-element results.

    Parameters
    ----------
    nrows : int
        Number of rows.
    ncols : int
        Number of columns.
    op : str
        Operation name, for error messages.

    Returns
    -------
    arro
        Owned zero array.
    """

    cdef arro_t native = arro_init()
    cdef int status

    with nogil:

        status = arro_zeros_to(nrows, ncols, 0, &native)

    # end with

    _aos_ok(op, status, &native)
    return arro.wrap(native)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def get_order_im(order, val, out=None):
    """
    Extract one order of a dense value, with every other order (and the real part) zeroed.

    Same call as ``pyoti.sparse.get_order_im``. Order 0 keeps only the real part.

    Parameters
    ----------
    order : int
        Order to keep, between 0 and 150.
    val : otinum or omat or arro
        Value.
    out : same type as val, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        The order-``order`` part (``out`` itself when it is given).

    Examples
    --------
    >>> x = oti.e(1, order=2) + 3 * oti.e([1, 2], order=2)
    >>> oti.get_order_im(2, x).get_im([1, 2])
    3.0
    """

    cdef otinum sres
    cdef omat ores
    cdef arro_t ares = arro_init()
    cdef otinum s_val
    cdef omat o_val
    cdef arro a_val
    cdef ord_t p
    cdef int status

    _check_order(order)
    p = order

    if isinstance(val, otinum):

        s_val = val
        sres = otinum.__new__(otinum)

        with nogil:

            status = oti_get_order_im_to(p, &s_val.num, &sres.num)

        # end with

        _status("get_order_im", status)
        return _finish(sres, out)

    elif isinstance(val, omat):

        o_val = val

        if out is not None and isinstance(out, omat):

            ores = _soa_out_target(<omat>out, o_val.shape)

            with nogil:

                status = oarr_get_order_im_to(p, &o_val.arr, &ores.arr)

            # end with

            _status("get_order_im", status)
            return out

        # end if

        ores = omat.__new__(omat)

        with nogil:

            status = oarr_get_order_im_to(p, &o_val.arr, &ores.arr)

        # end with

        _soa_ok("get_order_im", status, &ores.arr)
        return _finish(ores, out)

    elif isinstance(val, arro):

        a_val = val

        with nogil:

            status = arro_get_order_im_to(p, &a_val.arr, &ares, _dhl)

        # end with

        _aos_ok("get_order_im", status, &ares)
        return _finish(arro.wrap(ares), out)

    # end if

    raise TypeError("Unsupported type {0} at get_order_im.".format(type(val).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _order_extract(object humdir, object val, object out, bint deriv):
    """
    Shared body of extract_im and extract_deriv.

    Parameters
    ----------
    humdir : object
        Direction in any pyoti.sparse format, or a rawdir.
    val : otinum or omat or arro
        Value.
    out : object
        Holder, or None.
    deriv : bool
        True to extract derivatives.

    Returns
    -------
    object
        Result (``out`` itself when it is given).
    """

    cdef str op = "extract_deriv" if deriv else "extract_im"
    cdef tuple pair
    cdef imdir_t idx
    cdef ord_t order
    cdef omat ores, o_val
    cdef arro A, R
    cdef uint64_t e, n_elem
    cdef int status = DN_OK

    if not isinstance(val, (otinum, omat, arro)):

        raise TypeError("Unsupported type {0} at {1}.".format(type(val).__name__, op))

    # end if

    pair = _direction(humdir)
    idx = pair[0]
    order = pair[1]

    if isinstance(val, otinum):

        return _finish(_extract_scalar(val, idx, order, deriv), out)

    elif isinstance(val, omat):

        o_val = val

        if out is not None and isinstance(out, omat):

            ores = _soa_out_target(<omat>out, o_val.shape)

            with nogil:

                if deriv:

                    status = oarr_extract_deriv_to(idx, order, &o_val.arr, &ores.arr)

                else:

                    status = oarr_extract_im_to(idx, order, &o_val.arr, &ores.arr)

                # end if

            # end with

            _status(op, status)
            return out

        # end if

        ores = omat.__new__(omat)

        with nogil:

            if deriv:

                status = oarr_extract_deriv_to(idx, order, &o_val.arr, &ores.arr)

            else:

                status = oarr_extract_im_to(idx, order, &o_val.arr, &ores.arr)

            # end if

        # end with

        _soa_ok(op, status, &ores.arr)
        return _finish(ores, out)

    # end if

    A = val
    R = _order_aos_zeros(arro_nrows(&A.arr), arro_ncols(&A.arr), op)
    n_elem = arro_size(&A.arr)

    with nogil:

        for e in range(n_elem):

            if deriv:

                status = oti_extract_deriv_to(idx, order, &arro_data(&A.arr)[e],
                                              &arro_data(&R.arr)[e])

            else:

                status = oti_extract_im_to(idx, order, &arro_data(&A.arr)[e],
                                           &arro_data(&R.arr)[e])

            # end if

            if status != DN_OK:

                break

            # end if

        # end for

    # end with

    _status(op, status)
    return _finish(R, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def extract_im(humdir, val, out=None):
    """
    Extract the coefficients that contain an imaginary direction, divided by it.

    Same call and result as ``pyoti.sparse.extract_im``: coefficient d / g of the result is
    coefficient d of ``val``. The result keeps nact, with truncation order lowered by the order of
    the direction.

    Parameters
    ----------
    humdir : int or list or tuple or rawdir
        Direction g.
    val : otinum or omat or arro
        Value.
    out : same type as val, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Extracted value (``out`` itself when it is given).

    Examples
    --------
    >>> x = 2 * oti.e([1, 2], order=2)
    >>> oti.extract_im(1, x).get_im(2)
    2.0
    """

    return _order_extract(humdir, val, out, False)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def extract_deriv(humdir, val, out=None):
    """
    Extract the derivatives that contain an imaginary direction, as an OTI value of derivatives.

    Same call and result as ``pyoti.sparse.extract_deriv``: like ``extract_im`` with the
    coefficients rescaled so that the result holds the derivatives of ``val`` differentiated along
    the direction.

    Parameters
    ----------
    humdir : int or list or tuple or rawdir
        Direction.
    val : otinum or omat or arro
        Value.
    out : same type as val, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Extracted value (``out`` itself when it is given).

    Examples
    --------
    >>> x = oti.e([1, 1], order=2)
    >>> oti.extract_deriv(1, x).get_deriv(1)
    2.0
    """

    return _order_extract(humdir, val, out, True)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def get_order_im_array(ordi, tmp):
    """
    Export one order of an OTI array as a real matrix with the directions side by side.

    Same call and layout as ``pyoti.sparse.get_order_im_array``: element (i, j) along the
    order-``ordi`` direction with global index g is at ``res[i, j + ncols * g]``, and the width
    covers the global directions over bases 1..b, b the largest base with a nonzero coefficient
    of that order (one direction when there is none). Order 0 exports the real part. The layout is
    2-D: an array of rank above 2 raises ``ValueError``.

    Parameters
    ----------
    ordi : int
        Order to export.
    tmp : omat or arro
        Array.

    Returns
    -------
    numpy.ndarray
        Real matrix of shape (nrows, ncols * width).

    Examples
    --------
    >>> A = oti.zeros((2, 2), order=1) + oti.e(2, order=1)
    >>> oti.get_order_im_array(1, A).shape
    (2, 4)
    """

    cdef omat S
    cdef arro A
    cdef bases_t mb = 0, mbe
    cdef uint64_t i, j, nr, nc, n_elem
    cdef ord_t p
    cdef ndir_t w_c
    cdef coeff_t *p_res
    cdef int status
    cdef object width
    cdef np.ndarray[np.float64_t, ndim=2] res

    if not isinstance(tmp, (omat, arro)):

        raise TypeError("Unsupported type {0} at get_order_im_array.".format(type(tmp).__name__))

    # end if

    _check_order(ordi)
    p = ordi

    if isinstance(tmp, omat):

        S = tmp

        # The side-by-side layout is 2-D (ranks 0 and 1: their n x 1 matricization); a rank above 2 is
        # refused, as by the C layer.
        if oarr_ndim(&S.arr) > 2:

            _status("get_order_im_array", OTI_ERR_SHAPE)

        # end if

        if p > 0:

            with nogil:

                mb = oarr_order_max_base(p, &S.arr)

            # end with

        # end if

        width = _order_width(p, mb)
        _order_check_bytes(oarr_nrows(&S.arr) * oarr_ncols(&S.arr) * width, "get_order_im_array")
        res = np.empty((oarr_nrows(&S.arr), oarr_ncols(&S.arr) * width), dtype=np.float64)

        if res.size > 0:

            w_c = width
            p_res = <coeff_t *>res.data

            with nogil:

                status = oarr_get_order_im_array_to(p, &S.arr, w_c, p_res)

            # end with

            _status("get_order_im_array", status)

        # end if

        return res

    # end if

    A = tmp

    if arro_ndim(&A.arr) > 2:

        _status("get_order_im_array", OTI_ERR_SHAPE)

    # end if

    nr = arro_nrows(&A.arr)
    nc = arro_ncols(&A.arr)
    n_elem = arro_size(&A.arr)

    if p > 0:

        with nogil:

            for i in range(n_elem):

                mbe = oti_order_max_base(p, &arro_data(&A.arr)[i])
                mb = mbe if mbe > mb else mb

            # end for

        # end with

    # end if

    width = _order_width(p, mb)
    _order_check_bytes(nr * nc * width, "get_order_im_array")
    res = np.zeros((nr, nc * width), dtype=np.float64)
    w_c = width
    p_res = <coeff_t *>res.data

    with nogil:

        for i in range(nr):

            for j in range(nc):

                oti_scatter_order_im(p, &arro_data(&A.arr)[j + i * nc], w_c,
                                     p_res + i * (nc * w_c) + j, nc)

            # end for

        # end for

    # end with

    return res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def set_order_im_from_array(ordi, arr, tmp):
    """
    Add one order to an OTI array from a real matrix with the directions side by side.

    Same call as ``pyoti.sparse.set_order_im_from_array`` and the inverse layout of
    ``get_order_im_array``: ``arr[i, j + ncols * g]`` is added to element (i, j) along the
    order-``ordi`` direction with global index g. ``tmp`` is modified in place; its nact grows to
    the largest base of every nonzero direction and its truncation order is raised to ``ordi``
    when lower. Order 0 adds to the real part. ``tmp`` keeps its shape; an array of rank above 2
    raises ``ValueError``.

    Parameters
    ----------
    ordi : int
        Order to add.
    arr : numpy.ndarray
        Real matrix of shape (nrows, ncols * width).
    tmp : omat or arro
        Array that receives the coefficients.

    Examples
    --------
    >>> A = oti.zeros((1, 1), order=1)
    >>> oti.set_order_im_from_array(1, np.array([[0.0, 5.0]]), A)
    >>> A[0, 0].get_im(2)
    5.0
    """

    cdef np.ndarray[np.float64_t, ndim=2] vals
    cdef omat S
    cdef arro A
    cdef uint64_t nr, nc, i, j
    cdef ndir_t width
    cdef ord_t p
    cdef coeff_t *p_vals
    cdef int status = DN_OK

    if isinstance(tmp, omat):

        nr = oarr_nrows(&(<omat>tmp).arr)
        nc = oarr_ncols(&(<omat>tmp).arr)

        if not (<omat>tmp).FLAGS & 1:

            raise ValueError("set_order_im_from_array: cannot modify a view")

        # end if

        # The layout of get_order_im_array: a rank above 2 is refused, the array unchanged.
        if oarr_ndim(&(<omat>tmp).arr) > 2:

            _status("set_order_im_from_array", OTI_ERR_SHAPE)

        # end if

    elif isinstance(tmp, arro):

        nr = arro_nrows(&(<arro>tmp).arr)
        nc = arro_ncols(&(<arro>tmp).arr)

        if not (<arro>tmp).FLAGS & 1:

            raise ValueError("set_order_im_from_array: cannot modify a view")

        # end if

        if arro_ndim(&(<arro>tmp).arr) > 2:

            _status("set_order_im_from_array", OTI_ERR_SHAPE)

        # end if

    else:

        raise TypeError("Unsupported type {0} at set_order_im_from_array.".format(
            type(tmp).__name__))

    # end if

    _check_order(ordi)
    vals = np.ascontiguousarray(arr, dtype=np.float64)

    if vals.shape[0] != nr or nc == 0 or vals.shape[1] % nc != 0:

        raise ValueError("set_order_im_from_array: array of shape {0} does not match {1}".format(
            (vals.shape[0], vals.shape[1]), (nr, nc)))

    # end if

    width = vals.shape[1] // nc

    if width == 0 or nr == 0:

        return None

    # end if

    p = ordi
    p_vals = <coeff_t *>vals.data

    if isinstance(tmp, omat):

        S = tmp

        # Live get_block views would dangle if the layout grows: a higher trc, or a nonzero value
        # at a global index beyond the directions of order ordi over bases 1..nact.
        nonzero = np.flatnonzero(np.any(vals.reshape((nr, width, nc)) != 0.0, axis=(0, 2)))

        if p > oarr_trc_order(&S.arr) or (p > 0 and nonzero.size > 0
                                      and nonzero[-1] >= sshelp_ndir_order(oarr_nact(&S.arr), p)):

            _check_no_block_views(S)

        # end if

        with nogil:

            status = oarr_add_order_im_array(p, p_vals, width, &S.arr)

        # end with

        _status("set_order_im_from_array", status)

    else:

        A = tmp

        with nogil:

            for i in range(nr):

                for j in range(nc):

                    status = oti_add_order_im_global(p, p_vals + i * (nc * width) + j, width, nc,
                                                     &arro_data(&A.arr)[j + i * nc])

                    if status != DN_OK:

                        break

                    # end if

                # end for

                if status != DN_OK:

                    break

                # end if

            # end for

        # end with

        _status("set_order_im_from_array", status)

    # end if

    return None

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def trunc_dot(ordlhs, lhs, ordrhs, rhs, out=None):
    """
    Truncated matrix product: the order (ordlhs + ordrhs) part of lhs_ordlhs @ rhs_ordrhs.

    Same call as ``pyoti.sparse.trunc_dot`` (the inner step of the block solvers): only the
    order-``ordlhs`` part of ``lhs`` and the order-``ordrhs`` part of ``rhs`` take part, and only
    their order (ordlhs + ordrhs) product is kept. Order 0 selects the real part. The result has
    nact = max of the operands and the larger truncation order.

    AoS operands go through the SoA layout, which has one truncation order per array: every element
    is raised to the array's largest trc, so a product of two low-trc elements keeps orders that the
    pairwise rule of ``pyoti.sparse`` (``max(trc_a, trc_b)`` per pair) would drop.

    Parameters
    ----------
    ordlhs : int
        Order taken from ``lhs``.
    lhs : omat or arro
        Left matrix.
    ordrhs : int
        Order taken from ``rhs``.
    rhs : omat or arro or numpy.ndarray
        Right matrix.
    out : omat or arro, optional
        Holder for the result.

    Returns
    -------
    omat or arro
        The product (AoS only when both operands are AoS) (``out`` itself when it is given).

    Examples
    --------
    >>> K = oti.zeros((2, 2), order=2) + oti.e(1, order=2)
    >>> X = oti.zeros((2, 1), order=2) + 1.0
    >>> oti.trunc_dot(1, K, 0, X).get_im(1)[0, 0]
    2.0
    """

    cdef omat L, R, result
    cdef omat res
    cdef bint aos = isinstance(lhs, arro) and isinstance(rhs, arro)
    cdef int32_t nl, nr
    cdef ord_t pl, pr
    cdef int status

    if not isinstance(lhs, (omat, arro)) or not isinstance(rhs, (omat, arro, np.ndarray)):

        raise TypeError("Unsupported types {0}, {1} at trunc_dot operation.".format(
            type(lhs).__name__, type(rhs).__name__))

    # end if

    _check_order(ordlhs)
    _check_order(ordrhs)
    L = _order_to_soa(lhs, "trunc_dot")
    R = _order_to_soa(rhs, "trunc_dot")
    nl = L.ndim
    nr = R.ndim

    # numpy.dot's shape rules (contracts 11.3, k6): a 1-D left operand is a row, a 1-D right operand a
    # column; the promoted axis is removed.
    if nl == 0 or nr == 0 or nl > 2 or nr > 2:

        raise ValueError("trunc_dot: operands must be 1-D or 2-D, got shapes {} and {}".format(
            L.shape, R.shape))

    # end if

    if nl == 1:

        L = L[None, :]

    # end if

    if nr == 1:

        R = R[:, None]

    # end if

    if L.shape[1] != R.shape[0]:

        raise ValueError("trunc_dot: shapes {0} and {1} not aligned".format(L.shape, R.shape))

    # end if

    pl = ordlhs
    pr = ordrhs

    if not aos and nl == 2 and nr == 2 and out is not None and isinstance(out, omat):

        res = _soa_out_target(<omat>out, (L.shape[0], R.shape[1]))

        with nogil:

            status = oarr_trunc_matmul_OO_to(pl, &L.arr, pr, &R.arr, &res.arr, _dhl)

        # end with

        _status("trunc_dot", status)
        return out

    # end if

    res = omat.__new__(omat)

    with nogil:

        status = oarr_trunc_matmul_OO_to(pl, &L.arr, pr, &R.arr, &res.arr, _dhl)

    # end with

    _soa_ok("trunc_dot", status, &res.arr)
    result = res

    if nl == 1 and nr == 1:

        return _finish(result[0, 0], out)

    # end if

    if nl == 1 or nr == 1:

        _soa_relabel(result, (result.shape[1],) if nl == 1 else (result.shape[0],))

    # end if

    if aos:

        return _finish(_to_aos(result), out)

    # end if

    return _finish(result, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def trunc_sub(order, Olhs, Orhs, out=None):
    """
    Truncated subtraction: keeps only the order-``order`` part of Olhs - Orhs.

    Same call as ``pyoti.sparse.trunc_sub``; every other order of the result (the real part
    included, unless ``order`` is 0) is zero. Unlike sparse, the result is also returned when no
    ``out`` is given.

    Parameters
    ----------
    order : int
        Order to keep.
    Olhs : otinum or omat or arro
        First operand.
    Orhs : same type as Olhs
        Second operand, same shape.
    out : same type as Olhs, optional
        Holder for the result; may be one of the operands.

    Returns
    -------
    otinum or omat or arro
        The order-``order`` part of the difference (``out`` itself when it is given).

    Examples
    --------
    >>> a = 1 + oti.e(1, order=2) + oti.e([1, 1], order=2)
    >>> oti.trunc_sub(1, a, 0.5 * a).get_im(1)
    0.5
    """

    cdef otinum sres, s_l, s_r
    cdef omat ores, o_l, o_r
    cdef arro A, B, C
    cdef uint64_t e, n_elem
    cdef ord_t p
    cdef int status = DN_OK

    if isinstance(Olhs, otinum) and isinstance(Orhs, otinum):

        _check_order(order)
        p = order
        s_l = Olhs
        s_r = Orhs
        sres = otinum.__new__(otinum)

        with nogil:

            status = oti_trunc_sub_to(p, &s_l.num, &s_r.num, &sres.num)

        # end with

        _status("trunc_sub", status)
        return _finish(sres, out)

    elif isinstance(Olhs, omat) and isinstance(Orhs, omat):

        _check_order(order)
        p = order
        o_l = Olhs
        o_r = Orhs

        if out is not None and isinstance(out, omat):

            ores = _soa_out_target(<omat>out, o_l.shape)

            with nogil:

                status = oarr_trunc_sub_OO_to(p, &o_l.arr, &o_r.arr, &ores.arr)

            # end with

            _status("trunc_sub", status)
            return out

        # end if

        ores = omat.__new__(omat)

        with nogil:

            status = oarr_trunc_sub_OO_to(p, &o_l.arr, &o_r.arr, &ores.arr)

        # end with

        _soa_ok("trunc_sub", status, &ores.arr)
        return _finish(ores, out)

    elif isinstance(Olhs, arro) and isinstance(Orhs, arro):

        _check_order(order)
        p = order
        A = Olhs
        B = Orhs

        if arro_nrows(&A.arr) != arro_nrows(&B.arr) or arro_ncols(&A.arr) != arro_ncols(&B.arr):

            raise ValueError("trunc_sub: shapes {0} and {1} differ".format(
                (arro_nrows(&A.arr), arro_ncols(&A.arr)), (arro_nrows(&B.arr), arro_ncols(&B.arr))))

        # end if

        C = _order_aos_zeros(arro_nrows(&A.arr), arro_ncols(&A.arr), "trunc_sub")
        n_elem = arro_size(&A.arr)

        with nogil:

            for e in range(n_elem):

                status = oti_trunc_sub_to(p, &arro_data(&A.arr)[e], &arro_data(&B.arr)[e],
                                          &arro_data(&C.arr)[e])

                if status != DN_OK:

                    break

                # end if

            # end for

        # end with

        _status("trunc_sub", status)
        return _finish(C, out)

    # end if

    raise TypeError("Unsupported types {0}, {1} at trunc_sub operation.".format(
        type(Olhs).__name__, type(Orhs).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def dot_product(lhs, rhs, out=None):
    """
    Vector dot product: the sum of the elementwise products of two arrays of the same size.

    Same call as ``pyoti.sparse.dot_product``. The arrays are paired flattened row by row, as sparse
    does, so an (n, 1) array pairs with a (1, n) one. Real NumPy arrays are accepted as either
    operand.

    AoS operands go through the SoA layout, which raises every element to the array's largest trc;
    with elements of different trc the result can keep orders that ``pyoti.sparse`` drops.

    Parameters
    ----------
    lhs : omat or arro or numpy.ndarray
        First array.
    rhs : omat or arro or numpy.ndarray
        Second array, same number of elements.
    out : otinum, optional
        Holder for the result.

    Returns
    -------
    otinum
        The dot product (``out`` itself when it is given).

    Examples
    --------
    >>> a = oti.zeros((3, 1), order=1) + oti.e(1, order=1)
    >>> oti.dot_product(a, np.ones((1, 3))).get_im(1)
    3.0
    """

    cdef omat L, R
    cdef oarr_t Lt, Rt
    oarr_init_empty(&Lt)
    oarr_init_empty(&Rt)
    cdef otinum res
    cdef bint same, vectors
    cdef int status

    # Gauss-point operands (dense/gauss/base.pxi) handle every mix, and out=, themselves.
    if isinstance(lhs, _dnfe) or isinstance(rhs, _dnfe):

        return _fe_dot_product(lhs, rhs, out)

    # end if

    if not isinstance(lhs, (omat, arro)) and not isinstance(rhs, (omat, arro)):

        raise TypeError("Unsupported types {0}, {1} at dot_product operation.".format(
            type(lhs).__name__, type(rhs).__name__))

    # end if

    L = _order_to_soa(lhs, "dot_product")
    R = _order_to_soa(rhs, "dot_product")

    if oarr_size(&L.arr) != oarr_size(&R.arr):

        raise ValueError("dot_product: operands have different sizes, shapes {0} and {1}.".format(
            (oarr_nrows(&L.arr), oarr_ncols(&L.arr)), (oarr_nrows(&R.arr), oarr_ncols(&R.arr))))

    # end if

    same = oarr_nrows(&L.arr) == oarr_nrows(&R.arr) and oarr_ncols(&L.arr) == oarr_ncols(&R.arr)
    vectors = (oarr_nrows(&L.arr) == 1 or oarr_ncols(&L.arr) == 1) and (oarr_nrows(&R.arr) == 1
                                                                        or oarr_ncols(&R.arr) == 1)
    res = otinum.__new__(otinum)

    if same or vectors:

        with nogil:

            status = oarr_dot_product_OO_to(&L.arr, &R.arr, &res.num, _dhl)

        # end with

    else:

        # Column-major storage of the transposes is the row-major order of the operands.
        with nogil:

            status = oarr_transpose_to(&L.arr, &Lt, _dhl)

            if status == DN_OK:

                status = oarr_transpose_to(&R.arr, &Rt, _dhl)

            # end if

            if status == DN_OK:

                status = oarr_dot_product_OO_to(&Lt, &Rt, &res.num, _dhl)

            # end if

            oarr_free(&Lt)
            oarr_free(&Rt)

        # end with

    # end if

    _status("dot_product", status)
    return _finish(res, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def interp1d(x, xvals, yvals, out=None):
    """
    Linear 1-D interpolation of OTI values.

    Same call as ``pyoti.sparse.interp1d``: ``xvals`` and ``yvals`` are columns, the real parts of
    ``xvals`` strictly increasing. Outside the data range the first or last ordinate is returned;
    inside, m (x - x_i) + y_i with m the OTI slope of the bracketing interval.

    Parameters
    ----------
    x : otinum or float or omat or arro
        Point(s) to interpolate at.
    xvals : omat or arro
        Abscissas, n x 1.
    yvals : omat or arro
        Ordinates, n x 1.
    out : same type as the result, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Interpolated value(s) (``out`` itself when it is given).

    Examples
    --------
    >>> xv = oti.array([[0.0], [1.0]])
    >>> yv = oti.array([[0.0], [2.0]])
    >>> oti.interp1d(0.5 + oti.e(1, order=1), xv, yv).get_im(1)
    2.0
    """

    cdef omat X = _order_to_soa(xvals, "interp1d")
    cdef omat Y = _order_to_soa(yvals, "interp1d")
    cdef omat P
    cdef otinum px, sres
    cdef omat ores
    cdef int status

    if isinstance(x, Real):

        x = otinum(float(x))

    # end if

    if isinstance(x, otinum):

        px = x
        sres = otinum.__new__(otinum)

        with nogil:

            status = oarr_interp1d_o_to(&X.arr, &Y.arr, &px.num, &sres.num, _dhl)

        # end with

        _status("interp1d", status)
        return _finish(sres, out)

    elif isinstance(x, (omat, arro)):

        P = _order_to_soa(x, "interp1d")

        if isinstance(x, omat) and out is not None and isinstance(out, omat):

            ores = _soa_out_target(<omat>out, P.shape)

            with nogil:

                status = oarr_interp1d_O_to(&X.arr, &Y.arr, &P.arr, &ores.arr, _dhl)

            # end with

            _status("interp1d", status)
            return out

        # end if

        ores = omat.__new__(omat)

        with nogil:

            status = oarr_interp1d_O_to(&X.arr, &Y.arr, &P.arr, &ores.arr, _dhl)

        # end with

        _soa_ok("interp1d", status, &ores.arr)

        if isinstance(x, arro):

            return _finish(_to_aos(ores), out)

        # end if

        return _finish(ores, out)

    # end if

    raise TypeError("Unsupported type {0} in inter1d operation.".format(type(x).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def moving_average(data, size):
    """
    Moving-average filter over a flattened OTI array with a given window size.

    Same call and result as ``pyoti.sparse.moving_average``: window positions outside the data
    repeat the first or last element. The filter is linear with real weights, so every direction
    is filtered alike.

    Parameters
    ----------
    data : omat or arro
        Data, flattened (a column in practice).
    size : int
        Window size, at least 1.

    Returns
    -------
    omat or arro
        Filtered data as an n x 1 column, of the type of ``data``.

    Examples
    --------
    >>> d = oti.array([[0.0], [3.0], [6.0]], order=1)
    >>> oti.moving_average(d, 3).real[1, 0]
    3.0
    """

    cdef omat D
    cdef omat res
    cdef uint64_t win
    cdef int status

    if not isinstance(data, (omat, arro)):

        raise TypeError("moving_average expects a dense array")

    # end if

    if size < 1:

        raise ValueError("moving_average: size must be at least 1")

    # end if

    D = _order_to_soa(data, "moving_average")
    win = size
    res = omat.__new__(omat)

    with nogil:

        status = oarr_moving_average_to(&D.arr, win, &res.arr)

    # end with

    _soa_ok("moving_average", status, &res.arr)

    if isinstance(data, arro):

        return _to_aos(res)

    # end if

    return res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def inv_block(arr, out=None):
    """
    Matrix inverse by the order-by-order block solver.

    Same call as ``pyoti.sparse.inv_block``. The dense inverse is already a block solver (one LU
    factorization of the real part, then one multi-right-hand-side solve per order), so this is
    ``inv``.

    Parameters
    ----------
    arr : omat or arro
        Square matrix with a nonsingular real part.
    out : same type as arr, optional
        Holder for the inverse.

    Returns
    -------
    omat or arro
        The inverse (``out`` itself when it is given).

    Raises
    ------
    numpy.linalg.LinAlgError
        If the real part is singular.

    Examples
    --------
    >>> K = oti.zeros((1, 1), order=1) + 2.0 + oti.e(1, order=1)
    >>> oti.inv_block(K).get_im(1)[0, 0]
    -0.25
    """

    cdef omat ores, o_arr
    cdef arro a_arr
    cdef arro_t ares = arro_init()
    cdef int status

    if isinstance(arr, omat):

        o_arr = arr

        if oarr_nrows(&o_arr.arr) != oarr_ncols(&o_arr.arr):

            raise ValueError("inv_block: matrix must be square")

        # end if

        if out is not None and isinstance(out, omat):

            ores = _soa_out_target(<omat>out, o_arr.shape)

            with nogil:

                status = oarr_inv_to(&o_arr.arr, &ores.arr, _dhl)

            # end with

            _status("inv_block", status)
            return out

        # end if

        ores = omat.__new__(omat)

        with nogil:

            status = oarr_inv_to(&o_arr.arr, &ores.arr, _dhl)

        # end with

        _soa_ok("inv_block", status, &ores.arr)
        return _finish(ores, out)

    elif isinstance(arr, arro):

        a_arr = arr

        if arro_nrows(&a_arr.arr) != arro_ncols(&a_arr.arr):

            raise ValueError("inv_block: matrix must be square")

        # end if

        with nogil:

            status = arro_inv_to(&a_arr.arr, &ares, _dhl)

        # end with

        _aos_ok("inv_block", status, &ares)
        return _finish(arro.wrap(ares), out)

    # end if

    raise TypeError("Unsupported types at Block-solver inverse operation.")

# end function
# --------------------------------------------------------------------------------------------------------


cdef extern from "oti/full/dense/soa/kernels.h" nogil:

    enum:
        OTI_ROM_OUTER
        OTI_ROM_ELEMENTWISE

    int oti_rom_build_im_map(const bases_t *pos_eff, bases_t k_eff, bases_t k_F, ord_t top,
                             uint64_t *im_map)


# ********************************************************************************************************
cdef object _rom_nd_to_numpy(ndarr_t *src):
    """
    Convert a compact retained ``ndarr_t`` to a Python ``float`` (0-D) or ``np.ndarray``, then
    release ``src``.
    """

    cdef object out
    cdef tuple shp
    cdef int32_t d
    cdef np.ndarray arr

    if src.ndim == 0:
        out = float(nd_f64(src)[0])
        nd_release(src)
        return out

    shp = tuple([src.shape[d] for d in range(src.ndim)])
    if (src.flags & ND_F_CONTIG) and not (src.flags & ND_C_CONTIG):
        arr = np.empty(shp, dtype=np.float64, order="F")
    else:
        arr = np.empty(shp, dtype=np.float64, order="C")

    if arr.size > 0:
        memcpy(arr.data, src.data, <size_t>arr.size * sizeof(coeff_t))

    nd_release(src)
    return arr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _rom_wrap_real_delta(object obj, coeff_t *scalar_slot, ndarr_t *desc, list keep):
    """
    Wrap a real scalar or real ``np.ndarray`` into a temporary ``ndarr_t`` descriptor.
    """

    cdef np.ndarray arr
    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef int64_t strides[OTI_ND_MAXDIM]
    cdef int32_t d, ndim

    nd_init_empty(desc)

    if not isinstance(obj, np.ndarray):
        scalar_slot[0] = <coeff_t>float(obj)
        _status("rom_eval", nd_wrap_trusted(<void *>scalar_slot, OTI_F64, 0, NULL, NULL, 0, desc))
        return

    arr = np.asarray(obj, dtype=np.float64)
    ndim = arr.ndim
    if ndim > OTI_ND_MAXDIM:
        raise ValueError(_ndmsg("rank_limit", "pyoti.dense", OTI_ND_MAXDIM))

    if any(st % 8 != 0 for st in (<object>arr).strides):
        arr = arr.copy(order="C")

    keep.append(arr)
    for d in range(ndim):
        dims[d] = arr.shape[d]
        strides[d] = arr.strides[d] // 8

    _status("rom_eval", nd_wrap_trusted(<void *>arr.data if arr.size > 0 else NULL,
                                        OTI_F64, ndim, dims, strides, 0, desc))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _rom_check_status(int status, str mode):
    """
    Translate C ``rom_eval`` error statuses into Python exceptions.
    """

    if status == OTI_OK:
        return None
    if status == OTI_ERR_SHAPE:
        raise ValueError("rom_eval: incompatible delta or operand shapes for mode='{0}'".format(mode))
    if status == OTI_ERR_DTYPE:
        raise TypeError("rom_eval: real delta arrays must have a real numeric dtype")
    if status == OTI_ERR_INDEX:
        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))
    if status == OTI_ERR_ARGUMENT:
        raise ValueError("rom_eval: invalid bases, mode, or argument")
    _status("rom_eval", status)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _rom_eval_scalar_object(const otinum_t *num, dict lookup):
    """
    Pruned colex-recurrence fallback for one ``otinum_t`` with arbitrary Python-object deltas.
    """

    cdef bases_t k = num.nact
    cdef ord_t top = 0 if k == 0 else min(num.act_order, num.trc_order), p
    cdef list eff_deltas = []
    cdef list pos_eff = []
    cdef bases_t u, k_eff
    cdef uint64_t off_eff, dst, idx, nprev
    cdef uint64_t map_stk[512]
    cdef bases_t pos_stk[64]
    cdef bases_t *pos_ptr = pos_stk
    cdef uint64_t *im_map = NULL
    cdef ndir_t n_im = 0
    cdef coeff_t coeff
    cdef list prev, cur
    cdef object res, m, dv

    for u in range(k):
        b = u + 1
        if b in lookup:
            dv = lookup[b]
            if not (isinstance(dv, Real) and not isinstance(dv, complex) and float(dv) == 0.0):
                pos_eff.append(u)
                eff_deltas.append(dv)

    k_eff = <bases_t>len(eff_deltas)
    res = num.re

    if top == 0 or k_eff == 0:
        return res

    if k_eff > 64:
        pos_ptr = <bases_t *>malloc(<size_t>k_eff * sizeof(bases_t))
        if pos_ptr == NULL:
            raise MemoryError("rom_eval: allocation failed")
    for u in range(k_eff):
        pos_ptr[u] = <bases_t>pos_eff[u]

    n_im = sshelp_ndir_total(k_eff, top)
    if k_eff < k:
        if n_im <= 512:
            im_map = map_stk
        else:
            im_map = <uint64_t *>malloc(<size_t>n_im * sizeof(uint64_t))
            if im_map == NULL:
                if pos_ptr != pos_stk:
                    free(pos_ptr)
                raise MemoryError("rom_eval: allocation failed")
        if oti_rom_build_im_map(pos_ptr, k_eff, k, top, im_map) != OTI_OK:
            if im_map != map_stk:
                free(im_map)
            if pos_ptr != pos_stk:
                free(pos_ptr)
            raise MemoryError("rom_eval: allocation failed")

    try:
        for u in range(k_eff):
            coeff = num.p_im[im_map[u] if im_map != NULL else <uint64_t>u]
            if coeff != 0.0:
                res = res + eff_deltas[u] * coeff

        if top >= 2:
            prev = list(eff_deltas)
            for p in range(2, top + 1):
                off_eff = <uint64_t>sshelp_order_offset(k_eff, p)
                cur = [] if p < top else None
                dst = 0
                for u in range(k_eff):
                    nprev = <uint64_t>sshelp_ndir_order(<bases_t>(u + 1), <ord_t>(p - 1))
                    dv = eff_deltas[u]
                    for idx in range(nprev):
                        m = prev[idx] * dv
                        if cur is not None:
                            cur.append(m)
                        coeff = num.p_im[im_map[off_eff + dst] if im_map != NULL else (off_eff + dst)]
                        if coeff != 0.0:
                            res = res + m * coeff
                        dst += 1
                if cur is not None:
                    prev = cur
    finally:
        if im_map != NULL and im_map != map_stk:
            free(im_map)
        if pos_ptr != pos_stk:
            free(pos_ptr)

    return res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _rom_eval_foreign(object value, list b_list, list d_list, str mode):
    """
    Python-object fallback for ``rom_eval`` (e.g. SymPy symbols or ``pyoti.sparse`` values).
    """

    cdef dict lookup = {b: d for b, d in zip(b_list, d_list)}
    cdef otinum s
    cdef omat S
    cdef arro A
    cdef uint64_t e, t, npts, M
    cdef tuple shp_f, shp_pts, shp_out
    cdef list arr_objs
    cdef object out, pt_dict

    if isinstance(value, otinum):
        s = value
        return _rom_eval_scalar_object(&s.num, lookup)

    if isinstance(value, omat):
        S = value
        shp_f = S.shape
        M = oarr_size(&S.arr)
        any_obj_arr = any(isinstance(d, np.ndarray) for d in d_list)
        if not any_obj_arr:
            out = np.empty(shp_f, dtype=object)
            flat = out.ravel()
            for e in range(M):
                idx_nd = np.unravel_index(e, shp_f)
                s = S[idx_nd]
                flat[e] = _rom_eval_scalar_object(&s.num, lookup)
            return out

        arr_objs = [np.asarray(d, dtype=object) for d in d_list]
        bcast = np.broadcast_arrays(*arr_objs)
        shp_pts = bcast[0].shape
        npts = bcast[0].size
        if mode == "outer":
            out = np.empty(shp_pts + shp_f, dtype=object)
            for t in range(npts):
                t_idx = np.unravel_index(t, shp_pts)
                pt_dict = {b_list[i]: bcast[i][t_idx] for i in range(len(b_list))}
                sub = out[t_idx].ravel()
                for e in range(M):
                    f_idx = np.unravel_index(e, shp_f)
                    s = S[f_idx]
                    sub[e] = _rom_eval_scalar_object(&s.num, pt_dict)
            return out

        shp_out = np.broadcast_shapes(shp_f, shp_pts)
        out = np.empty(shp_out, dtype=object)
        b_all = np.broadcast_arrays(np.empty(shp_f, dtype=np.int8), *arr_objs)
        for idx_o in np.ndindex(shp_out):
            f_idx = tuple(idx_o[len(shp_out) - len(shp_f) + k] % shp_f[k] for k in range(len(shp_f)))
            pt_dict = {b_list[i]: b_all[1 + i][idx_o] for i in range(len(b_list))}
            s = S[f_idx]
            out[idx_o] = _rom_eval_scalar_object(&s.num, pt_dict)
        return out

    if isinstance(value, arro):
        A = value
        return _rom_eval_foreign(_order_to_soa(A, "rom_eval"), b_list, d_list, mode)

    raise TypeError("rom_eval: unsupported type {0}".format(type(value).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _order_rom_eval(value, bases, deltas, mode="outer", order=None):
    """
    Unified Taylor-polynomial (ROM) evaluation for ``otinum``, ``omat`` (including
    ``pyoti.static.omatmXnY``), and ``arro``.
    """

    cdef int32_t c_mode
    cdef ord_t trc_out = 0
    cdef bint has_order = (order is not None)
    cdef bint has_oti = False, has_foreign = False, has_array = False, all_scalar = True
    cdef Py_ssize_t nb, i
    cdef list b_list, d_list, keep, o_keep
    cdef set b_seen
    cdef object b, d
    cdef bases_t nact
    cdef bases_t c_bases_stk[64]
    cdef bases_t *c_bases = c_bases_stk
    cdef coeff_t c_real_stk[64]
    cdef coeff_t *c_real = c_real_stk
    cdef ndarr_t d_nd_stk[64]
    cdef ndarr_t *d_nd = d_nd_stk
    cdef const ndarr_t *d_nd_p_stk[64]
    cdef const ndarr_t **d_nd_p = d_nd_p_stk
    cdef const otinum_t *d_ot_p_stk[64]
    cdef const otinum_t **d_ot_p = d_ot_p_stk
    cdef otinum_t tmp_ot_stk[64]
    cdef otinum_t *tmp_ot = tmp_ot_stk
    cdef bint tmp_ot_used_stk[64]
    cdef bint *tmp_ot_used = tmp_ot_used_stk
    cdef const oarr_t *d_oa_p_stk[64]
    cdef const oarr_t **d_oa_p = d_oa_p_stk
    cdef otinum s
    cdef omat S, tmp_o
    cdef arro A
    cdef otinum_t sres = oti_init()
    cdef otinum_t tmp_ot_0 = oti_init()
    cdef oarr_t ores
    cdef ndarr_t nd_res
    cdef coeff_t sval = 0.0
    cdef int status = OTI_OK
    cdef ord_t d_ord, max_ord = 0

    oarr_init_empty(&ores)
    nd_init_empty(&nd_res)

    if mode == "outer":
        c_mode = OTI_ROM_OUTER
    elif mode == "elementwise":
        c_mode = OTI_ROM_ELEMENTWISE
    else:
        raise ValueError("rom_eval: mode must be 'outer' or 'elementwise', got {0!r}".format(mode))

    if has_order:
        if not isinstance(order, (int, np.integer)) or isinstance(order, bool):
            raise TypeError("rom_eval: order must be an integer or None")
        if order < 0 or order > _MAXORDER_OTI:
            raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))
        trc_out = <ord_t>order

    if bases is None:
        if isinstance(value, otinum):
            nact = (<otinum>value).num.nact
        elif isinstance(value, omat):
            nact = oarr_nact(&(<omat>value).arr)
        elif isinstance(value, arro):
            nact = _order_aos_nact(value)
        else:
            raise TypeError("rom_eval: unsupported type {0}".format(type(value).__name__))
        b_list = list(range(1, nact + 1))
        d_list = [deltas] * len(b_list)
    else:
        b_list = list(bases)
        d_list = list(deltas)

    if len(b_list) != len(d_list):
        raise ValueError("Both bases and deltas must have the same dimension")

    nb = len(b_list)
    b_seen = set()
    for i in range(nb):
        b = b_list[i]
        if type(b) is not int:
            if not isinstance(b, (int, np.integer)) or isinstance(b, bool):
                raise ValueError("rom_eval: base labels must be between 1 and 65535")
            b = int(b)
        if b < 1 or b > 65535:
            raise ValueError("rom_eval: base labels must be between 1 and 65535")
        if b in b_seen:
            raise ValueError("rom_eval: duplicate base label {0}".format(b))
        b_seen.add(b)
        b_list[i] = b

    for i in range(nb):
        d = d_list[i]
        if type(d) is float or type(d) is int:
            pass
        elif isinstance(d, otinum):
            has_oti = True
            d_ord = (<otinum>d).num.trc_order
            if d_ord > max_ord:
                max_ord = d_ord
        elif isinstance(d, omat):
            has_oti = True
            has_array = True
            all_scalar = False
            d_ord = oarr_trc_order(&(<omat>d).arr)
            if d_ord > max_ord:
                max_ord = d_ord
        elif isinstance(d, arro):
            has_oti = True
            has_array = True
            all_scalar = False
            d_ord = d.order
            if d_ord > max_ord:
                max_ord = d_ord
        elif _is_real_ndarray(d):
            has_array = True
            all_scalar = False
        elif isinstance(d, Real) and not isinstance(d, complex):
            pass
        else:
            has_foreign = True

    if has_foreign:
        return _rom_eval_foreign(value, b_list, d_list, mode)

    if nb > 64:
        c_bases = <bases_t *>malloc(<size_t>nb * sizeof(bases_t))
        if c_bases == NULL:
            raise MemoryError("rom_eval: allocation failed")

    for i in range(nb):
        c_bases[i] = <bases_t>b_list[i]

    try:
        # ---- Route 1: All deltas are real ----
        if not has_oti:
            if all_scalar:
                if nb > 64:
                    c_real = <coeff_t *>malloc(<size_t>nb * sizeof(coeff_t))
                    if c_real == NULL:
                        raise MemoryError("rom_eval: allocation failed")
                for i in range(nb):
                    c_real[i] = <coeff_t>float(d_list[i])

                if isinstance(value, otinum):
                    s = value
                    status = oti_rom_eval_bases(&s.num, c_bases, <bases_t>nb, c_real, &sval)
                    _rom_check_status(status, mode)
                    return float(sval)

                S = _order_to_soa(value, "rom_eval")
                with nogil:
                    status = oarr_rom_eval_real_1pt_to(&S.arr, c_bases, <bases_t>nb, c_real,
                                                      &nd_res)
                _rom_check_status(status, mode)
                return _rom_nd_to_numpy(&nd_res)

            keep = []
            if nb > 64:
                c_real = <coeff_t *>malloc(<size_t>nb * sizeof(coeff_t))
                d_nd   = <ndarr_t *>malloc(<size_t>nb * sizeof(ndarr_t))
                d_nd_p = <const ndarr_t **>malloc(<size_t>nb * sizeof(const ndarr_t *))
                if c_real == NULL or d_nd == NULL or d_nd_p == NULL:
                    raise MemoryError("rom_eval: allocation failed")
            for i in range(nb):
                _rom_wrap_real_delta(d_list[i], &c_real[i], &d_nd[i], keep)
                d_nd_p[i] = &d_nd[i]

            if isinstance(value, otinum):
                s = value
                with nogil:
                    status = oti_rom_eval_real_to(&s.num, c_bases, <bases_t>nb, d_nd_p, &nd_res)
                _rom_check_status(status, mode)
                return _rom_nd_to_numpy(&nd_res)

            S = _order_to_soa(value, "rom_eval")
            with nogil:
                status = oarr_rom_eval_real_to(&S.arr, c_bases, <bases_t>nb, d_nd_p, c_mode,
                                               &nd_res)
            _rom_check_status(status, mode)
            return _rom_nd_to_numpy(&nd_res)

        # ---- Route 2: Native dense OTI (pure or mixed real + OTI) ----
        if not has_order:
            trc_out = max_ord

        if isinstance(value, otinum) and all_scalar:
            if nb > 64:
                d_ot_p      = <const otinum_t **>malloc(<size_t>nb * sizeof(const otinum_t *))
                tmp_ot      = <otinum_t *>malloc(<size_t>nb * sizeof(otinum_t))
                tmp_ot_used = <bint *>malloc(<size_t>nb * sizeof(bint))
                if d_ot_p == NULL or tmp_ot == NULL or tmp_ot_used == NULL:
                    raise MemoryError("rom_eval: allocation failed")
            for i in range(nb):
                d = d_list[i]
                if isinstance(d, otinum):
                    tmp_ot_used[i] = False
                    d_ot_p[i] = &(<otinum>d).num
                else:
                    tmp_ot_used[i] = True
                    tmp_ot[i] = oti_create_r(<coeff_t>float(d), 0)
                    d_ot_p[i] = &tmp_ot[i]

            try:
                s = value
                with nogil:
                    status = oti_rom_eval_oti_scalar_to(&s.num, c_bases, <bases_t>nb, d_ot_p,
                                                        trc_out, &sres, _dhl)
                _rom_check_status(status, mode)
                return otinum.wrap(sres)
            finally:
                for i in range(nb):
                    if tmp_ot_used[i]:
                        oti_free(&tmp_ot[i])

        o_keep = []
        if nb > 64:
            d_oa_p = <const oarr_t **>malloc(<size_t>nb * sizeof(const oarr_t *))
            if d_oa_p == NULL:
                raise MemoryError("rom_eval: allocation failed")

        for i in range(nb):
            d = d_list[i]
            if isinstance(d, omat):
                tmp_o = d
            elif isinstance(d, arro):
                tmp_o = _order_to_soa(d, "rom_eval")
            elif isinstance(d, otinum):
                tmp_o = omat.__new__(omat)
                oarr_init_empty(&tmp_o.arr)
                status = oarr_from_oti_to(&(<otinum>d).num, &tmp_o.arr)
                _soa_ok("rom_eval", status, &tmp_o.arr)
            elif _is_real_ndarray(d):
                tmp_o = _soa_from_numpy(d, 0, ND_LAYOUT_C)
            else:
                tmp_o = omat.__new__(omat)
                oarr_init_empty(&tmp_o.arr)
                tmp_ot_0 = oti_create_r(<coeff_t>float(d), 0)
                status = oarr_from_oti_to(&tmp_ot_0, &tmp_o.arr)
                oti_free(&tmp_ot_0)
                _soa_ok("rom_eval", status, &tmp_o.arr)
            o_keep.append(tmp_o)
            d_oa_p[i] = &tmp_o.arr

        tmp_o = omat.__new__(omat)
        oarr_init_empty(&tmp_o.arr)
        if isinstance(value, otinum):
            s = value
            with nogil:
                status = oti_rom_eval_oti_to(&s.num, c_bases, <bases_t>nb, d_oa_p, trc_out,
                                             &tmp_o.arr, _dhl)
        else:
            S = _order_to_soa(value, "rom_eval")
            with nogil:
                status = oarr_rom_eval_oti_to(&S.arr, c_bases, <bases_t>nb, d_oa_p, trc_out,
                                              c_mode, &tmp_o.arr, _dhl)

        if status != OTI_OK:
            oarr_free(&tmp_o.arr)
            _rom_check_status(status, mode)
        if oarr_ndim(&tmp_o.arr) == 0:
            status = oarr_get_elem_to(&tmp_o.arr, 0, NULL, &sres)
            oarr_free(&tmp_o.arr)
            if status != OTI_OK:
                oti_free(&sres)
                _status("rom_eval", status)
            return otinum.wrap(sres)
        return tmp_o
    finally:
        if c_bases != c_bases_stk:
            free(c_bases)
        if c_real != c_real_stk:
            free(c_real)
        if d_nd != d_nd_stk:
            free(d_nd)
        if d_nd_p != d_nd_p_stk:
            free(d_nd_p)
        if d_ot_p != d_ot_p_stk:
            free(d_ot_p)
        if tmp_ot != tmp_ot_stk:
            free(tmp_ot)
        if tmp_ot_used != tmp_ot_used_stk:
            free(tmp_ot_used)
        if d_oa_p != d_oa_p_stk:
            free(d_oa_p)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _order_get_all_ims(value, nbasis, order, bint derivs):
    """
    Export every coefficient (or derivative) in the layout of matso.get_all_ims.

    Parameters
    ----------
    value : otinum or omat or arro
        Value to export.
    nbasis : int
        Number of global bases of the layout.
    order : int
        Highest order of the layout.
    derivs : bool
        True to export derivatives.

    Returns
    -------
    numpy.ndarray
        For arrays, shape (C(nbasis + order, order), nrows, ncols); entry [d, i, j] is global
        position d (0 = real part, then orders by global index) of element (i, j). For an array of
        rank above 2, shape (C(nbasis + order, order), *shape). For a scalar, shape
        (C(nbasis + order, order),). Directions using a base above ``nbasis`` are left out.

    Raises
    ------
    MemoryError
        If the layout exceeds the dense byte budget (``dn_max_bytes``).
    """

    cdef object ndir
    cdef np.ndarray[np.float64_t, ndim=3] res
    cdef np.ndarray[np.float64_t, ndim=1] vec
    cdef otinum s_val
    cdef omat S
    cdef arro A
    cdef uint64_t i, j, nr, nc, stride_a
    cdef bases_t nb_c
    cdef ord_t ord_c
    cdef coeff_t *p_out
    cdef int status

    if nbasis < 0 or nbasis > 65535:

        raise ValueError("get_all_ims: nbasis must be between 0 and 65535")

    # end if

    _check_order(order)
    nb_c = nbasis
    ord_c = order
    ndir = comb(nbasis + order, order)

    if isinstance(value, otinum):

        s_val = value
        _order_check_bytes(ndir, "get_all_ims")
        vec = np.zeros(ndir, dtype=np.float64)
        p_out = <coeff_t *>vec.data

        with nogil:

            oti_get_all_ims_to(&s_val.num, nb_c, ord_c, derivs, p_out, 1)

        # end with

        return vec

    elif isinstance(value, omat):

        S = value
        _order_check_bytes(ndir * oarr_nrows(&S.arr) * oarr_ncols(&S.arr), "get_all_ims")
        res = np.empty((ndir, oarr_nrows(&S.arr), oarr_ncols(&S.arr)), dtype=np.float64)

        if res.size > 0:

            p_out = <coeff_t *>res.data

            with nogil:

                status = oarr_get_all_ims_to(&S.arr, nb_c, ord_c, derivs, p_out)

            # end with

            _status("get_all_ims", status)

        # end if

        # A rank above 2: (ndir, *shape), the same C-order memory (elements in C order).
        return res if oarr_ndim(&S.arr) <= 2 else res.reshape((ndir,) + tuple(value.shape))

    elif isinstance(value, arro):

        A = value
        nr = arro_nrows(&A.arr)
        nc = arro_ncols(&A.arr)
        stride_a = nr * nc
        _order_check_bytes(ndir * nr * nc, "get_all_ims")
        res = np.zeros((ndir, nr, nc), dtype=np.float64)
        p_out = <coeff_t *>res.data

        with nogil:

            for i in range(nr):

                for j in range(nc):

                    oti_get_all_ims_to(&arro_data(&A.arr)[j + i * nc], nb_c, ord_c, derivs,
                                       p_out + i * nc + j, stride_a)

                # end for

            # end for

        # end with

        # Row-major elements: a rank above 2 is (ndir, *shape) over the same memory.
        return res if arro_ndim(&A.arr) <= 2 else res.reshape((ndir,) + tuple(value.shape))

    # end if

    raise TypeError("get_all_ims: unsupported type {0}".format(type(value).__name__))

# end function
# --------------------------------------------------------------------------------------------------------
