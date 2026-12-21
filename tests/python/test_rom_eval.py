"""Comprehensive tests for unified rom_eval(bases, deltas, mode='outer', order=None).

Covers pyoti.semisparse, pyoti.dense, pyoti.static, and pyoti.sparse.
"""

from __future__ import annotations

import importlib
import math
import os
import subprocess
import sys

import numpy as np
import pytest
import sympy as sp

ALGORITHMS = ["semisparse", "dense", "sparse"]


def _make_array(mod, alg: str, shape: tuple, bases: list[int], order: int, rng):
    if alg == "sparse":
        ss = importlib.import_module("pyoti.semisparse")
        arr = _make_array(ss, "semisparse", shape, bases, order, rng)
        return arr.to_sparse()
    if alg == "semisparse":
        arr = mod.zeros(shape, bases=tuple(bases), order=order)
        k = len(bases)
    else:
        k = max(bases) if bases else 0
        arr = mod.zeros(shape, nbases=k, order=order)
    for p in range(order + 1):
        n_dirs = math.comb(k + p - 1, p) if p > 0 else 1
        if n_dirs == 0:
            continue
        blk = rng.normal(scale=0.5 / (1.0 + p), size=(n_dirs,) + shape)
        mod._set_order_blocks(arr, p, blk)
    return arr


def _make_scalar(mod, alg: str, bases: list[int], order: int, rng):
    if alg == "sparse":
        return _make_array(mod, alg, (1,), bases, order, rng)[0]
    return _make_array(mod, alg, (), bases, order, rng)[()]


def _extract_coeffs(mod, obj, bases: list[int], order: int) -> dict[tuple[int, ...], float]:
    """Extract coefficients indexed by sorted tuples of global base labels."""
    from itertools import combinations_with_replacement

    out = {(): float(obj.real)}
    for p in range(1, order + 1):
        for comb_b in combinations_with_replacement(sorted(bases), p):
            out[comb_b] = float(obj.get_im(list(comb_b)))
    return out


def _poly_eval_ref(mod, scalar, bases: list[int], order: int, deltas_map: dict):
    """Exact polynomial evaluation using Python arithmetic."""
    from itertools import combinations_with_replacement

    res = float(scalar.real)
    for p in range(1, order + 1):
        for comb_b in combinations_with_replacement(sorted(bases), p):
            c = float(scalar.get_im(list(comb_b)))
            if c == 0.0:
                continue
            prod = 1
            for b in comb_b:
                if b not in deltas_map:
                    prod = 0
                    break
                prod = prod * deltas_map[b]
            if prod != 0:
                res = res + c * prod
    return res


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_legacy_methods_removed(alg):
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(1)
    s = _make_scalar(mod, alg, [1, 2], 2, rng)
    a = _make_array(mod, alg, (3,), [1, 2], 2, rng)
    assert not hasattr(s, "rom_eval_array")
    assert not hasattr(s, "rom_eval_object")
    assert not hasattr(a, "rom_eval_array")
    assert not hasattr(a, "rom_eval_object")


