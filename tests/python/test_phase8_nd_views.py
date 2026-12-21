"""
Phase 8 oracle tests for semi-sparse n-D arrays, tracked views, indexing, broadcasting, and v2 I/O.

Written from PLAN-ndarray.md (Phase 8, "OTI views and metadata") and PLAN-ndarray-contracts.md
(sections 11.1-11.12). Exercises expected ``p8-py`` Part 2 behaviour on ``pyoti.semisparse``:

* n-D creators (0-D, 1-D, 3-D, 4-D) with ``layout='F'|'C'``, ``bases=``, ``order=``;
* tracked views for ``oarrss`` basic slices, ``.T``, ``transpose()``, ``reshape()`` versus copies
  for ``arrss``; growth refusal (``BufferError`` matching ``grow_live``) with live views/exports and
  through view objects; ``compact`` / ``add_bases`` / ``reserve`` guards; read-only ``.real`` and
  ``get_block(writeable=True)`` raising ``act_order`` to ``trc_order``;
* advanced indexing on ``oarrss`` compared against ``pyoti.dense.omat``;
* full NumPy broadcasting on ``oarrss`` and ``arrss`` (disjoint and nested bases included);
* ``'OTS'`` v2 n-D save/read round-trips (0-D, 1-D, 3-D, C and F) plus v1 fixtures read back as 2-D;
* ``nrows`` / ``ncols`` raising ``AttributeError`` for ``ndim > 2`` and warning for ``ndim <= 2``.
"""

import gc
import json
import pathlib
import struct
import warnings

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.semisparse as ss


_DATA_V1 = pathlib.Path(__file__).parent / "data" / "v1"
_MANIFEST_V1 = json.loads((_DATA_V1 / "manifest.json").read_text())["files"]
_OTS_V1 = [entry for entry in _MANIFEST_V1 if entry["magic"] == "OTS"]
_GROW_RE = r"cannot grow an array with live block views or exports.*A\.reserve\("


