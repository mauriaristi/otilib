"""Tests for Wave 3 generic residual_solve, sparse CSR eigsh, and 2025_IJNME.pdf Section 4 beam."""

import math
import numpy as np
import pytest
import scipy.optimize
import scipy.sparse
import sympy as sp

import pyoti.dense as dn
import pyoti.semisparse as ss
from pyoti.residual import eigsh as res_eigsh, residual_solve


def _max_abs_oti(arr, mod=dn):
    m = 0.0
    for p in range(arr.order + 1):
        blk = mod._get_order_blocks(arr, p)
        if blk.size > 0:
            v = float(np.max(np.abs(blk)))
            if not np.isfinite(v):
                return np.inf
            if v > m:
                m = v
    return m


def _to_oti_csr(M0, M_perts, mod=dn, labels=None, order=4):
    """Build a pyoti.dense or pyoti.semisparse csr_matrix from real sparse/dense blocks."""
    n = M0.shape[0]
    lil = mod.lil_matrix((n, n))
    M0_coo = scipy.sparse.coo_matrix(M0)
    for r, c, v in zip(M0_coo.row, M0_coo.col, M0_coo.data):
        if v != 0.0:
            lil[int(r), int(c)] = float(v)
    for idx, Mp in enumerate(M_perts):
        e = mod.e(idx + 1 if labels is None else labels[idx], order=order)
        Mp_coo = scipy.sparse.coo_matrix(Mp)
        for r, c, v in zip(Mp_coo.row, Mp_coo.col, Mp_coo.data):
            if v != 0.0:
                lil[int(r), int(c)] = lil[int(r), int(c)] + float(v) * e
    return lil.tocsr()


def _eb_beam_matrices_1d(nelem, L_val, EI_val, rhoA_val):
    """Consistent Euler-Bernoulli cantilever beam K, M (clamped at node 0; 2*nelem free DOFs)."""
    ndof_tot = 2 * (nelem + 1)
    le = L_val / nelem
    ke = (EI_val / le**3) * np.array(
        [
            [12.0, 6.0 * le, -12.0, 6.0 * le],
            [6.0 * le, 4.0 * le**2, -6.0 * le, 2.0 * le**2],
            [-12.0, -6.0 * le, 12.0, -6.0 * le],
            [6.0 * le, 2.0 * le**2, -6.0 * le, 4.0 * le**2],
        ]
    )
    me = (rhoA_val * le / 420.0) * np.array(
        [
            [156.0, 22.0 * le, 54.0, -13.0 * le],
            [22.0 * le, 4.0 * le**2, 13.0 * le, -3.0 * le**2],
            [54.0, 13.0 * le, 156.0, -22.0 * le],
            [-13.0 * le, -3.0 * le**2, -22.0 * le, 4.0 * le**2],
        ]
    )
    K = np.zeros((ndof_tot, ndof_tot))
    M = np.zeros((ndof_tot, ndof_tot))
    for el in range(nelem):
        d = slice(2 * el, 2 * el + 4)
        K[d, d] += ke
        M[d, d] += me
    return K[2:, 2:], M[2:, 2:]


