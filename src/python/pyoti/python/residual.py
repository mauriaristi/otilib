"""Generic residual-based HYPAD solver and sparse CSR symmetric eigensolver.

Implements the order-by-order lifting scheme of Ariza et al., IJNME 2025 (2025_IJNME.pdf,
Section 3, Steps I-IV):
  - Step I:   Solve the real order-0 problem once.
  - Step II:  Factor the real tangent matrix once (dense LU or sparse LU / UMFPACK).
  - Step III: For each order p = 1..m, evaluate the truncated residual r(u) and solve a
              purely real multi-RHS linear system with the reused factorization.

Note: No top-level imports of ``pyoti.dense`` or ``pyoti.semisparse`` are performed so those
extension modules can lazily delegate here without circular imports.
"""

import numpy as np
import scipy.linalg
import scipy.sparse
import scipy.sparse.linalg


def _make_real_solver(tangent, solver="SuperLU", solver_args=None):
    """Factor a real tangent operator once and return a callable solving ``T x = rhs``."""
    kw = {} if solver_args is None else dict(solver_args)

    if callable(tangent):
        def _wrap_callable(rhs):
            arr = np.asarray(rhs, dtype=np.float64)
            return np.asarray(tangent(arr), dtype=np.float64)
        return _wrap_callable

    if scipy.sparse.issparse(tangent):
        t_csc = tangent.tocsc()
        if solver in ("SuperLU", "LU", "lu", "splu"):
            return scipy.sparse.linalg.splu(t_csc, **kw).solve
        if solver in ("ILU", "ilu", "spilu"):
            return scipy.sparse.linalg.spilu(t_csc, **kw).solve
        if solver in ("UMFPACK", "umfpack", "luumf"):
            from scikits.umfpack import splu as umfpack_splu
            t_csc.indices = t_csc.indices.astype(np.int64)
            t_csc.indptr = t_csc.indptr.astype(np.int64)
            return umfpack_splu(t_csc, **kw).solve
        if solver in ("cholesky", "ch", "CH"):
            from sksparse.cholmod import cholesky
            return cholesky(t_csc, **kw)
        raise ValueError(
            "Unsupported solver {!r}. Try 'SuperLU', 'spilu', 'cholesky', or 'umfpack'".format(solver)
        )

    t_dense = np.asarray(tangent, dtype=np.float64)
    if t_dense.ndim != 2 or t_dense.shape[0] != t_dense.shape[1]:
        raise ValueError("tangent must be a square 2-D matrix, got shape {}".format(t_dense.shape))
    lu, piv = scipy.linalg.lu_factor(t_dense)

    def _dense_solve(rhs):
        return scipy.linalg.lu_solve((lu, piv), rhs)

    return _dense_solve


def _infer_algebra_from_obj(obj):
    import pyoti.full.dense as _dense
    import pyoti.diagonal.dense as _diag_dense
    import pyoti.diagonal.semisparse as _diag
    import pyoti.full.semisparse as _ss

    if isinstance(obj, _diag.oarrdss):
        return _diag, True
    if isinstance(obj, _diag_dense.domat):
        return _diag_dense, False
    if isinstance(obj, _ss.oarrss):
        return _ss, True
    if isinstance(obj, _dense.omat):
        return _dense, False
    raise TypeError(
        "residual_fn must return a pyoti.full.dense.omat, pyoti.full.semisparse.oarrss, "
        "pyoti.diagonal.dense.domat, or pyoti.diagonal.semisparse.oarrdss, got {}".format(
            type(obj).__name__
        )
    )


