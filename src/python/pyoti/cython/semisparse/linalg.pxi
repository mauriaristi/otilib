# LU factorization, solve, inv and det.


# ********************************************************************************************************
cdef class _LU:
    """
    Opaque owned factorization of the real block of a SoA matrix.
    """

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize native factor storage before construction.
        """

        oarrss_init_empty(&self.factor.A)
        self.factor.p_ipiv = NULL

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Release the factorized matrix and pivot buffer.
        """

        oarrss_lu_free(&self.factor)

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def lu_factor(oarrss A, out=None):
    """
    Factor a square SoA matrix for repeated solves.

    Parameters
    ----------
    A : oarrss
        Square coefficient matrix.
    out : oarrss, optional
        Holder that receives a copy of the factored matrix (the real block holds the LAPACK LU factors).

    Returns
    -------
    _LU
        Owned opaque factorization.
    """

    cdef _LU factor = _LU()
    cdef int status
    cdef oarrss_t copied

    if oarrss_nrows(&A.arr) != oarrss_ncols(&A.arr):

        raise ValueError("lu_factor: matrix must be square")

    # end if

    with nogil:

        status = oarrss_lu_factor(&A.arr, &factor.factor)

    # end with

    _status("lu_factor", status)

    if out is not None:

        if isinstance(out, oarrss):

            oarrss_init_empty(&copied)

            with nogil:

                status = oarrss_copy_to(&factor.factor.A, &copied)

            # end with

            _soa_ok("lu_factor", status, &copied)
            _soa_store_out(<oarrss>out, oarrss.wrap(copied))

        else:

            oarrss_init_empty(&copied)

            with nogil:

                status = oarrss_copy_to(&factor.factor.A, &copied)

            # end with

            _soa_ok("lu_factor", status, &copied)
            _assign_out(out, oarrss.wrap(copied))

        # end if

    # end if

    return factor

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def lu_solve(_LU lu_and_piv, oarrss b, out=None):
    """
    Solve a system using a reusable SoA LU factorization.

    Parameters
    ----------
    lu_and_piv : _LU
        Factorization from lu_factor.
    b : oarrss
        Right-hand sides.
    out : oarrss, optional
        Holder for the solution.

    Returns
    -------
    oarrss
        Solution; ``out`` itself when it is given.
    """

    cdef oarrss_t result
    cdef oarrss soa_out
    cdef int status

    if oarrss_nrows(&lu_and_piv.factor.A) != oarrss_nrows(&b.arr):

        raise ValueError("lu_solve: incompatible right-hand-side rows")

    # end if

    if _soa_direct_ok(out, b.shape, &lu_and_piv.factor.A, &b.arr):

        soa_out = <oarrss>out

        with nogil:

            status = oarrss_lu_solve(&lu_and_piv.factor, &b.arr, &soa_out.arr, _dhl)

        # end with

        _status("lu_solve", status)
        return out

    # end if

    oarrss_init_empty(&result)

    with nogil:

        status = oarrss_lu_solve(&lu_and_piv.factor, &b.arr, &result, _dhl)

    # end with

    _soa_ok("lu_solve", status, &result)
    return _finish(_same_nd(oarrss.wrap(result), b), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def solve(K_in, b_in, out=None, solver='SuperLU', solver_args=None):
    """
    Solve a semi-sparse matrix system.

    Same call as ``pyoti.sparse.solve``. A ``csr_matrix`` goes to the sparse block solver
    (``_csr_solve``, semisparse/csr/base.pxi).

    Parameters
    ----------
    K_in : oarrss or arrss or csr_matrix
        Square coefficient matrix.
    b_in : oarrss or arrss
        Right-hand-side columns.
    out : oarrss or arrss, optional
        Holder for the solution.
    solver : str
        Real sparse solver for a ``csr_matrix``: 'SuperLU', 'spilu', 'cholesky' or 'umfpack'.
    solver_args : dict, optional
        Keyword arguments of the sparse factorization (``csr_matrix`` only).

    Returns
    -------
    oarrss or arrss
        Solution; ``out`` itself when it is given.
    """

    cdef oarrss_t result
    cdef arrss_t aos_result = arrss_init()
    cdef oarrss soa_matrix, soa_rhs, soa_out
    cdef arrss aos_matrix, aos_rhs
    cdef int status

    oarrss_init_empty(&result)

    if isinstance(K_in, csr_matrix):

        return _csr_solve(K_in, b_in, out, solver, solver_args)

    # end if

    if isinstance(b_in, (oarrss, arrss)) and _ndim_of(b_in) == 0:

        raise ValueError(_ndmsg("solve_zero_d"))

    # end if

    if isinstance(K_in, arrss) and isinstance(b_in, arrss):

        aos_matrix = K_in
        aos_rhs = b_in

        # NumPy's messages: a matrix with fewer than two dimensions, or one that is not square.
        _check_square(K_in)

        if aos_matrix.arr.nrows != aos_rhs.arr.nrows:

            raise ValueError(_ndmsg("not_aligned", K_in.shape, b_in.shape, aos_matrix.arr.ncols, 1,
                                    aos_rhs.arr.nrows, 0))

        # end if

        with nogil:

            status = arrss_solve_to(&aos_matrix.arr, &aos_rhs.arr, &aos_result, _dhl)

        # end with

        _aos_ok("solve", status, &aos_result)
        return _finish(_same_nd(arrss.wrap(aos_result), b_in), out)

    # end if

    if not isinstance(K_in, oarrss) or not isinstance(b_in, oarrss):

        raise TypeError("solve expects two arrays of the same semi-sparse layout")

    # end if

    soa_matrix = K_in
    soa_rhs = b_in

    # NumPy's messages: a matrix with fewer than two dimensions, or one that is not square.
    _check_square(K_in)

    if oarrss_nrows(&soa_matrix.arr) != oarrss_nrows(&soa_rhs.arr):

        raise ValueError(_ndmsg("not_aligned", K_in.shape, b_in.shape,
                                oarrss_ncols(&soa_matrix.arr), 1,
                                oarrss_nrows(&soa_rhs.arr), 0))

    # end if

    if _soa_direct_ok(out, b_in.shape, &soa_matrix.arr, &soa_rhs.arr):

        soa_out = <oarrss>out

        with nogil:

            status = oarrss_solve_to(&soa_matrix.arr, &soa_rhs.arr, &soa_out.arr, _dhl)

        # end with

        _status("solve", status)
        return out

    # end if

    with nogil:

        status = oarrss_solve_to(&soa_matrix.arr, &soa_rhs.arr, &result, _dhl)

    # end with

    _soa_ok("solve", status, &result)
    return _finish(_same_nd(oarrss.wrap(result), b_in), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def inv(arr, out=None):
    """
    Invert a nonsingular semi-sparse square matrix.

    Parameters
    ----------
    arr : oarrss or arrss
        Square coefficient matrix.
    out : oarrss or arrss, optional
        Holder for the inverse.

    Returns
    -------
    oarrss or arrss
        Inverse matrix; ``out`` itself when it is given.
    """

    if isinstance(arr, _ssfe):

        return _fe_inv(arr, out)

    # end if

    cdef oarrss_t result
    cdef arrss_t aos_result = arrss_init()
    cdef oarrss soa_matrix, soa_out
    cdef arrss aos_matrix
    cdef int status

    oarrss_init_empty(&result)

    if isinstance(arr, arrss):

        aos_matrix = arr

        _check_square(aos_matrix)

        with nogil:

            status = arrss_inv_to(&aos_matrix.arr, &aos_result, _dhl)

        # end with

        _aos_ok("inv", status, &aos_result)
        return _finish(arrss.wrap(aos_result), out)

    # end if

    if not isinstance(arr, oarrss):

        raise TypeError("inv expects a semi-sparse array")

    # end if

    soa_matrix = arr

    _check_square(soa_matrix)

    if _soa_direct_ok(out, soa_matrix.shape, &soa_matrix.arr, NULL):

        soa_out = <oarrss>out

        with nogil:

            status = oarrss_inv_to(&soa_matrix.arr, &soa_out.arr, _dhl)

        # end with

        _status("inv", status)
        return out

    # end if

    with nogil:

        status = oarrss_inv_to(&soa_matrix.arr, &result, _dhl)

    # end with

    _soa_ok("inv", status, &result)
    return _finish(oarrss.wrap(result), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def det(arr, out=None):
    """
    Compute the semi-sparse determinant of a square matrix.

    Parameters
    ----------
    arr : oarrss or arrss
        Square coefficient matrix.
    out : ssotinum, optional
        Holder for the determinant.

    Returns
    -------
    ssotinum
        Determinant; ``out`` itself when it is given.
    """

    if isinstance(arr, _ssfe):

        return _fe_det(arr, out)

    # end if

    cdef ssotinum_t result = ssoti_init()
    cdef oarrss soa_matrix
    cdef arrss aos_matrix
    cdef int status

    if isinstance(arr, arrss):

        aos_matrix = arr

        _check_square(aos_matrix)

        with nogil:

            status = arrss_det_to(&aos_matrix.arr, &result, _dhl)

        # end with

    elif isinstance(arr, oarrss):

        soa_matrix = arr

        _check_square(soa_matrix)

        with nogil:

            status = oarrss_det_to(&soa_matrix.arr, &result, _dhl)

        # end with

    else:

        raise TypeError("det expects a semi-sparse array")

    # end if

    _ss_ok("det", status, &result)
    return _finish(ssotinum.wrap(result), out)

# end function
# --------------------------------------------------------------------------------------------------------
