"""Tests for Wave 3 OTI Tier-2 solvers and tensor contractions across dense, semisparse, and static."""

import math
import numpy as np
import pytest
import scipy.linalg
import sympy as sp

import pyoti.dense as dn
import pyoti.semisparse as ss
import pyoti.static.onumm2n3 as m2n3


def _max_abs_oti(arr):
    """Maximum absolute value across all stored orders/blocks of an omat or oarrss."""
    m = 0.0
    for p in range(arr.order + 1):
        mod = ss if isinstance(arr, ss.oarrss) else dn
        blk = mod._get_order_blocks(arr, p)
        if blk.size > 0:
            v = float(np.max(np.abs(blk)))
            if not np.isfinite(v):
                return np.inf
            if v > m:
                m = v
    return m


def _max_abs_eye_oti(arr, n):
    m = 0.0
    mod = ss if isinstance(arr, ss.oarrss) else dn
    for p in range(arr.order + 1):
        blk = mod._get_order_blocks(arr, p)
        if p == 0:
            blk = blk.copy()
            blk[0] -= np.eye(n)
        v = float(np.max(np.abs(blk)))
        if v > m:
            m = v
    return m


def _make_dense_mat(M0, M_perts, order=4):
    k = len(M_perts)
    A = dn.array(M0, nbases=k, order=order)
    for idx, Mp in enumerate(M_perts):
        A = A + dn.array(Mp, nbases=k, order=order) * dn.e(idx + 1, order=order)
    return A


def _make_ss_mat(M0, M_perts, labels, order=4):
    A = ss.zeros(M0.shape, bases=tuple(labels), order=order)
    ss._set_order_blocks(A, 0, M0[None, ...])
    for idx, Mp in enumerate(M_perts):
        e = ss.e(labels[idx], order=order)
        A = A + ss.array(Mp, order=order) * e
    return A


