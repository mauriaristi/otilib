# Gauss-point types otife / omatfe (C feoarr_t / feotinum_t, include/oti/dense/gauss/gauss.h).
# Owner: WP10 (dense-core). Template: src/python/pyoti/cython/semisparse/gauss/base.pxi.
#
# Names:
#   otife    dense scalar at nip integration points (sparse counterpart: sotife)
#   omatfe   dense SoA matrix at nip integration points (sparse counterpart: matsofe)
# Both hold one C feoarr_t: one nact and one truncation order shared by every point; the coefficients
# are an oarr_t of shape nip x (nrows * ncols), points fastest, so every elementwise operation is one
# batched SoA kernel.
#
# Hooks used by the creators (zeros/zero/one/e/number with nip > 0), by utils.pxi (_finish), by
# math.pxi and by the module functions (dot, dot_product, det, inv, transpose, sum, sub, mul, div):
# _fe_zeros, _fe_scalar, _fe_store, _fe_unary, _fe_binary, _fe_dot, _fe_dot_product, _fe_det, _fe_inv,
# _fe_transpose, _fe_arith.
#
# Views: _fe_view() wraps a view of the embedded array (oarr_view_matrix(): a temporary descriptor
# over the same buffer, borrowing its meta) in a non-owning omat (FLAGS bit 0 clear). A view is only
# ever an input of a C call, never its result.

import operator as _operator