def residual_solve(
    residual_fn,
    u0,
    tangent,
    order=None,
    nbases=None,
    bases=None,
    algebra=None,
    solver="SuperLU",
    solver_args=None,
):
    """Solve an implicit/nonlinear OTI system ``residual_fn(u) = 0`` order by order.

    Parameters
    ----------
    residual_fn : callable
        Evaluates the truncated OTI residual ``r = residual_fn(u)``.
    u0 : array_like
        Real order-0 solution, 1-D ``(n,)`` or 2-D ``(n, nrhs)``.
    tangent : ndarray, scipy.sparse matrix, or callable
        Real Jacobian ``dr/du`` evaluated at ``u0`` (or a callable solving ``T x = rhs``).
    order : int, optional
        Truncation order ``m``. Inferred from a probe evaluation if omitted.
    nbases : int, optional
        Number of active bases for dense mode. Inferred from a probe evaluation if omitted.
    bases : sequence of int, optional
        Active basis labels for semi-sparse mode.
    algebra : module, optional
        ``pyoti.dense`` or ``pyoti.semisparse``.
    solver : str, optional
        Sparse factorization backend (default ``'SuperLU'``).
    solver_args : dict, optional
        Extra keyword arguments forwarded to the sparse factorizer.

    Returns
    -------
    omat or oarrss
        High-order OTI solution matching ``u0.shape``.
    """
    import pyoti.full.dense as _dense
    import pyoti.diagonal.dense as _diag_dense
    import pyoti.diagonal.semisparse as _diag
    import pyoti.full.semisparse as _ss

    u0_arr = np.asarray(u0, dtype=np.float64)
    if u0_arr.ndim not in (1, 2):
        raise ValueError("residual_solve: u0 must be 1-D or 2-D, got shape {}".format(u0_arr.shape))
    n = u0_arr.shape[0]

    alg = algebra
    if alg is None:
        alg = _ss if bases is not None else _dense
    is_ss = (alg is _ss) or (alg is _diag)

    need_probe = (order is None) or (not is_ss and nbases is None) or (is_ss and bases is None)
    if need_probe:
        u_probe = alg.zeros(u0_arr.shape, order=0)
        alg._set_order_blocks(u_probe, 0, u0_arr[None, ...])
        r_probe = residual_fn(u_probe)
        alg, is_ss = _infer_algebra_from_obj(r_probe)
        if order is None:
            order = int(r_probe.order)
        if is_ss and bases is None:
            bases = list(r_probe.active_bases)
        elif (not is_ss) and nbases is None:
            nbases = len(r_probe.active_bases)

    trc_order = int(order)
    if trc_order < 0:
        raise ValueError("residual_solve: order must be nonnegative, got {}".format(trc_order))

    if is_ss:
        active_bases = tuple(sorted(set(bases or ())))
        u = alg.zeros(u0_arr.shape, bases=active_bases, order=trc_order)
        n_active = len(active_bases)
    else:
        nact = int(nbases or 0)
        u = alg.zeros(u0_arr.shape, nbases=nact, order=trc_order)
        n_active = nact

    alg._set_order_blocks(u, 0, u0_arr[None, ...])

    if trc_order == 0 or n_active == 0 or n == 0:
        return u

    solve_fn = _make_real_solver(tangent, solver=solver, solver_args=solver_args)

    for p in range(1, trc_order + 1):
        r = residual_fn(u)
        rp = alg._get_order_blocks(r, p)  # shape (N_p, *u0_arr.shape)
        if u0_arr.ndim == 1:
            rhs = np.ascontiguousarray(-rp.T)  # (n, N_p)
            if rhs.any():
                sol = np.asarray(solve_fn(rhs), dtype=np.float64).reshape(n, rp.shape[0])
                up = sol.T
            else:
                up = np.zeros_like(rp)
        else:
            nrhs = u0_arr.shape[1]
            np_dirs = rp.shape[0]
            rhs = np.ascontiguousarray(np.moveaxis(-rp, 1, 0).reshape(n, np_dirs * nrhs))
            if rhs.any():
                sol = np.asarray(solve_fn(rhs), dtype=np.float64).reshape(n, np_dirs * nrhs)
                up = np.moveaxis(sol.reshape(n, np_dirs, nrhs), 1, 0)
            else:
                up = np.zeros_like(rp)
        alg._set_order_blocks(u, p, up)

    return u


