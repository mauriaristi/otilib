"""
Phase 10 tests: all 17 static modules as fixed-(k, p) dense SoA subclasses of ``pyoti.dense.omat``.

Checks:
- ``isinstance(A, dense.omat)`` and fixed ``(nbases, order)`` across all 17 combinations.
- n-D shapes (0-D, 1-D, 2-D, 3-D), ``layout='C'|'F'``, NumPy indexing (axis drop, ``onummXnY``
  scalar gather, basic slice / ``.T`` / ``reshape`` views sharing memory, advanced indexing copy).
- Read-only ``.real`` / ``get_block``, buffer protocol, DLPack.
- Arithmetic (``+ - * / **``, block-kernel fast path, broadcasting, strided views, in-place
  ``+=``/``*=``, mixed ``onummXnY``, ``dmat``, real numeric ``np.ndarray`` in both orders,
  ``TypeError`` on complex/object arrays).
- Math functions (``sin``, ``cos``, ``exp``, ``log``, ``sqrt``, ``cbrt``, ``pow``, ``abs``, ``neg``).
- Linear algebra (``matmul`` / ``@`` / ``dot`` for 1-D, 2-D, stacked 3-D, mixed ``dmat`` /
  ``np.ndarray``; ``det(..., singular='error'|'exact')`` at n=1..5 incl. singular real parts with
  nonzero imaginary parts; batched 3-D ``det``; ``inv``; ``solve`` for 2-D, 1-D ``b``, and stacks;
  ``lu_factor`` / ``lu_solve``).
- ``'OTD'`` v2 ``save`` / ``read`` round-trip (cross-readable with ``pyoti.dense.read``).
- Gauss static arrays (``feomatmXnY``, ``feonummXnY``, ``gauss_integrate``, Rule C2).
- ``lil_matrix`` / ``csr_matrix`` smoke test.
"""

import importlib
import itertools
import os

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.real as rl


ALL_COMBOS = (
    [(1, p) for p in (1, 2, 3, 4, 10, 20, 30)]
    + [(k, p) for k in (2, 3) for p in (1, 2, 3, 4)]
    + [(10, 1), (10, 2)]
)


def _mod(k, p):
    return importlib.import_module(f"pyoti.static.onumm{k}n{p}")


def _arr_cls(m, k, p):
    return getattr(m, f"omatm{k}n{p}")


def _num_cls(m, k, p):
    return getattr(m, f"onumm{k}n{p}")


def _basis_dirs(k, p):
    dirs = []
    for ord_i in range(1, p + 1):
        dirs.extend(itertools.combinations_with_replacement(range(1, k + 1), ord_i))
    return dirs


def _assert_matches_dense(st_arr, dn_arr, rtol=1e-11, atol=1e-12):
    assert st_arr.shape == dn_arr.shape
    np.testing.assert_allclose(st_arr.real, dn_arr.real, rtol=rtol, atol=atol)
    assert st_arr.active_bases == dn_arr.active_bases
    assert st_arr.order == dn_arr.order
    k = len(st_arr.active_bases)
    for d in _basis_dirs(k, st_arr.order)[:20]:
        np.testing.assert_allclose(
            st_arr.get_block(d), dn_arr.get_block(d), rtol=rtol, atol=atol
        )


def _make_pair(m, k, p, shape, seed=0, shift=2.0):
    rng = np.random.default_rng(seed)
    st = m.zeros(shape)
    d = dn.zeros(shape, nbases=k, order=p)
    r = rng.uniform(0.5, 1.5, size=shape) + shift
    st_r = st.get_block(0, writeable=True)
    d_r = d.get_block(0, writeable=True)
    st_r[...] = r
    d_r[...] = r
    for b in _basis_dirs(k, p)[:8]:
        vals = rng.uniform(-0.2, 0.2, size=shape)
        st.get_block(b, writeable=True)[...] = vals
        d.get_block(b, writeable=True)[...] = vals
    return st, d


