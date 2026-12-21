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

        oarrdss_init_empty(&self.factor.A)
        self.factor.p_ipiv = NULL

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Release the factorized matrix and pivot buffer.
        """

        oarrdss_lu_free(&self.factor)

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
def lu_factor(oarrdss A, out=None):
    """
    Factor a square SoA matrix for repeated solves.
    """

    cdef _LU factor = _LU()
    cdef oarrdss target
    cdef oarrdss_t copied
    cdef int status

    if oarrdss_ndim(&A.arr) != 2 or oarrdss_nrows(&A.arr) != oarrdss_ncols(&A.arr):

        raise ValueError("lu_factor: matrix must be square")

    # end if

    with nogil:

        status = oarrdss_lu_factor(&A.arr, &factor.factor)

    # end with

    _status("lu_factor", status)

    if out is not None:

        if isinstance(out, oarrdss):

            target = _soa_out_target(<oarrdss>out, A.shape)

            with nogil:

                status = oarrdss_assign_to(&factor.factor.A, &target.arr)

            # end with

            _status("lu_factor", status)

        else:

            oarrdss_init_empty(&copied)

            with nogil:

                status = oarrdss_copy_to(&factor.factor.A, &copied)

            # end with

            _soa_ok("lu_factor", status, &copied)
            _assign_out(out, oarrdss.wrap(copied))

        # end if

    # end if

    return factor

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def lu_solve(_LU lu_and_piv, oarrdss b, out=None):
    """
    Solve a system using a reusable SoA LU factorization.
    """

    cdef oarrdss_t result
    cdef oarrdss rhs = b[:, None] if b.ndim == 1 else b
    cdef oarrdss soa_out, x
    cdef int status

    if rhs.ndim != 2 or oarrdss_nrows(&lu_and_piv.factor.A) != oarrdss_shape(&rhs.arr, 0):

        raise ValueError("lu_solve: incompatible right-hand-side rows")

    # end if

    if b.ndim == 2 and _soa_direct_ok(out, b.shape, &lu_and_piv.factor.A, &rhs.arr):

        soa_out = <oarrdss>out

        with nogil:

            status = oarrdss_lu_solve(&lu_and_piv.factor, &rhs.arr, &soa_out.arr)

        # end with

        _status("lu_solve", status)
        return out

    # end if

    oarrdss_init_empty(&result)

    with nogil:

        status = oarrdss_lu_solve(&lu_and_piv.factor, &rhs.arr, &result)

    # end with

    _soa_ok("lu_solve", status, &result)
    x = oarrdss.wrap(result)

    if b.ndim == 1:

        _soa_relabel(x, b.shape)

    # end if

    return _finish(x, out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def solve(K_in, b_in, out=None, solver='SuperLU', solver_args=None):
    """
    Solve a diagonal matrix system (2-D or stacked n-D; 1-D b; csr_matrix; Gauss _dssfe).
    """

    cdef arrdss_t aos_result
    cdef arrdss aos_matrix, aos_rhs
    cdef int status

    if isinstance(K_in, oarrdss) and isinstance(b_in, oarrdss):

        return _soa_solve(K_in, b_in, out)

    # end if

    if isinstance(K_in, csr_matrix):

        return _csr_solve(K_in, b_in, out, solver, solver_args)

    # end if

    if isinstance(K_in, _dssfe) and isinstance(b_in, _dssfe):

        return _fe_solve(K_in, b_in, out)

    # end if

    if out is not None:

        return _finish(solve(K_in, b_in), out)

    # end if

    if isinstance(K_in, arrdss) and isinstance(b_in, arrdss):

        aos_matrix = K_in
        aos_rhs = b_in

        if arrdss_ndim(&aos_matrix.arr) > 2 or arrdss_ndim(&aos_rhs.arr) > 2:

            return _soa_solve(K_in.to_soa(), b_in.to_soa()).to_aos()

        # end if

        _square_check("solve", arrdss_ndim(&aos_matrix.arr), arrdss_nrows(&aos_matrix.arr),
                      arrdss_ncols(&aos_matrix.arr))

        if arrdss_ndim(&aos_rhs.arr) == 0:

            raise ValueError(_ndmsg("solve_zero_d"))

        # end if

        if arrdss_nrows(&aos_rhs.arr) != arrdss_nrows(&aos_matrix.arr):

            raise ValueError(_ndmsg("not_aligned", tuple(K_in.shape), tuple(b_in.shape),
                                    arrdss_nrows(&aos_matrix.arr), 1,
                                    arrdss_nrows(&aos_rhs.arr), 0))

        # end if

        arrdss_init_empty(&aos_result)

        with nogil:

            status = arrdss_solve_to(&aos_matrix.arr, &aos_rhs.arr, &aos_result)

        # end with

        _aos_ok("solve", status, &aos_result)
        return arrdss.wrap(aos_result)

    # end if

    raise TypeError("solve expects two arrays of the same diagonal layout")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def inv(arr, out=None):
    """
    Invert a nonsingular diagonal square matrix (2-D, stacked n-D, or Gauss _dssfe).
    """

    if isinstance(arr, _dssfe):

        return _fe_inv(arr, out)

    # end if

    cdef oarrdss_t result
    cdef arrdss_t aos_result
    cdef oarrdss soa_matrix, soa_out
    cdef arrdss aos_matrix
    cdef int32_t nd
    cdef int status

    if isinstance(arr, arrdss):

        aos_matrix = arr
        nd = arrdss_ndim(&aos_matrix.arr)

        if nd > 2:

            return _finish(inv(arr.to_soa()).to_aos(), out)

        # end if

        _square_check("inv", nd, arrdss_nrows(&aos_matrix.arr), arrdss_ncols(&aos_matrix.arr))
        arrdss_init_empty(&aos_result)

        with nogil:

            status = arrdss_inv_to(&aos_matrix.arr, &aos_result)

        # end with

        _aos_ok("inv", status, &aos_result)
        return _finish(arrdss.wrap(aos_result), out)

    # end if

    if not isinstance(arr, oarrdss):

        raise TypeError("inv expects a diagonal array")

    # end if

    soa_matrix = arr
    nd = oarrdss_ndim(&soa_matrix.arr)
    _square_check("inv", nd, oarrdss_shape(&soa_matrix.arr, nd - 2) if nd >= 2 else 0,
                  oarrdss_shape(&soa_matrix.arr, nd - 1) if nd >= 2 else 0)

    if out is not None and _soa_direct_ok(out, soa_matrix.shape, &soa_matrix.arr, NULL):

        soa_out = <oarrdss>out

        with nogil:

            status = oarrdss_inv_to(&soa_matrix.arr, &soa_out.arr)

        # end with

        _status("inv", status)
        return out

    # end if

    oarrdss_init_empty(&result)

    with nogil:

        status = oarrdss_inv_to(&soa_matrix.arr, &result)

    # end with

    _soa_ok("inv", status, &result)
    return _finish(oarrdss.wrap(result), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def det(arr, out=None, singular="error"):
    """
    Compute the diagonal determinant of a square matrix or stack of matrices.

    ``singular='error'`` (default): closed forms for n <= 3 with exact-zero pivot check, LU +
    slogdet for n >= 4 (raises ``LinAlgError`` on exact singularity). ``singular='exact'``:
    Bird's division-free algorithm at every n.
    """

    cdef int32_t mode = _det_mode(singular)

    if isinstance(arr, _dssfe):

        return _fe_det(arr, out, singular)

    # end if

    cdef dssotinum_t result = dssoti_init()
    cdef oarrdss soa_matrix, stacked
    cdef oarrdss_t nd_res
    cdef arrdss aos_matrix
    cdef int32_t nd
    cdef int status

    if isinstance(arr, arrdss):

        aos_matrix = arr
        nd = arrdss_ndim(&aos_matrix.arr)

        if nd > 2 or mode != OARR_DET_ERROR:

            return det(arr.to_soa(), out, singular)

        # end if

        _square_check("det", nd, arrdss_nrows(&aos_matrix.arr), arrdss_ncols(&aos_matrix.arr))

        with nogil:

            status = arrdss_det_to(&aos_matrix.arr, &result)

        # end with

    elif isinstance(arr, oarrdss):

        soa_matrix = arr
        nd = oarrdss_ndim(&soa_matrix.arr)
        _square_check("det", nd, oarrdss_shape(&soa_matrix.arr, nd - 2) if nd >= 2 else 0,
                      oarrdss_shape(&soa_matrix.arr, nd - 1) if nd >= 2 else 0)

        if nd > 2:

            if out is not None and isinstance(out, oarrdss):

                stacked = _soa_out_target(<oarrdss>out, soa_matrix.shape[:-2])

                with nogil:

                    status = oarrdss_det_nd_to(&soa_matrix.arr, mode, &stacked.arr)

                # end with

                _status("det", status)
                return out

            # end if

            oarrdss_init_empty(&nd_res)

            with nogil:

                status = oarrdss_det_nd_to(&soa_matrix.arr, mode, &nd_res)

            # end with

            _soa_ok("det", status, &nd_res)
            return _finish(oarrdss.wrap(nd_res), out)

        # end if

        with nogil:

            status = oarrdss_det_ex_to(&soa_matrix.arr, mode, &result)

        # end with

    else:

        raise TypeError("det expects a diagonal array")

    # end if

    _dss_ok("det", status, &result)
    return _finish(dssotinum.wrap(result), out)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int32_t _parse_uplo(object UPLO) except -1:
    """
    Map ``'L'``/``'l'`` to 1 (lower) and ``'U'``/``'u'`` to 0 (upper).
    """

    if UPLO == 'L' or UPLO == 'l':

        return 1

    elif UPLO == 'U' or UPLO == 'u':

        return 0

    # end if

    raise ValueError("UPLO must be 'L' or 'U', got {!r}".format(UPLO))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _parse_geigh_subset(object subset_by_index, object modes, int64_t n):
    """
    Validate and build a contiguous int64 mode-index array for ``geigh``.
    """

    cdef object lo, hi
    cdef np.ndarray arr

    if subset_by_index is not None and modes is not None:

        raise ValueError("geigh: specify at most one of subset_by_index or modes")

    # end if

    if subset_by_index is not None:

        pair = tuple(subset_by_index)

        if len(pair) != 2:

            raise ValueError("geigh: subset_by_index must be a 2-tuple (lo, hi)")

        # end if

        lo = int(pair[0])
        hi = int(pair[1])

        if lo < 0 or hi < lo or hi >= n:

            raise IndexError("geigh: subset_by_index ({}, {}) out of range for size {}".format(
                lo, hi, n))

        # end if

        arr = np.arange(lo, hi + 1, dtype=np.int64)
        return (arr, <int64_t>arr.shape[0])

    # end if

    if modes is not None:

        arr = np.ascontiguousarray(modes, dtype=np.int64).reshape(-1)

        if arr.shape[0] > 0:

            if np.any(arr < 0) or np.any(arr >= n):

                raise IndexError("geigh: mode index out of range for size {}".format(n))

            # end if

            if len(np.unique(arr)) != arr.shape[0]:

                raise ValueError("geigh: mode indices must be distinct")

            # end if

        # end if

        return (arr, <int64_t>arr.shape[0])

    # end if

    return (None, 0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def eigh(A, UPLO='L', eigvals_only=False, tol=-1.0):
    """
    Eigenvalues and eigenvectors of a real-symmetric diagonal OTI matrix (residual-based).
    """

    cdef int32_t lower = _parse_uplo(UPLO)
    cdef bint want_vals_only = bool(eigvals_only)
    cdef bint is_aos = isinstance(A, arrdss)
    cdef oarrdss a_soa, w, v
    cdef double c_tol = <double>tol
    cdef int status

    if isinstance(A, oarrdss):

        a_soa = A

    elif is_aos:

        a_soa = A.to_soa()

    else:

        raise TypeError("eigh expects a diagonal oarrdss or arrdss array")

    # end if

    w = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&w.arr)
    v = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&v.arr)

    with nogil:

        status = oarrdss_eigh_to(&a_soa.arr, lower, 1 if want_vals_only else 0, c_tol,
                                &w.arr, NULL if want_vals_only else &v.arr)

    # end with

    if status != OTI_OK:

        oarrdss_free(&w.arr)
        oarrdss_free(&v.arr)
        _status("eigh", status)

    # end if

    if is_aos:

        return w.to_aos() if want_vals_only else (w.to_aos(), v.to_aos())

    # end if

    return w if want_vals_only else (w, v)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def geigh(K, M, UPLO='L', subset_by_index=None, modes=None, eigvals_only=False, tol=-1.0):
    """
    Generalized symmetric-definite eigenproblem ``K V = M V diag(w)`` for diagonal OTI matrices
    using the bordered tangent formulation (2025_IJNME.pdf Eqs. 10-12).
    """

    cdef int32_t lower = _parse_uplo(UPLO)
    cdef bint want_vals_only = bool(eigvals_only)
    cdef bint is_aos = isinstance(K, arrdss) and isinstance(M, arrdss)
    cdef oarrdss k_soa, m_soa, w, v
    cdef tuple sub_info
    cdef np.ndarray sub_arr
    cdef const int64_t *p_sub = NULL
    cdef int64_t n_sub = 0
    cdef double c_tol = <double>tol
    cdef int status

    if isinstance(K, oarrdss) and isinstance(M, oarrdss):

        k_soa = K
        m_soa = M

    elif is_aos:

        k_soa = K.to_soa()
        m_soa = M.to_soa()

    else:

        raise TypeError("geigh expects two diagonal arrays of the same layout")

    # end if

    sub_info = _parse_geigh_subset(subset_by_index, modes,
                                   oarrdss_nrows(&k_soa.arr) if oarrdss_ndim(&k_soa.arr) == 2 else 0)

    if sub_info[0] is not None:

        sub_arr = sub_info[0]
        n_sub = sub_info[1]
        if n_sub > 0:
            p_sub = <const int64_t *>np.PyArray_DATA(sub_arr)

    # end if

    w = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&w.arr)
    v = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&v.arr)

    with nogil:

        status = oarrdss_geigh_to(&k_soa.arr, &m_soa.arr, lower, p_sub, n_sub,
                                 1 if want_vals_only else 0, c_tol,
                                 &w.arr, NULL if want_vals_only else &v.arr)

    # end with

    if status != OTI_OK:

        oarrdss_free(&w.arr)
        oarrdss_free(&v.arr)
        _status("geigh", status)

    # end if

    if is_aos:

        return w.to_aos() if want_vals_only else (w.to_aos(), v.to_aos())

    # end if

    return w if want_vals_only else (w, v)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def qr(A, tol=-1.0):
    """
    Reduced QR factorization of a full-rank diagonal OTI matrix (residual-based lifting).
    """

    cdef bint is_aos = isinstance(A, arrdss)
    cdef oarrdss a_soa, Q, R
    cdef double c_tol = <double>tol
    cdef int status

    if isinstance(A, oarrdss):

        a_soa = A

    elif is_aos:

        a_soa = A.to_soa()

    else:

        raise TypeError("qr expects a diagonal oarrdss or arrdss array")

    # end if

    Q = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&Q.arr)
    R = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&R.arr)

    with nogil:

        status = oarrdss_qr_to(&a_soa.arr, c_tol, &Q.arr, &R.arr)

    # end with

    if status != OTI_OK:

        oarrdss_free(&Q.arr)
        oarrdss_free(&R.arr)
        _status("qr", status)

    # end if

    if is_aos:

        return (Q.to_aos(), R.to_aos())

    # end if

    return (Q, R)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def lstsq(A, b, tol=-1.0):
    """
    Full-rank least-squares / minimum-norm solve for diagonal OTI matrices (residual-based).
    """

    cdef bint is_aos = isinstance(A, arrdss) and isinstance(b, arrdss)
    cdef oarrdss a_soa, b_soa, x
    cdef double c_tol = <double>tol
    cdef int status

    if isinstance(A, oarrdss) and isinstance(b, oarrdss):

        a_soa = A
        b_soa = b

    elif is_aos:

        a_soa = A.to_soa()
        b_soa = b.to_soa()

    else:

        raise TypeError("lstsq expects two diagonal arrays of the same layout")

    # end if

    x = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&x.arr)

    with nogil:

        status = oarrdss_lstsq_to(&a_soa.arr, &b_soa.arr, c_tol, &x.arr)

    # end with

    if status != OTI_OK:

        oarrdss_free(&x.arr)
        _status("lstsq", status)

    # end if

    return x.to_aos() if is_aos else x

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def svd(A, compute_uv=True, tol=-1.0):
    """
    Reduced singular value decomposition of a diagonal OTI matrix with distinct nonzero
    singular values (residual-based lifting).
    """

    cdef bint want_uv = bool(compute_uv)
    cdef bint is_aos = isinstance(A, arrdss)
    cdef oarrdss a_soa, U, s, Vt
    cdef double c_tol = <double>tol
    cdef int status

    if isinstance(A, oarrdss):

        a_soa = A

    elif is_aos:

        a_soa = A.to_soa()

    else:

        raise TypeError("svd expects a diagonal oarrdss or arrdss array")

    # end if

    U = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&U.arr)
    s = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&s.arr)
    Vt = oarrdss.__new__(oarrdss)
    oarrdss_init_empty(&Vt.arr)

    with nogil:

        status = oarrdss_svd_to(&a_soa.arr, 1 if want_uv else 0, c_tol,
                               &U.arr if want_uv else NULL, &s.arr,
                               &Vt.arr if want_uv else NULL)

    # end with

    if status != OTI_OK:

        oarrdss_free(&U.arr)
        oarrdss_free(&s.arr)
        oarrdss_free(&Vt.arr)
        _status("svd", status)

    # end if

    if is_aos:

        return (U.to_aos(), s.to_aos(), Vt.to_aos()) if want_uv else s.to_aos()

    # end if

    return (U, s, Vt) if want_uv else s

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def eigsh(K, M=None, k=6, sigma=None, which='LM', solver='SuperLU', solver_args=None,
          tol=-1.0, eigvals_only=False):
    """
    Sparse CSR generalized symmetric eigensolver using the bordered tangent formulation
    (2025_IJNME.pdf Eq. 12). Delegates to ``pyoti.residual.eigsh``.
    """

    from pyoti.residual import eigsh as _res_eigsh
    return _res_eigsh(K, M=M, k=k, sigma=sigma, which=which, solver=solver,
                      solver_args=solver_args, tol=tol, eigvals_only=eigvals_only)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def residual_solve(residual_fn, u0, tangent, order=None, nbases=None, bases=None, algebra=None,
                   solver='SuperLU', solver_args=None):
    """
    Generic order-by-order HYPAD residual-based solver (2025_IJNME.pdf Steps III-A-F).
    Delegates to ``pyoti.residual.residual_solve``.
    """

    import pyoti.diagonal.semisparse as _dg_mod
    from pyoti.residual import residual_solve as _res_solve

    if algebra is None and nbases is None:

        algebra = _dg_mod

    # end if

    return _res_solve(residual_fn, u0, tangent, order=order, nbases=nbases, bases=bases,
                      algebra=algebra, solver=solver, solver_args=solver_args)

# end function
# --------------------------------------------------------------------------------------------------------
