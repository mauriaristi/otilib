# Diagonal array-of-structures matrix class (arrdss).


# ********************************************************************************************************
@cython.freelist(32)
cdef class arrdss:
    """
    Array-of-structures diagonal array (logical ndim 0, 1 or 2) with an active set per element.

    Construct via ``zeros``, ``to_aos`` or ``from_sparse``. Indexing follows NumPy on the logical
    shape; slices are copies and ``.real`` is a read-only copy.
    """

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize the owned array handle.
        """

        arrdss_init_empty(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Free all owned AoS elements.
        """

        arrdss_free(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @staticmethod
    cdef arrdss wrap(arrdss_t value):
        """
        Transfer ownership of a native AoS array.

        Parameters
        ----------
        value : arrdss_t
            Owned array.

        Returns
        -------
        arrdss
            Python wrapper.
        """

        cdef arrdss result = arrdss.__new__(arrdss)
        result.arr = value
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def zeros(cls, shape, order=0, layout="C"):
        """
        Create a zero AoS array of any shape (0 to 31 dims).
        """

        cdef tuple dims = _shape_of(shape)
        cdef int64_t ext[OTI_ND_MAXDIM]
        cdef int32_t d, ndim = len(dims)
        cdef arrdss_t res
        cdef ord_t c_ord
        cdef int status

        _layout_of(layout)

        if order < 0 or order > _MAXORDER_OTI:

            raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

        # end if

        c_ord = <ord_t>order

        for d in range(ndim):

            ext[d] = dims[d]

        # end for

        arrdss_init_empty(&res)

        with nogil:

            status = arrdss_zeros_nd_to(ndim, ext, c_ord, &res)

        # end with

        _aos_ok("zeros", status, &res)
        return arrdss.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_sparse(cls, matso value):
        """
        Convert a sparse matrix element by element, retaining each active set.

        Parameters
        ----------
        value : matso
            Sparse source.

        Returns
        -------
        arrdss
            AoS matrix.
        """

        cdef arrdss_t result

        with nogil:

            result = arrdss_from_arrso(&value.arr)

        # end with

        return _nd(arrdss.wrap(result), len(value.shape))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_soa(cls, oarrdss value):
        """
        Copy a shared-set SoA array into the AoS layout.

        Parameters
        ----------
        value : oarrdss
            SoA array.

        Returns
        -------
        arrdss
            AoS copy.
        """

        cdef arrdss_t result = arrdss_init()
        cdef int status

        with nogil:

            status = arrdss_from_oarrdss(&value.arr, &result)

        # end with

        _aos_ok("from_soa", status, &result)
        return arrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_sparse(self):
        """
        Convert every AoS element to a sparse OTI scalar (ndim <= 2).
        """

        cdef arrso_t result

        if arrdss_ndim(&self.arr) > 2:

            raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))

        # end if

        with nogil:

            result = arrdss_to_arrso(&self.arr, _dhl)

        # end with

        return _sparse_like(matso.create(&result), arrdss_ndim(&self.arr))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_soa(self):
        """
        Convert the element-specific active sets to a shared union set.

        Returns
        -------
        oarrdss
            SoA copy.
        """

        cdef oarrdss_t result
        cdef int status

        oarrdss_init_empty(&result)

        with nogil:

            status = arrdss_to_oarrdss(&self.arr, &result)

        # end with

        _soa_ok("to_soa", status, &result)
        return oarrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def shape(self):
        """
        Return the shape tuple (read directly from C).
        """

        cdef int32_t nd = arrdss_ndim(&self.arr)

        if nd == 2:

            return (arrdss_shape(&self.arr, 0), arrdss_shape(&self.arr, 1))

        elif nd == 1:

            return (arrdss_shape(&self.arr, 0),)

        elif nd == 0:

            return ()

        # end if

        return tuple([arrdss_shape(&self.arr, d) for d in range(nd)])

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def ndim(self):
        """
        Return the number of dimensions.
        """

        return arrdss_ndim(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __len__(self):
        """
        Return the length of the first axis.
        """

        if arrdss_ndim(&self.arr) == 0:

            raise TypeError(_ndmsg("zero_len"))

        # end if

        return arrdss_shape(&self.arr, 0)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iter__(self):
        """
        Iterate over the first axis (copies; scalars for 1-D).
        """

        if arrdss_ndim(&self.arr) == 0:

            raise TypeError(_ndmsg("zero_iter"))

        # end if

        return _aos_iter(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def order(self):
        """
        Return the maximum truncation order among the elements.

        Returns
        -------
        int
            Maximum element order, or zero for an empty matrix.
        """

        cdef uint64_t index
        cdef ord_t top = 0

        for index in range(arrdss_size(&self.arr)):

            if arrdss_data(&self.arr)[index].trc_order > top:

                top = arrdss_data(&self.arr)[index].trc_order

            # end if

        # end for

        return top

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def memory_bytes(self):
        """
        Return the AoS container and its owned scalar buffer sizes.

        Returns
        -------
        int
            Allocated bytes.
        """

        cdef uint64_t index
        cdef size_t total = sizeof(arrdss_t)
        cdef const dssotinum_t *item

        for index in range(arrdss_size(&self.arr)):

            item = &arrdss_data(&self.arr)[index]
            total += sizeof(dssotinum_t) + <size_t>item.cap_bases * (
                sizeof(bases_t) + <size_t>item.trc_order * sizeof(coeff_t))

        # end for

        return total

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def T(self):
        """
        Return a transposed AoS copy (axes reversed for ndim > 2).
        """

        cdef arrdss_t result
        cdef int32_t nd = arrdss_ndim(&self.arr)
        cdef int status

        if nd < 2:

            return self.copy()

        # end if

        if nd > 2:

            return self.to_soa().T.to_aos()

        # end if

        arrdss_init_empty(&result)

        with nogil:

            status = arrdss_transpose_to(&self.arr, &result)

        # end with

        _aos_ok("T", status, &result)
        return arrdss.wrap(result)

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
        """

        return arrdss_size(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def real(self):
        """
        Copy the real parts into a read-only NumPy array (AoS has no real block to view).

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
        arrdss
            Independent copy.
        """

        cdef arrdss_t copied = arrdss_init()
        cdef int status

        with nogil:

            status = arrdss_copy_to(&self.arr, &copied)

        # end with

        _aos_ok("copy", status, &copied)
        return arrdss.wrap(copied)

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
        rhs : float or dssotinum or sotinum or array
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
        rhs : arrdss
            Right factor.
        out : arrdss, optional
            Holder for the product.

        Returns
        -------
        arrdss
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
        out : arrdss, optional
            Holder for the inverse.

        Returns
        -------
        arrdss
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
        out : arrdss, optional
            Holder for the transpose.

        Returns
        -------
        arrdss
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
        other : oarrdss or arrdss or matso
            Left factor.

        Returns
        -------
        arrdss or NotImplemented
            Matrix product when supported.
        """

        if isinstance(other, matso):

            other = arrdss.from_sparse(other)

        elif isinstance(other, (oarrdss, arrdss)) and not isinstance(other, arrdss):

            other = other.to_aos()

        elif _is_real_ndarray(other):

            other = _soa_from_numpy(other, 0).to_aos()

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
        dssotinum or arrdss
            Element copy for one integer per axis, otherwise a new array holding the selection
            (a copy).
        """

        return _aos_getitem(self, key)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __setitem__(self, key, value):
        """
        Assign an element or a block with NumPy's rules (S1 broadcasting, S2 snapshot; 7b).

        The truncation order rises to the value's when it is larger (existing entries are
        zero-extended), and the active set grows to hold the value's bases.

        Parameters
        ----------
        key : int or slice or Ellipsis or tuple
            Basic key.
        value : float or dssotinum or sotinum or array or numpy.ndarray
            Replacement, broadcast to the selection as NumPy does (an ``(n, 1)`` column does not fit
            an ``(n,)`` target).
        """

        _aos_setitem(self, key, value)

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

        return "arrdss< shape: {}, re:\n{}>".format(self.shape, repr(self.real))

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

        return "arrdss< shape: {}, order: {}, bases: {}, re:\n{}>".format(
            self.shape, self.order, self.get_active_bases(), repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __abs__(self):
        """
        Take the absolute value of every element (negating those with a negative real part).

        Returns
        -------
        arrdss
            Elementwise absolute value.
        """

        cdef arrdss result = self.copy()
        cdef uint64_t index
        cdef dssotinum_t negated
        cdef int status = 0

        with nogil:

            for index in range(arrdss_size(&result.arr)):

                if arrdss_data(&result.arr)[index].re < 0:

                    negated = dssoti_init()
                    status = dssoti_neg_to(&arrdss_data(&result.arr)[index], &negated)

                    if status != 0:

                        dssoti_free(&negated)
                        break

                    # end if

                    dssoti_free(&arrdss_data(&result.arr)[index])
                    arrdss_data(&result.arr)[index] = negated

                # end if

            # end for

        # end with

        _status("abs", status)
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iadd__(self, other):
        """
        Add in the sense of ``+=``; like ``pyoti.sparse`` this binds the sum to the name.

        Parameters
        ----------
        other : arrdss or dssotinum or float
            Addend.

        Returns
        -------
        arrdss or NotImplemented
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
        other : arrdss or dssotinum or float
            Subtrahend.

        Returns
        -------
        arrdss or NotImplemented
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
        other : arrdss or dssotinum or float
            Multiplier.

        Returns
        -------
        arrdss or NotImplemented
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
        other : arrdss or dssotinum or float
            Denominator.

        Returns
        -------
        arrdss or NotImplemented
            Quotient when supported.
        """

        return self.__truediv__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __repr__(self):
        """
        Summarize the AoS shape and maximum truncation order.

        Returns
        -------
        str
            Array summary.
        """

        return "arrdss(shape={}, order={})".format(self.shape, self.order)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate(self, humdir):
        """
        Zero a direction and its multiples in every element.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        arrdss
            Truncated copy.
        """

        cdef tuple pair = _direction(humdir)
        cdef arrdss_t result = arrdss_init()
        cdef imdir_t d_idx = <imdir_t>pair[0]
        cdef ord_t d_ord = <ord_t>pair[1]
        cdef int status

        with nogil:

            status = arrdss_truncate_im_to(d_idx, d_ord, &self.arr, &result)

        # end with

        _aos_ok("truncate", status, &result)
        return arrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate_order(self, order):
        """
        Remove this order and higher orders from every element.

        Parameters
        ----------
        order : int
            First order removed.

        Returns
        -------
        arrdss
            Truncated copy.
        """

        cdef arrdss_t result = arrdss_init()
        cdef ord_t c_ord = <ord_t>order
        cdef int status

        with nogil:

            status = arrdss_truncate_order_to(c_ord, &self.arr, &result)

        # end with

        _aos_ok("truncate_order", status, &result)
        return arrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_order_im(self, order):
        """
        Keep only one order in every element.

        Parameters
        ----------
        order : int
            Order retained.

        Returns
        -------
        arrdss
            Extracted copy.
        """

        cdef arrdss_t result = arrdss_init()
        cdef ord_t c_ord = <ord_t>order
        cdef int status

        with nogil:

            status = arrdss_get_order_im_to(c_ord, &self.arr, &result)

        # end with

        _aos_ok("get_order_im", status, &result)
        return arrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def compact(self):
        """
        Drop inactive bases independently in each element.

        Returns
        -------
        arrdss
            Compact copy.
        """

        cdef arrdss_t result = arrdss_init()
        cdef int status

        with nogil:

            status = arrdss_compact_to(&self.arr, &result)

        # end with

        _aos_ok("compact", status, &result)
        return arrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __neg__(self):
        """
        Negate all elements.

        Returns
        -------
        arrdss
            Negated array.
        """

        cdef arrdss_t result = arrdss_init()
        cdef int status

        with nogil:

            status = arrdss_neg_to(&self.arr, &result)

        # end with

        _aos_ok("neg", status, &result)
        return arrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __add__(self, other):
        """
        Add an array or broadcast scalar.

        Parameters
        ----------
        other : arrdss or dssotinum or float
            Addend.

        Returns
        -------
        arrdss or NotImplemented
            Sum when supported.
        """

        return _aos_binary(self, other, "add", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __radd__(self, other):
        """
        Broadcast-add a scalar on the left.

        Parameters
        ----------
        other : dssotinum or float
            Left addend.

        Returns
        -------
        arrdss or NotImplemented
            Sum when supported.
        """

        return _aos_binary(self, other, "add", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __sub__(self, other):
        """
        Subtract an array or broadcast scalar.

        Parameters
        ----------
        other : arrdss or dssotinum or float
            Subtrahend.

        Returns
        -------
        arrdss or NotImplemented
            Difference when supported.
        """

        return _aos_binary(self, other, "sub", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rsub__(self, other):
        """
        Subtract the array from a broadcast scalar.

        Parameters
        ----------
        other : dssotinum or float
            Left operand.

        Returns
        -------
        arrdss or NotImplemented
            Difference when supported.
        """

        return _aos_binary(self, other, "sub", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __mul__(self, other):
        """
        Multiply an array or broadcast scalar elementwise.

        Parameters
        ----------
        other : arrdss or dssotinum or float
            Multiplier.

        Returns
        -------
        arrdss or NotImplemented
            Product when supported.
        """

        return _aos_binary(self, other, "mul", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rmul__(self, other):
        """
        Broadcast-multiply a scalar on the left.

        Parameters
        ----------
        other : dssotinum or float
            Left multiplier.

        Returns
        -------
        arrdss or NotImplemented
            Product when supported.
        """

        return _aos_binary(self, other, "mul", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __truediv__(self, other):
        """
        Divide by an array or broadcast scalar elementwise.

        Parameters
        ----------
        other : arrdss or dssotinum or float
            Denominator.

        Returns
        -------
        arrdss or NotImplemented
            Quotient when supported.
        """

        return _aos_binary(self, other, "div", False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rtruediv__(self, other):
        """
        Divide a broadcast scalar by this array.

        Parameters
        ----------
        other : dssotinum or float
            Numerator.

        Returns
        -------
        arrdss or NotImplemented
            Quotient when supported.
        """

        return _aos_binary(self, other, "div", True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __pow__(self, exponent, modulus=None):
        """
        Raise each element to a real power.

        Parameters
        ----------
        exponent : float
            Real exponent.
        modulus : None
            Modular powers are unsupported.

        Returns
        -------
        arrdss or NotImplemented
            Elementwise power.
        """

        cdef arrdss_t result = arrdss_init()
        cdef double exp_val
        cdef int status

        if modulus is not None or not isinstance(exponent, Real):

            return NotImplemented

        # end if

        exp_val = float(exponent)

        with nogil:

            status = arrdss_pow_to(&(<arrdss>self).arr, exp_val, &result)

        # end with

        _aos_ok("pow", status, &result)
        return arrdss.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __matmul__(self, other):
        """
        Multiply two AoS matrices (1-D/2-D/n-D; real ndarray converted).
        """

        cdef arrdss_t result
        cdef arrdss left = self
        cdef arrdss right
        cdef arrdss product
        cdef int32_t ln, rn
        cdef int64_t rdims[OTI_ND_MAXDIM]
        cdef int status

        if _is_real_ndarray(other):

            other = _soa_from_numpy(other, 0).to_aos()

        elif not isinstance(other, arrdss):

            return NotImplemented

        # end if

        right = other
        ln = arrdss_ndim(&left.arr)
        rn = arrdss_ndim(&right.arr)

        if ln > 2 or rn > 2:

            res = _soa_matmul(left.to_soa(), right.to_soa(), False)
            return res.to_aos() if isinstance(res, oarrdss) else res

        # end if

        if ln == 0 or rn == 0:

            raise ValueError(_ndmsg("matmul_zero_d", 0 if ln == 0 else 1))

        # end if

        if ln == 1:

            left = left.copy()
            rdims[0] = 1
            rdims[1] = arrdss_shape(&left.arr, 0)
            _status("matmul", arrdss_reshape(2, rdims, &left.arr))

        # end if

        if arrdss_ncols(&left.arr) != arrdss_nrows(&right.arr):

            raise ValueError(_ndmsg("not_aligned", self.shape, other.shape, arrdss_ncols(&left.arr),
                                    0 if ln == 1 else 1, arrdss_nrows(&right.arr), 0))

        # end if

        arrdss_init_empty(&result)

        with nogil:

            status = arrdss_matmul_OO_to(&left.arr, &right.arr, &result)

        # end with

        _aos_ok("matmul", status, &result)
        product = arrdss.wrap(result)

        if ln == 1 and rn == 1:

            return dssotinum.wrap(dssoti_copy(&arrdss_data(&product.arr)[0]))

        # end if

        if ln == 1 or rn == 1:

            rdims[0] = arrdss_size(&product.arr)
            _status("matmul", arrdss_reshape(1, rdims, &product.arr))

        # end if

        return product

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def rom_eval(self, bases, deltas, mode="outer", order=None):
        """
        Evaluate the Taylor series of every element at real, OTI, or Python-object deltas.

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
        float, numpy.ndarray, dssotinum, oarrdss, or object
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
        arrdss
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
        arrdss
            Extracted array (see ``extract_deriv``).
        """

        return extract_deriv(hum_dir, self)

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------
