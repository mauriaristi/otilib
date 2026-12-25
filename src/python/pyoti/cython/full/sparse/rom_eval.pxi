# Unified Taylor-series (ROM) evaluation for pyoti.sparse (PLAN-rom_eval-optim.md, Phase 3).
#
# Replaces sotinum.rom_eval, sotinum.rom_eval_array, sotinum.rom_eval_object, and matso.rom_eval
# with a single rom_eval(bases, deltas, mode='outer', order=None) backed by the shared C engine in
# liboti.


# ********************************************************************************************************
cdef object _sp_rom_nd_to_numpy(ndarr_t *src):
    """
    Convert a compact retained ``ndarr_t`` to a Python ``float`` (0-D) or ``np.ndarray``, then
    release ``src``.
    """

    cdef object out
    cdef tuple shp
    cdef int32_t d
    cdef np.ndarray arr

    if src.ndim == 0:
        out = float(nd_f64(src)[0])
        nd_release(src)
        return out

    shp = tuple([src.shape[d] for d in range(src.ndim)])
    if (src.flags & ND_F_CONTIG) and not (src.flags & ND_C_CONTIG):
        arr = np.empty(shp, dtype=np.float64, order="F")
    else:
        arr = np.empty(shp, dtype=np.float64, order="C")

    if arr.size > 0:
        memcpy(arr.data, src.data, <size_t>arr.size * sizeof(coeff_t))

    nd_release(src)
    return arr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef void _sp_rom_wrap_real_delta(object obj, coeff_t *scalar_slot, ndarr_t *desc, list keep):
    """
    Wrap a real scalar or real ``np.ndarray`` into a temporary ``ndarr_t`` descriptor, retaining
    any newly materialized contiguous array in ``keep``.
    """

    cdef np.ndarray arr
    cdef int64_t dims[OTI_ND_MAXDIM]
    cdef int64_t strides[OTI_ND_MAXDIM]
    cdef int32_t d, ndim

    nd_init_empty(desc)

    if not isinstance(obj, np.ndarray):
        scalar_slot[0] = <coeff_t>float(obj)
        _nd_status("rom_eval", nd_wrap_trusted(<void *>scalar_slot, OTI_F64, 0, NULL, NULL, 0, desc))
        return

    arr = np.asarray(obj, dtype=np.float64)
    ndim = arr.ndim
    if ndim > OTI_ND_MAXDIM:
        raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", OTI_ND_MAXDIM))

    if any(st % 8 != 0 for st in (<object>arr).strides):
        arr = arr.copy(order="C")

    keep.append(arr)
    for d in range(ndim):
        dims[d] = arr.shape[d]
        strides[d] = arr.strides[d] // 8

    _nd_status("rom_eval", nd_wrap_trusted(<void *>arr.data if arr.size > 0 else NULL,
                                           OTI_F64, ndim, dims, strides, 0, desc))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _sp_rom_check_status(int status, str mode):
    """
    Translate C ``rom_eval`` error statuses into Python exceptions.
    """

    if status == OTI_OK:
        return None
    if status == OTI_ERR_SHAPE:
        raise ValueError("rom_eval: incompatible delta or operand shapes for mode='{0}'".format(mode))
    if status == OTI_ERR_DTYPE:
        raise TypeError("rom_eval: real delta arrays must have a real numeric dtype")
    if status == OTI_ERR_INDEX:
        raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))
    if status == OTI_ERR_ARGUMENT:
        raise ValueError("rom_eval: invalid bases, mode, or argument")
    _nd_status("rom_eval", status)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _sp_rom_eval_scalar_object(const sotinum_t *num, dict lookup):
    """
    Pruned colex-recurrence fallback for one ``sotinum_t`` with arbitrary Python-object deltas.
    """

    cdef ssotinum_t ss = ssoti_init()
    cdef bases_t keep_stk[64]
    cdef bases_t *keep_ptr = keep_stk
    cdef Py_ssize_t n_keep = 0, i
    cdef bases_t k, u, k_eff
    cdef ord_t top, p
    cdef uint64_t off_eff, dst, idx, nprev
    cdef uint64_t map_stk[512]
    cdef bases_t pos_stk[64]
    cdef bases_t *pos_ptr = pos_stk
    cdef uint64_t *im_map = NULL
    cdef ndir_t n_im = 0
    cdef coeff_t coeff
    cdef list eff_deltas = [], pos_eff = [], prev, cur, nz_keys = []
    cdef object key, dv, res, m
    cdef int status

    res = num.re
    if num.act_order == 0 or len(lookup) == 0:
        return res

    for key, dv in lookup.items():
        if not (isinstance(dv, Real) and not isinstance(dv, complex) and float(dv) == 0.0):
            nz_keys.append(key)

    n_keep = len(nz_keys)
    if n_keep == 0:
        return res

    if n_keep > 64:
        keep_ptr = <bases_t *>malloc(<size_t>n_keep * sizeof(bases_t))
        if keep_ptr == NULL:
            raise MemoryError("rom_eval: allocation failed")

    for i in range(n_keep):
        keep_ptr[i] = <bases_t>nz_keys[i]

    try:
        status = ssoti_from_soti_pruned(num, keep_ptr, <bases_t>n_keep, &ss, dhl)
        _sp_rom_check_status(status, "outer")

        k = ss.nbases
        top = min(ss.act_order, ss.trc_order)
        if top == 0 or k == 0:
            return res

        for u in range(k):
            b = ss.p_bases[u]
            if b in lookup:
                dv = lookup[b]
                if not (isinstance(dv, Real) and not isinstance(dv, complex) and float(dv) == 0.0):
                    pos_eff.append(u)
                    eff_deltas.append(dv)

        k_eff = <bases_t>len(eff_deltas)
        if k_eff == 0:
            return res

        if k_eff > 64:
            pos_ptr = <bases_t *>malloc(<size_t>k_eff * sizeof(bases_t))
            if pos_ptr == NULL:
                raise MemoryError("rom_eval: allocation failed")
        for u in range(k_eff):
            pos_ptr[u] = <bases_t>pos_eff[u]

        n_im = sshelp_ndir_total(k_eff, top)
        if k_eff < k:
            if n_im <= 512:
                im_map = map_stk
            else:
                im_map = <uint64_t *>malloc(<size_t>n_im * sizeof(uint64_t))
                if im_map == NULL:
                    raise MemoryError("rom_eval: allocation failed")
            if oti_rom_build_im_map(pos_ptr, k_eff, k, top, im_map) != OTI_OK:
                raise MemoryError("rom_eval: allocation failed")

        for u in range(k_eff):
            coeff = ss.p_im[im_map[u] if im_map != NULL else <uint64_t>u]
            if coeff != 0.0:
                res = res + eff_deltas[u] * coeff

        if top >= 2:
            prev = list(eff_deltas)
            for p in range(2, top + 1):
                off_eff = <uint64_t>sshelp_order_offset(k_eff, p)
                cur = [] if p < top else None
                dst = 0
                for u in range(k_eff):
                    nprev = <uint64_t>sshelp_ndir_order(<bases_t>(u + 1), <ord_t>(p - 1))
                    dv = eff_deltas[u]
                    for idx in range(nprev):
                        m = prev[idx] * dv
                        if cur is not None:
                            cur.append(m)
                        coeff = ss.p_im[im_map[off_eff + dst] if im_map != NULL else (off_eff + dst)]
                        if coeff != 0.0:
                            res = res + m * coeff
                        dst += 1
                if cur is not None:
                    prev = cur
    finally:
        ssoti_free(&ss)
        if im_map != NULL and im_map != map_stk:
            free(im_map)
        if pos_ptr != pos_stk:
            free(pos_ptr)
        if keep_ptr != keep_stk:
            free(keep_ptr)

    return res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