def _eb_cantilever_3d_oti(nelem, L_oti, b_oti, t_oti, E_val, rho_val, mod=dn):
    """Assemble 3-D Euler-Bernoulli cantilever beam (4 DOFs/node: uy, rz, uz, ry; 200 free DOFs)."""
    E = float(E_val)
    rho = float(rho_val)
    A = b_oti * t_oti
    Iz = t_oti * (b_oti**3) / 12.0
    Iy = b_oti * (t_oti**3) / 12.0
    le = L_oti / float(nelem)
    le2 = le * le
    le3 = le2 * le

    # Stiffness factor EI / le^3 and mass factor rho * A * le / 420
    kz = E * Iz / le3
    ky = E * Iy / le3
    mf = rho * A * le / 420.0

    # Local 4x4 patterns for each bending plane
    k_pat = [
        (0, 0, 12.0), (0, 1, 6.0), (0, 2, -12.0), (0, 3, 6.0),
        (1, 0, 6.0),  (1, 1, 4.0), (1, 2, -6.0),  (1, 3, 2.0),
        (2, 0, -12.0), (2, 1, -6.0), (2, 2, 12.0), (2, 3, -6.0),
        (3, 0, 6.0),  (3, 1, 2.0), (3, 2, -6.0),  (3, 3, 4.0),
    ]
    m_pat = [
        (0, 0, 156.0), (0, 1, 22.0), (0, 2, 54.0),  (0, 3, -13.0),
        (1, 0, 22.0),  (1, 1, 4.0),  (1, 2, 13.0),  (1, 3, -3.0),
        (2, 0, 54.0),  (2, 1, 13.0), (2, 2, 156.0), (2, 3, -22.0),
        (3, 0, -13.0), (3, 1, -3.0), (3, 2, -22.0), (3, 3, 4.0),
    ]
    le_pow_k = {
        (0, 0): 1.0, (0, 1): le, (0, 2): 1.0, (0, 3): le,
        (1, 0): le, (1, 1): le2, (1, 2): le, (1, 3): le2,
        (2, 0): 1.0, (2, 1): le, (2, 2): 1.0, (2, 3): le,
        (3, 0): le, (3, 1): le2, (3, 2): le, (3, 3): le2,
    }
    le_pow_m = le_pow_k

    # Free DOFs: 4 * nelem (node 0 clamped)
    nfree = 4 * nelem
    lil_K = mod.lil_matrix((nfree, nfree))
    lil_M = mod.lil_matrix((nfree, nfree))

    ke_z = {(i, j): kz * c * le_pow_k[(i, j)] for i, j, c in k_pat}
    ke_y = {(i, j): ky * c * le_pow_k[(i, j)] for i, j, c in k_pat}
    me_b = {(i, j): mf * c * le_pow_m[(i, j)] for i, j, c in m_pat}

    for el in range(nelem):
        # y-bending DOFs: (uy, rz) at slots 0,1 of nodes el, el+1
        dofs_y = [4 * el + 0 - 4, 4 * el + 1 - 4, 4 * (el + 1) + 0 - 4, 4 * (el + 1) + 1 - 4]
        # z-bending DOFs: (uz, ry) at slots 2,3 of nodes el, el+1
        dofs_z = [4 * el + 2 - 4, 4 * el + 3 - 4, 4 * (el + 1) + 2 - 4, 4 * (el + 1) + 3 - 4]
        for i in range(4):
            for j in range(4):
                gi, gj = dofs_y[i], dofs_y[j]
                if gi >= 0 and gj >= 0:
                    lil_K[gi, gj] = lil_K[gi, gj] + ke_y[(i, j)]
                    lil_M[gi, gj] = lil_M[gi, gj] + me_b[(i, j)]
                gi, gj = dofs_z[i], dofs_z[j]
                if gi >= 0 and gj >= 0:
                    lil_K[gi, gj] = lil_K[gi, gj] + ke_z[(i, j)]
                    lil_M[gi, gj] = lil_M[gi, gj] + me_b[(i, j)]

    return lil_K.tocsr(), lil_M.tocsr()


def _cantilever_gamma_roots(n_roots):
    roots = []
    # Roots of cosh(g) * cos(g) + 1 = 0 are near (k + 0.5) * pi
    f = lambda g: math.cosh(g) * math.cos(g) + 1.0
    for k in range(n_roots):
        lo = max(0.5, k * math.pi + 0.1)
        hi = (k + 1) * math.pi + 0.5
        while f(lo) * f(hi) > 0:
            hi += 0.5
        roots.append(scipy.optimize.brentq(f, lo, hi, xtol=1e-15))
    return roots