@pytest.mark.parametrize("alg", ALGORITHMS)
@pytest.mark.parametrize("bases,order", [([1, 2, 3], 4), ([1, 2], 6), ([10, 50], 4), ([50, 200], 6)])
def test_sympy_exact_polynomial_oracle(alg, bases, order):
    if alg == "dense" and max(bases) > 10:
        pytest.skip("dense allocates C(max(bases)+order, order) blocks")
    if alg == "sparse" and order >= 5 and max(bases) > 10:
        pytest.skip("sparse precomputed order 5/6 tables stop at Nbasis=10")
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(100 + order + bases[0])
    s = _make_scalar(mod, alg, bases, order, rng)

    syms = [sp.Symbol(f"dx{i}") for i in range(len(bases))]
    sym_expr = sp.expand(_poly_eval_ref(mod, s, bases, order, dict(zip(bases, syms))))

    # Single real point vs SymPy.
    pt = [float(x) for x in rng.uniform(-0.25, 0.25, size=len(bases))]
    got = s.rom_eval(bases, pt)
    assert isinstance(got, float)
    expected = float(sym_expr.subs(dict(zip(syms, pt))))
    np.testing.assert_allclose(got, expected, rtol=1e-12, atol=1e-13)

    # Reversed base order gives identical result.
    got_rev = s.rom_eval(list(reversed(bases)), list(reversed(pt)))
    np.testing.assert_allclose(got_rev, expected, rtol=1e-12, atol=1e-13)

    # SymPy fallback directly inside rom_eval.
    got_sym = sp.expand(s.rom_eval(bases, syms))
    assert sp.simplify(got_sym - sym_expr) == 0


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_scalar_real_nd_and_broadcast(alg):
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(200)
    bases = [2, 7, 15]
    s = _make_scalar(mod, alg, bases, 4, rng)

    # 1-D, 2-D, 3-D identical shapes.
    for shp in [(100,), (6, 7), (2, 3, 4)]:
        ds = [rng.uniform(-0.2, 0.2, size=shp) for _ in bases]
        got = s.rom_eval(bases, ds)
        assert isinstance(got, np.ndarray) and got.shape == shp
        flat = [d.ravel() for d in ds]
        ref = np.array([s.rom_eval(bases, [float(f[t]) for f in flat]) for t in range(got.size)])
        np.testing.assert_allclose(got, ref.reshape(shp), rtol=1e-12, atol=1e-13)

    # Broadcast mixing scalar, (3, 1), and (1, 4) -> (3, 4) + non-contiguous slice.
    d0 = rng.uniform(-0.2, 0.2, size=(6, 1))[::2]  # strided (3, 1)
    d1 = 0.08
    d2 = rng.uniform(-0.2, 0.2, size=(1, 8))[:, ::-2]  # negative stride (1, 4)
    got = s.rom_eval(bases, [d0, d1, d2])
    assert got.shape == (3, 4)
    for r in range(3):
        for c in range(4):
            ref = s.rom_eval(bases, [float(d0[r, 0]), d1, float(d2[0, c])])
            np.testing.assert_allclose(got[r, c], ref, rtol=1e-12, atol=1e-13)

    # 0-D ndarray delta returns float.
    got0 = s.rom_eval(bases, [np.array(0.1), np.array(-0.05), np.array(0.02)])
    assert isinstance(got0, float)


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_array_real_outer_and_elementwise(alg):
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(300)
    bases = [1, 4, 9]
    a = _make_array(mod, alg, (3, 4), bases, 3, rng)

    # Single real point preserves array shape.
    pt = [0.1, -0.05, 0.08]
    r1 = a.rom_eval(bases, pt)
    assert isinstance(r1, np.ndarray) and r1.shape == (3, 4)
    for i in range(3):
        for j in range(4):
            np.testing.assert_allclose(r1[i, j], a[i, j].rom_eval(bases, pt), rtol=1e-12, atol=1e-13)

    # Outer sweep: (5, 2) pts on (3, 4) array -> (5, 2, 3, 4).
    d_out = [rng.uniform(-0.2, 0.2, size=(5, 2)) for _ in bases]
    ro = a.rom_eval(bases, d_out, mode="outer")
    assert isinstance(ro, np.ndarray) and ro.shape == (5, 2, 3, 4)
    for t0 in range(5):
        for t1 in range(2):
            pt_t = [float(d[t0, t1]) for d in d_out]
            np.testing.assert_allclose(ro[t0, t1], a.rom_eval(bases, pt_t), rtol=1e-12, atol=1e-13)

    # Elementwise broadcast: (3, 4) array x (1, 4) deltas -> (3, 4).
    d_el = [rng.uniform(-0.2, 0.2, size=(1, 4)) for _ in bases]
    re_ = a.rom_eval(bases, d_el, mode="elementwise")
    assert isinstance(re_, np.ndarray) and re_.shape == (3, 4)
    for i in range(3):
        for j in range(4):
            pt_j = [float(d[0, j]) for d in d_el]
            np.testing.assert_allclose(re_[i, j], a[i, j].rom_eval(bases, pt_j), rtol=1e-12, atol=1e-13)

    # Transposed view of F-order array and C-order array.
    a_t = a.T
    assert a_t.shape == (4, 3)
    np.testing.assert_allclose(a_t.rom_eval(bases, pt), r1.T, rtol=1e-12, atol=1e-13)
    np.testing.assert_allclose(a_t.rom_eval(bases, d_out, mode="outer"),
                               np.swapaxes(ro, -1, -2), rtol=1e-12, atol=1e-13)

    # AoS array (arrss / arro).
    if alg == "semisparse":
        aos = a.to_aos()
        np.testing.assert_allclose(aos.rom_eval(bases, pt), r1, rtol=1e-12, atol=1e-13)
        np.testing.assert_allclose(aos.rom_eval(bases, d_out, mode="outer"), ro, rtol=1e-12, atol=1e-13)
        np.testing.assert_allclose(aos.rom_eval(bases, d_el, mode="elementwise"), re_, rtol=1e-12, atol=1e-13)
    elif alg == "dense":
        aos = a.to_aos()
        np.testing.assert_allclose(aos.rom_eval(bases, pt), r1, rtol=1e-12, atol=1e-13)
        np.testing.assert_allclose(aos.rom_eval(bases, d_out, mode="outer"), ro, rtol=1e-12, atol=1e-13)
        np.testing.assert_allclose(aos.rom_eval(bases, d_el, mode="elementwise"), re_, rtol=1e-12, atol=1e-13)


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_scalar_and_array_oti_deltas(alg):
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(400)
    bases = [2, 5, 8]
    d_bases = [3, 11]
    s = _make_scalar(mod, alg, bases, 3, rng)
    a = _make_array(mod, alg, (4, 3), bases, 3, rng)

    # Category 5: scalar x 1 OTI point (mixed real + OTI).
    d_bases = [3, 9]
    d0 = _make_scalar(mod, alg, [3], 2, rng)
    d1 = 0.09
    d2 = _make_scalar(mod, alg, [9], 3, rng)
    got_s = s.rom_eval(bases, [d0, d1, d2])
    # Reference polynomial evaluation promoted to output order 3 (d0 alone has order 2).
    if alg == "sparse":
        d0_ref = d0 + mod.number(0.0, order=3)
    else:
        d0_ref = d0 + 0.0 * mod.zeros((), bases=(3,), order=3)[()]
    ref_s = _poly_eval_ref(mod, s, bases, 3, {2: d0_ref, 5: d1, 8: d2})
    assert got_s.order == 3
    for k_b, v in _extract_coeffs(mod, ref_s, d_bases, 3).items():
        got_v = float(got_s.real) if k_b == () else float(got_s.get_im(list(k_b)))
        np.testing.assert_allclose(got_v, v, rtol=1e-12, atol=1e-13)

    # order= override (lower than max delta order).
    got_ord1 = s.rom_eval(bases, [d0, d1, d2], order=1)
    assert got_ord1.order == 1
    np.testing.assert_allclose(float(got_ord1.real), float(ref_s.real), rtol=1e-12, atol=1e-13)
    np.testing.assert_allclose(float(got_ord1.get_im(3)), float(ref_s.get_im(3)), rtol=1e-12, atol=1e-13)

    # order= override (higher than max delta order).
    got_ord5 = s.rom_eval(bases, [d0, d1, d2], order=5)
    assert got_ord5.order == 5

    # Category 6: scalar x array of OTI points.
    d_arr = [
        _make_array(mod, alg, (5,), [3], 2, rng),
        rng.uniform(-0.1, 0.1, size=(5,)),
        _make_array(mod, alg, (5,), [9], 2, rng),
    ]
    got_sa = s.rom_eval(bases, d_arr)
    assert got_sa.shape == (5,)
    for t in range(5):
        ref_t = s.rom_eval(bases, [d_arr[0][t], float(d_arr[1][t]), d_arr[2][t]])
        np.testing.assert_allclose(float(got_sa[t].real), float(ref_t.real), rtol=1e-12, atol=1e-13)
        np.testing.assert_allclose(float(got_sa[t].get_im([3, 9])),
                                   float(ref_t.get_im([3, 9])), rtol=1e-12, atol=1e-13)

    # Category 7: array x 1 OTI point.
    got_a1 = a.rom_eval(bases, [d0, d1, d2])
    assert got_a1.shape == (4, 3)
    for i in range(4):
        for j in range(3):
            ref_ij = a[i, j].rom_eval(bases, [d0, d1, d2])
            np.testing.assert_allclose(float(got_a1[i, j].real), float(ref_ij.real), rtol=1e-12, atol=1e-13)
            np.testing.assert_allclose(float(got_a1[i, j].get_im([3, 9])),
                                       float(ref_ij.get_im([3, 9])), rtol=1e-12, atol=1e-13)

    # Category 8: array x array of OTI points (outer & elementwise).
    d_out = [
        _make_array(mod, alg, (2, 3), [3], 2, rng),
        _make_array(mod, alg, (2, 3), [9], 2, rng),
        0.05,
    ]
    if alg == "sparse":
        with pytest.raises(ValueError):
            a.rom_eval(bases, d_out, mode="outer")
        a_1d = _make_array(mod, alg, (4,), bases, 3, rng)
        d_out_1d = [
            _make_array(mod, alg, (5,), [3], 2, rng),
            _make_array(mod, alg, (5,), [9], 2, rng),
            0.05,
        ]
        got_ao = a_1d.rom_eval(bases, d_out_1d, mode="outer")
        assert got_ao.shape == (5, 4)
        for t0 in range(5):
            ref_t = a_1d[2].rom_eval(bases, [d_out_1d[0][t0], d_out_1d[1][t0], 0.05])
            np.testing.assert_allclose(float(got_ao[t0, 2].real), float(ref_t.real), rtol=1e-12, atol=1e-13)
            np.testing.assert_allclose(float(got_ao[t0, 2].get_im([3, 9])),
                                       float(ref_t.get_im([3, 9])), rtol=1e-12, atol=1e-13)
    else:
        got_ao = a.rom_eval(bases, d_out, mode="outer")
        assert got_ao.shape == (2, 3, 4, 3)
        for t0 in range(2):
            for t1 in range(3):
                ref_t = a[1, 2].rom_eval(bases, [d_out[0][t0, t1], d_out[1][t0, t1], 0.05])
                np.testing.assert_allclose(float(got_ao[t0, t1, 1, 2].real), float(ref_t.real), rtol=1e-12, atol=1e-13)
                np.testing.assert_allclose(float(got_ao[t0, t1, 1, 2].get_im([3, 9])),
                                           float(ref_t.get_im([3, 9])), rtol=1e-12, atol=1e-13)

    d_el = [
        _make_array(mod, alg, (1, 3), [3], 2, rng),
        _make_array(mod, alg, (4, 1), [9], 2, rng),
        -0.03,
    ]
    got_ae = a.rom_eval(bases, d_el, mode="elementwise")
    assert got_ae.shape == (4, 3)
    for i in range(4):
        for j in range(3):
            ref_ij = a[i, j].rom_eval(bases, [d_el[0][0, j], d_el[1][i, 0], -0.03])
            np.testing.assert_allclose(float(got_ae[i, j].real), float(ref_ij.real), rtol=1e-12, atol=1e-13)
            np.testing.assert_allclose(float(got_ae[i, j].get_im([3, 9])),
                                       float(ref_ij.get_im([3, 9])), rtol=1e-12, atol=1e-13)


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_pruning_empty_and_edge_cases(alg):
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(500)

    # Pruned subset: k_F=10, p=4 evaluated on 2 non-leading bases [7, 2].
    bases10 = list(range(1, 11))
    s10 = _make_scalar(mod, alg, bases10, 4, rng)
    sub = [7, 2]
    pt2 = [0.13, -0.09]
    ref = s10.rom_eval(bases10, [pt2[1] if b == 2 else pt2[0] if b == 7 else 0.0 for b in bases10])
    np.testing.assert_allclose(s10.rom_eval(sub, pt2), ref, rtol=1e-12, atol=1e-13)

    # Omitted / disjoint bases -> k_eff == 0 -> real part directly.
    assert s10.rom_eval([99, 100], [0.5, -0.5]) == float(s10.real)
    assert s10.rom_eval([], []) == float(s10.real)
    np.testing.assert_array_equal(s10.rom_eval([99], [np.array([1.0, 2.0, 3.0])]),
                                  np.full((3,), float(s10.real)))

    # bases=None scalar broadcast.
    np.testing.assert_allclose(s10.rom_eval(None, 0.05), s10.rom_eval(bases10, [0.05] * 10),
                               rtol=1e-12, atol=1e-13)

    # Empty array & empty points.
    a0 = _make_array(mod, alg, (0, 3), [1, 2], 2, rng)
    r_e1 = a0.rom_eval([1, 2], [0.1, 0.2])
    assert r_e1.shape == (0, 3)
    r_e2 = a0.rom_eval([1, 2], [np.zeros((4,)), np.zeros((4,))], mode="outer")
    assert r_e2.shape == (4, 0, 3)

    a23 = _make_array(mod, alg, (2, 3), [1, 2], 2, rng)
    r_e3 = a23.rom_eval([1, 2], [np.zeros((0,)), np.zeros((0,))], mode="outer")
    assert r_e3.shape == (0, 2, 3)

    # act_order == 0.
    if alg == "sparse":
        s0 = mod.number(3.25, order=3)
    elif alg == "semisparse":
        s0 = mod.zeros((), bases=(1, 2), order=3)[()] + 3.25
    else:
        s0 = mod.zeros((), nbases=2, order=3)[()] + 3.25
    assert s0.rom_eval([1, 2], [0.5, -0.5]) == 3.25


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_errors(alg):
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(600)
    s = _make_scalar(mod, alg, [1, 2, 3], 3, rng)
    a = _make_array(mod, alg, (2, 3), [1, 2, 3], 2, rng)

    with pytest.raises(ValueError):
        s.rom_eval([1, 2], [0.1])
    with pytest.raises(ValueError):
        s.rom_eval([0], [0.1])
    with pytest.raises(ValueError):
        s.rom_eval([70000], [0.1])
    with pytest.raises(ValueError):
        s.rom_eval([1, 1], [0.1, 0.2])
    with pytest.raises(ValueError):
        s.rom_eval([1], [0.1], mode="bad")
    with pytest.raises(ValueError):
        s.rom_eval([1], [0.1], order=-1)
    with pytest.raises(ValueError):
        s.rom_eval([1], [0.1], order=9999)
    with pytest.raises(TypeError):
        s.rom_eval([1], [0.1], order=1.5)
    with pytest.raises(ValueError):
        s.rom_eval([1, 2], [np.zeros(3), np.zeros(4)])
    with pytest.raises(ValueError):
        a.rom_eval([1, 2], [np.zeros(5), np.zeros(5)], mode="elementwise")


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_foreign_object_array_fallback(alg):
    mod = importlib.import_module(f"pyoti.{alg}")
    rng = np.random.default_rng(700)
    a = _make_array(mod, alg, (2,), [1, 2], 2, rng)
    x, y = sp.symbols("x y")
    got = a.rom_eval([1, 2], [x, y])
    assert got.shape == (2,)
    for i in range(2):
        ref = sp.expand(_poly_eval_ref(mod, a[i], [1, 2], 2, {1: x, 2: y}))
        assert sp.simplify(sp.expand(got[i]) - ref) == 0