def eigsh(
    K,
    M=None,
    k=6,
    sigma=None,
    which="LM",
    solver="SuperLU",
    solver_args=None,
    tol=-1.0,
    eigvals_only=False,
):
    """Sparse CSR generalized symmetric eigensolver using the bordered tangent (2025_IJNME.pdf Eq. 12).

    Parameters
    ----------
    K : pyoti.dense.csr_matrix or pyoti.semisparse.csr_matrix
        Symmetric sparse stiffness matrix (``n x n``).
    M : same csr_matrix type, optional
        Symmetric positive-definite sparse mass matrix (``n x n``). ``None`` means identity.
    k : int, optional
        Number of eigenpairs to compute (default 6).
    sigma : float, optional
        Shift for shift-invert mode passed to ``scipy.sparse.linalg.eigsh``.
    which : str, optional
        Which ``k`` eigenvalues to compute (passed to ``scipy.sparse.linalg.eigsh``).
    solver : str, optional
        Sparse LU backend for the indefinite bordered tangent (``'SuperLU'`` or ``'umfpack'``).
    solver_args : dict, optional
        Extra keyword arguments for the sparse factorizer.
    tol : float, optional
        Near-repeated eigenvalue threshold (``< 0`` uses ``1e-12 * max(1, |lambda|_max)``).
    eigvals_only : bool, optional
        If True, return only the eigenvalues ``W`` of shape ``(k,)``.

    Returns
    -------
    W or (W, Phi)
        Eigenvalues ``W`` of shape ``(k,)``, and (unless ``eigvals_only``) eigenvectors ``Phi``
        of shape ``(n, k)`` normalized such that ``Phi^T M Phi = I``.
    """
    import pyoti.full.dense as _dense
    import pyoti.diagonal.dense as _diag_dense
    import pyoti.diagonal.semisparse as _diag
    import pyoti.full.semisparse as _ss

    if isinstance(K, _dense.csr_matrix):
        alg = _dense
        is_ss = False
    elif isinstance(K, _diag_dense.csr_matrix):
        alg = _diag_dense
        is_ss = False
    elif isinstance(K, _ss.csr_matrix):
        alg = _ss
        is_ss = True
    elif isinstance(K, _diag.csr_matrix):
        alg = _diag
        is_ss = True
    else:
        raise TypeError(
            "eigsh expects a pyoti.full.dense, pyoti.full.semisparse, "
            "pyoti.diagonal.dense, or pyoti.diagonal.semisparse csr_matrix"
        )

    if M is not None and not isinstance(M, type(K)):
        raise TypeError("eigsh: K and M must be csr_matrix instances of the same module")

    n, n2 = K.shape
    if n != n2:
        raise ValueError("eigsh: K must be square, got shape {}".format(K.shape))
    if M is not None and M.shape != (n, n):
        raise ValueError("eigsh: M shape {} does not match K shape {}".format(M.shape, K.shape))

    k = int(k)
    if k < 1 or k > n:
        raise ValueError("eigsh: k={} must satisfy 1 <= k <= {}".format(k, n))

    if solver in ("cholesky", "ch", "CH"):
        raise ValueError(
            "eigsh: bordered tangent matrix is indefinite; use solver='SuperLU' or 'umfpack'"
        )

    trc = max(int(K.order), 0 if M is None else int(M.order))
    if is_ss:
        bases = tuple(sorted(set(K.active_bases) | (set() if M is None else set(M.active_bases))))
        n_active = len(bases)
    else:
        nact = max(len(K.active_bases), 0 if M is None else len(M.active_bases))
        n_active = nact

    # Step I: Order-0 real symmetric (generalized) eigenproblem.
    k0 = K.real
    m0 = None if M is None else M.real

    if k >= n - 1 or n <= 2:
        w_all, v_all = scipy.linalg.eigh(k0.toarray(), None if m0 is None else m0.toarray())
        w0 = np.asarray(w_all[:k], dtype=np.float64)
        phi0 = np.asarray(v_all[:, :k], dtype=np.float64)
    else:
        w0, phi0 = scipy.sparse.linalg.eigsh(k0, k=k, M=m0, sigma=sigma, which=which)
        idx = np.argsort(w0)
        w0 = np.asarray(w0[idx], dtype=np.float64)
        phi0 = np.asarray(phi0[:, idx], dtype=np.float64)

    m0_sp = scipy.sparse.eye(n, format="csc") if m0 is None else m0.tocsc()
    for q in range(k):
        nrm = float(np.dot(phi0[:, q], m0_sp @ phi0[:, q]))
        if nrm <= 0.0 or not np.isfinite(nrm):
            raise np.linalg.LinAlgError("eigsh: mass matrix M is not positive definite")
        phi0[:, q] /= np.sqrt(nrm)

    if is_ss:
        W = alg.zeros((k,), bases=bases, order=trc)
        Phi = alg.zeros((n, k), bases=bases, order=trc)
    else:
        W = alg.zeros((k,), nbases=nact, order=trc)
        Phi = alg.zeros((n, k), nbases=nact, order=trc)

    alg._set_order_blocks(W, 0, w0[None, ...])
    alg._set_order_blocks(Phi, 0, phi0[None, ...])

    if trc == 0 or n_active == 0:
        return W if eigvals_only else (W, Phi)

    # Repeated-eigenvalue guard (degenerate subspace deferred).
    wmax = max(1.0, float(np.max(np.abs(w0))))
    thresh = (1e-12 * wmax) if tol < 0.0 else float(tol)
    if k > 1 and np.any(np.diff(w0) <= thresh):
        raise np.linalg.LinAlgError("eigsh: repeated or near-repeated eigenvalues are not yet supported")

    # Step II: Factor once-per-mode indefinite bordered tangent matrix T^(q) (Eq. 12).
    # Symmetrically equilibrate the border row/column so ||alpha * M0 phi0||_2 matches the RMS row
    # norm of A_q = K0 - w0[q] * M0; without scaling, SI-unit problems (||K|| >> ||M phi||) lose
    # several digits in the normalization residual.
    k0_csc = k0.tocsc()
    solvers = []
    alphas = []
    for q in range(k):
        aq = (k0_csc - w0[q] * m0_sp).tocsc()
        m_phi = (m0_sp @ phi0[:, q]).reshape(n, 1)
        a_scale = float(np.linalg.norm(aq.data)) / np.sqrt(float(n)) if aq.nnz else 0.0
        b_norm = float(np.linalg.norm(m_phi))
        alpha = (a_scale / b_norm) if (a_scale > 0.0 and b_norm > 0.0) else 1.0
        if not np.isfinite(alpha) or alpha <= 0.0:
            alpha = 1.0
        alphas.append(alpha)
        m_phi_sp = scipy.sparse.csc_matrix(alpha * m_phi)
        tq = scipy.sparse.bmat(
            [[aq, -m_phi_sp], [-m_phi_sp.T, None]],
            format="csc",
        )
        try:
            solvers.append(_make_real_solver(tq, solver=solver, solver_args=solver_args))
        except RuntimeError as exc:
            raise np.linalg.LinAlgError(
                "eigsh: singular bordered tangent (possible repeated eigenvalue)"
            ) from exc

    # Step III: Order-by-order HYPAD residual lifting.
    for p in range(1, trc + 1):
        k_phi = K @ Phi
        m_phi_oti = Phi if M is None else (M @ Phi)
        r_gep = alg._get_order_blocks(k_phi, p) - alg._get_order_blocks(m_phi_oti * W[None, :], p)
        r_norm = 0.5 * alg._get_order_blocks(Phi * m_phi_oti, p).sum(axis=1)

        np_dirs = r_gep.shape[0]
        phi_p = np.zeros((np_dirs, n, k), dtype=np.float64)
        w_p = np.zeros((np_dirs, k), dtype=np.float64)

        for q in range(k):
            alpha = alphas[q]
            rhs = np.empty((n + 1, np_dirs), dtype=np.float64)
            rhs[:n, :] = -r_gep[:, :, q].T
            rhs[n, :] = alpha * r_norm[:, q]
            if rhs.any():
                sol = np.asarray(solvers[q](rhs), dtype=np.float64).reshape(n + 1, np_dirs)
                phi_p[:, :, q] = sol[:n, :].T
                w_p[:, q] = alpha * sol[n, :]

        alg._set_order_blocks(Phi, p, phi_p)
        alg._set_order_blocks(W, p, w_p)

    return W if eigvals_only else (W, Phi)