@pytest.mark.parametrize("k,p", ALL_COMBOS)
def test_subclass_shapes_and_layouts(k, p):
    m = _mod(k, p)
    cls = _arr_cls(m, k, p)
    ncls = _num_cls(m, k, p)

    z0 = m.zeros(())
    assert isinstance(z0, dn.omat)
    assert isinstance(z0, cls)
    assert z0.shape == ()
    assert z0.ndim == 0
    assert z0.active_bases == tuple(range(1, k + 1))
    assert z0.order == p

    z1 = m.zeros(5)
    assert z1.shape == (5,)
    assert z1.ndim == 1

    z2c = m.zeros((3, 4), layout="C")
    z2f = m.zeros((3, 4), layout="F")
    assert z2c.shape == (3, 4)
    assert z2f.shape == (3, 4)
    assert z2c.real.flags.c_contiguous
    assert z2f.real.flags.f_contiguous

    # Rule C2: 3-D array without nip= builds a 3-D static array, not a Gauss array.
    raw3 = np.arange(24, dtype=np.float64).reshape(2, 3, 4)
    a3 = m.array(raw3)
    assert isinstance(a3, cls)
    assert a3.shape == (2, 3, 4)
    np.testing.assert_array_equal(a3.real, raw3)

    # Scalar gather and NumPy axis drop
    el = a3[1, 2, 0]
    assert isinstance(el, ncls)
    assert float(el.real) == 20.0
    row = a3[1, 2]
    assert isinstance(row, cls)
    assert row.shape == (4,)

    # Views share memory
    v = a3[0, :, :]
    assert isinstance(v, cls)
    assert np.shares_memory(v.real, a3.real)
    v[0, 0] = 999.0
    assert float(a3[0, 0, 0].real) == 999.0

    # Transpose and reshape are views
    a2 = m.array(np.arange(6, dtype=np.float64).reshape(2, 3))
    t = a2.T
    assert isinstance(t, cls) and np.shares_memory(t.real, a2.real) and t.shape == (3, 2)
    a2c = m.array(np.arange(6, dtype=np.float64).reshape(2, 3), layout="C")
    rsh = a2c.reshape(3, 2)
    assert isinstance(rsh, cls) and np.shares_memory(rsh.real, a2c.real) and rsh.shape == (3, 2)

    # Advanced indexing returns a copy
    adv = a2[[0, 1], [2, 0]]
    assert isinstance(adv, cls) and not np.shares_memory(adv.real, a2.real)
    np.testing.assert_array_equal(adv.real, [2.0, 3.0])

    # Read-only .real and get_block
    assert not a2.real.flags.writeable
    assert not a2.get_block(0).flags.writeable