@pytest.mark.parametrize("alg", ALGORITHMS)
def test_thread_determinism(alg, tmp_path):
    out_files = [tmp_path / "t1.npz", tmp_path / "t4.npz"]
    outs = []
    for nt, out_p in zip(("1", "4"), out_files):
        script = f"""
import importlib, math, numpy as np
mod = importlib.import_module("pyoti.{alg}")
rng = np.random.default_rng(999)
def mk(shape, bases, order):
    if "{alg}" == "sparse":
        ss = importlib.import_module("pyoti.semisparse")
        arr = ss.zeros(shape, bases=tuple(bases), order=order)
        k = len(bases)
        for p in range(order + 1):
            nd = math.comb(k + p - 1, p) if p > 0 else 1
            ss._set_order_blocks(arr, p, rng.normal(scale=0.3 / (1.0 + p), size=(nd,) + shape))
        return arr.to_sparse()
    if "{alg}" == "semisparse":
        arr = mod.zeros(shape, bases=tuple(bases), order=order)
        k = len(bases)
    else:
        k = max(bases)
        arr = mod.zeros(shape, nbases=k, order=order)
    for p in range(order + 1):
        nd = math.comb(k + p - 1, p) if p > 0 else 1
        mod._set_order_blocks(arr, p, rng.normal(scale=0.3 / (1.0 + p), size=(nd,) + shape))
    return arr

s = mk((1,), [1, 2, 3], 4)[0] if "{alg}" == "sparse" else mk((), [1, 2, 3], 4)[()]
d_real = [rng.uniform(-0.2, 0.2, size=(5000,)) for _ in range(3)]
r1 = s.rom_eval([1, 2, 3], d_real)
a = mk((40,), [1, 2, 3], 3)
d_oti = [mk((120,), [1, 2], 2) for _ in range(3)]
r2 = a.rom_eval([1, 2, 3], d_oti, mode="outer")
r3 = a.rom_eval([1, 2, 3], [d[:40] for d in d_real], mode="elementwise")
np.savez({str(out_p)!r}, r1=r1, r2_re=r2.real, r3=r3)
"""
        env = os.environ.copy()
        env["OMP_NUM_THREADS"] = nt
        env["OPENBLAS_NUM_THREADS"] = "1"
        env["VECLIB_MAXIMUM_THREADS"] = "1"
        env["MKL_NUM_THREADS"] = "1"
        subprocess.run([sys.executable, "-c", script], env=env, capture_output=True, check=True)
        z = np.load(out_p)
        outs.append((z["r1"], z["r2_re"], z["r3"]))
    np.testing.assert_array_equal(outs[0][0], outs[1][0])
    np.testing.assert_array_equal(outs[0][1], outs[1][1])
    np.testing.assert_array_equal(outs[0][2], outs[1][2])


