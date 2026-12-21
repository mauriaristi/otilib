"""Tests for conversions between pyoti.diagonal, semisparse, dense, and sparse."""

import numpy as np
import pytest

import pyoti.full.dense as dn
import pyoti.diagonal.semisparse as dg
import pyoti.full.semisparse as ss
import pyoti.full.sparse as sp


def _assert_pure_equal(a, b, bases, order):
    assert a.real == pytest.approx(b.real, rel=1e-13, abs=1e-13)
    for base in bases:
        for p in range(1, order + 1):
            assert a.get_im([[base, p]]) == pytest.approx(
                b.get_im([[base, p]]), rel=1e-13, abs=1e-13
            )


def test_scalar_conversions_roundtrip_and_projection():
    # Pure diagonal scalar round-trips through all 3 full algebras.
    x = 1.5 + 2.0 * dg.e(2, order=3) - 3.0 * dg.e([[5, 2]], order=3) + 4.0 * dg.e([[2, 3]], order=3)

    xs = x.to_semisparse()
    xd = x.to_dense()
    xp = x.to_sparse()

    assert isinstance(xs, ss.ssotinum)
    assert isinstance(xd, dn.otinum)
    assert isinstance(xp, sp.sotinum)

    _assert_pure_equal(dg.dssotinum.from_semisparse(xs), x, (2, 5), 3)
    _assert_pure_equal(dg.dssotinum.from_dense(xd), x, (2, 5), 3)
    _assert_pure_equal(dg.dssotinum.from_sparse(xp), x, (2, 5), 3)

    # Mixed terms are dropped when projecting into diagonal.
    mixed_ss = 1.0 + 2.0 * ss.e(1, order=2) + 3.0 * ss.e([1, 2], order=2) + 4.0 * ss.e([[2, 2]], order=2)
    proj = dg.dssotinum(mixed_ss)
    assert proj.real == 1.0
    assert proj.get_im(1) == 2.0
    assert proj.get_im([[2, 2]]) == 4.0
    assert proj.get_im([1, 2]) == 0.0


@pytest.mark.parametrize("shape", [(), (3,), (2, 3), (2, 2, 3)])
def test_soa_conversions_nd(shape):
    rng = np.random.default_rng(12345 + len(shape))
    a = dg.zeros(shape, bases=(1, 3), order=2)
    a.set(
        rng.normal(size=shape)
        + rng.normal(size=shape) * dg.e(1, order=2)
        + rng.normal(size=shape) * dg.e([[3, 2]], order=2)
    )

    a_ss = a.to_semisparse()
    a_dn = a.to_dense()

    assert a_ss.shape == shape
    assert a_dn.shape == shape

    b_ss = dg.oarrdss.from_semisparse(a_ss)
    b_dn = dg.oarrdss.from_dense(a_dn)

    assert b_ss.shape == shape
    assert b_dn.shape == shape
    np.testing.assert_allclose(b_ss.real, a.real, rtol=1e-13, atol=1e-13)
    np.testing.assert_allclose(b_dn.real, a.real, rtol=1e-13, atol=1e-13)
    for b in (1, 3):
        for p in (1, 2):
            np.testing.assert_allclose(b_ss.get_block([[b, p]]), a.get_block([[b, p]]), rtol=1e-13, atol=1e-13)
            np.testing.assert_allclose(b_dn.get_block([[b, p]]), a.get_block([[b, p]]), rtol=1e-13, atol=1e-13)


def test_sparse_array_and_aos_conversions():
    a = dg.zeros((2, 3), bases=(2, 4), order=2)
    a[0, 1] = 3.0 + dg.e(2, order=2) + 5.0 * dg.e([[4, 2]], order=2)
    a[1, 2] = -2.0 + 4.0 * dg.e([[2, 2]], order=2)

    a_sp = a.to_sparse()
    a_rt = dg.oarrdss.from_sparse(a_sp)
    np.testing.assert_allclose(a_rt.real, a.real, rtol=1e-13, atol=1e-13)
    np.testing.assert_allclose(a_rt.get_block(2), a.get_block(2), rtol=1e-13, atol=1e-13)
    np.testing.assert_allclose(a_rt.get_block([[4, 2]]), a.get_block([[4, 2]]), rtol=1e-13, atol=1e-13)

    aos = a.to_aos()
    aos_sp = aos.to_sparse()
    aos_rt = dg.arrdss.from_sparse(aos_sp)
    assert aos_rt.shape == (2, 3)
    assert aos_rt[0, 1].get_im([[4, 2]]) == pytest.approx(5.0)
    assert aos_rt[1, 2].get_im([[2, 2]]) == pytest.approx(4.0)
