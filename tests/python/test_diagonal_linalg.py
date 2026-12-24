"""Tests for pyoti.diagonal linear algebra and residual solvers."""

import numpy as np
import pytest
import scipy.sparse as sp_sparse

import pyoti.diagonal.semisparse as dg
import pyoti.full.semisparse as ss


def _assert_arrays_pure_close(ad, as_, bases, order, tol=1e-11):
    np.testing.assert_allclose(ad.real, as_.real, rtol=tol, atol=tol)
    for b in bases:
        for p in range(1, order + 1):
            np.testing.assert_allclose(
                ad.get_block([[b, p]]), as_.get_block([[b, p]]), rtol=tol, atol=tol
            )


def test_matmul_lu_solve_inv_det():
    rng = np.random.default_rng(42)
    A0 = rng.normal(size=(4, 4)) + 5.0 * np.eye(4)
    A1 = rng.normal(size=(4, 4))
    A2 = rng.normal(size=(4, 4))
    b0 = rng.normal(size=(4, 2))
    b1 = rng.normal(size=(4, 2))

    Ad = A0 + A1 * dg.e(1, order=2) + A2 * dg.e(3, order=2)
    As = A0 + A1 * ss.e(1, order=2) + A2 * ss.e(3, order=2)
    bd = b0 + b1 * dg.e(1, order=2)
    bs = b0 + b1 * ss.e(1, order=2)

    _assert_arrays_pure_close(Ad @ bd, As @ bs, (1, 3), 2)
    _assert_arrays_pure_close(dg.solve(Ad, bd), ss.solve(As, bs), (1, 3), 2)

    lu_d = dg.lu_factor(Ad)
    _assert_arrays_pure_close(dg.lu_solve(lu_d, bd), ss.solve(As, bs), (1, 3), 2)
    _assert_arrays_pure_close(dg.inv(Ad), ss.inv(As), (1, 3), 2)

    det_d = dg.det(Ad)
    det_s = ss.det(As)
    assert det_d.real == pytest.approx(det_s.real, rel=1e-11, abs=1e-11)
    for b in (1, 3):
        for p in (1, 2):
            assert det_d.get_im([[b, p]]) == pytest.approx(
                det_s.get_im([[b, p]]), rel=1e-11, abs=1e-11
            )

    # Exact determinant of a singular real part with nonzero perturbation.
    S = dg.zeros((2, 2), bases=(1,), order=2)
    S[0, 0] = dg.e(1, order=2)
    S[1, 1] = dg.e(1, order=2)
    with pytest.raises(np.linalg.LinAlgError):
        dg.det(S, singular="error")
    assert dg.det(S, singular="exact").get_im([[1, 2]]) == pytest.approx(1.0)

    # Batched det on 3-D stack.
    stack = dg.zeros((2, 3, 3), bases=(1,), order=2)
    stack[0] = np.eye(3) + 0.1 * np.diag([1.0, 2.0, 3.0]) * dg.e(1, order=2)
    stack[1] = 2.0 * np.eye(3) + 0.2 * np.eye(3) * dg.e(1, order=2)
    d_stack = dg.det(stack)
    assert d_stack.shape == (2,)
    assert d_stack.real[0] == pytest.approx(1.0)
    assert d_stack.real[1] == pytest.approx(8.0)


def test_tensordot_and_kron():
    A = dg.array([[1.0, 2.0], [3.0, 4.0]]) + dg.e(1, order=2)
    B = dg.array([[2.0, 0.0], [1.0, 3.0]]) + dg.e(2, order=2)
    As = ss.array([[1.0, 2.0], [3.0, 4.0]]) + ss.e(1, order=2)
    Bs = ss.array([[2.0, 0.0], [1.0, 3.0]]) + ss.e(2, order=2)
    _assert_arrays_pure_close(dg.tensordot(A, B, axes=1), ss.tensordot(As, Bs, axes=1), (1, 2), 2)
    _assert_arrays_pure_close(dg.kron(A, B), ss.kron(As, Bs), (1, 2), 2)


