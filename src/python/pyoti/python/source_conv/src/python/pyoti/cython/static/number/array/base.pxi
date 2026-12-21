# Static array class {arr_pytype}: a thin fixed-(k={nbases}, p={oti_order}) subclass of
# pyoti.dense.omat (PLAN-ndarray.md Phase 10 item 3).

# ****************************************************************************************************
cdef inline bint _is_real_np(object obj):
  cdef object dt
  if not isinstance(obj, np.ndarray):
    return False
  dt = (<np.ndarray>obj).dtype
  return (np.issubdtype(dt, np.floating)
          or np.issubdtype(dt, np.integer)
          or np.issubdtype(dt, np.bool_))
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef {num_pytype} _otinum_to_static(otinum val):
  cdef {num_type} out
  cdef coeff_t* dst = <coeff_t*>&out
  cdef bases_t k_src = val.num.nact
  cdef bases_t k_lim = k_src if k_src < {nbases} else {nbases}
  cdef ord_t p_src = val.num.act_order
  cdef ord_t p_lim = p_src if p_src < {oti_order} else {oti_order}
  cdef ord_t p
  cdef ndir_t cnt, off_s, off_d

  memset(dst, 0, {nblocks} * sizeof(coeff_t))
  dst[0] = val.num.re

  if val.num.p_im != NULL and k_lim > 0:
    for p in range(1, p_lim + 1):
      cnt = sshelp_ndir_order(k_lim, p)
      off_s = sshelp_order_offset(k_src, p)
      off_d = sshelp_order_offset({nbases}, p)
      memcpy(dst + 1 + off_d, val.num.p_im + off_s, cnt * sizeof(coeff_t))

  return {num_pytype}.create(&out)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef otinum _static_to_otinum({num_pytype} val):
  cdef otinum out = otinum.__new__(otinum)
  cdef coeff_t* src = <coeff_t*>&val.num
  cdef uint64_t nim = {nblocks} - 1
  cdef int status

  status = oti_create_empty_to({nbases}, {oti_order}, &out.num)
  if status != 0:
    raise MemoryError("Failed to allocate dense scalar.")

  out.num.re = src[0]
  if nim > 0 and out.num.p_im != NULL:
    memcpy(out.num.p_im, src + 1, nim * sizeof(coeff_t))
    out.num.act_order = {oti_order}

  return out
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef {arr_pytype} _project_oarr(const oarr_t* src):
  cdef {arr_pytype} out = {arr_pytype}.__new__({arr_pytype})
  cdef int32_t ndim = oarr_ndim(src)
  cdef int64_t shape[32]
  cdef int32_t d, layout
  cdef ndarr_t* blk = oarr_blocks(<oarr_t*>src)
  cdef oarr_t tmp
  cdef const oarr_t* use_src = src
  cdef bint have_tmp = False
  cdef int status
  cdef uint64_t nelem
  cdef bases_t k_src, k_lim
  cdef ord_t p_src, p_lim, p
  cdef ndir_t cnt, off_s, off_d, bi
  cdef int64_t sb, db
  cdef const coeff_t* sdata
  cdef coeff_t* ddata

  for d in range(ndim):
    shape[d] = oarr_shape(src, d)

  if (blk.flags & ND_C_CONTIG) and not (blk.flags & ND_F_CONTIG):
    layout = ND_LAYOUT_C
  else:
    layout = ND_LAYOUT_F

  if not (blk.flags & (ND_F_CONTIG | ND_C_CONTIG)):
    oarr_init_empty(&tmp)
    status = oarr_reshape_copy_to(src, ndim, shape, layout, &tmp)
    if status != 0:
      raise MemoryError("Failed to copy strided dense array.")
    use_src = &tmp
    have_tmp = True
  elif (use_src.flags & OARR_CANON):
    layout = ND_LAYOUT_F
  elif oarr_bstride(use_src) != <int64_t>oarr_size(use_src):
    oarr_init_empty(&tmp)
    status = oarr_reshape_copy_to(src, ndim, shape, layout, &tmp)
    if status != 0:
      raise MemoryError("Failed to compact dense array.")
    use_src = &tmp
    have_tmp = True

  status = oarr_zeros_nd_to({nbases}, ndim, shape, layout, {oti_order}, &out.arr)
  if status != 0:
    if have_tmp:
      oarr_free(&tmp)
    raise MemoryError("Failed to allocate {arr_pytype}.")

  nelem = oarr_size(&out.arr)
  if nelem > 0:
    sdata = oarr_data(use_src)
    ddata = oarr_data(&out.arr)
    sb = oarr_bstride(use_src)
    db = oarr_bstride(&out.arr)
    # Block 0 (real part).
    memcpy(ddata, sdata, nelem * sizeof(coeff_t))
    # Overlapping colex prefixes of orders 1..min(p_src, p).
    k_src = oarr_nact(use_src)
    k_lim = k_src if k_src < {nbases} else {nbases}
    p_src = oarr_act_order(use_src)
    p_lim = p_src if p_src < {oti_order} else {oti_order}
    if k_lim > 0:
      for p in range(1, p_lim + 1):
        cnt = sshelp_ndir_order(k_lim, p)
        off_s = sshelp_order_offset(k_src, p)
        off_d = sshelp_order_offset({nbases}, p)
        for bi in range(cnt):
          memcpy(ddata + (1 + off_d + bi) * db,
                 sdata + (1 + off_s + bi) * sb,
                 nelem * sizeof(coeff_t))

  if have_tmp:
    oarr_free(&tmp)

  oarr_set_act_order(&out.arr, {oti_order})
  return out
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef {arr_pytype} _adopt_omat(omat src):
  cdef {arr_pytype} out
  if (oarr_nact(&src.arr) == {nbases}
      and oarr_trc_order(&src.arr) == {oti_order}
      and (src.FLAGS & 1)):
    out = {arr_pytype}.__new__({arr_pytype})
    out.arr = src.arr
    out.FLAGS = 1
    oarr_init_empty(&src.arr)
    src.FLAGS = 0
    return out
  return _project_oarr(&src.arr)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef inline object _wrap_dense_result(object res):
  if isinstance(res, {arr_pytype}):
    return res
  if isinstance(res, omat):
    return _pin_and_adopt(<omat>res)
  if isinstance(res, otinum):
    return _otinum_to_static(<otinum>res)
  return res
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef inline bint _is_static_rhs_supported(object obj):
  if isinstance(obj, ({arr_pytype}, {num_pytype}, omat, otinum, dmat)):
    return True
  if isinstance(obj, number_types) or isinstance(obj, bool):
    return True
  if _is_real_np(obj):
    return True
  return False
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef object _as_dense_operand(object obj):
  if isinstance(obj, {arr_pytype}):
    return obj
  if isinstance(obj, {num_pytype}):
    return _static_to_otinum(<{num_pytype}>obj)
  if isinstance(obj, dmat):
    return np.asarray(obj)
  if isinstance(obj, omat):
    return _project_oarr(&(<omat>obj).arr)
  return obj
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef object _static_binary(object op_name, object lhs, object rhs, object out=None):
  cdef {arr_pytype} larr, rarr, oarr
  cdef {num_pytype} lnum, rnum
  cdef int status
  cdef object dl, dr, res, fn

  # Fast paths for canonical 2-D static operations without zero-fill overhead.
  if out is None:
    if op_name == "mul":
      if type(lhs) is {arr_pytype} and type(rhs) is {arr_pytype}:
        larr = <{arr_pytype}>lhs
        rarr = <{arr_pytype}>rhs
        if ((larr.arr.flags & OARR_CANON) and (rarr.arr.flags & OARR_CANON)
            and oarr_ndim(&larr.arr) == 2 and oarr_ndim(&rarr.arr) == 2
            and oarr_nrows(&larr.arr) == oarr_nrows(&rarr.arr)
            and oarr_ncols(&larr.arr) == oarr_ncols(&rarr.arr)):
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_mul_OO_to(&larr.arr, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {num_pytype} and type(rhs) is {arr_pytype}:
        lnum = <{num_pytype}>lhs
        rarr = <{arr_pytype}>rhs
        if (rarr.arr.flags & OARR_CANON) and oarr_ndim(&rarr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&rarr.arr), oarr_ncols(&rarr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_mul_oO_to(&lnum.num, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {arr_pytype} and type(rhs) is {num_pytype}:
        larr = <{arr_pytype}>lhs
        rnum = <{num_pytype}>rhs
        if (larr.arr.flags & OARR_CANON) and oarr_ndim(&larr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_mul_oO_to(&rnum.num, &larr.arr, &oarr.arr)
          return oarr
      elif (type(lhs) is float or type(lhs) is int) and type(rhs) is {arr_pytype}:
        rarr = <{arr_pytype}>rhs
        if (rarr.arr.flags & OARR_CANON) and oarr_ndim(&rarr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&rarr.arr), oarr_ncols(&rarr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_mul_rO_to(<coeff_t>lhs, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {arr_pytype} and (type(rhs) is float or type(rhs) is int):
        larr = <{arr_pytype}>lhs
        if (larr.arr.flags & OARR_CANON) and oarr_ndim(&larr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_mul_rO_to(<coeff_t>rhs, &larr.arr, &oarr.arr)
          return oarr
    elif op_name == "sum":
      if type(lhs) is {arr_pytype} and type(rhs) is {arr_pytype}:
        larr = <{arr_pytype}>lhs
        rarr = <{arr_pytype}>rhs
        if ((larr.arr.flags & OARR_CANON) and (rarr.arr.flags & OARR_CANON)
            and oarr_ndim(&larr.arr) == 2 and oarr_ndim(&rarr.arr) == 2
            and oarr_nrows(&larr.arr) == oarr_nrows(&rarr.arr)
            and oarr_ncols(&larr.arr) == oarr_ncols(&rarr.arr)):
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sum_OO_to(&larr.arr, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {num_pytype} and type(rhs) is {arr_pytype}:
        lnum = <{num_pytype}>lhs
        rarr = <{arr_pytype}>rhs
        if (rarr.arr.flags & OARR_CANON) and oarr_ndim(&rarr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&rarr.arr), oarr_ncols(&rarr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sum_oO_to(&lnum.num, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {arr_pytype} and type(rhs) is {num_pytype}:
        larr = <{arr_pytype}>lhs
        rnum = <{num_pytype}>rhs
        if (larr.arr.flags & OARR_CANON) and oarr_ndim(&larr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sum_oO_to(&rnum.num, &larr.arr, &oarr.arr)
          return oarr
      elif (type(lhs) is float or type(lhs) is int) and type(rhs) is {arr_pytype}:
        rarr = <{arr_pytype}>rhs
        if (rarr.arr.flags & OARR_CANON) and oarr_ndim(&rarr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&rarr.arr), oarr_ncols(&rarr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sum_rO_to(<coeff_t>lhs, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {arr_pytype} and (type(rhs) is float or type(rhs) is int):
        larr = <{arr_pytype}>lhs
        if (larr.arr.flags & OARR_CANON) and oarr_ndim(&larr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sum_rO_to(<coeff_t>rhs, &larr.arr, &oarr.arr)
          return oarr
    elif op_name == "sub":
      if type(lhs) is {arr_pytype} and type(rhs) is {arr_pytype}:
        larr = <{arr_pytype}>lhs
        rarr = <{arr_pytype}>rhs
        if ((larr.arr.flags & OARR_CANON) and (rarr.arr.flags & OARR_CANON)
            and oarr_ndim(&larr.arr) == 2 and oarr_ndim(&rarr.arr) == 2
            and oarr_nrows(&larr.arr) == oarr_nrows(&rarr.arr)
            and oarr_ncols(&larr.arr) == oarr_ncols(&rarr.arr)):
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sub_OO_to(&larr.arr, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {num_pytype} and type(rhs) is {arr_pytype}:
        lnum = <{num_pytype}>lhs
        rarr = <{arr_pytype}>rhs
        if (rarr.arr.flags & OARR_CANON) and oarr_ndim(&rarr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&rarr.arr), oarr_ncols(&rarr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sub_oO_to(&lnum.num, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {arr_pytype} and type(rhs) is {num_pytype}:
        larr = <{arr_pytype}>lhs
        rnum = <{num_pytype}>rhs
        if (larr.arr.flags & OARR_CANON) and oarr_ndim(&larr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sub_Oo_to(&larr.arr, &rnum.num, &oarr.arr)
          return oarr
      elif (type(lhs) is float or type(lhs) is int) and type(rhs) is {arr_pytype}:
        rarr = <{arr_pytype}>rhs
        if (rarr.arr.flags & OARR_CANON) and oarr_ndim(&rarr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&rarr.arr), oarr_ncols(&rarr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sub_rO_to(<coeff_t>lhs, &rarr.arr, &oarr.arr)
          return oarr
      elif type(lhs) is {arr_pytype} and (type(rhs) is float or type(rhs) is int):
        larr = <{arr_pytype}>lhs
        if (larr.arr.flags & OARR_CANON) and oarr_ndim(&larr.arr) == 2:
          oarr = {arr_pytype}.__new__({arr_pytype})
          if oarr_empty_to({nbases}, oarr_nrows(&larr.arr), oarr_ncols(&larr.arr),
                           {oti_order}, &oarr.arr) != 0:
            raise MemoryError("Failed to allocate {arr_pytype}.")
          {arr_func}_sub_Or_to(&larr.arr, <coeff_t>rhs, &oarr.arr)
          return oarr
    elif op_name == "dot" or op_name == "matmul":
      if type(lhs) is {arr_pytype} and type(rhs) is {arr_pytype}:
        larr = <{arr_pytype}>lhs
        rarr = <{arr_pytype}>rhs
        if (oarr_ndim(&larr.arr) == 2 and oarr_ndim(&rarr.arr) == 2
            and oarr_ncols(&larr.arr) == oarr_nrows(&rarr.arr)):
          oarr = {arr_pytype}.__new__({arr_pytype})
          with nogil:
            status = oarr_matmul_OO_to(&larr.arr, &rarr.arr, &oarr.arr, dhl)
          if status == 0:
            oarr_set_act_order(&oarr.arr, {oti_order})
            return oarr

  dl = _as_dense_operand(lhs)
  dr = _as_dense_operand(rhs)

  # dot delegates to _dense.dot directly (convert real numpy arrays first so _dense.dot never
  # falls back to Python lhs @ rhs on an omatmXnY subclass).
  if op_name == "dot":
    if isinstance(dl, np.ndarray) and _is_real_np(dl):
      dl = _dense.array(dl, nbases=0, order=0)
    if isinstance(dr, np.ndarray) and _is_real_np(dr):
      dr = _dense.array(dr, nbases=0, order=0)
    if out is not None:
      _dense.dot(dl, dr, out=out)
      if isinstance(out, {arr_pytype}) and not oarr_is_view(&(<{arr_pytype}>out).arr):
        oarr_set_act_order(&(<{arr_pytype}>out).arr, {oti_order})
      return out
    return _wrap_dense_result(_dense.dot(dl, dr))

  # out is None: call omat's base-class dunders directly so _dense.sum/sub/mul/div/matmul
  # never recurse back into omatmXnY's Python operator methods.
  if out is None:
    if isinstance(dl, omat):
      if op_name == "sum":
        res = omat.__add__(dl, dr)
      elif op_name == "sub":
        res = omat.__sub__(dl, dr)
      elif op_name == "mul":
        res = omat.__mul__(dl, dr)
      elif op_name == "div":
        res = omat.__truediv__(dl, dr)
      elif op_name == "matmul":
        res = omat.__matmul__(dl, dr)
      else:
        return getattr(_dense, op_name)(dl, dr)
    elif isinstance(dr, omat):
      if op_name == "sum":
        res = omat.__radd__(dr, dl)
      elif op_name == "sub":
        res = omat.__rsub__(dr, dl)
      elif op_name == "mul":
        res = omat.__rmul__(dr, dl)
      elif op_name == "div":
        res = omat.__rtruediv__(dr, dl)
      elif op_name == "matmul":
        res = omat.__rmatmul__(dr, dl)
      else:
        return getattr(_dense, op_name)(dl, dr)
    else:
      return getattr(_dense, op_name)(dl, dr)
    if res is NotImplemented:
      return NotImplemented
    return _wrap_dense_result(res)

  # out is not None:
  if op_name == "matmul":
    if isinstance(dl, omat) and isinstance(dr, omat):
      _dense.matmul(dl, dr, out=out)
    else:
      if isinstance(dl, omat):
        res = omat.__matmul__(dl, dr)
      elif isinstance(dr, omat):
        res = omat.__rmatmul__(dr, dl)
      else:
        res = NotImplemented
      if res is NotImplemented:
        raise TypeError("Unsupported matmul operation between {{0}} and {{1}}.".format(type(lhs), type(rhs)))
      out[...] = res
  else:
    fn = getattr(_dense, op_name)
    fn(dl, dr, out=out)
  if isinstance(out, {arr_pytype}) and not oarr_is_view(&(<{arr_pytype}>out).arr):
    oarr_set_act_order(&(<{arr_pytype}>out).arr, {oti_order})
  return out
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef object _pin_and_adopt(omat src):
  if not oarr_is_view(&src.arr):
    oarr_set_act_order(&src.arr, {oti_order})
  return _adopt_omat(src)
# ----------------------------------------------------------------------------------------------------


# ::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::
# ::::::::::::::::::::::::::::::::     CLASS  {arr_pytype}    ::::::::::::::::::::::::::::::::::::::::
# ::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::::
cdef class {arr_pytype}(omat):
  """
  Fixed-(k={nbases}, p={oti_order}) dense SoA static array.

  Subclasses ``pyoti.dense.omat``: inherits n-D shapes, NumPy indexing, tracked views, read-only
  ``.real`` / ``get_block``, buffer protocol, DLPack, ``reserve``, and ``'OTD'`` v2 I/O.
  """

  # **************************************************************************************************
  def __init__(self, data=None, layout="F"):
    cdef {arr_pytype} built
    if data is None:
      return
    built = array(data, layout=layout)
    if self.FLAGS & 1:
      oarr_free(&self.arr)
    self.arr = built.arr
    self.FLAGS = built.FLAGS
    oarr_init_empty(&built.arr)
    built.FLAGS = 0
  # --------------------------------------------------------------------------------------------------

  # **************************************************************************************************
  @staticmethod
  cdef {arr_pytype} create({arr_type}* num, uint8_t FLAGS = 1):
    cdef {arr_pytype} res = {arr_pytype}.__new__({arr_pytype})
    res.arr = num[0]
    res.FLAGS = FLAGS
    if (FLAGS & 1) and not oarr_is_view(&res.arr):
      oarr_set_act_order(&res.arr, {oti_order})
    return res
  # --------------------------------------------------------------------------------------------------

  # **************************************************************************************************
  @classmethod
  def zeros(cls, shape, layout="F"):
    return zeros(shape, layout=layout)

  @classmethod
  def ones(cls, shape, layout="F"):
    return ones(shape, layout=layout)

  @classmethod
  def eye(cls, n, layout="F"):
    return eye(n, layout=layout)

  @classmethod
  def from_dense(cls, omat src):
    return _project_oarr(&src.arr)

  @classmethod
  def from_sparse(cls, src):
    cdef omat d = omat.from_sparse(src)
    return _project_oarr(&d.arr)

  def to_dense(self):
    return omat.copy(self)
  # --------------------------------------------------------------------------------------------------

  # **************************************************************************************************
  def copy(self):
    return _pin_and_adopt(omat.copy(self))

  @property
  def T(self):
    return _adopt_omat(omat.T.__get__(self))

  def transpose(self, out=None):
    if out is not None:
      omat.transpose(self, out=out)
      if isinstance(out, {arr_pytype}) and not oarr_is_view(&(<{arr_pytype}>out).arr):
        oarr_set_act_order(&(<{arr_pytype}>out).arr, {oti_order})
      return out
    return _pin_and_adopt(omat.transpose(self))

  def reshape(self, *shape, order="C"):
    return _adopt_omat(omat.reshape(self, *shape, order=order))

  def truncate(self, humdir):
    return _wrap_dense_result(omat.truncate(self, humdir))

  def truncate_order(self, order):
    return _wrap_dense_result(omat.truncate_order(self, order))

  def extract_im(self, hum_dir):
    return _wrap_dense_result(omat.extract_im(self, hum_dir))

  def extract_deriv(self, hum_dir):
    return _wrap_dense_result(omat.extract_deriv(self, hum_dir))

  cpdef get_order_im(self, ord_t order):
    return get_order_im(order, self)
  # --------------------------------------------------------------------------------------------------

  # **************************************************************************************************
  def set_im(self, val, humdir):
    cdef imdir_t idx
    cdef ord_t d_ord
    cdef list bases_list
    if isinstance(humdir, (int, np.integer)):
      idx, d_ord = imdir(int(humdir))
    else:
      idx, d_ord = imdir(humdir)
    if d_ord > {oti_order}:
      return
    if d_ord > 0:
      bases_list = list(h.get_compact_fulldir(idx, d_ord))
      if any(b > {nbases} for b in bases_list):
        return
    omat.set_im(self, val, humdir)

  def set_deriv(self, val, humdir):
    cdef imdir_t idx
    cdef ord_t d_ord
    cdef list bases_list
    if isinstance(humdir, (int, np.integer)):
      idx, d_ord = imdir(int(humdir))
    else:
      idx, d_ord = imdir(humdir)
    if d_ord > {oti_order}:
      return
    if d_ord > 0:
      bases_list = list(h.get_compact_fulldir(idx, d_ord))
      if any(b > {nbases} for b in bases_list):
        return
    omat.set_deriv(self, val, humdir)
  # --------------------------------------------------------------------------------------------------

  # **************************************************************************************************
  def __getitem__(self, key):
    res = omat.__getitem__(self, key)
    if isinstance(res, otinum):
      return _otinum_to_static(<otinum>res)
    if isinstance(res, omat):
      return _adopt_omat(<omat>res)
    return res

  def __setitem__(self, key, value):
    cdef object v = value
    if isinstance(v, {num_pytype}):
      v = _static_to_otinum(<{num_pytype}>v)
    elif isinstance(v, dmat):
      v = np.asarray(v)
    elif isinstance(v, omat) and not isinstance(v, {arr_pytype}):
      v = _project_oarr(&(<omat>v).arr)
    omat.__setitem__(self, key, v)

  def set(self, rhs):
    self[...] = rhs
  # --------------------------------------------------------------------------------------------------

  # **************************************************************************************************
  def __neg__(self):
    return _pin_and_adopt(omat.__neg__(self))

  def __pos__(self):
    return _pin_and_adopt(omat.copy(self))

  def __abs__(self):
    return _pin_and_adopt(omat.__abs__(self))

  def __add__(self, other):
    if isinstance(self, {arr_pytype}):
      if isinstance(other, {fearr_pytype}):
        return __add__OX__(<{arr_pytype}>self, other)
      if isinstance(other, {fenum_pytype}):
        return __add__OX__(<{arr_pytype}>self, other)
      if _is_static_rhs_supported(other):
        return _static_binary("sum", self, other)
      return NotImplemented
    else:
      if _is_static_rhs_supported(self):
        return _static_binary("sum", self, other)
      return NotImplemented

  def __sub__(self, other):
    if isinstance(self, {arr_pytype}):
      if isinstance(other, {fearr_pytype}):
        return __sub__OX__(<{arr_pytype}>self, other)
      if isinstance(other, {fenum_pytype}):
        return __sub__OX__(<{arr_pytype}>self, other)
      if _is_static_rhs_supported(other):
        return _static_binary("sub", self, other)
      return NotImplemented
    else:
      if _is_static_rhs_supported(self):
        return _static_binary("sub", self, other)
      return NotImplemented

  def __mul__(self, other):
    if isinstance(self, {arr_pytype}):
      if isinstance(other, {fearr_pytype}):
        return __mul__OX__(<{arr_pytype}>self, other)
      if isinstance(other, {fenum_pytype}):
        return __mul__OX__(<{arr_pytype}>self, other)
      if _is_static_rhs_supported(other):
        return _static_binary("mul", self, other)
      return NotImplemented
    else:
      if _is_static_rhs_supported(self):
        return _static_binary("mul", self, other)
      return NotImplemented

  def __truediv__(self, other):
    if isinstance(self, {arr_pytype}):
      if isinstance(other, {fearr_pytype}):
        return __div__OX__(<{arr_pytype}>self, other)
      if isinstance(other, {fenum_pytype}):
        return __div__OX__(<{arr_pytype}>self, other)
      if _is_static_rhs_supported(other):
        return _static_binary("div", self, other)
      return NotImplemented
    else:
      if _is_static_rhs_supported(self):
        return _static_binary("div", self, other)
      return NotImplemented

  def __matmul__(self, other):
    if isinstance(self, {arr_pytype}):
      if isinstance(other, {fearr_pytype}):
        return dot(self, other)
      if _is_static_rhs_supported(other):
        return _static_binary("matmul", self, other)
      return NotImplemented
    else:
      if _is_static_rhs_supported(self):
        return _static_binary("matmul", self, other)
      return NotImplemented

  def __pow__(self, exponent, modulo):
    if modulo is not None:
      return NotImplemented
    if isinstance(self, {arr_pytype}):
      if isinstance(exponent, (number_types, bool)):
        return _pin_and_adopt(omat.__pow__(self, float(exponent), None))
      return NotImplemented
    return NotImplemented

  def __iadd__(self, other):
    if not _is_static_rhs_supported(other):
      return NotImplemented
    _static_binary("sum", self, other, out=self)
    return self

  def __isub__(self, other):
    if not _is_static_rhs_supported(other):
      return NotImplemented
    _static_binary("sub", self, other, out=self)
    return self

  def __imul__(self, other):
    if not _is_static_rhs_supported(other):
      return NotImplemented
    _static_binary("mul", self, other, out=self)
    return self

  def __itruediv__(self, other):
    if not _is_static_rhs_supported(other):
      return NotImplemented
    _static_binary("div", self, other, out=self)
    return self
  # --------------------------------------------------------------------------------------------------

  # **************************************************************************************************
  def __repr__(self):
    return "{arr_pytype}< shape: {{}}, \n{{}}>".format(
      self.shape, omat.list_repr(self).split("\n", 1)[-1])

  def __str__(self):
    return self.__repr__()
  # --------------------------------------------------------------------------------------------------
