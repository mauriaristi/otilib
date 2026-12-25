"""Tests for Wave 3 Python exposure of real ndarr_t Tier-2 solvers and tensor contractions."""

import numpy as np
import pytest
import scipy.linalg

import pyoti.real as r
from pyoti.real import _ndtest


class TestRealNdTestTensor:
    def test_tensordot_matches_numpy(self):
        rng = np.random.default_rng(1)
        a = rng.normal(size=(3, 4, 5))
        b = rng.normal(size=(4, 5, 2))
        np.testing.assert_allclose(
            _ndtest.tensordot(a, b, axes=2), np.tensordot(a, b, axes=2), rtol=1e-13, atol=1e-13
        )
        np.testing.assert_allclose(
            _ndtest.tensordot(a, b, axes=([1, 2], [0, 1])),
            np.tensordot(a, b, axes=([1, 2], [0, 1])),
            rtol=1e-13,
            atol=1e-13,
        )
        np.testing.assert_allclose(
            _ndtest.tensordot(a, b, axes=([2], [1])),
            np.tensordot(a, b, axes=([2], [1])),
            rtol=1e-13,
            atol=1e-13,
        )

    def test_kron_matches_numpy(self):
        rng = np.random.default_rng(2)
        for sa, sb in [((3,), (4,)), ((2, 3), (3, 2)), ((2, 1, 3), (1, 2, 2))]:
            a = rng.normal(size=sa)
            b = rng.normal(size=sb)
            np.testing.assert_allclose(
                _ndtest.kron(a, b), np.kron(a, b), rtol=1e-14, atol=1e-14
            )

    def test_einsum_matches_numpy(self):
        rng = np.random.default_rng(3)
        a = rng.normal(size=(3, 4))
        b = rng.normal(size=(4, 5))
        np.testing.assert_allclose(
            _ndtest.einsum("ij,jk->ik", a, b),
            np.einsum("ij,jk->ik", a, b),
            rtol=1e-13,
            atol=1e-13,
        )
        c = rng.normal(size=(2, 4, 4))
        np.testing.assert_allclose(
            _ndtest.einsum("...ii->...", c),
            np.einsum("...ii->...", c),
            rtol=1e-13,
            atol=1e-13,
        )


class TestRealNdTestLinalgTier2:
    def test_qr_modes_and_batched(self):
        rng = np.random.default_rng(4)
        a = rng.normal(size=(6, 4))
        q, rr = _ndtest.qr(a, mode="reduced")
        assert q.shape == (6, 4) and rr.shape == (4, 4)
        np.testing.assert_allclose(q @ rr, a, atol=1e-13)
        np.testing.assert_allclose(q.T @ q, np.eye(4), atol=1e-13)

        qc, rc = _ndtest.qr(a, mode="complete")
        assert qc.shape == (6, 6) and rc.shape == (6, 4)
        np.testing.assert_allclose(qc @ rc, a, atol=1e-13)
        np.testing.assert_allclose(qc.T @ qc, np.eye(6), atol=1e-13)

        r_only = _ndtest.qr(a, mode="r")
        np.testing.assert_allclose(r_only, rr, atol=1e-14)

        ab = rng.normal(size=(3, 5, 3))
        qb, rb = _ndtest.qr(ab, mode="reduced")
        assert qb.shape == (3, 5, 3) and rb.shape == (3, 3, 3)
        for i in range(3):
            np.testing.assert_allclose(qb[i] @ rb[i], ab[i], atol=1e-13)

        with pytest.raises(ValueError):
            _ndtest.qr(a, mode="invalid")

    def test_lstsq_matches_numpy(self):
        rng = np.random.default_rng(5)
        a = rng.normal(size=(7, 4))
        b = rng.normal(size=(7, 2))
        x, res, rank, s = _ndtest.lstsq(a, b)
        xn, resn, rankn, sn = np.linalg.lstsq(a, b, rcond=None)
        np.testing.assert_allclose(x, xn, rtol=1e-12, atol=1e-12)
        np.testing.assert_allclose(res, resn, rtol=1e-12, atol=1e-12)
        assert rank == rankn
        np.testing.assert_allclose(s, sn, rtol=1e-12, atol=1e-12)

    def test_eigh_geigh_batched(self):
        rng = np.random.default_rng(6)
        k_raw = rng.normal(size=(3, 4, 4))
        m_raw = rng.normal(size=(3, 4, 4))
        K = 0.5 * (k_raw + np.swapaxes(k_raw, -1, -2))
        M = np.einsum("bij,bkj->bik", m_raw, m_raw) + 2.0 * np.eye(4)

        w, v = _ndtest.eigh(K, lower=True, eigvals_only=False)
        assert w.shape == (3, 4) and v.shape == (3, 4, 4)
        for i in range(3):
            np.testing.assert_allclose(K[i] @ v[i], v[i] * w[i], atol=1e-12)
        w_only = _ndtest.eigh(K, lower=True, eigvals_only=True)
        np.testing.assert_allclose(w_only, w, atol=1e-13)

        wg, vg = _ndtest.geigh(K, M, lower=True, eigvals_only=False)
        for i in range(3):
            ws, vs = scipy.linalg.eigh(K[i], M[i])
            np.testing.assert_allclose(wg[i], ws, rtol=1e-12, atol=1e-12)
            np.testing.assert_allclose(K[i] @ vg[i], (M[i] @ vg[i]) * wg[i], atol=1e-12)
            np.testing.assert_allclose(vg[i].T @ M[i] @ vg[i], np.eye(4), atol=1e-12)

    def test_svd_and_eig(self):
        rng = np.random.default_rng(7)
        a = rng.normal(size=(2, 5, 3))
        u, s, vt = _ndtest.svd(a, full_matrices=False, compute_uv=True)
        assert u.shape == (2, 5, 3) and s.shape == (2, 3) and vt.shape == (2, 3, 3)
        for i in range(2):
            np.testing.assert_allclose((u[i] * s[i]) @ vt[i], a[i], atol=1e-13)
        s_only = _ndtest.svd(a, full_matrices=False, compute_uv=False)
        np.testing.assert_allclose(s_only, s, atol=1e-13)

        g = rng.normal(size=(4, 4))
        wr, wi, vr = _ndtest.eig(g, compute_vr=True)
        w_np = np.linalg.eigvals(g)
        np.testing.assert_allclose(
            np.sort_complex(wr + 1j * wi), np.sort_complex(w_np), rtol=1e-12, atol=1e-12
        )
        assert vr.shape == (4, 4)