class TestResidualSolve:
    def test_coupled_nonlinear_dense_and_semisparse_order5(self):
        # Solve:
        #   r0 = u0^2 + u1 - (3 + x) = 0
        #   r1 = u0 + u1^2 + u2 - (6 + y) = 0
        #   r2 = u1 * u2 + 2 * u2 - (4 + x * y) = 0
        # At (x, y) = (0, 0), u0 = 1, u1 = 2, u2 = 1 satisfies r = 0 identically.
        x_s, y_s = sp.symbols("x y", real=True)
        u0_s, u1_s, u2_s = sp.symbols("u0 u1 u2", real=True)
        eqs = sp.Matrix([
            u0_s**2 + u1_s - (3 + x_s),
            u0_s + u1_s**2 + u2_s - (6 + y_s),
            u1_s * u2_s + 2 * u2_s - (4 + x_s * y_s),
        ])
        J0 = np.array(eqs.jacobian([u0_s, u1_s, u2_s]).subs({u0_s: 1, u1_s: 2, u2_s: 1, x_s: 0, y_s: 0}), dtype=float)
        u_star = np.array([1.0, 2.0, 1.0])

        # Dense residual_solve (dense ndarray tangent)
        p_dn = dn.array([3.0, 6.0, 4.0], nbases=2, order=5)
        p_dn = p_dn + dn.array([1.0, 0.0, 0.0], nbases=2, order=5) * dn.e(1, order=5)
        p_dn = p_dn + dn.array([0.0, 1.0, 0.0], nbases=2, order=5) * dn.e(2, order=5)
        p_dn = p_dn + dn.array([0.0, 0.0, 1.0], nbases=2, order=5) * dn.e([1, 2], order=5)

        def res_dn(u):
            return dn.array([
                u[0] * u[0] + u[1] - p_dn[0],
                u[0] + u[1] * u[1] + u[2] - p_dn[1],
                u[1] * u[2] + 2.0 * u[2] - p_dn[2],
            ], nbases=2, order=5) if False else _stack3_dn(u, p_dn)

        def _stack3_dn(u, rhs):
            out = dn.zeros((3,), nbases=2, order=5)
            out[0] = u[0] * u[0] + u[1] - rhs[0]
            out[1] = u[0] + u[1] * u[1] + u[2] - rhs[1]
            out[2] = u[1] * u[2] + 2.0 * u[2] - rhs[2]
            return out

        u_dn = dn.residual_solve(res_dn, u_star, J0, order=5, nbases=2)
        assert _max_abs_oti(res_dn(u_dn), dn) < 1e-13

        # Sparse CSC tangent gives identical result
        u_sp = residual_solve(res_dn, u_star, scipy.sparse.csc_matrix(J0), order=5, nbases=2)
        assert _max_abs_oti(u_sp - u_dn, dn) < 1e-13

        # Callable tangent gives identical result
        lu = scipy.linalg.lu_factor(J0)
        u_cb = residual_solve(res_dn, u_star, lambda rhs: scipy.linalg.lu_solve(lu, rhs), order=5, nbases=2)
        assert _max_abs_oti(u_cb - u_dn, dn) < 1e-13

        # Semi-sparse with high labels {10, 42}
        e10 = ss.e(10, order=5)
        e42 = ss.e(42, order=5)
        p_ss = ss.zeros((3,), bases=(10, 42), order=5)
        ss._set_order_blocks(p_ss, 0, np.array([[3.0, 6.0, 4.0]]))
        p_ss[0] = p_ss[0] + e10
        p_ss[1] = p_ss[1] + e42
        p_ss[2] = p_ss[2] + e10 * e42

        def res_ss(u):
            out = ss.zeros((3,), bases=(10, 42), order=5)
            out[0] = u[0] * u[0] + u[1] - p_ss[0]
            out[1] = u[0] + u[1] * u[1] + u[2] - p_ss[1]
            out[2] = u[1] * u[2] + 2.0 * u[2] - p_ss[2]
            return out

        u_ss = ss.residual_solve(res_ss, u_star, J0, order=5, bases=(10, 42))
        assert list(u_ss.active_bases) == [10, 42]
        assert _max_abs_oti(res_ss(u_ss), ss) < 1e-13

        # Verify selected exact derivatives against SymPy implicit differentiation
        du_dx = np.linalg.solve(J0, np.array([1.0, 0.0, 0.0]))
        du_dy = np.linalg.solve(J0, np.array([0.0, 1.0, 0.0]))
        np.testing.assert_allclose(dn._get_order_blocks(u_dn, 1)[0], du_dx, atol=1e-13)
        np.testing.assert_allclose(dn._get_order_blocks(u_dn, 1)[1], du_dy, atol=1e-13)
        np.testing.assert_allclose(ss._get_order_blocks(u_ss, 1)[0], du_dx, atol=1e-13)
        np.testing.assert_allclose(ss._get_order_blocks(u_ss, 1)[1], du_dy, atol=1e-13)


