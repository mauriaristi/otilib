"""Tests for pyoti.diagonal SoA/AoS arrays, indexing, order helpers, Gauss, and CSR."""

from fractions import Fraction

import numpy as np
import pytest
import scipy.sparse as sp_sparse

import pyoti.diagonal.dense as dd
import pyoti.diagonal.semisparse as dg
import pyoti.full.semisparse as ss

from ._matmul_same import assert_matmul_same


def test_nd_shapes_indexing_views_and_buffer_guard():
    a = dg.zeros((2, 3, 4), bases=(1, 2), order=2)
    assert a.ndim == 3 and a.shape == (2, 3, 4)
    a[1, 2, 3] = 5.0 + dg.e(1, order=2)
    assert a[1, 2, 3].real == 5.0
    assert a[1, 2, 3].get_im(1) == 1.0

    # 4-D shape support.
    b4 = dg.zeros((2, 2, 2, 2), bases=(1,), order=1)
    assert b4.shape == (2, 2, 2, 2)

    # Fancy and boolean indexing.
    v = dg.arange_like if False else dg.array([10.0, 20.0, 30.0, 40.0]) + dg.e(1, order=2)
    f = v[[3, 0, 2]]
    np.testing.assert_array_equal(f.real, [40.0, 10.0, 30.0])
    m = v[np.array([True, False, True, False])]
    np.testing.assert_array_equal(m.real, [10.0, 30.0])

    # Read-only .real and get_block views block resizing with BufferError.
    x = dg.array([[1.0, 2.0], [3.0, 4.0]])
    xr = x.real
    assert not xr.flags.writeable
    with pytest.raises(BufferError):
        x.set(x + dg.e(1, order=2))
    del xr

    x = x + dg.e(1, order=2)
    xb = x.get_block(1)
    assert not xb.flags.writeable
    with pytest.raises(BufferError):
        x.set(x + dg.e(2, order=2))
    del xb

    # DLPack export on .real / block array round-trips cleanly.
    np.testing.assert_array_equal(np.asarray(x.real), [[1.0, 2.0], [3.0, 4.0]])


def test_order_helpers_and_utilities():
    e1, e3 = dg.e(1, order=2), dg.e(3, order=2)
    A = dg.array([[1.0, 2.0], [3.0, 4.0]]) + dg.array([[0.5, 1.0], [1.5, 2.0]]) * e1 + 0.25 * (e3 ** 2)
    B = dg.array([[2.0, 0.0], [1.0, 3.0]]) + 0.5 * e1 + 0.1 * e3

    # _get_order_blocks / _set_order_blocks.
    b1 = dg._get_order_blocks(A, 1)
    assert b1.shape == (2, 2, 2)
    np.testing.assert_array_equal(b1[0], [[0.5, 1.0], [1.5, 2.0]])
    np.testing.assert_array_equal(b1[1], 0.0)
    C = dg.zeros((2, 2), bases=(1, 3), order=2)
    dg._set_order_blocks(C, 1, b1)
    np.testing.assert_array_equal(C.get_block(1), b1[0])

    # get_order_im_array / set_order_im_from_array round-trip.
    arr1 = dg.get_order_im_array(1, A)
    D = dg.zeros((2, 2), order=2)
    dg.set_order_im_from_array(1, arr1, D)
    np.testing.assert_array_equal(D.get_block(1), A.get_block(1))

    # get_all_ims / get_all_derivs match semisparse on pure directions.
    As = A.to_semisparse()
    np.testing.assert_allclose(A.get_all_ims(3, 2), As.get_all_ims(3, 2))
    np.testing.assert_allclose(A.get_all_derivs(3, 2), As.get_all_derivs(3, 2))
    np.testing.assert_allclose(A.to_aos().get_all_ims(3, 2), As.get_all_ims(3, 2))

    # trunc_dot, trunc_sub, dot_product.
    td = dg.trunc_dot(1, A, 1, B)
    ts = ss.trunc_dot(1, As, 1, B.to_semisparse())
    np.testing.assert_allclose(td.real, ts.real)
    np.testing.assert_allclose(td.get_block(1), ts.get_block(1))
    np.testing.assert_allclose(dg.trunc_sub(1, A, B).get_block(1), A.get_block(1) - B.get_block(1))
    dp = dg.dot_product(A, B)
    assert dp.real == pytest.approx(np.sum(A.real * B.real))

    # moving_average and interp1d.
    v = dg.array([1.0, 2.0, 3.0, 4.0]) + dg.e(1, order=1)
    ma = dg.moving_average(v, 2)
    assert ma.shape == (4, 1)
    np.testing.assert_allclose(ma.real.ravel(), [1.5, 2.5, 3.5, 4.0])

    xv = dg.array([0.0, 1.0, 2.0])
    yv = dg.array([0.0, 2.0, 4.0]) + dg.array([0.0, 1.0, 2.0]) * dg.e(1, order=1)
    iv = dg.interp1d(dg.number(0.5, order=1), xv, yv)
    assert iv.real == pytest.approx(1.0)
    assert iv.get_im(1) == pytest.approx(0.5)


