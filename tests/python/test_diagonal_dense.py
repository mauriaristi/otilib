"""Tests for pyoti.diagonal.dense (dotinum, domat, arrdo, I/O, Gauss, CSR, FEM)."""

import importlib.util
import math
import os
import struct
import sys
import tempfile

import numpy as np
import pytest

import pyoti.diagonal as dg_pkg
import pyoti.diagonal.dense as dd
import pyoti.diagonal.semisparse as ds
import pyoti.full.dense as fd
import pyoti.full.semisparse as fss
import pyoti.full.sparse as fsp
import pyoti.residual as residual


def _load_fem_twc():
    path = os.path.join(
        os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__)))),
        "examples",
        "python",
        "fem_twc.py",
    )
    spec = importlib.util.spec_from_file_location("fem_twc", path)
    mod = importlib.util.module_from_spec(spec)
    sys.modules["fem_twc"] = mod
    spec.loader.exec_module(mod)
    return mod


def _assert_scalar_close(a, b, max_b, order, rel=1e-11, abs_=1e-11):
    assert a.real == pytest.approx(b.real, rel=rel, abs=abs_)
    for base in range(1, max_b + 1):
        for p in range(1, order + 1):
            assert a.get_im([[base, p]]) == pytest.approx(
                b.get_im([[base, p]]), rel=rel, abs=abs_
            ), (base, p)


def _assert_array_close(a, b, max_b, order, rel=1e-11, abs_=1e-11):
    assert a.shape == b.shape
    np.testing.assert_allclose(np.asarray(a.real), np.asarray(b.real), rtol=rel, atol=abs_)
    for base in range(1, max_b + 1):
        for p in range(1, order + 1):
            np.testing.assert_allclose(
                np.asarray(a.get_im([[base, p]])),
                np.asarray(b.get_im([[base, p]])),
                rtol=rel,
                atol=abs_,
            )


def test_submodule_exposure():
    assert dg_pkg.dense is dd
    assert dg_pkg.semisparse is ds
    assert not hasattr(dg_pkg, "dssotinum")
    assert not hasattr(dg_pkg, "dotinum")


def test_scalar_lifecycle_and_active_bases():
    e3 = dd.e(3, order=4)
    assert isinstance(e3, dd.dotinum)
    assert e3.active_bases == (1, 2, 3)
    assert e3.order == 4
    assert e3.get_im(3) == 1.0
    assert e3.get_im(1) == 0.0
    assert e3.get_im(2) == 0.0

    e22 = dd.e([[2, 2]], order=3)
    assert e22.active_bases == (1, 2)
    assert e22.get_im([[2, 2]]) == 1.0
    assert e22.get_deriv([[2, 2]]) == pytest.approx(2.0)

    with pytest.raises(ValueError, match="mixed"):
        dd.e([1, 2], order=2)

    x = 2.0 + 3.0 * dd.e(1, order=3) + 5.0 * dd.e([[2, 2]], order=3) + 7.0 * dd.e([[4, 3]], order=3)
    assert x.active_bases == (1, 2, 3, 4)

    tr = x.truncate([[2, 2]])
    assert tr.get_im(1) == 3.0
    assert tr.get_im([[2, 2]]) == 0.0
    assert tr.get_im([[4, 3]]) == 7.0

    to = x.truncate_order(2)
    assert to.order == 3
    assert to.get_im(1) == 3.0
    assert to.get_im([[2, 2]]) == 0.0
    assert to.get_im([[4, 3]]) == 0.0

    y = dd.zero(order=3)
    y.set_im(2.0, 2)
    y.set_im(3.0, 5)
    y.set_im(0.0, 5)
    assert y.active_bases == (1, 2, 3, 4, 5)
    assert y.compact().active_bases == (1, 2)


