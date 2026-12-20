# Creators for static module onumm1n20 (fixed k=1, p=20).
# Arrays (nip == 0) are fixed-(k, p) subclasses of pyoti.dense.omat with NumPy shapes, layout=,
# and Rule C2 (3-D input without nip= builds a 3-D static array, never a Gauss array).

# ****************************************************************************************************
cdef object _convert_static_leaves(object obj):
  if isinstance(obj, onumm1n20):
    return _static_to_otinum(<onumm1n20>obj)
  if isinstance(obj, (list, tuple)):
    return [_convert_static_leaves(x) for x in obj]
  if isinstance(obj, np.ndarray) and obj.dtype == object:
    return np.array([_convert_static_leaves(x) for x in obj.flat], dtype=object).reshape(obj.shape)
  return obj
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef e( object hum_dir, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a onumm1n20 (or feonumm1n20 when nip > 0) with value 1 along hum_dir.
  """
  cdef imdir_t indx_hd
  cdef ord_t order_hd
  cdef object res
  cdef onumm1n20_t ores
  cdef feonumm1n20 fres

  [indx_hd, order_hd] = imdir(hum_dir)

  if nip == 0:
    ores = onumm1n20_create_r(0.0)
    onumm1n20_set_item(1.0, indx_hd, order_hd, &ores)
    res = onumm1n20.create(&ores)
  else:
    fres = feonumm1n20(0.0, nip)
    feonumm1n20_set_im_r(1.0, indx_hd, order_hd, &fres.num)
    res = fres
  return res
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef zero(bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a scalar with real value 0 and all imaginary coefficients 0.
  """
  cdef onumm1n20_t ores
  if nip == 0:
    ores = onumm1n20_create_r(0.0)
    return onumm1n20.create(&ores)
  return feonumm1n20(0.0, nip)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef one(bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a scalar with real value 1 and all imaginary coefficients 0.
  """
  cdef onumm1n20_t ores
  if nip == 0:
    ores = onumm1n20_create_r(1.0)
    return onumm1n20.create(&ores)
  return feonumm1n20(1.0, nip)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef number(coeff_t num, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a scalar with real value num and all imaginary coefficients 0.
  """
  cdef onumm1n20_t ores
  if nip == 0:
    ores = onumm1n20_create_r(num)
    return onumm1n20.create(&ores)
  return feonumm1n20(num, nip)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef eye(uint64_t size, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create identity matrix of shape (size, size).
  """
  cdef feoarrm1n20_t Fres
  cdef omatm1n20 ores
  cdef omat d
  cdef coeff_t* p
  cdef uint64_t i

  if nip == 0:
    if layout == "F":
      ores = omatm1n20.__new__(omatm1n20)
      if oarr_zeros_to(1, size, size, 20, &ores.arr) == 0:
        p = oarr_data(&ores.arr)
        for i in range(size):
          p[i + i * size] = 1.0
        oarr_set_act_order(&ores.arr, 20)
        return ores
    d = _dense.eye(size, nbases=1, order=20, layout=layout)
    return _pin_and_adopt(d)

  Fres = feoarrm1n20_eye(size, nip)
  return feomatm1n20.create(&Fres)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef empty(object shape_in, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create a fixed-(k, p) static array of shape shape_in (zero-initialized).
  """
  return zeros(shape_in, nbases=nbases, order=order, nip=nip, layout=layout)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef zeros(object shape_in, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create a zero-filled static array of shape shape_in (NumPy shapes for nip == 0).
  """
  cdef uint64_t ncols, nrows
  cdef int64_t s0
  cdef tuple dims
  cdef feoarrm1n20_t Fres
  cdef omatm1n20 ores
  cdef omat d

  if nip == 0:
    if layout == "F":
      if type(shape_in) is tuple:
        dims = <tuple>shape_in
        if len(dims) == 2 and type(dims[0]) is int and type(dims[1]) is int:
          if dims[0] >= 0 and dims[1] >= 0:
            nrows = <uint64_t>dims[0]
            ncols = <uint64_t>dims[1]
            ores = omatm1n20.__new__(omatm1n20)
            if oarr_zeros_to(1, nrows, ncols, 20, &ores.arr) == 0:
              oarr_set_act_order(&ores.arr, 20)
              return ores
        elif len(dims) == 1 and type(dims[0]) is int and dims[0] >= 0:
          s0 = <int64_t>dims[0]
          ores = omatm1n20.__new__(omatm1n20)
          if oarr_zeros_nd_to(1, 1, &s0, ND_LAYOUT_F, 20, &ores.arr) == 0:
            oarr_set_act_order(&ores.arr, 20)
            return ores
      elif type(shape_in) is int and shape_in >= 0:
        s0 = <int64_t>shape_in
        ores = omatm1n20.__new__(omatm1n20)
        if oarr_zeros_nd_to(1, 1, &s0, ND_LAYOUT_F, 20, &ores.arr) == 0:
          oarr_set_act_order(&ores.arr, 20)
          return ores
    d = _dense.zeros(shape_in, nbases=1, order=20, layout=layout)
    return _pin_and_adopt(d)

  nrows, ncols = process_shape(shape_in)
  Fres = feoarrm1n20_zeros(nrows, ncols, nip)
  return feomatm1n20.create(&Fres)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef ones(object shape_in, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create a one-filled static array of shape shape_in (NumPy shapes for nip == 0).
  """
  cdef uint64_t ncols, nrows, sz, i
  cdef int64_t s0
  cdef tuple dims
  cdef coeff_t* p
  cdef feoarrm1n20_t Fres
  cdef omatm1n20 ores
  cdef omat d

  if nip == 0:
    if layout == "F":
      if type(shape_in) is tuple:
        dims = <tuple>shape_in
        if len(dims) == 2 and type(dims[0]) is int and type(dims[1]) is int:
          if dims[0] >= 0 and dims[1] >= 0:
            nrows = <uint64_t>dims[0]
            ncols = <uint64_t>dims[1]
            ores = omatm1n20.__new__(omatm1n20)
            if oarr_zeros_to(1, nrows, ncols, 20, &ores.arr) == 0:
              p = oarr_data(&ores.arr)
              sz = oarr_size(&ores.arr)
              for i in range(sz):
                p[i] = 1.0
              oarr_set_act_order(&ores.arr, 20)
              return ores
        elif len(dims) == 1 and type(dims[0]) is int and dims[0] >= 0:
          s0 = <int64_t>dims[0]
          ores = omatm1n20.__new__(omatm1n20)
          if oarr_zeros_nd_to(1, 1, &s0, ND_LAYOUT_F, 20, &ores.arr) == 0:
            p = oarr_data(&ores.arr)
            sz = oarr_size(&ores.arr)
            for i in range(sz):
              p[i] = 1.0
            oarr_set_act_order(&ores.arr, 20)
            return ores
      elif type(shape_in) is int and shape_in >= 0:
        s0 = <int64_t>shape_in
        ores = omatm1n20.__new__(omatm1n20)
        if oarr_zeros_nd_to(1, 1, &s0, ND_LAYOUT_F, 20, &ores.arr) == 0:
          p = oarr_data(&ores.arr)
          sz = oarr_size(&ores.arr)
          for i in range(sz):
            p[i] = 1.0
          oarr_set_act_order(&ores.arr, 20)
          return ores
    d = _dense.ones(shape_in, nbases=1, order=20, layout=layout)
    return _pin_and_adopt(d)

  nrows, ncols = process_shape(shape_in)
  Fres = feoarrm1n20_ones(nrows, ncols, nip)
  return feomatm1n20.create(&Fres)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef array(object arr, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create a static array (or Gauss array when nip > 0) from scalars, sequences, buffers, or DLPack.

  Follows Rule C2: a 3-D input without explicit ``nip=`` builds a 3-D ``omatm1n20``, never a
  Gauss array. When ``nip > 0`` and a 3-D input is given, axis 0 must equal ``nip``.
  """
  cdef uint64_t ncols, nrows, i, j, k
  cdef feoarrm1n20_t Farr
  cdef feomatm1n20 Fres
  cdef np.ndarray np_arr
  cdef object src
  cdef omat d

  if nip == 0:
    if isinstance(arr, feomatm1n20):
      return arr.copy()
    if isinstance(arr, omatm1n20):
      if layout == "C":
        d = _dense.array(np.empty(0), nbases=1, order=20, layout="C")
        # Copy preserving requested layout via oarr_reshape_copy_to.
        return _project_layout_copy(&(<omatm1n20>arr).arr, "C")
      elif layout == "F":
        return _project_layout_copy(&(<omatm1n20>arr).arr, "F")
      raise ValueError("layout must be 'F' or 'C'")
    if isinstance(arr, onumm1n20):
      src = _static_to_otinum(<onumm1n20>arr)
      d = _dense.array(src, nbases=1, order=20, layout=layout)
      return _pin_and_adopt(d)
    if isinstance(arr, omat):
      return _project_layout_copy(&(<omat>arr).arr, layout)
    if isinstance(arr, dmat):
      src = np.asarray(arr)
      d = _dense.array(src, nbases=1, order=20, layout=layout)
      return _pin_and_adopt(d)
    # Fast path for real numeric arrays / buffers / DLPack without object conversion.
    if isinstance(arr, np.ndarray) and arr.dtype != object:
      d = _dense.array(arr, nbases=1, order=20, layout=layout)
      return _pin_and_adopt(d)
    if not isinstance(arr, (list, tuple)) and (
        hasattr(arr, "__dlpack__") or hasattr(arr, "__buffer__")
    ):
      d = _dense.array(arr, nbases=1, order=20, layout=layout)
      return _pin_and_adopt(d)
    src = _convert_static_leaves(arr)
    d = _dense.array(src, nbases=1, order=20, layout=layout)
    return _pin_and_adopt(d)

  # Gauss array path (nip > 0): Rule C2 uses axis 0 as integration points for 3-D inputs.
  if isinstance(arr, feomatm1n20):
    if arr.nip != nip:
      raise ValueError("nip={} does not match input nip={}".format(nip, arr.nip))
    return arr.copy()

  np_arr = np.array(arr, dtype=object)

  if np_arr.ndim == 0:
    Farr = feoarrm1n20_zeros(1, 1, nip)
    Fres = feomatm1n20.create(&Farr)
    Fres[0, 0] = np_arr.item(0)
    return Fres
  elif np_arr.ndim == 1:
    nrows = np_arr.shape[0]
    Farr = feoarrm1n20_zeros(nrows, 1, nip)
    Fres = feomatm1n20.create(&Farr)
    for i in range(nrows):
      Fres[i, 0] = np_arr[i]
    return Fres
  elif np_arr.ndim == 2:
    nrows = np_arr.shape[0]
    ncols = np_arr.shape[1]
    Farr = feoarrm1n20_zeros(nrows, ncols, nip)
    Fres = feomatm1n20.create(&Farr)
    for i in range(nrows):
      for j in range(ncols):
        Fres[i, j] = np_arr[i, j]
    return Fres
  elif np_arr.ndim == 3:
    if np_arr.shape[0] != nip:
      raise ValueError("nip={} does not match input axis 0 length {}".format(nip, np_arr.shape[0]))
    nrows = np_arr.shape[1]
    ncols = np_arr.shape[2]
    Farr = feoarrm1n20_zeros(nrows, ncols, nip)
    Fres = feomatm1n20.create(&Farr)
    for k in range(nip):
      for i in range(nrows):
        for j in range(ncols):
          Fres.set_ijk(np_arr[k, i, j], i, j, k)
    return Fres
  else:
    raise ValueError("Error: Can not create a Gauss array of such dimensions.")
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef omatm1n20 _project_layout_copy(const oarr_t* src, object layout):
  cdef int32_t lay
  cdef int32_t ndim = oarr_ndim(src)
  cdef int64_t shape[32]
  cdef int32_t d
  cdef oarr_t tmp
  cdef omatm1n20 res
  if layout == "F":
    lay = ND_LAYOUT_F
  elif layout == "C":
    lay = ND_LAYOUT_C
  else:
    raise ValueError("layout must be 'F' or 'C'")
  for d in range(ndim):
    shape[d] = oarr_shape(src, d)
  oarr_init_empty(&tmp)
  if oarr_reshape_copy_to(src, ndim, shape, lay, &tmp) != 0:
    raise MemoryError("Failed to copy array.")
  res = _project_oarr(&tmp)
  oarr_free(&tmp)
  return res
# ----------------------------------------------------------------------------------------------------