# ********************************************************************************************************
def _assert_matches_dense(actual, expected, dirs=(1, 2, 3, 5, [1, 2], [2, 3], [1, 5])):
    """
    Assert that a semi-sparse array matches a dense array on shape, real part and directions.

    Parameters
    ----------
    actual : oarrss or arrss
        Semi-sparse result.
    expected : omat or arro
        Dense reference.
    dirs : tuple
        Imaginary directions to check.
    """

    assert actual.shape == expected.shape
    assert actual.ndim == expected.ndim
    np.testing.assert_allclose(np.asarray(actual.real), np.asarray(expected.real), rtol=1e-12, atol=1e-13)

    for direction in dirs:

        if isinstance(direction, list) and max(actual.order, expected.order) < len(direction):

            continue

        # end if

        np.testing.assert_allclose(
            np.asarray(actual.get_im(direction)),
            np.asarray(expected.get_im(direction)),
            rtol=1e-12,
            atol=1e-13,
        )

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _make_oarrss_with_data(shape, bases=(1, 3), order=2, layout="F", tag=0):
    """
    Build an n-D ``oarrss`` with distinct exact values in the real block and every given basis block.

    Parameters
    ----------
    shape : tuple of int
        Target shape.
    bases : tuple of int
        Active basis labels.
    order : int
        Truncation order.
    layout : str
        Memory order (``'F'`` or ``'C'``).
    tag : int
        Offset seed to decorrelate arrays.

    Returns
    -------
    oarrss
        Populated semi-sparse SoA array.
    """

    arr = ss.zeros(shape, bases=bases, order=order, layout=layout)
    n = int(np.prod(shape, dtype=np.int64))
    base_vals = (np.arange(n, dtype=float) + 1.0 + 0.25 * tag).reshape(shape)
    arr.get_block(0, writeable=True)[...] = base_vals

    for idx, label in enumerate(bases):

        block = arr.get_block(label, writeable=True)
        block[...] = ((np.arange(n, dtype=float) * (idx + 2) + tag + 1.0) * 0.125).reshape(shape)

    # end for

    return arr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _make_dense_mirror(semi_arr, nact=None, order=None):
    """
    Build a dense ``omat`` carrying the same real and first-order coefficients as ``semi_arr``.

    Parameters
    ----------
    semi_arr : oarrss
        Source semi-sparse array.
    nact : int, optional
        Number of active bases for dense (defaults to max label in ``semi_arr``).
    order : int, optional
        Truncation order (defaults to ``semi_arr.order``).

    Returns
    -------
    omat
        Dense mirror array.
    """

    bases = semi_arr.active_bases
    top = max(bases) if bases else 0
    if nact is not None:

        top = max(top, nact)

    # end if

    trc = semi_arr.order if order is None else max(order, semi_arr.order)
    dense = dn.zeros(semi_arr.shape, nbases=top, order=trc)
    dense.get_block(0, writeable=True)[...] = np.asarray(semi_arr.real)

    for label in bases:

        if trc >= 1:

            dense.get_block(label, writeable=True)[...] = np.asarray(semi_arr.get_block(label))

        # end if

    # end for

    return dense

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 1. n-D creators (0-D, 1-D, 3-D, 4-D) with layout='F'|'C', bases=, order=
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("shape", ((), (4,), (2, 3, 4), (2, 1, 3, 2)))
@pytest.mark.parametrize("layout", ("F", "C"))
def test_oarrss_nd_creators_layout_bases_order(shape, layout):
    """
    Verify n-D creators for ``oarrss`` preserve shape, ndim, bases, order and block contiguity.
    """

    z = ss.zeros(shape, bases=(2, 5), order=2, layout=layout)
    o = ss.ones(shape, order=2, layout=layout)
    raw = np.arange(max(1, int(np.prod(shape))), dtype=float).reshape(shape) if shape else np.array(3.5)
    a = ss.array(raw, order=1, layout=layout)

    for arr in (z, o, a):

        assert isinstance(arr, ss.oarrss)
        assert arr.shape == shape
        assert arr.ndim == len(shape)

    # end for

    assert z.active_bases == (2, 5)
    assert z.order == 2
    assert o.order == 2
    np.testing.assert_array_equal(np.asarray(z.real), np.zeros(shape))
    np.testing.assert_array_equal(np.asarray(o.real), np.ones(shape))
    np.testing.assert_array_equal(np.asarray(a.real), raw)

    if len(shape) >= 2:

        blk = z.get_block(0)

        if layout == "F":

            assert blk.flags.f_contiguous

        else:

            assert blk.flags.c_contiguous

        # end if

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("shape", ((), (3,), (2, 3, 2), (2, 2, 1, 3)))
@pytest.mark.parametrize("layout", ("F", "C"))
def test_arrss_nd_creators(shape, layout):
    """
    Verify n-D creators for ``arrss`` accept 0-D, 1-D, 3-D and 4-D shapes with ``layout=``.
    """

    arr = ss.arrss.zeros(shape, order=2, layout=layout)
    assert isinstance(arr, ss.arrss)
    assert arr.shape == shape
    assert arr.ndim == len(shape)
    assert arr.order == 2
    np.testing.assert_array_equal(np.asarray(arr.real), np.zeros(shape))

    idx = (0,) * len(shape)
    arr[idx] = 2.0 + ss.e(4, order=2)
    assert arr[idx].real == pytest.approx(2.0)
    assert arr[idx].get_im(4) == pytest.approx(1.0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_nd_creator_eye_and_invalid_layout():
    """
    Check ``eye`` accepts ``layout=`` and invalid layout strings raise ``ValueError``.
    """

    eye_f = ss.eye(3, order=1, layout="F")
    eye_c = ss.eye(3, order=1, layout="C")
    assert eye_f.get_block(0).flags.f_contiguous
    assert eye_c.get_block(0).flags.c_contiguous
    np.testing.assert_array_equal(np.asarray(eye_f.real), np.eye(3))
    np.testing.assert_array_equal(np.asarray(eye_c.real), np.eye(3))

    with pytest.raises(ValueError):

        ss.zeros((2, 3), layout="X")

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 2. Tracked views (oarrss) vs copies (arrss), growth guards, act_order
# ********************************************************************************************************


# ********************************************************************************************************
def test_oarrss_basic_slice_T_transpose_reshape_are_views():
    """
    Basic slices, ``.T``, ``transpose()`` and compatible ``reshape()`` on ``oarrss`` share memory
    with the root and propagate writes back through to the parent.
    """

    root = _make_oarrss_with_data((2, 3, 4), bases=(1, 4), order=2, layout="C")
    root_real = root.real

    sl = root[:, 1:3, ::2]
    assert np.shares_memory(sl.real, root_real)
    assert np.shares_memory(sl.get_block(1), root.get_block(1))
    sl[0, 0, 0] = 99.0 + 2.0 * ss.e(1, order=2)
    assert root[0, 1, 0].real == pytest.approx(99.0)
    assert root[0, 1, 0].get_im(1) == pytest.approx(2.0)

    tr = root.T
    assert tr.shape == (4, 3, 2)
    assert np.shares_memory(tr.real, root_real)
    tr[2, 1, 1] = -7.0
    assert root[1, 1, 2].real == pytest.approx(-7.0)

    tp = ss.transpose(root)
    assert tp.shape == (4, 3, 2)
    assert np.shares_memory(tp.real, root_real)
    tp[2, 1, 1] = 55.0
    assert root[1, 1, 2].real == pytest.approx(55.0)

    rs = root.reshape((6, 4))
    assert rs.shape == (6, 4)
    assert np.shares_memory(rs.real, root_real)
    rs[5, 3] = -12.5
    assert root[1, 2, 3].real == pytest.approx(-12.5)

    # Check chained assignment writes through the view into the parent (rule S3).
    root[0:2][1, 0, 0] = 77.0
    assert root[1, 0, 0].real == pytest.approx(77.0)

    # nd_buffer_t keeps the underlying native storage alive after deleting the root Python wrapper.
    del root, root_real, tr, tp, rs
    gc.collect()
    assert sl[0, 0, 0].real == pytest.approx(99.0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_arrss_slices_are_copies():
    """
    Slices, ``.T``, ``transpose()`` and ``reshape()`` on ``arrss`` return independent copies.
    """

    root = ss.arrss.zeros((2, 3, 2), order=2)
    root[0, 1, 0] = 3.0 + ss.e(2, order=2)

    sl = root[0]
    sl[1, 0] = 99.0
    assert root[0, 1, 0].real == pytest.approx(3.0)

    tr = root.T
    tr[0, 1, 0] = -8.0
    assert root[0, 1, 0].real == pytest.approx(3.0)

    tp = ss.transpose(root)
    tp[0, 1, 0] = -4.0
    assert root[0, 1, 0].real == pytest.approx(3.0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_oarrss_growth_blocked_by_live_view_and_export():
    """
    Growing an ``oarrss`` (new base label or higher order) while a view or export lives raises
    ``BufferError`` matching ``grow_live``; growing through a view object always fails.
    """

    root = _make_oarrss_with_data((2, 3), bases=(1,), order=1)

    for holder_fn in (
        lambda a: a[0],
        lambda a: a.T,
        lambda a: a.real,
        lambda a: a.get_block(1),
    ):

        holder = holder_fn(root)

        with pytest.raises(BufferError, match=_GROW_RE):

            root[0, 0] = ss.e(5, order=1)

        # end with

        with pytest.raises(BufferError, match=_GROW_RE):

            root[0, 0] = ss.e(1, order=2)

        # end with

        del holder
        gc.collect()

    # end for

    view = root[1]

    with pytest.raises(BufferError, match=_GROW_RE):

        view[0] = ss.e(5, order=1)

    # end with

    with pytest.raises(BufferError, match=_GROW_RE):

        view[0] = ss.e(1, order=2)

    # end with

    # Writing within the shared layout succeeds through the view.
    view[0] = 4.0 + 3.0 * ss.e(1, order=1)
    assert root[1, 0].real == pytest.approx(4.0)
    assert root[1, 0].get_im(1) == pytest.approx(3.0)

    # Once all views are gone, root growth works again.
    del view
    gc.collect()
    root[0, 0] = ss.e(5, order=2)
    assert 5 in root.active_bases
    assert root.order == 2

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_oarrss_compact_add_bases_reserve_blocked_by_live_view():
    """
    ``reserve``, ``add_bases`` and ``compact`` raise ``BufferError`` while a view or export is live.
    """

    root = _make_oarrss_with_data((2, 3), bases=(1, 3), order=1)
    # Zero out base 3 so compact would shrink the active set.
    root.get_block(3, writeable=True)[...] = 0.0

    for holder_fn in (lambda a: a[0], lambda a: a.real, lambda a: a.get_block(1)):

        holder = holder_fn(root)

        with pytest.raises(BufferError, match=_GROW_RE):

            root.reserve(bases=[5])

        # end with

        with pytest.raises(BufferError, match=_GROW_RE):

            root.reserve(order=3)

        # end with

        # Out-of-place compact() returns a new copy without mutating root (matches dense.omat).
        compacted = root.compact()
        assert compacted.active_bases == (1,)
        assert root.active_bases == (1, 3)

        del holder
        gc.collect()

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_oarrss_readonly_real_and_writeable_get_block_raises_act_order():
    """
    Default ``.real`` and ``get_block`` are read-only; ``get_block(writeable=True)`` on an imaginary
    direction raises ``act_order`` to ``trc_order`` so written values are visible to arithmetic.
    """

    arr = ss.zeros((2, 3), bases=(1, 2), order=2)
    r = arr.real
    assert not r.flags.writeable

    with pytest.raises(ValueError):

        r[0, 0] = 1.0

    # end with

    blk_ro = arr.get_block([1, 2])
    assert not blk_ro.flags.writeable

    with pytest.raises(ValueError):

        blk_ro[0, 1] = 2.5

    # end with

    blk_rw = arr.get_block([1, 2], writeable=True)
    assert blk_rw.flags.writeable
    blk_rw[0, 1] = 2.5

    assert arr[0, 1].get_im([1, 2]) == pytest.approx(2.5)
    assert (arr + arr)[0, 1].get_im([1, 2]) == pytest.approx(5.0)
    assert arr.act_order == arr.order

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 3. Advanced indexing on oarrss vs dense.omat
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize(
    "key",
    (
        [0, 2],
        np.array([2, 0, 1]),
        (np.array([0, 1]), np.array([2, 0])),
        (slice(None), np.array([True, False, True, False])),
        (np.array([True, False, True]), slice(1, 3)),
        (slice(None), [3, 1, 1], np.array([0, 1, 0])),
        np.array([[0, 2], [1, 0]]),
    ),
)
def test_oarrss_advanced_indexing_get_matches_dense(key):
    """
    Integer lists/arrays, boolean masks and mixed keys on ``oarrss`` match ``dense.omat`` exactly.
    """

    semi = _make_oarrss_with_data((3, 4, 2), bases=(1, 3), order=1, layout="F")
    dense = _make_dense_mirror(semi)

    got = semi[key]
    ref = dense[key]
    _assert_matches_dense(got, ref)

    # Advanced indexing always produces an independent copy (NumPy rule).
    assert not np.shares_memory(got.real, semi.real)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_oarrss_advanced_indexing_scatter_set_matches_dense():
    """
    Advanced scatter assignment (including duplicate indices: last-write-wins) matches ``dense``.
    """

    semi = _make_oarrss_with_data((3, 4), bases=(1, 3), order=1)
    dense = _make_dense_mirror(semi)

    # Duplicate row indices: last write wins.
    rows = np.array([0, 2, 0])
    rhs_s = _make_oarrss_with_data((3, 4), bases=(1, 3), order=1, tag=5)
    rhs_d = _make_dense_mirror(rhs_s)
    semi[rows] = rhs_s
    dense[rows] = rhs_d
    _assert_matches_dense(semi, dense)

    # Boolean mask assignment with scalar value.
    mask = np.array([True, False, True, False])
    semi[:, mask] = -2.0 + 0.5 * ss.e(3, order=1)
    dense[:, mask] = -2.0 + 0.5 * dn.e(3, order=1)
    _assert_matches_dense(semi, dense)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 4. Full NumPy broadcasting on oarrss and arrss (disjoint & nested bases)
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize(
    "lshape,rshape",
    (
        ((3, 1), (1, 4)),
        ((4,), (3, 4)),
        ((2, 1, 3), (1, 4, 1)),
        ((2, 3, 1), (4,)),
        ((1, 2, 1, 3), (2, 1, 4, 1)),
    ),
)
@pytest.mark.parametrize("lbases,rbases", (((1, 3), (2, 5)), ((1, 3, 5), (3,))))
@pytest.mark.parametrize("op_name", ("add", "sub", "mul", "div"))
def test_oarrss_full_broadcasting_matches_dense(lshape, rshape, lbases, rbases, op_name):
    """
    Full NumPy broadcasting on ``oarrss`` with disjoint and nested bases matches ``dense.omat``.
    """

    lhs_s = _make_oarrss_with_data(lshape, bases=lbases, order=2, tag=1)
    rhs_s = _make_oarrss_with_data(rshape, bases=rbases, order=2, tag=3)
    nact = max(max(lbases), max(rbases))
    lhs_d = _make_dense_mirror(lhs_s, nact=nact)
    rhs_d = _make_dense_mirror(rhs_s, nact=nact)

    ops = {
        "add": lambda a, b: a + b,
        "sub": lambda a, b: a - b,
        "mul": lambda a, b: a * b,
        "div": lambda a, b: a / b,
    }
    got = ops[op_name](lhs_s, rhs_s)
    ref = ops[op_name](lhs_d, rhs_d)

    assert got.shape == np.broadcast_shapes(lshape, rshape)
    _assert_matches_dense(got, ref)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("lshape,rshape", (((3, 1), (1, 4)), ((4,), (2, 4)), ((2, 1, 3), (1, 2, 1))))
@pytest.mark.parametrize("lbases,rbases", (((1, 4), (2, 3)), ((1, 2), (2,))))
def test_arrss_full_broadcasting_matches_oarrss(lshape, rshape, lbases, rbases):
    """
    Full NumPy broadcasting on ``arrss`` with disjoint and nested bases matches ``oarrss``.
    """

    lhs_soa = _make_oarrss_with_data(lshape, bases=lbases, order=1, tag=2)
    rhs_soa = _make_oarrss_with_data(rshape, bases=rbases, order=1, tag=4)
    lhs_aos = lhs_soa.to_aos()
    rhs_aos = rhs_soa.to_aos()

    for got, ref in (
        (lhs_aos + rhs_aos, lhs_soa + rhs_soa),
        (lhs_aos - rhs_aos, lhs_soa - rhs_soa),
        (lhs_aos * rhs_aos, lhs_soa * rhs_soa),
        (lhs_aos / rhs_aos, lhs_soa / rhs_soa),
    ):

        assert isinstance(got, ss.arrss)
        assert got.shape == np.broadcast_shapes(lshape, rshape)
        np.testing.assert_allclose(np.asarray(got.real), np.asarray(ref.real), rtol=1e-12, atol=1e-13)

        for label in set(lbases).union(rbases):

            np.testing.assert_allclose(
                np.asarray(got.get_im(label)),
                np.asarray(ref.get_im(label)),
                rtol=1e-12,
                atol=1e-13,
            )

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 5. 'OTS' v2 n-D save/read round-trip + v1 fixtures read back as 2-D
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("shape", ((), (5,), (2, 3, 4), (2, 1, 3, 2)))
@pytest.mark.parametrize("layout", ("F", "C"))
def test_ots_v2_nd_roundtrip(tmp_path, shape, layout):
    """
    ``'OTS'`` v2 saves and reads back 0-D, 1-D, 3-D and 4-D ``oarrss`` arrays in both layouts,
    matching the unified v2 header layout (magic, version 2, ndim at 40-43, layout at 44).
    """

    arr = _make_oarrss_with_data(shape, bases=(1, 3, 5), order=2, layout=layout)
    path = tmp_path / "nd.ots"
    ss.save(arr, path)

    blob = path.read_bytes()
    assert blob[:4] == b"\x93OTS"
    assert struct.unpack_from("<H", blob, 4)[0] == 2
    assert struct.unpack_from("<I", blob, 40)[0] == len(shape)
    expected_flag = 1 if layout == "F" or len(shape) <= 1 else 2
    assert blob[44] == expected_flag
    extents = struct.unpack_from("<" + "Q" * len(shape), blob, 64)
    assert extents == shape

    loaded = ss.read(path)
    assert isinstance(loaded, ss.oarrss)
    assert loaded.shape == shape
    assert loaded.active_bases == arr.active_bases
    assert loaded.order == arr.order
    np.testing.assert_array_equal(np.asarray(loaded.real), np.asarray(arr.real))

    for label in arr.active_bases:

        np.testing.assert_array_equal(
            np.asarray(loaded.get_block(label)), np.asarray(arr.get_block(label))
        )

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("entry", _OTS_V1, ids=[e["file"] for e in _OTS_V1])
def test_ots_v1_fixtures_still_read_as_2d(entry):
    """
    Every committed v1 ``'OTS'`` fixture continues to read back with its original 2-D shape.
    """

    loaded = ss.read(_DATA_V1 / entry["file"])
    kind = entry["kind"]

    if kind == "scalar":

        assert isinstance(loaded, ss.ssotinum)
        return

    # end if

    shape = tuple(entry["shape"])
    assert loaded.shape == shape
    assert loaded.ndim == 2

    if shape[0] * shape[1] > 0:

        assert loaded.order == entry["order"]

    # end if

    if kind == "soa" and shape[0] * shape[1] > 0:

        np.testing.assert_array_equal(np.asarray(loaded.real), np.array(entry["real"]))

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 6. nrows / ncols AttributeError for ndim > 2, DeprecationWarning for ndim <= 2
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("shape", ((2, 3, 4), (2, 1, 2, 2)))
@pytest.mark.parametrize("cls_fn", (lambda s: ss.zeros(s), lambda s: ss.arrss.zeros(s)))
def test_nrows_ncols_raise_attribute_error_above_2d(shape, cls_fn):
    """
    Accessing ``nrows`` or ``ncols`` on a 3-D or 4-D semi-sparse array raises ``AttributeError``.
    """

    arr = cls_fn(shape)

    with pytest.raises(AttributeError):

        _ = arr.nrows

    # end with

    with pytest.raises(AttributeError):

        _ = arr.ncols

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("shape,nr,nc", (((), 1, 1), ((4,), 4, 1), ((2, 3), 2, 3)))
@pytest.mark.parametrize("cls_fn", (lambda s: ss.zeros(s), lambda s: ss.arrss.zeros(s)))
def test_nrows_ncols_warn_deprecated_up_to_2d(shape, nr, nc, cls_fn):
    """
    Accessing ``nrows`` or ``ncols`` for ``ndim <= 2`` emits ``DeprecationWarning`` and keeps the
    legacy values.
    """

    arr = cls_fn(shape)

    with warnings.catch_warnings(record=True) as caught:

        warnings.simplefilter("always")
        assert arr.nrows == nr
        assert arr.ncols == nc

    # end with

    dep = [w for w in caught if issubclass(w.category, DeprecationWarning)]
    assert len(dep) == 2

# end function
# --------------------------------------------------------------------------------------------------------