class TestSymPyOracles:
    def test_eigh_2x2_sympy_order4(self):
        x, y = sp.symbols("x y", real=True)
        A_sp = sp.Matrix([[2 + x + sp.Rational(1, 5) * y, sp.Rational(1, 2) + sp.Rational(3, 10) * y],
                          [sp.Rational(1, 2) + sp.Rational(3, 10) * y, 5 - sp.Rational(1, 2) * x + y]])
        tr = A_sp.trace()
        det = A_sp.det()
        disc = sp.sqrt(tr**2 - 4 * det)
        lam0_sp = (tr - disc) / 2
        lam1_sp = (tr + disc) / 2

        M0 = np.array([[2.0, 0.5], [0.5, 5.0]])
        M1 = np.array([[1.0, 0.0], [0.0, -0.5]])
        M2 = np.array([[0.2, 0.3], [0.3, 1.0]])

        A_dn = _make_dense_mat(M0, [M1, M2], order=4)
        w, V = dn.eigh(A_dn)
        assert _max_abs_oti(A_dn @ V - V * w[None, :]) < 1e-12
        assert _max_abs_eye_oti(V.T @ V, 2) < 1e-12

        subs = {x: 0, y: 0}
        for total in range(5):
            for ix in range(total + 1):
                iy = total - ix
                dirs = [1] * ix + [2] * iy
                d0_sym = float(sp.diff(lam0_sp, x, ix, y, iy).subs(subs))
                d1_sym = float(sp.diff(lam1_sp, x, ix, y, iy).subs(subs))
                if total == 0:
                    assert abs(float(w[0].real) - d0_sym) < 1e-12
                    assert abs(float(w[1].real) - d1_sym) < 1e-12
                else:
                    assert abs(float(w[0].get_deriv(dirs)) - d0_sym) < 1e-10 * max(1.0, abs(d0_sym))
                    assert abs(float(w[1].get_deriv(dirs)) - d1_sym) < 1e-10 * max(1.0, abs(d1_sym))

    def test_geigh_2x2_sympy_order4(self):
        x, y = sp.symbols("x y", real=True)
        K_sp = sp.Matrix([[3 + x, sp.Rational(1, 2) + sp.Rational(1, 5) * y],
                          [sp.Rational(1, 2) + sp.Rational(1, 5) * y, 7 + y]])
        M_sp = sp.Matrix([[2 + sp.Rational(1, 5) * x, sp.Rational(1, 10) * y],
                          [sp.Rational(1, 10) * y, 4 + sp.Rational(3, 10) * x]])
        # Eigenvalues of M^{-1} K satisfy det(K - lam M) = 0 (quadratic in lam).
        lam = sp.Symbol("lam")
        poly = sp.Poly((K_sp - lam * M_sp).det(), lam)
        a, b, c = poly.all_coeffs()
        disc = sp.sqrt(b**2 - 4 * a * c)
        lam0_sp = (-b - disc) / (2 * a)
        lam1_sp = (-b + disc) / (2 * a)

        K_dn = _make_dense_mat(
            np.array([[3.0, 0.5], [0.5, 7.0]]),
            [np.array([[1.0, 0.0], [0.0, 0.0]]), np.array([[0.0, 0.2], [0.2, 1.0]])],
            order=4,
        )
        M_dn = _make_dense_mat(
            np.array([[2.0, 0.0], [0.0, 4.0]]),
            [np.array([[0.2, 0.0], [0.0, 0.3]]), np.array([[0.0, 0.1], [0.1, 0.0]])],
            order=4,
        )
        w, V = dn.geigh(K_dn, M_dn)
        assert _max_abs_oti(K_dn @ V - (M_dn @ V) * w[None, :]) < 1e-12
        assert _max_abs_eye_oti(V.T @ M_dn @ V, 2) < 1e-12

        subs = {x: 0, y: 0}
        for total in range(5):
            for ix in range(total + 1):
                iy = total - ix
                dirs = [1] * ix + [2] * iy
                d0_sym = float(sp.diff(lam0_sp, x, ix, y, iy).subs(subs))
                d1_sym = float(sp.diff(lam1_sp, x, ix, y, iy).subs(subs))
                if total == 0:
                    assert abs(float(w[0].real) - d0_sym) < 1e-12
                    assert abs(float(w[1].real) - d1_sym) < 1e-12
                else:
                    assert abs(float(w[0].get_deriv(dirs)) - d0_sym) < 1e-10 * max(1.0, abs(d0_sym))
                    assert abs(float(w[1].get_deriv(dirs)) - d1_sym) < 1e-10 * max(1.0, abs(d1_sym))

    def test_qr_lstsq_svd_3x2_sympy_order4(self):
        x, y = sp.symbols("x y", real=True)
        A_sp = sp.Matrix([[2 + x, sp.Rational(1, 2)],
                          [sp.Rational(3, 10) * y, 3 - sp.Rational(1, 2) * x],
                          [1 + sp.Rational(1, 5) * x, 1 + y]])
        b_sp = sp.Matrix([1 + y, 2 - x, 3 + sp.Rational(1, 2) * y])

        # Exact R entries via Gram-Schmidt on A_sp
        a0 = A_sp[:, 0]
        a1 = A_sp[:, 1]
        r00_sp = sp.sqrt(a0.dot(a0))
        q0 = a0 / r00_sp
        r01_sp = q0.dot(a1)
        u1 = a1 - r01_sp * q0
        r11_sp = sp.sqrt(u1.dot(u1))
        # Exact least squares x* = (A^T A)^{-1} A^T b
        x_sp = (A_sp.T * A_sp).inv() * (A_sp.T * b_sp)
        # Exact singular values via eigenvalues of A^T A
        AtA = A_sp.T * A_sp
        tr, det = AtA.trace(), AtA.det()
        disc = sp.sqrt(tr**2 - 4 * det)
        s0_sp = sp.sqrt((tr + disc) / 2)
        s1_sp = sp.sqrt((tr - disc) / 2)

        A0 = np.array([[2.0, 0.5], [0.0, 3.0], [1.0, 1.0]])
        A1 = np.array([[1.0, 0.0], [0.0, -0.5], [0.2, 0.0]])
        A2 = np.array([[0.0, 0.0], [0.3, 0.0], [0.0, 1.0]])
        b0 = np.array([1.0, 2.0, 3.0])
        b1 = np.array([0.0, -1.0, 0.0])
        b2 = np.array([1.0, 0.0, 0.5])

        A_dn = _make_dense_mat(A0, [A1, A2], order=4)
        b_dn = _make_dense_mat(b0, [b1, b2], order=4)

        Q, R = dn.qr(A_dn)
        assert _max_abs_oti(Q @ R - A_dn) < 1e-12
        assert _max_abs_eye_oti(Q.T @ Q, 2) < 1e-12
        # Match diagonal sign of R0 with positive Gram-Schmidt convention
        sgn0 = 1.0 if float(R[0, 0].real) >= 0 else -1.0
        sgn1 = 1.0 if float(R[1, 1].real) >= 0 else -1.0

        x_oti = dn.lstsq(A_dn, b_dn)
        assert x_oti.shape == (2,)
        assert _max_abs_oti(A_dn.T @ (A_dn @ x_oti - b_dn)) < 1e-12

        U, s_oti, Vt = dn.svd(A_dn)
        assert _max_abs_oti((U * s_oti[None, :]) @ Vt - A_dn) < 1e-12

        subs = {x: 0, y: 0}
        for total in range(1, 5):
            for ix in range(total + 1):
                iy = total - ix
                dirs = [1] * ix + [2] * iy
                for val_oti, expr in [
                    (sgn0 * R[0, 0].get_deriv(dirs), r00_sp),
                    (sgn0 * R[0, 1].get_deriv(dirs), r01_sp),
                    (sgn1 * R[1, 1].get_deriv(dirs), r11_sp),
                    (x_oti[0].get_deriv(dirs), x_sp[0]),
                    (x_oti[1].get_deriv(dirs), x_sp[1]),
                    (s_oti[0].get_deriv(dirs), s0_sp),
                    (s_oti[1].get_deriv(dirs), s1_sp),
                ]:
                    ref = float(sp.diff(expr, x, ix, y, iy).subs(subs))
                    assert abs(float(val_oti) - ref) < 1e-10 * max(1.0, abs(ref))


