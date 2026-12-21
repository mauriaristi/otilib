"""
Phase 8 oracle tests for settled Rule C2 (2026-12-19) in ``pyoti.dense`` and ``pyoti.semisparse``.

From PLAN-ndarray-contracts.md 11.2 (Rule C2):

* ``array(x3d)`` without ``nip=`` builds a 3-D ``omat`` / ``oarrss`` (NEVER a Gauss type);
* ``array(x3d, nip=x3d.shape[0])`` builds a Gauss array with the **first axis** as integration
  points (``G.real == x3d``, ``G.nip == x3d.shape[0]``, ``G.shape == x3d.shape[1:]``);
* ``array(x3d, nip=wrong)`` raises ``ValueError`` instead of ignoring ``nip``;
* ``array(x2d, nip=K)`` builds a ``K``-point Gauss array matching ``x2d`` at every point.

``pyoti.real`` and ``pyoti.sparse`` move to Rule C2 in Phase 9 and are not covered here.
"""

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.semisparse as ss


_ALGS = (
    ("dense", dn, dn.omat, dn.omatfe),
    ("semisparse", ss, ss.oarrss, ss.oarrssfe),
)


# ********************************************************************************************************
@pytest.mark.parametrize("name,mod,arr_cls,fe_cls", _ALGS, ids=[a[0] for a in _ALGS])
@pytest.mark.parametrize("shape", ((2, 3, 4), (3, 2, 5)))
def test_array_3d_without_nip_returns_nd_array(name, mod, arr_cls, fe_cls, shape):
    """
    ``array(x3d)`` without ``nip=`` (or with ``nip=0``) returns a 3-D array, never a Gauss type.
    """

    x3d = np.arange(float(np.prod(shape))).reshape(shape)

    for got in (mod.array(x3d), mod.array(x3d, nip=0)):

        assert isinstance(got, arr_cls)
        assert not isinstance(got, fe_cls)
        assert got.shape == shape
        assert got.ndim == 3
        np.testing.assert_array_equal(np.asarray(got.real), x3d)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name,mod,arr_cls,fe_cls", _ALGS, ids=[a[0] for a in _ALGS])
@pytest.mark.parametrize("shape", ((2, 3, 4), (3, 2, 5)))
def test_array_3d_with_matching_nip_uses_first_axis_as_points(name, mod, arr_cls, fe_cls, shape):
    """
    ``array(x3d, nip=x3d.shape[0])`` builds a Gauss array whose first axis holds the points.
    """

    x3d = np.arange(float(np.prod(shape))).reshape(shape) + 0.5
    nip, nrows, ncols = shape

    got = mod.array(x3d, nip=nip)
    assert isinstance(got, fe_cls)
    assert not isinstance(got, arr_cls)
    assert got.nip == nip
    assert got.shape == (nrows, ncols)
    np.testing.assert_array_equal(np.asarray(got.real), x3d)

    for ip in range(nip):

        np.testing.assert_array_equal(np.asarray(got.get_ip(ip).real), x3d[ip])

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name,mod,arr_cls,fe_cls", _ALGS, ids=[a[0] for a in _ALGS])
def test_array_3d_with_matching_nip_preserves_oti_entries(name, mod, arr_cls, fe_cls):
    """
    A 3-D object array of OTI scalars passed with ``nip=x3d.shape[0]`` places each entry at the
    corresponding ``(ip, row, col)``.
    """

    e1 = mod.e(1, order=1)
    nip, nrows, ncols = 3, 2, 4
    data = np.empty((nip, nrows, ncols), dtype=object)

    for ip in range(nip):

        for r in range(nrows):

            for c in range(ncols):

                data[ip, r, c] = (10.0 * ip + 3.0 * r + c) + (ip + 0.25 * r + 0.125 * c) * e1

            # end for

        # end for

    # end for

    got = mod.array(data, nip=nip)
    assert isinstance(got, fe_cls)
    assert got.nip == nip
    assert got.shape == (nrows, ncols)

    for ip in range(nip):

        pt = got.get_ip(ip)

        for r in range(nrows):

            for c in range(ncols):

                assert pt[r, c].real == pytest.approx(10.0 * ip + 3.0 * r + c)
                assert pt[r, c].get_im(1) == pytest.approx(ip + 0.25 * r + 0.125 * c)

            # end for

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name,mod,arr_cls,fe_cls", _ALGS, ids=[a[0] for a in _ALGS])
@pytest.mark.parametrize("bad_nip", (1, 3, 4, 5))
def test_array_3d_with_mismatched_nip_raises_value_error(name, mod, arr_cls, fe_cls, bad_nip):
    """
    Passing ``nip=`` that disagrees with ``x3d.shape[0]`` (including matching the last axis)
    raises ``ValueError``.
    """

    x3d = np.arange(24.0).reshape(2, 3, 4)

    with pytest.raises(ValueError):

        mod.array(x3d, nip=bad_nip)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name,mod,arr_cls,fe_cls", _ALGS, ids=[a[0] for a in _ALGS])
@pytest.mark.parametrize("nip", (1, 3, 5))
def test_array_2d_with_nip_broadcasts_matrix_to_all_points(name, mod, arr_cls, fe_cls, nip):
    """
    ``array(x2d, nip=K)`` constructs a ``K``-point Gauss array matching ``x2d`` at every point.
    """

    x2d = np.array([[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]])
    got = mod.array(x2d, nip=nip)

    assert isinstance(got, fe_cls)
    assert got.nip == nip
    assert got.shape == x2d.shape

    for ip in range(nip):

        np.testing.assert_array_equal(np.asarray(got.get_ip(ip).real), x2d)

    # end for

    # Verify OTI scalar entries replicate across points as well.
    e2 = mod.e(2, order=1)
    obj = np.array([[1.0 + e2, 2.0], [3.0, 4.0 + 0.5 * e2]], dtype=object)
    got_oti = mod.array(obj, nip=nip)
    assert isinstance(got_oti, fe_cls)
    assert got_oti.nip == nip
    assert got_oti.shape == (2, 2)

    for ip in range(nip):

        pt = got_oti.get_ip(ip)
        assert pt[0, 0].get_im(2) == pytest.approx(1.0)
        assert pt[1, 1].get_im(2) == pytest.approx(0.5)
        assert pt[0, 1].real == pytest.approx(2.0)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------
