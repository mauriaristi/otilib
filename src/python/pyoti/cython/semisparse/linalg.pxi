# LU factorization, solve, inv and det (Phase 8 / 7c: n-D stacks, 1-D b, det singular=).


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
cdef int _square_check(str operation, int32_t ndim, int64_t nrows, int64_t ncols) except -1:
    """
    Shape checks of inv / det / solve, with NumPy's LinAlgError texts.
    """

    if ndim < 2:

        raise np.linalg.LinAlgError(_ndmsg("linalg_zero_d", ndim))

    # end if

    if nrows != ncols:

        raise np.linalg.LinAlgError(_ndmsg("linalg_square"))

    # end if

    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int32_t _det_mode(object singular) except -1:
    """
    Translate det's ``singular=`` switch into OARR_DET_ERROR (0) / OARR_DET_EXACT (1).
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
def lu_factor(oarrss A, out=None):
    """
    Factor a square SoA matrix for repeated solves.
    """

    cdef _LU factor = _LU()
    cdef oarrss target
    cdef oarrss_t copied
    cdef int status

    if oarrss_ndim(&A.arr) != 2 or oarrss_nrows(&A.arr) != oarrss_ncols(&A.arr):

        raise ValueError("lu_factor: matrix must be square")

    # end if

    with nogil:

        status = oarrss_lu_factor(&A.arr, &factor.factor)

    # end with

    _status("lu_factor", status)

    if out is not None:

        if isinstance(out, oarrss):

            target = _soa_out_target(<oarrss>out, A.shape)

            with nogil:

                status = oarrss_assign_to(&factor.factor.A, &target.arr)

            # end with

            _status("lu_factor", status)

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
    """

    cdef oarrss_t result
    cdef oarrss rhs = b[:, None] if b.ndim == 1 else b
    cdef oarrss soa_out, x
    cdef int status

    if rhs.ndim != 2 or oarrss_nrows(&lu_and_piv.factor.A) != oarrss_shape(&rhs.arr, 0):

        raise ValueError("lu_solve: incompatible right-hand-side rows")

    # end if

    if b.ndim == 2 and _soa_direct_ok(out, b.shape, &lu_and_piv.factor.A, &rhs.arr):

        soa_out = <oarrss>out

        with nogil:

            status = oarrss_lu_solve(&lu_and_piv.factor, &rhs.arr, &soa_out.arr, _dhl)

        # end with

        _status("lu_solve", status)
        return out

    # end if

    oarrss_init_empty(&result)

    with nogil:

        status = oarrss_lu_solve(&lu_and_piv.factor, &rhs.arr, &result, _dhl)

    # end with

    _soa_ok("lu_solve", status, &result)
    x = oarrss.wrap(result)

    if b.ndim == 1:

        _soa_relabel(x, b.shape)

    # end if

    return _finish(x, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def solve(K_in, b_in, out=None, solver='SuperLU', solver_args=None):
    """
    Solve a semi-sparse matrix system (2-D or stacked n-D; 1-D b; csr_matrix; Gauss _ssfe).
    """

    cdef arrss_t aos_result
    cdef arrss aos_matrix, aos_rhs
    cdef int status

    if isinstance(K_in, oarrss) and isinstance(b_in, oarrss):

        return _soa_solve(K_in, b_in, out)

    # end if

    if isinstance(K_in, csr_matrix):

        return _csr_solve(K_in, b_in, out, solver, solver_args)

    # end if

    if isinstance(K_in, _ssfe) and isinstance(b_in, _ssfe):

        return _fe_solve(K_in, b_in, out)

    # end if

    if out is not None:

        return _finish(solve(K_in, b_in), out)

    # end if

    if isinstance(K_in, arrss) and isinstance(b_in, arrss):

        aos_matrix = K_in
        aos_rhs = b_in

        if arrss_ndim(&aos_matrix.arr) > 2 or arrss_ndim(&aos_rhs.arr) > 2:

            return _soa_solve(K_in.to_soa(), b_in.to_soa()).to_aos()

        # end if

        _square_check("solve", arrss_ndim(&aos_matrix.arr), arrss_nrows(&aos_matrix.arr),
                      arrss_ncols(&aos_matrix.arr))

        if arrss_ndim(&aos_rhs.arr) == 0:

            raise ValueError(_ndmsg("solve_zero_d"))

        # end if

        if arrss_nrows(&aos_rhs.arr) != arrss_nrows(&aos_matrix.arr):

            raise ValueError(_ndmsg("not_aligned", tuple(K_in.shape), tuple(b_in.shape),
                                    arrss_nrows(&aos_matrix.arr), 1,
                                    arrss_nrows(&aos_rhs.arr), 0))

        # end if

        arrss_init_empty(&aos_result)

        with nogil:

            status = arrss_solve_to(&aos_matrix.arr, &aos_rhs.arr, &aos_result, _dhl)

        # end with

        _aos_ok("solve", status, &aos_result)
        return arrss.wrap(aos_result)

    # end if

    raise TypeError("solve expects two arrays of the same semi-sparse layout")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def inv(arr, out=None):
    """
    Invert a nonsingular semi-sparse square matrix (2-D, stacked n-D, or Gauss _ssfe).
    """

    if isinstance(arr, _ssfe):

        return _fe_inv(arr, out)

    # end if

    cdef oarrss_t result
    cdef arrss_t aos_result
    cdef oarrss soa_matrix, soa_out
    cdef arrss aos_matrix
    cdef int32_t nd
    cdef int status

    if isinstance(arr, arrss):

        aos_matrix = arr
        nd = arrss_ndim(&aos_matrix.arr)

        if nd > 2:

            return _finish(inv(arr.to_soa()).to_aos(), out)

        # end if

        _square_check("inv", nd, arrss_nrows(&aos_matrix.arr), arrss_ncols(&aos_matrix.arr))
        arrss_init_empty(&aos_result)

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
    nd = oarrss_ndim(&soa_matrix.arr)
    _square_check("inv", nd, oarrss_shape(&soa_matrix.arr, nd - 2) if nd >= 2 else 0,
                  oarrss_shape(&soa_matrix.arr, nd - 1) if nd >= 2 else 0)

    if out is not None and _soa_direct_ok(out, soa_matrix.shape, &soa_matrix.arr, NULL):

        soa_out = <oarrss>out

        with nogil:

            status = oarrss_inv_to(&soa_matrix.arr, &soa_out.arr, _dhl)

        # end with

        _status("inv", status)
        return out

    # end if

    oarrss_init_empty(&result)

    with nogil:

        status = oarrss_inv_to(&soa_matrix.arr, &result, _dhl)

    # end with

    _soa_ok("inv", status, &result)
    return _finish(oarrss.wrap(result), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def det(arr, out=None, singular="error"):
    """
    Compute the semi-sparse determinant of a square matrix or stack of matrices.

    ``singular='error'`` (default): closed forms for n <= 3 with exact-zero pivot check, LU +
    slogdet for n >= 4 (raises ``LinAlgError`` on exact singularity). ``singular='exact'``:
    Bird's division-free algorithm at every n.
    """

    cdef int32_t mode = _det_mode(singular)

    if isinstance(arr, _ssfe):

        return _fe_det(arr, out, singular)

    # end if

    cdef ssotinum_t result = ssoti_init()
    cdef oarrss soa_matrix, stacked
    cdef oarrss_t nd_res
    cdef arrss aos_matrix
    cdef int32_t nd
    cdef int status

    if isinstance(arr, arrss):

        aos_matrix = arr
        nd = arrss_ndim(&aos_matrix.arr)

        if nd > 2 or mode != OARR_DET_ERROR:

            return det(arr.to_soa(), out, singular)

        # end if

        _square_check("det", nd, arrss_nrows(&aos_matrix.arr), arrss_ncols(&aos_matrix.arr))

        with nogil:

            status = arrss_det_to(&aos_matrix.arr, &result, _dhl)

        # end with

    elif isinstance(arr, oarrss):

        soa_matrix = arr
        nd = oarrss_ndim(&soa_matrix.arr)
        _square_check("det", nd, oarrss_shape(&soa_matrix.arr, nd - 2) if nd >= 2 else 0,
                      oarrss_shape(&soa_matrix.arr, nd - 1) if nd >= 2 else 0)

        if nd > 2:

            if out is not None and isinstance(out, oarrss):

                stacked = _soa_out_target(<oarrss>out, soa_matrix.shape[:-2])

                with nogil:

                    status = oarrss_det_nd_to(&soa_matrix.arr, mode, &stacked.arr, _dhl)

                # end with

                _status("det", status)
                return out

            # end if

            oarrss_init_empty(&nd_res)

            with nogil:

                status = oarrss_det_nd_to(&soa_matrix.arr, mode, &nd_res, _dhl)

            # end with

            _soa_ok("det", status, &nd_res)
            return _finish(oarrss.wrap(nd_res), out)

        # end if

        with nogil:

            status = oarrss_det_ex_to(&soa_matrix.arr, mode, &result, _dhl)

        # end with

    else:

        raise TypeError("det expects a semi-sparse array")

    # end if

    _ss_ok("det", status, &result)
    return _finish(ssotinum.wrap(result), out)

# end function
# --------------------------------------------------------------------------------------------------------