class TestFiniteDifferenceAndAllAlgebras:
    def test_central_fd_order1_and_2(self):
        rng = np.random.default_rng(10)
        M0 = rng.normal(size=(4, 4))
        K0 = 0.5 * (M0 + M0.T) + np.diag([2.0, 5.0, 8.0, 11.0])
        P = rng.normal(size=(4, 4))
        K1 = 0.5 * (P + P.T)

        A = _make_dense_mat(K0, [K1], order=2)
        w, _ = dn.eigh(A)
        h = 1e-5
        wp = scipy.linalg.eigvalsh(K0 + h * K1)
        wm = scipy.linalg.eigvalsh(K0 - h * K1)
        w0 = scipy.linalg.eigvalsh(K0)
        d1_fd = (wp - wm) / (2.0 * h)
        d2_fd = (wp - 2.0 * w0 + wm) / (h * h)
        np.testing.assert_allclose(dn._get_order_blocks(w, 1)[0], d1_fd, rtol=1e-7, atol=1e-7)
        np.testing.assert_allclose(2.0 * dn._get_order_blocks(w, 2)[0], d2_fd, rtol=1e-4, atol=1e-4)

    def test_dense_semisparse_aos_and_static_parity(self):
        rng = np.random.default_rng(11)
        A0 = rng.normal(size=(5, 3))
        A1 = rng.normal(size=(5, 3)) * 0.2
        A2 = rng.normal(size=(5, 3)) * 0.2
        b0 = rng.normal(size=(5, 2))
        b1 = rng.normal(size=(5, 2)) * 0.2
        b2 = rng.normal(size=(5, 2)) * 0.2

        A_dn = _make_dense_mat(A0, [A1, A2], order=3)
        b_dn = _make_dense_mat(b0, [b1, b2], order=3)

        # Dense AoS
        Q_aos, R_aos = dn.qr(A_dn.to_aos())
        Q_dn, R_dn = dn.qr(A_dn)
        assert isinstance(Q_aos, dn.arro) and isinstance(R_aos, dn.arro)
        assert _max_abs_oti(Q_aos.to_soa() - Q_dn) < 1e-13
        assert _max_abs_oti(R_aos.to_soa() - R_dn) < 1e-13

        # Static omatm2n3 subclass accepted natively
        A_st = m2n3.zeros((5, 3))
        dn._set_order_blocks(A_st, 0, A0[None, ...])
        dn._set_order_blocks(A_st, 1, np.stack([A1, A2], axis=0))
        U_st, s_st, Vt_st = dn.svd(A_st)
        assert _max_abs_oti((U_st * s_st[None, :]) @ Vt_st - A_st) < 1e-12

        # Semisparse with overlapping high labels {10, 50} and {50, 200}
        K0 = A0.T @ A0 + np.diag([1.0, 4.0, 7.0])
        K1 = 0.2 * (A1.T @ A0 + A0.T @ A1)
        K2 = 0.2 * (A2.T @ A0 + A0.T @ A2)
        M0 = np.diag([2.0, 3.0, 5.0])
        M1 = np.diag([0.1, 0.2, 0.15])
        M2 = np.diag([0.05, 0.1, 0.2])

        K_ss = _make_ss_mat(K0, [K1, K2], [10, 50], order=3)
        M_ss = _make_ss_mat(M0, [M1, M2], [50, 200], order=3)
        w_ss, V_ss = ss.geigh(K_ss, M_ss, subset_by_index=(0, 1))
        assert list(w_ss.active_bases) == [10, 50, 200]
        assert w_ss.shape == (2,) and V_ss.shape == (3, 2)
        assert _max_abs_oti(K_ss @ V_ss - (M_ss @ V_ss) * w_ss[None, :]) < 1e-11
        assert _max_abs_eye_oti(V_ss.T @ M_ss @ V_ss, 2) < 1e-12

        # modes= argument
        w_m, V_m = ss.geigh(K_ss, M_ss, modes=[0, 2])
        assert w_m.shape == (2,) and V_m.shape == (3, 2)
        assert _max_abs_oti(K_ss @ V_m - (M_ss @ V_m) * w_m[None, :]) < 1e-11

        # Semisparse AoS
        x_ss_aos = ss.lstsq(
            _make_ss_mat(A0, [A1, A2], [7, 42], order=3).to_aos(),
            _make_ss_mat(b0, [b1, b2], [42, 99], order=3).to_aos(),
        )
        assert isinstance(x_ss_aos, ss.arrss)

        # Semisparse tensordot and kron
        T1 = _make_ss_mat(A0, [A1, A2], [10, 50], order=2)
        T2 = _make_ss_mat(b0, [b1, b2], [50, 200], order=2)
        td = ss.tensordot(T1, T2, axes=([0], [0]))
        assert list(td.active_bases) == [10, 50, 200]
        assert _max_abs_oti(td - T1.T @ T2) < 1e-13
        kr = ss.kron(T1, T2)
        assert kr.shape == (25, 6) and list(kr.active_bases) == [10, 50, 200]

        # Dense tensordot 3-D and kron
        D1 = dn.array(rng.normal(size=(2, 3, 4)), nbases=2, order=2) + dn.array(
            rng.normal(size=(2, 3, 4)) * 0.1, nbases=2, order=2
        ) * dn.e(1, order=2)
        D2 = dn.array(rng.normal(size=(3, 4, 2)), nbases=2, order=2) + dn.array(
            rng.normal(size=(3, 4, 2)) * 0.1, nbases=2, order=2
        ) * dn.e(2, order=2)
        td_d = dn.tensordot(D1, D2, axes=2)
        assert td_d.shape == (2, 2)
        np.testing.assert_allclose(
            dn._get_order_blocks(td_d, 0)[0],
            np.tensordot(D1.real, D2.real, axes=2),
            atol=1e-13,
        )
        kr_d = dn.kron(A_dn, b_dn)
        assert kr_d.shape == (25, 6)
        np.testing.assert_allclose(
            dn._get_order_blocks(kr_d, 0)[0], np.kron(A0, b0), atol=1e-13
        )

    def test_degenerate_and_invalid_errors(self):
        # Repeated eigenvalues -> LinAlgError
        D = dn.eye(3, order=2)
        D.reserve(nbases=2, order=2)
        D = D + dn.array(0.1 * np.diag([1.0, 2.0, 3.0]), nbases=2, order=2) * dn.e(1, order=2)
        with pytest.raises(np.linalg.LinAlgError):
            dn.eigh(D)

        # Non-SPD mass matrix -> LinAlgError
        K = _make_dense_mat(np.diag([1.0, 2.0, 3.0]), [0.1 * np.eye(3)], order=2)
        M_bad = _make_dense_mat(-np.eye(3), [0.1 * np.eye(3)], order=2)
        with pytest.raises(np.linalg.LinAlgError):
            dn.geigh(K, M_bad)

        # Rank-deficient qr / lstsq -> LinAlgError
        A_rank = _make_dense_mat(
            np.array([[1.0, 2.0], [2.0, 4.0], [3.0, 6.0]]),
            [np.array([[0.1, 0.0], [0.0, 0.1], [0.0, 0.0]])],
            order=2,
        )
        b = _make_dense_mat(np.array([1.0, 2.0, 3.0]), [np.array([0.1, 0.2, 0.3])], order=2)
        with pytest.raises(np.linalg.LinAlgError):
            dn.qr(A_rank)
        with pytest.raises(np.linalg.LinAlgError):
            dn.lstsq(A_rank, b)

        # Repeated singular values -> LinAlgError
        A_sv = _make_dense_mat(np.eye(3), [0.1 * np.diag([1.0, 2.0, 3.0])], order=2)
        with pytest.raises(np.linalg.LinAlgError):
            dn.svd(A_sv)

        # Invalid arguments
        with pytest.raises(ValueError):
            dn.eigh(K, UPLO="X")
        with pytest.raises(ValueError):
            dn.geigh(K, K, subset_by_index=(0, 1), modes=[0])
        with pytest.raises(IndexError):
            dn.geigh(K, K, subset_by_index=(0, 5))
        with pytest.raises(ValueError):
            dn.tensordot(K, K, axes=-1)
