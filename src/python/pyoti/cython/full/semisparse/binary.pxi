# Binary-operation dispatch and elementwise / direction accessors (Phase 8: full NumPy
# broadcasting, real ndarray support, n-D views/exports).
#
# Indexing, views, exports, matmul and solve live in semisparse/ndarray.pxi.


# ********************************************************************************************************
cdef object _array_binary(oarrss left, object other, str op, bint reverse, object out=None):
    """
    Dispatch an elementwise SoA operation with full NumPy broadcasting and real ndarray support.
    """

    cdef oarrss rhs, soa_out
    cdef oarrss res_obj = None
    cdef ssotinum scalar
    cdef oarrss_t *dst
    cdef bint direct = False
    cdef tuple rshape
    cdef double rval
    cdef bint is_num
    cdef int op_code
    cdef int status = 0

    if op == "add":

        op_code = 0

    elif op == "sub":

        op_code = 1

    elif op == "mul":

        op_code = 2

    else:

        op_code = 3

    # end if

    # Checking the builtin types first avoids the slow abstract-class check (numbers.Real).
    is_num = isinstance(other, (float, int))

    if (not is_num and not isinstance(other, oarrss) and isinstance(other, np.ndarray)
            and _is_real_ndarray(other)):

        other = _soa_from_numpy(other, 0)

    # end if

    if isinstance(other, oarrss):

        rhs = <oarrss>other

        if out is not None:

            if _soa_same_shape(&left.arr, &rhs.arr):

                if _soa_direct_ok_c(out, &left.arr, &left.arr, &rhs.arr):

                    soa_out = <oarrss>out
                    dst = &soa_out.arr
                    direct = True

                # end if

            else:

                try:

                    rshape = np.broadcast_shapes(left.shape, rhs.shape)

                except ValueError:

                    raise ValueError(_ndmsg("operand_bcast", *((rhs.shape, left.shape) if reverse
                                                              else (left.shape, rhs.shape)))) from None

                # end try

                if _soa_direct_ok(out, rshape, &left.arr, &rhs.arr):

                    soa_out = <oarrss>out
                    dst = &soa_out.arr
                    direct = True

                # end if

            # end if

        # end if

        if not direct:

            res_obj = oarrss.__new__(oarrss)
            dst = &res_obj.arr

        # end if

        with nogil:

            if op_code == 0:

                status = oarrss_sum_OO_to(&left.arr, &rhs.arr, dst, _dhl)

            elif op_code == 1:

                if reverse:

                    status = oarrss_sub_OO_to(&rhs.arr, &left.arr, dst, _dhl)

                else:

                    status = oarrss_sub_OO_to(&left.arr, &rhs.arr, dst, _dhl)

                # end if

            elif op_code == 2:

                status = oarrss_mul_OO_to(&left.arr, &rhs.arr, dst, _dhl)

            else:

                if reverse:

                    status = oarrss_div_OO_to(&rhs.arr, &left.arr, dst, _dhl)

                else:

                    status = oarrss_div_OO_to(&left.arr, &rhs.arr, dst, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, (ssotinum, sotinum)):

        scalar = other if isinstance(other, ssotinum) else ssotinum(other)

        if scalar.num.nbases == 0 and scalar.num.trc_order == 0:

            scalar = ssotinum(scalar.num.re, order=left.order)

        # end if

        if out is not None and _soa_direct_ok_c(out, &left.arr, &left.arr, NULL):

            soa_out = <oarrss>out
            dst = &soa_out.arr
            direct = True

        else:

            res_obj = oarrss.__new__(oarrss)
            dst = &res_obj.arr

        # end if

        with nogil:

            if op_code == 0:

                status = oarrss_sum_oO_to(&scalar.num, &left.arr, dst, _dhl)

            elif op_code == 1:

                if reverse:

                    status = oarrss_sub_oO_to(&scalar.num, &left.arr, dst, _dhl)

                else:

                    status = oarrss_sub_Oo_to(&left.arr, &scalar.num, dst, _dhl)

                # end if

            elif op_code == 2:

                status = oarrss_mul_oO_to(&scalar.num, &left.arr, dst, _dhl)

            else:

                if reverse:

                    status = oarrss_div_oO_to(&scalar.num, &left.arr, dst, _dhl)

                else:

                    status = oarrss_div_Oo_to(&left.arr, &scalar.num, dst, _dhl)

                # end if

            # end if

        # end with

    elif is_num or isinstance(other, Real):

        rval = float(other)

        if out is not None and _soa_direct_ok_c(out, &left.arr, &left.arr, NULL):

            soa_out = <oarrss>out
            dst = &soa_out.arr
            direct = True

        else:

            res_obj = oarrss.__new__(oarrss)
            dst = &res_obj.arr

        # end if

        with nogil:

            if op_code == 0:

                status = oarrss_sum_rO_to(rval, &left.arr, dst, _dhl)

            elif op_code == 1:

                if reverse:

                    status = oarrss_sub_rO_to(rval, &left.arr, dst, _dhl)

                else:

                    status = oarrss_sub_Or_to(&left.arr, rval, dst, _dhl)

                # end if

            elif op_code == 2:

                status = oarrss_mul_rO_to(rval, &left.arr, dst, _dhl)

            else:

                if reverse:

                    status = oarrss_div_rO_to(rval, &left.arr, dst, _dhl)

                else:

                    status = oarrss_div_Or_to(&left.arr, rval, dst, _dhl)

                # end if

            # end if

        # end with

    else:

        return NotImplemented

    # end if

    if status == OTI_ERR_SIZE and isinstance(other, oarrss):

        if not direct:

            oarrss_free(&res_obj.arr)

        # end if

        raise ValueError(_ndmsg("operand_bcast", *((other.shape, left.shape) if reverse
                                                  else (left.shape, other.shape))))

    # end if

    if direct:

        _status(op, status)
        return out

    # end if

    _soa_ok(op, status, &res_obj.arr)

    if out is not None:

        return _finish(res_obj, out)

    # end if

    return res_obj

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _aos_binary(arrss left, object other, str op, bint reverse):
    """
    Dispatch AoS elementwise operations with full NumPy broadcasting and real ndarray support.
    """

    cdef arrss rhs
    cdef ssotinum scalar
    cdef arrss_t result
    cdef tuple shape
    cdef double rval
    cdef bint is_num
    cdef int op_code
    cdef int status = 0

    if op == "add":

        op_code = 0

    elif op == "sub":

        op_code = 1

    elif op == "mul":

        op_code = 2

    else:

        op_code = 3

    # end if

    # Checking the builtin types first avoids the slow abstract-class check (numbers.Real).
    is_num = isinstance(other, (float, int))

    if not is_num and _is_real_ndarray(other):

        other = _soa_from_numpy(other, 0).to_aos()

    # end if

    arrss_init_empty(&result)

    if isinstance(other, arrss):

        rhs = other

        if left.shape != rhs.shape:

            try:

                shape = np.broadcast_shapes(tuple(left.shape), tuple(rhs.shape))

            except ValueError:

                shapes = ((tuple(rhs.shape), tuple(left.shape)) if reverse
                          else (tuple(left.shape), tuple(rhs.shape)))
                raise ValueError(_ndmsg("operand_bcast", *shapes)) from None

            # end try

            if tuple(left.shape) != shape:

                left = _aos_gather(left, np.broadcast_to(_aos_grid(left), shape))

            # end if

            if tuple(rhs.shape) != shape:

                rhs = _aos_gather(rhs, np.broadcast_to(_aos_grid(rhs), shape))

            # end if

        # end if

        with nogil:

            if op_code == 0:

                status = arrss_sum_OO_to(&left.arr, &rhs.arr, &result, _dhl)

            elif op_code == 1:

                if reverse:

                    status = arrss_sub_OO_to(&rhs.arr, &left.arr, &result, _dhl)

                else:

                    status = arrss_sub_OO_to(&left.arr, &rhs.arr, &result, _dhl)

                # end if

            elif op_code == 2:

                status = arrss_mul_OO_to(&left.arr, &rhs.arr, &result, _dhl)

            else:

                if reverse:

                    status = arrss_div_OO_to(&rhs.arr, &left.arr, &result, _dhl)

                else:

                    status = arrss_div_OO_to(&left.arr, &rhs.arr, &result, _dhl)

                # end if

            # end if

        # end with

    elif isinstance(other, (ssotinum, sotinum)):

        scalar = other if isinstance(other, ssotinum) else ssotinum(other)

        if scalar.num.nbases == 0 and scalar.num.trc_order == 0:

            scalar = ssotinum(scalar.num.re, order=left.order)

        # end if

        with nogil:

            if op_code == 0:

                status = arrss_sum_oO_to(&scalar.num, &left.arr, &result, _dhl)

            elif op_code == 1:

                if reverse:

                    status = arrss_sub_oO_to(&scalar.num, &left.arr, &result, _dhl)

                else:

                    status = arrss_sub_Oo_to(&left.arr, &scalar.num, &result, _dhl)

                # end if

            elif op_code == 2:

                status = arrss_mul_oO_to(&scalar.num, &left.arr, &result, _dhl)

            else:

                if reverse:

                    status = arrss_div_oO_to(&scalar.num, &left.arr, &result, _dhl)

                else:

                    status = arrss_div_Oo_to(&left.arr, &scalar.num, &result, _dhl)

                # end if

            # end if

        # end with

    elif is_num or isinstance(other, Real):

        rval = float(other)

        with nogil:

            if op_code == 0:

                status = arrss_sum_rO_to(rval, &left.arr, &result, _dhl)

            elif op_code == 1:

                if reverse:

                    status = arrss_sub_rO_to(rval, &left.arr, &result, _dhl)

                else:

                    status = arrss_sub_Or_to(&left.arr, rval, &result, _dhl)

                # end if

            elif op_code == 2:

                status = arrss_mul_rO_to(rval, &left.arr, &result, _dhl)

            else:

                if reverse:

                    status = arrss_div_rO_to(rval, &left.arr, &result, _dhl)

                else:

                    status = arrss_div_Or_to(&left.arr, rval, &result, _dhl)

                # end if

            # end if

        # end with

    else:

        return NotImplemented

    # end if

    _aos_ok(op, status, &result)
    return arrss.wrap(result)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _array_real(object a):
    """
    Return the real parts as a read-only NumPy view (tracked by nd_buffer_t for both SoA and AoS).
    """

    cdef arrss aos

    if isinstance(a, oarrss):

        return _soa_export(<oarrss>a, 0, False)

    # end if

    aos = a
    return nd_to_numpy(arrss_elems(&aos.arr), 0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef np.ndarray _array_get_im(object a, object direction, bint deriv):
    """
    Read one direction of every element of an n-D array as a NumPy copy.
    """

    cdef tuple pair = _direction(direction)
    cdef int64_t block
    cdef tuple shape = tuple(a.shape)
    cdef np.ndarray result
    cdef arrss aos
    cdef double factor = _deriv_factor(pair[0], pair[1]) if deriv else 1.0
    cdef uint64_t i, n

    if isinstance(a, oarrss):

        block = _local_block_idx(&(<oarrss>a).arr, pair[0], pair[1])

        if block < 0:

            return np.zeros(shape, dtype=np.float64)

        # end if

        result = np.array(_soa_export(<oarrss>a, block, False), dtype=np.float64, copy=True)

        if deriv:

            result *= factor

        # end if

        return result

    # end if

    aos = a
    n = arrss_size(&aos.arr)
    result = np.empty(shape, dtype=np.float64)

    for i in range(n):

        result.flat[i] = ssoti_get_item(pair[0], pair[1], &arrss_data(&aos.arr)[i]) * factor

    # end for

    return result

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _array_set_im(object a, object value, object direction, bint deriv) except *:
    """
    Set one direction of every element of an n-D array from a real value or array.
    """

    cdef tuple pair = _direction(direction)
    cdef oarrss soa
    cdef arrss aos
    cdef np.ndarray logical
    cdef np.ndarray[np.uint16_t, ndim=1] labels
    cdef bases_t *lbl_ptr
    cdef bases_t nlbl
    cdef ord_t d_ord
    cdef double factor = _deriv_factor(pair[0], pair[1]) if deriv else 1.0
    cdef uint64_t i, n
    cdef int status

    logical = np.empty(a.shape, dtype=np.float64)
    logical[...] = np.asarray(value, dtype=np.float64) / factor

    if isinstance(a, oarrss):

        soa = a

        if not (oarrss_blocks(&soa.arr).flags & ND_WRITEABLE):

            raise ValueError(_ndmsg("read_only"))

        # end if

        if pair[1] == 0:

            _block_writeable(soa, 0, 0)[...] = logical
            return

        # end if

        labels = np.asarray(sorted(set(_unrank(pair[0], pair[1]))), dtype=np.uint16)
        lbl_ptr = <bases_t *>labels.data
        nlbl = <bases_t>len(labels)
        d_ord = <ord_t>pair[1]

        with nogil:

            status = oarrss_grow_layout(&soa.arr, lbl_ptr, nlbl, d_ord)

        # end with

        _status("set_im", status)
        _block_writeable(soa, pair[0], pair[1])[...] = logical
        oarrss_raise_act(&soa.arr, <ord_t>pair[1])
        return

    # end if

    aos = a

    if not (arrss_elems(&aos.arr).flags & ND_WRITEABLE):

        raise ValueError(_ndmsg("read_only"))

    # end if

    n = arrss_size(&aos.arr)

    for i in range(n):

        status = ssoti_set_item(<coeff_t>logical.flat[i], pair[0], pair[1],
                                &arrss_data(&aos.arr)[i])
        _status("set_im", status)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef list _array_active_bases(object a):
    """
    List the active bases of an array (the union over the elements for AoS).
    """

    cdef arrss aos
    cdef uint64_t index
    cdef bases_t u
    cdef set labels

    if isinstance(a, oarrss):

        return list(a.active_bases)

    # end if

    aos = a
    labels = set()

    for index in range(arrss_size(&aos.arr)):

        for u in range(arrss_data(&aos.arr)[index].nbases):

            labels.add(arrss_data(&aos.arr)[index].p_bases[u])

        # end for

    # end for

    return sorted([int(x) for x in labels])

# end function
# --------------------------------------------------------------------------------------------------------
