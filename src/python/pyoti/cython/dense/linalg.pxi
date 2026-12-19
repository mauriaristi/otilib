# LU factorization, solve, inv and det of dense matrices (SoA and AoS).
#
# Every native call goes through its status: a failed call frees the C result and raises through
# _status (info > 0, a singular real part, is numpy.linalg.LinAlgError). No global truncation order
# is read: none of these functions needs set_trunc_order.


# ********************************************************************************************************
def lu_factor(omat A, out=None):
    """
    Factor a square SoA matrix for repeated solves.

    Parameters
    ----------
    A : omat
        Square coefficient matrix.
    out : omat, optional
        Holder that receives a copy of the factored matrix (the real block holds the LAPACK LU
        factors).

    Returns
    -------
    _LU
        Owned opaque factorization.

    Raises
    ------
    ValueError
        If the matrix is not square.
    numpy.linalg.LinAlgError
        If the real part is singular.
    """

    cdef _LU factor = _LU()
    cdef oarr_t copy
    cdef omat target
    cdef int status

    if A.ndim != 2 or oarr_nrows(&A.arr) != oarr_ncols(&A.arr):

        raise ValueError("lu_factor: matrix must be square")

    # end if

    with nogil:

        status = oarr_lu_factor(&A.arr, &factor.factor)

    # end with

    _status("lu_factor", status)

    if out is not None:

        if isinstance(out, omat):

            target = _soa_out_target(<omat>out, A.shape)

            with nogil:

                status = oarr_assign_to(&factor.factor.A, &target.arr)

            # end with

            _status("lu_factor", status)

        else:

            oarr_init_empty(&copy)

            with nogil:

                status = oarr_copy_to(&factor.factor.A, &copy)

            # end with

            _soa_ok("lu_factor", status, &copy)
            _assign_out(out, omat.wrap(copy))

        # end if

    # end if

    return factor

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def lu_solve(_LU lu_and_piv, omat b, out=None):
    """
    Solve a system using a reusable SoA LU factorization.

    Parameters
    ----------
    lu_and_piv : _LU
        Factorization from lu_factor.
    b : omat
        Right-hand sides.
    out : omat, optional
        Holder for the solution.

    Returns
    -------
    omat
        Solution (``out`` itself when it is given).

    Raises
    ------
    ValueError
        If the right-hand side has a different number of rows.
    """

    cdef omat result
    cdef omat rhs = b[:, None] if b.ndim == 1 else b
    cdef omat x
    cdef int status

    if rhs.ndim != 2 or oarr_nrows(&lu_and_piv.factor.A) != oarr_shape(&rhs.arr, 0):

        raise ValueError("lu_solve: incompatible right-hand-side rows")

    # end if

    if out is not None and isinstance(out, omat) and b.ndim == 2:

        result = _soa_out_target(<omat>out, b.shape)

        with nogil:

            status = oarr_lu_solve(&lu_and_piv.factor, &rhs.arr, &result.arr, _dhl)

        # end with

        _status("lu_solve", status)
        return out

    # end if

    result = omat.__new__(omat)

    with nogil:

        status = oarr_lu_solve(&lu_and_piv.factor, &rhs.arr, &result.arr, _dhl)

    # end with

    _soa_ok("lu_solve", status, &result.arr)
    x = result

    if b.ndim == 1:

        _soa_relabel(x, b.shape)

    # end if

    return _finish(x, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def solve(K_in, b_in, out=None, solver='SuperLU', solver_args=None):
    """
    Solve a dense matrix system.

    Same call as ``pyoti.sparse.solve``. A ``csr_matrix`` goes to the sparse block solver
    (``_csr_solve``, dense/csr/base.pxi).

    Parameters
    ----------
    K_in : omat or arro or csr_matrix or omatfe
        Square coefficient matrix, or a stack (..., n, n) of them (``omat``).
    b_in : omat or arro or omatfe
        Right-hand side: one vector (n,), or columns (..., n, m) whose batch axes broadcast.
    out : omat or arro, optional
        Holder for the solution.
    solver : str
        Real sparse solver for a ``csr_matrix``: 'SuperLU', 'spilu', 'cholesky' or 'umfpack'.
    solver_args : dict, optional
        Keyword arguments of the sparse factorization (``csr_matrix`` only).

    Returns
    -------
    omat or arro
        Solution (``out`` itself when it is given).

    Raises
    ------
    TypeError
        If the operands are not two arrays of the same dense layout.
    ValueError
        If the right-hand side does not match the matrix.
    numpy.linalg.LinAlgError
        If the matrix is not square (a ValueError, as in NumPy) or its real part is singular.
    """

    cdef arro_t aos_result
    cdef arro aos_matrix, aos_rhs
    cdef int status

    # The common case first: two SoA arrays (shapes and out= handled in _soa_solve).
    if isinstance(K_in, omat) and isinstance(b_in, omat):

        return _soa_solve(K_in, b_in, out)

    # end if

    if isinstance(K_in, csr_matrix):

        return _csr_solve(K_in, b_in, out, solver, solver_args)

    # end if

    # Gauss-point systems: the batched solve over the points (7c).
    if isinstance(K_in, _dnfe) and isinstance(b_in, _dnfe):

        return _fe_solve(K_in, b_in, out)

    # end if

    if out is not None:

        return _finish(solve(K_in, b_in), out)

    # end if

    if isinstance(K_in, arro) and isinstance(b_in, arro):

        aos_matrix = K_in
        aos_rhs = b_in

        # Stacks go through the SoA path (as inv; AoS linear algebra is computed in SoA anyway).
        if arro_ndim(&aos_matrix.arr) > 2 or arro_ndim(&aos_rhs.arr) > 2:

            return _to_aos(_soa_solve(_to_soa(K_in), _to_soa(b_in)))

        # end if

        # The checks and exceptions of the SoA path (_soa_solve): LinAlgError for a matrix that is
        # not 2-D and square, ValueError for the right-hand side.
        _square_check("solve", arro_ndim(&aos_matrix.arr), arro_nrows(&aos_matrix.arr),
                      arro_ncols(&aos_matrix.arr))

        if arro_ndim(&aos_rhs.arr) == 0:

            raise ValueError(_ndmsg("solve_zero_d"))

        # end if

        if arro_nrows(&aos_rhs.arr) != arro_nrows(&aos_matrix.arr):

            raise ValueError(_ndmsg("not_aligned", tuple(K_in.shape), tuple(b_in.shape),
                                    arro_nrows(&aos_matrix.arr), 1, arro_nrows(&aos_rhs.arr), 0))

        # end if

        aos_result = arro_init()

        with nogil:

            status = arro_solve_to(&aos_matrix.arr, &aos_rhs.arr, &aos_result, _dhl)

        # end with

        _aos_ok("solve", status, &aos_result)
        return arro.wrap(aos_result)

    # end if

    if not isinstance(K_in, omat) or not isinstance(b_in, omat):

        raise TypeError("solve expects two arrays of the same dense layout")

    # end if

    # NumPy 2's linalg.solve rule: 1-D b is one vector; batch axes broadcast (contracts 11.3).
    return _soa_solve(K_in, b_in, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _square_check(str operation, int32_t ndim, int64_t nrows, int64_t ncols) except -1:
    """
    The shape checks of inv / det, with NumPy's exception (numpy.linalg.LinAlgError, a ValueError).

    Parameters
    ----------
    operation : str
        Name of the operation (not in the message: NumPy's texts carry none).
    ndim : int
        Number of dimensions of the array.
    nrows, ncols : int
        Extents of the matrix.

    Raises
    ------
    numpy.linalg.LinAlgError
        An array of fewer than two dimensions (NumPy's text, W4 fix round 2) or a non-square matrix.
    """

    # NumPy's texts, the same in every algebra (agreed with py-ss and py, W4 fix round 2).
    if ndim < 2:

        raise np.linalg.LinAlgError("{}-dimensional array given. Array must be at least "
                                    "two-dimensional".format(ndim))

    # end if

    if nrows != ncols:

        raise np.linalg.LinAlgError("Last 2 dimensions of the array must be square")

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def inv(arr, out=None):
    """
    Invert a nonsingular dense square matrix.

    Parameters
    ----------
    arr : omat or arro
        Square coefficient matrix, or a stack (..., n, n) (each matrix inverted; 7c).
    out : omat or arro, optional
        Holder for the inverse.

    Returns
    -------
    omat or arro
        Inverse matrix (``out`` itself when it is given).

    Raises
    ------
    TypeError
        If ``arr`` is not a dense array.
    numpy.linalg.LinAlgError
        If ``arr`` has fewer than two dimensions, the matrix is not square (both a ValueError, as
        in NumPy) or the real part is singular.
    """

    if isinstance(arr, _dnfe):

        return _fe_inv(arr, out)

    # end if

    cdef omat result
    cdef arro_t aos_result
    cdef omat soa_matrix
    cdef arro aos_matrix
    cdef int32_t nd
    cdef int status

    if isinstance(arr, arro):

        aos_matrix = arr

        # A stack goes through the SoA path (AoS linear algebra is computed in SoA anyway).
        if arro_ndim(&aos_matrix.arr) > 2:

            return _finish(_to_aos(inv(_to_soa(arr))), out)

        # end if

        aos_result = arro_init()

        _square_check("inv", arro_ndim(&aos_matrix.arr), arro_nrows(&aos_matrix.arr),
                      arro_ncols(&aos_matrix.arr))

        with nogil:

            status = arro_inv_to(&aos_matrix.arr, &aos_result, _dhl)

        # end with

        _aos_ok("inv", status, &aos_result)
        return _finish(arro.wrap(aos_result), out)

    # end if

    if not isinstance(arr, omat):

        raise TypeError("inv expects a dense array")

    # end if

    soa_matrix = arr
    nd = oarr_ndim(&soa_matrix.arr)

    # A stack (..., n, n) is inverted matrix by matrix in C (7c).
    _square_check("inv", nd, oarr_shape(&soa_matrix.arr, nd - 2) if nd >= 2 else 0,
                  oarr_shape(&soa_matrix.arr, nd - 1) if nd >= 2 else 0)

    if out is not None and isinstance(out, omat):

        result = _soa_out_target(<omat>out, soa_matrix.shape)

        with nogil:

            status = oarr_inv_to(&soa_matrix.arr, &result.arr, _dhl)

        # end with

        _status("inv", status)
        return out

    # end if

    result = omat.__new__(omat)

    with nogil:

        status = oarr_inv_to(&soa_matrix.arr, &result.arr, _dhl)

    # end with

    _soa_ok("inv", status, &result.arr)
    return _finish(result, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int32_t _det_mode(object singular) except -1:
    """
    The C mode of ``det``'s ``singular=`` switch.

    Parameters
    ----------
    singular : str
        ``'error'`` (default) or ``'exact'``.

    Returns
    -------
    int
        OARR_DET_ERROR or OARR_DET_EXACT.

    Raises
    ------
    ValueError
        Any other value.
    """

    if singular == "error":

        return OARR_DET_ERROR

    # end if

    if singular == "exact":

        return OARR_DET_EXACT

    # end if

    raise ValueError("det: singular must be 'error' or 'exact', not {!r}".format(singular))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def det(arr, out=None, singular="error"):
    """
    Compute the dense determinant of a square matrix or of every matrix of a stack.

    A determinant is a polynomial in the entries (PLAN-ndarray.md "det semantics"): for n <= 3 it is
    computed by division-free closed forms, so it is defined when the real part is singular
    (``det(diag(e1, 1)) == e1``). For n >= 4, ``singular='error'`` (the default) factors the real part
    (LU) and raises ``LinAlgError`` when it is exactly singular; a real part singular only up to rounding
    is not detected (the result inherits its conditioning). ``singular='exact'`` runs Bird's
    division-free algorithm at every n, whatever the real part.

    Parameters
    ----------
    arr : omat or arro
        Square matrix, or a stack (..., n, n).
    out : otinum or omat, optional
        Holder for the determinant.
    singular : str
        ``'error'`` (default) or ``'exact'``.

    Returns
    -------
    otinum or omat
        Determinant (an ``omat`` of shape (...) for a stack; ``out`` itself when it is given).

    Raises
    ------
    TypeError
        If ``arr`` is not a dense array.
    ValueError
        If ``singular`` is neither ``'error'`` nor ``'exact'``.
    numpy.linalg.LinAlgError
        If ``arr`` has fewer than two dimensions, the matrices are not square (both a ValueError, as
        in NumPy) or, for n >= 4 with ``singular='error'``, a real part is singular.
    """

    cdef int32_t mode = _det_mode(singular)

    if isinstance(arr, _dnfe):

        return _fe_det(arr, out, singular)

    # end if

    cdef otinum_t result = oti_init()
    cdef omat soa_matrix, stacked
    cdef arro aos_matrix
    cdef int32_t nd
    cdef int status

    if isinstance(arr, arro):

        aos_matrix = arr
        nd = arro_ndim(&aos_matrix.arr)

        # Stacks and the exact mode go through the SoA path (the same values: AoS linear algebra is
        # computed in SoA).
        if nd > 2 or mode != OARR_DET_ERROR:

            return det(_to_soa(arr), out, singular)

        # end if

        _square_check("det", nd, arro_nrows(&aos_matrix.arr), arro_ncols(&aos_matrix.arr))

        with nogil:

            status = arro_det_to(&aos_matrix.arr, &result, _dhl)

        # end with

    elif isinstance(arr, omat):

        soa_matrix = arr
        nd = oarr_ndim(&soa_matrix.arr)

        _square_check("det", nd, oarr_shape(&soa_matrix.arr, nd - 2) if nd >= 2 else 0,
                      oarr_shape(&soa_matrix.arr, nd - 1) if nd >= 2 else 0)

        # A stack (..., n, n): an omat of the batch shape, computed in C (7c).
        if nd > 2:

            if out is not None and isinstance(out, omat):

                stacked = _soa_out_target(<omat>out, soa_matrix.shape[:-2])

                with nogil:

                    status = oarr_det_nd_to(&soa_matrix.arr, mode, &stacked.arr, _dhl)

                # end with

                _status("det", status)
                return out

            # end if

            stacked = omat.__new__(omat)

            with nogil:

                status = oarr_det_nd_to(&soa_matrix.arr, mode, &stacked.arr, _dhl)

            # end with

            _soa_ok("det", status, &stacked.arr)
            return _finish(stacked, out)

        # end if

        with nogil:

            status = oarr_det_ex_to(&soa_matrix.arr, mode, &result, _dhl)

        # end with

    else:

        raise TypeError("det expects a dense array")

    # end if

    if status != DN_OK:

        oti_free(&result)
        _status("det", status)

    # end if

    return _finish(otinum.wrap(result), out)

# end function
# --------------------------------------------------------------------------------------------------------
