# Phase 2: order and derivative plumbing, truncated products, rom_eval, interp1d, inv_block.
# (PLAN-semisparse-sparse-leveling.md)
#
# Module functions keep the names and signatures of pyoti.sparse. The kernels are in C
# (src/c/semisparse/{scalar,soa}/utils.c); AoS arrays run the scalar kernels per element, or go
# through the SoA layout for matrix products. Methods of the classes (rom_eval*, get_all_ims,
# get_all_derivs, extract_im, extract_deriv) delegate to the _order_* helpers below.


# ********************************************************************************************************
cdef object _order_out(object result, object out):
    """
    Return a result, or copy it into a holder of the same type.

    Parameters
    ----------
    result : ssotinum or oarrss or arrss
        Computed result.
    out : object
        Holder, or None.

    Returns
    -------
    object
        ``result`` when ``out`` is None, otherwise ``out`` itself.
    """

    cdef int status

    if out is None:

        return result

    # end if

    if isinstance(result, ssotinum) and isinstance(out, ssotinum):

        status = ssoti_copy_to(&(<ssotinum>result).num, &(<ssotinum>out).num)
        _status("out", status)

    elif isinstance(result, oarrss) and isinstance(out, oarrss):

        if _out_fits(out.shape, result.shape):

            _soa_store_out(<oarrss>out, <oarrss>result)

        else:

            if oarrss_is_shared(&(<oarrss>out).arr):

                _status("out", OTI_ERR_BUSY)

            # end if

            with nogil:

                status = oarrss_copy_to(&(<oarrss>result).arr, &(<oarrss>out).arr)

            # end with

            _status("out", status)

        # end if

    elif isinstance(result, arrss) and isinstance(out, arrss):

        with nogil:

            status = arrss_copy_to(&(<arrss>result).arr, &(<arrss>out).arr)

        # end with

        _status("out", status)

    else:

        raise TypeError("out must be a {0}, got {1}".format(type(result).__name__,
                                                           type(out).__name__))

    # end if

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrss _order_to_soa(object value, str op):
    """
    Return a SoA view of an array operand: SoA as is, AoS converted, real arrays copied.

    Parameters
    ----------
    value : oarrss or arrss or array_like
        Array operand.
    op : str
        Operation name, for error messages.

    Returns
    -------
    oarrss
        SoA array (the operand itself when it already is one).
    """

    cdef oarrss_t res
    cdef object real
    cdef int status

    if isinstance(value, oarrss):

        return value

    # end if

    if isinstance(value, arrss):

        oarrss_init_empty(&res)

        with nogil:

            status = arrss_to_oarrss(&(<arrss>value).arr, &res)

        # end with

        _soa_ok(op, status, &res)
        return oarrss.wrap(res)

    # end if

    if isinstance(value, (np.ndarray, list, tuple)):

        real = np.asarray(value, dtype=np.float64)
        return oarrss.from_real(real)

    # end if

    raise TypeError("{0}: unsupported operand type {1}".format(op, type(value).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef arrss _order_to_aos(oarrss value):
    """
    Convert a SoA array to AoS.

    Parameters
    ----------
    value : oarrss
        SoA array.

    Returns
    -------
    arrss
        Newly allocated AoS array.
    """

    cdef arrss_t res = arrss_init()
    cdef int status

    with nogil:

        status = arrss_from_oarrss(&value.arr, &res)

    # end with

    _aos_ok("to_aos", status, &res)
    return arrss.wrap(res)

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
def get_order_im(order, val, out=None):
    """
    Extract one order of a semi-sparse value, with every other order (and the real part) zeroed.

    Same call as ``pyoti.sparse.get_order_im``. Order 0 keeps only the real part.

    Parameters
    ----------
    order : int
        Order to keep.
    val : ssotinum or oarrss or arrss
        Value.
    out : same type as val, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        The order-``order`` part; ``out`` itself when it is given.

    Examples
    --------
    >>> x = oti.e(1, order=2) + 3 * oti.e([1, 2], order=2)
    >>> oti.get_order_im(2, x).get_im([1, 2])
    3.0
    """

    cdef ssotinum_t sres = ssoti_init()
    cdef oarrss_t ores
    cdef arrss_t ares = arrss_init()
    cdef ord_t c_ord
    cdef int status

    oarrss_init_empty(&ores)

    if order < 0 or order > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

    c_ord = <ord_t>order

    if isinstance(val, ssotinum):

        with nogil:

            status = ssoti_get_order_im_to(c_ord, &(<ssotinum>val).num, &sres)

        # end with

        _ss_ok("get_order_im", status, &sres)
        return _order_out(ssotinum.wrap(sres), out)

    elif isinstance(val, oarrss):

        with nogil:

            status = oarrss_get_order_im_to(c_ord, &(<oarrss>val).arr, &ores)

        # end with

        _soa_ok("get_order_im", status, &ores)
        return _order_out(_same_nd(oarrss.wrap(ores), val), out)

    elif isinstance(val, arrss):

        with nogil:

            status = arrss_get_order_im_to(c_ord, &(<arrss>val).arr, &ares, _dhl)

        # end with

        _aos_ok("get_order_im", status, &ares)
        return _order_out(_same_nd(arrss.wrap(ares), val), out)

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
    val : ssotinum or oarrss or arrss
        Value.
    out : object
        Holder, or None.
    deriv : bool
        True to extract derivatives.

    Returns
    -------
    object
        Result; ``out`` itself when it is given.
    """

    cdef tuple pair = _direction(humdir)
    cdef imdir_t idx = pair[0]
    cdef ord_t order = pair[1]
    cdef ssotinum_t sres = ssoti_init()
    cdef oarrss_t ores
    cdef arrss A, R
    cdef uint64_t e
    cdef int status = 0

    oarrss_init_empty(&ores)

    if isinstance(val, ssotinum):

        with nogil:

            if deriv:

                status = ssoti_extract_deriv_to(idx, order, &(<ssotinum>val).num, &sres)

            else:

                status = ssoti_extract_im_to(idx, order, &(<ssotinum>val).num, &sres)

            # end if

        # end with

        _ss_ok("extract_deriv" if deriv else "extract_im", status, &sres)
        return _order_out(ssotinum.wrap(sres), out)

    elif isinstance(val, oarrss):

        with nogil:

            if deriv:

                status = oarrss_extract_deriv_to(idx, order, &(<oarrss>val).arr, &ores)

            else:

                status = oarrss_extract_im_to(idx, order, &(<oarrss>val).arr, &ores)

            # end if

        # end with

        _soa_ok("extract_deriv" if deriv else "extract_im", status, &ores)
        return _order_out(_same_nd(oarrss.wrap(ores), val), out)

    elif isinstance(val, arrss):

        A = val
        R = arrss.wrap(arrss_zeros(arrss_nrows(&A.arr), arrss_ncols(&A.arr), 0))

        with nogil:

            for e in range(arrss_size(&A.arr)):

                if deriv:

                    status = ssoti_extract_deriv_to(idx, order, &arrss_data(&A.arr)[e], &arrss_data(&R.arr)[e])

                else:

                    status = ssoti_extract_im_to(idx, order, &arrss_data(&A.arr)[e], &arrss_data(&R.arr)[e])

                # end if

                if status != 0:

                    break

                # end if

            # end for

        # end with

        _status("extract_deriv" if deriv else "extract_im", status)
        return _order_out(_same_nd(R, A), out)

    # end if

    raise TypeError("Unsupported type {0} at extract_{1}.".format(type(val).__name__,
                                                                 "deriv" if deriv else "im"))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def extract_im(humdir, val, out=None):
    """
    Extract the coefficients that contain an imaginary direction, divided by it.

    Same call and result as ``pyoti.sparse.extract_im``: coefficient d / g of the result is
    coefficient d of ``val``. The result keeps the active set, with truncation order lowered by the
    order of the direction.

    Parameters
    ----------
    humdir : int or list or tuple or rawdir
        Direction g.
    val : ssotinum or oarrss or arrss
        Value.
    out : same type as val, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Extracted value; ``out`` itself when it is given.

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
    val : ssotinum or oarrss or arrss
        Value.
    out : same type as val, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Extracted value; ``out`` itself when it is given.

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
    of that order (one direction when there is none). Order 0 exports the real part.

    Parameters
    ----------
    ordi : int
        Order to export.
    tmp : oarrss or arrss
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

    cdef oarrss S
    cdef arrss A
    cdef bases_t mb = 0, mbe
    cdef uint64_t i, j, nr, nc
    cdef object width
    cdef ord_t c_ordi
    cdef ndir_t c_width
    cdef np.ndarray[np.float64_t, ndim=2] res

    if ordi < 0 or ordi > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

    if isinstance(tmp, oarrss):

        S = tmp

        if ordi > 0:

            mb = oarrss_order_max_base(ordi, &S.arr)

        # end if

        c_ordi = <ord_t>ordi
        width = _order_width(ordi, mb)
        c_width = <ndir_t>width
        res = np.empty((oarrss_nrows(&S.arr), oarrss_ncols(&S.arr) * width), dtype=np.float64)

        if res.size > 0:

            with nogil:

                status = oarrss_get_order_im_array_to(c_ordi, &S.arr, c_width, <coeff_t *>res.data)

            # end with

            _status("get_order_im_array", status)

        # end if

        return res

    elif isinstance(tmp, arrss):

        A = tmp
        nr = arrss_nrows(&A.arr)
        nc = arrss_ncols(&A.arr)

        if ordi > 0:

            for i in range(arrss_size(&A.arr)):

                mbe = ssoti_order_max_base(ordi, &arrss_data(&A.arr)[i])
                mb = mbe if mbe > mb else mb

            # end for

        # end if

        width = _order_width(ordi, mb)
        res = np.zeros((nr, nc * width), dtype=np.float64)

        for i in range(nr):

            for j in range(nc):

                ssoti_scatter_order_im(ordi, &arrss_data(&A.arr)[j + i * nc], width, &res[i, j], nc)

            # end for

        # end for

        return res

    # end if

    raise TypeError("Unsupported type {0} at get_order_im_array.".format(type(tmp).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def set_order_im_from_array(ordi, arr, tmp):
    """
    Add one order to an OTI array from a real matrix with the directions side by side.

    Same call as ``pyoti.sparse.set_order_im_from_array`` and the inverse layout of
    ``get_order_im_array``: ``arr[i, j + ncols * g]`` is added to element (i, j) along the
    order-``ordi`` direction with global index g. ``tmp`` is modified in place; its active set
    grows by the bases of every nonzero direction and its truncation order is raised to ``ordi``
    when lower. Order 0 adds to the real part.

    Parameters
    ----------
    ordi : int
        Order to add.
    arr : numpy.ndarray
        Real matrix of shape (nrows, ncols * width).
    tmp : oarrss or arrss
        Array that receives the coefficients.

    Examples
    --------
    >>> A = oti.zeros((1, 1), order=1)
    >>> oti.set_order_im_from_array(1, np.array([[0.0, 5.0]]), A)
    >>> A[0, 0].get_im(2)
    5.0
    """

    cdef np.ndarray[np.float64_t, ndim=2] vals = np.ascontiguousarray(arr, dtype=np.float64)
    cdef oarrss S
    cdef arrss A
    cdef uint64_t nr, nc, i, j
    cdef ndir_t width
    cdef ord_t c_ordi
    cdef int status = 0

    if ordi < 0 or ordi > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

    if isinstance(tmp, oarrss):

        nr = oarrss_nrows(&(<oarrss>tmp).arr)
        nc = oarrss_ncols(&(<oarrss>tmp).arr)

    elif isinstance(tmp, arrss):

        nr = arrss_nrows(&(<arrss>tmp).arr)
        nc = arrss_ncols(&(<arrss>tmp).arr)

    else:

        raise TypeError("Unsupported type {0} at set_order_im_from_array.".format(
            type(tmp).__name__))

    # end if

    if vals.shape[0] != nr or nc == 0 or vals.shape[1] % nc != 0:

        raise ValueError("set_order_im_from_array: array of shape {0} does not match {1}".format(
            (vals.shape[0], vals.shape[1]), (nr, nc)))

    # end if

    width = vals.shape[1] // nc

    if width == 0 or nr == 0:

        return None

    # end if

    c_ordi = <ord_t>ordi

    if isinstance(tmp, oarrss):

        S = tmp



        with nogil:

            status = oarrss_add_order_im_array(c_ordi, <coeff_t *>vals.data, width, &S.arr)

        # end with

        _status("set_order_im_array", status)

    else:

        A = tmp

        with nogil:

            for i in range(nr):

                for j in range(nc):

                    status = ssoti_add_order_im_global(c_ordi, &vals[i, j], width, nc,
                                                       &arrss_data(&A.arr)[j + i * nc])

                    if status != 0:

                        break

                    # end if

                # end for

                if status != 0:

                    break

                # end if

            # end for

        # end with

        _status("set_order_im_array", status)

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
    their order (ordlhs + ordrhs) product is kept. Order 0 selects the real part. The result is
    over the union of the active sets with the larger truncation order.

    Parameters
    ----------
    ordlhs : int
        Order taken from ``lhs``.
    lhs : oarrss or arrss
        Left matrix.
    ordrhs : int
        Order taken from ``rhs``.
    rhs : oarrss or arrss
        Right matrix.
    out : oarrss or arrss, optional
        Holder for the result (same type as the result).

    Returns
    -------
    oarrss or arrss
        The product (AoS only when both operands are AoS); ``out`` itself when it is given.

    Examples
    --------
    >>> K = oti.zeros((2, 2), order=2) + oti.e(1, order=2)
    >>> X = oti.zeros((2, 1), order=2) + 1.0
    >>> oti.trunc_dot(1, K, 0, X).get_im(1)[0, 0]
    2.0
    """

    cdef oarrss L, R
    cdef oarrss_t res
    cdef ord_t c_ordlhs, c_ordrhs
    cdef int status
    cdef int vectors
    cdef object product
    cdef bint aos = isinstance(lhs, arrss) and isinstance(rhs, arrss)

    oarrss_init_empty(&res)

    if ordlhs < 0 or ordlhs > _MAXORDER_OTI or ordrhs < 0 or ordrhs > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

    if not isinstance(lhs, (oarrss, arrss)) or not isinstance(rhs, (oarrss, arrss, np.ndarray)):

        raise TypeError("Unsupported types {0}, {1} at trunc_dot operation.".format(
            type(lhs).__name__, type(rhs).__name__))

    # end if

    L = _order_to_soa(lhs, "trunc_dot")
    R = _order_to_soa(rhs, "trunc_dot")
    vectors = (oarrss_ndim(&L.arr) == 1) + 2 * (oarrss_ndim(&R.arr) == 1)

    if oarrss_ndim(&L.arr) == 0 or oarrss_ndim(&R.arr) == 0:

        raise ValueError("trunc_dot: operands must have at least one dimension")

    # end if

    if oarrss_ndim(&L.arr) == 1:

        # numpy.dot's rule: a 1-D left operand is a row, a 1-D right operand a column (I3, k6).
        L = _as_row(L)

    # end if

    if oarrss_ncols(&L.arr) != oarrss_nrows(&R.arr):

        raise ValueError("trunc_dot: shapes {0} and {1} not aligned".format(lhs.shape, rhs.shape))

    # end if

    c_ordlhs = <ord_t>ordlhs
    c_ordrhs = <ord_t>ordrhs

    with nogil:

        status = oarrss_trunc_matmul_OO_to(c_ordlhs, &L.arr, c_ordrhs, &R.arr, &res, _dhl)

    # end with

    _soa_ok("trunc_dot", status, &res)

    product = oarrss.wrap(res)

    if vectors == 3:

        return _order_out(ssotinum.wrap(oarrss_get_item(0, 0, &(<oarrss>product).arr)), out)

    elif vectors != 0:

        _nd(product, 1)

    # end if

    if aos:

        return _order_out(_order_to_aos(product), out)

    # end if

    return _order_out(product, out)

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
    Olhs : ssotinum or oarrss or arrss
        First operand.
    Orhs : same type as Olhs
        Second operand, same shape.
    out : same type as Olhs, optional
        Holder for the result; may be one of the operands.

    Returns
    -------
    ssotinum or oarrss or arrss
        The order-``order`` part of the difference; ``out`` itself when it is given.

    Examples
    --------
    >>> a = 1 + oti.e(1, order=2) + oti.e([1, 1], order=2)
    >>> oti.trunc_sub(1, a, 0.5 * a).get_im(1)
    0.5
    """

    cdef ssotinum_t sres = ssoti_init()
    cdef oarrss_t ores
    cdef arrss A, B, C
    cdef uint64_t e
    cdef ord_t c_ord
    cdef int status = 0

    oarrss_init_empty(&ores)

    if order < 0 or order > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

    c_ord = <ord_t>order

    if isinstance(Olhs, ssotinum) and isinstance(Orhs, ssotinum):

        with nogil:

            status = ssoti_trunc_sub_to(c_ord, &(<ssotinum>Olhs).num, &(<ssotinum>Orhs).num, &sres)

        # end with

        _ss_ok("trunc_sub", status, &sres)
        return _order_out(ssotinum.wrap(sres), out)

    elif isinstance(Olhs, oarrss) and isinstance(Orhs, oarrss):

        with nogil:

            status = oarrss_trunc_sub_OO_to(c_ord, &(<oarrss>Olhs).arr, &(<oarrss>Orhs).arr, &ores)

        # end with

        _soa_ok("trunc_sub", status, &ores)
        return _order_out(_same_nd(oarrss.wrap(ores), Olhs), out)

    elif isinstance(Olhs, arrss) and isinstance(Orhs, arrss):

        A = Olhs
        B = Orhs

        if arrss_nrows(&A.arr) != arrss_nrows(&B.arr) or arrss_ncols(&A.arr) != arrss_ncols(&B.arr):

            raise ValueError("trunc_sub: shapes {0} and {1} differ".format(
                (arrss_nrows(&A.arr), arrss_ncols(&A.arr)), (arrss_nrows(&B.arr), arrss_ncols(&B.arr))))

        # end if

        C = arrss.wrap(arrss_zeros(arrss_nrows(&A.arr), arrss_ncols(&A.arr), 0))

        with nogil:

            for e in range(arrss_size(&A.arr)):

                status = ssoti_trunc_sub_to(c_ord, &arrss_data(&A.arr)[e], &arrss_data(&B.arr)[e],
                                            &arrss_data(&C.arr)[e])

                if status != 0:

                    break

                # end if

            # end for

        # end with

        _status("trunc_sub", status)
        return _order_out(_same_nd(C, A), out)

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

    Parameters
    ----------
    lhs : oarrss or arrss or numpy.ndarray
        First array.
    rhs : oarrss or arrss or numpy.ndarray
        Second array, same number of elements.
    out : ssotinum, optional
        Holder for the result.

    Returns
    -------
    ssotinum
        The dot product; ``out`` itself when it is given.

    Examples
    --------
    >>> a = oti.zeros((3, 1), order=1) + oti.e(1, order=1)
    >>> oti.dot_product(a, np.ones((1, 3))).get_im(1)
    3.0
    """

    cdef oarrss L, R
    cdef oarrss_t Lt, Rt
    cdef ssotinum_t res = ssoti_init()
    cdef bint same, vectors
    cdef int status

    oarrss_init_empty(&Lt)
    oarrss_init_empty(&Rt)

    # Gauss-point operands (semisparse/gauss/base.pxi) handle every mix, and out=, themselves.
    if isinstance(lhs, _ssfe) or isinstance(rhs, _ssfe):

        return _fe_dot_product(lhs, rhs, out)

    # end if

    if not isinstance(lhs, (oarrss, arrss)) and not isinstance(rhs, (oarrss, arrss)):

        raise TypeError("Unsupported types {0}, {1} at dot_product operation.".format(
            type(lhs).__name__, type(rhs).__name__))

    # end if

    L = _order_to_soa(lhs, "dot_product")
    R = _order_to_soa(rhs, "dot_product")

    if oarrss_size(&L.arr) != oarrss_size(&R.arr):

        raise ValueError(_ndmsg("size_mismatch", "dot_product",
                                (oarrss_nrows(&L.arr), oarrss_ncols(&L.arr)),
                                (oarrss_nrows(&R.arr), oarrss_ncols(&R.arr))))

    # end if

    same = (oarrss_nrows(&L.arr) == oarrss_nrows(&R.arr)
            and oarrss_ncols(&L.arr) == oarrss_ncols(&R.arr))
    vectors = ((oarrss_nrows(&L.arr) == 1 or oarrss_ncols(&L.arr) == 1)
               and (oarrss_nrows(&R.arr) == 1 or oarrss_ncols(&R.arr) == 1))

    if same or vectors:

        with nogil:

            status = oarrss_dot_product_OO_to(&L.arr, &R.arr, &res, _dhl)

        # end with

    else:

        # Column-major storage of the transposes is the row-major order of the operands.
        with nogil:

            status = oarrss_transpose_to(&L.arr, &Lt, _dhl)

            if status == 0:

                status = oarrss_transpose_to(&R.arr, &Rt, _dhl)

            # end if

            if status == 0:

                status = oarrss_dot_product_OO_to(&Lt, &Rt, &res, _dhl)

            # end if

            oarrss_free(&Lt)
            oarrss_free(&Rt)

        # end with

    # end if

    _ss_ok("dot_product", status, &res)

    return _order_out(ssotinum.wrap(res), out)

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
    x : ssotinum or float or oarrss or arrss
        Point(s) to interpolate at.
    xvals : oarrss or arrss
        Abscissas, n x 1.
    yvals : oarrss or arrss
        Ordinates, n x 1.
    out : same type as the result, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Interpolated value(s); ``out`` itself when it is given.

    Examples
    --------
    >>> xv = oti.zeros((2, 1)) + np.array([[0.0], [1.0]])
    >>> yv = oti.zeros((2, 1)) + np.array([[0.0], [2.0]])
    >>> oti.interp1d(0.5 + oti.e(1, order=1), xv, yv).get_im(1)
    2.0
    """

    cdef oarrss X = _order_to_soa(xvals, "interp1d")
    cdef oarrss Y = _order_to_soa(yvals, "interp1d")
    cdef oarrss P
    cdef ssotinum px
    cdef ssotinum_t sres = ssoti_init()
    cdef oarrss_t ores
    cdef int status

    oarrss_init_empty(&ores)

    if isinstance(x, Real):

        x = ssotinum(float(x))

    # end if

    if isinstance(x, ssotinum):

        px = x

        with nogil:

            status = oarrss_interp1d_o_to(&X.arr, &Y.arr, &px.num, &sres, _dhl)

        # end with

        _ss_ok("interp1d", status, &sres)
        return _order_out(ssotinum.wrap(sres), out)

    elif isinstance(x, (oarrss, arrss)):

        P = _order_to_soa(x, "interp1d")

        with nogil:

            status = oarrss_interp1d_O_to(&X.arr, &Y.arr, &P.arr, &ores, _dhl)

        # end with

        _soa_ok("interp1d", status, &ores)

        if isinstance(x, arrss):

            return _order_out(_same_nd(_order_to_aos(oarrss.wrap(ores)), x), out)

        # end if

        return _order_out(_same_nd(oarrss.wrap(ores), x), out)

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
    data : oarrss or arrss
        Data, flattened (a column in practice).
    size : int
        Window size, at least 1.

    Returns
    -------
    oarrss or arrss
        Filtered data as an n x 1 column, of the type of ``data``.

    Examples
    --------
    >>> d = oti.zeros((3, 1), order=1) + np.array([[0.0], [3.0], [6.0]])
    >>> oti.moving_average(d, 3).real[1, 0]
    3.0
    """

    cdef oarrss D = _order_to_soa(data, "moving_average")
    cdef oarrss_t res
    cdef uint64_t c_size
    cdef int status

    oarrss_init_empty(&res)

    if not isinstance(data, (oarrss, arrss)):

        raise TypeError("moving_average expects a semi-sparse array")

    # end if

    if size < 1:

        raise ValueError("moving_average: size must be at least 1")

    # end if

    c_size = <uint64_t>size

    with nogil:

        status = oarrss_moving_average_to(&D.arr, c_size, &res)

    # end with

    _soa_ok("moving_average", status, &res)

    if isinstance(data, arrss):

        return _same_nd(_order_to_aos(oarrss.wrap(res)), data)

    # end if

    return _same_nd(oarrss.wrap(res), data)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def inv_block(arr, out=None):
    """
    Matrix inverse by the order-by-order block solver.

    Same call as ``pyoti.sparse.inv_block``. The semi-sparse inverse is already a block solver
    (one LU factorization of the real part, then one multi-right-hand-side solve per order), so
    this is ``inv``.

    Parameters
    ----------
    arr : oarrss or arrss
        Square matrix with a nonsingular real part.
    out : same type as arr, optional
        Holder for the inverse.

    Returns
    -------
    oarrss or arrss
        The inverse; ``out`` itself when it is given.

    Examples
    --------
    >>> K = oti.zeros((1, 1), order=1) + 2.0 + oti.e(1, order=1)
    >>> oti.inv_block(K).get_im(1)[0, 0]
    -0.25
    """

    cdef oarrss_t ores
    cdef arrss_t ares = arrss_init()
    cdef oarrss soa_out
    cdef int status

    oarrss_init_empty(&ores)

    if isinstance(arr, oarrss):

        if oarrss_nrows(&(<oarrss>arr).arr) != oarrss_ncols(&(<oarrss>arr).arr):

            raise ValueError("inv_block: matrix must be square")

        # end if

        if _soa_direct_ok(out, arr.shape, &(<oarrss>arr).arr, NULL):

            soa_out = <oarrss>out

            with nogil:

                status = oarrss_inv_to(&(<oarrss>arr).arr, &soa_out.arr, _dhl)

            # end with

            _status("inv_block", status)
            return out

        # end if

        with nogil:

            status = oarrss_inv_to(&(<oarrss>arr).arr, &ores, _dhl)

        # end with

        _soa_ok("inv_block", status, &ores)
        return _order_out(_same_nd(oarrss.wrap(ores), arr), out)

    elif isinstance(arr, arrss):

        if arrss_nrows(&(<arrss>arr).arr) != arrss_ncols(&(<arrss>arr).arr):

            raise ValueError("inv_block: matrix must be square")

        # end if

        with nogil:

            status = arrss_inv_to(&(<arrss>arr).arr, &ares, _dhl)

        # end with

        _aos_ok("inv_block", status, &ares)
        return _order_out(_same_nd(arrss.wrap(ares), arr), out)

    # end if

    raise TypeError("Unsupported types at Block-solver inverse operation.")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef list _order_item_bases(const ssotinum_t *num):
    """
    Active bases of a native scalar.
    """

    cdef bases_t u

    return [num.p_bases[u] for u in range(num.nbases)]

# end function
# --------------------------------------------------------------------------------------------------------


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
    Wrap a real scalar or real ``np.ndarray`` into a temporary ``ndarr_t`` descriptor, retaining
    any newly materialized contiguous array in ``keep``.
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
        raise ValueError(_ndmsg("rank_limit", "pyoti.semisparse", OTI_ND_MAXDIM))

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
cdef object _rom_eval_scalar_object(const ssotinum_t *num, dict lookup):
    """
    Pruned colex-recurrence fallback for one ``ssotinum_t`` with arbitrary Python-object deltas.
    """

    cdef bases_t k = num.nbases
    cdef ord_t top = min(num.act_order, num.trc_order), p
    cdef list eff_deltas = []
    cdef list pos_eff = []
    cdef bases_t u, k_eff
    cdef uint64_t off_eff, off_F, dst, idx, nprev
    cdef uint64_t map_stk[512]
    cdef bases_t pos_stk[64]
    cdef bases_t *pos_ptr = pos_stk
    cdef uint64_t *im_map = NULL
    cdef ndir_t n_im = 0
    cdef coeff_t coeff
    cdef list prev, cur
    cdef object res, m, dv

    for u in range(k):
        b = num.p_bases[u]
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
        # Order 1.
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
    cdef ssotinum s
    cdef oarrss S
    cdef arrss A
    cdef ssotinum_t elem = ssoti_init()
    cdef uint64_t e, t, npts, M
    cdef tuple shp_f, shp_pts, shp_out
    cdef list vals, arr_objs
    cdef object out, pt_dict

    if isinstance(value, ssotinum):
        s = value
        return _rom_eval_scalar_object(&s.num, lookup)

    if isinstance(value, oarrss):
        S = value
        shp_f = S.shape
        M = oarrss_size(&S.arr)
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

    if isinstance(value, arrss):
        A = value
        return _rom_eval_foreign(_order_to_soa(A, "rom_eval"), b_list, d_list, mode)

    raise TypeError("rom_eval: unsupported type {0}".format(type(value).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _order_rom_eval(value, bases, deltas, mode="outer", order=None):
    """
    Unified Taylor-polynomial (ROM) evaluation for ``ssotinum``, ``oarrss``, and ``arrss``.

    Supports single points and n-D arrays of real, semi-sparse OTI (including mixed real + OTI),
    or arbitrary Python-object deltas.
    """

    cdef int32_t c_mode
    cdef ord_t trc_out = 0
    cdef bint has_order = (order is not None)
    cdef bint has_oti = False, has_foreign = False, has_array = False, all_scalar = True
    cdef Py_ssize_t nb, i
    cdef list b_list, d_list, keep, o_keep
    cdef set b_seen
    cdef object b, d, res_obj
    cdef bases_t c_bases_stk[64]
    cdef bases_t *c_bases = c_bases_stk
    cdef coeff_t c_real_stk[64]
    cdef coeff_t *c_real = c_real_stk
    cdef ndarr_t d_nd_stk[64]
    cdef ndarr_t *d_nd = d_nd_stk
    cdef const ndarr_t *d_nd_p_stk[64]
    cdef const ndarr_t **d_nd_p = d_nd_p_stk
    cdef const ssotinum_t *d_ss_p_stk[64]
    cdef const ssotinum_t **d_ss_p = d_ss_p_stk
    cdef ssotinum_t tmp_ss_stk[64]
    cdef ssotinum_t *tmp_ss = tmp_ss_stk
    cdef bint tmp_ss_used_stk[64]
    cdef bint *tmp_ss_used = tmp_ss_used_stk
    cdef const oarrss_t *d_oa_p_stk[64]
    cdef const oarrss_t **d_oa_p = d_oa_p_stk
    cdef ssotinum s
    cdef oarrss S, tmp_o
    cdef arrss A
    cdef ssotinum_t sres = ssoti_init()
    cdef oarrss_t ores
    cdef ndarr_t nd_res
    cdef ssotinum_t tmp_ss_0 = ssoti_init()
    cdef coeff_t sval = 0.0
    cdef uint64_t e
    cdef int status = OTI_OK
    cdef ord_t d_ord, max_ord = 0

    oarrss_init_empty(&ores)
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
        if isinstance(value, ssotinum):
            b_list = list((<ssotinum>value).active_bases)
        elif isinstance(value, oarrss):
            b_list = list((<oarrss>value).active_bases)
        elif isinstance(value, arrss):
            A = value
            b_list = []
            for e in range(arrss_size(&A.arr)):
                b_list.extend(_order_item_bases(&arrss_data(&A.arr)[e]))
            b_list = sorted(set(b_list))
        else:
            raise TypeError("rom_eval: unsupported type {0}".format(type(value).__name__))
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

    # Classify deltas.
    for i in range(nb):
        d = d_list[i]
        if type(d) is float or type(d) is int:
            pass
        elif isinstance(d, ssotinum):
            has_oti = True
            d_ord = (<ssotinum>d).num.trc_order
            if d_ord > max_ord:
                max_ord = d_ord
        elif isinstance(d, oarrss):
            has_oti = True
            has_array = True
            all_scalar = False
            d_ord = oarrss_trc_order(&(<oarrss>d).arr)
            if d_ord > max_ord:
                max_ord = d_ord
        elif isinstance(d, arrss):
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

                if isinstance(value, ssotinum):
                    s = value
                    status = ssoti_rom_eval_bases(&s.num, c_bases, <bases_t>nb, c_real, &sval)
                    _rom_check_status(status, mode)
                    return float(sval)

                S = _order_to_soa(value, "rom_eval")
                with nogil:
                    status = oarrss_rom_eval_real_1pt_to(&S.arr, c_bases, <bases_t>nb, c_real,
                                                        &nd_res)
                _rom_check_status(status, mode)
                return _rom_nd_to_numpy(&nd_res)

            # Real arrays (possibly mixed with real scalars).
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

            if isinstance(value, ssotinum):
                s = value
                with nogil:
                    status = ssoti_rom_eval_real_to(&s.num, c_bases, <bases_t>nb, d_nd_p, &nd_res)
                _rom_check_status(status, mode)
                return _rom_nd_to_numpy(&nd_res)

            S = _order_to_soa(value, "rom_eval")
            with nogil:
                status = oarrss_rom_eval_real_to(&S.arr, c_bases, <bases_t>nb, d_nd_p, c_mode,
                                                 &nd_res)
            _rom_check_status(status, mode)
            return _rom_nd_to_numpy(&nd_res)

        # ---- Route 2: Native semi-sparse OTI (pure or mixed real + OTI) ----
        if not has_order:
            trc_out = max_ord

        if isinstance(value, ssotinum) and all_scalar:
            if nb > 64:
                d_ss_p      = <const ssotinum_t **>malloc(<size_t>nb * sizeof(const ssotinum_t *))
                tmp_ss      = <ssotinum_t *>malloc(<size_t>nb * sizeof(ssotinum_t))
                tmp_ss_used = <bint *>malloc(<size_t>nb * sizeof(bint))
                if d_ss_p == NULL or tmp_ss == NULL or tmp_ss_used == NULL:
                    raise MemoryError("rom_eval: allocation failed")
            for i in range(nb):
                d = d_list[i]
                if isinstance(d, ssotinum):
                    tmp_ss_used[i] = False
                    d_ss_p[i] = &(<ssotinum>d).num
                else:
                    tmp_ss_used[i] = True
                    tmp_ss[i] = ssoti_create_r(<coeff_t>float(d), 0)
                    d_ss_p[i] = &tmp_ss[i]

            try:
                s = value
                with nogil:
                    status = ssoti_rom_eval_oti_scalar_to(&s.num, c_bases, <bases_t>nb, d_ss_p,
                                                          trc_out, &sres, _dhl)
                _rom_check_status(status, mode)
                return ssotinum.wrap(sres)
            finally:
                for i in range(nb):
                    if tmp_ss_used[i]:
                        ssoti_free(&tmp_ss[i])

        # General OTI path (scalar/array value x scalar/array OTI/real deltas).
        o_keep = []
        if nb > 64:
            d_oa_p = <const oarrss_t **>malloc(<size_t>nb * sizeof(const oarrss_t *))
            if d_oa_p == NULL:
                raise MemoryError("rom_eval: allocation failed")

        for i in range(nb):
            d = d_list[i]
            if isinstance(d, oarrss):
                tmp_o = d
            elif isinstance(d, arrss):
                tmp_o = _order_to_soa(d, "rom_eval")
            elif isinstance(d, ssotinum):
                tmp_o = oarrss.__new__(oarrss)
                oarrss_init_empty(&tmp_o.arr)
                status = oarrss_from_ssoti_to(&(<ssotinum>d).num, &tmp_o.arr)
                _soa_ok("rom_eval", status, &tmp_o.arr)
            elif _is_real_ndarray(d):
                tmp_o = _soa_from_numpy(d, 0, ND_LAYOUT_C)
            else:
                tmp_o = oarrss.__new__(oarrss)
                oarrss_init_empty(&tmp_o.arr)
                tmp_ss_0 = ssoti_create_r(<coeff_t>float(d), 0)
                status = oarrss_from_ssoti_to(&tmp_ss_0, &tmp_o.arr)
                ssoti_free(&tmp_ss_0)
                _soa_ok("rom_eval", status, &tmp_o.arr)
            o_keep.append(tmp_o)
            d_oa_p[i] = &tmp_o.arr

        if isinstance(value, ssotinum):
            s = value
            with nogil:
                status = ssoti_rom_eval_oti_to(&s.num, c_bases, <bases_t>nb, d_oa_p, trc_out,
                                               &ores, _dhl)
        else:
            S = _order_to_soa(value, "rom_eval")
            with nogil:
                status = oarrss_rom_eval_oti_to(&S.arr, c_bases, <bases_t>nb, d_oa_p, trc_out,
                                                c_mode, &ores, _dhl)

        _rom_check_status(status, mode)
        if oarrss_ndim(&ores) == 0:
            status = oarrss_get_elem_to(&ores, 0, NULL, &sres)
            oarrss_free(&ores)
            _ss_ok("rom_eval", status, &sres)
            return ssotinum.wrap(sres)
        return oarrss.wrap(ores)
    finally:
        if c_bases != c_bases_stk:
            free(c_bases)
        if c_real != c_real_stk:
            free(c_real)
        if d_nd != d_nd_stk:
            free(d_nd)
        if d_nd_p != d_nd_p_stk:
            free(d_nd_p)
        if d_ss_p != d_ss_p_stk:
            free(d_ss_p)
        if tmp_ss != tmp_ss_stk:
            free(tmp_ss)
        if tmp_ss_used != tmp_ss_used_stk:
            free(tmp_ss_used)
        if d_oa_p != d_oa_p_stk:
            free(d_oa_p)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _order_get_all_ims(value, nbasis, order, bint derivs):
    """
    Export every coefficient (or derivative) of an array in the layout of matso.get_all_ims.

    Parameters
    ----------
    value : oarrss or arrss
        Array.
    nbasis : int
        Number of global bases of the layout.
    order : int
        Highest order of the layout.
    derivs : bool
        True to export derivatives.

    Returns
    -------
    numpy.ndarray
        Array of shape (C(nbasis + order, order), nrows, ncols); entry [d, i, j] is global position
        d (0 = real part, then orders by global index) of element (i, j). Directions using a base
        above ``nbasis`` are left out.
    """

    cdef object ndir
    cdef np.ndarray[np.float64_t, ndim=3] res
    cdef oarrss S
    cdef arrss A
    cdef uint64_t i, j, nr, nc
    cdef bases_t c_nbasis
    cdef ord_t c_order

    if nbasis < 0 or nbasis > 65535 or order < 0 or order > _MAXORDER_OTI:

        raise ValueError("get_all_ims: nbasis or order out of range")

    # end if

    ndir = comb(nbasis + order, order)

    if isinstance(value, oarrss):

        c_nbasis = <bases_t>nbasis
        c_order = <ord_t>order

        S = value
        res = np.empty((ndir,) + tuple(S.shape), dtype=np.float64)

        if res.size > 0:

            with nogil:

                status = oarrss_get_all_ims_to(&S.arr, c_nbasis, c_order, derivs, <coeff_t *>res.data)

            # end with

            _status("get_all_ims", status)

        # end if

        return res

    elif isinstance(value, arrss):

        A = value
        nr = arrss_nrows(&A.arr)
        nc = arrss_ncols(&A.arr)
        res = np.zeros((ndir, nr, nc), dtype=np.float64)

        for i in range(nr):

            for j in range(nc):

                ssoti_get_all_ims_to(&arrss_data(&A.arr)[j + i * nc], nbasis, order, derivs, &res[0, i, j],
                                     nr * nc)

            # end for

        # end for

        return res

    # end if

    raise TypeError("get_all_ims: unsupported type {0}".format(type(value).__name__))

# end function
# --------------------------------------------------------------------------------------------------------
