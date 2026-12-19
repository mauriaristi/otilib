# Elementary functions over scalars and arrays.

import math as _math

# Real arguments take the plain floating-point function, as in pyoti.sparse.
_REAL_FUNCTIONS = {
    "sin": _math.sin, "cos": _math.cos, "tan": _math.tan, "asin": _math.asin, "acos": _math.acos,
    "atan": _math.atan, "sinh": _math.sinh, "cosh": _math.cosh, "tanh": _math.tanh,
    "asinh": _math.asinh, "acosh": _math.acosh, "atanh": _math.atanh, "exp": _math.exp,
    "log": _math.log, "log10": _math.log10, "sqrt": _math.sqrt, "cbrt": np.cbrt, "erf": _math.erf,
}


ctypedef int (*_m_ss_s_fn)(const ssotinum_t *, ssotinum_t *, dhelpl_t) noexcept nogil
ctypedef int (*_m_ss_o_fn)(const oarrss_t *, oarrss_t *, dhelpl_t) noexcept nogil
ctypedef int (*_m_ss_a_fn)(const arrss_t *, arrss_t *, dhelpl_t) noexcept nogil


# ********************************************************************************************************
cdef int _ss_unary_select(str name, _m_ss_s_fn *sfn, _m_ss_o_fn *ofn, _m_ss_a_fn *afn):
    """
    Pick the scalar, SoA and AoS C entry points of an elementary function.
    """

    if name == "sin":
        sfn[0] = ssoti_sin_to; ofn[0] = oarrss_sin_to; afn[0] = arrss_sin_to
    elif name == "cos":
        sfn[0] = ssoti_cos_to; ofn[0] = oarrss_cos_to; afn[0] = arrss_cos_to
    elif name == "tan":
        sfn[0] = ssoti_tan_to; ofn[0] = oarrss_tan_to; afn[0] = arrss_tan_to
    elif name == "asin":
        sfn[0] = ssoti_asin_to; ofn[0] = oarrss_asin_to; afn[0] = arrss_asin_to
    elif name == "acos":
        sfn[0] = ssoti_acos_to; ofn[0] = oarrss_acos_to; afn[0] = arrss_acos_to
    elif name == "atan":
        sfn[0] = ssoti_atan_to; ofn[0] = oarrss_atan_to; afn[0] = arrss_atan_to
    elif name == "sinh":
        sfn[0] = ssoti_sinh_to; ofn[0] = oarrss_sinh_to; afn[0] = arrss_sinh_to
    elif name == "cosh":
        sfn[0] = ssoti_cosh_to; ofn[0] = oarrss_cosh_to; afn[0] = arrss_cosh_to
    elif name == "tanh":
        sfn[0] = ssoti_tanh_to; ofn[0] = oarrss_tanh_to; afn[0] = arrss_tanh_to
    elif name == "asinh":
        sfn[0] = ssoti_asinh_to; ofn[0] = oarrss_asinh_to; afn[0] = arrss_asinh_to
    elif name == "acosh":
        sfn[0] = ssoti_acosh_to; ofn[0] = oarrss_acosh_to; afn[0] = arrss_acosh_to
    elif name == "atanh":
        sfn[0] = ssoti_atanh_to; ofn[0] = oarrss_atanh_to; afn[0] = arrss_atanh_to
    elif name == "exp":
        sfn[0] = ssoti_exp_to; ofn[0] = oarrss_exp_to; afn[0] = arrss_exp_to
    elif name == "log":
        sfn[0] = ssoti_log_to; ofn[0] = oarrss_log_to; afn[0] = arrss_log_to
    elif name == "log10":
        sfn[0] = ssoti_log10_to; ofn[0] = oarrss_log10_to; afn[0] = arrss_log10_to
    elif name == "sqrt":
        sfn[0] = ssoti_sqrt_to; ofn[0] = oarrss_sqrt_to; afn[0] = arrss_sqrt_to
    elif name == "cbrt":
        sfn[0] = ssoti_cbrt_to; ofn[0] = oarrss_cbrt_to; afn[0] = arrss_cbrt_to
    else:
        sfn[0] = ssoti_erf_to; ofn[0] = oarrss_erf_to; afn[0] = arrss_erf_to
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
    value : ssotinum or oarrss or arrss
        Argument.
    name : str
        Mathematical function name.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result; written directly in place when compatible.

    Returns
    -------
    ssotinum or oarrss or arrss
        Function result, or ``out`` itself.
    """

    cdef ssotinum scalar
    cdef oarrss array, soa_out
    cdef arrss aos
    cdef ssotinum_t sres
    cdef oarrss_t result
    cdef arrss_t aos_result = arrss_init()
    cdef _m_ss_s_fn sfn = NULL
    cdef _m_ss_o_fn ofn = NULL
    cdef _m_ss_a_fn afn = NULL
    cdef int status

    # Gauss-point values (semisparse/gauss/base.pxi) run the SoA kernel on their embedded array.
    if isinstance(value, _ssfe):

        return _finish(_fe_unary(value, name), out)

    # end if

    if isinstance(value, Real):

        return _finish(_REAL_FUNCTIONS[name](value), out)

    # end if

    if isinstance(value, sotinum):

        value = ssotinum(value)

    # end if

    _ss_unary_select(name, &sfn, &ofn, &afn)

    if isinstance(value, ssotinum):

        scalar = value
        sres = ssoti_init()

        with nogil:

            status = sfn(&scalar.num, &sres, _dhl)

        # end with

        _ss_ok(name, status, &sres)
        return _finish(ssotinum.wrap(sres), out)

    elif isinstance(value, oarrss):

        array = value

        if _soa_direct_ok(out, array.shape, &array.arr, NULL):

            soa_out = <oarrss>out

            with nogil:

                status = ofn(&array.arr, &soa_out.arr, _dhl)

            # end with

            _status(name, status)
            return out

        # end if

        oarrss_init_empty(&result)

        with nogil:

            status = ofn(&array.arr, &result, _dhl)

        # end with

        _soa_ok(name, status, &result)
        return _finish(_nd(oarrss.wrap(result), array._ndim), out)

    elif isinstance(value, arrss):

        aos = value

        with nogil:

            status = afn(&aos.arr, &aos_result, _dhl)

        # end with

        _aos_ok(name, status, &aos_result)
        return _finish(_nd(arrss.wrap(aos_result), aos._ndim), out)

    # end if

    raise TypeError("{} expects a semi-sparse scalar or array".format(name))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def sin(val, out=None):
    """
    Evaluate sine elementwise.

    Parameters
    ----------
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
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
    val : ssotinum or oarrss
        Argument.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss
        Error function.
    """

    return _unary(val, "erf", out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def pow(val, e, out=None):
    """
    Raise a semi-sparse scalar or array to a real power.

    Parameters
    ----------
    val : ssotinum or oarrss or arrss
        Base.
    e : float
        Real exponent, or an OTI scalar.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Power; ``out`` itself when it is given.
    """

    cdef oarrss soa_in, soa_out
    cdef double exp_val
    cdef int status

    if isinstance(val, oarrss) and isinstance(e, Real):

        soa_in = <oarrss>val

        if _soa_direct_ok(out, soa_in.shape, &soa_in.arr, NULL):

            exp_val = float(e)
            soa_out = <oarrss>out

            with nogil:

                status = oarrss_pow_to(&soa_in.arr, exp_val, &soa_out.arr, _dhl)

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
    val : ssotinum or oarrss or arrss
        Argument.
    b : float
        Logarithm base.
    out : ssotinum or oarrss or arrss, optional
        Holder for the result.

    Returns
    -------
    ssotinum or oarrss or arrss
        Logarithm in the given base.
    """

    cdef ssotinum scalar
    cdef ssotinum_t sres
    cdef oarrss soa_in, soa_out
    cdef oarrss_t tmp
    cdef double bval, denom
    cdef int status

    if isinstance(val, ssotinum):

        scalar = val
        bval = float(b)
        sres = ssoti_init()

        with nogil:

            status = ssoti_logb_to(&scalar.num, bval, &sres, _dhl)

        # end with

        _ss_ok("logb", status, &sres)
        return _finish(ssotinum.wrap(sres), out)

    elif isinstance(val, Real):

        return _math_log(val) / _math_log(b)

    elif isinstance(val, oarrss):

        denom = _math_log(b)

        if denom == 0.0:

            raise ZeroDivisionError("float division by zero")

        # end if

        soa_in = <oarrss>val

        if _soa_direct_ok(out, soa_in.shape, &soa_in.arr, NULL):

            soa_out = <oarrss>out
            oarrss_init_empty(&tmp)

            with nogil:

                status = oarrss_log_to(&soa_in.arr, &tmp, _dhl)

                if status == 0:

                    status = oarrss_div_Or_to(&tmp, denom, &soa_out.arr, _dhl)

                # end if

                oarrss_free(&tmp)

            # end with

            _status("logb", status)
            return out

        # end if

        return _finish(log(val) / denom, out)

    elif isinstance(val, (arrss, _ssfe)):

        denom = _math_log(b)

        if denom == 0.0:

            raise ZeroDivisionError("float division by zero")

        # end if

        return _finish(log(val) / denom, out)

    # end if

    raise TypeError("logb expects a semi-sparse scalar or array")

# end function
# --------------------------------------------------------------------------------------------------------
