# Dense array-of-structures matrix class (arro) and the LU holder (_LU). Owner: WP8b (dense-port).


# ********************************************************************************************************
# Freelist (critic W3 finding 1): the object embeds a 544-byte struct, above CPython's 512-byte small-
# object limit, so freed objects are recycled instead of going back to malloc (exact type only).
@cython.freelist(32)
cdef class arro:
    """
    Array-of-structures dense matrix with an active set per element.

    Construct via ``zeros`` or ``from_sparse``. Indexing returns an owned scalar copy.
    """

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize the owned array handle.
        """

        self.arr   = arro_init()
        self.FLAGS = 1

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Free all owned AoS elements when this wrapper owns them.
        """

        if self.FLAGS & 1:

            arro_free(&self.arr)

        # end if

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @staticmethod
    cdef arro wrap(arro_t value):
        """
        Transfer ownership of a native AoS array.

        Parameters
        ----------
        value : arro_t
            Owned array.

        Returns
        -------
        arro
            Python wrapper.
        """

        cdef arro result = arro.__new__(arro)
        result.arr   = value
        result.FLAGS = 1
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def zeros(cls, shape, order=0):
        """
        Create a zero array of real elements (nact 0) with the given truncation order.

        Parameters
        ----------
        shape : int or tuple of int
            Shape (NumPy rules).
        order : int
            Truncation order of the zero elements, between 0 and 150.

        Returns
        -------
        arro
            Zero AoS matrix.

        Raises
        ------
        ValueError
            If the shape or the order is invalid.
        MemoryError
            If the array is too large.
        """

        cdef arro_t result = arro_init()
        cdef tuple dims = _shape_of(shape)
        cdef int64_t ext[OTI_ND_MAXDIM]
        cdef int32_t d, ndim = len(dims)
        cdef ord_t p
        cdef int status

        for d in range(ndim):

            ext[d] = dims[d]

        # end for

        _check_order(order)
        p = order

        with nogil:

            status = arro_zeros_nd_to(ndim, ext, p, &result)

        # end with

        _aos_ok("zeros", status, &result)
        return arro.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_sparse(cls, matso value):
        """
        Convert a sparse matrix element by element; every element gets the nact it needs.

        Parameters
        ----------
        value : matso
            Sparse source.

        Returns
        -------
        arro
            AoS matrix.
        """

        cdef arro_t result = arro_init()
        cdef int status

        with nogil:

            status = arro_from_arrso_to(&value.arr, &result, _dhl)

        # end with

        _aos_ok("from_sparse", status, &result)
        return arro.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_soa(cls, omat value):
        """
        Copy a SoA array into the AoS layout: every element gets the SoA nact and orders.

        Parameters
        ----------
        value : omat
            SoA array.

        Returns
        -------
        arro
            AoS copy.
        """

        return _to_aos(value)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_sparse(self):
        """
        Convert every AoS element to a sparse OTI scalar.

        Returns
        -------
        matso
            Sparse array.
        """

        cdef arrso_t result

        with nogil:

            result = arro_to_arrso(&self.arr, _dhl)

        # end with

        return matso.create(&result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_soa(self):
        """
        Convert to the SoA layout: nact and the truncation order are the maxima over the elements.

        Returns
        -------
        omat
            SoA copy.
        """

        return _to_soa(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def shape(self):
        """
        Return the shape.

        Returns
        -------
        tuple of int
            Extents of the axes.
        """

        return tuple([arro_shape(&self.arr, d) for d in range(arro_ndim(&self.arr))])

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def ndim(self):
        """
        Return the number of axes.

        Returns
        -------
        int
            ``len(self.shape)``.
        """

        return arro_ndim(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __len__(self):
        """
        Return the extent of the first axis.

        Returns
        -------
        int
            ``self.shape[0]``.

        Raises
        ------
        TypeError
            For a 0-D array.
        """

        if arro_ndim(&self.arr) == 0:

            raise TypeError("len() of unsized object")

        # end if

        return arro_shape(&self.arr, 0)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iter__(self):
        """
        Iterate over the first axis (copies; OTI scalars for a 1-D array).

        Returns
        -------
        iterator
            ``self[0], self[1], ...``.

        Raises
        ------
        TypeError
            For a 0-D array.
        """

        if arro_ndim(&self.arr) == 0:

            raise TypeError("iteration over a 0-d array")

        # end if

        return _aos_iter(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def reshape(self, *shape, order="C"):
        """
        Give a new shape (a copy: AoS arrays have no views, contracts 11.4).

        Parameters
        ----------
        *shape : int or tuple of int
            New shape (one -1 allowed).
        order : str
            Index order, ``'C'`` (default) or ``'F'``.

        Returns
        -------
        arro
            The copy.
        """

        cdef object target = shape[0] if len(shape) == 1 else shape

        return _aos_gather(self, _aos_grid(self).reshape(target, order=order))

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

        for index in range(arro_size(&self.arr)):

            if arro_data(&self.arr)[index].trc_order > top:

                top = arro_data(&self.arr)[index].trc_order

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
        cdef size_t total = sizeof(arro_t)

        for index in range(arro_size(&self.arr)):

            total += oti_memory_size(&arro_data(&self.arr)[index])

        # end for

        return total

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def T(self):
        """
        Return a transposed AoS copy (the axes reversed; a copy, contracts 11.4).

        Returns
        -------
        arro
            Transposed array.
        """

        cdef arro_t result = arro_init()
        cdef int status

        if arro_ndim(&self.arr) != 2:

            return _aos_gather(self, _aos_grid(self).T)

        # end if

        with nogil:

            status = arro_transpose_to(&self.arr, &result)

        # end with

        _aos_ok("transpose", status, &result)
        return arro.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # Make NumPy defer to the reflected operators of this class instead of broadcasting over it.
    __array_ufunc__ = None

    # ****************************************************************************************************
    @property
    def nrows(self):
        """
        Return the number of rows (deprecated in 2.0.0: use ``shape``).

        Returns
        -------
        int
            The 1.x value for ndim <= 2.
        """

        return _deprecated_dim(self.shape, 0)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def ncols(self):
        """
        Return the number of columns (deprecated in 2.0.0: use ``shape``).

        Returns
        -------
        int
            The 1.x value for ndim <= 2.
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

        return arro_size(&self.arr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def real(self):
        """
        Return the real parts as a read-only strided NumPy view of the elements (contracts 11.4).

        Returns
        -------
        numpy.ndarray
            Real coefficients, of the array's shape; ``.copy()`` gives a writable copy.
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
        arro
            Independent copy.
        """

        cdef arro_t result = arro_init()
        cdef int status

        with nogil:

            status = arro_copy_to(&self.arr, &result)

        # end with

        _aos_ok("copy", status, &result)
        return arro.wrap(result)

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
        rhs : float or otinum or sotinum or array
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
        rhs : arro
            Right factor.
        out : arro, optional
            Holder for the product.

        Returns
        -------
        arro
            Product (``out`` itself when it is given).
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
        out : arro, optional
            Holder for the inverse.

        Returns
        -------
        arro
            Inverse (``out`` itself when it is given).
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
        out : arro, optional
            Holder for the transpose.

        Returns
        -------
        arro
            Transposed copy (``out`` itself when it is given).
        """

        return transpose(arr, out)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rmatmul__(self, other):
        """
        Multiply a matrix of the other dense layout or a sparse matrix from the left.

        Parameters
        ----------
        other : omat or arro or matso
            Left factor.

        Returns
        -------
        arro or NotImplemented
            Matrix product when supported.
        """

        if isinstance(other, matso):

            other = arro.from_sparse(other)

        elif isinstance(other, (omat, arro)) and not isinstance(other, arro):

            other = other.to_aos()

        elif _is_real_ndarray(other):

            other = _to_aos(_soa_from_numpy(other, 0))

        else:

            return NotImplemented

        # end if

        return other @ self

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __getitem__(self, key):
        """
        Read an element or a block with the indexing semantics of ``pyoti.sparse.matso``.

        A single integer or slice selects rows and keeps every column, so ``A[i]`` is a
        1 x ncols matrix; two integers select one element.

        Parameters
        ----------
        key : int or slice or tuple
            Matrix key.

        Returns
        -------
        otinum or arro
            Element copy for two integers, otherwise a new array holding the block.
        """

        return _aos_getitem(self, key)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __setitem__(self, key, value):
        """
        Assign an element or a block with the indexing semantics of ``pyoti.sparse.matso``.

        The truncation order rises to the value's when it is larger (existing entries are
        zero-extended), and the active set grows to hold the value's bases.

        Parameters
        ----------
        key : int or slice or tuple
            Matrix key.
        value : float or otinum or sotinum or array or numpy.ndarray
            Replacement; arrays must have the shape of the selected block.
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

        return "arro< shape: {}, re:\n{}>".format(self.shape, repr(self.real))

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

        return "arro< shape: {}, order: {}, bases: {}, re:\n{}>".format(
            self.shape, self.order, self.get_active_bases(), repr(self.real))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __abs__(self):
        """
        Take the absolute value of every element (negating those with a negative real part).

        Returns
        -------
        arro
            Elementwise absolute value.
        """

        cdef arro result = self.copy()
        cdef uint64_t index, n_elem = arro_size(&result.arr)
        cdef int status = DN_OK

        with nogil:

            for index in range(n_elem):

                if arro_data(&result.arr)[index].re < 0:

                    status = oti_neg_to(&arro_data(&result.arr)[index],
                                        &arro_data(&result.arr)[index], _dhl)

                    if status != DN_OK:

                        break

                    # end if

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
        other : arro or otinum or float
            Addend.

        Returns
        -------
        arro or NotImplemented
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
        other : arro or otinum or float
            Subtrahend.

        Returns
        -------
        arro or NotImplemented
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
        other : arro or otinum or float
            Multiplier.

        Returns
        -------
        arro or NotImplemented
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
        other : arro or otinum or float
            Denominator.

        Returns
        -------
        arro or NotImplemented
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

        return "arro(shape={}, order={})".format(self.shape, self.order)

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
        arro
            Truncated copy.
        """

        cdef tuple pair = _direction(humdir)
        cdef imdir_t idx = pair[0]
        cdef ord_t d_ord = pair[1]
        cdef arro_t result = arro_init()
        cdef int status

        with nogil:

            status = arro_truncate_im_to(idx, d_ord, &self.arr, &result, _dhl)

        # end with

        _aos_ok("truncate", status, &result)
        return arro.wrap(result)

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
        arro
            Truncated copy.
        """

        cdef arro_t result = arro_init()
        cdef ord_t p = order
        cdef int status

        with nogil:

            status = arro_truncate_order_to(p, &self.arr, &result, _dhl)

        # end with

        _aos_ok("truncate_order", status, &result)
        return arro.wrap(result)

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
        arro
            Extracted copy.
        """

        cdef arro_t result = arro_init()
        cdef ord_t p = order
        cdef int status

        with nogil:

            status = arro_get_order_im_to(p, &self.arr, &result, _dhl)

        # end with

        _aos_ok("get_order_im", status, &result)
        return arro.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def compact(self):
        """
        Drop inactive bases independently in each element.

        Returns
        -------
        arro
            Compact copy.
        """

        cdef arro_t result = arro_init()
        cdef int status

        with nogil:

            status = arro_compact_to(&self.arr, &result, _dhl)

        # end with

        _aos_ok("compact", status, &result)
        return arro.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __neg__(self):
        """
        Negate all elements.

        Returns
        -------
        arro
            Negated array.
        """

        cdef arro_t result = arro_init()
        cdef int status

        with nogil:

            status = arro_neg_to(&self.arr, &result, _dhl)

        # end with

        _aos_ok("neg", status, &result)
        return arro.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __add__(self, other):
        """
        Add an array or broadcast scalar.

        Parameters
        ----------
        other : arro or otinum or float
            Addend.

        Returns
        -------
        arro or NotImplemented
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
        other : otinum or float
            Left addend.

        Returns
        -------
        arro or NotImplemented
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
        other : arro or otinum or float
            Subtrahend.

        Returns
        -------
        arro or NotImplemented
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
        other : otinum or float
            Left operand.

        Returns
        -------
        arro or NotImplemented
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
        other : arro or otinum or float
            Multiplier.

        Returns
        -------
        arro or NotImplemented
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
        other : otinum or float
            Left multiplier.

        Returns
        -------
        arro or NotImplemented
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
        other : arro or otinum or float
            Denominator.

        Returns
        -------
        arro or NotImplemented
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
        other : otinum or float
            Numerator.

        Returns
        -------
        arro or NotImplemented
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
        arro or NotImplemented
            Elementwise power.
        """

        cdef arro_t result = arro_init()
        cdef coeff_t exp_val
        cdef int status

        if modulus is not None or not isinstance(exponent, Real):

            return NotImplemented

        # end if

        exp_val = exponent

        with nogil:

            status = arro_pow_to(&self.arr, exp_val, &result, _dhl)

        # end with

        _aos_ok("pow", status, &result)
        return arro.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __matmul__(self, other):
        """
        Multiply two AoS matrices.

        Parameters
        ----------
        other : arro
            Right matrix.

        Returns
        -------
        arro or NotImplemented
            Matrix product when supported.
        """

        cdef arro_t result = arro_init()
        cdef arro rhs
        cdef int status

        if _is_real_ndarray(other):

            other = _to_aos(_soa_from_numpy(other, 0))

        elif not isinstance(other, arro):

            return NotImplemented

        # end if

        rhs = other

        if arro_ncols(&self.arr) != arro_nrows(&rhs.arr):

            raise ValueError("matmul: incompatible matrix dimensions")

        # end if

        with nogil:

            status = arro_matmul_OO_to(&self.arr, &rhs.arr, &result, _dhl)

        # end with

        _aos_ok("matmul", status, &result)
        return arro.wrap(result)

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
        float, numpy.ndarray, otinum, omat, or object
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
        arro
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
        arro
            Extracted array (see ``extract_deriv``).
        """

        return extract_deriv(hum_dir, self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def list_repr(self):
        """
        Describe the matrix with one line per element, like ``matso.list_repr``.

        Returns
        -------
        str
            Shape and the formatted elements.
        """

        return "arro< shape: {}, \n{}>".format(self.shape, _array_text(self))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @staticmethod
    def add(lhs, rhs, out=None):
        """
        Add two matrices elementwise; same as ``lhs + rhs`` (``matso.add``).

        Parameters
        ----------
        lhs : arro
            Left operand.
        rhs : arro
            Right operand.
        out : arro, optional
            Holder for the sum.

        Returns
        -------
        arro
            Sum (``out`` itself when it is given).
        """

        return _finish(lhs + rhs, out)

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef class _LU:
    """
    Opaque owned factorization of a dense SoA matrix (the real block holds the LAPACK LU factors).
    """

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize native factor storage before construction.
        """

        oarr_init_empty(&self.factor.A)
        self.factor.p_ipiv = NULL

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Release the factorized matrix and pivot buffer.
        """

        oarr_lu_free(&self.factor)

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------