def test_scalar_arithmetic_and_elementary():
    e1 = dd.e(1, order=3)
    e4 = dd.e(4, order=3)
    s1 = ds.e(1, order=3)
    s4 = ds.e(4, order=3)

    assert (e1 * e4).get_im([1, 4]) == 0.0
    assert (e1 * e4).real == 0.0

    xd = 1.2 + 0.3 * e1 - 0.2 * e4
    yd = 0.5 + 0.1 * e1 + 0.05 * e4
    xs = 1.2 + 0.3 * s1 - 0.2 * s4
    ys = 0.5 + 0.1 * s1 + 0.05 * s4

    for rd, rs in [
        (xd + yd, xs + ys),
        (xd - yd, xs - ys),
        (xd * yd, xs * ys),
        (xd / yd, xs / ys),
        (-xd, -xs),
        (abs(-xd), abs(-xs)),
        (xd + 2.5, xs + 2.5),
        (2.5 - xd, 2.5 - xs),
        (3.0 * xd, 3.0 * xs),
        (xd / 4.0, xs / 4.0),
        (5.0 / xd, 5.0 / xs),
        (xd ** 2.5, xs ** 2.5),
        (xd ** (1.5 + 0.25 * e1), xs ** (1.5 + 0.25 * s1)),
    ]:
        _assert_scalar_close(rd, rs, 4, 3)

    for fn in (
        "exp", "log", "log10", "sqrt", "cbrt",
        "sin", "cos", "tan", "sinh", "cosh", "tanh",
        "asinh", "acosh", "atan", "erf",
    ):
        _assert_scalar_close(getattr(dd, fn)(xd), getattr(ds, fn)(xs), 4, 3)

    for fn in ("asin", "acos", "atanh"):
        _assert_scalar_close(getattr(dd, fn)(yd), getattr(ds, fn)(ys), 4, 3)

    assert dd.logb(xd, 2.0).real == pytest.approx(math.log(1.2) / math.log(2.0))
    _assert_scalar_close(dd.logb(xd, 2.0), ds.logb(xs, 2.0), 4, 3)


def test_soa_creators_views_and_buffer_guard():
    z = dd.zeros((2, 3), nbases=4, order=2)
    assert isinstance(z, dd.domat)
    assert z.shape == (2, 3)
    assert z.active_bases == (1, 2, 3, 4)
    assert z.order == 2

    zb = dd.zeros((2, 2), bases=[2, 5], order=2)
    assert zb.active_bases == (1, 2, 3, 4, 5)

    a = dd.array([[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]])
    v = a[:, 1:]
    assert v.shape == (2, 2)
    np.testing.assert_array_equal(np.asarray(v.real), [[2.0, 3.0], [5.0, 6.0]])
    del v

    rv = a.real
    assert not rv.flags.writeable
    with pytest.raises(BufferError):
        a.set(a + dd.e(1, order=2))
    del rv

    a.set(a + dd.e(1, order=2))
    assert a.active_bases == (1,)