class TestSparseEigsh:
    def test_matches_dense_geigh_dense_and_semisparse(self):
        rng = np.random.default_rng(20)
        n = 6
        K0 = np.diag([2.0, 5.0, 9.0, 14.0, 20.0, 27.0]) + 0.3 * np.diag(np.ones(n - 1), 1) + 0.3 * np.diag(np.ones(n - 1), -1)
        M0 = np.diag([1.5, 2.0, 2.5, 3.0, 3.5, 4.0]) + 0.1 * np.diag(np.ones(n - 1), 1) + 0.1 * np.diag(np.ones(n - 1), -1)
        K1 = np.diag(rng.normal(scale=0.15, size=n))
        K2 = 0.1 * (np.diag(np.ones(n - 1), 1) + np.diag(np.ones(n - 1), -1))
        M1 = np.diag(rng.normal(scale=0.05, size=n))
        M2 = np.diag(rng.normal(scale=0.05, size=n))

        # Dense CSR vs dense geigh
        K_csr = _to_oti_csr(K0, [K1, K2], mod=dn, order=4)
        M_csr = _to_oti_csr(M0, [M1, M2], mod=dn, order=4)
        K_dn = dn.array(K0, nbases=2, order=4) + dn.array(K1, nbases=2, order=4) * dn.e(1, order=4) + dn.array(K2, nbases=2, order=4) * dn.e(2, order=4)
        M_dn = dn.array(M0, nbases=2, order=4) + dn.array(M1, nbases=2, order=4) * dn.e(1, order=4) + dn.array(M2, nbases=2, order=4) * dn.e(2, order=4)

        w_sp, V_sp = dn.eigsh(K_csr, M_csr, k=3, sigma=0.0)
        w_d, V_d = dn.geigh(K_dn, M_dn, subset_by_index=(0, 2))
        assert _max_abs_oti(w_sp - w_d, dn) < 1e-11
        assert _max_abs_oti(K_csr @ V_sp - (M_csr @ V_sp) * w_sp[None, :], dn) < 1e-11

        # eigvals_only + M=None
        w_id = dn.eigsh(K_csr, k=3, sigma=0.0, eigvals_only=True)
        assert w_id.shape == (3,)
        w_id_d = dn.eigh(K_dn, eigvals_only=True)[:3]
        assert _max_abs_oti(w_id - w_id_d, dn) < 1e-11

        # Semisparse CSR with disjoint/overlapping high labels {10, 50} and {50, 200}
        K_ss = _to_oti_csr(K0, [K1, K2], mod=ss, labels=[10, 50], order=3)
        M_ss = _to_oti_csr(M0, [M1, M2], mod=ss, labels=[50, 200], order=3)
        w_ss, V_ss = ss.eigsh(K_ss, M_ss, k=3, sigma=0.0)
        assert list(w_ss.active_bases) == [10, 50, 200]
        assert _max_abs_oti(K_ss @ V_ss - (M_ss @ V_ss) * w_ss[None, :], ss) < 1e-11

        # Reject cholesky (bordered tangent is indefinite)
        with pytest.raises(ValueError):
            res_eigsh(K_csr, M_csr, k=2, solver="cholesky")

        # Repeated eigenvalues -> LinAlgError
        I_csr = _to_oti_csr(np.eye(4), [0.1 * np.diag([1.0, 2.0, 3.0, 4.0])], mod=dn, order=2)
        with pytest.raises(np.linalg.LinAlgError):
            dn.eigsh(I_csr, k=2, sigma=0.0)

    def test_bordered_tangent_badly_scaled_km(self):
        rng = np.random.default_rng(20)
        n = 6
        K0 = np.diag([2.0, 5.0, 9.0, 14.0, 20.0, 27.0]) + 0.3 * np.diag(np.ones(n - 1), 1) + 0.3 * np.diag(np.ones(n - 1), -1)
        M0 = np.diag([1.5, 2.0, 2.5, 3.0, 3.5, 4.0]) + 0.1 * np.diag(np.ones(n - 1), 1) + 0.1 * np.diag(np.ones(n - 1), -1)
        K1 = np.diag(rng.normal(scale=0.15, size=n))
        K2 = 0.1 * (np.diag(np.ones(n - 1), 1) + np.diag(np.ones(n - 1), -1))
        M1 = np.diag(rng.normal(scale=0.05, size=n))
        M2 = np.diag(rng.normal(scale=0.05, size=n))

        K_ref = _to_oti_csr(K0, [K1, K2], mod=dn, order=4)
        M_ref = _to_oti_csr(M0, [M1, M2], mod=dn, order=4)
        W_ref, _ = dn.eigsh(K_ref, M_ref, k=3, sigma=0.0)

        for sK, sM in [(1e10, 1e-10), (1e-10, 1e10)]:
            K_s = _to_oti_csr(K0 * sK, [K1 * sK, K2 * sK], mod=dn, order=4)
            M_s = _to_oti_csr(M0 * sM, [M1 * sM, M2 * sM], mod=dn, order=4)
            ratio = sK / sM
            tol = -1.0 if ratio >= 1.0 else 1e-12 * ratio
            W_s, Phi_s = dn.eigsh(K_s, M_s, k=3, sigma=0.0, tol=tol)

            for p in range(5):
                np.testing.assert_allclose(
                    dn._get_order_blocks(W_s, p),
                    dn._get_order_blocks(W_ref, p) * ratio,
                    rtol=1e-11,
                    atol=1e-12 * ratio,
                )

            R_gep = K_s @ Phi_s - (M_s @ Phi_s) * W_s[None, :]
            Phi_MPhi = Phi_s * (M_s @ Phi_s)
            gep_scale = float(np.max(np.abs(K_s.real.data))) * float(np.max(np.abs(Phi_s.real)))
            for p in range(1, 5):
                assert float(np.max(np.abs(dn._get_order_blocks(Phi_MPhi, p).sum(axis=1)))) < 1e-13
                assert float(np.max(np.abs(dn._get_order_blocks(R_gep, p)))) < 1e-11 * gep_scale


