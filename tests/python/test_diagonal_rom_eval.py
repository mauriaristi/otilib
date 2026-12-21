"""Tests for unified rom_eval on pyoti.diagonal scalars and arrays."""

import numpy as np
import pytest

import pyoti.diagonal.semisparse as dg
import pyoti.full.semisparse as ss


def _make_poly_pair(order=3):
    """Return matching diagonal and semisparse scalars with pure terms along bases 2 and 5."""
    e2d, e5d = dg.e(2, order=order), dg.e(5, order=order)
    e2s, e5s = ss.e(2, order=order), ss.e(5, order=order)
    fd = 1.0 + 2.0 * e2d - 3.0 * e5d + 0.5 * (e2d ** 2) - 1.5 * (e5d ** 2) + 0.25 * (e2d ** 3)
    fs = 1.0 + 2.0 * e2s - 3.0 * e5s + 0.5 * (e2s ** 2) - 1.5 * (e5s ** 2) + 0.25 * (e2s ** 3)
    return fd, fs


def test_scalar_real_and_unsorted_bases():
    fd, fs = _make_poly_pair(3)
    # Unsorted bases [5, 2] must match sorted [2, 5].
    r1 = fd.rom_eval([2, 5], [0.2, -0.3])
    r2 = fd.rom_eval([5, 2], [-0.3, 0.2])
    rs = fs.rom_eval([2, 5], [0.2, -0.3])
    assert isinstance(r1, float)
    assert r1 == pytest.approx(rs, rel=1e-13, abs=1e-13)
    assert r2 == pytest.approx(rs, rel=1e-13, abs=1e-13)

    # bases=None broadcasts scalar delta to all active bases.
    assert fd.rom_eval(None, 0.1) == pytest.approx(fs.rom_eval(None, 0.1), rel=1e-13, abs=1e-13)


def test_scalar_real_array_and_oti_deltas():
    fd, fs = _make_poly_pair(3)
    d2 = np.linspace(-0.2, 0.3, 6).reshape(2, 3)
    d5 = np.linspace(0.1, -0.1, 6).reshape(2, 3)

    rd = fd.rom_eval([2, 5], [d2, d5])
    rs = fs.rom_eval([2, 5], [d2, d5])
    assert rd.shape == (2, 3)
    np.testing.assert_allclose(rd, rs, rtol=1e-13, atol=1e-13)

    # Diagonal OTI scalar deltas + order override.
    u = 0.1 + 0.2 * dg.e(1, order=2)
    v = -0.2 + 0.3 * dg.e(1, order=2)
    us = 0.1 + 0.2 * ss.e(1, order=2)
    vs = -0.2 + 0.3 * ss.e(1, order=2)

    od = fd.rom_eval([5, 2], [v, u])
    os_ = fs.rom_eval([5, 2], [vs, us])
    assert isinstance(od, dg.dssotinum)
    assert od.real == pytest.approx(os_.real, rel=1e-12, abs=1e-12)
    for p in (1, 2):
        assert od.get_im([[1, p]]) == pytest.approx(os_.get_im([[1, p]]), rel=1e-12, abs=1e-12)

    od1 = fd.rom_eval([2, 5], [u, v], order=1)
    assert od1.order == 1
    assert od1.get_im(1) == pytest.approx(os_.get_im(1), rel=1e-12, abs=1e-12)

    # Mixed real + OTI deltas.
    om = fd.rom_eval([2, 5], [0.1, v])
    oms = fs.rom_eval([2, 5], [0.1, vs])
    assert om.real == pytest.approx(oms.real, rel=1e-12, abs=1e-12)
    assert om.get_im(1) == pytest.approx(oms.get_im(1), rel=1e-12, abs=1e-12)


def test_array_rom_eval_outer_and_elementwise():
    e1d, e3d = dg.e(1, order=2), dg.e(3, order=2)
    e1s, e3s = ss.e(1, order=2), ss.e(3, order=2)

    Ad = dg.array([[1.0, 2.0], [3.0, 4.0]]) + dg.array([[0.5, -0.5], [1.0, 0.0]]) * e1d + 0.2 * (e3d ** 2)
    As = ss.array([[1.0, 2.0], [3.0, 4.0]]) + ss.array([[0.5, -0.5], [1.0, 0.0]]) * e1s + 0.2 * (e3s ** 2)

    d1 = np.array([[0.1, -0.1], [0.2, -0.2]])
    d3 = np.array([[0.3, 0.4], [-0.3, 0.1]])

    # Outer mode: (pts_shape, *F_shape).
    out_d = Ad.rom_eval([1, 3], [d1, d3], mode="outer")
    out_s = As.rom_eval([1, 3], [d1, d3], mode="outer")
    assert out_d.shape == (2, 2, 2, 2)
    np.testing.assert_allclose(out_d, out_s, rtol=1e-13, atol=1e-13)

    # Elementwise mode.
    el_d = Ad.rom_eval([1, 3], [d1, d3], mode="elementwise")
    el_s = As.rom_eval([1, 3], [d1, d3], mode="elementwise")
    assert el_d.shape == (2, 2)
    np.testing.assert_allclose(el_d, el_s, rtol=1e-13, atol=1e-13)

    # AoS array routes through the same API.
    aos_el = Ad.to_aos().rom_eval([1, 3], [d1, d3], mode="elementwise")
    np.testing.assert_allclose(aos_el, el_s, rtol=1e-13, atol=1e-13)

    # Array OTI delta.
    d1_oti = dg.array([0.1, 0.2]) + dg.array([0.5, -0.5]) * dg.e(2, order=2)
    res_oti = Ad.rom_eval([1, 3], [d1_oti, 0.1], mode="outer")
    assert isinstance(res_oti, dg.oarrdss)
    assert res_oti.shape == (2, 2, 2)

    # Python object fallback (complex deltas).
    obj = Ad[0, 0].rom_eval([1, 3], [1 + 2j, -1j])
    assert obj == pytest.approx(1.0 + 0.5 * (1 + 2j) + 0.2 * (-1j) ** 2)