def test_tier1_tier2_residual_and_eigsh():
    n = 4
    e1, e2, e3 = dd.e(1, order=2), dd.e(2, order=2), dd.e(3, order=2)
    s1, s2, s3 = ds.e(1, order=2), ds.e(2, order=2), ds.e(3, order=2)

    base_k = np.array([
        [6.0, 0.5, 0.1, 0.0],
        [0.5, 9.0, 0.4, 0.2],
        [0.1, 0.4, 13.0, 0.3],
        [0.0, 0.2, 0.3, 18.0],
    ])
    base_m = np.diag([2.0, 2.5, 3.0, 3.5]) + 0.1 * np.ones((n, n))

    Kd = dd.array(base_k) * (1.0 + 0.15 * e1) + dd.eye(n, order=2) * (0.2 * e2 - 0.1 * e3)
    Md = dd.array(base_m) * (1.0 + 0.08 * e2)
    bd = dd.array([1.0, -0.5, 2.0, 0.7]) + dd.array([0.1, 0.2, -0.1, 0.05]) * e3

    Ks = ds.array(base_k) * (1.0 + 0.15 * s1) + ds.eye(n, order=2) * (0.2 * s2 - 0.1 * s3)
    Ms = ds.array(base_m) * (1.0 + 0.08 * s2)
    bs = ds.array([1.0, -0.5, 2.0, 0.7]) + ds.array([0.1, 0.2, -0.1, 0.05]) * s3

    # Tier 1
    xd = dd.solve(Kd, bd)
    xs = ds.solve(Ks, bs)
    _assert_array_close(xd, xs, 3, 2)

    lu = dd.lu_factor(Kd)
    _assert_array_close(dd.lu_solve(lu, bd), xs, 3, 2)
    _assert_array_close(dd.inv(Kd), ds.inv(Ks), 3, 2)
    _assert_scalar_close(dd.det(Kd), ds.det(Ks), 3, 2)

    # Tier 2
    wd, Vd = dd.eigh(Kd)
    ws, Vs = ds.eigh(Ks)
    _assert_array_close(wd, ws, 3, 2)
    _assert_array_close(Kd @ Vd, Vd * wd[None, :], 3, 2, rel=1e-10, abs_=1e-10)

    gwd, gVd = dd.geigh(Kd, Md)
    gws, _ = ds.geigh(Ks, Ms)
    _assert_array_close(gwd, gws, 3, 2)

    Qd, Rd = dd.qr(Kd)
    _assert_array_close(Qd @ Rd, Kd, 3, 2, rel=1e-10, abs_=1e-10)

    lx = dd.lstsq(Kd, bd)
    _assert_array_close(lx, xs, 3, 2, rel=1e-10, abs_=1e-10)

    Ud, sd, Vtd = dd.svd(Kd)
    _assert_array_close(Ud @ (Vtd * sd[:, None]), Kd, 3, 2, rel=1e-10, abs_=1e-10)

    # residual_solve (inferred algebra = diagonal.dense)
    def res_fn(u):
        return Kd @ u - bd

    u_res = residual.residual_solve(res_fn, np.linalg.solve(base_k, np.asarray(bd.real)), base_k, algebra=dd)
    assert isinstance(u_res, dd.domat)
    _assert_array_close(u_res, xd, 3, 2)

    # sparse CSR + eigsh
    K_lil = dd.lil_matrix((n, n))
    M_lil = dd.lil_matrix((n, n))
    for i in range(n):
        for j in range(n):
            K_lil[i, j] = Kd[i, j]
            M_lil[i, j] = Md[i, j]
    K_csr = K_lil.tocsr()
    M_csr = M_lil.tocsr()
    assert isinstance(K_csr, dd.csr_matrix)
    ew, eV = residual.eigsh(K_csr, M=M_csr, k=2, which="SM")
    assert isinstance(ew, dd.domat)
    _assert_array_close(ew, gwd[:2], 3, 2, rel=1e-10, abs_=1e-10)


def test_rom_eval_and_conversions_and_aos():
    e1, e3 = dd.e(1, order=3), dd.e(3, order=3)
    f = dd.exp(0.5 + 0.4 * e1 - 0.3 * e3)
    fs = ds.exp(0.5 + 0.4 * ds.e(1, order=3) - 0.3 * ds.e(3, order=3))

    pts = [np.array([0.1, 0.25, -0.1]), np.array([-0.2, 0.15, 0.3])]
    np.testing.assert_allclose(
        f.rom_eval((1, 3), pts),
        fs.rom_eval((1, 3), pts),
        rtol=1e-12,
        atol=1e-12,
    )

    d1 = 0.1 + 0.05 * dd.e(1, order=3)
    d2 = -0.2 + 0.04 * dd.e(2, order=3)
    ev = f.rom_eval((1, 3), [d1, d2])
    assert isinstance(ev, dd.dotinum)

    # Scalar conversions across all 5 algebras.
    for conv_fn, back_fn in [
        (lambda x: x.to_diagonal_semisparse(), dd.dotinum.from_diagonal_semisparse),
        (lambda x: x.to_dense(), dd.dotinum.from_dense),
        (lambda x: x.to_semisparse(), dd.dotinum.from_semisparse),
        (lambda x: x.to_sparse(), dd.dotinum.from_sparse),
    ]:
        other = conv_fn(f)
        back = back_fn(other)
        _assert_scalar_close(back, f, 3, 3)

    # SoA conversions across all 5 algebras.
    A = dd.array([[1.0, 2.0], [3.0, 4.0]]) + dd.array([[0.2, -0.1], [0.3, 0.5]]) * e3
    for conv_fn, back_fn in [
        (lambda x: x.to_diagonal_semisparse(), dd.domat.from_diagonal_semisparse),
        (lambda x: x.to_dense(), dd.domat.from_dense),
        (lambda x: x.to_semisparse(), dd.domat.from_semisparse),
        (lambda x: x.to_sparse(), dd.domat.from_sparse),
    ]:
        other = conv_fn(A)
        back = back_fn(other)
        _assert_array_close(back, A, 3, 3)

    # AoS roundtrip and ops.
    ao = A.to_aos()
    assert isinstance(ao, dd.arrdo)
    _assert_array_close(ao.to_soa(), A, 3, 3)
    assert isinstance(dd.det(ao), dd.dotinum)
    _assert_scalar_close(dd.det(ao), dd.det(A), 3, 3)


