# Elementwise and matrix algebra functions: dot, matmul, sum, sub, mul, div, neg, abs, norm, transpose,
# and the derivative accessors that work on scalars and arrays alike.
#
# The names sum, abs (and pow, in math.pxi) shadow the Python builtins inside this extension module;
# module code that needs the builtin must call _builtins.sum / _builtins.abs.


# ********************************************************************************************************
def dot(lhs, rhs, out=None):
    """
    Multiply two semi-sparse matrices, with ``numpy.dot``'s rules.

    A 1-D operand is a vector as in ``matmul``; a 0-D array or a scalar operand multiplies the other
    one elementwise (``numpy.dot``, F5), where ``matmul`` raises.

    Parameters
    ----------
    lhs : oarrss or arrss or ssotinum or float
        Left factor.
    rhs : oarrss or arrss or ssotinum or float
        Right factor.
    out : oarrss or arrss, optional
        Holder for the product.

    Returns
    -------
    oarrss or arrss
        Matrix product; ``out`` itself when it is given.
    """

    if isinstance(lhs, _ssfe) or isinstance(rhs, _ssfe):

        return _fe_dot(lhs, rhs, out)

    # end if

    if _dot_scales(lhs) or _dot_scales(rhs):

        if out is not None and isinstance(out, oarrss):

            if isinstance(lhs, oarrss):

                return _array_binary(lhs, rhs, "mul", False, out)

            elif isinstance(rhs, oarrss):

                return _array_binary(rhs, lhs, "mul", True, out)

            # end if

        # end if

        return _finish(lhs * rhs, out)

    # end if

    if isinstance(lhs, oarrss) and isinstance(rhs, oarrss):

        return _soa_matmul(lhs, rhs, True, out)

    # end if

    if isinstance(lhs, arrss) and isinstance(rhs, arrss) and (
            arrss_ndim(&(<arrss>lhs).arr) > 2 or arrss_ndim(&(<arrss>rhs).arr) > 2):

        raise ValueError("dot: arrays of more than two dimensions are not supported; use matmul")

    # end if

    return _finish(lhs @ rhs, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bint _dot_scales(object value):
    """
    Whether a ``dot`` operand is 0-D (a 0-D array or a scalar), so that ``dot`` multiplies.

    Parameters
    ----------
    value : object
        Operand.

    Returns
    -------
    bool
        True for a 0-D semi-sparse array, an ssotinum or a real number.
    """

    if isinstance(value, (oarrss, arrss)):

        return _ndim_of(value) == 0

    # end if

    return isinstance(value, (ssotinum, Real))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def matmul(lhs, rhs, out=None):
    """
    Multiply two semi-sparse matrices.

    Parameters
    ----------
    lhs : oarrss or arrss
        Left factor.
    rhs : oarrss or arrss
        Right factor.
    out : oarrss or arrss, optional
        Holder for the product.

    Returns
    -------
    oarrss or arrss
        Matrix product; ``out`` itself when it is given.

    Notes
    -----
    Ranges of result columns of one large 2-D product run in parallel on the OpenMP threads
    (``OMP_NUM_THREADS``) when that is faster than the threads of BLAS. A program that already calls
    ``matmul`` from several threads or processes should set ``OMP_NUM_THREADS=1``, or each call starts its
    own team of threads.
    """

    if isinstance(lhs, _ssfe) or isinstance(rhs, _ssfe):

        return _fe_dot(lhs, rhs, out)

    # end if

    if out is not None and isinstance(lhs, oarrss) and isinstance(rhs, oarrss) and isinstance(out, oarrss):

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
    out : ssotinum or oarrss or arrss, optional
        Holder for the sum.

    Returns
    -------
    object
        Sum; ``out`` itself when it is given.
    """

    if isinstance(lhs, _ssfe) or isinstance(rhs, _ssfe):

        return _fe_arith("add", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, oarrss):

        if isinstance(lhs, oarrss):

            return _array_binary(lhs, rhs, "add", False, out)

        elif isinstance(rhs, oarrss):

            return _array_binary(rhs, lhs, "add", True, out)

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
    out : ssotinum or oarrss or arrss, optional
        Holder for the difference.

    Returns
    -------
    object
        Difference; ``out`` itself when it is given.
    """

    if isinstance(lhs, _ssfe) or isinstance(rhs, _ssfe):

        return _fe_arith("sub", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, oarrss):

        if isinstance(lhs, oarrss):

            return _array_binary(lhs, rhs, "sub", False, out)

        elif isinstance(rhs, oarrss):

            return _array_binary(rhs, lhs, "sub", True, out)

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
    out : ssotinum or oarrss or arrss, optional
        Holder for the product.

    Returns
    -------
    object
        Product; ``out`` itself when it is given.
    """

    if isinstance(lhs, _ssfe) or isinstance(rhs, _ssfe):

        return _fe_arith("mul", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, oarrss):

        if isinstance(lhs, oarrss):

            return _array_binary(lhs, rhs, "mul", False, out)

        elif isinstance(rhs, oarrss):

            return _array_binary(rhs, lhs, "mul", True, out)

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
    out : ssotinum or oarrss or arrss, optional
        Holder for the quotient.

    Returns
    -------
    object
        Quotient; ``out`` itself when it is given.
    """

    if isinstance(lhs, _ssfe) or isinstance(rhs, _ssfe):

        return _fe_arith("div", lhs, rhs, out)

    # end if

    if out is not None and isinstance(out, oarrss):

        if isinstance(lhs, oarrss):

            return _array_binary(lhs, rhs, "div", False, out)

        elif isinstance(rhs, oarrss):

            return _array_binary(rhs, lhs, "div", True, out)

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
    val : ssotinum or oarrss or arrss
        Operand.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Negated operand; ``out`` itself when it is given.
    """

    cdef oarrss soa_in, soa_out
    cdef int status

    if isinstance(val, oarrss) and _soa_direct_ok(out, val.shape, &(<oarrss>val).arr, NULL):

        soa_in = <oarrss>val
        soa_out = <oarrss>out

        with nogil:

            status = oarrss_neg_to(&soa_in.arr, &soa_out.arr, _dhl)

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
    val : ssotinum or oarrss or arrss
        Operand.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Absolute value; ``out`` itself when it is given.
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
    arr : oarrss or arrss
        Array.
    p : float
        Norm order.
    out : ssotinum, optional
        Holder for the norm.

    Returns
    -------
    ssotinum
        Norm; ``out`` itself when it is given.
    """

    cdef oarrss soa

    if isinstance(arr, arrss):

        arr = arr.to_soa()

    # end if

    if not isinstance(arr, oarrss):

        raise TypeError("norm expects a semi-sparse array")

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
    arr : oarrss or arrss
        Array.
    out : oarrss or arrss, optional
        Holder for the transpose.

    Returns
    -------
    oarrss or arrss
        Transposed copy; ``out`` itself when it is given.
    """

    cdef oarrss soa_in, soa_out
    cdef tuple rshape
    cdef int status

    if isinstance(arr, _ssfe):

        return _fe_transpose(arr, out)

    # end if

    if not isinstance(arr, (oarrss, arrss)):

        raise TypeError("Unsupported types at transpose operation.")

    # end if

    if isinstance(arr, oarrss) and isinstance(out, oarrss):

        soa_in = <oarrss>arr
        rshape = soa_in.shape[::-1]

        if _soa_direct_ok(out, rshape, &soa_in.arr, NULL):

            soa_out = <oarrss>out

            with nogil:

                status = oarrss_transpose_to(&soa_in.arr, &soa_out.arr, _dhl)

            # end with

            _status("transpose", status)
            return out

        # end if

    # end if

    return _finish(arr.T, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def get_active_bases(obj_in):
    """
    List the active bases of a scalar or array.

    Parameters
    ----------
    obj_in : ssotinum or oarrss or arrss
        Operand.

    Returns
    -------
    list of int
        Sorted basis labels.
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
    val : ssotinum or oarrss or arrss
        Operand.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Truncated copy; ``out`` itself when it is given.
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
    val : ssotinum or oarrss or arrss
        Operand.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Coefficient as the real part of the result; ``out`` itself when it is given.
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
    val : ssotinum or oarrss or arrss
        Operand.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Derivative as the real part of the result; ``out`` itself when it is given.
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
    val : ssotinum or oarrss or arrss
        Operand the values were read from.
    values : float or numpy.ndarray
        Real coefficients or derivatives.

    Returns
    -------
    ssotinum or oarrss or arrss
        Holder of the same kind as ``val`` with the values as real parts.
    """

    if isinstance(val, ssotinum):

        return ssotinum(values, order=0)

    # end if

    if isinstance(val, oarrss):

        return oarrss.from_real(values, order=0)

    # end if

    if isinstance(val, arrss):

        return oarrss.from_real(values, order=0).to_aos()

    # end if

    raise TypeError("expected a semi-sparse scalar or array")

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
    Tensor dot product along specified axes for semi-sparse OTI arrays.
    """

    cdef int32_t naxes = 0
    cdef int32_t ax_a[OTI_ND_MAXDIM]
    cdef int32_t ax_b[OTI_ND_MAXDIM]
    cdef bint has_lists = False
    cdef bint is_aos = isinstance(A, arrss) and isinstance(B, arrss)
    cdef oarrss a_soa, b_soa, res
    cdef int status

    if isinstance(A, oarrss) and isinstance(B, oarrss):

        a_soa = A
        b_soa = B

    elif is_aos:

        a_soa = A.to_soa()
        b_soa = B.to_soa()

    else:

        raise TypeError("tensordot expects two semi-sparse arrays of the same layout")

    # end if

    _parse_tensordot_axes(axes, &naxes, ax_a, ax_b, &has_lists)
    res = oarrss.__new__(oarrss)
    oarrss_init_empty(&res.arr)

    with nogil:

        status = oarrss_tensordot_to(&a_soa.arr, &b_soa.arr, naxes,
                                     ax_a if has_lists else NULL,
                                     ax_b if has_lists else NULL,
                                     &res.arr, _dhl)

    # end with

    _soa_ok("tensordot", status, &res.arr)
    return res.to_aos() if is_aos else res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def kron(A, B):
    """
    Kronecker product of two semi-sparse OTI arrays.
    """

    cdef bint is_aos = isinstance(A, arrss) and isinstance(B, arrss)
    cdef oarrss a_soa, b_soa, res
    cdef int status

    if isinstance(A, oarrss) and isinstance(B, oarrss):

        a_soa = A
        b_soa = B

    elif is_aos:

        a_soa = A.to_soa()
        b_soa = B.to_soa()

    else:

        raise TypeError("kron expects two semi-sparse arrays of the same layout")

    # end if

    res = oarrss.__new__(oarrss)
    oarrss_init_empty(&res.arr)

    with nogil:

        status = oarrss_kron_to(&a_soa.arr, &b_soa.arr, &res.arr, _dhl)

    # end with

    _soa_ok("kron", status, &res.arr)
    return res.to_aos() if is_aos else res

# end function
# --------------------------------------------------------------------------------------------------------