def test_eigh_geigh_qr_lstsq_svd():
    rng = np.random.default_rng(7)
    H0 = rng.normal(size=(4, 4))
    H0 = 0.5 * (H0 + H0.T) + 4.0 * np.eye(4)
    H1 = rng.normal(size=(4, 4))
    H1 = 0.5 * (H1 + H1.T)
    M0 = 3.0 * np.eye(4)
    M1 = 0.2 * np.diag([1.0, 2.0, 3.0, 4.0])

    Hd = H0 + H1 * dg.e(1, order=2)
    Hs = H0 + H1 * ss.e(1, order=2)
    Md = M0 + M1 * dg.e(1, order=2)
    Ms = M0 + M1 * ss.e(1, order=2)

    wd, Vd = dg.eigh(Hd)
    ws, Vs = ss.eigh(Hs)
    _assert_arrays_pure_close(wd, ws, (1,), 2, tol=1e-10)
    # Eigenvectors satisfy H V = V diag(w) (sign-invariant check).
    _assert_arrays_pure_close(Hd @ Vd, Vd * wd[None, :], (1,), 2, tol=1e-10)

    gwd, gVd = dg.geigh(Hd, Md)
    gws, gVs = ss.geigh(Hs, Ms)
    _assert_arrays_pure_close(gwd, gws, (1,), 2, tol=1e-10)

    # QR, LSTSQ, SVD on tall matrix.
    T0 = rng.normal(size=(5, 3))
    T1 = rng.normal(size=(5, 3))
    Td = T0 + T1 * dg.e(2, order=2)
    Q, R = dg.qr(Td)
    _assert_arrays_pure_close(Q @ R, Td, (2,), 2, tol=1e-10)
    QTQ = Q.T @ Q
    np.testing.assert_allclose(QTQ.real, np.eye(3), rtol=1e-10, atol=1e-10)
    for p in (1, 2):
        np.testing.assert_allclose(QTQ.get_block([[2, p]]), 0.0, atol=1e-10)

    bd = rng.normal(size=(5, 1)) + rng.normal(size=(5, 1)) * dg.e(2, order=2)
    xd = dg.lstsq(Td, bd)
    _assert_arrays_pure_close(Td.T @ (Td @ xd), Td.T @ bd, (2,), 2, tol=1e-10)

    U, s, Vt = dg.svd(Td)
    _assert_arrays_pure_close(U @ (s[:, None] * Vt), Td, (2,), 2, tol=1e-10)


def test_residual_solve_and_eigsh():
    # Nonlinear system: u^2 - (4 + e1 + 2*e2) = 0
    rhs = np.array([4.0, 9.0]) + np.array([1.0, 0.5]) * dg.e(1, order=2) + np.array([0.0, 2.0]) * dg.e(2, order=2)
    u0 = np.array([2.0, 3.0])
    tan = np.diag(2.0 * u0)
    u = dg.residual_solve(lambda x: x * x - rhs, u0, tan)
    expected = dg.sqrt(rhs)
    _assert_arrays_pure_close(u, expected, (1, 2), 2, tol=1e-11)

    # Sparse CSR generalized eigsh.
    n = 6
    K0 = sp_sparse.diags([-1.0, 2.0, -1.0], [-1, 0, 1], shape=(n, n)).toarray()
    K1 = np.diag(np.linspace(0.1, 0.6, n))
    lil = dg.lil_matrix((n, n))
    for i in range(n):
        for j in range(n):
            if K0[i, j] != 0.0 or K1[i, j] != 0.0:
                lil[i, j] = K0[i, j] + K1[i, j] * dg.e(1, order=2)
    K_csr = lil.tocsr()
    W, Phi = dg.eigsh(K_csr, k=2, which="SM")
    assert W.shape == (2,)
    assert Phi.shape == (n, 2)
    wd, _ = dg.eigh(K0 + K1 * dg.e(1, order=2))
    np.testing.assert_allclose(W.real, wd.real[:2], rtol=1e-10, atol=1e-10)
    np.testing.assert_allclose(W.get_block(1), wd.get_block(1)[:2], rtol=1e-9, atol=1e-9)