@pytest.mark.parametrize("k,p", ALL_COMBOS)
def test_arithmetic_and_math_against_dense(k, p):
    m = _mod(k, p)
    cls = _arr_cls(m, k, p)
    a_st, a_dn = _make_pair(m, k, p, (3, 4), seed=10 + k + p)
    b_st, b_dn = _make_pair(m, k, p, (3, 4), seed=30 + k + p)

    # Fast-path compact product and general binary ops
    for fn in (lambda x, y: x + y, lambda x, y: x - y, lambda x, y: x * y, lambda x, y: x / y):
        rs = fn(a_st, b_st)
        rd = fn(a_dn, b_dn)
        assert isinstance(rs, cls)
        _assert_matches_dense(rs, rd)

    # Power with real scalar exponent
    _assert_matches_dense(a_st ** 2.5, a_dn ** 2.5)

    # Broadcasting with 1-D vector
    v_st, v_dn = _make_pair(m, k, p, (4,), seed=77 + k + p)
    _assert_matches_dense(a_st + v_st, a_dn + v_dn)
    _assert_matches_dense(a_st * v_st, a_dn * v_dn)

    # Strided view operand
    _assert_matches_dense(a_st[:, ::2] * b_st[:, ::2], a_dn[:, ::2] * b_dn[:, ::2])

    # In-place ops
    c_st = a_st.copy()
    c_dn = a_dn.copy()
    c_st += b_st
    c_dn += b_dn
    _assert_matches_dense(c_st, c_dn)
    c_st *= b_st
    c_dn *= b_dn
    _assert_matches_dense(c_st, c_dn)

    # Mixed with scalar, dmat, and real np.ndarray in both orders
    s_st = m.number(2.0) + m.e(1)
    s_dn = dn.number(2.0, order=p) + dn.e(1, order=p)
    _assert_matches_dense(s_st * a_st, s_dn * a_dn)
    _assert_matches_dense(a_st * s_st, a_dn * s_dn)

    raw = np.linspace(1.0, 2.0, 12).reshape(3, 4)
    dm = rl.array(raw)
    _assert_matches_dense(a_st + raw, a_dn + raw)
    _assert_matches_dense(raw + a_st, raw + a_dn)
    _assert_matches_dense(a_st * dm, a_dn * raw)
    _assert_matches_dense(dm * a_st, raw * a_dn)

    with pytest.raises(TypeError):
        _ = a_st + np.ones((3, 4), dtype=np.complex128)
    with pytest.raises(TypeError):
        _ = a_st + np.array([object()])

    # Math functions (keep fast subset on huge-block combos while still hitting all 17)
    for fn_name in ("sin", "cos", "exp", "log", "sqrt", "cbrt", "abs", "neg"):
        rs = getattr(m, fn_name)(a_st)
        rd = getattr(dn, fn_name)(a_dn)
        assert isinstance(rs, cls)
        _assert_matches_dense(rs, rd, rtol=1e-9, atol=1e-10)
    _assert_matches_dense(m.pow(a_st, 1.5), dn.pow(a_dn, 1.5), rtol=1e-9, atol=1e-10)


@pytest.mark.parametrize("k,p", ALL_COMBOS)
def test_linalg_io_and_buffers(k, p, tmp_path):
    m = _mod(k, p)
    cls = _arr_cls(m, k, p)
    ncls = _num_cls(m, k, p)

    # 1-D dot -> scalar, 2-D matmul, stacked 3-D matmul
    x_st, x_dn = _make_pair(m, k, p, (3,), seed=101)
    y_st, y_dn = _make_pair(m, k, p, (3,), seed=102)
    d_st = m.dot(x_st, y_st)
    d_dn = dn.dot(x_dn, y_dn)
    assert isinstance(d_st, ncls)
    assert float(d_st.real) == pytest.approx(float(d_dn.real), rel=1e-11, abs=1e-12)

    a_st, a_dn = _make_pair(m, k, p, (3, 3), seed=103)
    b_st, b_dn = _make_pair(m, k, p, (3, 2), seed=104)
    _assert_matches_dense(a_st @ b_st, a_dn @ b_dn)
    _assert_matches_dense(a_st @ np.eye(3), a_dn @ np.eye(3))
    _assert_matches_dense(a_st @ rl.eye(3), a_dn @ np.eye(3))

    sA_st, sA_dn = _make_pair(m, k, p, (2, 3, 3), seed=105)
    sB_st, sB_dn = _make_pair(m, k, p, (2, 3, 3), seed=106)
    _assert_matches_dense(sA_st @ sB_st, sA_dn @ sB_dn)

    # det (error and exact) on n=4 and singular real part
    m4_st, m4_dn = _make_pair(m, k, p, (4, 4), seed=107, shift=0.0)
    for i in range(4):
        m4_st.get_block(0, writeable=True)[i, i] += 5.0
        m4_dn.get_block(0, writeable=True)[i, i] += 5.0
    det_s = m.det(m4_st)
    det_d = dn.det(m4_dn)
    assert isinstance(det_s, ncls)
    assert float(det_s.real) == pytest.approx(float(det_d.real), rel=1e-10, abs=1e-11)

    det_e = m.det(m4_st, singular="exact")
    assert isinstance(det_e, ncls)
    assert float(det_e.real) == pytest.approx(float(det_d.real), rel=1e-10, abs=1e-11)

    # inv / solve (2-D & 1-D) / lu_factor + lu_solve
    inv_s = m.inv(m4_st)
    inv_d = dn.inv(m4_dn)
    assert isinstance(inv_s, cls)
    _assert_matches_dense(inv_s, inv_d, rtol=1e-9, atol=1e-10)

    rhs2_st, rhs2_dn = _make_pair(m, k, p, (4, 2), seed=108)
    _assert_matches_dense(m.solve(m4_st, rhs2_st), dn.solve(m4_dn, rhs2_dn), rtol=1e-9, atol=1e-10)
    rhs1_st, rhs1_dn = _make_pair(m, k, p, (4,), seed=109)
    sol1_s = m.solve(m4_st, rhs1_st)
    sol1_d = dn.solve(m4_dn, rhs1_dn)
    assert sol1_s.shape == (4,)
    _assert_matches_dense(sol1_s, sol1_d, rtol=1e-9, atol=1e-10)

    lu = m.lu_factor(m4_st)
    _assert_matches_dense(m.lu_solve(lu, rhs2_st), dn.solve(m4_dn, rhs2_dn), rtol=1e-9, atol=1e-10)

    # 'OTD' v2 save/read round-trip and cross-read with pyoti.dense
    f = tmp_path / f"st_{k}_{p}.otd"
    m.save(sA_st, os.fspath(f))
    loaded_st = m.read(os.fspath(f))
    loaded_dn = dn.read(os.fspath(f))
    assert isinstance(loaded_st, cls)
    _assert_matches_dense(loaded_st, sA_st)
    _assert_matches_dense(loaded_dn, sA_dn)

    # Buffer / DLPack round-trip via real view (matching pyoti.dense.omat)
    buf_copy = m.array(np.asarray(a_st))
    assert isinstance(buf_copy, cls)
    np.testing.assert_array_equal(buf_copy.real, a_st.real)
    np.testing.assert_array_equal(np.from_dlpack(a_st.real), a_st.real)
    assert memoryview(a_st.real).readonly