@pytest.mark.parametrize("mod_name,k,p", [("onumm2n3", 2, 3), ("onumm3n4", 3, 4)])
def test_static_omat_rom_eval(mod_name, k, p):
    """Static omatmXnY subclasses inherit unified omat.rom_eval cleanly."""
    import pyoti.dense as dn

    smod = importlib.import_module(f"pyoti.static.{mod_name}")
    rng = np.random.default_rng(1200 + 10 * k + p)
    bases = list(range(1, k + 1))

    a_st = smod.zeros((3, 4))
    a_dn = dn.zeros((3, 4), nbases=k, order=p)
    for ord_i in range(p + 1):
        nd = math.comb(k + ord_i - 1, ord_i) if ord_i > 0 else 1
        blk = rng.normal(scale=0.3 / (1.0 + ord_i), size=(nd, 3, 4))
        dn._set_order_blocks(a_st, ord_i, blk)
        dn._set_order_blocks(a_dn, ord_i, blk)

    assert not hasattr(a_st, "rom_eval_array")
    assert not hasattr(a_st, "rom_eval_object")

    pt = [float(x) for x in rng.uniform(-0.2, 0.2, size=k)]
    np.testing.assert_allclose(a_st.rom_eval(bases, pt), a_dn.rom_eval(bases, pt),
                               rtol=1e-12, atol=1e-13)

    d_out = [rng.uniform(-0.2, 0.2, size=(5,)) for _ in bases]
    np.testing.assert_allclose(a_st.rom_eval(bases, d_out, mode="outer"),
                               a_dn.rom_eval(bases, d_out, mode="outer"),
                               rtol=1e-12, atol=1e-13)

    d_el = [rng.uniform(-0.2, 0.2, size=(1, 4)) for _ in bases]
    np.testing.assert_allclose(a_st.rom_eval(bases, d_el, mode="elementwise"),
                               a_dn.rom_eval(bases, d_el, mode="elementwise"),
                               rtol=1e-12, atol=1e-13)

    # OTI perturbations (1pt, outer, elementwise).
    d_oti_1 = [dn.e(1, order=2) * 0.1 + 0.05 for _ in bases]
    r_st = a_st.rom_eval(bases, d_oti_1)
    r_dn = a_dn.rom_eval(bases, d_oti_1)
    assert r_st.shape == (3, 4)
    np.testing.assert_allclose(r_st.real, r_dn.real, rtol=1e-12, atol=1e-13)
    np.testing.assert_allclose(r_st.get_im(1), r_dn.get_im(1), rtol=1e-12, atol=1e-13)

    d_oti_out = [dn.zeros((4,), nbases=1, order=2) + 0.03 + 0.07 * dn.e(1, order=2) for _ in bases]
    ro_st = a_st.rom_eval(bases, d_oti_out, mode="outer")
    ro_dn = a_dn.rom_eval(bases, d_oti_out, mode="outer")
    assert ro_st.shape == (4, 3, 4)
    np.testing.assert_allclose(ro_st.real, ro_dn.real, rtol=1e-12, atol=1e-13)

    d_oti_el = [dn.zeros((3, 1), nbases=1, order=2) + 0.02 + 0.05 * dn.e(1, order=2) for _ in bases]
    re_st = a_st.rom_eval(bases, d_oti_el, mode="elementwise")
    re_dn = a_dn.rom_eval(bases, d_oti_el, mode="elementwise")
    assert re_st.shape == (3, 4)
    np.testing.assert_allclose(re_st.real, re_dn.real, rtol=1e-12, atol=1e-13)