cdef object _sp_rom_eval_foreign(object value, list b_list, list d_list, str mode):
    """
    Python-object fallback for ``rom_eval`` (e.g. SymPy symbols or cross-algebra OTI values).
    """

    cdef dict lookup = {b: d for b, d in zip(b_list, d_list)}
    cdef sotinum s
    cdef matso M
    cdef uint64_t e, t, npts, M_sz, nr, nc, r_i, c_j
    cdef tuple shp_f, shp_pts, shp_out
    cdef list arr_objs
    cdef object out, pt_dict

    if isinstance(value, sotinum):
        s = value
        return _sp_rom_eval_scalar_object(&s.num, lookup)

    if isinstance(value, matso):
        M = value
        shp_f = M.shape
        M_sz = M.arr.size
        nr = M.arr.nrows
        nc = M.arr.ncols
        any_obj_arr = any(isinstance(d, np.ndarray) for d in d_list)
        if not any_obj_arr:
            out = np.empty(shp_f, dtype=object)
            flat = out.ravel()
            for e in range(M_sz):
                flat[e] = _sp_rom_eval_scalar_object(&M.arr.p_data[e], lookup)
            return out

        arr_objs = [np.asarray(d, dtype=object) for d in d_list]
        bcast = np.broadcast_arrays(*arr_objs)
        shp_pts = bcast[0].shape
        npts = bcast[0].size
        if mode == "outer":
            out = np.empty(shp_pts + shp_f, dtype=object)
            for t in range(npts):
                t_idx = np.unravel_index(t, shp_pts)
                pt_dict = {b_list[i]: bcast[i][t_idx] for i in range(len(b_list))}
                sub = out[t_idx].ravel()
                for e in range(M_sz):
                    sub[e] = _sp_rom_eval_scalar_object(&M.arr.p_data[e], pt_dict)
            return out

        shp_out = np.broadcast_shapes(shp_f, shp_pts)
        out = np.empty(shp_out, dtype=object)
        b_all = np.broadcast_arrays(np.empty(shp_f, dtype=np.int8), *arr_objs)
        for idx_o in np.ndindex(shp_out):
            f_idx = tuple(idx_o[len(shp_out) - len(shp_f) + k] % shp_f[k] for k in range(len(shp_f)))
            if len(f_idx) == 0:
                e = 0
            elif len(f_idx) == 1:
                e = f_idx[0]
            else:
                r_i = f_idx[0]
                c_j = f_idx[1]
                e = c_j + r_i * nc
            pt_dict = {b_list[i]: b_all[1 + i][idx_o] for i in range(len(b_list))}
            out[idx_o] = _sp_rom_eval_scalar_object(&M.arr.p_data[e], pt_dict)
        return out

    raise TypeError("rom_eval: unsupported type {0}".format(type(value).__name__))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _sp_rom_eval(value, bases, deltas, mode="outer", order=None):
    """
    Unified Taylor-polynomial (ROM) evaluation for ``sotinum`` and ``matso``.

    Supports single points and n-D arrays of real, sparse OTI (including mixed real + OTI),
    or arbitrary Python-object deltas.
    """

    cdef int32_t c_mode
    cdef ord_t trc_out = 0, d_ord, max_ord = 0
    cdef bint has_order = (order is not None)
    cdef bint has_oti = False, has_foreign = False, has_array = False, all_scalar = True
    cdef Py_ssize_t nb, i
    cdef uint64_t j
    cdef list b_list, d_list, keep
    cdef set b_seen
    cdef object b, d
    cdef bases_t c_bases_stk[64]
    cdef bases_t *c_bases = c_bases_stk
    cdef coeff_t c_real_stk[64]
    cdef coeff_t *c_real = c_real_stk
    cdef ndarr_t d_nd_stk[64]
    cdef ndarr_t *d_nd = d_nd_stk
    cdef const ndarr_t *d_nd_p_stk[64]
    cdef const ndarr_t **d_nd_p = d_nd_p_stk
    cdef ssotinum_t tmp_ss_stk[64]
    cdef ssotinum_t *tmp_ss_arr = tmp_ss_stk
    cdef const ssotinum_t *d_ss_p_stk[64]
    cdef const ssotinum_t **d_ss_p = d_ss_p_stk
    cdef oarrss_t d_oa_stk[64]
    cdef oarrss_t *d_oa = d_oa_stk
    cdef const oarrss_t *d_oa_p_stk[64]
    cdef const oarrss_t **d_oa_p = d_oa_p_stk
    cdef sotinum s
    cdef matso M, dm
    cdef ssotinum_t src_ss = ssoti_init()
    cdef ssotinum_t sres_ss = ssoti_init()
    cdef ssotinum_t tmp_ss_0 = ssoti_init()
    cdef sotinum_t sres_sp = soti_init()
    cdef arrso_t ares_sp = arrso_init()
    cdef oarrss_t src_oa, ores
    cdef ndarr_t nd_res, tmp_nd
    cdef coeff_t sval = 0.0
    cdef np.ndarray arr_out
    cdef int32_t ores_ndim
    cdef int status = OTI_OK
    cdef bint ss_arr_init = False, oa_arr_init = False

    oarrss_init_empty(&src_oa)
    oarrss_init_empty(&ores)
    nd_init_empty(&nd_res)
    nd_init_empty(&tmp_nd)

    if mode == "outer":
        c_mode = OTI_ROM_OUTER
    elif mode == "elementwise":
        c_mode = OTI_ROM_ELEMENTWISE
    else:
        raise ValueError("rom_eval: mode must be 'outer' or 'elementwise', got {0!r}".format(mode))

    if has_order:
        if not isinstance(order, (int, np.integer)) or isinstance(order, bool):
            raise TypeError("rom_eval: order must be an integer or None")
        if order < 0 or order > _MAXORDER_OTI:
            raise ValueError(_ndmsg("order_limit", _MAXORDER_OTI))
        trc_out = <ord_t>order

    if bases is None:
        if isinstance(value, sotinum):
            s = value
            status = ssoti_from_soti_pruned(&s.num, NULL, 0, &src_ss, dhl)
            _sp_rom_check_status(status, mode)
            b_list = [int(src_ss.p_bases[j]) for j in range(src_ss.nbases)]
            ssoti_free(&src_ss)
        elif isinstance(value, matso):
            M = value
            status = oarrss_from_arrso_pruned(&M.arr, M._lk, NULL, 0, &src_oa, dhl)
            _sp_rom_check_status(status, mode)
            b_list = [int(oarrss_bases(&src_oa)[j]) for j in range(oarrss_nbases(&src_oa))]
            oarrss_free(&src_oa)
        else:
            raise TypeError("rom_eval: unsupported type {0}".format(type(value).__name__))
        d_list = [deltas] * len(b_list)
    else:
        b_list = list(bases)
        d_list = list(deltas)

    if len(b_list) != len(d_list):
        raise ValueError("Both bases and deltas must have the same dimension")

    nb = len(b_list)
    b_seen = set()
    for i in range(nb):
        b = b_list[i]
        if type(b) is not int:
            if not isinstance(b, (int, np.integer)) or isinstance(b, bool):
                raise ValueError("rom_eval: base labels must be between 1 and 65535")
            b = int(b)
        if b < 1 or b > 65535:
            raise ValueError("rom_eval: base labels must be between 1 and 65535")
        if b in b_seen:
            raise ValueError("rom_eval: duplicate base label {0}".format(b))
        b_seen.add(b)
        b_list[i] = b

    # Classify deltas.
    for i in range(nb):
        d = d_list[i]
        if type(d) is float or type(d) is int:
            pass
        elif isinstance(d, sotinum):
            has_oti = True
            d_ord = (<sotinum>d).num.trc_order
            if d_ord > max_ord:
                max_ord = d_ord
        elif isinstance(d, matso):
            has_oti = True
            has_array = True
            all_scalar = False
            dm = d
            for j in range(dm.arr.size):
                d_ord = dm.arr.p_data[j].trc_order
                if d_ord > max_ord:
                    max_ord = d_ord
        elif _is_real_ndarray(d):
            has_array = True
            all_scalar = False
        elif isinstance(d, Real) and not isinstance(d, complex):
            pass
        else:
            has_foreign = True

    if has_foreign:
        return _sp_rom_eval_foreign(value, b_list, d_list, mode)

    if nb > 64:
        c_bases = <bases_t *>malloc(<size_t>nb * sizeof(bases_t))
        if c_bases == NULL:
            raise MemoryError("rom_eval: allocation failed")

    for i in range(nb):
        c_bases[i] = <bases_t>b_list[i]

    try:
        # ---- Route 1: All deltas are real ----
        if not has_oti:
            if all_scalar:
                if nb > 64:
                    c_real = <coeff_t *>malloc(<size_t>nb * sizeof(coeff_t))
                    if c_real == NULL:
                        raise MemoryError("rom_eval: allocation failed")
                for i in range(nb):
                    c_real[i] = <coeff_t>float(d_list[i])

                if isinstance(value, sotinum):
                    s = value
                    status = soti_rom_eval_bases(&s.num, c_bases, <bases_t>nb, c_real, &sval, dhl)
                    _sp_rom_check_status(status, mode)
                    return float(sval)

                M = value
                if M._lk == 2:
                    status = soti_rom_eval_bases(&M.arr.p_data[0], c_bases, <bases_t>nb, c_real,
                                                 &sval, dhl)
                    _sp_rom_check_status(status, mode)
                    return float(sval)

                arr_out = np.empty(M.shape, dtype=np.float64, order="C")
                if arr_out.size > 0:
                    with nogil:
                        status = arrso_rom_eval_real_1pt_to(&M.arr, c_bases, <bases_t>nb, c_real,
                                                            <coeff_t *>arr_out.data, dhl)
                    _sp_rom_check_status(status, mode)
                return arr_out

            # Real arrays (possibly mixed with real scalars).
            keep = []
            if nb > 64:
                c_real = <coeff_t *>malloc(<size_t>nb * sizeof(coeff_t))
                d_nd   = <ndarr_t *>malloc(<size_t>nb * sizeof(ndarr_t))
                d_nd_p = <const ndarr_t **>malloc(<size_t>nb * sizeof(const ndarr_t *))
                if c_real == NULL or d_nd == NULL or d_nd_p == NULL:
                    raise MemoryError("rom_eval: allocation failed")
            for i in range(nb):
                _sp_rom_wrap_real_delta(d_list[i], &c_real[i], &d_nd[i], keep)
                d_nd_p[i] = &d_nd[i]

            if isinstance(value, sotinum):
                s = value
                status = ssoti_from_soti_pruned(&s.num, c_bases, <bases_t>nb, &src_ss, dhl)
                _sp_rom_check_status(status, mode)
                with nogil:
                    status = ssoti_rom_eval_real_to(&src_ss, c_bases, <bases_t>nb, d_nd_p, &nd_res)
                _sp_rom_check_status(status, mode)
                return _sp_rom_nd_to_numpy(&nd_res)

            M = value
            status = oarrss_from_arrso_pruned(&M.arr, M._lk, c_bases, <bases_t>nb, &src_oa, dhl)
            _sp_rom_check_status(status, mode)
            with nogil:
                status = oarrss_rom_eval_real_to(&src_oa, c_bases, <bases_t>nb, d_nd_p, c_mode,
                                                 &nd_res)
            _sp_rom_check_status(status, mode)
            return _sp_rom_nd_to_numpy(&nd_res)

        # ---- Route 2: Native sparse OTI (pure or mixed real + OTI) ----
        if not has_order:
            trc_out = max_ord

        if isinstance(value, sotinum) and all_scalar:
            if nb > 64:
                tmp_ss_arr = <ssotinum_t *>malloc(<size_t>nb * sizeof(ssotinum_t))
                d_ss_p     = <const ssotinum_t **>malloc(<size_t>nb * sizeof(const ssotinum_t *))
                if tmp_ss_arr == NULL or d_ss_p == NULL:
                    raise MemoryError("rom_eval: allocation failed")
            for i in range(nb):
                tmp_ss_arr[i] = ssoti_init()
            ss_arr_init = True

            s = value
            status = ssoti_from_soti_pruned(&s.num, c_bases, <bases_t>nb, &src_ss, dhl)
            _sp_rom_check_status(status, mode)

            for i in range(nb):
                d = d_list[i]
                if isinstance(d, sotinum):
                    status = ssoti_from_soti_pruned(&(<sotinum>d).num, NULL, 0, &tmp_ss_arr[i], dhl)
                    _sp_rom_check_status(status, mode)
                else:
                    tmp_ss_arr[i] = ssoti_create_r(<coeff_t>float(d), 0)
                d_ss_p[i] = &tmp_ss_arr[i]

            with nogil:
                status = ssoti_rom_eval_oti_scalar_to(&src_ss, c_bases, <bases_t>nb, d_ss_p,
                                                      trc_out, &sres_ss, dhl)
            _sp_rom_check_status(status, mode)
            with nogil:
                status = ssoti_to_soti_to(&sres_ss, &sres_sp, dhl)
            _sp_rom_check_status(status, mode)
            return sotinum.create(&sres_sp)

        # General OTI path (scalar/array value x scalar/array OTI/real deltas).
        keep = []
        if nb > 64:
            d_oa   = <oarrss_t *>malloc(<size_t>nb * sizeof(oarrss_t))
            d_oa_p = <const oarrss_t **>malloc(<size_t>nb * sizeof(const oarrss_t *))
            if d_oa == NULL or d_oa_p == NULL:
                raise MemoryError("rom_eval: allocation failed")
        for i in range(nb):
            oarrss_init_empty(&d_oa[i])
        oa_arr_init = True

        for i in range(nb):
            d = d_list[i]
            if isinstance(d, matso):
                dm = d
                status = oarrss_from_arrso_pruned(&dm.arr, dm._lk, NULL, 0, &d_oa[i], dhl)
            elif isinstance(d, sotinum):
                status = ssoti_from_soti_pruned(&(<sotinum>d).num, NULL, 0, &tmp_ss_0, dhl)
                if status == OTI_OK:
                    status = oarrss_from_ssoti_to(&tmp_ss_0, &d_oa[i])
                    ssoti_free(&tmp_ss_0)
            elif _is_real_ndarray(d):
                _sp_rom_wrap_real_delta(d, &sval, &tmp_nd, keep)
                status = oarrss_from_real_nd_to(&tmp_nd, 0, ND_LAYOUT_C, &d_oa[i])
            else:
                tmp_ss_0 = ssoti_create_r(<coeff_t>float(d), 0)
                status = oarrss_from_ssoti_to(&tmp_ss_0, &d_oa[i])
                ssoti_free(&tmp_ss_0)
            _sp_rom_check_status(status, mode)
            d_oa_p[i] = &d_oa[i]

        if isinstance(value, sotinum):
            s = value
            status = ssoti_from_soti_pruned(&s.num, c_bases, <bases_t>nb, &src_ss, dhl)
            _sp_rom_check_status(status, mode)
            with nogil:
                status = ssoti_rom_eval_oti_to(&src_ss, c_bases, <bases_t>nb, d_oa_p, trc_out,
                                               &ores, dhl)
        else:
            M = value
            status = oarrss_from_arrso_pruned(&M.arr, M._lk, c_bases, <bases_t>nb, &src_oa, dhl)
            _sp_rom_check_status(status, mode)
            with nogil:
                status = oarrss_rom_eval_oti_to(&src_oa, c_bases, <bases_t>nb, d_oa_p, trc_out,
                                                c_mode, &ores, dhl)

        _sp_rom_check_status(status, mode)
        ores_ndim = oarrss_ndim(&ores)
        if ores_ndim == 0:
            status = oarrss_get_elem_to(&ores, 0, NULL, &sres_ss)
            _sp_rom_check_status(status, mode)
            with nogil:
                status = ssoti_to_soti_to(&sres_ss, &sres_sp, dhl)
            _sp_rom_check_status(status, mode)
            return sotinum.create(&sres_sp)
        elif ores_ndim == 1:
            with nogil:
                status = oarrss_to_arrso_to(&ores, &ares_sp, dhl)
            _sp_rom_check_status(status, mode)
            return _sk(matso.create(&ares_sp), 1)
        elif ores_ndim == 2:
            with nogil:
                status = oarrss_to_arrso_to(&ores, &ares_sp, dhl)
            _sp_rom_check_status(status, mode)
            return _sk(matso.create(&ares_sp), 0)
        else:
            raise ValueError(_ndmsg("rank_limit", "pyoti.sparse", 2))
    finally:
        ssoti_free(&src_ss)
        ssoti_free(&sres_ss)
        ssoti_free(&tmp_ss_0)
        oarrss_free(&src_oa)
        oarrss_free(&ores)
        nd_release(&nd_res)
        if ss_arr_init:
            for i in range(nb):
                ssoti_free(&tmp_ss_arr[i])
        if oa_arr_init:
            for i in range(nb):
                oarrss_free(&d_oa[i])
        if c_bases != c_bases_stk:
            free(c_bases)
        if c_real != c_real_stk:
            free(c_real)
        if d_nd != d_nd_stk:
            free(d_nd)
        if d_nd_p != d_nd_p_stk:
            free(d_nd_p)
        if tmp_ss_arr != tmp_ss_stk:
            free(tmp_ss_arr)
        if d_ss_p != d_ss_p_stk:
            free(d_ss_p)
        if d_oa != d_oa_stk:
            free(d_oa)
        if d_oa_p != d_oa_p_stk:
            free(d_oa_p)

# end function
# --------------------------------------------------------------------------------------------------------