class TestRealPublicWrappers:
    def test_dmat_and_numpy_wrappers(self):
        rng = np.random.default_rng(8)
        A = rng.normal(size=(5, 3))
        b = rng.normal(size=(5, 2))
        K = A.T @ A + np.eye(3)
        M = np.diag([2.0, 3.0, 4.0])

        dA = r.array(A)
        db = r.array(b)
        dK = r.array(K)
        dM = r.array(M)

        w, v = r.eigh(dK)
        assert isinstance(w, r.dmat) and isinstance(v, r.dmat)
        np.testing.assert_allclose(K @ v.to_numpy(), v.to_numpy() * w.to_numpy(), atol=1e-12)

        wg, vg = r.geigh(dK, dM)
        assert isinstance(wg, r.dmat) and isinstance(vg, r.dmat)
        np.testing.assert_allclose(K @ vg.to_numpy(), (M @ vg.to_numpy()) * wg.to_numpy(), atol=1e-12)

        Q, R = r.qr(dA)
        assert isinstance(Q, r.dmat) and isinstance(R, r.dmat)
        np.testing.assert_allclose(Q.to_numpy() @ R.to_numpy(), A, atol=1e-13)

        x, res, rank, s = r.lstsq(dA, db)
        assert isinstance(x, r.dmat) and rank == 3
        np.testing.assert_allclose(x.to_numpy(), np.linalg.lstsq(A, b, rcond=None)[0], atol=1e-12)

        U, sv, Vt = r.svd(dA, full_matrices=False)
        assert isinstance(U, r.dmat) and isinstance(sv, r.dmat) and isinstance(Vt, r.dmat)
        np.testing.assert_allclose((U.to_numpy() * sv.to_numpy()) @ Vt.to_numpy(), A, atol=1e-13)

        td = r.tensordot(dA, db, axes=([0], [0]))
        assert isinstance(td, r.dmat)
        np.testing.assert_allclose(td.to_numpy(), A.T @ b, atol=1e-13)

        kr = r.kron(dK, dM)
        assert isinstance(kr, r.dmat)
        np.testing.assert_allclose(kr.to_numpy(), np.kron(K, M), atol=1e-13)

        # NumPy input returns NumPy output
        wn = r.eigh(K, eigvals_only=True)
        assert isinstance(wn, np.ndarray)
        np.testing.assert_allclose(wn, w.to_numpy(), atol=1e-13)
