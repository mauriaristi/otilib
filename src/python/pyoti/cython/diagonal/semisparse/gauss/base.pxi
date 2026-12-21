# Phase 4: Gauss-point types.
# (PLAN-semisparse-sparse-leveling.md)
#
# Names:
#   dssotife   diagonal scalar at nip integration points  (sparse counterpart: sotife)
#   oarrdssfe  diagonal SoA array at nip integration points (sparse counterpart: matsofe)
# Both hold one C feoarrdss_t (include/oti/diagonal/gauss/gauss.h): one active set shared by every
# point; the coefficients are an oarrdss_t of shape nip x (nrows * ncols), points fastest, so every
# elementwise operation is one batched SoA kernel.
#
# Hooks used by the creators (zeros/zero/one/e/number with nip > 0), by math.pxi and by the module
# functions (dot, dot_product, det, inv, transpose, sum, sub, mul, div): _fe_zeros, _fe_scalar,
# _fe_unary, _fe_dot, _fe_dot_product, _fe_det, _fe_inv, _fe_transpose, _fe_arith.

from collections import Counter as _Counter
from math import factorial as _factorial


# ********************************************************************************************************
cdef _dssfe _fe_new(bint array):
    """
    Create an empty Gauss-point object of the requested kind.

    Parameters
    ----------
    array : bool
        True for an oarrdssfe, False for an dssotife.

    Returns
    -------
    _dssfe
        New object holding an empty feoarrdss_t.
    """

    if array:

        return oarrdssfe.__new__(oarrdssfe)

    # end if

    return dssotife.__new__(dssotife)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef _dssfe _fe_take(feoarrdss_t *value, bint array):
    """
    Move a native Gauss array into a new Python object.

    Parameters
    ----------
    value : feoarrdss_t *
        Owned native value; reset to an empty array on return.
    array : bool
        True for an oarrdssfe, False for an dssotife.

    Returns
    -------
    _dssfe
        Object owning the buffers.
    """

    cdef _dssfe res = _fe_new(array)

    feoarrdss_move(value, &res.fe)

    return res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _fe_status(int status, str operation) except *:
    """
    Raise the Python exception matching a native linear-algebra status.

    Parameters
    ----------
    status : int
        Native status (0 is success).
    operation : str
        Operation name for the message.
    """

    if status != 0:

        _status(operation, status)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrdss _fe_view(_dssfe value):
    """
    Return a non-owning oarrdss view of the embedded nip x (nrows * ncols) array.

    Parameters
    ----------
    value : _dssfe
        Gauss-point object; it must outlive the view and not change while the view is used.

    Returns
    -------
    oarrdss
        View (its flag is 0, so it never frees the buffers).
    """

    cdef oarrdss view = oarrdss.__new__(oarrdss)

    _status("view", oarrdss_view_matrix(&value.fe.arr, oarrdss_nrows(&value.fe.arr),
                                       oarrdss_ncols(&value.fe.arr), &view.arr))

    return view

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_plain(object value):
    """
    Convert sparse and AoS values to the diagonal scalar / SoA types used by the Gauss kernels.

    Parameters
    ----------
    value : object
        Operand.

    Returns
    -------
    object
        dssotinum for OTI scalars, oarrdss for OTI matrices, the value itself otherwise.
    """

    if isinstance(value, sotinum):

        return dssotinum(value)

    elif isinstance(value, matso):

        return oarrdss.from_sparse(value)

    elif isinstance(value, arrdss):

        return value.to_soa()

    # end if

    return value

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_from_real_ndarray(np.ndarray arr):
    """
    Convert a real numeric numpy.ndarray for Gauss operations: ndim <= 2 becomes a plain oarrdss
    (repeated across integration points), ndim == 3 becomes an oarrdssfe with first axis nip.
    """

    if arr.ndim <= 2:

        return _soa_from_numpy(arr, 0)

    elif arr.ndim == 3:

        return array(arr, nip=arr.shape[0])

    # end if

    raise ValueError(_ndmsg("rank_limit", "pyoti.diagonal.oarrdssfe", 3))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bint _fe_is_array(object value):
    """
    Tell whether a value is a Gauss-point array (as opposed to a Gauss-point scalar).

    Parameters
    ----------
    value : object
        Value.

    Returns
    -------
    bool
        True for an oarrdssfe.
    """

    return isinstance(value, oarrdssfe)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_binary(_dssfe left, object other, str op, bint reverse):
    """
    Evaluate a binary elementwise operation with a Gauss-point operand on the left.

    Gauss scalars broadcast over Gauss arrays point by point; plain OTI scalars and reals apply to
    every entry at every point; a plain OTI matrix is the same matrix at every point.

    Parameters
    ----------
    left : _dssfe
        Gauss-point operand.
    other : object
        Other operand: real, dssotinum/sotinum, oarrdss/matso/arrdss, dssotife or oarrdssfe.
    op : str
        One of "add", "sub", "mul", "div".
    reverse : bool
        True when the Gauss operand is the right-hand one (other op left).

    Returns
    -------
    dssotife or oarrdssfe
        Result, or NotImplemented for unsupported operands.
    """

    cdef feoarrdss_t res
    cdef feoarrdss_t tmp_a
    cdef feoarrdss_t tmp_b
    feoarrdss_init_empty(&res)
    feoarrdss_init_empty(&tmp_a)
    feoarrdss_init_empty(&tmp_b)
    cdef feoarrdss_t *A = &left.fe
    cdef feoarrdss_t *B = NULL
    cdef feoarrdss_t *X
    cdef coeff_t r
    cdef dssotinum o
    cdef oarrdss plain
    cdef _dssfe g
    cdef bint array = _fe_is_array(left)
    cdef int op_code = 0 if op == "add" else (1 if op == "sub" else (2 if op == "mul" else 3))
    cdef int status = 0

    other = _fe_plain(other)

    if _is_real_ndarray(other):

        other = _fe_from_real_ndarray(<np.ndarray>other)

    # end if

    if isinstance(other, Real):

        r = other

        with nogil:

            if op_code == 0:

                status = oarrdss_sum_rO_to(r, &A.arr, &res.arr)

            elif op_code == 1:

                if reverse:

                    status = oarrdss_sub_rO_to(r, &A.arr, &res.arr)

                else:

                    status = oarrdss_sub_Or_to(&A.arr, r, &res.arr)

                # end if

            elif op_code == 2:

                status = oarrdss_mul_rO_to(r, &A.arr, &res.arr)

            else:

                if reverse:

                    status = oarrdss_div_rO_to(r, &A.arr, &res.arr)

                else:

                    status = oarrdss_div_Or_to(&A.arr, r, &res.arr)

                # end if

            # end if

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, op)

        # end if

        feoarrdss_set_shape(feoarrdss_nrows(A), feoarrdss_ncols(A), feoarrdss_nip(A), &res)

        return _fe_take(&res, array)

    elif isinstance(other, dssotinum):

        o = other

        with nogil:

            if op_code == 0:

                status = oarrdss_sum_oO_to(&o.num, &A.arr, &res.arr)

            elif op_code == 1:

                if reverse:

                    status = oarrdss_sub_oO_to(&o.num, &A.arr, &res.arr)

                else:

                    status = oarrdss_sub_Oo_to(&A.arr, &o.num, &res.arr)

                # end if

            elif op_code == 2:

                status = oarrdss_mul_oO_to(&o.num, &A.arr, &res.arr)

            else:

                if reverse:

                    status = oarrdss_div_oO_to(&o.num, &A.arr, &res.arr)

                else:

                    status = oarrdss_div_Oo_to(&A.arr, &o.num, &res.arr)

                # end if

            # end if

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, op)

        # end if

        feoarrdss_set_shape(feoarrdss_nrows(A), feoarrdss_ncols(A), feoarrdss_nip(A), &res)

        return _fe_take(&res, array)

    elif isinstance(other, _dssfe):

        g = other
        B = &g.fe
        array = array or _fe_is_array(g)

        if feoarrdss_nip(B) != feoarrdss_nip(A):

            raise ValueError("Gauss-point operands have different numbers of integration points")

        # end if

    elif isinstance(other, oarrdss):

        plain = other

        with nogil:

            status = feoarrdss_from_oarrdss_to(&plain.arr, feoarrdss_nip(A), &tmp_b)

        # end with

        if status != 0:

            feoarrdss_free(&tmp_b)
            _fe_status(status, op)

        # end if

        B = &tmp_b
        array = True

    else:

        return NotImplemented

    # end if

    # Broadcast a 1 x 1 operand over the other's shape.
    if feoarrdss_nrows(A) != feoarrdss_nrows(B) or feoarrdss_ncols(A) != feoarrdss_ncols(B):

        if feoarrdss_nrows(A) == 1 and feoarrdss_ncols(A) == 1:

            with nogil:

                status = feoarrdss_bcast_to(A, feoarrdss_nrows(B), feoarrdss_ncols(B), &tmp_a)

            # end with

            A = &tmp_a

        elif feoarrdss_nrows(B) == 1 and feoarrdss_ncols(B) == 1:

            X = &tmp_a if B == &tmp_b else &tmp_b

            with nogil:

                if X == &tmp_b:

                    status = feoarrdss_bcast_to(B, feoarrdss_nrows(A), feoarrdss_ncols(A), &tmp_b)

                else:

                    status = feoarrdss_bcast_to(B, feoarrdss_nrows(A), feoarrdss_ncols(A), &tmp_a)

                # end if

            # end with

            B = X

        else:

            feoarrdss_free(&tmp_a)
            feoarrdss_free(&tmp_b)
            raise ValueError("Gauss-point operands have incompatible shapes ({}, {}) and ({}, {})"
                             .format(feoarrdss_nrows(A), feoarrdss_ncols(A), feoarrdss_nrows(B), feoarrdss_ncols(B)))

        # end if

        if status != 0:

            feoarrdss_free(&tmp_a)
            feoarrdss_free(&tmp_b)
            _fe_status(status, op)

        # end if

    # end if

    if reverse:

        A, B = B, A

    # end if

    with nogil:

        if op_code == 0:

            status = oarrdss_sum_OO_to(&A.arr, &B.arr, &res.arr)

        elif op_code == 1:

            status = oarrdss_sub_OO_to(&A.arr, &B.arr, &res.arr)

        elif op_code == 2:

            status = oarrdss_mul_OO_to(&A.arr, &B.arr, &res.arr)

        else:

            status = oarrdss_div_OO_to(&A.arr, &B.arr, &res.arr)

        # end if

    # end with

    if status != 0:

        feoarrdss_free(&res)
        feoarrdss_free(&tmp_a)
        feoarrdss_free(&tmp_b)
        _fe_status(status, op)

    # end if

    feoarrdss_set_shape(feoarrdss_nrows(A), feoarrdss_ncols(A), feoarrdss_nip(A), &res)
    feoarrdss_free(&tmp_a)
    feoarrdss_free(&tmp_b)

    return _fe_take(&res, array)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_unary(_dssfe value, str name):
    """
    Evaluate an elementary function at every entry and point through the SoA kernels.

    Parameters
    ----------
    value : _dssfe
        Argument.
    name : str
        Function name understood by math.pxi's _unary ("sin", "exp", ...).

    Returns
    -------
    dssotife or oarrdssfe
        Result of the same kind and shape.
    """

    return _fe_adopt(value, _unary(_fe_view(value), name))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_adopt(_dssfe like, oarrdss out):
    """
    Wrap an oarrdss computed on a Gauss value's embedded array as a Gauss value of the same kind.

    Parameters
    ----------
    like : _dssfe
        Gauss value whose shape and kind the result takes.
    out : oarrdss
        Result of an SoA operation on like's embedded nip x (nrows * ncols) array; its buffers
        move into the new object.

    Returns
    -------
    dssotife or oarrdssfe
        Gauss-point result.
    """

    cdef feoarrdss_t res = feoarrdss_init()

    res.arr = out.arr
    oarrdss_init_empty(&out.arr)
    feoarrdss_set_shape(feoarrdss_nrows(&like.fe), feoarrdss_ncols(&like.fe), feoarrdss_nip(&like.fe), &res)

    return _fe_take(&res, _fe_is_array(like))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _fe_replace(_dssfe target, feoarrdss_t *res) except -1:
    """
    Move a freshly built Gauss buffer into a Gauss value, honouring its live ``.real`` exports.

    Without exports the old buffer is freed and ``res`` moves in. With exports, ``res`` is copied into
    the existing buffer when the layout (points, shape, labels, order) is unchanged; otherwise the call
    raises ``BufferError`` (rule G1.3). ``res`` is consumed (reset to feoarrdss_init()) unless an error
    is raised, in which case it is freed.

    Parameters
    ----------
    target : _dssfe
        Value receiving the result.
    res : feoarrdss_t *
        Freshly built buffer.
    """

    cdef int status

    if (feoarrdss_nip(&target.fe) == feoarrdss_nip(res)
            and feoarrdss_nrows(&target.fe) == feoarrdss_nrows(res)
            and feoarrdss_ncols(&target.fe) == feoarrdss_ncols(res)):

        with nogil:

            status = oarrdss_assign_to(&res.arr, &target.fe.arr)

        # end with

        feoarrdss_free(res)
        feoarrdss_init_empty(res)

        if status != 0:

            _fe_status(status, "out")

        # end if

        return 0

    # end if

    if oarrdss_is_shared(&target.fe.arr):

        feoarrdss_free(res)
        feoarrdss_init_empty(res)
        _fe_status(OTI_ERR_BUSY, "out")

    # end if

    feoarrdss_move(res, &target.fe)
    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_store(object result, object out):
    """
    Move a result into a caller-provided output object (the out= argument of module functions).

    Parameters
    ----------
    result : object
        Freshly created result (dssotife, oarrdssfe, dssotinum or oarrdss).
    out : object
        None, or an object of a compatible type that receives the result.

    Returns
    -------
    object
        out when given, otherwise result.
    """

    cdef _dssfe gres, gout
    cdef oarrdss ares, aout
    cdef dssotinum sres, sout

    if out is None:

        return result

    # end if

    if isinstance(result, _dssfe) and isinstance(out, _dssfe):

        gres = result
        gout = out
        _fe_replace(gout, &gres.fe)

    elif isinstance(result, oarrdss) and isinstance(out, oarrdss):

        _soa_store_out(<oarrdss>out, <oarrdss>result)
        return out

    elif isinstance(result, dssotinum) and isinstance(out, dssotinum):

        sres = result
        sout = out
        dssoti_free(&sout.num)
        sout.num = sres.num
        sres.num = dssoti_init()

    else:

        raise TypeError("out= has type {} but the result is {}".format(
            type(out).__name__, type(result).__name__))

    # end if

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_factor(object direction):
    """
    Return the factor that turns an imaginary coefficient into a derivative.

    Parameters
    ----------
    direction : object
        Direction in any pyoti.sparse format, or a rawdir.

    Returns
    -------
    float
        Product of the factorials of the base multiplicities (1 for the real part).
    """

    cdef tuple pair = _direction(direction)
    cdef object labels
    cdef object factor = 1

    if pair[1] == 0:

        return 1.0

    # end if

    labels = _unrank(pair[0], pair[1])

    for count in _Counter(labels).values():

        factor *= _factorial(count)

    # end for

    return float(factor)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_block(_dssfe value, object direction):
    """
    Copy one direction block of the embedded array into a NumPy array shaped like the object.

    Parameters
    ----------
    value : _dssfe
        Gauss-point object.
    direction : object
        Direction in any pyoti.sparse format, or a rawdir; 0 or [] selects the real part.

    Returns
    -------
    numpy.ndarray
        Shape (nip,) for an dssotife, (nip, nrows, ncols) for an oarrdssfe; zeros when the direction
        is outside the active set or above the truncation order.
    """

    cdef tuple pair = _direction(direction)
    cdef int64_t block = _local_block_idx(&value.fe.arr, pair[0], pair[1])
    cdef object shape

    if _fe_is_array(value):

        shape = (feoarrdss_nip(&value.fe), feoarrdss_nrows(&value.fe), feoarrdss_ncols(&value.fe))

    else:

        shape = (feoarrdss_nip(&value.fe),)

    # end if

    if block < 0:

        return np.zeros(shape, dtype=np.float64)

    # end if

    return _arr_export(&value.fe.arr, block, False).reshape(shape).copy()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@cython.freelist(32)
