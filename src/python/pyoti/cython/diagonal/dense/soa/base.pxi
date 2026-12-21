# Diagonal structure-of-arrays matrix class (domat).


# ********************************************************************************************************
@cython.freelist(32)
cdef class domat:
    """
    Column-major structure-of-arrays diagonal OTI array of logical ndim 0, 1 or 2.

    Create with ``zeros``, ``array``, ``from_sparse`` or ``from_real``. Indexing follows NumPy on the
    logical shape (slices are copies until Phase 8). ``.real`` and ``get_block`` are read-only views;
    while one is alive, an operation that would relayout the array raises ``BufferError``.
    """

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize an empty owned C array.
        """

        oarrdss_init_empty(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Release the array's native buffers.
        """

        oarrdss_free(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @staticmethod
    cdef domat wrap(oarrd_t value):
        """
        Transfer ownership of a native SoA array.

        Parameters
        ----------
        value : oarrd_t
            Owned native array.

        Returns
        -------
        domat
            Wrapped array.
        """

        cdef domat result = domat.__new__(domat)
        result.arr = value
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def zeros(cls, shape, bases=(), order=0, layout="F", nbases=0):
        """
        Allocate a zero diagonal dense SoA array.

        Parameters
        ----------
        shape : int or tuple of int
            Shape (0 to 31 dimensions).
        bases : iterable of int
            Global basis labels (sets ``nact = max(bases)``).
        order : int
            Truncation order.
        layout : str
            ``'F'`` (default) or ``'C'``.
        nbases : int
            Minimum number of implicit active bases ``1..nbases``.

        Returns
        -------
        domat
            Zero array.
        """

        cdef bases_t stack_lbl[64]
        cdef bases_t nlbl = 0
        cdef int nlbl_i, i
        cdef list active
        cdef tuple dims = _shape_of(shape)
        cdef int32_t lay = _layout_of(layout)

        if order < 0 or order > _MAXORDER_OTI:

            raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

        # end if

        if nbases < 0 or nbases > 65535:

            raise ValueError("nbases must be between 0 and 65535")

        # end if

        nlbl_i = _bases_to_buf(bases, stack_lbl, 64)

        if nlbl_i >= 0:

            for i in range(nlbl_i):
                if stack_lbl[i] > nlbl:
                    nlbl = stack_lbl[i]

        else:

            active = _bases(bases)
            if active:
                nlbl = <bases_t>max(active)

        # end if

        if nbases > nlbl:

            nlbl = <bases_t>nbases

        # end if

        return _soa_zeros_nd(dims, NULL, nlbl, <ord_t>order, lay)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_diagonal_semisparse(cls, oarrdss value):
        """
        Convert a pyoti.diagonal.semisparse SoA array into a diagonal dense SoA array.
        """

        cdef oarrd_t res
        cdef int status

        oarrdss_init_empty(&res)

        with nogil:

            status = oarrd_from_oarrdss_to(&value.arr, &res)

        # end with

        _soa_ok("from_diagonal_semisparse", status, &res)
        return _nd(domat.wrap(res), len(value.shape))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_diagonal_semisparse(self):
        """
        Convert to a pyoti.diagonal.semisparse SoA array with the same coefficients.
        """

        cdef oarrdss_t res
        cdef int status

        oarrdss_init_empty(&res)

        with nogil:

            status = oarrd_to_oarrdss_to(&self.arr, &res)

        # end with

        if status != 0:

            oarrdss_free(&res)
            _status("to_diagonal_semisparse", status)

        # end if

        return _nd(oarrdss.wrap(res), len(self.shape))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_sparse(cls, matso value):
        """
        Convert a sparse OTI matrix into the shared-set SoA layout.

        Parameters
        ----------
        value : matso
            Sparse matrix.

        Returns
        -------
        domat
            Diagonal array.
        """

        return _nd(domat.wrap(oarrd_from_arrso(&value.arr)), len(value.shape))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_semisparse(cls, oarrss value):
        """
        Convert a semisparse OTI array into a diagonal SoA array (keeping pure directions).
        """

        cdef oarrd_t res
        cdef int status

        oarrdss_init_empty(&res)

        with nogil:

            status = oarrd_from_oarrss_to(&value.arr, &res)

        # end with

        _soa_ok("from_semisparse", status, &res)
        return _nd(domat.wrap(res), len(value.shape))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_dense(cls, omat value):
        """
        Convert a dense OTI array into a diagonal SoA array (keeping pure directions).
        """

        cdef oarrd_t res
        cdef int status

        oarrdss_init_empty(&res)

        with nogil:

            status = oarrd_from_oarr_to(&value.arr, &res)

        # end with

        _soa_ok("from_dense", status, &res)
        return _nd(domat.wrap(res), len(value.shape))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_semisparse(self):
        """
        Convert to a pyoti.semisparse SoA array with the same coefficients.
        """

        cdef oarrss_t res
        cdef int status

        oarrss_init_empty(&res)

        with nogil:

            status = oarrdss_to_oarrss_to(&self.arr, &res)

        # end with

        if status != 0:

            oarrss_free(&res)
            _status("to_semisparse", status)

        # end if

        return oarrss.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_dense(self):
        """
        Convert to a pyoti.dense SoA array with the same coefficients.
        """

        cdef oarr_t res
        cdef int status

        oarr_init_empty(&res)

        with nogil:

            status = oarrdss_to_oarr_to(&self.arr, &res)

        # end with

        if status != 0:

            oarr_free(&res)
            _status("to_dense", status)

        # end if

        return omat.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_real(cls, value, order=0, layout="F"):
        """
        Copy a real NumPy array of any shape (0 to 31 dims) into a SoA array.

        Parameters
        ----------
        value : array_like
            Real array.
        order : int
            Truncation order.
        layout : str
            ``'F'`` (default) or ``'C'``.

        Returns
        -------
        domat
            Real-valued diagonal array.
        """

        if order < 0 or order > _MAXORDER_OTI:

            raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

        # end if

        return _soa_from_numpy(value, <ord_t>order, _layout_of(layout))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_sparse(self):
        """
        Convert the SoA array (ndim <= 2) into a sparse OTI matrix.
        """

        cdef arrso_t result

        if oarrdss_ndim(&self.arr) > 2:

            raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))

        # end if

        with nogil:

            result = oarrdss_to_arrso(&self.arr, _dhl)

        # end with

        return _sparse_like(matso.create(&result), oarrdss_ndim(&self.arr))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_aos(self):
        """
        Convert the shared-set SoA matrix to an AoS matrix.

        Returns
        -------
        arrdo
            Owned AoS array.
        """

        cdef arrdo_t result = arrdo_init()
        cdef int status

        with nogil:

            status = arrdo_from_oarrd(&self.arr, &result)

        # end with

        _aos_ok("to_aos", status, &result)
        return arrdo.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def shape(self):
        """
        Return the shape tuple (read directly from the C descriptor).
        """

        cdef int32_t nd = oarrdss_ndim(&self.arr)

        if nd == 2:

            return (oarrdss_shape(&self.arr, 0), oarrdss_shape(&self.arr, 1))

        elif nd == 1:

            return (oarrdss_shape(&self.arr, 0),)

        elif nd == 0:

            return ()

        # end if

        return tuple([oarrdss_shape(&self.arr, d) for d in range(nd)])

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def ndim(self):
        """
        Return the number of dimensions.
        """

        return oarrdss_ndim(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __len__(self):
        """
        Return the length of the first axis.
        """

        if oarrdss_ndim(&self.arr) == 0:

            raise TypeError(_ndmsg("zero_len"))

        # end if

        return oarrdss_shape(&self.arr, 0)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iter__(self):
        """
        Iterate over the first axis (views for ndim >= 2, scalars for ndim == 1).
        """

        if oarrdss_ndim(&self.arr) == 0:

            raise TypeError(_ndmsg("zero_iter"))

        # end if

        return _soa_iter(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def order(self):
        """
        Return the truncation order.

        Returns
        -------
        int
            Highest allocated order.
        """

        return oarrdss_trc_order(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def act_order(self):
        """
        Return the active order (highest order that may hold nonzero entries).
        """

        return oarrdss_act_order(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def add_bases(self, bases):
        """
        Add global basis labels to the active set in place (raises ``BufferError`` when shared).
        """

        cdef list active = _bases(sorted(set(bases)))
        cdef np.ndarray[np.uint16_t, ndim=1] labels
        cdef bases_t max_b = 0
        cdef int status

        if not active:

            return

        # end if

        max_b = <bases_t>max(active)

        with nogil:

            status = oarrd_add_bases(max_b, &self.arr)

        # end with

        _status("add_bases", status)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def active_bases(self):
        """
        Return the sorted active global basis labels.

        Returns
        -------
        tuple
            Shared basis labels.
        """

        return tuple(range(1, oarrdss_nbases(&self.arr) + 1))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def density(self):
        """
        Return the fraction of nonzero imaginary coefficient slots.

        Returns
        -------
        float
            Matrix density.
        """

        cdef double result

        with nogil:

            result = oarrdss_density(&self.arr)

        # end with

        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def memory_bytes(self):
        """
        Return the native SoA structure and buffer size.

        Returns
        -------
        int
            Allocated bytes.
        """

        return oarrdss_memory_size(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def T(self):
        """
        Return the transpose as a tracked view (axes reversed; 1-D/0-D unchanged).
        """

        cdef domat result = domat.__new__(domat)

        _soa_ok("transpose", oarrdss_view_transpose(&self.arr, 0, NULL, &result.arr), &result.arr)
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_block(self, humdir, writeable=False):
        """
        Return one direction block as a NumPy view tracked by nd_buffer_t (read-only by default).
        """

        cdef tuple pair = _direction(humdir)
        cdef int64_t block = _local_block_idx(&self.arr, pair[0], pair[1])

        if block < 0:

            raise KeyError("direction is not in the array's active set")

        # end if

        if writeable and pair[1] > 0:

            oarrdss_raise_act(&self.arr, oarrdss_trc_order(&self.arr))

        # end if

        return _soa_export(self, block, writeable)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # Make NumPy defer to the reflected operators of this class instead of broadcasting over it.
    __array_ufunc__ = None

    # ****************************************************************************************************
    @property
    def nrows(self):
        """
        Return the number of rows (deprecated in 2.0.0; raises AttributeError for ndim > 2).
        """

        return _deprecated_dim(self.shape, 0)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def ncols(self):
        """
        Return the number of columns (deprecated in 2.0.0; raises AttributeError for ndim > 2).
        """

        return _deprecated_dim(self.shape, 1)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def size(self):
        """
        Return the number of elements.

        Returns
        -------
        int
            Rows times columns.
        """

        return oarrdss_size(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def real(self):
        """
        Return the real parts as a read-only view (tracked like ``get_block(0)``).

        Returns
        -------
        numpy.ndarray
            Real coefficients, of the array's logical shape; ``.real.copy()`` is writable.
        """

        return _array_real(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def copy(self):
        """
        Copy the array.

        Returns
        -------
        domat
            Independent copy.
        """

        cdef oarrd_t copied
        cdef int status

        oarrdss_init_empty(&copied)

        with nogil:

            status = oarrdss_copy_to(&self.arr, &copied)

        # end with

        _soa_ok("copy", status, &copied)
        return domat.wrap(copied)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def reshape(self, *shape, order='C'):
        """
        Return a view when strides allow it, else a copy, with a new shape.
        """

        cdef object target = shape[0] if len(shape) == 1 and not isinstance(
            shape[0], (int, np.integer)) else shape

        return _soa_reshape(self, target, order)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def reserve(self, bases=None, order=None):
        """
        Grow the layout now (labels and truncation order) so later assignments never relayout (G4).

        Raises ``BufferError`` when a view or export is alive (``OTI_ERR_BUSY``).
        """

        cdef list active = _bases(sorted(set(bases))) if bases is not None else []
        cdef np.ndarray[np.uint16_t, ndim=1] labels = np.asarray(active, dtype=np.uint16)
        cdef ord_t top = oarrdss_trc_order(&self.arr)
        cdef bases_t *ptr = <bases_t *>labels.data if active else NULL
        cdef bases_t nlbl = <bases_t>len(active)
        cdef int status

        if order is not None:

            if order < 0 or order > _MAXORDER_OTI:

                raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

            # end if

            top = order if order > top else top

        # end if

        with nogil:

            status = oarrdss_grow_layout(&self.arr, ptr, nlbl, top)

        # end with

        _status("reserve", status)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_im(self, hum_dir):
        """
        Read the coefficient of one direction in every element.

        Parameters
        ----------
        hum_dir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir; 0 or [] selects the real part.

        Returns
        -------
        numpy.ndarray
            Coefficients, shape (nrows, ncols); zeros outside the active set.
        """

        return _array_get_im(self, hum_dir, False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_deriv(self, hum_dir):
        """
        Read the derivative along one direction in every element.

        Parameters
        ----------
        hum_dir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        numpy.ndarray
            Derivatives, shape (nrows, ncols); zeros outside the active set.
        """

        return _array_get_im(self, hum_dir, True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set_im(self, val, humdir):
        """
        Set the coefficient of one direction in every element, growing the active set.

        Parameters
        ----------
        val : float or array_like
            Real scalar, or matrix of shape (nrows, ncols).
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.
        """

        _array_set_im(self, val, humdir, False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set_deriv(self, val, humdir):
        """
        Set one direction in every element from derivative values, growing the active set.

        Parameters
        ----------
        val : float or array_like
            Real scalar, or matrix of shape (nrows, ncols), of derivatives.
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.
        """

        _array_set_im(self, val, humdir, True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set(self, rhs):
        """
        Overwrite every element with a real, an OTI scalar or an array of the same shape.

        Parameters
        ----------
        rhs : float or dotinum or sotinum or array
            New value; the truncation order rises to the value's when it is larger.
        """

        self[...] = rhs

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_active_bases(self):
        """
        List the active bases (the union over the elements for AoS arrays).

        Returns
        -------
        list of int
            Sorted basis labels.
        """

        return _array_active_bases(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def dot(lhs, rhs, out=None):
        """
        Multiply by another matrix; same as the module function ``dot``.

        Parameters
        ----------
        rhs : domat
            Right factor.
        out : domat, optional
            Holder for the product.

        Returns
        -------
        domat
            Product; ``out`` itself when it is given.
        """

        return dot(lhs, rhs, out)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def inv(arr, out=None):
        """
        Invert the matrix; same as the module function ``inv``.

        Parameters
        ----------
        out : domat, optional
            Holder for the inverse.

        Returns
        -------
        domat
            Inverse; ``out`` itself when it is given.
        """

        return inv(arr, out)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def transpose(arr, out=None):
        """
        Transpose the matrix; same as the module function ``transpose``.

        Parameters
        ----------
        out : domat, optional
            Holder for the transpose.

        Returns
        -------
        domat
            Transposed copy; ``out`` itself when it is given.
        """

        return transpose(arr, out)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rmatmul__(self, other):
        """
        Multiply a matrix of the other diagonal layout or a sparse matrix from the left.

        Parameters
        ----------
        other : domat or arrdo or matso
            Left factor.

        Returns
        -------
        domat or NotImplemented
            Matrix product when supported.
        """

        if isinstance(other, matso):

            other = domat.from_sparse(other)

        elif isinstance(other, (domat, arrdo)) and not isinstance(other, domat):

            other = other.to_soa()

        elif _is_real_ndarray(other):

            other = _soa_from_numpy(other, 0)

        else:

            return NotImplemented

        # end if

        return other @ self

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __getitem__(self, key):
        """
        Read an element or a block with NumPy's basic indexing on the logical shape (7b).

        An integer drops its axis (``A[i]`` of a matrix is 1-D), a slice keeps it, one ``...``
        expands, negative integers count from the end; one integer per axis gives an OTI scalar.
        ``None`` raises ``ValueError`` (at most 2 dimensions until Phase 8).

        Parameters
        ----------
        key : int or slice or Ellipsis or tuple
            Basic key.

        Returns
        -------
        dotinum or domat
            Element copy for one integer per axis, otherwise a new array holding the selection
            (a copy).
        """

        return _soa_getitem(self, key)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __setitem__(self, key, value):
        """
        Assign an element or a block with NumPy's rules (S1 broadcasting, S2 snapshot; 7b).

        The truncation order rises to the value's when it is larger (existing entries are
        zero-extended), and the active set grows to hold the value's bases, unless a ``.real`` or
        ``get_block`` view is alive: then a growth raises ``BufferError`` (G1).

        Parameters
        ----------
        key : int or slice or Ellipsis or tuple
            Basic key.
        value : float or dotinum or sotinum or array or numpy.ndarray
            Replacement, broadcast to the selection as NumPy does (an ``(n, 1)`` column does not fit
            an ``(n,)`` target).
        """

        _soa_setitem(self, key, value)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __str__(self):
        """
        Format every element like ``pyoti.sparse``, with plain integers in the directions.

        Returns
        -------
        str
            One line per element.
        """

        return _array_text(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def short_repr(self):
        """
        Give a compact description with the real part.

        Returns
        -------
        str
            Shape and real coefficients.
        """

        return "domat< shape: {}, re:\n{}>".format(self.shape, repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def long_repr(self):
        """
        Give a description with the shape, order, active bases and real part.

        Returns
        -------
        str
            Shape, truncation order, active bases and real coefficients.
        """

        return "domat< shape: {}, order: {}, bases: {}, re:\n{}>".format(
            self.shape, self.order, self.get_active_bases(), repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __abs__(self):
        """
        Take the absolute value of every element (negating those with a negative real part).

        Returns
        -------
        domat
            Elementwise absolute value.
        """

        cdef oarrd_t copied
        cdef domat result
        cdef np.ndarray blocks
        cdef int status

        oarrdss_init_empty(&copied)

        with nogil:

            status = oarrdss_copy_to(&self.arr, &copied)

        # end with

        _soa_ok("abs", status, &copied)
        result = domat.wrap(copied)

        if oarrdss_size(&result.arr) > 0:

            blocks = _soa_blocks(result)
            blocks *= np.where(blocks[0] < 0, -1.0, 1.0)

        # end if

        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iadd__(self, other):
        """
        Add in the sense of ``+=``; like ``pyoti.sparse`` this binds the sum to the name.

        Parameters
        ----------
        other : domat or dotinum or float
            Addend.

        Returns
        -------
        domat or NotImplemented
            Sum when supported.
        """

        return self.__add__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __isub__(self, other):
        """
        Subtract in the sense of ``-=``; like ``pyoti.sparse`` this binds the difference.

        Parameters
        ----------
        other : domat or dotinum or float
            Subtrahend.

        Returns
        -------
        domat or NotImplemented
            Difference when supported.
        """

        return self.__sub__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __imul__(self, other):
        """
        Multiply in the sense of ``*=``; like ``pyoti.sparse`` this binds the product.

        Parameters
        ----------
        other : domat or dotinum or float
            Multiplier.

        Returns
        -------
        domat or NotImplemented
            Product when supported.
        """

        return self.__mul__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __itruediv__(self, other):
        """
        Divide in the sense of ``/=``; this binds the quotient to the name.

        Parameters
        ----------
        other : domat or dotinum or float
            Denominator.

        Returns
        -------
        domat or NotImplemented
            Quotient when supported.
        """

        return self.__truediv__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __repr__(self):
        """
        Describe the matrix shape, active set, and order.

        Returns
        -------
        str
            Array summary.
        """

        return "domat(shape={}, bases={}, order={})".format(
            self.shape, self.active_bases, self.order)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate(self, humdir):
        """
        Zero a direction and its multiples in every matrix entry.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        domat
            Truncated copy.
        """

        cdef tuple pair = _direction(humdir)
        cdef oarrd_t result
        cdef imdir_t d_idx = <imdir_t>pair[0]
        cdef ord_t d_ord = <ord_t>pair[1]
        cdef int status

        oarrdss_init_empty(&result)

        with nogil:

            status = oarrdss_truncate_im_to(d_idx, d_ord, &self.arr, &result)

        # end with

        _soa_ok("truncate", status, &result)
        return domat.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate_order(self, order):
        """
        Remove this order and above from every matrix entry.

        Parameters
        ----------
        order : int
            First order to remove.

        Returns
        -------
        domat
            Truncated copy.
        """

        cdef oarrd_t result
        cdef ord_t c_ord = <ord_t>order
        cdef int status

        oarrdss_init_empty(&result)

        with nogil:

            status = oarrdss_truncate_order_to(c_ord, &self.arr, &result)

        # end with

        _soa_ok("truncate_order", status, &result)
        return domat.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_order_im(self, order):
        """
        Keep one coefficient order in every matrix entry.

        Parameters
        ----------
        order : int
            Order to retain.

        Returns
        -------
        domat
            Extracted copy.
        """

        cdef oarrd_t result
        cdef ord_t c_ord = <ord_t>order
        cdef int status

        oarrdss_init_empty(&result)

        with nogil:

            status = oarrdss_get_order_im_to(c_ord, &self.arr, &result)

        # end with

        _soa_ok("get_order_im", status, &result)
        return domat.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def compact(self):
        """
        Remove bases whose blocks are zero across the matrix.

        Returns
        -------
        domat
            Compact copy.
        """

        cdef oarrd_t result
        cdef int status

        oarrdss_init_empty(&result)

        with nogil:

            status = oarrdss_compact_to(&self.arr, &result)

        # end with

        _soa_ok("compact", status, &result)
        return domat.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __add__(self, other):
        """
        Add an array or broadcast scalar elementwise.

        Parameters
        ----------
        other : domat or dotinum or float
            Addend.

        Returns
        -------
        domat or NotImplemented
            Elementwise sum.
        """

        return _array_binary(self, other, "add", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __radd__(self, other):
        """
        Broadcast-add a scalar on the left.

        Parameters
        ----------
        other : dotinum or float
            Left addend.

        Returns
        -------
        domat or NotImplemented
            Elementwise sum.
        """

        return _array_binary(self, other, "add", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __sub__(self, other):
        """
        Subtract an array or broadcast scalar elementwise.

        Parameters
        ----------
        other : domat or dotinum or float
            Subtrahend.

        Returns
        -------
        domat or NotImplemented
            Elementwise difference.
        """

        return _array_binary(self, other, "sub", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rsub__(self, other):
        """
        Subtract this array from a broadcast scalar.

        Parameters
        ----------
        other : dotinum or float
            Left operand.

        Returns
        -------
        domat or NotImplemented
            Elementwise difference.
        """

        return _array_binary(self, other, "sub", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __mul__(self, other):
        """
        Multiply an array or broadcast scalar elementwise.

        Parameters
        ----------
        other : domat or dotinum or float
            Multiplier.

        Returns
        -------
        domat or NotImplemented
            Elementwise product.
        """

        return _array_binary(self, other, "mul", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rmul__(self, other):
        """
        Broadcast-multiply a scalar on the left.

        Parameters
        ----------
        other : dotinum or float
            Left multiplier.

        Returns
        -------
        domat or NotImplemented
            Elementwise product.
        """

        return _array_binary(self, other, "mul", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __truediv__(self, other):
        """
        Divide by an array or broadcast scalar elementwise.

        Parameters
        ----------
        other : domat or dotinum or float
            Denominator.

        Returns
        -------
        domat or NotImplemented
            Elementwise quotient.
        """

        return _array_binary(self, other, "div", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rtruediv__(self, other):
        """
        Divide a broadcast scalar by this array elementwise.

        Parameters
        ----------
        other : dotinum or float
            Numerator.

        Returns
        -------
        domat or NotImplemented
            Elementwise quotient.
        """

        return _array_binary(self, other, "div", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __neg__(self):
        """
        Negate every element.

        Returns
        -------
        domat
            Negated array.
        """

        cdef oarrd_t result
        cdef int status

        oarrdss_init_empty(&result)

        with nogil:

            status = oarrdss_neg_to(&self.arr, &result)

        # end with

        _soa_ok("neg", status, &result)
        return domat.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __pow__(self, exponent, modulus=None):
        """
        Raise every element to a real power.

        Parameters
        ----------
        exponent : float
            Real exponent.
        modulus : None
            Modular exponentiation is unsupported.

        Returns
        -------
        domat or NotImplemented
            Elementwise power.
        """

        cdef oarrd_t result
        cdef double exp_val
        cdef int status

        if modulus is not None or not isinstance(exponent, Real):

            return NotImplemented

        # end if

        exp_val = float(exponent)
        oarrdss_init_empty(&result)

        with nogil:

            status = oarrdss_pow_to(&(<domat>self).arr, exp_val, &result)

        # end with

        _soa_ok("pow", status, &result)
        return domat.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __matmul__(self, other):
        """
        Perform coefficient-aware matrix multiplication with ``numpy.matmul``'s 1-D rules (I3).

        A 1-D left operand acts as a row and a 1-D right operand as a column; the promoted axis is
        removed, so ``x @ y`` of two vectors is an OTI scalar.

        Parameters
        ----------
        other : domat
            Right factor.

        Returns
        -------
        domat or dotinum or NotImplemented
            Product.
        """

        if _is_real_ndarray(other):

            other = _soa_from_numpy(other, 0)

        elif not isinstance(other, domat):

            return NotImplemented

        # end if

        return _soa_matmul(self, <domat>other, False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def rom_eval(self, bases, deltas, mode="outer", order=None):
        """
        Evaluate the Taylor series of every element at real, OTI, or Python-object deltas.

        A scalar ``deltas`` (with ``bases=None``) perturbs every active base by that value.
        Returns a ``numpy.ndarray`` (or ``float`` if 0-D) when all deltas are real, or an
        ``domat`` (or ``dotinum`` if 0-D) when any delta is a diagonal OTI value.

        Parameters
        ----------
        bases : sequence of int or None
            1-based global base labels.
        deltas : sequence of scalar/array or scalar
            Perturbation per base.
        mode : {'outer', 'elementwise'}, default 'outer'
            ``'outer'`` returns shape ``S_pts + S_F``; ``'elementwise'`` returns
            ``broadcast(S_F, S_pts)``.
        order : int or None, default None
            Optional truncation order override for OTI outputs.

        Returns
        -------
        float, numpy.ndarray, dotinum, domat, or object
            Evaluated Taylor polynomial.
        """

        return _order_rom_eval(self, bases, deltas, mode=mode, order=order)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_all_ims(self, nbasis, order):
        """
        Export every imaginary coefficient in the layout of ``matso.get_all_ims``.

        Parameters
        ----------
        nbasis : int
            Number of global bases of the layout.
        order : int
            Highest order to export.

        Returns
        -------
        numpy.ndarray
            Shape (C(nbasis + order, order), nrows, ncols); [0] is the real part, then the
            directions sorted by order and global index.
        """

        return _order_get_all_ims(self, nbasis, order, False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_all_derivs(self, nbasis, order):
        """
        Export every derivative in the layout of ``matso.get_all_derivs``.

        Parameters
        ----------
        nbasis : int
            Number of global bases of the layout.
        order : int
            Highest order to export.

        Returns
        -------
        numpy.ndarray
            Shape (C(nbasis + order, order), nrows, ncols), like ``get_all_ims`` with derivatives.
        """

        return _order_get_all_ims(self, nbasis, order, True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def extract_im(self, hum_dir):
        """
        Collect, in every element, the coefficients that are multiples of a direction.

        Parameters
        ----------
        hum_dir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        domat
            Extracted array (see ``extract_im``).
        """

        return extract_im(hum_dir, self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def extract_deriv(self, hum_dir):
        """
        Collect, in every element, the multiples of a direction as derivatives.

        Parameters
        ----------
        hum_dir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        domat
            Extracted array (see ``extract_deriv``).
        """

        return extract_deriv(hum_dir, self)

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------