def test_io_otg_sub_dense_and_gauss():
    e1, e4 = dd.e(1, order=2), dd.e(4, order=2)
    sc = 1.5 + 2.0 * e1 - 0.5 * e4
    mat = dd.array([[1.0, 2.0], [3.0, 4.0]]) + 0.3 * e4
    ao = mat.to_aos()

    with tempfile.TemporaryDirectory() as tmp:
        p_sc = os.path.join(tmp, "scalar.otg")
        p_mat = os.path.join(tmp, "soa.otg")
        p_ao = os.path.join(tmp, "aos.otg")
        dd.save(sc, p_sc)
        dd.save(mat, p_mat)
        dd.save(ao, p_ao)

        # Verify 'OTG' v1 header: subtype == 2 (DGIO_SUB_DENSE), label_bytes == 0.
        for path in (p_sc, p_mat):
            with open(path, "rb") as fh:
                hdr = fh.read(10)
            assert hdr[:4] == b"\x93OTG"
            ver, _typ, _end, subtype, lbl_bytes = struct.unpack("<HBBBB", hdr[4:10])
            assert ver == 1
            assert subtype == 2
            assert lbl_bytes == 0

        sc_r = dd.read(p_sc)
        mat_r = dd.read(p_mat)
        ao_r = dd.read(p_ao)
        assert isinstance(sc_r, dd.dotinum)
        assert isinstance(mat_r, dd.domat)
        assert isinstance(ao_r, dd.arrdo)
        _assert_scalar_close(sc_r, sc, 4, 2, rel=0.0, abs_=0.0)
        _assert_array_close(mat_r, mat, 4, 2, rel=0.0, abs_=0.0)
        _assert_array_close(ao_r.to_soa(), mat, 4, 2, rel=0.0, abs_=0.0)

    # Gauss types.
    J = dd.zeros((2, 2), nbases=3, order=2, nip=4)
    assert isinstance(J, dd.domatfe)
    assert J.active_bases == (1, 2, 3)
    w = dd.number(0.25, order=2, nip=4)
    for ip in range(4):
        J.set_ip(ip, dd.array([[2.0 + 0.1 * ip, 0.2], [0.0, 3.0 + 0.2 * ip]]) + 0.05 * e1)
    detJ = dd.det(J)
    integ = dd.gauss_integrate(detJ, w)
    assert isinstance(integ, dd.dotinum)
    assert integ.real > 5.0


@pytest.mark.parametrize("perturb", [False, True])
def test_fem_twc_matches_semisparse_and_dense(perturb):
    fem_twc = _load_fem_twc()
    res_dd = fem_twc.run(dd, (4, 4), 2, perturb_geometry=perturb)
    res_ds = fem_twc.run(ds, (4, 4), 2, perturb_geometry=perturb)
    res_fd = fem_twc.run(fd, (4, 4), 2, perturb_geometry=perturb)

    for r_dd, r_ds, r_fd in zip(res_dd["lame_errors"], res_ds["lame_errors"], res_fd["lame_errors"]):
        assert r_dd["label"] == r_ds["label"] == r_fd["label"]
        assert r_dd["max_abs"] == pytest.approx(r_ds["max_abs"], rel=1e-11, abs=1e-11)
        # Mixed cross-derivatives are identically zero in diagonal algebras.
        parts = r_dd["label"].split("_")
        if len(parts) == 1 or parts[0] == parts[1]:
            assert r_dd["max_abs"] == pytest.approx(r_fd["max_abs"], rel=1e-11, abs=1e-11)
        else:
            assert r_dd["max_abs"] == 0.0