cdef class _dssfe:
    """
    Common storage and operations of the diagonal Gauss-point types.

    The coefficients live in one feoarrdss_t: an nip x (nrows * ncols) SoA array whose entry
    (ip, i + j * nrows) is entry (i, j) of the matrix at integration point ip.
    """

    # Make NumPy defer to the reflected operators of this class instead of broadcasting over it.
    __array_ufunc__ = None

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize an empty native value.
        """

        feoarrdss_init_empty(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Release the native buffers.
        """

        feoarrdss_free(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def nip(self):
        """
        Number of integration points.

        Returns
        -------
        int
            Number of points.
        """

        return feoarrdss_nip(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def order(self):
        """
        Truncation order.

        Returns
        -------
        int
            Truncation order.
        """

        return oarrdss_trc_order(&self.fe.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def actual_order(self):
        """
        Highest order that may hold nonzero coefficients.

        Returns
        -------
        int
            Active order.
        """

        return oarrdss_act_order(&self.fe.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def nbases(self):
        """
        Number of active bases shared by every point.

        Returns
        -------
        int
            Size of the active set.
        """

        return oarrdss_nbases(&self.fe.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_active_bases(self):
        """
        Return the sorted active global bases.

        Returns
        -------
        list of int
            Active bases.
        """

        cdef bases_t i

        return [oarrdss_bases(&self.fe.arr)[i] for i in range(oarrdss_nbases(&self.fe.arr))]

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def active_bases(self):
        """
        Return the sorted active global bases, as ``oarrdss.active_bases``.

        Returns
        -------
        tuple of int
            Active bases (shared by every point).
        """

        return tuple(self.get_active_bases())

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def copy(self):
        """
        Return an independent copy.

        Returns
        -------
        dssotife or oarrdssfe
            Copy of the same kind.
        """

        cdef feoarrdss_t res = feoarrdss_init()
        cdef int status

        with nogil:

            status = feoarrdss_copy_to(&self.fe, &res)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "copy")

        # end if

        return _fe_take(&res, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def real(self):
        """
        Real part at every point as a read-only view (contracts 11.8, 11.11).

        The view is tracked: while it lives, an assignment that would relayout this value raises
        ``BufferError``.

        Returns
        -------
        numpy.ndarray
            Shape (nip,) for a scalar, (nip, nrows, ncols) for an array; ``.real.copy()`` is
            writable.
        """

        cdef object view = _arr_export(&self.fe.arr, 0, False)

        if not _fe_is_array(self):

            return view.reshape((feoarrdss_nip(&self.fe),))

        # end if

        return view

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def real_numpy(self):
        """
        Real part at every point (same as real).

        Returns
        -------
        numpy.ndarray
            Shape (nip,) for a scalar, (nip, nrows, ncols) for an array.
        """

        return _fe_block(self, 0)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_im(self, humdir):
        """
        Imaginary coefficient along a direction at every point.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        numpy.ndarray
            Shape (nip,) for a scalar, (nip, nrows, ncols) for an array.
        """

        return _fe_block(self, humdir)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_deriv(self, humdir):
        """
        Derivative along a direction at every point.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        numpy.ndarray
            Shape (nip,) for a scalar, (nip, nrows, ncols) for an array.
        """

        return _fe_block(self, humdir) * _fe_factor(humdir)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_order_im(self, order):
        """
        Keep only the coefficients of one order.

        Parameters
        ----------
        order : int
            Order to keep.

        Returns
        -------
        dssotife or oarrdssfe
            Result of the same kind.
        """

        cdef feoarrdss_t res = feoarrdss_init()
        cdef ord_t c_ord = <ord_t>order
        cdef int status

        with nogil:

            status = oarrdss_get_order_im_to(c_ord, &self.fe.arr, &res.arr)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "get_order_im")

        # end if

        feoarrdss_set_shape(feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe), feoarrdss_nip(&self.fe), &res)

        return _fe_take(&res, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate(self, humdir):
        """
        Zero a direction and every higher direction containing it, at every point.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        dssotife or oarrdssfe
            Truncated copy.
        """

        cdef tuple pair = _direction(humdir)
        cdef feoarrdss_t res = feoarrdss_init()
        cdef imdir_t d_idx = <imdir_t>pair[0]
        cdef ord_t d_ord = <ord_t>pair[1]
        cdef int status

        with nogil:

            status = oarrdss_truncate_im_to(d_idx, d_ord, &self.fe.arr, &res.arr)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "truncate")

        # end if

        feoarrdss_set_shape(feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe), feoarrdss_nip(&self.fe), &res)

        return _fe_take(&res, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate_order(self, order):
        """
        Remove the coefficients of this order and above, at every point.

        Parameters
        ----------
        order : int
            First order to remove.

        Returns
        -------
        dssotife or oarrdssfe
            Truncated copy.
        """

        cdef feoarrdss_t res = feoarrdss_init()
        cdef ord_t c_ord = <ord_t>order
        cdef int status

        with nogil:

            status = oarrdss_truncate_order_to(c_ord, &self.fe.arr, &res.arr)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "truncate_order")

        # end if

        feoarrdss_set_shape(feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe), feoarrdss_nip(&self.fe), &res)

        return _fe_take(&res, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set(self, rhs):
        """
        Overwrite every entry at every point.

        Parameters
        ----------
        rhs : float or dssotinum or sotinum or dssotife or oarrdss or matso or oarrdssfe
            New value. Scalars (plain or Gauss) fill every entry; a plain matrix is repeated at every
            point; a Gauss array must have the same shape.
        """

        cdef feoarrdss_t res = feoarrdss_init()
        cdef feoarrdss_t zero
        cdef _dssfe g
        cdef oarrdss plain
        cdef dssotinum o
        cdef uint64_t e
        cdef int status = 0

        rhs = _fe_plain(rhs)

        if isinstance(rhs, _dssfe):

            g = rhs

            if feoarrdss_nip(&g.fe) != feoarrdss_nip(&self.fe):

                raise ValueError("Gauss-point operands have different numbers of integration points")

            # end if

            if feoarrdss_nrows(&g.fe) == feoarrdss_nrows(&self.fe) and feoarrdss_ncols(&g.fe) == feoarrdss_ncols(&self.fe):

                with nogil:

                    status = feoarrdss_copy_to(&g.fe, &res)

                # end with

            elif feoarrdss_nrows(&g.fe) == 1 and feoarrdss_ncols(&g.fe) == 1:

                with nogil:

                    status = feoarrdss_bcast_to(&g.fe, feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe), &res)

                # end with

            else:

                raise ValueError("shape mismatch in set()")

            # end if

            if status != 0:

                feoarrdss_free(&res)
                _fe_status(status, "set")

            # end if

        elif isinstance(rhs, oarrdss):

            plain = rhs

            if oarrdss_nrows(&plain.arr) != feoarrdss_nrows(&self.fe) or oarrdss_ncols(&plain.arr) != feoarrdss_ncols(&self.fe):

                raise ValueError("shape mismatch in set()")

            # end if

            with nogil:

                status = feoarrdss_from_oarrdss_to(&plain.arr, feoarrdss_nip(&self.fe), &res)

            # end with

            if status != 0:

                feoarrdss_free(&res)
                _fe_status(status, "set")

            # end if

        else:

            zero = feoarrdss_zeros(oarrdss_bases(&self.fe.arr), oarrdss_nbases(&self.fe.arr),
                                  feoarrdss_nrows(&self.fe),
                                  feoarrdss_ncols(&self.fe), feoarrdss_nip(&self.fe), oarrdss_trc_order(&self.fe.arr))

            if isinstance(rhs, dssotinum):

                o = rhs

                with nogil:

                    status = oarrdss_sum_oO_to(&o.num, &zero.arr, &res.arr)

                # end with

                feoarrdss_free(&zero)

                if status != 0:

                    feoarrdss_free(&res)
                    _fe_status(status, "set")

                # end if

                feoarrdss_set_shape(feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe), feoarrdss_nip(&self.fe), &res)

            elif isinstance(rhs, Real):

                for e in range(oarrdss_size(&zero.arr)):

                    oarrdss_data(&zero.arr)[e] = rhs

                # end for

                res = zero

            else:

                feoarrdss_free(&zero)
                raise TypeError("unsupported value type {}".format(type(rhs).__name__))

            # end if

        # end if

        _fe_replace(self, &res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def gauss_integrate(self, w):
        """
        Integrate with the Gauss rule: sum over points of w_ip times the value at ip.

        Parameters
        ----------
        w : dssotife
            Weights (possibly OTI, e.g. w * detJ) at the same points.

        Returns
        -------
        dssotinum or oarrdss
            Integral (a scalar for an dssotife, a matrix for an oarrdssfe).
        """

        return gauss_integrate(self, w)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def extract_im(self, humdir):
        """
        Collect, at every entry and point, the coefficients that are multiples of a direction.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        dssotife or oarrdssfe
            Same semantics as oarrdss.extract_im, per entry and point.
        """

        return _fe_adopt(self, _fe_view(self).extract_im(humdir))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def extract_deriv(self, humdir):
        """
        Collect, at every entry and point, the multiples of a direction as derivatives.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        dssotife or oarrdssfe
            Same semantics as oarrdss.extract_deriv, per entry and point.
        """

        return _fe_adopt(self, _fe_view(self).extract_deriv(humdir))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def short_repr(self):
        """
        Short representation: the number of points and the real part.

        Returns
        -------
        str
            Representation.
        """

        return "{}< nip: {}, re:\n{}>".format(type(self).__name__, feoarrdss_nip(&self.fe), repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def long_repr(self):
        """
        Long representation: shape, number of points, active set, order and real part.

        Returns
        -------
        str
            Representation.
        """

        return "{}< shape: {}, nip: {}, bases: {}, order: {}, re:\n{}>".format(
            type(self).__name__, (feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe)), feoarrdss_nip(&self.fe),
            self.get_active_bases(), oarrdss_trc_order(&self.fe.arr), repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def list_repr(self):
        """
        One line per integration point with the value at that point.

        Returns
        -------
        str
            Representation.
        """

        cdef uint64_t ip
        cdef str out = "{}< nip: {}, \n".format(type(self).__name__, feoarrdss_nip(&self.fe))

        for ip in range(feoarrdss_nip(&self.fe)):

            out += "({0:d}) {1}\n".format(ip, str(self.get_ip(ip)))

        # end for

        return out + ">"

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __neg__(self):
        """
        Negate every entry at every point.

        Returns
        -------
        dssotife or oarrdssfe
            Negated copy.
        """

        cdef feoarrdss_t res = feoarrdss_init()
        cdef int status

        with nogil:

            status = oarrdss_neg_to(&self.fe.arr, &res.arr)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "neg")

        # end if

        feoarrdss_set_shape(feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe), feoarrdss_nip(&self.fe), &res)

        return _fe_take(&res, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __pos__(self):
        """
        Return a copy.

        Returns
        -------
        dssotife or oarrdssfe
            Copy.
        """

        return self.copy()

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __abs__(self):
        """
        Absolute value at every entry and point (entries with a negative real part are negated).

        Returns
        -------
        dssotife or oarrdssfe
            Absolute value.
        """

        return _fe_adopt(self, _builtins.abs(_fe_view(self)))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __add__(self, other):
        """
        Add elementwise.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Sum.
        """

        return _fe_binary(self, other, "add", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __radd__(self, other):
        """
        Add elementwise (reflected).

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix.

        Returns
        -------
        dssotife or oarrdssfe
            Sum.
        """

        return _fe_binary(self, other, "add", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __sub__(self, other):
        """
        Subtract elementwise.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Difference.
        """

        return _fe_binary(self, other, "sub", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rsub__(self, other):
        """
        Subtract elementwise (reflected: other - self).

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix.

        Returns
        -------
        dssotife or oarrdssfe
            Difference.
        """

        return _fe_binary(self, other, "sub", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __mul__(self, other):
        """
        Multiply elementwise (Gauss scalars broadcast over Gauss arrays point by point).

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Product.
        """

        return _fe_binary(self, other, "mul", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rmul__(self, other):
        """
        Multiply elementwise (reflected).

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix.

        Returns
        -------
        dssotife or oarrdssfe
            Product.
        """

        return _fe_binary(self, other, "mul", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __truediv__(self, other):
        """
        Divide elementwise.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Quotient.
        """

        return _fe_binary(self, other, "div", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rtruediv__(self, other):
        """
        Divide elementwise (reflected: other / self).

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix.

        Returns
        -------
        dssotife or oarrdssfe
            Quotient.
        """

        return _fe_binary(self, other, "div", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iadd__(self, other):
        """
        Add in place.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Updated object.
        """

        return _fe_inplace(self, _fe_binary(self, other, "add", False))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __isub__(self, other):
        """
        Subtract in place.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Updated object.
        """

        return _fe_inplace(self, _fe_binary(self, other, "sub", False))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __imul__(self, other):
        """
        Multiply in place.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Updated object.
        """

        return _fe_inplace(self, _fe_binary(self, other, "mul", False))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __itruediv__(self, other):
        """
        Divide in place.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        dssotife or oarrdssfe
            Updated object.
        """

        return _fe_inplace(self, _fe_binary(self, other, "div", False))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __pow__(self, exponent, modulo):
        """
        Raise every entry at every point to a real power.

        Parameters
        ----------
        exponent : float
            Real exponent.
        modulo : None
            Unsupported; must be None.

        Returns
        -------
        dssotife or oarrdssfe
            Power.
        """

        cdef feoarrdss_t res = feoarrdss_init()
        cdef double exp_val
        cdef int status

        if modulo is not None or not isinstance(exponent, Real):

            return NotImplemented

        # end if

        exp_val = float(exponent)

        with nogil:

            status = oarrdss_pow_to(&self.fe.arr, exp_val, &res.arr)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "pow")

        # end if

        feoarrdss_set_shape(feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe), feoarrdss_nip(&self.fe), &res)

        return _fe_take(&res, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_inplace(_dssfe target, object result):
    """
    Move a result of the same kind into the target (the in-place operators).

    Parameters
    ----------
    target : _dssfe
        Left operand of the in-place operator.
    result : object
        Freshly computed result.

    Returns
    -------
    object
        target when the kinds match (updated in place), otherwise result.
    """

    cdef _dssfe g

    if result is NotImplemented or type(result) is not type(target):

        return result

    # end if

    g = result
    _fe_replace(target, &g.fe)

    return target

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef class dssotife(_dssfe):
    """
    Diagonal OTI scalar at nip integration points (counterpart of pyoti.sparse.sotife).
    """

    # ****************************************************************************************************
    def __init__(self, real=0.0, nip=1, order=0, nbases=0, bases=()):
        """
        Create a Gauss-point scalar holding the same value at every point.

        Same leading arguments as pyoti.sparse.sotife(real, nip, order, nbases).

        Parameters
        ----------
        real : float or dssotinum or sotinum
            Value at every point.
        nip : int
            Number of integration points.
        order : int
            Minimum truncation order.
        nbases : int
            Accepted for pyoti.sparse compatibility (a capacity hint there); unused.
        bases : iterable of int
            Extra active bases to include (the value's own bases are always included).
        """

        cdef dssotife res = _fe_scalar(real, bases, order, nip)

        feoarrdss_free(&self.fe)
        self.fe = res.fe
        res.fe = feoarrdss_init()

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_sparse(cls, value):
        """
        Convert a pyoti.sparse Gauss-point scalar.

        Parameters
        ----------
        value : pyoti.sparse.sotife
            Sparse Gauss-point scalar.

        Returns
        -------
        dssotife
            Diagonal copy.
        """

        cdef dssotife res = _fe_scalar(0.0, (), 0, value.nip)
        cdef uint64_t ip

        for ip in range(value.nip):

            res[ip] = dssotinum(value[ip])

        # end for

        return res

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_sparse(self):
        """
        Convert to a pyoti.sparse Gauss-point scalar.

        Returns
        -------
        pyoti.sparse.sotife
            Sparse copy.
        """

        import pyoti.full.sparse as _sparse

        cdef uint64_t ip
        res = _sparse.zero(nip=feoarrdss_nip(&self.fe))

        for ip in range(feoarrdss_nip(&self.fe)):

            res[ip] = self[ip].to_sparse()

        # end for

        return res

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def shape(self):
        """
        Shape of the value at each point, (1, 1).

        Returns
        -------
        tuple
            (1, 1).
        """

        return (1, 1)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __getitem__(self, ip):
        """
        Return the value at one integration point.

        Parameters
        ----------
        ip : int
            Integration point (negative values count from the end).

        Returns
        -------
        dssotinum
            Independent copy of the value at ip.
        """

        return self.get_ip(ip)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_ip(self, ip):
        """
        Return the value at one integration point.

        Parameters
        ----------
        ip : int
            Integration point (negative values count from the end).

        Returns
        -------
        dssotinum
            Independent copy of the value at ip.
        """

        cdef int64_t k = _fe_point(ip, feoarrdss_nip(&self.fe))
        cdef oarrdss_t one
        cdef dssotinum_t num = dssoti_init()
        cdef int status

        oarrdss_init_empty(&one)

        with nogil:

            status = feoarrdss_get_ip_to(k, &self.fe, &one)

            if status == 0:

                status = oarrdss_get_item_to(0, 0, &one, &num)

            # end if

            oarrdss_free(&one)

        # end with

        _dss_ok("getitem", status, &num)
        return dssotinum.wrap(num)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __setitem__(self, ip, value):
        """
        Overwrite the value at one integration point.

        Parameters
        ----------
        ip : int
            Integration point (negative values count from the end).
        value : float or dssotinum or sotinum
            New value.
        """

        cdef int64_t k = _fe_point(ip, feoarrdss_nip(&self.fe))
        cdef dssotinum o
        cdef int status

        value = _fe_plain(value)

        if isinstance(value, dssotinum):

            o = value
            status = feoarrdss_set_ijk_o(&o.num, 0, 0, k, &self.fe)
            _fe_status(status, "setitem")

        elif isinstance(value, Real):

            status = feoarrdss_set_ijk_r(value, 0, 0, k, &self.fe)
            _fe_status(status, "setitem")

        else:

            raise TypeError("expected a real or OTI scalar")

        # end if

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __repr__(self):
        """
        Describe the scalar and its real part at every point.

        Returns
        -------
        str
            Representation.
        """

        return "dssotife(nip={}, bases={}, order={}, real={})".format(
            feoarrdss_nip(&self.fe), self.get_active_bases(), oarrdss_trc_order(&self.fe.arr),
            self.real.tolist())

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int64_t _fe_point(object ip, uint64_t nip) except -1:
    """
    Normalize and check an integration-point index.

    Parameters
    ----------
    ip : int
        Index (negative values count from the end).
    nip : int
        Number of integration points.

    Returns
    -------
    int
        Index in [0, nip).
    """

    cdef int64_t k = ip

    if k < 0:

        k += nip

    # end if

    if k < 0 or k >= <int64_t>nip:

        raise IndexError("integration point {} out of range for nip={}".format(ip, nip))

    # end if

    return k

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _fe_axis(object key, uint64_t n):
    """
    Parse one axis of a Gauss-array index.

    Parameters
    ----------
    key : int or slice
        Index along the axis.
    n : int
        Axis length.

    Returns
    -------
    tuple
        (start, count, step, is_integer).
    """

    cdef object k

    if isinstance(key, slice):

        # slice.indices clips huge bounds as NumPy does; a step only matters for two or more
        # elements, where it is below n, so a huge step on one element becomes 1 (C3).
        start, stop, step = key.indices(n)
        count = len(range(start, stop, step))

        return (start, count, step if count > 1 else 1, False)

    # end if

    k = _operator.index(key)

    if k < 0:

        k += n

    # end if

    if k < 0 or k >= n:

        raise IndexError("index {} out of range for size {}".format(key, n))

    # end if

    return (k, 1, 1, True)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _fe_key(object key, uint64_t nrows, uint64_t ncols):
    """
    Parse a matsofe-style index of a Gauss array.

    Parameters
    ----------
    key : int or slice or tuple
        A row index/slice, or a (row, column) pair of integers and slices.
    nrows : int
        Rows.
    ncols : int
        Columns.

    Returns
    -------
    tuple
        (row axis, column axis, both_integers); each axis as returned by _fe_axis.
    """

    cdef tuple rows, cols

    if isinstance(key, tuple):

        if len(key) != 2:

            raise IndexError("Gauss arrays take one or two indices; use get_ip() for points")

        # end if

        rows = _fe_axis(key[0], nrows)
        cols = _fe_axis(key[1], ncols)

    else:

        rows = _fe_axis(key, nrows)
        cols = _fe_axis(slice(None), ncols)

    # end if

    return (rows, cols, rows[3] and cols[3])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef class oarrdssfe(_dssfe):
    """
    Diagonal OTI matrix at nip integration points (counterpart of pyoti.sparse.matsofe).
    """

    # ****************************************************************************************************
    def __init__(self, shape=(1, 1), nip=1, order=0, nbases=0, bases=()):
        """
        Create a zero Gauss-point matrix.

        Same leading arguments as pyoti.sparse.matsofe(shape, nip, order, nbases).

        Parameters
        ----------
        shape : int or tuple of int
            (nrows, ncols) at each point; an int n means (n, 1).
        nip : int
            Number of integration points.
        order : int
            Truncation order.
        nbases : int
            Accepted for pyoti.sparse compatibility (a capacity hint there); unused.
        bases : iterable of int
            Active bases.
        """

        cdef oarrdssfe res = _fe_zeros(shape, bases, order, nip)

        feoarrdss_free(&self.fe)
        self.fe = res.fe
        res.fe = feoarrdss_init()

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_sparse(cls, value):
        """
        Convert a pyoti.sparse Gauss-point matrix.

        Parameters
        ----------
        value : pyoti.sparse.matsofe
            Sparse Gauss-point matrix.

        Returns
        -------
        oarrdssfe
            Diagonal copy.
        """

        cdef oarrdssfe res = _fe_zeros(value.shape, (), 0, value.nip)
        cdef uint64_t ip

        for ip in range(value.nip):

            res.set_ip(ip, value.get_ip(ip))

        # end for

        return res

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_points(cls, values):
        """
        Stack plain matrices, one per integration point.

        Parameters
        ----------
        values : sequence of oarrdss or matso
            Matrices of equal shape.

        Returns
        -------
        oarrdssfe
            Gauss-point matrix with nip = len(values).
        """

        cdef list mats = [_fe_plain(v) for v in values]
        cdef oarrdssfe res
        cdef uint64_t ip

        if not mats:

            raise ValueError("from_points() needs at least one matrix")

        # end if

        res = _fe_zeros(mats[0].shape, (), 0, len(mats))

        for ip in range(len(mats)):

            res.set_ip(ip, mats[ip])

        # end for

        return res

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_sparse(self):
        """
        Convert to a pyoti.sparse Gauss-point matrix.

        Returns
        -------
        pyoti.sparse.matsofe
            Sparse copy.
        """

        import pyoti.full.sparse as _sparse

        cdef uint64_t ip, i, j
        cdef oarrdss point

        res = _sparse.zeros((feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe)), nip=feoarrdss_nip(&self.fe))

        for ip in range(feoarrdss_nip(&self.fe)):

            point = self.get_ip(ip)

            for i in range(feoarrdss_nrows(&self.fe)):

                for j in range(feoarrdss_ncols(&self.fe)):

                    res.set_ijk(point[i, j].to_sparse(), i, j, ip)

                # end for

            # end for

        # end for

        return res

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def shape(self):
        """
        Shape of the matrix at each point.

        Returns
        -------
        tuple
            (nrows, ncols).
        """

        return (feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def nrows(self):
        """
        Rows at each point.

        Returns
        -------
        int
            Rows.
        """

        return feoarrdss_nrows(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def ncols(self):
        """
        Columns at each point.

        Returns
        -------
        int
            Columns.
        """

        return feoarrdss_ncols(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def size(self):
        """
        Entries at each point.

        Returns
        -------
        int
            nrows * ncols.
        """

        return feoarrdss_nrows(&self.fe) * feoarrdss_ncols(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def T(self):
        """
        Transpose at every point.

        Returns
        -------
        oarrdssfe
            Transposed copy.
        """

        return self.transpose()

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def transpose(self):
        """
        Transpose at every point.

        Returns
        -------
        oarrdssfe
            Transposed copy.
        """

        cdef feoarrdss_t res = feoarrdss_init()
        cdef int status

        with nogil:

            status = feoarrdss_transpose_to(&self.fe, &res)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "T")

        # end if

        return _fe_take(&res, True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_ip(self, ip):
        """
        Return the matrix at one integration point.

        Parameters
        ----------
        ip : int
            Integration point (negative values count from the end).

        Returns
        -------
        oarrdss
            Independent plain matrix.
        """

        cdef int64_t k = _fe_point(ip, feoarrdss_nip(&self.fe))
        cdef oarrdss_t res
        cdef int status

        oarrdss_init_empty(&res)

        with nogil:

            status = feoarrdss_get_ip_to(k, &self.fe, &res)

        # end with

        _soa_ok("get_ip", status, &res)
        return oarrdss.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set_ip(self, ip, value):
        """
        Overwrite the matrix at one integration point.

        Parameters
        ----------
        ip : int
            Integration point (negative values count from the end).
        value : oarrdss or matso or arrdss
            Plain matrix of the same shape.
        """

        cdef int64_t k = _fe_point(ip, feoarrdss_nip(&self.fe))
        cdef oarrdss plain
        cdef int status

        value = _fe_plain(value)

        if not isinstance(value, oarrdss):

            raise TypeError("set_ip expects a plain OTI matrix")

        # end if

        plain = value

        if oarrdss_nrows(&plain.arr) != feoarrdss_nrows(&self.fe) or oarrdss_ncols(&plain.arr) != feoarrdss_ncols(&self.fe):

            raise ValueError("shape mismatch in set_ip()")

        # end if

        with nogil:

            status = feoarrdss_set_ip(&plain.arr, k, &self.fe)

        # end with

        _fe_status(status, "set_ip")

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set_ijk(self, rhs, i, j, k):
        """
        Overwrite entry (i, j) at integration point k.

        Parameters
        ----------
        rhs : float or dssotinum or sotinum
            New value.
        i : int
            Row.
        j : int
            Column.
        k : int
            Integration point.
        """

        cdef dssotinum o
        cdef int status

        rhs = _fe_plain(rhs)

        if isinstance(rhs, dssotinum):

            o = rhs
            status = feoarrdss_set_ijk_o(&o.num, i, j, k, &self.fe)
            _fe_status(status, "set_ijk")

        elif isinstance(rhs, Real):

            status = feoarrdss_set_ijk_r(rhs, i, j, k, &self.fe)
            _fe_status(status, "set_ijk")

        else:

            raise ValueError("Supported values are real scalars, dssotinum and sotinum.")

        # end if

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_item_ij(self, i, j, out=None):
        """
        Return entry (i, j) at every point.

        Parameters
        ----------
        i : int
            Row.
        j : int
            Column.
        out : dssotife, optional
            Receives the result.

        Returns
        -------
        dssotife
            Entry as a Gauss-point scalar.
        """

        return _fe_store(self[i, j], out)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __getitem__(self, key):
        """
        Index like pyoti.sparse.matsofe: rows, (row, column) pairs and slices, at every point.

        Parameters
        ----------
        key : int or slice or tuple
            Index.

        Returns
        -------
        dssotife or oarrdssfe
            A Gauss scalar for two integer indices, otherwise a Gauss sub-matrix.
        """

        cdef tuple parsed = _fe_key(key, feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe))
        cdef tuple rows = parsed[0]
        cdef tuple cols = parsed[1]
        cdef feoarrdss_t res = feoarrdss_init()
        cdef uint64_t r0 = rows[0], rn = rows[1], c0 = cols[0], cn = cols[1]
        cdef int64_t rs = rows[2], cs = cols[2]
        cdef int status

        with nogil:

            status = feoarrdss_get_slice_to(&self.fe, r0, rn, rs, c0, cn, cs, &res)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "getitem")

        # end if

        return _fe_take(&res, not parsed[2])

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __setitem__(self, key, value):
        """
        Assign like pyoti.sparse.matsofe, at every point.

        Parameters
        ----------
        key : int or slice or tuple
            Index.
        value : object
            Real or OTI scalar (fills the block), Gauss scalar (point by point), plain matrix (the
            same at every point) or Gauss matrix of the block's shape.
        """

        cdef tuple parsed = _fe_key(key, feoarrdss_nrows(&self.fe), feoarrdss_ncols(&self.fe))
        cdef tuple rows = parsed[0]
        cdef tuple cols = parsed[1]
        cdef uint64_t r0 = rows[0], rn = rows[1], c0 = cols[0], cn = cols[1]
        cdef int64_t rs = rows[2], cs = cols[2]
        cdef feoarrdss_t tmp = feoarrdss_init()
        cdef _dssfe g
        cdef oarrdss plain
        cdef int status = 0

        value = _fe_plain(value)

        if isinstance(value, _dssfe):

            g = value

            if feoarrdss_nip(&g.fe) != feoarrdss_nip(&self.fe):

                raise ValueError("Gauss-point operands have different numbers of integration points")

            # end if

            if g is self:

                with nogil:

                    status = feoarrdss_copy_to(&g.fe, &tmp)

                    if status == 0:

                        status = feoarrdss_set_slice(&tmp, r0, rn, rs, c0, cn, cs, &self.fe)

                    # end if

                    feoarrdss_free(&tmp)

                # end with

                _fe_status(status, "setitem")
                return

            # end if

            if not ((feoarrdss_nrows(&g.fe) == rows[1] and feoarrdss_ncols(&g.fe) == cols[1])
                    or (feoarrdss_nrows(&g.fe) == 1 and feoarrdss_ncols(&g.fe) == 1)):

                raise ValueError("shape mismatch in Gauss-array assignment")

            # end if

            with nogil:

                status = feoarrdss_set_slice(&g.fe, r0, rn, rs, c0, cn, cs, &self.fe)

            # end with

            _fe_status(status, "setitem")

        elif isinstance(value, oarrdss):

            plain = value

            if oarrdss_nrows(&plain.arr) != rows[1] or oarrdss_ncols(&plain.arr) != cols[1]:

                raise ValueError("shape mismatch in Gauss-array assignment")

            # end if

            with nogil:

                status = feoarrdss_from_oarrdss_to(&plain.arr, feoarrdss_nip(&self.fe), &tmp)

                if status == 0:

                    status = feoarrdss_set_slice(&tmp, r0, rn, rs, c0, cn, cs, &self.fe)

                # end if

                feoarrdss_free(&tmp)

            # end with

            _fe_status(status, "setitem")

        elif isinstance(value, (Real, dssotinum)):

            g = _fe_scalar(value, (), 0, feoarrdss_nip(&self.fe))

            with nogil:

                status = feoarrdss_set_slice(&g.fe, r0, rn, rs, c0, cn, cs, &self.fe)

            # end with

            _fe_status(status, "setitem")

        else:

            raise TypeError("unsupported value type {}".format(type(value).__name__))

        # end if

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def dot(self, other):
        """
        Matrix product at every point.

        Parameters
        ----------
        other : oarrdssfe or oarrdss or matso
            Right operand.

        Returns
        -------
        oarrdssfe
            Product.
        """

        return _fe_dot(self, other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __matmul__(self, other):
        """
        Matrix product at every point.

        Parameters
        ----------
        other : oarrdssfe or oarrdss or matso
            Right operand.

        Returns
        -------
        oarrdssfe
            Product.
        """

        return _fe_dot(self, other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rmatmul__(self, other):
        """
        Matrix product at every point (reflected: other @ self).

        Parameters
        ----------
        other : oarrdss or matso
            Left operand.

        Returns
        -------
        oarrdssfe
            Product.
        """

        return _fe_dot(other, self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def inv(self):
        """
        Inverse at every point.

        Returns
        -------
        oarrdssfe
            Inverse.
        """

        return _fe_inv(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def det(self):
        """
        Determinant at every point.

        Returns
        -------
        dssotife
            Determinant.
        """

        return _fe_det(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __repr__(self):
        """
        Describe the matrix and its real part at every point.

        Returns
        -------
        str
            Representation.
        """

        return "oarrdssfe(shape={}, nip={}, bases={}, order={})\nreal =\n{}".format(
            self.shape, feoarrdss_nip(&self.fe), self.get_active_bases(), oarrdss_trc_order(&self.fe.arr),
            repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_zeros(shape, bases, order, nip):
    """
    Create an oarrdssfe of zeros at nip integration points.

    Parameters
    ----------
    shape : int or tuple of int
        (nrows, ncols) at each point; an int n means (n, 1).
    bases : iterable of int
        Sorted active global bases (may be empty).
    order : int
        Truncation order.
    nip : int
        Number of integration points (> 0).

    Returns
    -------
    oarrdssfe
        New Gauss-point array.
    """

    cdef list active = _bases(bases)
    cdef np.ndarray[np.uint16_t, ndim=1] labels = np.asarray(active, dtype=np.uint16)
    cdef bases_t *ptr = NULL
    cdef feoarrdss_t res

    if isinstance(shape, int):

        shape = (shape, 1)

    # end if

    shape = tuple(shape)

    if len(shape) != 2 or any(not isinstance(x, int) or x < 0 for x in shape):

        raise ValueError("shape must be (nonnegative rows, nonnegative columns)")

    # end if

    if order < 0 or order > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

    if nip < 1:

        raise ValueError("nip must be positive")

    # end if

    if active:

        ptr = <bases_t *>labels.data

    # end if

    res = feoarrdss_zeros(ptr, len(active), shape[0], shape[1], nip, order)

    return _fe_take(&res, True)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_scalar(value, bases, order, nip):
    """
    Create an dssotife holding the same value at nip integration points.

    Parameters
    ----------
    value : float or dssotinum or sotinum
        Value at every point.
    bases : iterable of int
        Sorted active global bases to include (may be empty).
    order : int
        Minimum truncation order.
    nip : int
        Number of integration points (> 0).

    Returns
    -------
    dssotife
        New Gauss-point scalar.
    """

    cdef list active = _bases(bases)
    cdef np.ndarray[np.uint16_t, ndim=1] labels = np.asarray(active, dtype=np.uint16)
    cdef bases_t *ptr = NULL
    cdef feoarrdss_t zero, res = feoarrdss_init()
    cdef dssotinum o
    cdef uint64_t ip
    cdef int status

    if order < 0 or order > _MAXORDER_OTI:

        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

    # end if

    if nip < 1:

        raise ValueError("nip must be positive")

    # end if

    if active:

        ptr = <bases_t *>labels.data

    # end if

    zero  = feoarrdss_zeros(ptr, len(active), 1, 1, nip, order)
    value = _fe_plain(value)

    if isinstance(value, dssotinum):

        o = value

        with nogil:

            status = feoarrdss_grow(o.num.p_bases, o.num.nbases, o.num.trc_order, &zero)

            if status == 0:

                status = oarrdss_sum_oO_to(&o.num, &zero.arr, &res.arr)

            # end if

            feoarrdss_free(&zero)

        # end with

        if status != 0:

            feoarrdss_free(&res)
            _fe_status(status, "scalar")

        # end if

        feoarrdss_set_shape(1, 1, nip, &res)

    elif isinstance(value, Real):

        for ip in range(nip):

            oarrdss_data(&zero.arr)[ip] = value

        # end for

        res = zero

    else:

        feoarrdss_free(&zero)
        raise TypeError("expected a real or OTI scalar")

    # end if

    return _fe_take(&res, False)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def gauss_integrate(val, w, out=None):
    """
    Integrate with the Gauss rule: the sum over points of w_ip times val at ip.

    Parameters
    ----------
    val : dssotife or oarrdssfe
        Integrand at the points.
    w : dssotife
        Weights at the same points (possibly OTI, e.g. w * detJ).
    out : dssotinum or oarrdss, optional
        Receives the result.

    Returns
    -------
    dssotinum or oarrdss
        Integral: a scalar for an dssotife integrand, a matrix for an oarrdssfe.
    """

    cdef _dssfe v, g
    cdef oarrdss_t res
    cdef dssotinum_t num = dssoti_init()
    cdef int status

    oarrdss_init_empty(&res)

    if not isinstance(val, _dssfe) or not isinstance(w, dssotife):

        raise TypeError("gauss_integrate expects a Gauss-point value and dssotife weights")

    # end if

    v = val
    g = w

    with nogil:

        status = feoarrdss_integrate_to(&v.fe, &g.fe, &res)

    # end with

    _soa_ok("gauss_integrate", status, &res)

    if _fe_is_array(v):

        return _fe_store(oarrdss.wrap(res), out)

    # end if

    status = oarrdss_get_item_to(0, 0, &res, &num)
    oarrdss_free(&res)
    _dss_ok("gauss_integrate", status, &num)

    return _fe_store(dssotinum.wrap(num), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_dot(left, right, out=None):
    """
    Matrix product at every point with at least one Gauss-point operand.

    Parameters
    ----------
    left : oarrdssfe or oarrdss or matso or arrdss
        Left operand.
    right : oarrdssfe or oarrdss or matso or arrdss
        Right operand.
    out : oarrdssfe, optional
        Receives the result.

    Returns
    -------
    oarrdssfe
        Product.
    """

    cdef _dssfe a, b
    cdef oarrdss p
    cdef feoarrdss_t res = feoarrdss_init()
    cdef int status

    left  = _fe_plain(left)
    right = _fe_plain(right)

    if _is_real_ndarray(left):

        left = _fe_from_real_ndarray(<np.ndarray>left)

    # end if

    if _is_real_ndarray(right):

        right = _fe_from_real_ndarray(<np.ndarray>right)

    # end if

    if isinstance(left, _dssfe) and isinstance(right, _dssfe):

        a = left
        b = right

        if feoarrdss_nip(&a.fe) != feoarrdss_nip(&b.fe):

            raise ValueError("Gauss-point operands have different numbers of integration points")

        # end if

        with nogil:

            status = feoarrdss_matmul_FF_to(&a.fe, &b.fe, &res)

        # end with

    elif isinstance(left, _dssfe) and isinstance(right, oarrdss):

        a = left
        p = right

        with nogil:

            status = feoarrdss_matmul_FO_to(&a.fe, &p.arr, &res)

        # end with

    elif isinstance(left, oarrdss) and isinstance(right, _dssfe):

        p = left
        b = right

        with nogil:

            status = feoarrdss_matmul_OF_to(&p.arr, &b.fe, &res)

        # end with

    else:

        raise TypeError("dot expects a Gauss-point matrix and an OTI matrix")

    # end if

    if status != 0:

        feoarrdss_free(&res)
        _fe_status(status, "dot")

    # end if

    return _fe_store(_fe_take(&res, True), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_dot_product(left, right, out=None):
    """
    Sum of elementwise products at every point, with at least one Gauss-point operand.

    Parameters
    ----------
    left : object
        Gauss-point value or plain OTI matrix with the same number of entries as right.
    right : object
        Gauss-point value or plain OTI matrix.
    out : dssotife, optional
        Receives the result.

    Returns
    -------
    dssotife
        Dot product at every point.
    """

    cdef _dssfe a, b
    cdef oarrdss p
    cdef feoarrdss_t res = feoarrdss_init()
    cdef int status

    left  = _fe_plain(left)
    right = _fe_plain(right)

    # Entries pair row-major, as in pyoti.sparse. The kernels pair column-major, which is the same
    # for equal shapes and for vectors; otherwise pair the transposes.
    if left.shape != right.shape:

        left  = left.T
        right = right.T

    # end if

    if isinstance(left, _dssfe) and isinstance(right, _dssfe):

        a = left
        b = right

        if feoarrdss_nip(&a.fe) != feoarrdss_nip(&b.fe):

            raise ValueError("Gauss-point operands have different numbers of integration points")

        # end if

        with nogil:

            status = feoarrdss_dot_product_FF_to(&a.fe, &b.fe, &res)

        # end with

    elif isinstance(left, _dssfe) and isinstance(right, oarrdss):

        a = left
        p = right

        with nogil:

            status = feoarrdss_dot_product_FO_to(&a.fe, &p.arr, &res)

        # end with

    elif isinstance(left, oarrdss) and isinstance(right, _dssfe):

        p = left
        b = right

        with nogil:

            status = feoarrdss_dot_product_FO_to(&b.fe, &p.arr, &res)

        # end with

    else:

        raise TypeError("dot_product expects a Gauss-point value and an OTI matrix")

    # end if

    if status != 0:

        feoarrdss_free(&res)
        _fe_status(status, "dot_product")

    # end if

    return _fe_store(_fe_take(&res, False), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_det(value, out=None, singular="error"):
    """
    Determinant at every point.
    """

    cdef _dssfe a = value
    cdef int32_t mode = _det_mode(singular)
    cdef feoarrdss_t res
    cdef int status
    feoarrdss_init_empty(&res)

    with nogil:

        status = feoarrdss_det_ex_to(&a.fe, mode, &res)

    # end with

    if status != 0:

        feoarrdss_free(&res)
        _fe_status(status, "det")

    # end if

    return _fe_store(_fe_take(&res, False), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_solve(K, b, out=None):
    """
    Solve K X = B at every point (batched over points).
    """

    cdef _dssfe k = K
    cdef _dssfe r = b
    cdef feoarrdss_t res
    cdef int status
    feoarrdss_init_empty(&res)

    with nogil:

        status = feoarrdss_solve_to(&k.fe, &r.fe, &res)

    # end with

    if status != 0:

        feoarrdss_free(&res)
        _fe_status(status, "solve")

    # end if

    return _fe_store(_fe_take(&res, True), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_inv(value, out=None):
    """
    Inverse at every point.

    Parameters
    ----------
    value : oarrdssfe
        Square Gauss-point matrix.
    out : oarrdssfe, optional
        Receives the result.

    Returns
    -------
    oarrdssfe
        Inverse.
    """

    cdef _dssfe a = value
    cdef feoarrdss_t res = feoarrdss_init()
    cdef int status

    with nogil:

        status = feoarrdss_inv_to(&a.fe, &res)

    # end with

    if status != 0:

        feoarrdss_free(&res)
        _fe_status(status, "inv")

    # end if

    return _fe_store(_fe_take(&res, True), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_transpose(value, out=None):
    """
    Transpose at every point.

    Parameters
    ----------
    value : oarrdssfe
        Gauss-point matrix.
    out : oarrdssfe, optional
        Receives the result.

    Returns
    -------
    oarrdssfe
        Transpose.
    """

    cdef _dssfe a = value
    cdef feoarrdss_t res = feoarrdss_init()
    cdef int status

    with nogil:

        status = feoarrdss_transpose_to(&a.fe, &res)

    # end with

    if status != 0:

        feoarrdss_free(&res)
        _fe_status(status, "transpose")

    # end if

    return _fe_store(_fe_take(&res, _fe_is_array(a)), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_arith(op, left, right, out=None):
    """
    Module-level sum/sub/mul/div with at least one Gauss-point operand.

    Parameters
    ----------
    op : str
        One of "add", "sub", "mul", "div".
    left : object
        Left operand.
    right : object
        Right operand.
    out : object, optional
        Receives the result.

    Returns
    -------
    dssotife or oarrdssfe
        Result.
    """

    cdef object res

    if isinstance(left, _dssfe):

        res = _fe_binary(left, right, op, False)

    else:

        res = _fe_binary(right, left, op, True)

    # end if

    if res is NotImplemented:

        raise TypeError("unsupported operand types {} and {}".format(
            type(left).__name__, type(right).__name__))

    # end if

    return _fe_store(res, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def fezeros(shape, nip, nbases=0, order=0):
    """
    Create an oarrdssfe of zeros (pyoti.sparse.fezeros counterpart).

    Parameters
    ----------
    shape : int or tuple of int
        (nrows, ncols) at each point; an int or a 1-tuple n means (n, 1).
    nip : int
        Number of integration points.
    nbases : int
        Accepted for pyoti.sparse compatibility (a capacity hint there); unused.
    order : int
        Truncation order.

    Returns
    -------
    oarrdssfe
        Zero Gauss-point matrix.
    """

    if isinstance(shape, tuple) and len(shape) == 1:

        shape = (shape[0], 1)

    # end if

    return _fe_zeros(shape, (), order, nip)

# end function
# --------------------------------------------------------------------------------------------------------