def test_gauss_types_and_integrate():
    w = dg.number(0.5, order=2, nip=2)
    f = dg.zeros((2, 2), order=2, nip=2)
    assert isinstance(w, dg.dssotife)
    assert isinstance(f, dg.oarrdssfe)
    f.set_ip(0, dg.eye(2, order=2) + dg.eye(2, order=2) * dg.e(1, order=2))
    f.set_ip(1, 2.0 * dg.eye(2, order=2))
    res = dg.gauss_integrate(f, w)
    np.testing.assert_allclose(res.real, 1.5 * np.eye(2))
    np.testing.assert_allclose(res.get_block(1), 0.5 * np.eye(2))


def test_lil_csr_and_solve():
    lil = dg.lil_matrix((3, 3))
    for i in range(3):
        lil[i, i] = 4.0 + 0.5 * dg.e(1, order=2)
    lil[0, 1] = -1.0
    lil[1, 0] = -1.0
    lil[1, 2] = -1.0 + 0.25 * dg.e(2, order=2)
    lil[2, 1] = -1.0 + 0.25 * dg.e(2, order=2)

    K = lil.tocsr()
    assert isinstance(K, dg.csr_matrix)
    b = dg.array([[1.0], [2.0], [3.0]]) + dg.array([[0.5], [0.0], [-0.5]]) * dg.e(1, order=2)
    u = dg.solve(K, b)
    r = K @ u - b
    np.testing.assert_allclose(r.real, 0.0, atol=1e-12)
    for base in (1, 2):
        for p in (1, 2):
            np.testing.assert_allclose(r.get_block([[base, p]]), 0.0, atol=1e-12)


def _full(mod, labels, order, real=2.0):
    """Scalar whose pure derivatives over every label are all nonzero and distinct."""
    z = mod.number(real, order=order)
    for i, b in enumerate(labels):
        for p in range(1, order + 1):
            z = z + (real + 10.0 * i + p) * mod.e(b, order=order) ** p
    return z


def _check_element(x, z, labels, order):
    """x holds z's coefficients (z built by _full over labels) and nothing else."""
    assert x.real == z.real
    for i, b in enumerate(labels):
        for p in range(1, order + 1):
            assert x.get_im([[b, p]]) == pytest.approx(z.real + 10.0 * i + p, rel=1e-14)
    for b in set(x.active_bases) - set(labels):
        for p in range(1, x.order + 1):
            assert x.get_im([[b, p]]) == 0.0
    for p in range(order + 1, x.order + 1):
        for b in labels:
            assert x.get_im([[b, p]]) == 0.0


@pytest.mark.parametrize("mod", [dg, dd], ids=["semisparse", "dense"])
@pytest.mark.parametrize("labels, order", [((1, 2, 3, 5), 3), ((1, 2), 3), ((2, 5), 3), ((2, 5), 1),
                                           ((4, 9), 3), ((2, 5), 6), (tuple(range(2, 202)), 2)])
