"""Tests for pyoti.diagonal SoA/AoS arrays, indexing, order helpers, Gauss, and CSR."""

import numpy as np
import pytest
import scipy.sparse as sp_sparse

import pyoti.diagonal.semisparse as dg
import pyoti.full.semisparse as ss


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
