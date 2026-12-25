# Direction parsing, raw directions and native status helpers.

import builtins as _builtins
from libc.stdlib cimport malloc, calloc, free
from math import factorial as _factorial
from math import log as _math_log
import pyoti.full.sparse as _sparse_module
from pyoti.full.sparse import set_printoptions as _sparse_set_printoptions


# The C stack tuples hold _MAXORDER_OTI + 1 orders: the limit of every order and direction order.
cdef extern from "oti/comm.h":

    cdef enum:
        _MAXORDER_OTI


# ********************************************************************************************************
cdef inline bint _is_real_ndarray(object obj):
    """
    Return True for a real numeric numpy.ndarray (floating, integer or bool).
    """

    cdef object dt

    if not isinstance(obj, np.ndarray):

        return False

    # end if

    dt = (<np.ndarray>obj).dtype
    return (np.issubdtype(dt, np.floating)
            or np.issubdtype(dt, np.integer)
            or np.issubdtype(dt, np.bool_))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int64_t _local_block_idx(const oarrdss_t *a, uint64_t index, ord_t order):
    """
    Return the local block index of a global direction in ``a``, or -1 if absent.
    """

    cdef bases_t base = 0
    cdef bases_t k = oarrdss_nbases(a)
    cdef const bases_t *pb
    cdef int64_t lo, hi, mid
    cdef bases_t u

    if order == 0:

        return 0 if index == 0 else -1

    # end if

    if order > oarrdss_trc_order(a):

        return -1

    # end if

    if dssoti_global_to_pure_base(<imdir_t>index, order, &base) != 1:

        return -1

    # end if

    if oarrdss_is_dense(a):

        if base == 0 or base > k:

            return -1

        # end if

        u = <bases_t>(base - 1)

    else:

        pb = oarrdss_bases(a)
        lo = 0
        hi = <int64_t>k - 1

        while lo <= hi:

            mid = (lo + hi) // 2

            if pb[mid] < base:

                lo = mid + 1

            elif pb[mid] > base:

                hi = mid - 1

            else:

                u = <bases_t>mid
                return <int64_t>oarrdss_block_index(k, order, u)

            # end if

        # end while

        return -1

    # end if

    return <int64_t>oarrdss_block_index(k, order, u)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _unrank(index, order):
    """
    Return the sorted global base labels of a global direction (index, order).

    Inverse of the colex rank sum(comb(label - 1 + i, i + 1)). It does not read the dhelp tables,
    so it covers every label.

    Parameters
    ----------
    index : int
        Global direction index within its order.
    order : int
        Direction order.

    Returns
    -------
    list of int
        Nondecreasing labels, one per unit of order.

    Examples
    --------
    >>> _unrank(11, 2)
    [2, 5]
    """

    labels = [0] * order
    rest = index

    for i in range(order - 1, -1, -1):

        # Largest c with comb(c, i + 1) <= rest; comb(c, m) >= c - m + 1 bounds c by rest + i.
        low, high = i, i + rest

        while low < high:

            mid = (low + high + 1) // 2

            if comb(mid, i + 1) <= rest:

                low = mid

            else:

                high = mid - 1

            # end if

        # end while

        rest -= comb(low, i + 1)
        labels[i] = low - i + 1

    # end for

    return labels

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
class rawdir:
    """
    A direction given by its raw global (index, order) pair.

    Every function of this module that takes a direction also accepts a ``rawdir``. Use it when
    the index comes from C, from ``pyoti.core.imdir`` or from another numbering step. A plain
    list or tuple always means a list of bases, as in ``pyoti.sparse``, so ``(4, 2)`` is
    ``e([2, 4])`` while ``rawdir(4, 2)`` is the order-2 direction with global index 4, ``e([2, 3])``.

    Parameters
    ----------
    index : int
        Global direction index within its order (the numbering of ``sotinum`` and ``dssotinum``).
    order : int
        Direction order, 0 to 150 (_MAXORDER_OTI). Order 0 is the real part and needs index 0.

    Examples
    --------
    >>> d = rawdir(4, 2)
    >>> d.bases
    (2, 3)
    >>> rawdir.from_direction([2, 3]) == d
    True
    """

    __slots__ = ("_index", "_order")

    # ****************************************************************************************************
    def __init__(self, index, order):
        """
        Validate and store the pair.

        Parameters
        ----------
        index : int
            Global direction index within its order.
        order : int
            Direction order.
        """

        if not isinstance(index, (int, np.integer)) or not isinstance(order, (int, np.integer)):

            raise TypeError("rawdir index and order must be integers")

        # end if

        index, order = int(index), int(order)

        if not 0 <= order <= _MAXORDER_OTI:

            raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))

        # end if

        if not 0 <= index <= 2**64 - 1 or (order == 0 and index != 0):

            raise ValueError("rawdir index out of range for its order")

        # end if

        if order > 0 and _unrank(index, order)[-1] > 65535:

            raise ValueError("rawdir index needs a base label above 65535")

        # end if

        self._index = index
        self._order = order

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @classmethod
    def from_direction(cls, direction):
        """
        Build the raw pair of a direction written in any pyoti.sparse format.

        Parameters
        ----------
        direction : int or list or tuple
            Direction in any pyoti.sparse format, or a rawdir.

        Returns
        -------
        rawdir
            The same direction as a raw pair.

        Examples
        --------
        >>> rawdir.from_direction([[1, 2]])
        rawdir(0, 2)
        """

        return cls(*_direction(direction))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def index(self):
        """
        Return the global direction index.

        Returns
        -------
        int
            Index within the direction's order.

        Examples
        --------
        >>> rawdir(4, 2).index
        4
        """

        return self._index

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def order(self):
        """
        Return the direction order.

        Returns
        -------
        int
            Order.

        Examples
        --------
        >>> rawdir(4, 2).order
        2
        """

        return self._order

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @property
    def bases(self):
        """
        Return the sorted base labels of the direction.

        Returns
        -------
        tuple of int
            One label per unit of order; empty for the real part.

        Examples
        --------
        >>> rawdir(0, 2).bases
        (1, 1)
        """

        return tuple(_unrank(self._index, self._order))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __eq__(self, other):
        """
        Compare two raw directions.

        Parameters
        ----------
        other : object
            Object to compare.

        Returns
        -------
        bool
            True when both index and order match.

        Examples
        --------
        >>> rawdir(1, 2) == rawdir(1, 2)
        True
        """

        if not isinstance(other, rawdir):

            return NotImplemented

        # end if

        return self._index == other._index and self._order == other._order

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __hash__(self):
        """
        Hash the pair.

        Returns
        -------
        int
            Hash of (index, order).

        Examples
        --------
        >>> hash(rawdir(1, 2)) == hash((1, 2))
        True
        """

        return hash((self._index, self._order))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __repr__(self):
        """
        Show the pair.

        Returns
        -------
        str
            For example ``rawdir(4, 2)``.

        Examples
        --------
        >>> rawdir(4, 2)
        rawdir(4, 2)
        """

        return f"rawdir({self._index}, {self._order})"

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _direction(object direction):
    """
    Resolve a human direction exactly as pyoti.sparse does (a tuple is a list of bases), or a rawdir.

    Parameters
    ----------
    direction : object
        Base label, list or tuple of bases (including exponent pairs such as [[1, 2]]), or a
        rawdir holding a raw (index, order) pair.

    Returns
    -------
    tuple
        Global direction index and order.
    """

    cdef object pair
    cdef list expanded

    # A raw (index, order) pair was validated when the rawdir was built.
    if isinstance(direction, rawdir):

        return direction.index, direction.order

    # end if

    expanded = _expand_direction(direction)

    if len(expanded) > _MAXORDER_OTI or any(base < 1 or base > 65535 for base in expanded):

        raise ValueError("direction order or basis label out of range")

    # end if

    pair = (_builtins.sum(comb(base - 1 + i, i + 1) for i, base in enumerate(expanded)),
            len(expanded))

    if not (0 <= pair[0] <= 2**64 - 1):

        raise ValueError("direction index out of range")

    # end if

    return int(pair[0]), int(pair[1])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef list _bases(object bases):
    """
    Validate sorted active base labels without silently changing their order.

    Parameters
    ----------
    bases : object
        Iterable of distinct one-based global base labels.

    Returns
    -------
    list
        Validated labels.
    """

    cdef list labels = list(bases)

    if len(labels) > 65535 or any(not isinstance(x, int) or x < 1 or x > 65535
                                 for x in labels):

        raise ValueError("bases must contain labels from 1 through 65535")

    # end if

    if labels != sorted(set(labels)):

        raise ValueError("bases must be strictly increasing and unique")

    # end if

    return labels

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _status(str operation, int status) except *:
    """
    Translate native statuses into Python exceptions.

    Parameters
    ----------
    operation : str
        Name of the failing operation.
    status : int
        Native ``OTI_ERR_*`` / ``OTI_LINALG_ERR_*`` error code, or a positive LAPACK ``info``.
    """

    if status == 0:

        return

    elif status > 0:

        raise np.linalg.LinAlgError(_ndmsg("linalg_singular"))

    elif status == OTI_ERR_SIZE:

        raise ValueError("{}: incompatible shape or LAPACK dimension overflow".format(operation))

    elif status == OTI_ERR_MEMORY:

        raise MemoryError("{}: allocation failed or the size is too large".format(operation))

    elif status == OTI_ERR_PIVOT:

        raise ValueError("{}: invalid pivot index".format(operation))

    elif status == OTI_ERR_INDEX:

        raise IndexError("{}: index, direction or order out of range".format(operation))

    elif status == OTI_ERR_ARGUMENT:

        raise ValueError("{}: invalid argument".format(operation))

    elif status == OTI_ERR_BUSY:

        raise BufferError(_GROWTH_ERROR)

    elif status == OTI_ERR_READONLY:

        raise ValueError(_ndmsg("read_only"))

    elif status == OTI_ERR_SHAPE or status == OTI_ERR_LAYOUT:

        raise ValueError("{}: {}".format(operation, oti_status_string(status).decode()))

    elif status == OTI_ERR_DTYPE:

        raise TypeError("{}: {}".format(operation, oti_status_string(status).decode()))

    elif status == OTI_ERR_CONVERGE or status == OTI_ERR_NOTPD:

        raise np.linalg.LinAlgError("{}: {}".format(operation, oti_status_string(status).decode()))

    # end if

    raise RuntimeError("{}: native status {}".format(operation, status))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _soa_ok(str operation, int status, oarrdss_t *result) except *:
    """
    Release a temporary SoA result and raise when a native call failed.
    """

    if status != 0:

        oarrdss_free(result)
        _status(operation, status)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _aos_ok(str operation, int status, arrdss_t *result) except *:
    """
    Release a temporary AoS result and raise when a native call failed.
    """

    if status != 0:

        arrdss_free(result)
        _status(operation, status)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _dss_ok(str operation, int status, dssotinum_t *result) except *:
    """
    Release a temporary scalar result and raise when a native call failed.
    """

    if status != 0:

        dssoti_free(result)
        _status(operation, status)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def imdir(hum_dir):
    """
    Resolve a human direction into its raw global pair, as ``pyoti.sparse.imdir`` does.

    Parameters
    ----------
    hum_dir : int or list or tuple or rawdir
        Direction in any pyoti.sparse format, or a rawdir.

    Returns
    -------
    list
        Global direction index and order, ``[index, order]``.
    """

    cdef tuple pair = _direction(hum_dir)
    return [pair[0], pair[1]]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef double _deriv_factor(uint64_t index, ord_t order):
    """
    Return the factor that turns a coefficient into a derivative (product of exponent factorials).

    Parameters
    ----------
    index : int
        Global direction index within its order.
    order : int
        Direction order.

    Returns
    -------
    float
        Product over the bases of the direction of the factorial of their exponent.
    """

    cdef double result = 1.0
    cdef int run = 0
    cdef object previous = None

    for label in _unrank(index, order):

        if label == previous:

            run += 1

        else:

            run = 1
            previous = label

        # end if

        result *= run

    # end for

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _soa_blocks(oarrdss value):
    """
    Return all coefficient blocks of a SoA array as one writable (nblocks, size) NumPy view.

    The view keeps the array alive. Growing the array afterwards may reallocate its buffer and
    invalidates outstanding views.

    Parameters
    ----------
    value : oarrdss
        Source array.

    Returns
    -------
    numpy.ndarray
        Shape (1 + number of imaginary directions, nrows * ncols), sharing native memory.
    """

    cdef np.npy_intp dims[2]
    cdef np.ndarray flat
    cdef uint64_t nblocks = 1 + <uint64_t>oarrdss_nbases(&value.arr) * <uint64_t>oarrdss_trc_order(&value.arr)

    if oarrdss_size(&value.arr) == 0 or oarrdss_data(&value.arr) == NULL:

        return np.zeros((nblocks, oarrdss_size(&value.arr)), dtype=np.float64)

    # end if

    dims[0] = nblocks
    dims[1] = oarrdss_size(&value.arr)
    flat = np.PyArray_SimpleNewFromData(2, dims, np.NPY_DOUBLE, <void *>oarrdss_data(&value.arr))
    np.set_array_base(flat, value)
    return flat

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _base_positions(const bases_t *big, bases_t nbig, const bases_t *small, bases_t nsmall):
    """
    Locate every base of a sorted subset inside a sorted superset.

    Parameters
    ----------
    big : bases_t *
        Sorted superset labels.
    nbig : int
        Superset size.
    small : bases_t *
        Sorted subset labels; every one must appear in the superset.
    nsmall : int
        Subset size.

    Returns
    -------
    numpy.ndarray
        uint16 positions of the subset labels inside the superset.
    """

    cdef np.ndarray[np.uint16_t, ndim=1] pos = np.zeros(nsmall, dtype=np.uint16)
    cdef bases_t i, j = 0

    for i in range(nsmall):

        while j < nbig and big[j] < small[i]:

            j += 1

        # end while

        pos[i] = j

    # end for

    return pos

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _raise_soa_order(oarrdss value, ord_t order) except *:
    """
    Raise the truncation order of a SoA array in place, zero-extending every entry.

    Parameters
    ----------
    value : oarrdss
        Array to grow.
    order : int
        Requested truncation order; nothing happens when the array already has it.
    """

    cdef int status

    if order > oarrdss_trc_order(&value.arr):

        with nogil:

            status = oarrdss_grow_layout(&value.arr, oarrdss_bases(&value.arr),
                                        oarrdss_nbases(&value.arr), order)

        # end with

        _status("reserve", status)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bint _out_fits(tuple out_shape, tuple shape):
    """
    Whether an ``out`` of a shape may receive a result of another shape (exact, or rule S1b).

    Parameters
    ----------
    out_shape : tuple
        Logical shape of ``out``.
    shape : tuple
        Logical shape of the result.

    Returns
    -------
    bool
        True for equal shapes, or when ``out_shape`` is ``shape`` with extra leading extent-1 axes.
    """

    cdef Py_ssize_t extra = len(out_shape) - len(shape)

    return extra >= 0 and out_shape[extra:] == shape and all(n == 1 for n in out_shape[:extra])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bint _soa_is_f_compact(oarrdss_t *a):
    """
    Whether a SoA array's blocks are contiguous Fortran-ordered (blocks slowest, rows fastest).
    """

    cdef ndarr_t *b = oarrdss_blocks(a)
    cdef uint64_t nr = oarrdss_nrows(a)
    cdef uint64_t nc = oarrdss_ncols(a)
    cdef uint64_t m = nr * nc

    if m == 0:

        return True

    # end if

    if (nr > 1 and b.strides[1] != 1) or (nc > 1 and b.strides[2] != <int64_t>nr):

        return False

    # end if

    if b.shape[0] > 1 and b.strides[0] != <int64_t>m:

        return False

    # end if

    return True

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bint _soa_has_extra_bases(oarrdss out, const oarrdss_t *a, const oarrdss_t *b):
    """
    Whether ``out`` holds active bases not present in operand(s) ``a`` (and optional ``b``).
    """

    cdef const bases_t *ob = oarrdss_bases(&out.arr)
    cdef bases_t ok = oarrdss_nbases(&out.arr)
    cdef const bases_t *ab = oarrdss_bases(a)
    cdef bases_t ak = oarrdss_nbases(a)
    cdef const bases_t *bb = oarrdss_bases(b) if b != NULL else NULL
    cdef bases_t bk = oarrdss_nbases(b) if b != NULL else 0
    cdef bases_t i, j = 0, l = 0
    cdef bases_t lbl

    for i in range(ok):

        lbl = ob[i]

        while j < ak and ab[j] < lbl:

            j += 1

        # end while

        if j < ak and ab[j] == lbl:

            continue

        # end if

        if bb != NULL:

            while l < bk and bb[l] < lbl:

                l += 1

            # end while

            if l < bk and bb[l] == lbl:

                continue

            # end if

        # end if

        return True

    # end for

    return False

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef oarrdss _soa_out_target(oarrdss out, tuple rshape):
    """
    Validate a SoA ``out=`` holder against a result shape (rule S1b) and return the write target.
    """

    cdef tuple oshape = out.shape
    cdef int32_t extra = len(oshape) - len(rshape)

    if extra < 0 or oshape[extra:] != rshape or any(x != 1 for x in oshape[:extra]):

        raise ValueError(_ndmsg("out_shape", tuple(oshape), tuple(rshape)))

    # end if

    if not (oarrdss_blocks(&out.arr).flags & ND_WRITEABLE):

        raise ValueError(_ndmsg("read_only"))

    # end if

    return out if extra == 0 else out[(0,) * extra + (Ellipsis,)]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _bases_to_buf(object bases, bases_t *buf, int cap) except -1:
    """
    Validate a small tuple or list of int base labels straight into ``buf`` without Python
    temporaries. Returns ``-2`` when the caller should fall back to ``_bases``.
    """

    cdef Py_ssize_t i, n
    cdef object item
    cdef long v, prev = 0

    if type(bases) is tuple:

        n = len(<tuple>bases)

    elif type(bases) is list:

        n = len(<list>bases)

    else:

        return -2

    # end if

    if n == 0:

        return 0

    # end if

    if n > cap:

        return -2

    # end if

    for i in range(n):

        item = bases[i]

        if type(item) is not int:

            return -2

        # end if

        if item < 1 or item > 65535:

            raise ValueError("bases must contain labels from 1 through 65535")

        # end if

        v = <long>item

        if i > 0 and v <= prev:

            raise ValueError("bases must be strictly increasing and unique")

        # end if

        buf[i] = <bases_t>v
        prev = v

    # end for

    return <int>n

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef inline bint _soa_same_shape(const oarrdss_t *a, const oarrdss_t *b) noexcept nogil:
    """
    Whether two SoA arrays have identical element shapes (zero Python allocation).
    """

    cdef int32_t d, nd = oarrdss_ndim(a)

    if nd != oarrdss_ndim(b):

        return False

    # end if

    for d in range(nd):

        if oarrdss_shape(a, d) != oarrdss_shape(b, d):

            return False

        # end if

    # end for

    return True

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef inline bint _soa_direct_ok_c(object out, const oarrdss_t *ref, const oarrdss_t *a,
                                  const oarrdss_t *b):
    """
    Whether a C ``_to`` function can write directly into ``out`` (matching ``ref``'s shape in C).
    """

    cdef oarrdss soa_out

    if not isinstance(out, oarrdss):

        return False

    # end if

    soa_out = <oarrdss>out

    if not _soa_same_shape(&soa_out.arr, ref):

        return False

    # end if

    if not (oarrdss_blocks(&soa_out.arr).flags & ND_WRITEABLE):

        return False

    # end if

    if oarrdss_is_shared(&soa_out.arr):

        return False

    # end if

    if _soa_has_extra_bases(soa_out, a, b):

        return False

    # end if

    return True

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef bint _soa_direct_ok(object out, tuple rshape, const oarrdss_t *a, const oarrdss_t *b):
    """
    Whether a C ``_to`` function can write directly into ``out`` without losing reservations.
    """

    cdef oarrdss soa_out

    if not isinstance(out, oarrdss):

        return False

    # end if

    soa_out = <oarrdss>out

    if soa_out.shape != rshape:

        return False

    # end if

    if not (oarrdss_blocks(&soa_out.arr).flags & ND_WRITEABLE):

        return False

    # end if

    if oarrdss_is_shared(&soa_out.arr):

        return False

    # end if

    if _soa_has_extra_bases(soa_out, a, b):

        return False

    # end if

    return True

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef int _soa_store_out(oarrdss out, oarrdss result) except -1:
    """
    Write ``result`` into ``out`` in place via ``oarrdss_assign_to``.
    """

    cdef oarrdss target = _soa_out_target(out, result.shape)
    cdef int status

    with nogil:

        status = oarrdss_assign_to(&result.arr, &target.arr)

    # end with

    _status("out", status)
    return 0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _assign_out(object out, object result):
    """
    Store a freshly computed result into a caller-provided ``out`` holder.
    """

    cdef dssotinum_t stmp
    cdef arrdss_t btmp
    cdef arrdss aos_out, aos_res
    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef int32_t d, ndim
    cdef tuple oshape

    if isinstance(out, dssotinum) and isinstance(result, dssotinum):

        stmp = (<dssotinum>out).num
        (<dssotinum>out).num = (<dssotinum>result).num
        (<dssotinum>result).num = stmp
        return out

    # end if

    if isinstance(out, oarrdss) and isinstance(result, arrdss):

        result = result.to_soa()

    elif isinstance(out, arrdss) and isinstance(result, oarrdss):

        result = result.to_aos()

    # end if

    if isinstance(out, oarrdss) and isinstance(result, oarrdss):

        _soa_store_out(<oarrdss>out, <oarrdss>result)
        return out

    # end if

    if isinstance(out, arrdss) and isinstance(result, arrdss):

        oshape = out.shape

        if not _out_fits(oshape, result.shape):

            raise ValueError(_ndmsg("out_shape", oshape, result.shape))

        # end if

        aos_out = out
        aos_res = result

        if not (arrdss_elems(&aos_out.arr).flags & ND_WRITEABLE):

            raise ValueError(_ndmsg("read_only"))

        # end if

        ndim = len(oshape)

        for d in range(ndim):

            dims[d] = oshape[d]

        # end for

        if arrdss_ndim(&aos_res.arr) != ndim or aos_res.shape != oshape:

            _status("out", arrdss_reshape(ndim, dims, &aos_res.arr))

        # end if

        btmp = aos_out.arr
        aos_out.arr = aos_res.arr
        aos_res.arr = btmp
        return out

    # end if

    raise TypeError("out must be a diagonal holder of the same kind as the result")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _finish(object result, object out):
    """
    Return a result, or store it in ``out`` when a holder was given.

    Parameters
    ----------
    result : object
        Computed result.
    out : object
        Optional holder.

    Returns
    -------
    object
        ``result`` when ``out`` is None, otherwise ``out`` itself (rule S1b and C4: the holder,
        never None).
    """

    if out is None:

        return result

    # end if

    if isinstance(out, _dssfe) or isinstance(result, _dssfe):

        _fe_store(result, out)
        return out

    # end if

    _assign_out(out, result)
    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _process_shape(object shape):
    """
    Turn a shape argument into (rows, columns) the way pyoti.sparse does; an int is a column.

    Parameters
    ----------
    shape : int or tuple of int
        Length of a column vector, or one or two dimensions.

    Returns
    -------
    tuple
        Number of rows and columns.
    """

    cdef object dims

    if isinstance(shape, (int, np.integer)):

        dims = (int(shape), 1)

    elif len(shape) == 1:

        dims = (int(shape[0]), 1)

    elif len(shape) == 2:

        dims = (int(shape[0]), int(shape[1]))

    else:

        raise ValueError("Can't create a matrix with more than 2 dimensions.")

    # end if

    if dims[0] < 0 or dims[1] < 0:

        raise ValueError("shape must contain nonnegative rows and columns")

    # end if

    return dims

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef dssotinum _as_scalar(object value, ord_t order):
    """
    Convert a real, sparse scalar or diagonal scalar into an dssotinum.

    Parameters
    ----------
    value : float or sotinum or dssotinum
        Source value.
    order : int
        Truncation order used when ``value`` is real.

    Returns
    -------
    dssotinum
        The scalar itself when it already is one, otherwise a new scalar.
    """

    if isinstance(value, dssotinum):

        return value

    # end if

    return dssotinum(value, order=order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef dssotinum _soa_sum_all(oarrdss value):
    """
    Add every element of a SoA array into one diagonal scalar.

    Parameters
    ----------
    value : oarrdss
        Array to reduce.

    Returns
    -------
    dssotinum
        Sum of all elements, over the array's active set.
    """

    cdef np.ndarray[np.float64_t, ndim=1] sums = _soa_blocks(value).sum(axis=1)
    cdef dssotinum_t total = dssoti_create_empty(oarrdss_bases(&value.arr), oarrdss_nbases(&value.arr),
                                               oarrdss_trc_order(&value.arr))
    cdef size_t i
    cdef size_t nimag = <size_t>oarrdss_nbases(&value.arr) * <size_t>oarrdss_trc_order(&value.arr)
    cdef double *sptr = <double *>sums.data

    if total.flag == 0:

        _status("sum", OTI_ERR_MEMORY)

    # end if

    with nogil:

        total.re = sptr[0]

        for i in range(nimag):

            total.p_im[i] = sptr[i + 1]

        # end for

        total.act_order = oarrdss_act_order(&value.arr)

    # end with

    return dssotinum.wrap(total)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef dssotinum _extract_scalar(dssotinum value, uint64_t index, ord_t order, bint deriv):
    """
    Collect the coefficients of a scalar that are multiples of a direction.

    Every direction ``d + r`` of the scalar becomes direction ``r`` of the result, so the result has
    the truncation order of the scalar minus ``order``. With ``deriv`` the coefficients are scaled
    so that the result holds the derivatives of the scalar along ``d + r`` divided by those of
    ``r``, like ``pyoti.sparse``.

    Parameters
    ----------
    value : dssotinum
        Source scalar.
    index : int
        Global index of the direction ``d``.
    order : int
        Order of the direction ``d``.
    deriv : bool
        Scale the coefficients as derivatives instead of raw coefficients.

    Returns
    -------
    dssotinum
        Extracted scalar.
    """

    cdef dssotinum_t *num = &value.num
    cdef bases_t k = num.nbases
    cdef bases_t base = 0
    cdef int64_t u = -1
    cdef bases_t ui
    cdef dssotinum_t res
    cdef ord_t p, r, trc_out
    cdef double coef, fact_q, scale

    if order == 0:

        return dssotinum.wrap(dssoti_copy(num))

    # end if

    if order > num.act_order:

        return dssotinum.wrap(dssoti_create_r(0.0, 0))

    # end if

    if dssoti_global_to_pure_base(<imdir_t>index, order, &base) != 1:

        return dssotinum.wrap(dssoti_create_r(0.0, num.trc_order - order))

    # end if

    for ui in range(k):

        if num.p_bases[ui] == base:

            u = <int64_t>ui
            break

        # end if

    # end for

    if u < 0:

        return dssotinum.wrap(dssoti_create_r(0.0, num.trc_order - order))

    # end if

    trc_out = num.trc_order - order
    res = dssoti_create_empty(num.p_bases, k, trc_out)

    if res.flag == 0:

        _status("extract", OTI_ERR_MEMORY)

    # end if

    fact_q = 1.0

    if deriv:

        for p in range(2, order + 1):

            fact_q *= <double>p

        # end for

    # end if

    coef = num.p_im[dssoti_im_index(k, order, <bases_t>u)]
    res.re = coef * fact_q if deriv else coef
    scale = fact_q

    for r in range(1, trc_out + 1):

        if order + r > num.act_order:

            break

        # end if

        if deriv:

            scale *= <double>(order + r) / <double>r

        # end if

        coef = num.p_im[dssoti_im_index(k, <ord_t>(order + r), <bases_t>u)]
        res.p_im[dssoti_im_index(k, r, <bases_t>u)] = coef * scale if deriv else coef

    # end for

    res.act_order = num.act_order - order
    return dssotinum.wrap(res)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef tuple _raw_key(object key):
    """
    Read a raw (index, order) direction key the way ``pyoti.sparse`` scalars do.

    Parameters
    ----------
    key : list or tuple or rawdir
        Global direction index and order, or a rawdir.

    Returns
    -------
    tuple
        Global index and order.
    """

    if isinstance(key, rawdir):

        return key.index, key.order

    # end if

    if isinstance(key, (list, tuple)) and len(key) == 2 and all(
        isinstance(x, (int, np.integer)) for x in key
    ):

        return rawdir(key[0], key[1]).index, rawdir(key[0], key[1]).order

    # end if

    raise TypeError("expected a raw direction [index, order] or a rawdir")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def set_printoptions(float_format="g", terms_print=4):
    """
    Set how OTI numbers are printed, with the arguments of ``pyoti.sparse.set_printoptions``.

    Diagonal numbers and arrays print through their sparse representation, so this forwards to
    the sparse setting (and changes it for ``pyoti.sparse`` as well). Call it with no arguments to
    restore the defaults.

    Parameters
    ----------
    float_format : str
        Format specification of the coefficients.
    terms_print : int
        Number of terms printed; -1 prints all of them.
    """

    _sparse_set_printoptions(float_format, terms_print)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef str _scalar_text(dssotinum value):
    """
    Format a scalar the way ``str(pyoti.sparse.sotinum)`` does, with plain Python integers.

    The float format and the number of printed terms are those of ``set_printoptions``; terms are
    the nonzero coefficients in increasing order and direction, and the real part counts as one.

    Parameters
    ----------
    value : dssotinum
        Scalar to format.

    Returns
    -------
    str
        Text such as ``2 + 1 * e([1]) + 3 * e([[1,2],3])``.
    """

    cdef dssotinum_t *num = &value.num
    cdef str float_format = _sparse_module.floatFormat
    cdef object limit = _sparse_module.termsPrint
    cdef list terms = []
    cdef list labels
    cdef ord_t p
    cdef bases_t u
    cdef double coefficient
    cdef int printed = 0
    cdef int position
    cdef bint dots = False
    cdef str body = ""
    cdef str text
    cdef object base

    if num.re != 0:

        body += ("%" + float_format) % num.re
        printed += 1

    # end if

    for p in range(1, num.act_order + 1):

        for u in range(num.nbases):

            coefficient = num.p_im[dssoti_im_index(num.nbases, p, u)]

            if coefficient != 0.0:

                terms.append((p, u, coefficient))

            # end if

        # end for

    # end for

    for position in range(len(terms)):

        p, u, coefficient = terms[position]
        base = int(num.p_bases[u])

        if p == 1:

            labels = [base]

        else:

            labels = [[base, p]]

        # end if

        text = ("%+" + float_format) % coefficient
        body += " " + text[0] + " " + text[1:] + " * e(" + str(labels).replace(" ", "") + ")"
        printed += 1

        if printed == limit:

            dots = position < len(terms) - 1
            break

        # end if

    # end for

    if dots:

        body += " + ... "

    # end if

    if printed == 0:

        body += ("%" + float_format) % num.re

    # end if

    return body

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef str _array_text(object value):
    """
    Format an array the way ``str(pyoti.sparse.matso)`` does: one line per element, by columns,
    under a header with the array's own type name (``oarrdss<`` / ``arrdss<``, not ``matso<``).

    Parameters
    ----------
    value : oarrdss or arrdss
        Array to format.

    Returns
    -------
    str
        Text with the header ``oarrdss< shape: (r, c),`` (or ``arrdss<``) and ``(i,j) element`` lines.
    """

    cdef tuple shape = value.shape
    cdef uint64_t nrows = shape[0] if len(shape) > 0 else 1
    cdef uint64_t ncols = shape[1] if len(shape) > 1 else 1
    cdef uint64_t i, j
    cdef str out = type(value).__name__ + "< shape: " + str(value.shape) + ", \n"

    # An empty array has no entries and so no "Column" headers either.
    for j in range(ncols if nrows > 0 else 0):

        out += " - Column " + str(j) + "\n"

        for i in range(nrows):

            out += "({0:d},{1:d}) ".format(i, j) + str(
                value[i, j] if len(shape) == 2 else (value[i] if len(shape) == 1 else value[()])) + "\n"

        # end for

    # end for

    return out + ">"

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _get_order_blocks(oarrdss arr, int order):
    """
    Return a copy of all order-``order`` coefficient blocks as a float64 array of shape
    ``(N_p, *arr.shape)``.
    """

    cdef bases_t nb = oarrdss_nbases(&arr.arr)
    cdef ord_t trc = oarrdss_trc_order(&arr.arr)
    cdef ord_t act = oarrdss_act_order(&arr.arr)
    cdef uint64_t np_dirs, start, size
    cdef tuple shape = arr.shape
    cdef object full, out_arr

    if order < 0 or order > <int>trc:

        raise ValueError("_get_order_blocks: order {} out of range [0, {}]".format(order, trc))

    # end if

    np_dirs = 1 if order == 0 else oarrdss_nbases(&arr.arr)
    size = oarrdss_size(&arr.arr)

    if order > <int>act or size == 0 or oarrdss_data(&arr.arr) == NULL:

        return np.zeros((np_dirs,) + shape, dtype=np.float64)

    # end if

    start = oarrdss_order_offset(oarrdss_nbases(&arr.arr), <ord_t>order)
    full = nd_to_numpy(oarrdss_blocks(&arr.arr), 1)
    out_arr = np.array(full[start:start + np_dirs], dtype=np.float64, copy=True)
    del full
    return out_arr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _set_order_blocks(oarrdss arr, int order, object values):
    """
    Write all order-``order`` coefficient blocks from a float64 array of shape
    ``(N_p, *arr.shape)`` and advance ``act_order`` if needed.
    """

    cdef bases_t nb = oarrdss_nbases(&arr.arr)
    cdef ord_t trc = oarrdss_trc_order(&arr.arr)
    cdef uint64_t np_dirs, start, size
    cdef tuple shape = arr.shape
    cdef object vals
    cdef object full

    if order < 0 or order > <int>trc:

        raise ValueError("_set_order_blocks: order {} out of range [0, {}]".format(order, trc))

    # end if

    if oarrdss_is_view(&arr.arr):

        raise ValueError("_set_order_blocks: cannot write into a view")

    # end if

    np_dirs = 1 if order == 0 else oarrdss_nbases(&arr.arr)
    vals = np.asarray(values, dtype=np.float64)

    if vals.shape != (np_dirs,) + shape:

        raise ValueError("_set_order_blocks: expected shape {}, got {}".format(
            (np_dirs,) + shape, vals.shape))

    # end if

    size = oarrdss_size(&arr.arr)

    if size == 0 or oarrdss_data(&arr.arr) == NULL:

        return

    # end if

    start = oarrdss_order_offset(oarrdss_nbases(&arr.arr), <ord_t>order)
    full = nd_to_numpy(oarrdss_blocks(&arr.arr), 1)
    full[start:start + np_dirs] = vals
    del full

    if order > <int>oarrdss_act_order(&arr.arr):

        oarrdss_set_act_order(&arr.arr, <ord_t>order)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------