def test_element_assignment_keeps_every_coefficient(mod, labels, order):
    old_labels = (1, 2, 3, 5)
    z, old = _full(mod, labels, order), _full(mod, old_labels, 3, real=7.0)
    _check_element(mod.array(z)[()], z, labels, order)
    _check_element(mod.array([z])[0], z, labels, order)
    for layout in ("F", "C"):
        a = mod.zeros((2, 3), layout=layout)
        a[:, :] = old
        a[-1, 1] = z
        _check_element(a[1, 1], z, labels, order)
        _check_element(a[0, 1], old, old_labels, 3)
        _check_element(a[1, 2], old, old_labels, 3)
        a[1, 1] = 4.0
        _check_element(a[1, 1], mod.number(4.0), (), 0)
        _check_element(a[0, 1], old, old_labels, 3)


@pytest.mark.parametrize("mod", [dg, dd], ids=["semisparse", "dense"])
def test_element_assignment_through_view(mod):
    old_labels = (1, 2, 3, 5)
    old, z = _full(mod, old_labels, 3, real=7.0), _full(mod, (2, 5), 2)
    a = mod.zeros((3, 4))
    a[:, :] = old
    v = a.T[::2, 1:]
    v[1, 1] = z
    for i in range(3):
        for j in range(4):
            if (i, j) == (2, 2):
                _check_element(a[i, j], z, (2, 5), 2)
            else:
                _check_element(a[i, j], old, old_labels, 3)
    # Neither a new base nor a higher order can grow an array with a live view.
    for bad in (_full(mod, (9,), 2), _full(mod, (2,), 5)):
        for target in (v, a):
            with pytest.raises(BufferError):
                target[0, 0] = bad
    _check_element(a[0, 0], old, old_labels, 3)
    with pytest.raises(IndexError):
        a[3, 0] = z


@pytest.mark.parametrize("mod", [dg, dd], ids=["semisparse", "dense"])
@pytest.mark.parametrize("make", [float, int, bool, np.float64, np.float32, np.int64, Fraction],
                         ids=lambda t: t.__name__)
def test_real_number_types(mod, make):
    val = make(3)
    x = mod.array([[1.5, -2.0], [0.25, 4.0]]) + 0.5 * mod.e(1, order=2)
    a = x * x
    ref = float(val)
    cases = [(a + val, a.real + ref, 1.0), (val + a, a.real + ref, 1.0), (a - val, a.real - ref, 1.0),
             (val - a, ref - a.real, -1.0), (a * val, a.real * ref, ref), (val * a, a.real * ref, ref),
             (a / val, a.real / ref, 1.0 / ref)]

    for r, real, slope in cases:
        assert type(r) is type(a)
        np.testing.assert_array_equal(r.real, real)
        for d in ([1], [1, 1]):
            np.testing.assert_allclose(r.get_im(d).real, slope * np.asarray(a.get_im(d).real), rtol=1e-15)


@pytest.mark.parametrize("mod", [dg, dd], ids=["semisparse", "dense"])
def test_real_number_rejects_other_types(mod):
    a = mod.array([1.0, 2.0]) + mod.e(1, order=1)

    for bad in ("2", None, 1.0 + 2.0j, [1]):
        with pytest.raises(TypeError):
            a * bad


@pytest.mark.parametrize("mod", [dg, dd], ids=["semisparse", "dense"])
@pytest.mark.parametrize("n", [16, 48, 100])
def test_matmul_same_as_serial(mod, n):
    # The bases of one product may run in parallel; a stack of one matrix always takes the serial path.
    rng = np.random.default_rng(7)

    def rand(labels):
        a = mod.array(rng.standard_normal((n, n)))
        for u in labels:
            a = a + rng.standard_normal((n, n)) * mod.e(u, order=2)
        return a * a

    a, b = rand(range(1, 9)), rand(range(3, 12))
    r, ref = a @ b, (a.reshape(1, n, n) @ b)[0]
    out = mod.zeros((n, n), bases=range(1, 12), order=2) if mod is dg else mod.zeros((n, n), nbases=11, order=2)
    mod.matmul(a, b, out=out)

    for x in (r, out):
        assert_matmul_same(x.real, ref.real, n)
        for u in range(1, 12):
            for d in ([u], [u, u]):
                assert_matmul_same(x.get_im(d).real, ref.get_im(d).real, n)