class TestCantileverBeamIJNME2025:
    def test_section4_order10_wrt_length_and_order4_wrt_bt(self):
        # Exact parameters from 2025_IJNME.pdf Section 4:
        # 50 Euler-Bernoulli elements, L = 5 m, b = 0.01 m, t = 0.015 m,
        # E = 68.9 GPa, rho = 2700 kg/m^3.
        nelem = 50
        L0 = 5.0
        b0 = 0.01
        t0 = 0.015
        E = 68.9e9
        rho = 2700.0
        A0 = b0 * t0
        Iy0 = b0 * t0**3 / 12.0
        Iz0 = t0 * b0**3 / 12.0

        # Part A: Order 10 w.r.t. L using dense CSR eigsh (200 free DOFs, first 6 modes).
        L_oti = dn.number(L0, order=10) + dn.e(1, order=10)
        b_c = dn.number(b0, order=10)
        t_c = dn.number(t0, order=10)
        K, M = _eb_cantilever_3d_oti(nelem, L_oti, b_c, t_c, E, rho, mod=dn)
        assert K.shape == (200, 200)

        W, Phi = dn.eigsh(K, M, k=6, sigma=0.0)

        # Analytical continuum eigenvalues Eq. (29), sorted ascending
        gammas = _cantilever_gamma_roots(4)
        w_an = sorted(
            [g**4 * E * Iz0 / (rho * A0 * L0**4) for g in gammas]
            + [g**4 * E * Iy0 / (rho * A0 * L0**4) for g in gammas]
        )[:6]
        w0_fem = dn._get_order_blocks(W, 0)[0]
        np.testing.assert_allclose(w0_fem, w_an, rtol=1e-4)

        # Check OTI residuals across ALL orders 0..10 (relative to |K0| / |w0|)
        R_gep = K @ Phi - (M @ Phi) * W[None, :]
        Phi_MPhi = Phi * (M @ Phi)
        for p in range(1, 11):
            w_p_deriv = float(math.factorial(p)) * dn._get_order_blocks(W, p)[0]
            w_p_exact = ((-1.0) ** p) * (math.factorial(p + 3) / 6.0) * w0_fem * (L0 ** (-p))
            np.testing.assert_allclose(w_p_deriv, w_p_exact, rtol=1e-9, atol=1e-12)
            # Normalization residual at order p >= 1 must vanish
            assert float(np.max(np.abs(dn._get_order_blocks(Phi_MPhi, p).sum(axis=1)))) < 1e-12
            # Eigenproblem residual scaled by ||K||_0 * ||Phi||_0 * L0^{-p}
            k_scale = float(np.max(np.abs(K.real.data))) * (L0 ** (-p))
            assert float(np.max(np.abs(dn._get_order_blocks(R_gep, p)))) < 1e-10 * k_scale

        # Part B: Order 4 w.r.t. (b, t) using semisparse CSR eigsh with high bases {10, 50}.
        L_ss = ss.number(L0, order=4)
        b_ss = ss.number(b0, order=4) + ss.e(10, order=4)
        t_ss = ss.number(t0, order=4) + ss.e(50, order=4)
        K_ss, M_ss = _eb_cantilever_3d_oti(nelem, L_ss, b_ss, t_ss, E, rho, mod=ss)
        W_ss, Phi_ss = ss.eigsh(K_ss, M_ss, k=6, sigma=0.0)
        assert list(W_ss.active_bases) == [10, 50]

        # Mode 0 is fundamental z-bending (lambda ~ b^2), mode 1 is fundamental y-bending (lambda ~ t^2)
        # Note: cond(K0) ~ 6.7e7 for the 50-element 3-D beam, so orders 1..4 accumulate ~1e-10..3e-8 rel err.
        lam0 = float(W_ss[0].real)
        lam1 = float(W_ss[1].real)
        # First derivatives: d(lam0)/db = 2*lam0/b0, d(lam0)/dt = 0; reverse for lam1
        assert abs(float(W_ss[0].get_deriv([10])) - 2.0 * lam0 / b0) < 1e-8 * (lam0 / b0)
        assert abs(float(W_ss[0].get_deriv([50]))) < 1e-8 * (lam0 / t0)
        assert abs(float(W_ss[1].get_deriv([50])) - 2.0 * lam1 / t0) < 1e-8 * (lam1 / t0)
        assert abs(float(W_ss[1].get_deriv([10]))) < 1e-8 * (lam1 / b0)
        # Second derivatives: d^2(lam0)/db^2 = 2*lam0/b0^2; all 3rd/4th derivatives vanish identically!
        assert abs(float(W_ss[0].get_deriv([10, 10])) - 2.0 * lam0 / b0**2) < 1e-8 * (lam0 / b0**2)
        assert abs(float(W_ss[1].get_deriv([50, 50])) - 2.0 * lam1 / t0**2) < 1e-8 * (lam1 / t0**2)
        assert abs(float(W_ss[0].get_deriv([10, 10, 10]))) < 1e-7 * (lam0 / b0**3)
        assert abs(float(W_ss[1].get_deriv([50, 50, 50]))) < 1e-7 * (lam1 / t0**3)
        assert abs(float(W_ss[0].get_deriv([10, 10, 10, 10]))) < 1e-7 * (lam0 / b0**4)
        assert abs(float(W_ss[1].get_deriv([50, 50, 50, 50]))) < 1e-7 * (lam1 / t0**4)
