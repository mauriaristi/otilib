# Creators for static module {module_name} (fixed k={nbases}, p={oti_order}).
# Arrays (nip == 0) are fixed-(k, p) subclasses of pyoti.dense.omat with NumPy shapes, layout=,
# and Rule C2 (3-D input without nip= builds a 3-D static array, never a Gauss array).

# ****************************************************************************************************
cdef object _convert_static_leaves(object obj):
  if isinstance(obj, {num_pytype}):
    return _static_to_otinum(<{num_pytype}>obj)
  if isinstance(obj, (list, tuple)):
    return [_convert_static_leaves(x) for x in obj]
  if isinstance(obj, np.ndarray) and obj.dtype == object:
    return np.array([_convert_static_leaves(x) for x in obj.flat], dtype=object).reshape(obj.shape)
  return obj
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef e( object hum_dir, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a {num_pytype} (or {fenum_pytype} when nip > 0) with value 1 along hum_dir.
  """
  cdef imdir_t indx_hd
  cdef ord_t order_hd
  cdef object res
  cdef {num_type} ores
  cdef {fenum_pytype} fres

  [indx_hd, order_hd] = imdir(hum_dir)

  if nip == 0:
    ores = {num_func}_create_r(0.0)
    {num_func}_set_item(1.0, indx_hd, order_hd, &ores)
    res = {num_pytype}.create(&ores)
  else:
    fres = {fenum_pytype}(0.0, nip)
    {fenum_func}_set_im_r(1.0, indx_hd, order_hd, &fres.num)
    res = fres
  return res
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef zero(bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a scalar with real value 0 and all imaginary coefficients 0.
  """
  cdef {num_type} ores
  if nip == 0:
    ores = {num_func}_create_r(0.0)
    return {num_pytype}.create(&ores)
  return {fenum_pytype}(0.0, nip)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef one(bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a scalar with real value 1 and all imaginary coefficients 0.
  """
  cdef {num_type} ores
  if nip == 0:
    ores = {num_func}_create_r(1.0)
    return {num_pytype}.create(&ores)
  return {fenum_pytype}(1.0, nip)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef number(coeff_t num, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0):
  """
  Create a scalar with real value num and all imaginary coefficients 0.
  """
  cdef {num_type} ores
  if nip == 0:
    ores = {num_func}_create_r(num)
    return {num_pytype}.create(&ores)
  return {fenum_pytype}(num, nip)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef eye(uint64_t size, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create identity matrix of shape (size, size).
  """
  cdef {fearr_type} Fres
  cdef omat d

  if nip == 0:
    d = _dense.eye(size, nbases={nbases}, order={oti_order}, layout=layout)
    return _pin_and_adopt(d)

  Fres = {fearr_func}_eye(size, nip)
  return {fearr_pytype}.create(&Fres)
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
  cdef {fearr_type} Fres
  cdef omat d

  if nip == 0:
    d = _dense.zeros(shape_in, nbases={nbases}, order={oti_order}, layout=layout)
    return _pin_and_adopt(d)

  nrows, ncols = process_shape(shape_in)
  Fres = {fearr_func}_zeros(nrows, ncols, nip)
  return {fearr_pytype}.create(&Fres)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef ones(object shape_in, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create a one-filled static array of shape shape_in (NumPy shapes for nip == 0).
  """
  cdef uint64_t ncols, nrows
  cdef {fearr_type} Fres
  cdef omat d

  if nip == 0:
    d = _dense.ones(shape_in, nbases={nbases}, order={oti_order}, layout=layout)
    return _pin_and_adopt(d)

  nrows, ncols = process_shape(shape_in)
  Fres = {fearr_func}_ones(nrows, ncols, nip)
  return {fearr_pytype}.create(&Fres)
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cpdef array(object arr, bases_t nbases = 0, ord_t order = 0, uint64_t nip = 0, object layout = "F"):
  """
  Create a static array (or Gauss array when nip > 0) from scalars, sequences, buffers, or DLPack.

  Follows Rule C2: a 3-D input without explicit ``nip=`` builds a 3-D ``{arr_pytype}``, never a
  Gauss array. When ``nip > 0`` and a 3-D input is given, axis 0 must equal ``nip``.
  """
  cdef uint64_t ncols, nrows, i, j, k
  cdef {fearr_type} Farr
  cdef {fearr_pytype} Fres
  cdef np.ndarray np_arr
  cdef object src
  cdef omat d

  if nip == 0:
    if isinstance(arr, {fearr_pytype}):
      return arr.copy()
    if isinstance(arr, {arr_pytype}):
      if layout == "C":
        d = _dense.array(np.empty(0), nbases={nbases}, order={oti_order}, layout="C")
        # Copy preserving requested layout via oarr_reshape_copy_to.
        return _project_layout_copy(&(<{arr_pytype}>arr).arr, "C")
      elif layout == "F":
        return _project_layout_copy(&(<{arr_pytype}>arr).arr, "F")
      raise ValueError("layout must be 'F' or 'C'")
    if isinstance(arr, {num_pytype}):
      src = _static_to_otinum(<{num_pytype}>arr)
      d = _dense.array(src, nbases={nbases}, order={oti_order}, layout=layout)
      return _pin_and_adopt(d)
    if isinstance(arr, omat):
      return _project_layout_copy(&(<omat>arr).arr, layout)
    if isinstance(arr, dmat):
      src = np.asarray(arr)
      d = _dense.array(src, nbases={nbases}, order={oti_order}, layout=layout)
      return _pin_and_adopt(d)
    # Fast path for real numeric arrays / buffers / DLPack without object conversion.
    if isinstance(arr, np.ndarray) and arr.dtype != object:
      d = _dense.array(arr, nbases={nbases}, order={oti_order}, layout=layout)
      return _pin_and_adopt(d)
    if not isinstance(arr, (list, tuple)) and (
        hasattr(arr, "__dlpack__") or hasattr(arr, "__buffer__")
    ):
      d = _dense.array(arr, nbases={nbases}, order={oti_order}, layout=layout)
      return _pin_and_adopt(d)
    src = _convert_static_leaves(arr)
    d = _dense.array(src, nbases={nbases}, order={oti_order}, layout=layout)
    return _pin_and_adopt(d)

  # Gauss array path (nip > 0): Rule C2 uses axis 0 as integration points for 3-D inputs.
  if isinstance(arr, {fearr_pytype}):
    if arr.nip != nip:
      raise ValueError("nip={{}} does not match input nip={{}}".format(nip, arr.nip))
    return arr.copy()

  np_arr = np.array(arr, dtype=object)

  if np_arr.ndim == 0:
    Farr = {fearr_func}_zeros(1, 1, nip)
    Fres = {fearr_pytype}.create(&Farr)
    Fres[0, 0] = np_arr.item(0)
    return Fres
  elif np_arr.ndim == 1:
    nrows = np_arr.shape[0]
    Farr = {fearr_func}_zeros(nrows, 1, nip)
    Fres = {fearr_pytype}.create(&Farr)
    for i in range(nrows):
      Fres[i, 0] = np_arr[i]
    return Fres
  elif np_arr.ndim == 2:
    nrows = np_arr.shape[0]
    ncols = np_arr.shape[1]
    Farr = {fearr_func}_zeros(nrows, ncols, nip)
    Fres = {fearr_pytype}.create(&Farr)
    for i in range(nrows):
      for j in range(ncols):
        Fres[i, j] = np_arr[i, j]
    return Fres
  elif np_arr.ndim == 3:
    if np_arr.shape[0] != nip:
      raise ValueError("nip={{}} does not match input axis 0 length {{}}".format(nip, np_arr.shape[0]))
    nrows = np_arr.shape[1]
    ncols = np_arr.shape[2]
    Farr = {fearr_func}_zeros(nrows, ncols, nip)
    Fres = {fearr_pytype}.create(&Farr)
    for k in range(nip):
      for i in range(nrows):
        for j in range(ncols):
          Fres.set_ijk(np_arr[k, i, j], i, j, k)
    return Fres
  else:
    raise ValueError("Error: Can not create a Gauss array of such dimensions.")
# ----------------------------------------------------------------------------------------------------


# ****************************************************************************************************
cdef {arr_pytype} _project_layout_copy(const oarr_t* src, object layout):
  cdef int32_t lay
  cdef int32_t ndim = oarr_ndim(src)
  cdef int64_t shape[32]
  cdef int32_t d
  cdef oarr_t tmp
  cdef {arr_pytype} res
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
