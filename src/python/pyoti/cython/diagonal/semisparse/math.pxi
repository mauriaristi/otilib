# Elementary functions over scalars and arrays.

import math as _math

# Real arguments take the plain floating-point function, as in pyoti.sparse.
_REAL_FUNCTIONS = {
    "sin": _math.sin, "cos": _math.cos, "tan": _math.tan, "asin": _math.asin, "acos": _math.acos,
    "atan": _math.atan, "sinh": _math.sinh, "cosh": _math.cosh, "tanh": _math.tanh,
    "asinh": _math.asinh, "acosh": _math.acosh, "atanh": _math.atanh, "exp": _math.exp,
    "log": _math.log, "log10": _math.log10, "sqrt": _math.sqrt, "cbrt": np.cbrt, "erf": _math.erf,
}


ctypedef int (*_m_dss_s_fn)(const dssotinum_t *, dssotinum_t *) noexcept nogil
ctypedef int (*_m_dss_o_fn)(const oarrdss_t *, oarrdss_t *) noexcept nogil
ctypedef int (*_m_dss_a_fn)(const arrdss_t *, arrdss_t *) noexcept nogil


# ********************************************************************************************************
cdef int _dss_unary_select(str name, _m_dss_s_fn *sfn, _m_dss_o_fn *ofn, _m_dss_a_fn *afn):
    """
    Pick the scalar, SoA and AoS C entry points of an elementary function.
    """

    if name == "sin":
        sfn[0] = dssoti_sin_to; ofn[0] = oarrdss_sin_to; afn[0] = arrdss_sin_to
    elif name == "cos":
        sfn[0] = dssoti_cos_to; ofn[0] = oarrdss_cos_to; afn[0] = arrdss_cos_to
    elif name == "tan":
        sfn[0] = dssoti_tan_to; ofn[0] = oarrdss_tan_to; afn[0] = arrdss_tan_to
    elif name == "asin":
        sfn[0] = dssoti_asin_to; ofn[0] = oarrdss_asin_to; afn[0] = arrdss_asin_to
    elif name == "acos":
        sfn[0] = dssoti_acos_to; ofn[0] = oarrdss_acos_to; afn[0] = arrdss_acos_to
    elif name == "atan":
        sfn[0] = dssoti_atan_to; ofn[0] = oarrdss_atan_to; afn[0] = arrdss_atan_to
    elif name == "sinh":
        sfn[0] = dssoti_sinh_to; ofn[0] = oarrdss_sinh_to; afn[0] = arrdss_sinh_to
    elif name == "cosh":
        sfn[0] = dssoti_cosh_to; ofn[0] = oarrdss_cosh_to; afn[0] = arrdss_cosh_to
    elif name == "tanh":
        sfn[0] = dssoti_tanh_to; ofn[0] = oarrdss_tanh_to; afn[0] = arrdss_tanh_to
    elif name == "asinh":
        sfn[0] = dssoti_asinh_to; ofn[0] = oarrdss_asinh_to; afn[0] = arrdss_asinh_to
    elif name == "acosh":
        sfn[0] = dssoti_acosh_to; ofn[0] = oarrdss_acosh_to; afn[0] = arrdss_acosh_to
    elif name == "atanh":
        sfn[0] = dssoti_atanh_to; ofn[0] = oarrdss_atanh_to; afn[0] = arrdss_atanh_to
    elif name == "exp":
        sfn[0] = dssoti_exp_to; ofn[0] = oarrdss_exp_to; afn[0] = arrdss_exp_to
    elif name == "log":
        sfn[0] = dssoti_log_to; ofn[0] = oarrdss_log_to; afn[0] = arrdss_log_to
    elif name == "log10":
        sfn[0] = dssoti_log10_to; ofn[0] = oarrdss_log10_to; afn[0] = arrdss_log10_to
    elif name == "sqrt":
        sfn[0] = dssoti_sqrt_to; ofn[0] = oarrdss_sqrt_to; afn[0] = arrdss_sqrt_to
    elif name == "cbrt":
        sfn[0] = dssoti_cbrt_to; ofn[0] = oarrdss_cbrt_to; afn[0] = arrdss_cbrt_to
    else:
        sfn[0] = dssoti_erf_to; ofn[0] = oarrdss_erf_to; afn[0] = arrdss_erf_to
    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _unary(object value, str name, object out=None):
    """
    Dispatch a scalar or array mathematical function to its native kernel.

    Parameters
    ----------
    value : dssotinum or oarrdss or arrdss
        Argument.
    name : str
        Mathematical function name.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result; written directly in place when compatible.

    Returns
    -------
    dssotinum or oarrdss or arrdss
        Function result, or ``out`` itself.
    """

    cdef dssotinum scalar
    cdef oarrdss array, soa_out
    cdef arrdss aos
    cdef dssotinum_t sres
    cdef oarrdss_t result
    cdef arrdss_t aos_result = arrdss_init()
    cdef _m_dss_s_fn sfn = NULL
    cdef _m_dss_o_fn ofn = NULL
    cdef _m_dss_a_fn afn = NULL
    cdef int status

    # Gauss-point values (diagonal/gauss/base.pxi) run the SoA kernel on their embedded array.
    if isinstance(value, _dssfe):

        return _finish(_fe_unary(value, name), out)

    # end if

    if isinstance(value, Real):

        return _finish(_REAL_FUNCTIONS[name](value), out)

    # end if

    if isinstance(value, sotinum):

        value = dssotinum(value)

    # end if

    _dss_unary_select(name, &sfn, &ofn, &afn)

    if isinstance(value, dssotinum):

        scalar = value
        sres = dssoti_init()

        with nogil:

            status = sfn(&scalar.num, &sres)

        # end with

        _dss_ok(name, status, &sres)
        return _finish(dssotinum.wrap(sres), out)

    elif isinstance(value, oarrdss):

        array = value

        if _soa_direct_ok(out, array.shape, &array.arr, NULL):

            soa_out = <oarrdss>out

            with nogil:

                status = ofn(&array.arr, &soa_out.arr)

            # end with

            _status(name, status)
            return out

        # end if

        oarrdss_init_empty(&result)

        with nogil:

            status = ofn(&array.arr, &result)

        # end with

        _soa_ok(name, status, &result)
        return _finish(oarrdss.wrap(result), out)

    elif isinstance(value, arrdss):

        aos = value

        with nogil:

            status = afn(&aos.arr, &aos_result)

        # end with

        _aos_ok(name, status, &aos_result)
        return _finish(arrdss.wrap(aos_result), out)

    # end if

    raise TypeError("{} expects a diagonal scalar or array".format(name))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def sin(val, out=None):
    """
    Evaluate sine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Sine.
    """

    return _unary(val, "sin", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def cos(val, out=None):
    """
    Evaluate cosine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Cosine.
    """

    return _unary(val, "cos", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def tan(val, out=None):
    """
    Evaluate tangent elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Tangent.
    """

    return _unary(val, "tan", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def asin(val, out=None):
    """
    Evaluate inverse sine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Inverse sine.
    """

    return _unary(val, "asin", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def acos(val, out=None):
    """
    Evaluate inverse cosine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Inverse cosine.
    """

    return _unary(val, "acos", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def atan(val, out=None):
    """
    Evaluate inverse tangent elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Inverse tangent.
    """

    return _unary(val, "atan", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def sinh(val, out=None):
    """
    Evaluate hyperbolic sine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Hyperbolic sine.
    """

    return _unary(val, "sinh", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def cosh(val, out=None):
    """
    Evaluate hyperbolic cosine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Hyperbolic cosine.
    """

    return _unary(val, "cosh", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def tanh(val, out=None):
    """
    Evaluate hyperbolic tangent elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Hyperbolic tangent.
    """

    return _unary(val, "tanh", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def asinh(val, out=None):
    """
    Evaluate inverse hyperbolic sine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Inverse hyperbolic sine.
    """

    return _unary(val, "asinh", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def acosh(val, out=None):
    """
    Evaluate inverse hyperbolic cosine elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Inverse hyperbolic cosine.
    """

    return _unary(val, "acosh", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def atanh(val, out=None):
    """
    Evaluate inverse hyperbolic tangent elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Inverse hyperbolic tangent.
    """

    return _unary(val, "atanh", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def exp(val, out=None):
    """
    Evaluate exponential elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Exponential.
    """

    return _unary(val, "exp", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def log(val, out=None):
    """
    Evaluate natural logarithm elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Natural logarithm.
    """

    return _unary(val, "log", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def log10(val, out=None):
    """
    Evaluate base-10 logarithm elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Base-10 logarithm.
    """

    return _unary(val, "log10", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def sqrt(val, out=None):
    """
    Evaluate square root elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Square root.
    """

    return _unary(val, "sqrt", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def cbrt(val, out=None):
    """
    Evaluate cube root elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Cube root.
    """

    return _unary(val, "cbrt", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def erf(val, out=None):
    """
    Evaluate error function elementwise.

    Parameters
    ----------
    val : dssotinum or oarrdss
        Argument.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss
        Error function.
    """

    return _unary(val, "erf", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def pow(val, e, out=None):
    """
    Raise a diagonal scalar or array to a real power.

    Parameters
    ----------
    val : dssotinum or oarrdss or arrdss
        Base.
    e : float
        Real exponent, or an OTI scalar.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss or arrdss
        Power; ``out`` itself when it is given.
    """

    cdef oarrdss soa_in, soa_out
    cdef double exp_val
    cdef int status

    if isinstance(val, oarrdss) and isinstance(e, Real):

        soa_in = <oarrdss>val

        if _soa_direct_ok(out, soa_in.shape, &soa_in.arr, NULL):

            exp_val = float(e)
            soa_out = <oarrdss>out

            with nogil:

                status = oarrdss_pow_to(&soa_in.arr, exp_val, &soa_out.arr)

            # end with

            _status("pow", status)
            return out

        # end if

    # end if

    return _finish(val ** e, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def logb(val, b, out=None):
    """
    Evaluate the logarithm of a scalar, array or Gauss-point value in a specified base.

    Parameters
    ----------
    val : dssotinum or oarrdss or arrdss
        Argument.
    b : float
        Logarithm base.
    out : dssotinum or oarrdss or arrdss, optional
        Holder for the result.

    Returns
    -------
    dssotinum or oarrdss or arrdss
        Logarithm in the given base.
    """

    cdef dssotinum scalar
    cdef dssotinum_t sres
    cdef oarrdss soa_in, soa_out
    cdef oarrdss_t tmp
    cdef double bval, denom
    cdef int status

    if isinstance(val, dssotinum):

        scalar = val
        bval = float(b)
        sres = dssoti_init()

        with nogil:

            status = dssoti_logb_to(&scalar.num, bval, &sres)

        # end with

        _dss_ok("logb", status, &sres)
        return _finish(dssotinum.wrap(sres), out)

    elif isinstance(val, Real):

        return _math_log(val) / _math_log(b)

    elif isinstance(val, oarrdss):

        denom = _math_log(b)

        if denom == 0.0:

            raise ZeroDivisionError("float division by zero")

        # end if

        soa_in = <oarrdss>val

        if _soa_direct_ok(out, soa_in.shape, &soa_in.arr, NULL):

            soa_out = <oarrdss>out
            oarrdss_init_empty(&tmp)

            with nogil:

                status = oarrdss_log_to(&soa_in.arr, &tmp)

                if status == 0:

                    status = oarrdss_div_Or_to(&tmp, denom, &soa_out.arr)

                # end if

                oarrdss_free(&tmp)

            # end with

            _status("logb", status)
            return out

        # end if

        return _finish(log(val) / denom, out)

    elif isinstance(val, (arrdss, _dssfe)):

        denom = _math_log(b)

        if denom == 0.0:

            raise ZeroDivisionError("float division by zero")

        # end if

        return _finish(log(val) / denom, out)

    # end if

    raise TypeError("logb expects a diagonal scalar or array")

# end function
# --------------------------------------------------------------------------------------------------------
