"""
Phase 9 independent Python oracle tests for sparse C interop, Rule C2, buffer/DLPack constructors,
strided dmat interop, minimal NumPy protocol on dmat, and dmatfe/dnumfe regressions.

Written from PLAN-ndarray.md (Phase 9) and PLAN-ndarray-contracts.md (sections 1.8, 2.2, 11.2 Rule C2,
11.4, 11.8, 11.9) independently of the implementation.
"""

import array
import ctypes
import gc
import os
import subprocess
import sys

import numpy as np
import pytest

import pyoti.real as real
import pyoti.sparse as sp


# ********************************************************************************************************
# DLPack ctypes helpers (exact DLPack 1.0 ABI)
# ********************************************************************************************************

_KDL_CPU = 1
_KDL_CUDA = 2
_KDL_FLOAT = 2
_KDL_COMPLEX = 5
_DLPACK_FLAG_READ_ONLY = 1


class _DLDevice(ctypes.Structure):
    _fields_ = [("device_type", ctypes.c_int32), ("device_id", ctypes.c_int32)]


class _DLDataType(ctypes.Structure):
    _fields_ = [("code", ctypes.c_uint8), ("bits", ctypes.c_uint8), ("lanes", ctypes.c_uint16)]


class _DLTensor(ctypes.Structure):
    _fields_ = [
        ("data", ctypes.c_void_p),
        ("device", _DLDevice),
        ("ndim", ctypes.c_int32),
        ("dtype", _DLDataType),
        ("shape", ctypes.POINTER(ctypes.c_int64)),
        ("strides", ctypes.POINTER(ctypes.c_int64)),
        ("byte_offset", ctypes.c_uint64),
    ]


class _DLPackVersion(ctypes.Structure):
    _fields_ = [("major", ctypes.c_uint32), ("minor", ctypes.c_uint32)]


class _DLManagedTensor(ctypes.Structure):
    pass


_LEGACY_DELETER_T = ctypes.CFUNCTYPE(None, ctypes.POINTER(_DLManagedTensor))
_DLManagedTensor._fields_ = [
    ("dl_tensor", _DLTensor),
    ("manager_ctx", ctypes.c_void_p),
    ("deleter", _LEGACY_DELETER_T),
]


class _DLManagedTensorVersioned(ctypes.Structure):
    pass


_VERSIONED_DELETER_T = ctypes.CFUNCTYPE(None, ctypes.POINTER(_DLManagedTensorVersioned))
_DLManagedTensorVersioned._fields_ = [
    ("version", _DLPackVersion),
    ("manager_ctx", ctypes.c_void_p),
    ("deleter", _VERSIONED_DELETER_T),
    ("flags", ctypes.c_uint64),
    ("dl_tensor", _DLTensor),
]


_PyCapsule_New = ctypes.pythonapi.PyCapsule_New
_PyCapsule_New.restype = ctypes.py_object
_PyCapsule_New.argtypes = [ctypes.c_void_p, ctypes.c_char_p, ctypes.c_void_p]


