# Elementwise and matrix algebra functions: dot, matmul, sum, sub, mul, div, neg, abs, norm, transpose,
# and the derivative accessors that work on scalars and arrays alike (dense types).
#
# The names sum, abs (and pow, in math.pxi) shadow the Python builtins inside this extension module;
# module code that needs the builtin must call _builtins.sum / _builtins.abs.


# ********************************************************************************************************
def dot(lhs, rhs, out=None):
    """
    Multiply two dense arrays with numpy.dot's rules for ndim <= 2 (contracts 11.3 I3): 1-D @ 1-D is the
    inner product (an OTI scalar), a 1-D left operand is a row and a 1-D right operand a column, the
    promoted axis removed.

    Parameters
    ----------
    lhs : omat or arro
        Left factor.
    rhs : omat or arro
        Right factor.
    out : omat or arro, optional
        Holder for the product (extra leading axes of extent 1 allowed, rule S1b).

    Returns
    -------
    omat or arro or otinum
        Product (``out`` itself when it is given).
    """

    if isinstance(lhs, _dnfe) or isinstance(rhs, _dnfe):

        return _fe_dot(lhs, rhs, out)

    # end if

    if isinstance(lhs, omat) and isinstance(rhs, omat):

        return _soa_matmul(lhs, rhs, True, out)

    # end if

    return _finish(lhs @ rhs, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def matmul(lhs, rhs, out=None):
    """
    Multiply two dense arrays with numpy.matmul's rules (contracts 11.3 I3): 1-D operands promoted and
    the promoted axis removed, batch axes broadcast.

    Parameters
    ----------
    lhs : omat or arro
        Left factor.
    rhs : omat or arro
        Right factor.
    out : otinum or omat or arro, optional
        Holder for the product (extra leading axes of extent 1 allowed, rule S1b).

    Returns
    -------
    omat or arro or otinum
        Product (``out`` itself when it is given).

    Notes
    -----
    Ranges of result columns of one large 2-D product run in parallel on the OpenMP threads
    (``OMP_NUM_THREADS``) when that is faster than the threads of BLAS. A program that already calls
    ``matmul`` from several threads or processes should set ``OMP_NUM_THREADS=1``, or each call starts its
    own team of threads.
    """

    if isinstance(lhs, _dnfe) or isinstance(rhs, _dnfe):

        return _fe_dot(lhs, rhs, out)

    # end if

    if isinstance(lhs, omat) and isinstance(rhs, omat):

        return _soa_matmul(lhs, rhs, False, out)

    # end if

    return _finish(lhs @ rhs, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def sum(lhs, rhs, out=None):
    """
    Add two operands (scalars, arrays or reals); the elementwise addition of ``pyoti.sparse``.

    Parameters
    ----------
    lhs : object
        Left operand.
    rhs : object
        Right operand.
    out : otinum or omat or arro, optional
        Holder for the sum.

    Returns
    -------
    object
        Sum (``out`` itself when it is given).
    """

    cdef object res

    if isinstance(lhs, _dnfe) or isinstance(rhs, _dnfe):

        return _fe_arith("add", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, omat):

        if isinstance(lhs, omat):

            res = _array_binary(lhs, rhs, "add", False, out)

            if res is not NotImplemented:

                return res

            # end if

        elif isinstance(rhs, omat):

            res = _array_binary(rhs, lhs, "add", True, out)

            if res is not NotImplemented:

                return res

            # end if

        # end if

    # end if

    return _finish(lhs + rhs, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def sub(lhs, rhs, out=None):
    """
    Subtract two operands (scalars, arrays or reals).

    Parameters
    ----------
    lhs : object
        Left operand.
    rhs : object
        Right operand.
    out : otinum or omat or arro, optional
        Holder for the difference.

    Returns
    -------
    object
        Difference (``out`` itself when it is given).
    """

    cdef object res

    if isinstance(lhs, _dnfe) or isinstance(rhs, _dnfe):

        return _fe_arith("sub", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, omat):

        if isinstance(lhs, omat):

            res = _array_binary(lhs, rhs, "sub", False, out)

            if res is not NotImplemented:

                return res

            # end if

        elif isinstance(rhs, omat):

            res = _array_binary(rhs, lhs, "sub", True, out)

            if res is not NotImplemented:

                return res

            # end if

        # end if

    # end if

    return _finish(lhs - rhs, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def mul(lhs, rhs, out=None):
    """
    Multiply two operands elementwise (scalars, arrays or reals).

    Parameters
    ----------
    lhs : object
        Left operand.
    rhs : object
        Right operand.
    out : otinum or omat or arro, optional
        Holder for the product.

    Returns
    -------
    object
        Product (``out`` itself when it is given).
    """

    cdef object res

    if isinstance(lhs, _dnfe) or isinstance(rhs, _dnfe):

        return _fe_arith("mul", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, omat):

        if isinstance(lhs, omat):

            res = _array_binary(lhs, rhs, "mul", False, out)

            if res is not NotImplemented:

                return res

            # end if

        elif isinstance(rhs, omat):

            res = _array_binary(rhs, lhs, "mul", True, out)

            if res is not NotImplemented:

                return res

            # end if

        # end if

    # end if

    return _finish(lhs * rhs, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def div(lhs, rhs, out=None):
    """
    Divide two operands elementwise (scalars, arrays or reals).

    Parameters
    ----------
    lhs : object
        Numerator.
    rhs : object
        Denominator.
    out : otinum or omat or arro, optional
        Holder for the quotient.

    Returns
    -------
    object
        Quotient (``out`` itself when it is given).
    """

    cdef object res

    if isinstance(lhs, _dnfe) or isinstance(rhs, _dnfe):

        return _fe_arith("div", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, omat):

        if isinstance(lhs, omat):

            res = _array_binary(lhs, rhs, "div", False, out)

            if res is not NotImplemented:

                return res

            # end if

        elif isinstance(rhs, omat):

            res = _array_binary(rhs, lhs, "div", True, out)

            if res is not NotImplemented:

                return res

            # end if

        # end if

    # end if

    return _finish(lhs / rhs, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def neg(val, out=None):
    """
    Negate a scalar or array.

    Parameters
    ----------
    val : otinum or omat or arro
        Operand.
    out : otinum or omat or arro, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Negated operand (``out`` itself when it is given).
    """

    cdef omat soa, target
    cdef int status

    if out is not None and isinstance(val, omat) and isinstance(out, omat):

        soa = val
        target = _soa_out_target(<omat>out, soa.shape)

        with nogil:

            status = oarr_neg_to(&soa.arr, &target.arr, _dhl)

        # end with

        _status("neg", status)
        return out

    # end if

    return _finish(-val, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def abs(val, out=None):
    """
    Take the absolute value of a scalar or array, negating what has a negative real part.

    Parameters
    ----------
    val : otinum or omat or arro
        Operand.
    out : otinum or omat or arro, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Absolute value (``out`` itself when it is given).
    """

    return _finish(_builtins.abs(val), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def norm(arr, p=2.0, out=None):
    """
    Compute the p-norm ``(sum(|a|**p))**(1/p)`` of an array as an OTI scalar.

    Parameters
    ----------
    arr : omat or arro
        Array.
    p : float
        Norm order.
    out : otinum, optional
        Holder for the norm.

    Returns
    -------
    otinum
        Norm (``out`` itself when it is given).

    Raises
    ------
    TypeError
        If ``arr`` is not a dense array.
    """

    cdef omat soa

    if isinstance(arr, arro):

        arr = arr.to_soa()

    # end if

    if not isinstance(arr, omat):

        raise TypeError("norm expects a dense array")

    # end if

    soa = arr.__abs__() ** p
    return _finish(_soa_sum_all(soa) ** (1.0 / p), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def transpose(arr, out=None):
    """
    Transpose an array.

    Parameters
    ----------
    arr : omat or arro
        Array.
    out : omat or arro, optional
        Holder for the transpose.

    Returns
    -------
    omat or arro
        Transposed copy (``out`` itself when it is given).
    """

    cdef omat soa, target
    cdef int status

    if isinstance(arr, _dnfe):

        return _fe_transpose(arr, out)

    # end if

    if not isinstance(arr, (omat, arro)):

        raise TypeError("Unsupported types at transpose operation.")

    # end if

    if out is not None and isinstance(arr, omat) and isinstance(out, omat):

        soa = arr
        target = _soa_out_target(<omat>out, tuple(reversed(soa.shape)))

        with nogil:

            status = oarr_transpose_to(&soa.arr, &target.arr, _dhl)

        # end with

        _status("transpose", status)
        return out

    # end if

    return _finish(arr.T, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def get_active_bases(obj_in):
    """
    List the active bases of a scalar or array: 1 .. nact.

    Parameters
    ----------
    obj_in : otinum or omat or arro
        Operand.

    Returns
    -------
    list of int
        Basis labels 1, ..., nact.
    """

    return obj_in.get_active_bases()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def truncate(humdir, val, out=None):
    """
    Zero a direction and every direction that contains it.

    Parameters
    ----------
    humdir : int or list or tuple
        Direction in any pyoti.sparse format, or a rawdir.
    val : otinum or omat or arro
        Operand.
    out : otinum or omat or arro, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Truncated copy (``out`` itself when it is given).
    """

    return _finish(val.truncate(humdir), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def get_im(humdir, val, out=None):
    """
    Read the coefficient along a direction as an OTI number of order 0 (an OTI array for arrays).

    Parameters
    ----------
    humdir : int or list or tuple
        Direction in any pyoti.sparse format, or a rawdir.
    val : otinum or omat or arro
        Operand.
    out : otinum or omat or arro, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Coefficient as the real part of the result (``out`` itself when it is given).
    """

    return _finish(_direction_holder(val, val.get_im(humdir)), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def get_deriv(humdir, val, out=None):
    """
    Read the derivative along a direction as an OTI number of order 0 (an OTI array for arrays).

    Parameters
    ----------
    humdir : int or list or tuple
        Direction in any pyoti.sparse format, or a rawdir.
    val : otinum or omat or arro
        Operand.
    out : otinum or omat or arro, optional
        Holder for the result.

    Returns
    -------
    otinum or omat or arro
        Derivative as the real part of the result (``out`` itself when it is given).
    """

    return _finish(_direction_holder(val, val.get_deriv(humdir)), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _direction_holder(object val, object values):
    """
    Wrap the real values read from a direction in an order-0 holder of the operand's kind.

    Parameters
    ----------
    val : otinum or omat or arro
        Operand the values were read from.
    values : float or numpy.ndarray
        Real coefficients or derivatives.

    Returns
    -------
    otinum or omat or arro
        Holder of the same kind as ``val`` with the values as real parts.

    Raises
    ------
    TypeError
        If ``val`` is not a dense scalar or array.
    """

    if isinstance(val, otinum):

        return otinum(values, order=0)

    # end if

    if isinstance(val, omat):

        return omat.from_real(values, order=0)

    # end if

    if isinstance(val, arro):

        return omat.from_real(values, order=0).to_aos()

    # end if

    raise TypeError("expected a dense scalar or array")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _parse_tensordot_axes(object axes, int32_t *out_naxes, int32_t *ax_a, int32_t *ax_b,
                               bint *has_lists) except -1:
    """
    Parse NumPy-style ``tensordot`` ``axes`` argument into C arrays.
    """

    cdef object item_a, item_b
    cdef list la, lb
    cdef int32_t i, n

    if isinstance(axes, (int, np.integer)) and not isinstance(axes, bool):

        n = <int32_t>axes

        if n < 0 or n > OTI_ND_MAXDIM:

            raise ValueError("tensordot: axes must be in [0, {}], got {}".format(OTI_ND_MAXDIM, n))

        # end if

        out_naxes[0] = n
        has_lists[0] = False
        return 0

    # end if

    pair = tuple(axes)

    if len(pair) != 2:

        raise ValueError("tensordot: axes must be an int or a 2-tuple (axes_a, axes_b)")

    # end if

    item_a = pair[0]
    item_b = pair[1]

    if isinstance(item_a, (int, np.integer)) and not isinstance(item_a, bool):
        la = [int(item_a)]
    else:
        la = [int(x) for x in item_a]

    if isinstance(item_b, (int, np.integer)) and not isinstance(item_b, bool):
        lb = [int(item_b)]
    else:
        lb = [int(x) for x in item_b]

    if len(la) != len(lb) or len(la) > OTI_ND_MAXDIM:

        raise ValueError("tensordot: axes_a and axes_b must have the same length <= {}".format(
            OTI_ND_MAXDIM))

    # end if

    n = <int32_t>len(la)

    for i in range(n):

        ax_a[i] = <int32_t>la[i]
        ax_b[i] = <int32_t>lb[i]

    # end for

    out_naxes[0] = n
    has_lists[0] = True
    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def tensordot(A, B, axes=2):
    """
    Tensor dot product along specified axes for dense OTI arrays.
    """

    cdef int32_t naxes = 0
    cdef int32_t ax_a[OTI_ND_MAXDIM]
    cdef int32_t ax_b[OTI_ND_MAXDIM]
    cdef bint has_lists = False
    cdef bint is_aos = isinstance(A, arro) and isinstance(B, arro)
    cdef omat a_soa, b_soa, res
    cdef int status

    if isinstance(A, omat) and isinstance(B, omat):

        a_soa = A
        b_soa = B

    elif is_aos:

        a_soa = _to_soa(A)
        b_soa = _to_soa(B)

    else:

        raise TypeError("tensordot expects two dense arrays of the same layout")

    # end if

    _parse_tensordot_axes(axes, &naxes, ax_a, ax_b, &has_lists)
    res = omat.__new__(omat)
    oarr_init_empty(&res.arr)

    with nogil:

        status = oarr_tensordot_to(&a_soa.arr, &b_soa.arr, naxes,
                                   ax_a if has_lists else NULL,
                                   ax_b if has_lists else NULL,
                                   &res.arr, _dhl)

    # end with

    _soa_ok("tensordot", status, &res.arr)
    return _to_aos(res) if is_aos else res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def kron(A, B):
    """
    Kronecker product of two dense OTI arrays.
    """

    cdef bint is_aos = isinstance(A, arro) and isinstance(B, arro)
    cdef omat a_soa, b_soa, res
    cdef int status

    if isinstance(A, omat) and isinstance(B, omat):

        a_soa = A
        b_soa = B

    elif is_aos:

        a_soa = _to_soa(A)
        b_soa = _to_soa(B)

    else:

        raise TypeError("kron expects two dense arrays of the same layout")

    # end if

    res = omat.__new__(omat)
    oarr_init_empty(&res.arr)

    with nogil:

        status = oarr_kron_to(&a_soa.arr, &b_soa.arr, &res.arr, _dhl)

    # end with

    _soa_ok("kron", status, &res.arr)
    return _to_aos(res) if is_aos else res

# end function
# --------------------------------------------------------------------------------------------------------