# ********************************************************************************************************
cdef _dnfe _fe_new(bint array):
    """
    Create an empty Gauss-point object of the requested kind.

    Parameters
    ----------
    array : bool
        True for an omatfe, False for an otife.

    Returns
    -------
    _dnfe
        New object holding an empty feoarr_t.
    """

    if array:

        return omatfe.__new__(omatfe)

    # end if

    return otife.__new__(otife)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef _dnfe _fe_take(feoarr_t *value, bint array):
    """
    Move a native Gauss array into a new Python object.

    Parameters
    ----------
    value : feoarr_t *
        Owned native value; reset to an empty array on return.
    array : bool
        True for an omatfe, False for an otife.

    Returns
    -------
    _dnfe
        Object owning the buffers.
    """

    cdef _dnfe res = _fe_new(array)

    # A move of the fields an array reads (no 600-byte struct copies); res.fe was empty.
    fearr_move(value, &res.fe)

    return res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _fe_ok(str operation, int status, feoarr_t *result) except -1:
    """
    Check the status of a Gauss-point call and free the C result before raising on a failure.

    Parameters
    ----------
    operation : str
        Name of the operation.
    status : int
        Native status (``DN_OK``, a negative ``DN_ERR_*`` code or a positive LAPACK ``info``).
    result : feoarr_t *
        C result that was being written; released on a failure (may be NULL).
    """

    if status != DN_OK:

        if result != NULL:

            fearr_free(result)

        # end if

        _status(operation, status)

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef _dnfe _fe_shaped(feoarr_t *res, _dnfe like, bint array):
    """
    Label a result computed into res.arr with the shape of a Gauss value, and wrap it.

    Parameters
    ----------
    res : feoarr_t *
        Result whose embedded array is nip x (nrows * ncols) of ``like``.
    like : _dnfe
        Gauss value giving the shape.
    array : bool
        True for an omatfe result.

    Returns
    -------
    _dnfe
        Wrapped result.
    """

    _fe_ok("shape", fearr_set_shape(fearr_nrows(&like.fe), fearr_ncols(&like.fe), fearr_nip(&like.fe),
                                    res), res)

    return _fe_take(res, array)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef omat _fe_view(_dnfe value):
    """
    Return a non-owning omat view of the embedded nip x (nrows * ncols) array.

    Parameters
    ----------
    value : _dnfe
        Gauss-point object; it must outlive the view and not change while the view is used.

    Returns
    -------
    omat
        View (FLAGS bit 0 clear, so it never frees the buffers). Only ever an input.
    """

    cdef omat view = omat.__new__(omat)

    # A view descriptor (contracts 7.1; never a struct copy of the retained array).
    _status("view", oarr_view_matrix(&value.fe.arr, oarr_nrows(&value.fe.arr), oarr_ncols(&value.fe.arr),
                                     &view.arr))
    view.FLAGS = 0

    return view

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_plain(object value):
    """
    Convert sparse and AoS values to the dense scalar / SoA types used by the Gauss kernels.

    Parameters
    ----------
    value : object
        Operand.

    Returns
    -------
    object
        otinum for OTI scalars, omat for OTI matrices, the value itself otherwise.
    """

    if isinstance(value, sotinum):

        return otinum(value)

    elif isinstance(value, matso):

        return omat.from_sparse(value)

    elif isinstance(value, arro):

        return _to_soa(value)

    # end if

    return value

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_from_real_ndarray(np.ndarray arr):
    """
    Convert a real numeric numpy.ndarray for Gauss operations: ndim <= 2 becomes a plain omat
    (repeated across integration points), ndim == 3 becomes an omatfe with first axis nip.
    """

    if arr.ndim <= 2:

        return _soa_from_numpy(arr, 0)

    elif arr.ndim == 3:

        return array(arr, nip=arr.shape[0])

    # end if

    raise ValueError(_ndmsg("rank_limit", "pyoti.dense.omatfe", 3))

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
        True for an omatfe.
    """

    return isinstance(value, omatfe)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_binary(_dnfe left, object other, str op, bint reverse):
    """
    Evaluate a binary elementwise operation with a Gauss-point operand.

    Gauss scalars broadcast over Gauss arrays point by point; plain OTI scalars and reals apply to
    every entry at every point; a plain OTI matrix is the same matrix at every point.

    Parameters
    ----------
    left : _dnfe
        Gauss-point operand.
    other : object
        Other operand: real, otinum/sotinum, omat/matso/arro, otife or omatfe.
    op : str
        One of "add", "sub", "mul", "div".
    reverse : bool
        True when the Gauss operand is the right-hand one (other op left).

    Returns
    -------
    otife or omatfe
        Result, or NotImplemented for unsupported operands.
    """

    cdef feoarr_t res
    cdef feoarr_t tmp_a
    cdef feoarr_t tmp_b
    cdef feoarr_t *A = &left.fe
    cdef feoarr_t *B = NULL
    cdef coeff_t r
    cdef otinum o
    cdef omat plain
    cdef _dnfe g, out
    cdef bint array = _fe_is_array(left)
    cdef bint tmps = False
    cdef int op_id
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

    # The temporaries are set up only on the paths that use them (a plain matrix operand, a 1 x 1
    # broadcast; `res` for a scalar operand): the same-shape Gauss path builds none and computes into
    # its result object (W5 fix rounds 3-4).

    other = _fe_plain(other)

    if _is_real_ndarray(other):

        other = _fe_from_real_ndarray(<np.ndarray>other)

    # end if

    if isinstance(other, Real):

        r = other
        fearr_init_empty(&res)

        with nogil:

            if op_id == 0:

                status = oarr_sum_rO_to(r, &A.arr, &res.arr, _dhl)

            elif op_id == 1:

                if reverse:

                    status = oarr_sub_rO_to(r, &A.arr, &res.arr, _dhl)

                else:

                    status = oarr_sub_Or_to(&A.arr, r, &res.arr, _dhl)

                # end if

            elif op_id == 2:

                status = oarr_mul_rO_to(r, &A.arr, &res.arr, _dhl)

            else:

                if reverse:

                    status = oarr_div_rO_to(r, &A.arr, &res.arr, _dhl)

                else:

                    status = oarr_div_Or_to(&A.arr, r, &res.arr, _dhl)

                # end if

            # end if

        # end with

        _fe_ok(op, status, &res)

        return _fe_shaped(&res, left, array)

    elif isinstance(other, otinum):

        o = other
        fearr_init_empty(&res)

        with nogil:

            if op_id == 0:

                status = oarr_sum_oO_to(&o.num, &A.arr, &res.arr, _dhl)

            elif op_id == 1:

                if reverse:

                    status = oarr_sub_oO_to(&o.num, &A.arr, &res.arr, _dhl)

                else:

                    status = oarr_sub_Oo_to(&A.arr, &o.num, &res.arr, _dhl)

                # end if

            elif op_id == 2:

                status = oarr_mul_oO_to(&o.num, &A.arr, &res.arr, _dhl)

            else:

                if reverse:

                    status = oarr_div_oO_to(&o.num, &A.arr, &res.arr, _dhl)

                else:

                    status = oarr_div_Oo_to(&A.arr, &o.num, &res.arr, _dhl)

                # end if

            # end if

        # end with

        _fe_ok(op, status, &res)

        return _fe_shaped(&res, left, array)

    elif isinstance(other, _dnfe):

        g = other
        B = &g.fe
        array = array or _fe_is_array(g)

        if fearr_nip(B) != fearr_nip(A):

            raise ValueError("Gauss-point operands have different numbers of integration points")

        # end if

    elif isinstance(other, omat):

        plain = other
        fearr_init_empty(&tmp_a)
        fearr_init_empty(&tmp_b)
        tmps = True

        with nogil:

            status = fearr_from_oarr_to(&plain.arr, fearr_nip(A), &tmp_b)

        # end with

        _fe_ok(op, status, &tmp_b)
        B = &tmp_b
        array = True

    else:

        return NotImplemented

    # end if

    # Broadcast a 1 x 1 operand over the other's shape (into its own temporary).
    if fearr_nrows(A) != fearr_nrows(B) or fearr_ncols(A) != fearr_ncols(B):

        if not tmps:

            fearr_init_empty(&tmp_a)
            fearr_init_empty(&tmp_b)
            tmps = True

        # end if

        if fearr_nrows(A) == 1 and fearr_ncols(A) == 1:

            with nogil:

                status = fearr_bcast_to(A, fearr_nrows(B), fearr_ncols(B), &tmp_a)

            # end with

            A = &tmp_a

        elif fearr_nrows(B) == 1 and fearr_ncols(B) == 1:

            if B == &tmp_b:

                with nogil:

                    status = fearr_bcast_to(B, fearr_nrows(A), fearr_ncols(A), &tmp_a)

                # end with

                B = &tmp_a

            else:

                with nogil:

                    status = fearr_bcast_to(B, fearr_nrows(A), fearr_ncols(A), &tmp_b)

                # end with

                B = &tmp_b

            # end if

        else:

            # The message first: B may be one of the temporaries freed below.
            message = ("Gauss-point operands have incompatible shapes ({}, {}) and ({}, {})"
                       .format(fearr_nrows(A), fearr_ncols(A), fearr_nrows(B), fearr_ncols(B)))
            fearr_free(&tmp_a)
            fearr_free(&tmp_b)
            raise ValueError(message)

        # end if

        if status != DN_OK:

            fearr_free(&tmp_a)
            fearr_free(&tmp_b)
            _status(op, status)

        # end if

    # end if

    if reverse:

        A, B = B, A

    # end if

    # The result object first: the operation writes into it (no temporary, no move).
    out = _fe_new(array)

    with nogil:

        if op_id == 0:

            status = oarr_sum_OO_to(&A.arr, &B.arr, &out.fe.arr, _dhl)

        elif op_id == 1:

            status = oarr_sub_OO_to(&A.arr, &B.arr, &out.fe.arr, _dhl)

        elif op_id == 2:

            status = oarr_mul_OO_to(&A.arr, &B.arr, &out.fe.arr, _dhl)

        else:

            status = oarr_div_OO_to(&A.arr, &B.arr, &out.fe.arr, _dhl)

        # end if

        if status == DN_OK:

            status = fearr_set_shape(fearr_nrows(A), fearr_ncols(A), fearr_nip(A), &out.fe)

        # end if

    # end with

    if tmps:

        fearr_free(&tmp_a)
        fearr_free(&tmp_b)

    # end if

    _fe_ok(op, status, &out.fe)

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_unary(_dnfe value, str name):
    """
    Evaluate an elementary function at every entry and point through the SoA kernels.

    Parameters
    ----------
    value : _dnfe
        Argument.
    name : str
        Function name understood by math.pxi's _unary ("sin", "exp", ...).

    Returns
    -------
    otife or omatfe
        Result of the same kind and shape.
    """

    return _fe_adopt(value, _unary(_fe_view(value), name))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_adopt(_dnfe like, omat out):
    """
    Wrap an omat computed on a Gauss value's embedded array as a Gauss value of the same kind.

    Parameters
    ----------
    like : _dnfe
        Gauss value whose shape and kind the result takes.
    out : omat
        Owned result of an SoA operation on like's embedded nip x (nrows * ncols) array; its buffers
        move into the new object.

    Returns
    -------
    otife or omatfe
        Gauss-point result.
    """

    cdef feoarr_t res
    fearr_init_empty(&res)

    if not out.FLAGS & 1:

        raise ValueError("internal error: a view cannot be adopted")

    # end if

    res.arr = out.arr
    oarr_init_empty(&out.arr)

    return _fe_shaped(&res, like, _fe_is_array(like))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_store(object result, object out):
    """
    Move a result into a caller-provided output object (the out= argument of module functions).

    An ``omat`` holder follows ``_soa_store_out`` (contracts 7.3, 11.5, 11.6 G1.3: the result's shape,
    then in place when the holder is shared). A Gauss holder nobody shares takes the result whatever
    its previous shape (unchanged from 1.x); one with live views or exports (``G.real``,
    ``get_block``) is written in place, so the result must have its shape and points (else
    ``ValueError``) and fit its layout (else ``BufferError``).

    Parameters
    ----------
    result : object
        Freshly created result (otife, omatfe, otinum or omat).
    out : object
        None, or an object of a compatible type that receives the result.

    Returns
    -------
    object
        out when given, otherwise result.
    """

    cdef _dnfe gres, gout
    cdef otinum sres, sout
    cdef int status

    if out is None:

        return result

    # end if

    if isinstance(result, _dnfe) and isinstance(out, _dnfe):

        # An otife holder cannot take a matrix (nor an omatfe a scalar kind): the object would be
        # corrupt.
        if type(out) is not type(result):

            raise TypeError("out= has type {} but the result is {}".format(
                type(out).__name__, type(result).__name__))

        # end if

        gres = result
        gout = out

        if oarr_is_shared(&gout.fe.arr):

            # Its live exports keep seeing it: written in place, the same shape and points (shown as
            # (nip, *shape)), the layout fitting.
            if (fearr_nrows(&gout.fe) != fearr_nrows(&gres.fe)
                    or fearr_ncols(&gout.fe) != fearr_ncols(&gres.fe)
                    or fearr_nip(&gout.fe) != fearr_nip(&gres.fe)):

                raise ValueError(_ndmsg("out_shape", (fearr_nip(&gout.fe),) + tuple(out.shape),
                                        (fearr_nip(&gres.fe),) + tuple(result.shape)))

            # end if

            with nogil:

                status = oarr_assign_to(&gres.fe.arr, &gout.fe.arr)

            # end with

            _status("out", status)

        elif (fearr_nrows(&gout.fe) == fearr_nrows(&gres.fe)
              and fearr_ncols(&gout.fe) == fearr_ncols(&gres.fe)
              and fearr_nip(&gout.fe) == fearr_nip(&gres.fe)):

            # Matching unshared holder: write in place (preserves buffer pointer, cap and reservation).
            with nogil:

                status = oarr_assign_to(&gres.fe.arr, &gout.fe.arr)

            # end with

            _status("out", status)

        else:

            # Unshared 1.x holder of another shape/nip (test_dense_out_holder_of_the_other_kind).
            fearr_free(&gout.fe)
            gout.fe = gres.fe
            fearr_init_empty(&gres.fe)

        # end if

    elif isinstance(result, omat) and isinstance(out, omat):

        _soa_store_out(<omat>out, <omat>result)

    elif isinstance(result, otinum) and isinstance(out, otinum):

        sres = result
        sout = out

        if not sout.FLAGS & 1:

            raise ValueError("out is a view of another object and cannot receive a result")

        # end if

        oti_free(&sout.num)
        sout.num = sres.num
        sres.num = oti_init()

    elif isinstance(result, (otinum, omat, arro)) and isinstance(out, (otinum, omat, arro)):

        _assign_out(out, result)

    else:

        raise TypeError("out= has type {} but the result is {}".format(
            type(out).__name__, type(result).__name__))

    # end if

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _fe_block(_dnfe value, object direction):
    """
    Copy one direction block of the embedded array into a NumPy array shaped like the object.

    Parameters
    ----------
    value : _dnfe
        Gauss-point object.
    direction : object
        Direction in any pyoti.sparse format, or a rawdir; 0 or [] selects the real part.

    Returns
    -------
    numpy.ndarray
        Shape (nip,) for an otife, (nip, nrows, ncols) for an omatfe; zeros when a base of the
        direction is above nact or its order is above the truncation order.
    """

    cdef tuple pair = _direction(direction)
    cdef coeff_t *block = oarr_get_block(pair[0], pair[1], &value.fe.arr)
    cdef np.npy_intp dims[1]
    cdef np.ndarray flat
    cdef object shape

    if _fe_is_array(value):

        shape = (fearr_nip(&value.fe), fearr_nrows(&value.fe), fearr_ncols(&value.fe))

    else:

        shape = (fearr_nip(&value.fe),)

    # end if

    if block == NULL or oarr_size(&value.fe.arr) == 0:

        return np.zeros(shape)

    # end if

    dims[0] = oarr_size(&value.fe.arr)
    flat = np.PyArray_SimpleNewFromData(1, dims, np.NPY_DOUBLE, <void *>block)

    return flat.reshape(shape, order="F").copy()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Freelist on the base class (otife / omatfe add no fields; Cython ignores @cython.freelist on subtypes).
@cython.freelist(32)
cdef class _dnfe:
    """
    Common storage and operations of the dense Gauss-point types.

    The coefficients live in one feoarr_t: an nip x (nrows * ncols) SoA array whose entry
    (ip, i + j * nrows) is entry (i, j) of the matrix at integration point ip. Every point shares
    one nact (the value is dense over bases 1..nact) and one truncation order.
    """

    # Make NumPy defer to the reflected operators of this class instead of broadcasting over it.
    __array_ufunc__ = None

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize an empty native value.
        """

        fearr_init_empty(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Release the native buffers.
        """

        fearr_free(&self.fe)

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

        return fearr_nip(&self.fe)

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

        return oarr_trc_order(&self.fe.arr)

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

        return oarr_act_order(&self.fe.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def nbases(self):
        """
        Number of active bases shared by every point (the value is dense over bases 1..nact).

        Returns
        -------
        int
            nact.
        """

        return oarr_nact(&self.fe.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def nact(self):
        """
        Number of active bases: the value is dense over bases 1..nact.

        Returns
        -------
        int
            nact.
        """

        return oarr_nact(&self.fe.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def active_bases(self):
        """
        Active global bases, (1, ..., nact) (a tuple, as for omat; get_active_bases() gives a list).

        Returns
        -------
        tuple of int
            Active bases.
        """

        return tuple(range(1, oarr_nact(&self.fe.arr) + 1))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_active_bases(self):
        """
        Return the active global bases, [1, ..., nact].

        Returns
        -------
        list of int
            Active bases.
        """

        return list(range(1, oarr_nact(&self.fe.arr) + 1))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def copy(self):
        """
        Return an independent copy.

        Returns
        -------
        otife or omatfe
            Copy of the same kind.
        """

        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = fearr_copy_to(&self.fe, &res)

        # end with

        _fe_ok("copy", status, &res)

        return _fe_take(&res, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def real(self):
        """
        Real part at every point: a read-only NumPy view of the embedded array (contracts 11.8, 11.11);
        ``.copy()`` gives a writable copy.

        Returns
        -------
        numpy.ndarray
            Shape (nip,) for a scalar, (nip, nrows, ncols) for an array.
        """

        cdef object view = _arr_export(&self.fe.arr, 0, False)

        if not _fe_is_array(self):

            return view.reshape((fearr_nip(&self.fe),))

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

        cdef tuple pair = _direction(humdir)

        return _fe_block(self, humdir) * _deriv_factor(pair[0], pair[1])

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
        otife or omatfe
            Result of the same kind.
        """

        cdef feoarr_t res
        cdef ord_t p
        cdef int status
        fearr_init_empty(&res)

        _check_order(order)
        p = order

        with nogil:

            status = oarr_get_order_im_to(p, &self.fe.arr, &res.arr)

        # end with

        _fe_ok("get_order_im", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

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
        otife or omatfe
            Truncated copy.
        """

        cdef tuple pair = _direction(humdir)
        cdef imdir_t idx = pair[0]
        cdef ord_t d_ord = pair[1]
        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = oarr_truncate_im_to(idx, d_ord, &self.fe.arr, &res.arr)

        # end with

        _fe_ok("truncate", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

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
        otife or omatfe
            Truncated copy.
        """

        cdef feoarr_t res
        cdef ord_t p
        cdef int status
        fearr_init_empty(&res)

        _check_order(order)
        p = order

        with nogil:

            status = oarr_truncate_order_to(p, &self.fe.arr, &res.arr)

        # end with

        _fe_ok("truncate_order", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def compact(self):
        """
        Trim trailing all-zero bases (shared by every point); the value is unchanged.

        Returns
        -------
        otife or omatfe
            Compacted copy.
        """

        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = oarr_compact_to(&self.fe.arr, &res.arr)

        # end with

        _fe_ok("compact", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set(self, rhs):
        """
        Overwrite every entry at every point.

        Parameters
        ----------
        rhs : float or otinum or sotinum or otife or omat or matso or omatfe
            New value. Scalars (plain or Gauss) fill every entry; a plain matrix is repeated at every
            point; a Gauss array must have the same shape. nact and the order become the larger of
            self's and the value's.
        """

        cdef feoarr_t res
        fearr_init_empty(&res)
        cdef feoarr_t zero
        fearr_init_empty(&zero)
        cdef _dnfe g
        cdef omat plain
        cdef otinum o
        cdef uint64_t e, n_elem
        cdef coeff_t r_val
        cdef int status

        rhs = _fe_plain(rhs)

        if isinstance(rhs, _dnfe):

            g = rhs

            if fearr_nip(&g.fe) != fearr_nip(&self.fe):

                raise ValueError("Gauss-point operands have different numbers of integration points")

            # end if

            if (fearr_nrows(&g.fe) == fearr_nrows(&self.fe)
                    and fearr_ncols(&g.fe) == fearr_ncols(&self.fe)):

                with nogil:

                    status = fearr_copy_to(&g.fe, &res)

                # end with

                _fe_ok("set", status, &res)

            elif fearr_nrows(&g.fe) == 1 and fearr_ncols(&g.fe) == 1:

                with nogil:

                    status = fearr_bcast_to(&g.fe, fearr_nrows(&self.fe), fearr_ncols(&self.fe),
                                            &res)

                # end with

                _fe_ok("set", status, &res)

            else:

                raise ValueError("shape mismatch in set()")

            # end if

        elif isinstance(rhs, omat):

            plain = rhs

            if (oarr_nrows(&plain.arr) != fearr_nrows(&self.fe)
                    or oarr_ncols(&plain.arr) != fearr_ncols(&self.fe)):

                raise ValueError("shape mismatch in set()")

            # end if

            with nogil:

                status = fearr_from_oarr_to(&plain.arr, fearr_nip(&self.fe), &res)

            # end with

            _fe_ok("set", status, &res)

        elif isinstance(rhs, (otinum, Real)):

            with nogil:

                status = fearr_zeros_to(oarr_nact(&self.fe.arr), fearr_nrows(&self.fe),
                                        fearr_ncols(&self.fe), fearr_nip(&self.fe),
                                        oarr_trc_order(&self.fe.arr), &zero)

            # end with

            _fe_ok("set", status, &zero)

            if isinstance(rhs, otinum):

                o = rhs

                with nogil:

                    status = oarr_sum_oO_to(&o.num, &zero.arr, &res.arr, _dhl)

                    if status == DN_OK:

                        status = fearr_set_shape(fearr_nrows(&self.fe), fearr_ncols(&self.fe),
                                                 fearr_nip(&self.fe), &res)

                    # end if

                # end with

                fearr_free(&zero)
                _fe_ok("set", status, &res)

            else:

                r_val = rhs
                n_elem = oarr_size(&zero.arr)

                with nogil:

                    for e in range(n_elem):

                        oarr_data(&zero.arr)[e] = r_val

                    # end for

                # end with

                res = zero

            # end if

        else:

            raise TypeError("unsupported value type {}".format(type(rhs).__name__))

        # end if

        # Like pyoti.sparse, the value never lowers self's nact or truncation order.
        with nogil:

            status = fearr_grow(oarr_nact(&self.fe.arr), oarr_trc_order(&self.fe.arr), &res)

        # end with

        _fe_ok("set", status, &res)
        fearr_free(&self.fe)
        self.fe = res

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def gauss_integrate(self, w):
        """
        Integrate with the Gauss rule: sum over points of w_ip times the value at ip.

        Parameters
        ----------
        w : otife
            Weights (possibly OTI, e.g. w * detJ) at the same points.

        Returns
        -------
        otinum or omat
            Integral (a scalar for an otife, a matrix for an omatfe).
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
        otife or omatfe
            Same semantics as the scalar extract_im, per entry and point.
        """

        cdef tuple pair = _direction(humdir)
        cdef imdir_t idx = pair[0]
        cdef ord_t d_ord = pair[1]
        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = oarr_extract_im_to(idx, d_ord, &self.fe.arr, &res.arr)

        # end with

        _fe_ok("extract_im", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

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
        otife or omatfe
            Same semantics as the scalar extract_deriv, per entry and point.
        """

        cdef tuple pair = _direction(humdir)
        cdef imdir_t idx = pair[0]
        cdef ord_t d_ord = pair[1]
        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = oarr_extract_deriv_to(idx, d_ord, &self.fe.arr, &res.arr)

        # end with

        _fe_ok("extract_deriv", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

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

        return "{}< nip: {}, re:\n{}>".format(type(self).__name__, fearr_nip(&self.fe), repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def long_repr(self):
        """
        Long representation: shape, number of points, active bases, order and real part.

        Returns
        -------
        str
            Representation.
        """

        return "{}< shape: {}, nip: {}, bases: {}, order: {}, re:\n{}>".format(
            type(self).__name__, (fearr_nrows(&self.fe), fearr_ncols(&self.fe)), fearr_nip(&self.fe),
            self.get_active_bases(), oarr_trc_order(&self.fe.arr), repr(self.real))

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
        cdef str out = "{}< nip: {}, \n".format(type(self).__name__, fearr_nip(&self.fe))

        for ip in range(fearr_nip(&self.fe)):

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
        otife or omatfe
            Negated copy.
        """

        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = oarr_neg_to(&self.fe.arr, &res.arr, _dhl)

        # end with

        _fe_ok("neg", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __pos__(self):
        """
        Return a copy.

        Returns
        -------
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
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
        otife or omatfe
            Quotient.
        """

        return _fe_binary(self, other, "div", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iadd__(self, other):
        """
        Add and rebind, like pyoti.sparse: ``a += b`` is ``a = a + b``, so aliases of
        the old object are unchanged.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        otife or omatfe
            New object holding the result.
        """

        return _fe_binary(self, other, "add", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __isub__(self, other):
        """
        Subtract and rebind, like pyoti.sparse: ``a -= b`` is ``a = a - b``, so aliases of
        the old object are unchanged.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        otife or omatfe
            New object holding the result.
        """

        return _fe_binary(self, other, "sub", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __imul__(self, other):
        """
        Multiply and rebind, like pyoti.sparse: ``a *= b`` is ``a = a * b``, so aliases of
        the old object are unchanged.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        otife or omatfe
            New object holding the result.
        """

        return _fe_binary(self, other, "mul", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __itruediv__(self, other):
        """
        Divide and rebind, like pyoti.sparse: ``a /= b`` is ``a = a / b``, so aliases of
        the old object are unchanged.

        Parameters
        ----------
        other : object
            Real, OTI scalar or matrix, or Gauss value.

        Returns
        -------
        otife or omatfe
            New object holding the result.
        """

        return _fe_binary(self, other, "div", False)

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
        otife or omatfe
            Power.
        """

        cdef feoarr_t res
        cdef coeff_t exp_val
        cdef int status
        fearr_init_empty(&res)

        if modulo is not None or not isinstance(exponent, Real):

            return NotImplemented

        # end if

        exp_val = exponent

        with nogil:

            status = oarr_pow_to(&self.fe.arr, exp_val, &res.arr, _dhl)

        # end with

        _fe_ok("pow", status, &res)

        return _fe_shaped(&res, self, _fe_is_array(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef class otife(_dnfe):
    """
    Dense OTI scalar at nip integration points (counterpart of pyoti.sparse.sotife).
    """

    # ****************************************************************************************************
    def __init__(self, real=0.0, nip=1, order=0, nbases=0, bases=()):
        """
        Create a Gauss-point scalar holding the same value at every point.

        Same leading arguments as pyoti.sparse.sotife(real, nip, order, nbases).

        Parameters
        ----------
        real : float or otinum or sotinum
            Value at every point.
        nip : int
            Number of integration points.
        order : int
            Minimum truncation order.
        nbases : int
            Accepted for pyoti.sparse compatibility (a capacity hint there); unused.
        bases : iterable of int
            Labels whose largest sets the minimum nact (the value's own nact always applies).
        """

        cdef otife res = _fe_scalar(real, bases, order, nip)

        fearr_free(&self.fe)
        self.fe = res.fe
        fearr_init_empty(&res.fe)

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
        otife
            Dense copy.
        """

        cdef otife res = _fe_scalar(0.0, (), 0, value.nip)
        cdef uint64_t ip

        for ip in range(value.nip):

            res[ip] = otinum(value[ip])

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
        res = _sparse.zero(nip=fearr_nip(&self.fe))

        for ip in range(fearr_nip(&self.fe)):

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
        otinum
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
        otinum
            Independent copy of the value at ip.
        """

        cdef int64_t k = _fe_point(ip, fearr_nip(&self.fe))
        cdef oarr_t one
        oarr_init_empty(&one)
        cdef otinum_t num = oti_init()
        cdef int status = fearr_get_ip_to(k, &self.fe, &one)

        if status == DN_OK:

            status = oarr_get_item_to(0, 0, &one, &num)

        # end if

        oarr_free(&one)

        if status != DN_OK:

            oti_free(&num)
            _status("get_ip", status)

        # end if

        return otinum.wrap(num)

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
        value : float or otinum or sotinum
            New value (nact and the order of the whole Gauss scalar grow to the value's).
        """

        cdef int64_t k = _fe_point(ip, fearr_nip(&self.fe))
        cdef otinum o

        value = _fe_plain(value)

        if isinstance(value, otinum):

            o = value
            _status("setitem", fearr_set_ijk_o(&o.num, 0, 0, k, &self.fe))

        elif isinstance(value, Real):

            _status("setitem", fearr_set_ijk_r(value, 0, 0, k, &self.fe))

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

        return "otife(nip={}, nact={}, order={}, real={})".format(
            fearr_nip(&self.fe), oarr_nact(&self.fe.arr), oarr_trc_order(&self.fe.arr),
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

    cdef object index = _operator.index(ip)

    # Python integers first: a huge index is an IndexError, not an OverflowError.
    if index < 0:

        index += nip

    # end if

    if index < 0 or index >= nip:

        raise IndexError("integration point {} out of range for nip={}".format(ip, nip))

    # end if

    return <int64_t>index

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
    cdef object count

    if isinstance(key, slice):

        start, stop, step = key.indices(n)
        count = len(range(start, stop, step))

        # An empty range may start at -1 (a negative step clamped below 0): any start will do.
        return (start if count > 0 else 0, count, step, False)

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
cdef class omatfe(_dnfe):
    """
    Dense OTI matrix at nip integration points (counterpart of pyoti.sparse.matsofe).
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
            Labels whose largest sets nact.
        """

        cdef omatfe res = _fe_zeros(shape, bases, order, nip)

        fearr_free(&self.fe)
        self.fe = res.fe
        fearr_init_empty(&res.fe)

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
        omatfe
            Dense copy.
        """

        cdef omatfe res = _fe_zeros(value.shape, (), 0, value.nip)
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
        values : sequence of omat or matso or arro
            Matrices of equal shape.

        Returns
        -------
        omatfe
            Gauss-point matrix with nip = len(values).
        """

        cdef list mats = [_fe_plain(v) for v in values]
        cdef omatfe res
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
        cdef omat point

        res = _sparse.zeros((fearr_nrows(&self.fe), fearr_ncols(&self.fe)), nip=fearr_nip(&self.fe))

        for ip in range(fearr_nip(&self.fe)):

            point = self.get_ip(ip)

            for i in range(fearr_nrows(&self.fe)):

                for j in range(fearr_ncols(&self.fe)):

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

        return (fearr_nrows(&self.fe), fearr_ncols(&self.fe))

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

        return fearr_nrows(&self.fe)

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

        return fearr_ncols(&self.fe)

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

        return fearr_nrows(&self.fe) * fearr_ncols(&self.fe)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def T(self):
        """
        Transpose at every point.

        Returns
        -------
        omatfe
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
        omatfe
            Transposed copy.
        """

        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = fearr_transpose_to(&self.fe, &res)

        # end with

        _fe_ok("transpose", status, &res)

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
        omat
            Independent plain matrix.
        """

        cdef int64_t k = _fe_point(ip, fearr_nip(&self.fe))
        cdef omat res = omat.__new__(omat)
        cdef int status

        with nogil:

            status = fearr_get_ip_to(k, &self.fe, &res.arr)

        # end with

        _soa_ok("get_ip", status, &res.arr)

        return res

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
        value : omat or matso or arro
            Plain matrix of the same shape (nact and the order of the whole Gauss matrix grow to
            the value's).
        """

        cdef int64_t k = _fe_point(ip, fearr_nip(&self.fe))
        cdef omat plain

        value = _fe_plain(value)

        if not isinstance(value, omat):

            raise TypeError("set_ip expects a plain OTI matrix")

        # end if

        plain = value

        if (oarr_nrows(&plain.arr) != fearr_nrows(&self.fe)
                or oarr_ncols(&plain.arr) != fearr_ncols(&self.fe)):

            raise ValueError("shape mismatch in set_ip()")

        # end if

        cdef int status

        with nogil:

            status = fearr_set_ip(&plain.arr, k, &self.fe)

        # end with

        _status("set_ip", status)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set_ijk(self, rhs, i, j, k):
        """
        Overwrite entry (i, j) at integration point k.

        Parameters
        ----------
        rhs : float or otinum or sotinum
            New value.
        i : int
            Row.
        j : int
            Column.
        k : int
            Integration point.
        """

        cdef otinum o

        rhs = _fe_plain(rhs)
        i = _operator.index(i)
        j = _operator.index(j)
        k = _operator.index(k)

        if (i < 0 or j < 0 or k < 0 or i >= fearr_nrows(&self.fe) or j >= fearr_ncols(&self.fe)
                or k >= fearr_nip(&self.fe)):

            raise IndexError("set_ijk index ({}, {}, {}) out of range for shape {} at nip={}".format(
                i, j, k, (fearr_nrows(&self.fe), fearr_ncols(&self.fe)), fearr_nip(&self.fe)))

        # end if

        if isinstance(rhs, otinum):

            o = rhs
            _status("set_ijk", fearr_set_ijk_o(&o.num, i, j, k, &self.fe))

        elif isinstance(rhs, Real):

            _status("set_ijk", fearr_set_ijk_r(rhs, i, j, k, &self.fe))

        else:

            raise ValueError("Supported values are real scalars, otinum and sotinum.")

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
        out : otife, optional
            Receives the result.

        Returns
        -------
        otife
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
        otife or omatfe
            A Gauss scalar for two integer indices, otherwise a Gauss sub-matrix.
        """

        cdef tuple parsed = _fe_key(key, fearr_nrows(&self.fe), fearr_ncols(&self.fe))
        cdef tuple rows = parsed[0]
        cdef tuple cols = parsed[1]
        cdef uint64_t i0 = rows[0], ni = rows[1], j0 = cols[0], nj = cols[1]
        cdef int64_t istep = rows[2], jstep = cols[2]
        cdef feoarr_t res
        cdef int status
        fearr_init_empty(&res)

        with nogil:

            status = fearr_get_slice_to(&self.fe, i0, ni, istep, j0, nj, jstep, &res)

        # end with

        _fe_ok("getitem", status, &res)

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
            same at every point) or Gauss matrix of the block's shape. nact and the order of the
            Gauss matrix grow to the value's.
        """

        cdef tuple parsed = _fe_key(key, fearr_nrows(&self.fe), fearr_ncols(&self.fe))
        cdef tuple rows = parsed[0]
        cdef tuple cols = parsed[1]
        cdef uint64_t i0 = rows[0], ni = rows[1], j0 = cols[0], nj = cols[1]
        cdef int64_t istep = rows[2], jstep = cols[2]
        cdef feoarr_t tmp
        fearr_init_empty(&tmp)
        cdef _dnfe g
        cdef omat plain
        cdef int status

        value = _fe_plain(value)

        if isinstance(value, _dnfe):

            g = value

            if fearr_nip(&g.fe) != fearr_nip(&self.fe):

                raise ValueError("Gauss-point operands have different numbers of integration points")

            # end if

            if not ((fearr_nrows(&g.fe) == ni and fearr_ncols(&g.fe) == nj)
                    or (fearr_nrows(&g.fe) == 1 and fearr_ncols(&g.fe) == 1)):

                raise ValueError("shape mismatch in Gauss-array assignment")

            # end if

            # The C slice assignment must not alias its source: copy a self-assignment first.
            if g is self:

                with nogil:

                    status = fearr_copy_to(&g.fe, &tmp)

                # end with

                _fe_ok("setitem", status, &tmp)

                with nogil:

                    status = fearr_set_slice(&tmp, i0, ni, istep, j0, nj, jstep, &self.fe)
                    fearr_free(&tmp)

                # end with

                _status("setitem", status)

                return

            # end if

            with nogil:

                status = fearr_set_slice(&g.fe, i0, ni, istep, j0, nj, jstep, &self.fe)

            # end with

            _status("setitem", status)

        elif isinstance(value, omat):

            plain = value

            if oarr_nrows(&plain.arr) != ni or oarr_ncols(&plain.arr) != nj:

                raise ValueError("shape mismatch in Gauss-array assignment")

            # end if

            with nogil:

                status = fearr_from_oarr_to(&plain.arr, fearr_nip(&self.fe), &tmp)

            # end with

            _fe_ok("setitem", status, &tmp)

            with nogil:

                status = fearr_set_slice(&tmp, i0, ni, istep, j0, nj, jstep, &self.fe)
                fearr_free(&tmp)

            # end with

            _status("setitem", status)

        elif isinstance(value, (Real, otinum)):

            g = _fe_scalar(value, (), 0, fearr_nip(&self.fe))

            with nogil:

                status = fearr_set_slice(&g.fe, i0, ni, istep, j0, nj, jstep, &self.fe)

            # end with

            _status("setitem", status)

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
        other : omatfe or omat or matso
            Right operand.

        Returns
        -------
        omatfe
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
        other : omatfe or omat or matso
            Right operand.

        Returns
        -------
        omatfe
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
        other : omat or matso
            Left operand.

        Returns
        -------
        omatfe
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
        omatfe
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
        otife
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

        return "omatfe(shape={}, nip={}, nact={}, order={})\nreal =\n{}".format(
            self.shape, fearr_nip(&self.fe), oarr_nact(&self.fe.arr), oarr_trc_order(&self.fe.arr),
            repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _fe_check_nip(object nip) except -1:
    """
    Validate a number of integration points.

    Parameters
    ----------
    nip : int
        Number of integration points (> 0).
    """

    if not isinstance(nip, (int, np.integer)):

        raise TypeError("nip must be an integer")

    # end if

    if nip < 1:

        raise ValueError("nip must be positive")

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_zeros(shape, bases, order, nip, nbases=0):
    """
    Create an omatfe of zeros at nip integration points.

    Parameters
    ----------
    shape : int or tuple of int
        (nrows, ncols) at each point; an int n means (n, 1).
    bases : iterable of int
        Labels whose largest sets nact (may be empty).
    order : int
        Truncation order.
    nip : int
        Number of integration points (> 0).
    nbases : int
        Bases to reserve (contracts 11.7: the layout is dense over 1..nbases at least).

    Returns
    -------
    omatfe
        New Gauss-point array.
    """

    cdef bases_t nact = _reserved_nact(nbases, bases)
    cdef feoarr_t res
    cdef uint64_t nr, nc, nip_c
    cdef ord_t ord_c
    cdef int status
    fearr_init_empty(&res)

    if isinstance(shape, (int, np.integer)):

        shape = (shape, 1)

    # end if

    shape = tuple(shape)

    if len(shape) != 2 or any(not isinstance(x, (int, np.integer)) or x < 0 for x in shape):

        raise ValueError("shape must be (nonnegative rows, nonnegative columns)")

    # end if

    _check_order(order)
    _fe_check_nip(nip)
    nr = shape[0]
    nc = shape[1]
    nip_c = nip
    ord_c = order

    with nogil:

        status = fearr_zeros_to(nact, nr, nc, nip_c, ord_c, &res)

    # end with

    _fe_ok("zeros", status, &res)

    return _fe_take(&res, True)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_scalar(value, bases, order, nip):
    """
    Create an otife holding the same value at nip integration points.

    Parameters
    ----------
    value : float or otinum or sotinum
        Value at every point.
    bases : iterable of int
        Labels whose largest sets the minimum nact (may be empty).
    order : int
        Minimum truncation order.
    nip : int
        Number of integration points (> 0).

    Returns
    -------
    otife
        New Gauss-point scalar.
    """

    cdef bases_t nact = _nact_of(bases)
    cdef feoarr_t zero
    fearr_init_empty(&zero)
    cdef feoarr_t res
    fearr_init_empty(&res)
    cdef otinum o
    cdef uint64_t ip, nip_c
    cdef ord_t ord_c
    cdef coeff_t r_val
    cdef int status


    _check_order(order)
    _fe_check_nip(nip)
    value = _fe_plain(value)

    if not isinstance(value, (otinum, Real)):

        raise TypeError("expected a real or OTI scalar")

    # end if

    nip_c = nip
    ord_c = order

    with nogil:

        status = fearr_zeros_to(nact, 1, 1, nip_c, ord_c, &zero)

    # end with

    _fe_ok("zero", status, &zero)

    if isinstance(value, otinum):

        # zero + value at every point: nact and the order are the larger of both.
        o = value

        with nogil:

            status = oarr_sum_oO_to(&o.num, &zero.arr, &res.arr, _dhl)

            if status == DN_OK:

                status = fearr_set_shape(1, 1, nip_c, &res)

            # end if

        # end with

        fearr_free(&zero)
        _fe_ok("zero", status, &res)

    else:

        r_val = value

        with nogil:

            for ip in range(nip_c):

                oarr_data(&zero.arr)[ip] = r_val

            # end for

        # end with

        res = zero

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
    val : otife or omatfe or float or otinum or sotinum
        Integrand at the points; a constant (real or OTI scalar) is the same at every point.
    w : otife
        Weights at the same points (possibly OTI, e.g. w * detJ).
    out : otinum or omat, optional
        Receives the result.

    Returns
    -------
    otinum or omat
        Integral: a scalar for an otife or constant integrand (``val * sum(w)``, as pyoti.sparse
        does), a matrix for an omatfe.
    """

    cdef _dnfe v, g
    cdef omat res
    cdef otinum_t num = oti_init()
    cdef int status

    if isinstance(w, otife) and isinstance(val, (Real, otinum, sotinum)):

        # A constant integrand: val times the sum of the weights.
        return _fe_store(_fe_plain(val) * gauss_integrate(_fe_scalar(1.0, (), 0,
                                                                     fearr_nip(&(<otife>w).fe)), w),
                         out)

    # end if

    if not isinstance(val, _dnfe) or not isinstance(w, otife):

        raise TypeError("gauss_integrate expects a Gauss-point value and otife weights")

    # end if

    v = val
    g = w
    res = omat.__new__(omat)

    with nogil:

        status = fearr_integrate_to(&v.fe, &g.fe, &res.arr, _dhl)

    # end with

    _soa_ok("gauss_integrate", status, &res.arr)

    if _fe_is_array(v):

        return _fe_store(res, out)

    # end if

    status = oarr_get_item_to(0, 0, &res.arr, &num)
    oarr_free(&res.arr)

    if status != DN_OK:

        oti_free(&num)
        _status("gauss_integrate", status)

    # end if

    return _fe_store(otinum.wrap(num), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_dot(left, right, out=None):
    """
    Matrix product at every point with at least one Gauss-point operand.

    Parameters
    ----------
    left : omatfe or omat or matso or arro
        Left operand.
    right : omatfe or omat or matso or arro
        Right operand.
    out : omatfe, optional
        Receives the result.

    Returns
    -------
    omatfe
        Product.
    """

    cdef _dnfe a, b
    cdef omat p
    cdef feoarr_t res
    fearr_init_empty(&res)
    cdef int status


    left  = _fe_plain(left)
    right = _fe_plain(right)

    if _is_real_ndarray(left):

        left = _fe_from_real_ndarray(<np.ndarray>left)

    # end if

    if _is_real_ndarray(right):

        right = _fe_from_real_ndarray(<np.ndarray>right)

    # end if

    if isinstance(left, _dnfe) and isinstance(right, _dnfe):

        a = left
        b = right

        if fearr_nip(&a.fe) != fearr_nip(&b.fe):

            raise ValueError("Gauss-point operands have different numbers of integration points")

        # end if

        with nogil:

            status = fearr_matmul_FF_to(&a.fe, &b.fe, &res, _dhl)

        # end with

    elif isinstance(left, _dnfe) and isinstance(right, omat):

        a = left
        p = right

        with nogil:

            status = fearr_matmul_FO_to(&a.fe, &p.arr, &res, _dhl)

        # end with

    elif isinstance(left, omat) and isinstance(right, _dnfe):

        p = left
        b = right

        with nogil:

            status = fearr_matmul_OF_to(&p.arr, &b.fe, &res, _dhl)

        # end with

    else:

        raise TypeError("dot expects a Gauss-point matrix and an OTI matrix")

    # end if

    _fe_ok("dot", status, &res)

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
    out : otife, optional
        Receives the result.

    Returns
    -------
    otife
        Dot product at every point.
    """

    cdef _dnfe a, b
    cdef omat p
    cdef feoarr_t res
    fearr_init_empty(&res)
    cdef int status


    left  = _fe_plain(left)
    right = _fe_plain(right)

    if not (isinstance(left, (_dnfe, omat)) and isinstance(right, (_dnfe, omat))
            and (isinstance(left, _dnfe) or isinstance(right, _dnfe))):

        raise TypeError("dot_product expects a Gauss-point value and an OTI matrix")

    # end if

    # Entries pair row-major, as in pyoti.sparse. The kernels pair column-major, which is the same
    # for equal shapes and for vectors; otherwise pair the transposes (a vector's transpose has the
    # same entry order, so vectors are never transposed).
    if left.shape != right.shape:

        if left.shape[0] > 1 and left.shape[1] > 1:

            left = left.T

        # end if

        if right.shape[0] > 1 and right.shape[1] > 1:

            right = right.T

        # end if

    # end if

    if isinstance(left, _dnfe) and isinstance(right, _dnfe):

        a = left
        b = right

        if fearr_nip(&a.fe) != fearr_nip(&b.fe):

            raise ValueError("Gauss-point operands have different numbers of integration points")

        # end if

        with nogil:

            status = fearr_dot_product_FF_to(&a.fe, &b.fe, &res, _dhl)

        # end with

    elif isinstance(left, _dnfe) and isinstance(right, omat):

        a = left
        p = right

        with nogil:

            status = fearr_dot_product_FO_to(&a.fe, &p.arr, &res, _dhl)

        # end with

    elif isinstance(left, omat) and isinstance(right, _dnfe):

        p = left
        b = right

        with nogil:

            status = fearr_dot_product_FO_to(&b.fe, &p.arr, &res, _dhl)

        # end with

    else:

        raise TypeError("dot_product expects a Gauss-point value and an OTI matrix")

    # end if

    _fe_ok("dot_product", status, &res)

    return _fe_store(_fe_take(&res, False), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_det(value, out=None, singular="error"):
    """
    Determinant at every point.

    Parameters
    ----------
    value : omatfe
        Square Gauss-point matrix.
    out : otife, optional
        Receives the result.
    singular : str
        ``'error'`` or ``'exact'`` (``det``'s switch; n <= 3 uses the closed forms in both modes).

    Returns
    -------
    otife
        Determinant.
    """

    cdef _dnfe a = value
    cdef int32_t mode = _det_mode(singular)
    cdef feoarr_t res
    cdef int status
    fearr_init_empty(&res)

    with nogil:

        status = fearr_det_ex_to(&a.fe, mode, &res, _dhl)

    # end with

    _fe_ok("det", status, &res)

    return _fe_store(_fe_take(&res, False), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_solve(K, b, out=None):
    """
    Solve K X = B at every point (the batched solve over the points, 7c).

    Parameters
    ----------
    K : omatfe
        Square Gauss-point matrix.
    b : omatfe
        Right-hand sides at the same number of points.
    out : omatfe, optional
        Receives the result.

    Returns
    -------
    omatfe
        Solution.
    """

    cdef _dnfe k = K
    cdef _dnfe r = b
    cdef feoarr_t res
    cdef int status
    fearr_init_empty(&res)

    with nogil:

        status = fearr_solve_to(&k.fe, &r.fe, &res, _dhl)

    # end with

    _fe_ok("solve", status, &res)

    return _fe_store(_fe_take(&res, True), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_inv(value, out=None):
    """
    Inverse at every point.

    Parameters
    ----------
    value : omatfe or otife
        Square Gauss-point matrix (an otife is the 1 x 1 case).
    out : omatfe or otife, optional
        Receives the result (the operand's kind).

    Returns
    -------
    omatfe or otife
        Inverse, of the operand's kind.
    """

    cdef _dnfe a = value
    cdef feoarr_t res
    cdef int status
    fearr_init_empty(&res)

    with nogil:

        status = fearr_inv_to(&a.fe, &res, _dhl)

    # end with

    _fe_ok("inv", status, &res)

    # Same kind as the operand (the inverse of an otife is an otife), as _fe_transpose does.
    return _fe_store(_fe_take(&res, _fe_is_array(a)), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _fe_transpose(value, out=None):
    """
    Transpose at every point.

    Parameters
    ----------
    value : omatfe
        Gauss-point matrix.
    out : omatfe, optional
        Receives the result.

    Returns
    -------
    omatfe
        Transpose.
    """

    cdef _dnfe a = value
    cdef feoarr_t res
    cdef int status
    fearr_init_empty(&res)

    with nogil:

        status = fearr_transpose_to(&a.fe, &res)

    # end with

    _fe_ok("transpose", status, &res)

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
    otife or omatfe
        Result.
    """

    cdef object res

    if isinstance(left, _dnfe):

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
    Create an omatfe of zeros (pyoti.sparse.fezeros counterpart).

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
    omatfe
        Zero Gauss-point matrix.
    """

    if isinstance(shape, tuple) and len(shape) == 1:

        shape = (shape[0], 1)

    # end if

    return _fe_zeros(shape, (), order, nip)

# end function
# --------------------------------------------------------------------------------------------------------