def _make_dl_tensor(arr, device_type=_KDL_CPU, dtype_override=None):
    """Build a _DLTensor pointing into a NumPy array plus keep-alive buffers."""
    shape_buf = (ctypes.c_int64 * max(arr.ndim, 1))(*arr.shape)
    elem_strides = tuple(s // arr.itemsize for s in arr.strides)
    strides_buf = (ctypes.c_int64 * max(arr.ndim, 1))(*elem_strides)

    if dtype_override is not None:
        code, bits = dtype_override
    elif arr.dtype == np.float64:
        code, bits = _KDL_FLOAT, 64
    elif arr.dtype == np.float32:
        code, bits = _KDL_FLOAT, 32
    elif arr.dtype == np.float16:
        code, bits = _KDL_FLOAT, 16
    elif arr.dtype == np.complex128:
        code, bits = _KDL_COMPLEX, 128
    elif arr.dtype == np.complex64:
        code, bits = _KDL_COMPLEX, 64
    else:
        raise ValueError("unsupported test dtype %r" % (arr.dtype,))

    dl = _DLTensor()
    dl.data = arr.ctypes.data
    dl.device = _DLDevice(device_type, 0)
    dl.ndim = arr.ndim
    dl.dtype = _DLDataType(code, bits, 1)
    dl.shape = ctypes.cast(shape_buf, ctypes.POINTER(ctypes.c_int64)) if arr.ndim > 0 else None
    dl.strides = ctypes.cast(strides_buf, ctypes.POINTER(ctypes.c_int64)) if arr.ndim > 0 else None
    dl.byte_offset = 0
    return dl, shape_buf, strides_buf


class _CountingDLPack:
    """
    Minimal DLPack-only producer (no buffer protocol) that counts deleter calls.
    """

    def __init__(self, arr, versioned=True, readonly=False, device_type=_KDL_CPU,
                 dtype_override=None):
        self.arr = np.asarray(arr)
        self.versioned = versioned
        self.readonly = readonly
        self.device_type = device_type
        self.dtype_override = dtype_override
        self.deleter_calls = 0
        self._keep = []

    def __dlpack_device__(self):
        return (self.device_type, 0)

    def __dlpack__(self, *, stream=None, max_version=None, dl_device=None, copy=None):
        if self.versioned and max_version is None:
            raise TypeError("versioned exporter expects max_version")
        if not self.versioned and max_version is not None:
            raise TypeError("legacy exporter does not accept max_version")

        dl, sh_buf, st_buf = _make_dl_tensor(self.arr, self.device_type, self.dtype_override)

        if self.versioned:
            mt = _DLManagedTensorVersioned()
            mt.version = _DLPackVersion(1, 0)
            mt.manager_ctx = None
            mt.flags = _DLPACK_FLAG_READ_ONLY if self.readonly else 0
            mt.dl_tensor = dl

            def _del(_ptr):
                self.deleter_calls += 1

            cb = _VERSIONED_DELETER_T(_del)
            mt.deleter = cb
            self._keep.append((mt, cb, sh_buf, st_buf))
            return _PyCapsule_New(ctypes.addressof(mt), b"dltensor_versioned", None)

        mt = _DLManagedTensor()
        mt.dl_tensor = dl
        mt.manager_ctx = None

        def _del_legacy(_ptr):
            self.deleter_calls += 1

        cb = _LEGACY_DELETER_T(_del_legacy)
        mt.deleter = cb
        self._keep.append((mt, cb, sh_buf, st_buf))
        return _PyCapsule_New(ctypes.addressof(mt), b"dltensor", None)


def _gc():
    for _ in range(3):
        gc.collect()


def _isolated(code):
    env = dict(os.environ, PYTHONPATH=os.pathsep.join(p for p in sys.path if p))
    return subprocess.run([sys.executable, "-c", code], capture_output=True, text=True,
                          env=env, timeout=120, check=False)


def _make_sparse(shape, seed=0, order=2):
    rng = np.random.default_rng(seed)
    re = rng.standard_normal(shape)
    im1 = rng.standard_normal(shape)
    im2 = rng.standard_normal(shape)
    arr = sp.array(re) + sp.e(1, order=order) * sp.array(im1)
    if order >= 2:
        arr = arr + sp.e([1, 2], order=order) * sp.array(im2)
    return arr, re


# ********************************************************************************************************
# 1. matso.real read-only zero-copy strided view
# ********************************************************************************************************


@pytest.mark.parametrize("shape", [(), (4,), (3, 4), (0, 3), (0,), (0, 0)])
def test_matso_real_view_properties_across_shapes(shape):
    """
    matso.real is a read-only zero-copy strided view across 0-D, 1-D, 2-D, and empty shapes.
    """
    A, re = _make_sparse(shape, seed=11)
    view = A.real

    assert isinstance(view, np.ndarray)
    assert view.dtype == np.float64
    assert view.shape == shape
    assert not view.flags.writeable
    np.testing.assert_array_equal(view, re)

    if view.size > 0:
        assert np.shares_memory(view, A.real)
        with pytest.raises(ValueError, match="read-only"):
            view[(0,) * view.ndim] = 999.0


def test_matso_real_view_live_reflection():
    """
    Mutating A[i, j] is immediately visible through an existing A.real view.
    """
    A, re = _make_sparse((3, 4), seed=5)
    view = A.real

    A[1, 2] = 123.5 + sp.e(1, order=2) * 7.0
    A[0, 0] = -42.25
    assert view[1, 2] == 123.5
    assert view[0, 0] == -42.25
    assert view[2, 3] == re[2, 3]


def test_matso_real_view_lifetime_in_process():
    """
    A view (and a sliced view) stays valid and exact after the parent matso is deleted.
    """
    A, re = _make_sparse((4, 5), seed=21)
    v = A.real
    sv = A.real[::2, ::-1]
    expected_v = re.copy()
    expected_sv = re[::2, ::-1].copy()

    del A
    _gc()

    assert not v.flags.writeable
    assert not sv.flags.writeable
    np.testing.assert_array_equal(v, expected_v)
    np.testing.assert_array_equal(sv, expected_sv)


def test_matso_real_view_lifetime_subprocess():
    """
    Subprocess check: deleting matso with live .real and sliced views exits cleanly (no UAF).
    """
    code = (
        "import gc, numpy as np, pyoti.sparse as sp\n"
        "re = np.arange(20.0).reshape(4, 5)\n"
        "A = sp.array(re) + sp.e(1, order=2) * 3.0\n"
        "v = A.real\n"
        "sv = A.real[::2, ::-1]\n"
        "del A\n"
        "gc.collect(); gc.collect()\n"
        "assert np.array_equal(v, re)\n"
        "assert np.array_equal(sv, re[::2, ::-1])\n"
        "assert not v.flags.writeable\n"
    )
    proc = _isolated(code)
    assert proc.returncode == 0, proc.stdout + proc.stderr


# ********************************************************************************************************
# 2. Buffer & DLPack constructors (sp.matso, sp.array, real.array)
# ********************************************************************************************************


def _constructor_inputs():
    base = np.arange(1.0, 13.0, dtype=np.float64).reshape(3, 4)
    raw = np.zeros(12 * 9, dtype=np.uint8)
    dt_unaligned = np.dtype([("pad", np.uint8), ("val", np.float64)], align=False)
    unaligned = raw.view(dt_unaligned)["val"].reshape(3, 4)
    unaligned[...] = base

    return [
        ("c-f64", base.copy(), base),
        ("f-f64", np.asfortranarray(base), base),
        ("strided", base[::2, ::2], base[::2, ::2]),
        ("negative", base[::-1, ::-1], base[::-1, ::-1]),
        ("int32", base.astype(np.int32), base),
        ("int64", base.astype(np.int64), base),
        ("float32", base.astype(np.float32), base.astype(np.float32).astype(np.float64)),
        ("bswap-f64", base.astype(">f8"), base),
        ("unaligned-f64", unaligned, base),
        ("memoryview", memoryview(base.copy()), base),
        ("array-d", array.array("d", [1.0, 2.0, 3.0, 4.0]), np.array([1.0, 2.0, 3.0, 4.0])),
        ("array-f", array.array("f", [1.5, 2.5, 3.5]), np.array([1.5, 2.5, 3.5])),
        ("dmat", real.array(base.copy()), base),
    ]


@pytest.mark.parametrize("name, obj, expected", _constructor_inputs(),
                         ids=[x[0] for x in _constructor_inputs()])
@pytest.mark.parametrize("ctor", [sp.matso, sp.array, real.array],
                         ids=["sp.matso", "sp.array", "real.array"])
def test_buffer_constructors(ctor, name, obj, expected):
    """
    sp.matso, sp.array, and real.array accept buffers across layouts, dtypes, byte-swapped,
    unaligned views, memoryview, array.array, and real.dmat.
    """
    res = ctor(obj)
    got = res.to_numpy() if ctor is real.array else np.asarray(res.real)
    assert res.shape == expected.shape
    np.testing.assert_array_equal(got, expected)


@pytest.mark.parametrize("versioned, readonly", [(True, False), (True, True), (False, False)],
                         ids=["versioned-rw", "versioned-ro", "legacy"])
@pytest.mark.parametrize("ctor", [sp.matso, sp.array, real.array],
                         ids=["sp.matso", "sp.array", "real.array"])
def test_dlpack_constructors_and_deleter_called_once(ctor, versioned, readonly):
    """
    DLPack versioned (rw & READ_ONLY) and legacy capsules construct arrays and call deleter once.
    """
    arr = np.arange(1.0, 7.0, dtype=np.float64).reshape(2, 3)
    exp = _CountingDLPack(arr, versioned=versioned, readonly=readonly)
    res = ctor(exp)
    got = res.to_numpy() if ctor is real.array else np.asarray(res.real)
    assert res.shape == (2, 3)
    np.testing.assert_array_equal(got, arr)

    del res
    _gc()
    assert exp.deleter_calls == 1


@pytest.mark.parametrize("ctor", [sp.matso, sp.array, real.array],
                         ids=["sp.matso", "sp.array", "real.array"])
def test_dlpack_rejections(ctor):
    """
    Non-CPU device raises ValueError; complex and float16 dtypes raise TypeError.
    """
    f64 = np.ones((2, 2), dtype=np.float64)
    c128 = np.ones((2, 2), dtype=np.complex128)
    f16 = np.ones((2, 2), dtype=np.float16)

    bad_dev = _CountingDLPack(f64, versioned=True, device_type=_KDL_CUDA)
    with pytest.raises(ValueError):
        ctor(bad_dev)

    bad_cplx = _CountingDLPack(c128, versioned=True)
    with pytest.raises(TypeError):
        ctor(bad_cplx)

    bad_f16 = _CountingDLPack(f16, versioned=True)
    with pytest.raises(TypeError):
        ctor(bad_f16)


def test_sparse_array_object_ndarray_with_oti_scalars():
    """
    np.ndarray(dtype=object) containing OTI scalars still constructs a matso correctly.
    """
    e1 = sp.e(1, order=2)
    e2 = sp.e(2, order=2)
    obj = np.empty((2, 2), dtype=object)
    obj[0, 0] = 1.0 + e1
    obj[0, 1] = 2.0 * e2
    obj[1, 0] = 3.0 + e1 * e2
    obj[1, 1] = 4.0

    A = sp.array(obj)
    assert isinstance(A, sp.matso)
    assert A.shape == (2, 2)
    np.testing.assert_array_equal(A.real, [[1.0, 0.0], [3.0, 4.0]])
    assert A[0, 0].get_deriv([1]) == 1.0
    assert A[0, 1].get_deriv([2]) == 2.0
    assert A[1, 0].get_deriv([1, 2]) == 1.0


# ********************************************************************************************************
# 3. Rule C2 (settled 2026-12-19) in pyoti.real and pyoti.sparse
# ********************************************************************************************************


@pytest.mark.parametrize("mod", [real, sp], ids=["real", "sparse"])
@pytest.mark.parametrize("nip_kw", [{}, {"nip": 0}], ids=["no-nip", "nip-0"])
@pytest.mark.parametrize("inp_kind", ["ndarray", "nested-list"])
def test_rule_c2_3d_without_nip_raises_rank_error(mod, nip_kw, inp_kind):
    """
    Rule C2: array(x3d) without nip= (or nip=0) raises ValueError matching "at most 2 dimensions".
    """
    data = np.arange(24.0).reshape(2, 3, 4) if inp_kind == "ndarray" else [[[1.0, 2.0]], [[3.0, 4.0]]]
    with pytest.raises(ValueError, match="at most 2 dimensions"):
        mod.array(data, **nip_kw)


@pytest.mark.parametrize("mod, gcls", [(real, real.dmatfe), (sp, sp.matsofe)],
                         ids=["real", "sparse"])
def test_rule_c2_3d_with_matching_first_axis_nip(mod, gcls):
    """
    Rule C2: array(x3d, nip=x3d.shape[0]) builds a Gauss array with FIRST axis as integration points.
    """
    x3d = np.arange(24.0).reshape(2, 3, 4)
    G = mod.array(x3d, nip=2)
    assert isinstance(G, gcls)
    assert G.nip == 2
    assert G.shape == (3, 4)
    for ip in range(2):
        ip_arr = G.get_ip(ip)
        got = ip_arr.to_numpy() if mod is real else np.asarray(ip_arr.real)
        np.testing.assert_array_equal(got, x3d[ip])


def test_rule_c2_3d_object_array_of_oti_scalars_with_nip():
    """
    Rule C2: 3-D object array of OTI scalars with nip=shape[0] preserves (ip, r, c) placement.
    """
    obj = np.empty((2, 2, 3), dtype=object)
    for ip in range(2):
        for r in range(2):
            for c in range(3):
                obj[ip, r, c] = float(ip * 100 + r * 10 + c) + sp.e(1, order=1) * float(ip + r + c)

    G = sp.array(obj, nip=2)
    assert isinstance(G, sp.matsofe)
    assert G.nip == 2
    assert G.shape == (2, 3)
    for ip in range(2):
        mat = G.get_ip(ip)
        for r in range(2):
            for c in range(3):
                assert mat[r, c].real == float(ip * 100 + r * 10 + c)
                assert mat[r, c].get_deriv([1]) == float(ip + r + c)


@pytest.mark.parametrize("mod", [real, sp], ids=["real", "sparse"])
@pytest.mark.parametrize("wrong_nip", [4, 3, 5], ids=["matches-last-axis", "matches-mid-axis", "other"])
def test_rule_c2_3d_with_wrong_nip_raises(mod, wrong_nip):
    """
    Rule C2: array(x3d, nip=wrong) (including matching the last axis!) raises ValueError.
    """
    x3d = np.arange(24.0).reshape(2, 3, 4)
    with pytest.raises(ValueError):
        mod.array(x3d, nip=wrong_nip)


@pytest.mark.parametrize("mod, gcls", [(real, real.dmatfe), (sp, sp.matsofe)],
                         ids=["real", "sparse"])
def test_rule_c2_2d_and_existing_matrix_with_nip(mod, gcls):
    """
    Rule C2: array(x2d, nip=K) and array(existing, nip=2) replicate the matrix at every point.
    """
    x2d = np.array([[1.0, 2.0], [3.0, 4.0]])
    G2 = mod.array(x2d, nip=3)
    assert isinstance(G2, gcls)
    assert G2.nip == 3
    assert G2.shape == (2, 2)
    for ip in range(3):
        got = G2.get_ip(ip).to_numpy() if mod is real else np.asarray(G2.get_ip(ip).real)
        np.testing.assert_array_equal(got, x2d)

    existing = mod.array(x2d)
    Ge = mod.array(existing, nip=2)
    assert isinstance(Ge, gcls)
    assert Ge.nip == 2
    assert Ge.shape == (2, 2)
    for ip in range(2):
        got = Ge.get_ip(ip).to_numpy() if mod is real else np.asarray(Ge.get_ip(ip).real)
        np.testing.assert_array_equal(got, x2d)


# ********************************************************************************************************
# 4. Mixed strided dmat with matso and matsofe
# ********************************************************************************************************


def _dmat_variants(shape, seed=0):
    rng = np.random.default_rng(seed)
    big = rng.uniform(1.0, 4.0, size=(shape[0] * 2 + 1, shape[1] * 2 + 1))
    base = big[:shape[0], :shape[1]].copy()
    sl = (slice(1, 1 + shape[0] * 2, 2), slice(1, 1 + shape[1] * 2, 2))
    return [
        ("transpose", real.array(base.T.copy()).T, base),
        ("sliced", real.array(big)[sl], big[sl]),
        ("reversed", real.array(base[::-1, ::-1].copy())[::-1, ::-1], base),
        ("f-order", real.array(np.asfortranarray(base)), base),
    ]


@pytest.mark.parametrize("kind", ["transpose", "sliced", "reversed", "f-order"])
def test_strided_dmat_with_matso(kind):
    """
    Strided/transposed/reversed/F-order dmat works in +, -, *, /, @, dot, dot_product, out= with matso.
    """
    shape = (2, 3)
    d_map = {k: (d, ref) for k, d, ref in _dmat_variants(shape, seed=7)}
    dl_map = {k: (d, ref) for k, d, ref in _dmat_variants((3, 2), seed=9)}
    D, dr = d_map[kind]
    DL, dlr = dl_map[kind]
    A, ar = _make_sparse(shape, seed=3, order=1)
    B, br = _make_sparse((3, 2), seed=4, order=1)

    np.testing.assert_allclose((D + A).real, dr + ar, rtol=1e-12)
    np.testing.assert_allclose((A - D).real, ar - dr, rtol=1e-12)
    np.testing.assert_allclose((D - A).real, dr - ar, rtol=1e-12)
    np.testing.assert_allclose((D * A).real, dr * ar, rtol=1e-12)
    np.testing.assert_allclose((D / A).real, dr / ar, rtol=1e-12)
    np.testing.assert_allclose((A / D).real, ar / dr, rtol=1e-12)
    np.testing.assert_allclose((A @ DL).real, ar @ dlr, rtol=1e-12)
    np.testing.assert_allclose((D @ B).real, dr @ br, rtol=1e-12)
    np.testing.assert_allclose(sp.dot(A, DL).real, np.dot(ar, dlr), rtol=1e-12)
    np.testing.assert_allclose(sp.dot(D, B).real, np.dot(dr, br), rtol=1e-12)
    np.testing.assert_allclose(sp.dot_product(D, A).real, np.sum(dr * ar), rtol=1e-12)

    out = sp.zeros(shape, nbases=1, order=1)
    sp.mul(D, A, out=out)
    np.testing.assert_allclose(out.real, dr * ar, rtol=1e-12)


@pytest.mark.parametrize("kind", ["transpose", "sliced", "reversed", "f-order"])
def test_strided_dmat_with_matsofe(kind):
    """
    Strided/transposed/reversed/F-order dmat works in +, -, *, /, @, dot, dot_product, out= with matsofe.
    """
    shape = (2, 3)
    nip = 3
    d_map = {k: (d, ref) for k, d, ref in _dmat_variants(shape, seed=13)}
    dl_map = {k: (d, ref) for k, d, ref in _dmat_variants((3, 2), seed=15)}
    D, dr = d_map[kind]
    DL, dlr = dl_map[kind]

    rng = np.random.default_rng(17)
    fr = rng.uniform(1.0, 3.0, size=(nip, shape[0], shape[1]))
    gr = rng.uniform(1.0, 3.0, size=(nip, 3, 2))
    F = sp.array(fr, nip=nip) + sp.e(1, order=1)
    G = sp.array(gr, nip=nip) + sp.e(1, order=1)

    for ip in range(nip):
        np.testing.assert_allclose((D + F).get_ip(ip).real, dr + fr[ip], rtol=1e-12)
        np.testing.assert_allclose((F - D).get_ip(ip).real, fr[ip] - dr, rtol=1e-12)
        np.testing.assert_allclose((D * F).get_ip(ip).real, dr * fr[ip], rtol=1e-12)
        np.testing.assert_allclose((F / D).get_ip(ip).real, fr[ip] / dr, rtol=1e-12)
        np.testing.assert_allclose((F @ DL).get_ip(ip).real, fr[ip] @ dlr, rtol=1e-12)
        np.testing.assert_allclose((D @ G).get_ip(ip).real, dr @ gr[ip], rtol=1e-12)
        np.testing.assert_allclose(sp.dot(D, G).get_ip(ip).real, np.dot(dr, gr[ip]), rtol=1e-12)
        np.testing.assert_allclose(sp.dot_product(D, F)[ip].real, np.sum(dr * fr[ip]), rtol=1e-12)

    out = sp.zeros(shape, nip=nip, nbases=1, order=1)
    sp.sum(D, F, out=out)
    for ip in range(nip):
        np.testing.assert_allclose(out.get_ip(ip).real, dr + fr[ip], rtol=1e-12)


# ********************************************************************************************************
# 5. Minimal 2.0.0 NumPy protocol on dmat
# ********************************************************************************************************


def test_dmat_minimal_numpy_protocol():
    """
    ndarray (op) dmat defers to dmat operators; rank-3 ndarray raises ValueError.
    """
    v = np.arange(1.0, 5.0)
    D = real.array(v)

    for res, want in [
        (np.array([2.0]) * D, 2.0 * v),
        (D * np.array([2.0]), v * 2.0),
        (D * np.arange(4.0), v * np.arange(4.0)),
        (np.array([2.0]) + D, 2.0 + v),
        (D + np.array([2.0]), v + 2.0),
        (np.array([10.0]) - D, 10.0 - v),
        (D - np.array([1.0]), v - 1.0),
        (np.array([12.0]) / D, 12.0 / v),
        (D / np.array([2.0]), v / 2.0),
    ]:
        assert isinstance(res, real.dmat)
        np.testing.assert_allclose(res.to_numpy(), want, rtol=1e-12)

    M = real.array(np.arange(1.0, 7.0).reshape(2, 3))
    r_mm = np.arange(1.0, 7.0).reshape(3, 2) @ M
    assert isinstance(r_mm, real.dmat)
    np.testing.assert_allclose(r_mm.to_numpy(), np.arange(1.0, 7.0).reshape(3, 2) @ M.to_numpy())

    r_mm2 = M @ np.arange(1.0, 7.0).reshape(3, 2)
    assert isinstance(r_mm2, real.dmat)
    np.testing.assert_allclose(r_mm2.to_numpy(), M.to_numpy() @ np.arange(1.0, 7.0).reshape(3, 2))

    with pytest.raises(ValueError):
        _ = D + np.ones((2, 2, 2))

    with pytest.raises(ValueError):
        _ = np.ones((2, 2, 2)) * D


# ********************************************************************************************************
# 6. dmatfe / dnumfe regression checks
# ********************************************************************************************************


def test_dmatfe_and_dnumfe_regressions():
    """
    - real_numpy has shape (nrows, ncols, nip)
    - dmatfe.real is a dmatfe copy
    - dnumfe.real is 1-D (nip,)
    - Matrix indexing rule (11.8)
    - det / inv for n = 4
    """
    nip = 3
    x3d = np.arange(1.0, 1.0 + nip * 2 * 4).reshape(nip, 2, 4)
    G = real.array(x3d, nip=nip)

    # real_numpy shape is (nrows, ncols, nip)
    rn = G.real_numpy
    assert isinstance(rn, np.ndarray)
    assert rn.shape == (2, 4, nip)
    for ip in range(nip):
        np.testing.assert_array_equal(rn[:, :, ip], x3d[ip])

    # dmatfe.real is a dmatfe copy
    Gc = G.real
    assert isinstance(Gc, real.dmatfe)
    assert Gc.shape == (2, 4) and Gc.nip == nip
    Gc[0, 0] = -999.0
    assert G.get_ip(0)[0, 0] != -999.0

    # dnumfe.real is 1-D (nip,)
    s = G[1, 2]
    assert isinstance(s, real.dnumfe)
    sr = s.real
    assert isinstance(sr, np.ndarray)
    assert sr.shape == (nip,)
    for ip in range(nip):
        assert sr[ip] == x3d[ip, 1, 2]

    # Matrix indexing rule (11.8): integer keeps its axis; 3-index raises IndexError
    row = G[1]
    assert isinstance(row, real.dmatfe)
    assert row.shape == (1, 4) and row.nip == nip
    col = G[:, 2]
    assert isinstance(col, real.dmatfe)
    assert col.shape == (2, 1) and col.nip == nip
    with pytest.raises(IndexError):
        _ = G[0, 0, 0]

    # det / inv for n = 4
    rng = np.random.default_rng(42)
    mats = np.array([rng.standard_normal((4, 4)) + 4.0 * np.eye(4) for _ in range(nip)])
    A4 = real.array(mats, nip=nip)
    det4 = real.det(A4)
    inv4 = real.inv(A4)
    for ip in range(nip):
        np.testing.assert_allclose(det4[ip], np.linalg.det(mats[ip]), rtol=1e-10)
        np.testing.assert_allclose(inv4.get_ip(ip).to_numpy(), np.linalg.inv(mats[ip]), rtol=1e-10)


# ********************************************************************************************************
# 7. M1 review regressions
# ********************************************************************************************************


def test_m1_matso_real_reinit_guard():
    """
    Re-initializing a matso while a .real view is alive raises BufferError and preserves the view;
    once the view is released, re-init succeeds.
    """
    A, re = _make_sparse((3, 4), seed=31, order=2)
    orig = re.copy()
    v = A.real

    with pytest.raises(BufferError):
        A.__init__(np.zeros((2, 2)))

    np.testing.assert_array_equal(v, orig)

    del v
    _gc()

    A.__init__(np.zeros((2, 2)))
    assert A.shape == (2, 2)
    np.testing.assert_array_equal(A.real, np.zeros((2, 2)))


def test_m1_dmatfe_array_ufunc_none():
    """
    dmatfe sets __array_ufunc__ = None so np.ones((2, 2)) + dmfe defers to dmatfe (not object ndarray).
    """
    dmfe = real.zeros((2, 2), nip=3) + 2.0
    res = np.ones((2, 2)) + dmfe
    assert isinstance(res, real.dmatfe)
    assert res.shape == (2, 2) and res.nip == 3
    for ip in range(3):
        np.testing.assert_allclose(res.get_ip(ip).to_numpy(), np.full((2, 2), 3.0), rtol=1e-12)


@pytest.mark.parametrize("mod", [sp, real], ids=["sparse", "real"])
def test_m1_object_array_with_dict_raises_type_error(mod):
    """
    Object ndarrays holding unsupported Python objects (e.g. dict) raise TypeError.
    """
    bad = np.array([[{"x": 1}]], dtype=object)
    with pytest.raises(TypeError):
        mod.array(bad)