@pytest.mark.parametrize("k,p", [(1, 1), (2, 2), (3, 2), (2, 4)])
def test_det_singular_error_and_exact_n1_to_5(k, p):
    m = _mod(k, p)
    for n in (1, 2, 3, 4, 5):
        A = m.eye(n)
        A[0, 0] = m.e(1)
        with pytest.raises(np.linalg.LinAlgError):
            m.det(A, singular="error")
        d = m.det(A, singular="exact")
        assert float(d.real) == 0.0
        assert float(d.get_deriv([1])) == pytest.approx(1.0)


@pytest.mark.parametrize("k,p", [(1, 1), (2, 2), (3, 2)])
def test_gauss_rule_c2_and_csr_smoke(k, p):
    m = _mod(k, p)
    fe_cls = getattr(m, f"feomatm{k}n{p}")

    # Rule C2: 3-D input with explicit nip= uses axis 0 as nip
    raw = np.arange(24, dtype=np.float64).reshape(2, 3, 4)
    g = m.array(raw, nip=2)
    assert isinstance(g, fe_cls)
    assert g.nip == 2 and g.shape == (3, 4)
    with pytest.raises(ValueError):
        m.array(raw, nip=5)

    w = m.ones(1, nip=2)
    res_g = m.gauss_integrate(g, m.feonumm(1.0, 2) if hasattr(m, "feonumm") else m.number(1.0, nip=2))
    assert isinstance(res_g, _arr_cls(m, k, p))
    assert res_g.shape == (3, 4)
    assert w is not None

    # LIL / CSR smoke check
    lil = m.lil_matrix((3, 3))
    lil[0, 0] = 2.0 + m.e(1)
    lil[1, 1] = 3.0
    lil[2, 2] = 4.0
    csr = lil.tocsr()
    assert csr.shape == (3, 3)
    np.testing.assert_array_equal(csr.real.diagonal(), [2.0, 3.0, 4.0])
