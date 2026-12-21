# Diagonal OTI scalar class (dssotinum).


# ********************************************************************************************************
cdef class dssotinum:
    """
    Diagonal OTI scalar, dense over its sorted active basis set.

    Parameters
    ----------
    value : float or pyoti.sparse.sotinum or dssotinum
        Value to initialize.
    order : int
        Truncation order for a real value.
    """

    # ****************************************************************************************************
    def __cinit__(self):
        """
        Initialize an empty owned C scalar.
        """

        self.num = dssoti_init()

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __init__(self, value=0.0, order=0):
        """
        Initialize from a real, sparse scalar, or diagonal scalar.

        Parameters
        ----------
        value : float or sotinum or dssotinum
            Initial value.
        order : int
            Truncation order for real inputs.
        """

        if isinstance(value, dssotinum):

            self.num = dssoti_copy(&(<dssotinum>value).num)

        elif isinstance(value, ssotinum):

            self.num = dssoti_from_ssoti(&(<ssotinum>value).num)

        elif isinstance(value, otinum):

            self.num = dssoti_from_oti(&(<otinum>value).num)

        elif isinstance(value, sotinum):

            self.num = dssoti_from_soti(&(<sotinum>value).num)

        elif isinstance(value, Real):

            if order < 0 or order > _MAXORDER_OTI:

                raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

            # end if

            self.num = dssoti_create_r(value, order)

        else:

            raise TypeError("expected a real, sparse, semisparse, dense, or diagonal OTI scalar")

        # end if


    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __dealloc__(self):
        """
        Release the owned scalar buffers.
        """

        dssoti_free(&self.num)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @staticmethod
    cdef dssotinum wrap(dssotinum_t value):
        """
        Transfer ownership of a native scalar into a Python wrapper.

        Parameters
        ----------
        value : dssotinum_t
            Owned C scalar.

        Returns
        -------
        dssotinum
            Wrapped scalar.
        """

        cdef dssotinum result = dssotinum.__new__(dssotinum)
        result.num = value
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_sparse(self):
        """
        Convert to a pyoti.sparse scalar with the same coefficients.

        Returns
        -------
        sotinum
            Newly allocated sparse scalar.
        """

        cdef sotinum_t result = soti_init()
        cdef int status

        with nogil:

            status = dssoti_to_soti_to(&self.num, &result, _dhl)

        # end with

        if status != 0:

            soti_free(&result)
            _status("to_sparse", status)

        # end if

        return sotinum.create(&result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_semisparse(self):
        """
        Convert to a pyoti.semisparse scalar with the same coefficients.

        Returns
        -------
        ssotinum
            Newly allocated semisparse scalar.
        """

        cdef ssotinum_t result = ssoti_init()
        cdef int status

        with nogil:

            status = dssoti_to_ssoti_to(&self.num, &result)

        # end with

        if status != 0:

            ssoti_free(&result)
            _status("to_semisparse", status)

        # end if

        return ssotinum.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def to_dense(self):
        """
        Convert to a pyoti.dense scalar with the same coefficients.

        Returns
        -------
        otinum
            Newly allocated dense scalar.
        """

        cdef otinum_t result = oti_init()
        cdef int status

        with nogil:

            status = dssoti_to_oti_to(&self.num, &result)

        # end with

        if status != 0:

            oti_free(&result)
            _status("to_dense", status)

        # end if

        return otinum.wrap(result)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_sparse(cls, sotinum value):
        """
        Convert a pyoti.sparse scalar to a diagonal scalar (keeping pure directions).
        """

        return dssotinum.wrap(dssoti_from_soti(&value.num))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_semisparse(cls, ssotinum value):
        """
        Convert a pyoti.semisparse scalar to a diagonal scalar (keeping pure directions).
        """

        return dssotinum.wrap(dssoti_from_ssoti(&value.num))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_dense(cls, otinum value):
        """
        Convert a pyoti.dense scalar to a diagonal scalar (keeping pure directions).
        """

        return dssotinum.wrap(dssoti_from_oti(&value.num))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def real(self):
        """
        Return the real coefficient.

        Returns
        -------
        float
            Real part.
        """

        return self.num.re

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

        return self.num.trc_order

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
            Basis labels.
        """

        return tuple(self.num.p_bases[i] for i in range(self.num.nbases))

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
            Imaginary coefficient density.
        """

        cdef size_t total = <size_t>self.num.nbases * <size_t>self.num.trc_order
        cdef size_t i, count = 0

        if total == 0:

            return 0.0

        # end if

        for i in range(total):

            if self.num.p_im[i] != 0.0:

                count += 1

            # end if

        # end for

        return <double>count / <double>total

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def memory_bytes(self):
        """
        Return the native scalar structure and owned buffer size.

        Returns
        -------
        int
            Allocated bytes.
        """

        return sizeof(dssotinum_t) + <size_t>self.num.cap_bases * (
            sizeof(bases_t) + <size_t>self.num.trc_order * sizeof(coeff_t))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_im(self, humdir):
        """
        Read a coefficient using a human or global-index direction.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        float
            Coefficient value.
        """

        cdef tuple pair = _direction(humdir)
        return dssoti_get_item(pair[0], pair[1], &self.num)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_deriv(self, humdir):
        """
        Read the derivative along a direction.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        float
            Derivative value.
        """

        cdef tuple pair = _direction(humdir)
        return dssoti_get_deriv(pair[0], pair[1], &self.num)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set_im(self, val, humdir):
        """
        Set a coefficient and grow the active set when necessary.

        Parameters
        ----------
        val : float
            New coefficient.
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.
        """

        cdef tuple pair = _direction(humdir)
        cdef int status = dssoti_set_item(val, pair[0], pair[1], &self.num)
        _status("set_im", status)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate(self, humdir):
        """
        Zero a direction and every higher direction containing it.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        dssotinum
            Truncated copy.
        """

        cdef tuple pair = _direction(humdir)
        cdef dssotinum_t res = dssoti_init()
        cdef imdir_t d_idx = <imdir_t>pair[0]
        cdef ord_t d_ord = <ord_t>pair[1]
        cdef bases_t base = 0
        cdef bases_t ui
        cdef ord_t q
        cdef int status

        status = dssoti_copy_to(&self.num, &res)
        _dss_ok("truncate", status, &res)

        if d_ord == 0:

            res.re = 0.0

        elif d_ord <= res.act_order and dssoti_global_to_pure_base(d_idx, d_ord, &base) == 1:

            for ui in range(res.nbases):

                if res.p_bases[ui] == base:

                    for q in range(d_ord, res.act_order + 1):

                        res.p_im[dssoti_im_index(res.nbases, q, ui)] = 0.0

                    # end for

                    break

                # end if

            # end for

        # end if

        return dssotinum.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def truncate_order(self, order):
        """
        Remove coefficients of this order and above.

        Parameters
        ----------
        order : int
            First order to remove.

        Returns
        -------
        dssotinum
            Truncated copy.
        """

        cdef dssotinum_t res = dssoti_init()
        cdef ord_t c_ord = <ord_t>order
        cdef size_t i, nimag
        cdef int status

        with nogil:

            status = dssoti_copy_to(&self.num, &res)

            if status == 0:

                if c_ord == 0:

                    res.re = 0.0
                    nimag = <size_t>res.nbases * <size_t>res.trc_order

                    if nimag > 0 and res.p_im != NULL:

                        for i in range(nimag):

                            res.p_im[i] = 0.0

                        # end for

                    # end if

                    res.act_order = 0

                else:

                    status = dssoti_truncate_im_to(&res, <ord_t>(c_ord - 1), &res)

                # end if

            # end if

        # end with

        _dss_ok("truncate_order", status, &res)
        return dssotinum.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_order_im(self, order):
        """
        Extract one order with all other orders zeroed.

        Parameters
        ----------
        order : int
            Order to retain.

        Returns
        -------
        dssotinum
            Extracted copy.
        """

        cdef dssotinum_t res = dssoti_init()
        cdef ord_t c_ord = <ord_t>order
        cdef int status

        with nogil:

            status = dssoti_extract_im_to(&self.num, c_ord, &res)

        # end with

        _dss_ok("get_order_im", status, &res)
        return dssotinum.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def compact(self):
        """
        Drop inactive bases while preserving the scalar's value.

        Returns
        -------
        dssotinum
            Compact copy.
        """

        cdef dssotinum_t res = dssoti_init()
        cdef int status

        with nogil:

            status = dssoti_copy_to(&self.num, &res)

            if status == 0:

                status = dssoti_compact(&res)

            # end if

        # end with

        _dss_ok("compact", status, &res)
        return dssotinum.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # Make NumPy defer to the reflected operators of this class instead of broadcasting over it.
    __array_ufunc__ = None

    # ****************************************************************************************************
    @real.setter
    def real(self, value):
        """
        Set the real coefficient.

        Parameters
        ----------
        value : float
            New real part.
        """

        self.num.re = value

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def actual_order(self):
        """
        Return the highest order that may hold nonzero coefficients.

        Returns
        -------
        int
            Actual order, at most the truncation order.
        """

        return self.num.act_order

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def nnz(self):
        """
        Count the nonzero coefficients, the real part included.

        Returns
        -------
        int
            Number of coefficients that are nonzero, plus one for the real part.
        """

        cdef size_t total = <size_t>self.num.nbases * <size_t>self.num.trc_order
        cdef size_t i
        cdef uint64_t count = 1

        for i in range(total):

            if self.num.p_im[i] != 0.0:

                count += 1

            # end if

        # end for

        return count

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_nnz_full(self):
        """
        Count the nonzero and the storable coefficients, in total and order by order.

        Returns
        -------
        list
            ``[total_nnz, max_nnz_storable, nnz_per_order, size_per_order]`` like
            ``pyoti.sparse``: the storable count is the dense size over the active bases, and the
            per-order arrays start at order 1.
        """

        cdef ord_t p
        cdef ndir_t i, size, off
        cdef uint64_t nonzero
        cdef uint64_t total_nnz = 1
        cdef uint64_t total_size = 1
        cdef np.ndarray nnz = np.zeros(self.num.trc_order, dtype=int)
        cdef np.ndarray sizes = np.zeros(self.num.trc_order, dtype=int)

        for p in range(1, self.num.trc_order + 1):

            size = self.num.nbases
            off = <ndir_t>(p - 1) * <ndir_t>self.num.nbases
            nonzero = 0

            for i in range(size):

                if self.num.p_im[off + i] != 0.0:

                    nonzero += 1

                # end if

            # end for

            nnz[p - 1] = nonzero
            sizes[p - 1] = size
            total_nnz += nonzero
            total_size += size

        # end for

        return [total_nnz, total_size, nnz, sizes]

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def get_active_bases(self):
        """
        List the active bases.

        Returns
        -------
        list of int
            Sorted basis labels of the active set.
        """

        return list(self.active_bases)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def copy(self):
        """
        Copy the scalar.

        Returns
        -------
        dssotinum
            Independent copy.
        """

        return dssotinum.wrap(dssoti_copy(&self.num))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set(self, rhs):
        """
        Replace the coefficients by those of a real or OTI scalar, keeping this object.

        A real keeps the truncation order of this scalar; an OTI scalar brings its own.

        Parameters
        ----------
        rhs : float or sotinum or dssotinum
            New value.
        """

        cdef dssotinum_t fresh
        cdef ord_t order = self.num.trc_order

        if isinstance(rhs, Real):

            fresh = dssoti_create_r(rhs, order)

        elif isinstance(rhs, (dssotinum, sotinum)):

            fresh = dssoti_copy(&(<dssotinum>_as_scalar(rhs, 0)).num)

        else:

            raise TypeError("expected a real or sparse/diagonal OTI scalar")

        # end if

        dssoti_free(&self.num)
        self.num = fresh

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def set_deriv(self, val, humdir):
        """
        Set the coefficient of a direction from a derivative value.

        Parameters
        ----------
        val : float
            Derivative along the direction; the coefficient is the derivative divided by the
            product of the factorials of the direction's exponents.
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.
        """

        cdef tuple pair = _direction(humdir)
        cdef int status

        if not isinstance(val, Real):

            raise TypeError("set_deriv expects a real derivative value")

        # end if

        status = dssoti_set_item(val / _deriv_factor(pair[0], pair[1]), pair[0], pair[1], &self.num)
        _status("set_deriv", status)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def extract_im(self, humdir):
        """
        Collect the coefficients that are multiples of a direction.

        Direction ``d + r`` of this scalar becomes direction ``r`` of the result, whose truncation
        order is that of this scalar minus the order of ``d``.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        dssotinum
            Extracted scalar.
        """

        cdef tuple pair = _direction(humdir)
        return _extract_scalar(self, pair[0], pair[1], False)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def extract_deriv(self, humdir):
        """
        Collect the multiples of a direction as derivatives.

        Like ``extract_im``, with the coefficients scaled so that the result holds the correct
        derivatives.

        Parameters
        ----------
        humdir : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        dssotinum
            Extracted scalar.
        """

        cdef tuple pair = _direction(humdir)
        return _extract_scalar(self, pair[0], pair[1], True)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __getitem__(self, key):
        """
        Read a coefficient by its raw direction, as ``pyoti.sparse`` does.

        Parameters
        ----------
        key : list or tuple or rawdir
            Global direction index and order, ``[index, order]``, or a rawdir.

        Returns
        -------
        float
            Coefficient value.
        """

        cdef tuple pair = _raw_key(key)
        return dssoti_get_item(pair[0], pair[1], &self.num)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __setitem__(self, key, value):
        """
        Set a coefficient by its raw direction, growing the active set when necessary.

        Parameters
        ----------
        key : list or tuple or rawdir
            Global direction index and order, ``[index, order]``, or a rawdir.
        value : float
            New coefficient.
        """

        cdef tuple pair = _raw_key(key)
        cdef int status = dssoti_set_item(value, pair[0], pair[1], &self.num)
        _status("setitem", status)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def short_repr(self):
        """
        Give a compact one-line description.

        Returns
        -------
        str
            Real part, nonzero count and actual order.
        """

        return "dssotinum({}, nnz: {}, order: {})".format(self.num.re, self.nnz, self.num.act_order)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def long_repr(self):
        """
        Give a description with the storage of every order.

        Returns
        -------
        str
            Real part, counts, orders, active bases and the nonzero count of each order.
        """

        info = self.get_nnz_full()
        body = "{}, nnz: {}, alloc: {}, actual order: {}, truncation order: {}, bases: {}\n".format(
            self.num.re, info[0], info[1], self.num.act_order, self.num.trc_order,
            self.active_bases)

        for p in range(self.num.trc_order):

            body += "  - Order {}->   nnz: {}  size: {} \n".format(p + 1, info[2][p], info[3][p])

        # end for

        return "dssotinum(" + body + ")"

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __abs__(self):
        """
        Return the absolute value, negating the scalar when its real part is negative.

        Returns
        -------
        dssotinum
            Absolute value.
        """

        cdef dssotinum_t res = dssoti_init()
        cdef int status

        with nogil:

            if self.num.re < 0:

                status = dssoti_neg_to(&self.num, &res)

            else:

                status = dssoti_copy_to(&self.num, &res)

            # end if

        # end with

        _dss_ok("abs", status, &res)
        return dssotinum.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __iadd__(self, other):
        """
        Add in the sense of ``+=``; like ``pyoti.sparse`` this binds the sum to the name.

        Parameters
        ----------
        other : real or dssotinum or sotinum
            Addend.

        Returns
        -------
        dssotinum or NotImplemented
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
        other : real or dssotinum or sotinum
            Subtrahend.

        Returns
        -------
        dssotinum or NotImplemented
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
        other : real or dssotinum or sotinum
            Multiplier.

        Returns
        -------
        dssotinum or NotImplemented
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
        other : real or dssotinum or sotinum
            Denominator.

        Returns
        -------
        dssotinum or NotImplemented
            Quotient when supported.
        """

        return self.__truediv__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rpow__(self, base, modulus=None):
        """
        Raise a real or OTI base to this scalar, as ``exp(self * log(base))``.

        Parameters
        ----------
        base : real or sotinum or dssotinum
            Base.
        modulus : None
            Modular exponentiation is unsupported.

        Returns
        -------
        dssotinum or NotImplemented
            Power when supported.
        """

        if modulus is not None:

            return NotImplemented

        # end if

        if isinstance(base, Real):

            return _unary(self * _math_log(base), "exp")

        # end if

        if isinstance(base, (dssotinum, sotinum)):

            return _unary(self * _unary(base, "log"), "exp")

        # end if

        return NotImplemented

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __repr__(self):
        """
        Format the scalar through its public sparse representation.

        Returns
        -------
        str
            Scalar value and active set.
        """

        return "dssotinum({}, bases={})".format(_scalar_text(self), self.active_bases)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __str__(self):
        """
        Format the scalar coefficients for printing.

        Returns
        -------
        str
            Sparse-style scalar representation.
        """

        return _scalar_text(self)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __neg__(self):
        """
        Negate every coefficient.

        Returns
        -------
        dssotinum
            Negated scalar.
        """

        cdef dssotinum_t res = dssoti_init()
        cdef int status

        with nogil:

            status = dssoti_neg_to(&self.num, &res)

        # end with

        _dss_ok("neg", status, &res)
        return dssotinum.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __add__(self, other):
        """
        Add a real or OTI scalar.

        Parameters
        ----------
        other : real or dssotinum or sotinum
            Addend.

        Returns
        -------
        dssotinum or NotImplemented
            Sum when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_sum_or_to(&self.num, rval, &fast.num)
            _status("add", status)
            return fast

        # end if

        cdef dssotinum rhs
        cdef dssotinum result

        if isinstance(other, dssotinum):

            rhs = other

        elif isinstance(other, sotinum):

            rhs = dssotinum(other)

        elif isinstance(other, Real):

            result = dssotinum.__new__(dssotinum)
            rval = float(other)
            status = dssoti_sum_or_to(&(<dssotinum>self).num, rval, &result.num)
            _status("add", status)
            return result

        elif _is_real_ndarray(other):

            return _array_binary(_soa_from_numpy(other, 0), self, "add", True)

        else:

            return NotImplemented

        # end if

        result = dssotinum.__new__(dssotinum)

        with nogil:

            status = dssoti_sum_oo_to(&(<dssotinum>self).num, &rhs.num, &result.num)

        # end with

        _status("add", status)
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __radd__(self, other):
        """
        Add this scalar to a real or sparse scalar.

        Parameters
        ----------
        other : real or sotinum
            Left operand.

        Returns
        -------
        dssotinum or NotImplemented
            Sum when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_sum_or_to(&self.num, rval, &fast.num)
            _status("add", status)
            return fast

        # end if

        return self.__add__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __sub__(self, other):
        """
        Subtract a real or OTI scalar.

        Parameters
        ----------
        other : real or dssotinum or sotinum
            Subtrahend.

        Returns
        -------
        dssotinum or NotImplemented
            Difference when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_sub_or_to(&self.num, rval, &fast.num)
            _status("sub", status)
            return fast

        # end if

        cdef dssotinum rhs
        cdef dssotinum result

        if isinstance(other, (dssotinum, sotinum, Real)):

            rhs = other if isinstance(other, dssotinum) else dssotinum(other, order=self.order)
            result = dssotinum.__new__(dssotinum)

            with nogil:

                status = dssoti_sub_oo_to(&(<dssotinum>self).num, &rhs.num, &result.num)

            # end with

            _status("sub", status)
            return result

        elif _is_real_ndarray(other):

            return _array_binary(_soa_from_numpy(other, 0), self, "sub", True)

        # end if

        return NotImplemented

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rsub__(self, other):
        """
        Subtract this scalar from another scalar.

        Parameters
        ----------
        other : real or sotinum
            Left operand.

        Returns
        -------
        dssotinum or NotImplemented
            Difference when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_sub_ro_to(rval, &self.num, &fast.num)
            _status("sub", status)
            return fast

        # end if

        if isinstance(other, (dssotinum, sotinum, Real)):

            return dssotinum(other, order=self.order).__sub__(self)

        elif _is_real_ndarray(other):

            return _array_binary(_soa_from_numpy(other, 0), self, "sub", False)

        # end if

        return NotImplemented

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __mul__(self, other):
        """
        Multiply by a real or OTI scalar.

        Parameters
        ----------
        other : real or dssotinum or sotinum
            Multiplier.

        Returns
        -------
        dssotinum or NotImplemented
            Product when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_mul_or_to(&self.num, rval, &fast.num)
            _status("mul", status)
            return fast

        # end if

        cdef dssotinum rhs
        cdef dssotinum result

        if isinstance(other, dssotinum):

            rhs = other

        elif isinstance(other, sotinum):

            rhs = dssotinum(other)

        elif isinstance(other, Real):

            result = dssotinum.__new__(dssotinum)
            rval = float(other)
            status = dssoti_mul_or_to(&(<dssotinum>self).num, rval, &result.num)
            _status("mul", status)
            return result

        elif _is_real_ndarray(other):

            return _array_binary(_soa_from_numpy(other, 0), self, "mul", True)

        else:

            return NotImplemented

        # end if

        result = dssotinum.__new__(dssotinum)

        with nogil:

            status = dssoti_mul_oo_to(&(<dssotinum>self).num, &rhs.num, &result.num)

        # end with

        _status("mul", status)
        return result

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rmul__(self, other):
        """
        Multiply a real or sparse scalar by this scalar.

        Parameters
        ----------
        other : real or sotinum
            Left operand.

        Returns
        -------
        dssotinum or NotImplemented
            Product when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_mul_or_to(&self.num, rval, &fast.num)
            _status("mul", status)
            return fast

        # end if

        return self.__mul__(other)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __truediv__(self, other):
        """
        Divide by a real or OTI scalar.

        Parameters
        ----------
        other : real or dssotinum or sotinum
            Denominator.

        Returns
        -------
        dssotinum or NotImplemented
            Quotient when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_div_or_to(&self.num, rval, &fast.num)
            _status("div", status)
            return fast

        # end if

        cdef dssotinum rhs
        cdef dssotinum result

        if isinstance(other, (dssotinum, sotinum, Real)):

            rhs = other if isinstance(other, dssotinum) else dssotinum(other, order=self.order)
            result = dssotinum.__new__(dssotinum)

            with nogil:

                status = dssoti_div_oo_to(&(<dssotinum>self).num, &rhs.num, &result.num)

            # end with

            _status("div", status)
            return result

        elif _is_real_ndarray(other):

            return _array_binary(_soa_from_numpy(other, 0), self, "div", True)

        # end if

        return NotImplemented

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __rtruediv__(self, other):
        """
        Divide a real or sparse scalar by this scalar.

        Parameters
        ----------
        other : real or sotinum
            Numerator.

        Returns
        -------
        dssotinum or NotImplemented
            Quotient when supported.
        """

        cdef dssotinum fast
        cdef double rval
        cdef int status

        if type(other) is float or type(other) is int:

            fast = dssotinum.__new__(dssotinum)
            rval = <double>other
            status = dssoti_div_ro_to(rval, &self.num, &fast.num)
            _status("div", status)
            return fast

        # end if

        if isinstance(other, (dssotinum, sotinum, Real)):

            return dssotinum(other, order=self.order).__truediv__(self)

        elif _is_real_ndarray(other):

            return _array_binary(_soa_from_numpy(other, 0), self, "div", False)

        # end if

        return NotImplemented

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __pow__(self, exponent, modulus=None):
        """
        Raise the scalar to a real or OTI power (an OTI exponent gives ``exp(exponent * log(self))``).

        Parameters
        ----------
        exponent : float or dssotinum or sotinum
            Exponent.
        modulus : None
            Modular exponentiation is unsupported.

        Returns
        -------
        dssotinum or NotImplemented
            Power when supported.
        """

        cdef dssotinum_t res
        cdef double exp_val
        cdef int status

        if modulus is not None:

            return NotImplemented

        # end if

        if isinstance(exponent, (dssotinum, sotinum)):

            return _unary(_unary(self, "log") * exponent, "exp")

        # end if

        if not isinstance(exponent, Real):

            return NotImplemented

        # end if

        exp_val = float(exponent)
        res = dssoti_init()

        with nogil:

            status = dssoti_pow_to(&(<dssotinum>self).num, exp_val, &res)

        # end with

        _dss_ok("pow", status, &res)
        return dssotinum.wrap(res)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def rom_eval(self, bases, deltas, mode="outer", order=None):
        """
        Evaluate the Taylor series (reduced-order model) at real, OTI, or Python-object deltas.

        Supports single points and n-D arrays of perturbations (including mixed real + OTI deltas).
        Returns a Python ``float`` / ``numpy.ndarray`` when all deltas are real, or a
        ``dssotinum`` / ``oarrdss`` when any delta is a diagonal OTI value.

        Parameters
        ----------
        bases : sequence of int or None
            1-based global base labels, or ``None`` to broadcast scalar ``deltas`` to all active
            bases.
        deltas : sequence of scalar/array or scalar
            Perturbation per base.
        mode : {'outer', 'elementwise'}, default 'outer'
            Ignored for scalars (``S_F == ()``).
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

# end class
# --------------------------------------------------------------------------------------------------------
