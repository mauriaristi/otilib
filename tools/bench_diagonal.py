#!/usr/bin/env python3
"""
Benchmark pyoti.diagonal.{dense,semisparse} against pyoti.full.{dense,semisparse}
(and pyoti.full.sparse where applicable).

Covers:
  - plain_scalar: plain (k, m) scalar sweeps (mul, div, exp, sin, sqrt, pow)
  - plain_soa:    plain (k, m) SoA elementwise (N=1024) + sparse/disjoint bases
  - plain_linalg: plain (k, m) matmul, solve, inv, det, eigh, qr
  - plain_rom:    plain (k, m) unified rom_eval (1pt real, SoA outer, scalar OTI)
  - convert:      full <-> diagonal scalar & SoA conversions
  - fem:          end-to-end examples/python/fem_twc.py in isolated subprocesses
  - equiv_pure:   exact same k*m pure univariate derivatives (1x diag vs kx full(1, m) vs 1x full(k, m))
  - equiv_count:  matched total derivative count (k_d * m ~= C(k_f + m, m) - 1)
  - mt:           multi-thread OpenMP scaling spot-check (1, 4, 8 threads)

Examples
--------
python tools/bench_diagonal.py --quick
python tools/bench_diagonal.py \\
    --json reports/2026-12-21-diagonal-benchmarks/results.json \\
    --report reports/2026-12-21-diagonal-benchmarks/report.md
"""

from __future__ import annotations

import argparse
import importlib
import json
import math
import os
import platform
import resource
import statistics
import subprocess
import sys
import time
from pathlib import Path
from typing import Any, Callable


REPO_ROOT = Path(__file__).resolve().parent.parent
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))
EXAMPLES_PY = REPO_ROOT / "examples" / "python"
if str(EXAMPLES_PY) not in sys.path:
    sys.path.insert(0, str(EXAMPLES_PY))

import numpy as np


ALL_SUITES = (
    "plain_scalar",
    "plain_soa",
    "plain_linalg",
    "plain_rom",
    "convert",
    "fem",
    "equiv_pure",
    "equiv_count",
    "mt",
)

ALGEBRAS = ("full.dense", "full.semisparse", "diagonal.dense", "diagonal.semisparse")
DIAG_ALGEBRAS = ("diagonal.dense", "diagonal.semisparse")
FULL_ALGEBRAS = ("full.dense", "full.semisparse")

SHORT = {
    "full.dense": "fd",
    "full.semisparse": "fss",
    "diagonal.dense": "dd",
    "diagonal.semisparse": "dss",
    "full.sparse": "fsp",
}

MAX_FULL_SCALAR_BLOCKS = 20_000
MAX_FULL_SOA_DOUBLES = 5_000_000
MAX_FULL_LINALG_BLOCKS = 20_000


# ---------------------------------------------------------------------------
# Helpers
# ---------------------------------------------------------------------------

def _is_diag(alg: str) -> bool:
    return alg.startswith("diagonal.")


def _nblocks(is_diag: bool, k: int, m: int) -> int:
    return (1 + k * m) if is_diag else math.comb(k + m, m)


def _nderivs(is_diag: bool, k: int, m: int) -> int:
    return _nblocks(is_diag, k, m) - 1


def _rss_mib() -> float:
    ru = resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    if sys.platform == "darwin":
        return ru / (1024.0 * 1024.0)
    return ru / 1024.0


def _import_alg(alg: str):
    return importlib.import_module(f"pyoti.{alg}")


def _host_info() -> dict[str, Any]:
    return {
        "python": sys.version.split()[0],
        "numpy": np.__version__,
        "platform": platform.platform(),
        "machine": platform.machine(),
        "cpu_count": os.cpu_count(),
        "omp_num_threads": os.environ.get("OMP_NUM_THREADS", "default"),
        "openblas_num_threads": os.environ.get("OPENBLAS_NUM_THREADS", "default"),
        "timestamp": time.strftime("%Y-%m-%d %H:%M:%S"),
    }


def _skip_full(k: int, m: int, size: int = 1, kind: str = "soa") -> dict[str, Any] | None:
    nb = math.comb(k + m, m)
    if kind == "scalar" and nb > MAX_FULL_SCALAR_BLOCKS:
        return {"skipped": "combinatorial", "nblocks": nb}
    if kind == "linalg" and nb > MAX_FULL_LINALG_BLOCKS:
        return {"skipped": "combinatorial", "nblocks": nb}
    if kind == "soa" and nb * size > MAX_FULL_SOA_DOUBLES:
        return {"skipped": "combinatorial", "nblocks": nb, "doubles": nb * size}
    return None


def _bench_op(
    fn: Callable[[], Any],
    *,
    warmup: int = 3,
    repeats: int = 5,
    target_batch_s: float = 0.02,
    max_inner: int = 10_000,
    quick: bool = False,
) -> dict[str, Any]:
    if quick:
        warmup = min(warmup, 2)
        repeats = min(repeats, 3)
        target_batch_s = 0.005
        max_inner = 2_000

    for _ in range(warmup):
        fn()

    t0 = time.perf_counter()
    fn()
    t1 = max(time.perf_counter() - t0, 1e-9)
    n_iter = max(1, min(max_inner, int(target_batch_s / t1)))

    times_us = []
    for _ in range(repeats):
        s = time.perf_counter()
        for _ in range(n_iter):
            fn()
        dt = time.perf_counter() - s
        times_us.append((dt / n_iter) * 1e6)

    return {
        "median_us": statistics.median(times_us),
        "min_us": min(times_us),
        "max_us": max(times_us),
        "n_iter": n_iter,
    }


def _check_finite(val: Any) -> None:
    if hasattr(val, "real"):
        r = np.asarray(val.real, dtype=np.float64)
        if not np.all(np.isfinite(r)):
            raise RuntimeError(f"Non-finite real result detected (min={np.nanmin(r)}, max={np.nanmax(r)})")


def _make_soa(
    mod,
    is_diag: bool,
    shape: tuple[int, ...],
    bases: list[int] | tuple[int, ...],
    order: int,
    rng: np.random.Generator,
    *,
    act_order: int | None = None,
    shift: float = 2.0,
    scale: float = 0.05,
    symmetric: bool = False,
    spd_diag: bool = False,
):
    bases_t = tuple(bases)
    arr = mod.zeros(shape, bases=bases_t, order=order)
    a_ord = order if act_order is None else min(act_order, order)
    is_dense = hasattr(mod, "dotinum") or hasattr(mod, "otinum")
    k_eff = max(bases_t) if (is_dense and bases_t) else len(bases_t)

    if spd_diag and len(shape) == 2 and shape[0] == shape[1]:
        n = shape[0]
        q, _ = np.linalg.qr(rng.normal(size=(n, n)))
        d = np.linspace(1.0, float(n), n)
        real_blk = (q * d) @ q.T
        real_blk = 0.5 * (real_blk + real_blk.T)
        mod._set_order_blocks(arr, 0, real_blk[None, ...])
    else:
        real_blk = shift + 0.3 * rng.uniform(-1.0, 1.0, size=(1,) + shape)
        if symmetric and len(shape) >= 2 and shape[-1] == shape[-2]:
            real_blk = 0.5 * (real_blk + np.swapaxes(real_blk, -1, -2))
        mod._set_order_blocks(arr, 0, real_blk)

    for p in range(1, a_ord + 1):
        np_dirs = k_eff if is_diag else math.comb(k_eff + p - 1, p)
        blk = (scale / (1.0 + p)) * rng.normal(size=(np_dirs,) + shape)
        if is_dense and is_diag and k_eff != len(bases_t):
            keep = np.zeros(k_eff, dtype=bool)
            for b in bases_t:
                keep[b - 1] = True
            blk[~keep] = 0.0
        if symmetric and len(shape) >= 2 and shape[-1] == shape[-2]:
            blk = 0.5 * (blk + np.swapaxes(blk, -1, -2))
        mod._set_order_blocks(arr, p, blk)
    return arr


def _make_scalar(
    mod,
    is_diag: bool,
    bases: list[int] | tuple[int, ...],
    order: int,
    rng: np.random.Generator,
    *,
    act_order: int | None = None,
    shift: float = 2.0,
    scale: float = 0.05,
):
    arr = _make_soa(
        mod, is_diag, (1,), bases, order, rng,
        act_order=act_order, shift=shift, scale=scale,
    )
    return arr[0]


def _make_oti_deltas(
    mod,
    is_diag: bool,
    nb: int,
    shape: tuple[int, ...],
    d_bases: list[int],
    d_order: int,
    rng: np.random.Generator,
):
    if shape == ():
        return [_make_scalar(mod, is_diag, d_bases, d_order, rng, shift=0.1, scale=0.05) for _ in range(nb)]
    return [_make_soa(mod, is_diag, shape, d_bases, d_order, rng, shift=0.1, scale=0.05) for _ in range(nb)]


def _env_threads(threads: int) -> dict[str, str]:
    env = os.environ.copy()
    env["OMP_NUM_THREADS"] = str(threads)
    env["OPENBLAS_NUM_THREADS"] = "1"
    env["VECLIB_MAXIMUM_THREADS"] = "1"
    env["MKL_NUM_THREADS"] = "1"
    return env


def _run_worker(args: list[str], threads: int) -> dict[str, Any]:
    cmd = [sys.executable, str(Path(__file__).resolve()), "--worker"] + args
    proc = subprocess.run(
        cmd,
        env=_env_threads(threads),
        capture_output=True,
        text=True,
        cwd=str(REPO_ROOT),
    )
    if proc.returncode != 0:
        raise RuntimeError(
            f"Worker failed ({' '.join(args)}):\nSTDOUT:\n{proc.stdout}\nSTDERR:\n{proc.stderr}"
        )
    # Last non-empty line is JSON payload.
    lines = [ln for ln in proc.stdout.splitlines() if ln.strip()]
    return json.loads(lines[-1])


def _fmt_us(us: float | None) -> str:
    if us is None:
        return "—"
    if us >= 1_000_000.0:
        return f"{us / 1e6:.3f} s"
    if us >= 1_000.0:
        return f"{us / 1e3:.3f} ms"
    return f"{us:.2f} us"


def _fmt_ratio(num: float | None, den: float | None) -> str:
    if num is None or den is None or den <= 0:
        return "—"
    return f"{num / den:.2f}×"


def _ratio_val(entry_a: dict | None, entry_b: dict | None, key: str = "median_us") -> str:
    if not entry_a or not entry_b or "skipped" in entry_a or "skipped" in entry_b:
        return "—"
    return _fmt_ratio(entry_a.get(key), entry_b.get(key))


# ---------------------------------------------------------------------------
# Suite 1: plain_scalar
# ---------------------------------------------------------------------------

def suite_plain_scalar(quick: bool = False) -> dict[str, Any]:
    print("[suite] plain_scalar", flush=True)
    mods = {a: _import_alg(a) for a in ALGEBRAS}

    if quick:
        cases = [
            (4, 1, 1), (16, 1, 1),
            (4, 2, 2), (4, 2, 1),
            (4, 4, 4), (16, 4, 4),
            (64, 4, 4),
        ]
        ops = ("mul", "exp", "sin")
    else:
        cases = [
            # m=1 exact parity
            (4, 1, 1), (16, 1, 1), (64, 1, 1), (256, 1, 1),
            # vary k at m=2 (plus act=1 hybrid showcase)
            (2, 2, 2), (4, 2, 2), (8, 2, 2), (16, 2, 2), (32, 2, 2), (64, 2, 2),
            (4, 2, 1), (16, 2, 1), (64, 2, 1),
            # vary k at m=4
            (2, 4, 4), (4, 4, 4), (8, 4, 4), (16, 4, 4), (32, 4, 4), (64, 4, 4),
            # vary m at k=4
            (4, 3, 3), (4, 6, 6), (4, 8, 8),
            # diagonal-only high (k, m)
            (128, 4, 4), (100, 10, 10),
        ]
        ops = ("mul", "div", "exp", "sin", "sqrt", "pow")

    results: dict[str, Any] = {"cases": []}
    for k, m, act in cases:
        bases = list(range(1, k + 1))
        row: dict[str, Any] = {"k": k, "m": m, "act": act, "ops": {}}
        print(f"  k={k:3d}, m={m:2d}, act={act:2d}", flush=True)
        for op in ops:
            if act == 1 and m == 2 and op not in ("exp", "sin"):
                continue
            row["ops"][op] = {}
            for alg in ALGEBRAS:
                is_d = _is_diag(alg)
                if not is_d:
                    sk = _skip_full(k, m, kind="scalar")
                    if sk is not None:
                        row["ops"][op][alg] = sk
                        continue
                mod = mods[alg]
                rng = np.random.default_rng(1000 + k * 31 + m * 7 + act)
                a = _make_scalar(mod, is_d, bases, m, rng, act_order=act, shift=2.5)
                b = _make_scalar(mod, is_d, bases, m, rng, act_order=act, shift=1.8)
                if op == "mul":
                    fn = lambda a=a, b=b: a * b
                elif op == "div":
                    fn = lambda a=a, b=b: a / b
                elif op == "exp":
                    fn = lambda mod=mod, a=a: mod.exp(a)
                elif op == "sin":
                    fn = lambda mod=mod, a=a: mod.sin(a)
                elif op == "sqrt":
                    fn = lambda mod=mod, a=a: mod.sqrt(a)
                elif op == "pow":
                    fn = lambda a=a: a ** 2.5
                else:
                    raise ValueError(op)
                _check_finite(fn())
                row["ops"][op][alg] = _bench_op(fn, quick=quick)
        results["cases"].append(row)
    return results


# ---------------------------------------------------------------------------
# Suite 2: plain_soa
# ---------------------------------------------------------------------------

def suite_plain_soa(quick: bool = False) -> dict[str, Any]:
    print("[suite] plain_soa", flush=True)
    mods = {a: _import_alg(a) for a in ALGEBRAS}
    N = 1024

    if quick:
        cases = [(4, 1), (16, 1), (4, 2), (4, 4), (16, 4), (64, 4)]
        ops = ("mul", "exp")
    else:
        cases = [
            (4, 1), (16, 1), (64, 1),
            (4, 2), (8, 2), (16, 2), (32, 2), (64, 2),
            (4, 4), (8, 4), (16, 4),
            (4, 6), (4, 8),
            (64, 4), (128, 4), (100, 10),
        ]
        ops = ("mul", "div", "exp", "sin")

    results: dict[str, Any] = {"N": N, "cases": [], "disjoint": []}
    for k, m in cases:
        bases = list(range(1, k + 1))
        row: dict[str, Any] = {"k": k, "m": m, "ops": {}}
        print(f"  SoA N={N}, k={k:3d}, m={m:2d}", flush=True)
        for op in ops:
            row["ops"][op] = {}
            for alg in ALGEBRAS:
                is_d = _is_diag(alg)
                if not is_d:
                    sk = _skip_full(k, m, size=N, kind="soa")
                    if sk is not None:
                        row["ops"][op][alg] = sk
                        continue
                mod = mods[alg]
                rng = np.random.default_rng(2000 + k * 31 + m * 7)
                a = _make_soa(mod, is_d, (N,), bases, m, rng, shift=2.5)
                b = _make_soa(mod, is_d, (N,), bases, m, rng, shift=1.8)
                if op == "mul":
                    fn = lambda a=a, b=b: a * b
                elif op == "div":
                    fn = lambda a=a, b=b: a / b
                elif op == "exp":
                    fn = lambda mod=mod, a=a: mod.exp(a)
                elif op == "sin":
                    fn = lambda mod=mod, a=a: mod.sin(a)
                else:
                    raise ValueError(op)
                _check_finite(fn())
                row["ops"][op][alg] = _bench_op(fn, quick=quick)
        results["cases"].append(row)

    # Sparse / disjoint bases comparison: dss vs dd vs fss
    disjoint_specs = [
        ("half_overlap_1..8_vs_5..12", list(range(1, 9)), list(range(5, 13)), 4),
        ("disjoint_high_1..8_vs_51..58", list(range(1, 9)), list(range(51, 59)), 4),
    ]
    for label, ba, bb, m in disjoint_specs:
        drow: dict[str, Any] = {"label": label, "bases_a": ba, "bases_b": bb, "m": m, "ops": {}}
        print(f"  disjoint: {label} (m={m})", flush=True)
        for op in ("mul", "add"):
            drow["ops"][op] = {}
            for alg in ("full.semisparse", "diagonal.dense", "diagonal.semisparse"):
                is_d = _is_diag(alg)
                if not is_d:
                    ku = len(set(ba) | set(bb))
                    sk = _skip_full(ku, m, size=N, kind="soa")
                    if sk is not None:
                        drow["ops"][op][alg] = sk
                        continue
                mod = mods[alg]
                rng = np.random.default_rng(2500 + m)
                a = _make_soa(mod, is_d, (N,), ba, m, rng, shift=2.2)
                b = _make_soa(mod, is_d, (N,), bb, m, rng, shift=1.7)
                if op == "mul":
                    fn = lambda a=a, b=b: a * b
                else:
                    fn = lambda a=a, b=b: a + b
                _check_finite(fn())
                drow["ops"][op][alg] = _bench_op(fn, quick=quick)
        results["disjoint"].append(drow)

    # Element assignment: a list of one scalar, and A[0] = z over the same bases or into a gap layout
    results["assign"] = []
    for k, m in [(10, 6), (100, 8)]:
        arow: dict[str, Any] = {"k": k, "m": m, "ops": {op: {} for op in ("array([z])", "set", "set_gap")}}
        print(f"  assign: k={k:3d}, m={m:2d}", flush=True)
        for alg in ALGEBRAS:
            is_d = _is_diag(alg)
            sk = None if is_d else _skip_full(k + 1, m, size=1, kind="scalar")
            if sk is not None:
                for op in arow["ops"]:
                    arow["ops"][op][alg] = sk
                continue
            mod = mods[alg]
            rng = np.random.default_rng(2700 + k + m)
            z = _make_scalar(mod, is_d, list(range(1, k + 1)), m, rng)
            gap = _make_scalar(mod, is_d, list(range(2, k + 2)), m, rng)
            same = mod.array([z])
            wide = _make_soa(mod, is_d, (1,), list(range(1, k + 2)), m, rng)
            fns = {
                "array([z])": lambda mod=mod, z=z: mod.array([z]),
                "set": lambda a=same, z=z: a.__setitem__(0, z),
                "set_gap": lambda a=wide, z=gap: a.__setitem__(0, z),
            }
            for op, fn in fns.items():
                arow["ops"][op][alg] = _bench_op(fn, quick=quick)
        results["assign"].append(arow)
    return results


# ---------------------------------------------------------------------------
# Suite 3: plain_linalg
# ---------------------------------------------------------------------------

def suite_plain_linalg(quick: bool = False) -> dict[str, Any]:
    print("[suite] plain_linalg", flush=True)
    mods = {a: _import_alg(a) for a in ALGEBRAS}

    if quick:
        cases = [(4, 1), (4, 2), (4, 4), (16, 4)]
        op_specs = [
            ("matmul", 32),
            ("solve", 32),
            ("inv", 32),
            ("det", 32),
            ("eigh", 24),
            ("qr", 32),
        ]
    else:
        cases = [(4, 1), (4, 2), (8, 2), (16, 2), (4, 4), (8, 4), (16, 4), (32, 4), (64, 4)]
        op_specs = [
            ("matmul", 64),
            ("solve", 64),
            ("inv", 48),
            ("det", 48),
            ("eigh", 32),
            ("qr", 48),
        ]

    results: dict[str, Any] = {"op_sizes": {op: n for op, n in op_specs}, "cases": []}
    for k, m in cases:
        bases = list(range(1, k + 1))
        row: dict[str, Any] = {"k": k, "m": m, "ops": {}}
        print(f"  linalg k={k:2d}, m={m:2d}", flush=True)
        for op, n in op_specs:
            row["ops"][op] = {}
            for alg in ALGEBRAS:
                is_d = _is_diag(alg)
                if not is_d:
                    nb = math.comb(k + m, m)
                    if nb > MAX_FULL_LINALG_BLOCKS or (nb * n * n > MAX_FULL_SOA_DOUBLES) or (k == 16 and m == 4 and op not in ("matmul", "solve")):
                        row["ops"][op][alg] = {"skipped": "combinatorial", "nblocks": nb}
                        continue
                mod = mods[alg]
                rng = np.random.default_rng(3000 + k * 31 + m * 7 + n)
                if op == "matmul":
                    a = _make_soa(mod, is_d, (n, n), bases, m, rng, shift=0.5, scale=0.05)
                    b = _make_soa(mod, is_d, (n, n), bases, m, rng, shift=0.5, scale=0.05)
                    fn = lambda mod=mod, a=a, b=b: mod.matmul(a, b)
                elif op == "solve":
                    a = _make_soa(mod, is_d, (n, n), bases, m, rng, spd_diag=True, scale=0.02)
                    b = _make_soa(mod, is_d, (n, 1), bases, m, rng, shift=1.0, scale=0.05)
                    fn = lambda mod=mod, a=a, b=b: mod.solve(a, b)
                elif op == "inv":
                    a = _make_soa(mod, is_d, (n, n), bases, m, rng, spd_diag=True, scale=0.02)
                    fn = lambda mod=mod, a=a: mod.inv(a)
                elif op == "det":
                    a = _make_soa(mod, is_d, (n, n), bases, m, rng, spd_diag=True, scale=0.02)
                    fn = lambda mod=mod, a=a: mod.det(a)
                elif op == "eigh":
                    a = _make_soa(mod, is_d, (n, n), bases, m, rng, spd_diag=True, symmetric=True, scale=0.01)
                    fn = lambda mod=mod, a=a: mod.eigh(a)
                elif op == "qr":
                    a = _make_soa(mod, is_d, (n, n), bases, m, rng, spd_diag=True, scale=0.02)
                    fn = lambda mod=mod, a=a: mod.qr(a)
                else:
                    raise ValueError(op)
                out = fn()
                _check_finite(out[0] if isinstance(out, tuple) else out)
                row["ops"][op][alg] = _bench_op(fn, quick=quick)
        results["cases"].append(row)
    return results


# ---------------------------------------------------------------------------
# Suite 4: plain_rom
# ---------------------------------------------------------------------------

def suite_plain_rom(quick: bool = False) -> dict[str, Any]:
    print("[suite] plain_rom", flush=True)
    mods = {a: _import_alg(a) for a in ALGEBRAS}

    if quick:
        cases = [(4, 2), (4, 4), (8, 4)]
        N_soa, T_soa, T_oti = 100, 200, 100
    else:
        cases = [(4, 2), (8, 2), (4, 4), (8, 4), (16, 4)]
        N_soa, T_soa, T_oti = 200, 1000, 500

    results: dict[str, Any] = {"N_soa": N_soa, "T_soa": T_soa, "T_oti": T_oti, "cases": []}
    for k, m in cases:
        bases = list(range(1, k + 1))
        row: dict[str, Any] = {"k": k, "m": m, "ops": {"scalar_real_1pt": {}, "soa_real_outer": {}, "scalar_oti": {}}}
        print(f"  rom_eval k={k:2d}, m={m:2d}", flush=True)
        for alg in ALGEBRAS:
            is_d = _is_diag(alg)
            if not is_d:
                sk = _skip_full(k, m, size=N_soa, kind="soa")
                if sk is not None:
                    for op in row["ops"]:
                        row["ops"][op][alg] = sk
                    continue
            mod = mods[alg]
            rng = np.random.default_rng(4000 + k * 31 + m * 7)

            s = _make_scalar(mod, is_d, bases, m, rng, shift=1.0, scale=0.1)
            pt = [float(x) for x in rng.uniform(-0.2, 0.2, size=k)]
            fn_1pt = lambda s=s, bases=bases, pt=pt: s.rom_eval(bases, pt)
            _check_finite(fn_1pt())
            row["ops"]["scalar_real_1pt"][alg] = _bench_op(fn_1pt, quick=quick)

            arr = _make_soa(mod, is_d, (N_soa,), bases, m, rng, shift=1.0, scale=0.1)
            pts = [rng.uniform(-0.2, 0.2, size=(T_soa,)) for _ in bases]
            fn_soa = lambda arr=arr, bases=bases, pts=pts: arr.rom_eval(bases, pts, mode="outer")
            _check_finite(fn_soa())
            row["ops"]["soa_real_outer"][alg] = _bench_op(fn_soa, quick=quick)

            d_oti = _make_oti_deltas(mod, is_d, k, (T_oti,), [1, 2], 2, rng)
            fn_oti = lambda s=s, bases=bases, d_oti=d_oti: s.rom_eval(bases, d_oti)
            _check_finite(fn_oti())
            row["ops"]["scalar_oti"][alg] = _bench_op(fn_oti, quick=quick)

        results["cases"].append(row)
    return results


# ---------------------------------------------------------------------------
# Suite 5: convert
# ---------------------------------------------------------------------------

def suite_convert(quick: bool = False) -> dict[str, Any]:
    print("[suite] convert", flush=True)
    fd = _import_alg("full.dense")
    fss = _import_alg("full.semisparse")
    fsp = _import_alg("full.sparse")
    dd = _import_alg("diagonal.dense")
    dss = _import_alg("diagonal.semisparse")

    N = 1024
    cases = [(4, 2), (4, 4)] if quick else [(4, 2), (8, 2), (4, 4), (8, 4)]
    results: dict[str, Any] = {"N": N, "cases": []}

    for k, m in cases:
        bases = list(range(1, k + 1))
        print(f"  convert k={k:2d}, m={m:2d}", flush=True)
        rng = np.random.default_rng(5000 + k * 31 + m * 7)
        row: dict[str, Any] = {"k": k, "m": m, "scalar": {}, "soa": {}}

        for kind, shape in (("scalar", (1,)), ("soa", (N,))):
            dd_arr = _make_soa(dd, True, shape, bases, m, rng)
            dss_arr = _make_soa(dss, True, shape, bases, m, rng)
            fd_arr = _make_soa(fd, False, shape, bases, m, rng)
            fss_arr = _make_soa(fss, False, shape, bases, m, rng)
            fsp_arr = fss_arr.to_sparse()

            if kind == "scalar":
                dd_x, dss_x, fd_x, fss_x, fsp_x = dd_arr[0], dss_arr[0], fd_arr[0], fss_arr[0], fsp_arr[0]
                ops = {
                    "dd_to_fd": lambda x=dd_x: x.to_dense(),
                    "fd_to_dd": lambda x=fd_x: dd.dotinum.from_dense(x),
                    "dss_to_fss": lambda x=dss_x: x.to_semisparse(),
                    "fss_to_dss": lambda x=fss_x: dss.dssotinum.from_semisparse(x),
                    "dd_to_dss": lambda x=dd_x: x.to_diagonal_semisparse(),
                    "dss_to_dd": lambda x=dss_x: dd.dotinum.from_diagonal_semisparse(x),
                    "dss_to_fsp": lambda x=dss_x: x.to_sparse(),
                    "fsp_to_dss": lambda x=fsp_x: dss.dssotinum.from_sparse(x),
                }
            else:
                ops = {
                    "dd_to_fd": lambda x=dd_arr: x.to_dense(),
                    "fd_to_dd": lambda x=fd_arr: dd.domat.from_dense(x),
                    "dss_to_fss": lambda x=dss_arr: x.to_semisparse(),
                    "fss_to_dss": lambda x=fss_arr: dss.oarrdss.from_semisparse(x),
                    "dd_to_dss": lambda x=dd_arr: x.to_diagonal_semisparse(),
                    "dss_to_dd": lambda x=dss_arr: dd.domat.from_diagonal_semisparse(x),
                    "dss_to_fsp": lambda x=dss_arr: x.to_sparse(),
                    "fsp_to_dss": lambda x=fsp_arr: dss.oarrdss.from_sparse(x),
                }

            for name, fn in ops.items():
                _check_finite(fn())
                row[kind][name] = _bench_op(fn, quick=quick)
        results["cases"].append(row)
    return results


# ---------------------------------------------------------------------------
# Suite 6: fem (isolated subprocess per run for accurate peak RSS)
# ---------------------------------------------------------------------------

def _worker_fem(alg: str, nr: int, nt: int, order: int, perturb: bool, quick: bool = False) -> dict[str, Any]:
    import fem_twc
    mod = _import_alg(alg)
    t0 = time.perf_counter()
    res = fem_twc.run(mod, (nr, nt), order, perturb_geometry=perturb)
    cold_wall_s = time.perf_counter() - t0
    cold_timings = dict(res["timings"])

    warm_reps = 2 if quick else 5
    warm_walls: list[float] = []
    warm_timings_list: list[dict[str, float]] = []
    for _ in range(warm_reps):
        t0 = time.perf_counter()
        res = fem_twc.run(mod, (nr, nt), order, perturb_geometry=perturb)
        warm_walls.append(time.perf_counter() - t0)
        warm_timings_list.append(dict(res["timings"]))

    keys = list(cold_timings.keys())
    warm_timings = {k: statistics.median(wt.get(k, 0.0) for wt in warm_timings_list) for k in keys}
    return {
        "wall_s": statistics.median(warm_walls),
        "cold_wall_s": cold_wall_s,
        "rss_mib": _rss_mib(),
        "timings": warm_timings,
        "cold_timings": cold_timings,
        "warm_reps": warm_reps,
        "ndofs": int(res["u"].shape[0]),
        "nbases": len(res["bases"]),
    }


def suite_fem(quick: bool = False, threads: int = 1) -> dict[str, Any]:
    print("[suite] fem", flush=True)
    if quick:
        specs = [
            (4, 4, 2, False, ALGEBRAS + ("full.sparse",)),
            (4, 4, 2, True, ALGEBRAS),
        ]
    else:
        specs = [
            (8, 8, 2, False, ALGEBRAS + ("full.sparse",)),
            (8, 8, 2, True, ALGEBRAS),
            (8, 8, 3, False, ALGEBRAS),
            (8, 8, 3, True, ALGEBRAS),
            (8, 8, 4, False, ALGEBRAS),
            (8, 8, 4, True, ("diagonal.dense", "diagonal.semisparse", "full.dense", "full.semisparse")),
            (12, 12, 2, True, ALGEBRAS),
        ]

    results: dict[str, Any] = {"cases": []}
    for nr, nt, order, perturb, algs in specs:
        k = 6 if perturb else 4
        row: dict[str, Any] = {
            "ndivs": [nr, nt],
            "order": order,
            "perturb": perturb,
            "k": k,
            "results": {},
        }
        print(f"  fem ({nr}x{nt}) order={order} k={k}", flush=True)
        for alg in algs:
            print(f"    {alg} ...", flush=True)
            row["results"][alg] = _run_worker(
                ["fem", alg, str(nr), str(nt), str(order), "1" if perturb else "0", "1" if quick else "0"],
                threads=threads,
            )
        results["cases"].append(row)
    return results


# ---------------------------------------------------------------------------
# Suite 7: equiv_pure (1x diag(k, m) vs k x full(1, m) vs 1x full(k, m))
# ---------------------------------------------------------------------------

def _fem_single_param(mod, mesh, order: int, param_idx: int):
    """Run one single-parameter TWC FEM solve (1 active basis = param_idx) reusing mesh."""
    import pyoti.fem as fem
    import fem_twc

    fem.set_global_algebra(mod)
    mod.set_printoptions(terms_print=-1)

    E = fem_twc._E
    nu = fem_twc._NU
    po = fem_twc._PO
    pi = fem_twc._PI
    ri = fem_twc._RI
    ro = fem_twc._RO

    e1 = mod.e(1, order=order)
    if param_idx == 1:
        E = E + e1
    elif param_idx == 2:
        nu = nu + e1
    elif param_idx == 3:
        po = po + e1
    elif param_idx == 4:
        pi = pi + e1
    elif param_idx == 5:
        ri = ri + e1
    elif param_idx == 6:
        ro = ro + e1

    perturb_geom = param_idx in (5, 6)
    x_real = np.asarray(mesh.x.real, dtype=np.float64).reshape(-1)
    y_real = np.asarray(mesh.y.real, dtype=np.float64).reshape(-1)
    z_real = np.asarray(mesh.z.real, dtype=np.float64).reshape(-1)

    if perturb_geom:
        x_vals, y_vals = [], []
        for x, y in zip(x_real, y_real):
            rad = float(np.hypot(x, y))
            if rad == 0.0:
                x_vals.append(0.0)
                y_vals.append(0.0)
            else:
                rv = ri + (rad - fem_twc._RI) * (ro - ri) / (fem_twc._RO - fem_twc._RI)
                x_vals.append(rv * (x / rad))
                y_vals.append(rv * (y / rad))
    else:
        x_vals = x_real.tolist()
        y_vals = y_real.tolist()

    x_arr = mod.array([[v] for v in x_vals])
    y_arr = mod.array([[v] for v in y_vals])
    z_arr = mod.array([[v] for v in z_real])

    node_count = x_arr.shape[0]
    dof_count = 2 * node_count
    elements = mesh.elements[2]
    element_records = [
        (int(elements["types"][bi]), en)
        for bi in range(elements["types"].size)
        for en in elements["indices"][bi]
    ]
    fem.end_elements()

    stiffness = mod.lil_matrix((dof_count, dof_count))
    for cn in mesh.group_names["center"]["nodes"]:
        stiffness[2 * int(cn), 2 * int(cn)] = 1.0
        stiffness[2 * int(cn) + 1, 2 * int(cn) + 1] = 1.0

    constitutive = fem_twc._constitutive(mod, E, nu)
    allocated = set()
    for etype, enodes in element_records:
        el = fem.element[etype]
        if etype not in allocated:
            el.end()
            el.allocate(intorder=1, nbases=1, order=order)
            el.allocate_spatial(2, compute_Jinv=True)
            allocated.add(etype)
        bc = el.nbasis
        el.set_coordinates(x_arr, y_arr, z_arr, enodes)
        el.compute_jacobian()
        ke = mod.zeros((2 * bc, 2 * bc))
        for ip in range(el.nip):
            nx = el.Nx.get_ip(ip)
            ny = el.Ny.get_ip(ip)
            dV = el.dV[ip]
            B = mod.zeros((3, 2 * bc))
            B[0, 0:2 * bc:2] = nx
            B[1, 1:2 * bc:2] = ny
            B[2, 0:2 * bc:2] = ny
            B[2, 1:2 * bc:2] = nx
            ke += mod.dot(B.T, mod.dot(constitutive, B)) * dV
        dofs = np.empty(2 * bc, dtype=np.int64)
        dofs[0::2] = 2 * np.asarray(enodes, dtype=np.int64)
        dofs[1::2] = dofs[0::2] + 1
        stiffness.add_block(dofs, dofs, ke)

    fem.end_elements()
    force = mod.zeros((dof_count, 1))
    allocated = set()
    for name, pressure, nsign, radius in (
        ("ri", pi, -1.0, ri),
        ("ro", po, 1.0, ro),
    ):
        be = mesh.group_names[name]["members"][0]
        brecs = [
            (int(be["types"][bi]), en)
            for bi in range(be["types"].size)
            for en in be["indices"][bi]
        ]
        for etype, enodes in brecs:
            el = fem.element[etype]
            if etype not in allocated:
                el.end()
                el.allocate(intorder=1, nbases=1, order=order)
                el.allocate_spatial(2, compute_Jinv=False)
                allocated.add(etype)
            bc = el.nbasis
            fe = mod.zeros((2 * bc, 1))
            xe = mod.zeros((bc, 1))
            ye = mod.zeros((bc, 1))
            el.set_coordinates(x_arr, y_arr, z_arr, enodes)
            el.compute_jacobian()
            for ln, gn in enumerate(enodes):
                xe[ln, 0] = x_arr[int(gn), 0]
                ye[ln, 0] = y_arr[int(gn), 0]
            nx = nsign * xe / radius
            ny = nsign * ye / radius
            for ip in range(el.nip):
                N_ip = el.N.get_ip(ip)
                dV = el.dV[ip]
                Nm = mod.zeros((2, 2 * bc))
                Nm[0, 0:2 * bc:2] = N_ip
                Nm[1, 1:2 * bc:2] = N_ip
                trac = (-pressure) * mod.array([
                    [mod.dot_product(nx, N_ip)],
                    [mod.dot_product(ny, N_ip)],
                ])
                fe += mod.dot(Nm.T, trac) * dV
            for ln, gn in enumerate(enodes):
                g = int(gn)
                force[2 * g, 0] = force[2 * g, 0] + fe[2 * ln, 0]
                force[2 * g + 1, 0] = force[2 * g + 1, 0] + fe[2 * ln + 1, 0]
    fem.end_elements()

    for gname, comp in (("right", 1), ("left", 0)):
        be = mesh.group_names[gname]["members"][0]
        brecs = [en for bi in range(be["types"].size) for en in be["indices"][bi]]
        for enodes in brecs:
            for nv in np.unique(enodes):
                dof = 2 * int(nv) + comp
                stiffness[dof, dof] = fem_twc._TGV
                force[dof, 0] = 0.0

    K_csr = stiffness.tocsr()
    u = mod.solve(K_csr, force, solver="SuperLU")
    return u


def _worker_fem_equiv(alg: str, nr: int, nt: int, order: int, k: int, mode: str, quick: bool = False) -> dict[str, Any]:
    """mode: 'single_pass' (1x k-basis) or 'k_runs' (k x 1-basis)."""
    import fem_twc
    mod = _import_alg(alg)
    perturb = (k == 6)
    warm_reps = 2 if quick else 5

    if mode == "single_pass":
        mesh_t0 = time.perf_counter()
        mesh = fem_twc._make_mesh(fem_twc._RI, fem_twc._RO, (nr, nt))
        mesh_s = time.perf_counter() - mesh_t0

        t0 = time.perf_counter()
        res = fem_twc.run(mod, (nr, nt), order, perturb_geometry=perturb)
        cold_wall = time.perf_counter() - t0
        cold_compute = sum(res["timings"].values())

        warm_walls: list[float] = []
        warm_computes: list[float] = []
        for _ in range(warm_reps):
            t0 = time.perf_counter()
            res = fem_twc.run(mod, (nr, nt), order, perturb_geometry=perturb)
            warm_walls.append(time.perf_counter() - t0)
            warm_computes.append(sum(res["timings"].values()))

        return {
            "wall_s": statistics.median(warm_walls),
            "cold_wall_s": cold_wall,
            "compute_s": statistics.median(warm_computes),
            "cold_compute_s": cold_compute,
            "warm_reps": warm_reps,
            "mesh_s": mesh_s,
            "rss_mib": _rss_mib(),
        }
    else:
        mesh_t0 = time.perf_counter()
        mesh = fem_twc._make_mesh(fem_twc._RI, fem_twc._RO, (nr, nt))
        mesh_s = time.perf_counter() - mesh_t0

        t0 = time.perf_counter()
        for p_idx in range(1, k + 1):
            u = _fem_single_param(mod, mesh, order, p_idx)
            _check_finite(u)
        cold_compute = time.perf_counter() - t0

        warm_computes = []
        for _ in range(warm_reps):
            t0 = time.perf_counter()
            for p_idx in range(1, k + 1):
                u = _fem_single_param(mod, mesh, order, p_idx)
                _check_finite(u)
            warm_computes.append(time.perf_counter() - t0)

        compute_s = statistics.median(warm_computes)
        return {
            "wall_s": compute_s + mesh_s,
            "cold_wall_s": cold_compute + mesh_s,
            "compute_s": compute_s,
            "cold_compute_s": cold_compute,
            "warm_reps": warm_reps,
            "mesh_s": mesh_s,
            "rss_mib": _rss_mib(),
        }


def suite_equiv_pure(quick: bool = False, threads: int = 1) -> dict[str, Any]:
    print("[suite] equiv_pure (1x diag(k, m) vs k x full(1, m) vs 1x full(k, m))", flush=True)
    mods = {a: _import_alg(a) for a in ALGEBRAS}

    # --- Scalar ---
    if quick:
        sc_cases = [(4, 2), (16, 4)]
        sc_ops = ("mul", "exp")
    else:
        sc_cases = [(4, 2), (16, 2), (64, 2), (4, 4), (16, 4), (64, 4), (16, 8)]
        sc_ops = ("mul", "exp", "sin")

    sc_rows = []
    for k, m in sc_cases:
        bases_k = list(range(1, k + 1))
        row: dict[str, Any] = {"k": k, "m": m, "ops": {}}
        print(f"  equiv scalar k={k:2d}, m={m}", flush=True)
        for op in sc_ops:
            orow: dict[str, Any] = {}
            for alg in DIAG_ALGEBRAS:
                mod = mods[alg]
                rng = np.random.default_rng(7000 + k * 31 + m)
                a = _make_scalar(mod, True, bases_k, m, rng, shift=2.5)
                b = _make_scalar(mod, True, bases_k, m, rng, shift=1.8)
                fn = (lambda a=a, b=b: a * b) if op == "mul" else (
                    (lambda mod=mod, a=a: mod.exp(a)) if op == "exp" else (lambda mod=mod, a=a: mod.sin(a))
                )
                orow[f"{alg}_1x"] = _bench_op(fn, quick=quick)
            for alg in FULL_ALGEBRAS:
                mod = mods[alg]
                rng = np.random.default_rng(7000 + k * 31 + m)
                # k independent 1-basis operands
                a_list = [_make_scalar(mod, False, [1], m, rng, shift=2.5) for _ in range(k)]
                b_list = [_make_scalar(mod, False, [1], m, rng, shift=1.8) for _ in range(k)]
                if op == "mul":
                    fn_k = lambda al=a_list, bl=b_list: [x * y for x, y in zip(al, bl)]
                elif op == "exp":
                    fn_k = lambda mod=mod, al=a_list: [mod.exp(x) for x in al]
                else:
                    fn_k = lambda mod=mod, al=a_list: [mod.sin(x) for x in al]
                orow[f"{alg}_kx1"] = _bench_op(fn_k, quick=quick)
                sk = _skip_full(k, m, kind="scalar")
                if sk is not None:
                    orow[f"{alg}_1x"] = sk
                else:
                    a = _make_scalar(mod, False, bases_k, m, rng, shift=2.5)
                    b = _make_scalar(mod, False, bases_k, m, rng, shift=1.8)
                    fn_1 = (lambda a=a, b=b: a * b) if op == "mul" else (
                        (lambda mod=mod, a=a: mod.exp(a)) if op == "exp" else (lambda mod=mod, a=a: mod.sin(a))
                    )
                    orow[f"{alg}_1x"] = _bench_op(fn_1, quick=quick)
            row["ops"][op] = orow
        sc_rows.append(row)

    # --- SoA N=1024 ---
    N = 1024
    soa_cases = [(4, 2), (16, 4)] if quick else [(4, 2), (16, 2), (64, 2), (4, 4), (16, 4), (64, 4), (16, 8)]
    soa_rows = []
    for k, m in soa_cases:
        bases_k = list(range(1, k + 1))
        row = {"k": k, "m": m, "ops": {}}
        print(f"  equiv SoA N={N}, k={k:2d}, m={m}", flush=True)
        for op in ("mul", "exp"):
            orow = {}
            for alg in DIAG_ALGEBRAS:
                mod = mods[alg]
                rng = np.random.default_rng(7100 + k * 31 + m)
                a = _make_soa(mod, True, (N,), bases_k, m, rng, shift=2.5)
                b = _make_soa(mod, True, (N,), bases_k, m, rng, shift=1.8)
                fn = (lambda a=a, b=b: a * b) if op == "mul" else (lambda mod=mod, a=a: mod.exp(a))
                orow[f"{alg}_1x"] = _bench_op(fn, quick=quick)
            for alg in FULL_ALGEBRAS:
                mod = mods[alg]
                rng = np.random.default_rng(7100 + k * 31 + m)
                a_list = [_make_soa(mod, False, (N,), [1], m, rng, shift=2.5) for _ in range(k)]
                b_list = [_make_soa(mod, False, (N,), [1], m, rng, shift=1.8) for _ in range(k)]
                if op == "mul":
                    fn_k = lambda al=a_list, bl=b_list: [x * y for x, y in zip(al, bl)]
                else:
                    fn_k = lambda mod=mod, al=a_list: [mod.exp(x) for x in al]
                orow[f"{alg}_kx1"] = _bench_op(fn_k, quick=quick)
                sk = _skip_full(k, m, size=N, kind="soa")
                if sk is not None:
                    orow[f"{alg}_1x"] = sk
                else:
                    a = _make_soa(mod, False, (N,), bases_k, m, rng, shift=2.5)
                    b = _make_soa(mod, False, (N,), bases_k, m, rng, shift=1.8)
                    fn_1 = (lambda a=a, b=b: a * b) if op == "mul" else (lambda mod=mod, a=a: mod.exp(a))
                    orow[f"{alg}_1x"] = _bench_op(fn_1, quick=quick)
            row["ops"][op] = orow
        soa_rows.append(row)

    # --- Linalg ---
    if quick:
        la_cases = [(4, 2), (16, 4)]
        la_ops = [("solve", 32), ("inv", 24), ("eigh", 24)]
    else:
        la_cases = [(4, 2), (16, 2), (4, 4), (16, 4), (32, 4)]
        la_ops = [("solve", 64), ("inv", 48), ("det", 48), ("eigh", 32), ("qr", 48)]
    la_rows = []
    for k, m in la_cases:
        bases_k = list(range(1, k + 1))
        row = {"k": k, "m": m, "ops": {}}
        print(f"  equiv linalg k={k:2d}, m={m}", flush=True)
        for op, n in la_ops:
            orow = {}
            for alg in DIAG_ALGEBRAS:
                mod = mods[alg]
                rng = np.random.default_rng(7200 + k * 31 + m + n)
                if op == "solve":
                    a = _make_soa(mod, True, (n, n), bases_k, m, rng, spd_diag=True, scale=0.02)
                    b = _make_soa(mod, True, (n, 1), bases_k, m, rng, shift=1.0, scale=0.05)
                    fn = lambda mod=mod, a=a, b=b: mod.solve(a, b)
                elif op == "inv":
                    a = _make_soa(mod, True, (n, n), bases_k, m, rng, spd_diag=True, scale=0.02)
                    fn = lambda mod=mod, a=a: mod.inv(a)
                elif op == "det":
                    a = _make_soa(mod, True, (n, n), bases_k, m, rng, spd_diag=True, scale=0.02)
                    fn = lambda mod=mod, a=a: mod.det(a)
                elif op == "eigh":
                    a = _make_soa(mod, True, (n, n), bases_k, m, rng, spd_diag=True, symmetric=True, scale=0.01)
                    fn = lambda mod=mod, a=a: mod.eigh(a)
                else:
                    a = _make_soa(mod, True, (n, n), bases_k, m, rng, spd_diag=True, scale=0.02)
                    fn = lambda mod=mod, a=a: mod.qr(a)
                orow[f"{alg}_1x"] = _bench_op(fn, quick=quick)
            for alg in FULL_ALGEBRAS:
                mod = mods[alg]
                rng = np.random.default_rng(7200 + k * 31 + m + n)
                a_list = [
                    _make_soa(mod, False, (n, n), [1], m, rng, spd_diag=True, symmetric=(op == "eigh"), scale=(0.01 if op == "eigh" else 0.02))
                    for _ in range(k)
                ]
                if op == "solve":
                    b_list = [_make_soa(mod, False, (n, 1), [1], m, rng, shift=1.0, scale=0.05) for _ in range(k)]
                    fn_k = lambda mod=mod, al=a_list, bl=b_list: [mod.solve(x, y) for x, y in zip(al, bl)]
                elif op == "inv":
                    fn_k = lambda mod=mod, al=a_list: [mod.inv(x) for x in al]
                elif op == "det":
                    fn_k = lambda mod=mod, al=a_list: [mod.det(x) for x in al]
                elif op == "eigh":
                    fn_k = lambda mod=mod, al=a_list: [mod.eigh(x) for x in al]
                else:
                    fn_k = lambda mod=mod, al=a_list: [mod.qr(x) for x in al]
                orow[f"{alg}_kx1"] = _bench_op(fn_k, quick=quick)
                nb = math.comb(k + m, m)
                if nb > MAX_FULL_LINALG_BLOCKS or (nb * n * n > MAX_FULL_SOA_DOUBLES) or (k >= 16 and m >= 4):
                    orow[f"{alg}_1x"] = {"skipped": "combinatorial", "nblocks": nb}
                else:
                    a = _make_soa(mod, False, (n, n), bases_k, m, rng, spd_diag=True, symmetric=(op == "eigh"), scale=(0.01 if op == "eigh" else 0.02))
                    if op == "solve":
                        b = _make_soa(mod, False, (n, 1), bases_k, m, rng, shift=1.0, scale=0.05)
                        fn_1 = lambda mod=mod, a=a, b=b: mod.solve(a, b)
                    elif op == "inv":
                        fn_1 = lambda mod=mod, a=a: mod.inv(a)
                    elif op == "det":
                        fn_1 = lambda mod=mod, a=a: mod.det(a)
                    elif op == "eigh":
                        fn_1 = lambda mod=mod, a=a: mod.eigh(a)
                    else:
                        fn_1 = lambda mod=mod, a=a: mod.qr(a)
                    orow[f"{alg}_1x"] = _bench_op(fn_1, quick=quick)
            row["ops"][op] = orow
        la_rows.append(row)

    # --- FEM TWC Equivalent ---
    fem_specs = [(4, 4, 2, 4)] if quick else [
        (8, 8, 2, 4), (8, 8, 2, 6),
        (8, 8, 3, 4), (8, 8, 3, 6),
        (8, 8, 4, 4), (8, 8, 4, 6),
    ]
    fem_rows = []
    for nr, nt, order, k in fem_specs:
        print(f"  equiv fem ({nr}x{nt}) order={order} k={k}", flush=True)
        frow: dict[str, Any] = {"ndivs": [nr, nt], "order": order, "k": k, "results": {}}
        for alg in DIAG_ALGEBRAS:
            frow["results"][f"{alg}_1x"] = _run_worker(
                ["fem_equiv", alg, str(nr), str(nt), str(order), str(k), "single_pass", "1" if quick else "0"],
                threads=threads,
            )
        for alg in FULL_ALGEBRAS:
            frow["results"][f"{alg}_kx1"] = _run_worker(
                ["fem_equiv", alg, str(nr), str(nt), str(order), str(k), "k_runs", "1" if quick else "0"],
                threads=threads,
            )
            frow["results"][f"{alg}_1x"] = _run_worker(
                ["fem_equiv", alg, str(nr), str(nt), str(order), str(k), "single_pass", "1" if quick else "0"],
                threads=threads,
            )
        fem_rows.append(frow)

    return {"N_soa": N, "la_sizes": {op: n for op, n in la_ops}, "scalar": sc_rows, "soa": soa_rows, "linalg": la_rows, "fem": fem_rows}


# ---------------------------------------------------------------------------
# Suite 8: equiv_count (matched total derivative count D)
# ---------------------------------------------------------------------------

def suite_equiv_count(quick: bool = False) -> dict[str, Any]:
    print("[suite] equiv_count (matched total derivative count)", flush=True)
    mods = {a: _import_alg(a) for a in ALGEBRAS}

    if quick:
        pairs = [
            (1, 16, 16),
            (2, 8, 22),
            (3, 6, 28),
            (4, 4, 17),
        ]
        soa_ops = ("mul", "exp")
        la_ops = [("solve", 32), ("eigh", 24)]
    else:
        pairs = [
            (1, 4, 4), (1, 16, 16), (1, 64, 64), (1, 256, 256),
            (2, 4, 7), (2, 8, 22), (2, 16, 76), (2, 32, 280),
            (3, 2, 3), (3, 6, 28), (3, 9, 73), (3, 11, 121),
            (4, 4, 17), (4, 6, 52), (4, 8, 124),
        ]
        soa_ops = ("mul", "exp")
        la_ops = [("matmul", 64), ("solve", 64), ("eigh", 32)]

    N = 1024
    rows = []
    for m, kf, kd in pairs:
        df = _nderivs(False, kf, m)
        dd_cnt = _nderivs(True, kd, m)
        print(f"  m={m}: full(k={kf}, D={df}) vs diag(k={kd}, D={dd_cnt})", flush=True)
        row: dict[str, Any] = {
            "m": m, "k_full": kf, "D_full": df, "k_diag": kd, "D_diag": dd_cnt,
            "scalar": {}, "soa": {}, "linalg": {},
        }
        bases_f = list(range(1, kf + 1))
        bases_d = list(range(1, kd + 1))

        # Scalar
        for op in ("mul", "exp", "sin"):
            row["scalar"][op] = {}
            for alg in ALGEBRAS:
                is_d = _is_diag(alg)
                b_list = bases_d if is_d else bases_f
                d_cnt = dd_cnt if is_d else df
                mod = mods[alg]
                rng = np.random.default_rng(8000 + m * 100 + len(b_list))
                a = _make_scalar(mod, is_d, b_list, m, rng, shift=2.5)
                b = _make_scalar(mod, is_d, b_list, m, rng, shift=1.8)
                fn = (lambda a=a, b=b: a * b) if op == "mul" else (
                    (lambda mod=mod, a=a: mod.exp(a)) if op == "exp" else (lambda mod=mod, a=a: mod.sin(a))
                )
                r = _bench_op(fn, quick=quick)
                r["ns_per_deriv"] = (r["median_us"] * 1000.0) / d_cnt
                row["scalar"][op][alg] = r

        # SoA
        for op in soa_ops:
            row["soa"][op] = {}
            for alg in ALGEBRAS:
                is_d = _is_diag(alg)
                b_list = bases_d if is_d else bases_f
                d_cnt = dd_cnt if is_d else df
                mod = mods[alg]
                rng = np.random.default_rng(8100 + m * 100 + len(b_list))
                a = _make_soa(mod, is_d, (N,), b_list, m, rng, shift=2.5)
                b = _make_soa(mod, is_d, (N,), b_list, m, rng, shift=1.8)
                fn = (lambda a=a, b=b: a * b) if op == "mul" else (lambda mod=mod, a=a: mod.exp(a))
                r = _bench_op(fn, quick=quick)
                r["ns_per_deriv"] = (r["median_us"] * 1000.0) / d_cnt
                row["soa"][op][alg] = r

        # Linalg
        for op, n in la_ops:
            row["linalg"][op] = {}
            for alg in ALGEBRAS:
                is_d = _is_diag(alg)
                b_list = bases_d if is_d else bases_f
                d_cnt = dd_cnt if is_d else df
                if not is_d and _nblocks(False, kf, m) * n * n > MAX_FULL_SOA_DOUBLES:
                    row["linalg"][op][alg] = {"skipped": "combinatorial"}
                    continue
                mod = mods[alg]
                rng = np.random.default_rng(8200 + m * 100 + len(b_list) + n)
                if op == "matmul":
                    a = _make_soa(mod, is_d, (n, n), b_list, m, rng, shift=0.5, scale=0.05)
                    b = _make_soa(mod, is_d, (n, n), b_list, m, rng, shift=0.5, scale=0.05)
                    fn = lambda mod=mod, a=a, b=b: mod.matmul(a, b)
                elif op == "solve":
                    a = _make_soa(mod, is_d, (n, n), b_list, m, rng, spd_diag=True, scale=0.02)
                    b = _make_soa(mod, is_d, (n, 1), b_list, m, rng, shift=1.0, scale=0.05)
                    fn = lambda mod=mod, a=a, b=b: mod.solve(a, b)
                else:
                    a = _make_soa(mod, is_d, (n, n), b_list, m, rng, spd_diag=True, symmetric=True, scale=0.01)
                    fn = lambda mod=mod, a=a: mod.eigh(a)
                r = _bench_op(fn, quick=quick)
                r["us_per_deriv"] = r["median_us"] / d_cnt
                row["linalg"][op][alg] = r
        rows.append(row)
    return {"N_soa": N, "la_sizes": {op: n for op, n in la_ops}, "cases": rows}


# ---------------------------------------------------------------------------
# Suite 9: mt (multi-thread scaling)
# ---------------------------------------------------------------------------

def _worker_mt(alg: str, quick: bool) -> dict[str, Any]:
    mod = _import_alg(alg)
    is_d = _is_diag(alg)
    out: dict[str, Any] = {}

    if is_d:
        N, k, m = (2048, 32, 4) if quick else (4096, 64, 6)
        bases = list(range(1, k + 1))
        rng = np.random.default_rng(9000)
        a = _make_soa(mod, True, (N,), bases, m, rng, shift=2.5)
        b = _make_soa(mod, True, (N,), bases, m, rng, shift=1.8)
        out[f"soa_mul_N{N}_k{k}_m{m}"] = _bench_op(lambda: a * b, quick=quick, warmup=2, repeats=5)
        out[f"soa_exp_N{N}_k{k}_m{m}"] = _bench_op(lambda: mod.exp(a), quick=quick, warmup=2, repeats=5)

    # (16, 4) rom_eval outer + stacked solve for both diagonal and full
    k2, m2 = (8, 4) if quick else (16, 4)
    bases2 = list(range(1, k2 + 1))
    if not is_d and _nblocks(False, k2, m2) > 20000:
        return out
    Nr, Tr = (200, 500) if quick else (400, 2000)
    rng = np.random.default_rng(9100)
    if is_d or _nblocks(False, k2, m2) * Nr <= MAX_FULL_SOA_DOUBLES:
        ar = _make_soa(mod, is_d, (Nr,), bases2, m2, rng, shift=1.0, scale=0.1)
        pts = [rng.uniform(-0.2, 0.2, size=(Tr,)) for _ in bases2]
        out[f"rom_outer_N{Nr}_T{Tr}_k{k2}_m{m2}"] = _bench_op(
            lambda: ar.rom_eval(bases2, pts, mode="outer"), quick=quick, warmup=2, repeats=4
        )
    else:
        out[f"rom_outer_N{Nr}_T{Tr}_k{k2}_m{m2}"] = {"skipped": "combinatorial"}

    B, n = (16, 24) if quick else (32, 32)
    if is_d or _nblocks(False, k2, m2) * B * n * n <= MAX_FULL_SOA_DOUBLES:
        rng = np.random.default_rng(9200)
        q, _ = np.linalg.qr(rng.normal(size=(n, n)))
        d = np.linspace(1.0, float(n), n)
        r0 = (q * d) @ q.T
        r0 = 0.5 * (r0 + r0.T)
        Ak = mod.zeros((B, n, n), bases=tuple(bases2), order=m2)
        mod._set_order_blocks(Ak, 0, np.broadcast_to(r0, (1, B, n, n)).copy())
        for p in range(1, m2 + 1):
            npd = k2 if is_d else math.comb(k2 + p - 1, p)
            mod._set_order_blocks(Ak, p, (0.01 / p) * rng.normal(size=(npd, B, n, n)))
        bk = _make_soa(mod, is_d, (B, n, 1), bases2, m2, rng, shift=1.0, scale=0.05)
        out[f"stacked_solve_B{B}_n{n}_k{k2}_m{m2}"] = _bench_op(
            lambda: mod.solve(Ak, bk), quick=quick, warmup=2, repeats=4
        )
    else:
        out[f"stacked_solve_B{B}_n{n}_k{k2}_m{m2}"] = {"skipped": "combinatorial"}
    return out


def suite_mt(quick: bool = False) -> dict[str, Any]:
    print("[suite] mt (multi-thread scaling)", flush=True)
    thread_list = (1, 4) if quick else (1, 4, 8)
    results: dict[str, Any] = {"threads": list(thread_list), "data": {}}
    for alg in ALGEBRAS:
        results["data"][alg] = {}
        for t in thread_list:
            print(f"  mt {alg} OMP_NUM_THREADS={t}", flush=True)
            results["data"][alg][str(t)] = _run_worker(
                ["mt", alg, "1" if quick else "0"], threads=t
            )
    return results


# ---------------------------------------------------------------------------
# Markdown report builder
# ---------------------------------------------------------------------------

def build_markdown(data: dict[str, Any]) -> str:
    lines: list[str] = []
    meta = data["meta"]
    lines.append("# Diagonal vs Full OTI Benchmarks")
    lines.append("")
    lines.append(f"- **Date:** {meta['timestamp']}")
    lines.append(f"- **Host:** {meta['platform']} ({meta['machine']}, {meta['cpu_count']} CPUs)")
    lines.append(f"- **Python / NumPy:** {meta['python']} / {meta['numpy']}")
    lines.append(f"- **Threads (default suites):** `OMP_NUM_THREADS={data['threads']}` (`OPENBLAS_NUM_THREADS=1`)")
    lines.append("")

    # 1. plain_scalar
    if "plain_scalar" in data["suites"]:
        lines.append("## 1. Plain `(k, m)` Scalar Sweep")
        lines.append("")
        lines.append("| k | m | act | op | full.dense | full.semisparse | diag.dense | diag.semisparse | fss / dss | fd / dd | dd / dss |")
        lines.append("|---:|---:|---:|:---|---:|---:|---:|---:|---:|---:|---:|")
        for row in data["suites"]["plain_scalar"]["cases"]:
            k, m, act = row["k"], row["m"], row["act"]
            for op, ops in row["ops"].items():
                fd, fss, dd, dss = (ops.get(a, {}) for a in ALGEBRAS)
                def cell(e):
                    return f"skip ({e['nblocks']:,})" if "skipped" in e else _fmt_us(e.get("median_us"))
                lines.append(
                    f"| {k} | {m} | {act} | `{op}` | {cell(fd)} | {cell(fss)} | {cell(dd)} | {cell(dss)} | "
                    f"{_ratio_val(fss, dss)} | {_ratio_val(fd, dd)} | {_ratio_val(dd, dss)} |"
                )
        lines.append("")

    # 2. plain_soa
    if "plain_soa" in data["suites"]:
        ps = data["suites"]["plain_soa"]
        lines.append(f"## 2. Plain `(k, m)` SoA Elementwise (`N={ps['N']}`)")
        lines.append("")
        lines.append("| k | m | op | full.dense | full.semisparse | diag.dense | diag.semisparse | fss / dss | fd / dd | dd / dss |")
        lines.append("|---:|---:|:---|---:|---:|---:|---:|---:|---:|---:|")
        for row in ps["cases"]:
            k, m = row["k"], row["m"]
            for op, ops in row["ops"].items():
                fd, fss, dd, dss = (ops.get(a, {}) for a in ALGEBRAS)
                def cell(e):
                    return f"skip ({e['nblocks']:,})" if "skipped" in e else _fmt_us(e.get("median_us"))
                lines.append(
                    f"| {k} | {m} | `{op}` | {cell(fd)} | {cell(fss)} | {cell(dd)} | {cell(dss)} | "
                    f"{_ratio_val(fss, dss)} | {_ratio_val(fd, dd)} | {_ratio_val(dd, dss)} |"
                )
        lines.append("")
        if ps.get("disjoint"):
            lines.append("### Sparse / Disjoint Bases (`N=1024, m=4`)")
            lines.append("")
            lines.append("| scenario | op | full.semisparse | diag.dense | diag.semisparse | fss / dss | dd / dss |")
            lines.append("|:---|:---|---:|---:|---:|---:|---:|")
            for row in ps["disjoint"]:
                for op, ops in row["ops"].items():
                    fss, dd, dss = ops.get("full.semisparse", {}), ops.get("diagonal.dense", {}), ops.get("diagonal.semisparse", {})
                    def cell(e):
                        return f"skip ({e['nblocks']:,})" if "skipped" in e else _fmt_us(e.get("median_us"))
                    lines.append(
                        f"| `{row['label']}` | `{op}` | {cell(fss)} | {cell(dd)} | {cell(dss)} | "
                        f"{_ratio_val(fss, dss)} | {_ratio_val(dd, dss)} |"
                    )
            lines.append("")

        if ps.get("assign"):
            lines.append("### Element Assignment (1 element)")
            lines.append("")
            lines.append("| k | m | op | full.dense | full.semisparse | diag.dense | diag.semisparse |")
            lines.append("|---:|---:|:---|---:|---:|---:|---:|")
            for row in ps["assign"]:
                for op, ops in row["ops"].items():
                    cells = []
                    for alg in ("full.dense", "full.semisparse", "diagonal.dense", "diagonal.semisparse"):
                        e = ops.get(alg, {})
                        cells.append(f"skip ({e['nblocks']:,})" if "skipped" in e
                                     else _fmt_us(e.get("median_us")))
                    lines.append(f"| {row['k']} | {row['m']} | `{op}` | " + " | ".join(cells) + " |")
            lines.append("")

    # 3. plain_linalg
    if "plain_linalg" in data["suites"]:
        pl = data["suites"]["plain_linalg"]
        lines.append("## 3. Plain `(k, m)` SoA Linear Algebra")
        lines.append("")
        sizes_str = ", ".join(f"`{op}` {n}×{n}" for op, n in pl["op_sizes"].items())
        lines.append(f"Matrix sizes: {sizes_str}")
        lines.append("")
        lines.append("| k | m | op | full.dense | full.semisparse | diag.dense | diag.semisparse | fss / dss | fd / dd | dd / dss |")
        lines.append("|---:|---:|:---|---:|---:|---:|---:|---:|---:|---:|")
        for row in pl["cases"]:
            k, m = row["k"], row["m"]
            for op, ops in row["ops"].items():
                fd, fss, dd, dss = (ops.get(a, {}) for a in ALGEBRAS)
                def cell(e):
                    return f"skip ({e['nblocks']:,})" if "skipped" in e else _fmt_us(e.get("median_us"))
                lines.append(
                    f"| {k} | {m} | `{op}` | {cell(fd)} | {cell(fss)} | {cell(dd)} | {cell(dss)} | "
                    f"{_ratio_val(fss, dss)} | {_ratio_val(fd, dd)} | {_ratio_val(dd, dss)} |"
                )
        lines.append("")

    # 4. plain_rom
    if "plain_rom" in data["suites"]:
        pr = data["suites"]["plain_rom"]
        lines.append(f"## 4. Plain `(k, m)` Unified `rom_eval` (`N_soa={pr['N_soa']}, T_soa={pr['T_soa']}, T_oti={pr['T_oti']}`)")
        lines.append("")
        lines.append("| k | m | case | full.dense | full.semisparse | diag.dense | diag.semisparse | fss / dss | fd / dd |")
        lines.append("|---:|---:|:---|---:|---:|---:|---:|---:|---:|")
        for row in pr["cases"]:
            k, m = row["k"], row["m"]
            for op, ops in row["ops"].items():
                fd, fss, dd, dss = (ops.get(a, {}) for a in ALGEBRAS)
                def cell(e):
                    return f"skip ({e['nblocks']:,})" if "skipped" in e else _fmt_us(e.get("median_us"))
                lines.append(
                    f"| {k} | {m} | `{op}` | {cell(fd)} | {cell(fss)} | {cell(dd)} | {cell(dss)} | "
                    f"{_ratio_val(fss, dss)} | {_ratio_val(fd, dd)} |"
                )
        lines.append("")

    # 5. convert
    if "convert" in data["suites"]:
        cv = data["suites"]["convert"]
        lines.append(f"## 5. Full ↔ Diagonal Conversions (`SoA N={cv['N']}`)")
        lines.append("")
        lines.append("| k | m | conversion | scalar | SoA |")
        lines.append("|---:|---:|:---|---:|---:|")
        for row in cv["cases"]:
            for name in row["scalar"]:
                lines.append(
                    f"| {row['k']} | {row['m']} | `{name}` | "
                    f"{_fmt_us(row['scalar'][name]['median_us'])} | {_fmt_us(row['soa'][name]['median_us'])} |"
                )
        lines.append("")

    # 6. fem
    if "fem" in data["suites"]:
        lines.append("## 6. End-to-End `fem_twc.py`")
        lines.append("")
        lines.append("Timings are warm medians (5 runs after 1 cold warmup); `cold wall` captures the first call in a fresh subprocess.")
        lines.append("")
        lines.append("| mesh | order | k | algebra | cold wall (s) | warm wall (s) | K_asm (s) | f_asm (s) | tocsr (s) | solve (s) | peak RSS (MiB) |")
        lines.append("|:---:|---:|---:|:---|---:|---:|---:|---:|---:|---:|---:|")
        for row in data["suites"]["fem"]["cases"]:
            mesh = f"{row['ndivs'][0]}×{row['ndivs'][1]}"
            for alg, r in row["results"].items():
                t = r["timings"]
                cold_w = r.get("cold_wall_s", r["wall_s"])
                lines.append(
                    f"| {mesh} | {row['order']} | {row['k']} | `{alg}` | {cold_w:.4f} | {r['wall_s']:.4f} | "
                    f"{t.get('assembly_K', 0.0):.4f} | {t.get('assembly_f', 0.0):.4f} | "
                    f"{t.get('tocsr', 0.0):.4f} | {t.get('solve', 0.0):.4f} | {r['rss_mib']:.1f} |"
                )
        lines.append("")

    # 7. equiv_pure
    if "equiv_pure" in data["suites"]:
        ep = data["suites"]["equiv_pure"]
        lines.append("## 7. Equivalent Mode 1: Exact Same `k·m` Pure Univariate Derivatives")
        lines.append("")
        lines.append("Compares **1× diagonal `(k, m)`** against **`k×` independent `full (1, m)`** runs (identical mathematical output) and **1× joint `full (k, m)`**.")
        lines.append("")
        for sec, title in (("scalar", "Scalar"), ("soa", f"SoA (N={ep['N_soa']})"), ("linalg", "Linear Algebra")):
            lines.append(f"### 7.{ {'scalar':1,'soa':2,'linalg':3}[sec] } {title}")
            lines.append("")
            lines.append("| k | m | op | dd (1×) | dss (1×) | fd (k×1) | fss (k×1) | fd (1×) | fss (1×) | fss k×1 / dss | fd k×1 / dd |")
            lines.append("|---:|---:|:---|---:|---:|---:|---:|---:|---:|---:|---:|")
            for row in ep[sec]:
                for op, o in row["ops"].items():
                    def cell(e):
                        if not e:
                            return "—"
                        return f"skip ({e['nblocks']:,})" if "skipped" in e else _fmt_us(e.get("median_us"))
                    lines.append(
                        f"| {row['k']} | {row['m']} | `{op}` | {cell(o.get('diagonal.dense_1x'))} | "
                        f"{cell(o.get('diagonal.semisparse_1x'))} | {cell(o.get('full.dense_kx1'))} | "
                        f"{cell(o.get('full.semisparse_kx1'))} | {cell(o.get('full.dense_1x'))} | "
                        f"{cell(o.get('full.semisparse_1x'))} | "
                        f"{_ratio_val(o.get('full.semisparse_kx1'), o.get('diagonal.semisparse_1x'))} | "
                        f"{_ratio_val(o.get('full.dense_kx1'), o.get('diagonal.dense_1x'))} |"
                    )
            lines.append("")

        lines.append("### 7.4 FEM TWC Equivalent (1× `k`-param diag vs `k×` 1-param full)")
        lines.append("")
        lines.append("Values are warm median `compute_s` (5 runs after 1 cold warmup, excluding GMSH mesh generation).")
        lines.append("")
        lines.append("| mesh | order | k | dd 1× (s) | dss 1× (s) | fd k×1 (s) | fss k×1 (s) | fd 1× (s) | fss 1× (s) | fss k×1 / dss | fd k×1 / dd |")
        lines.append("|:---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|")
        for row in ep["fem"]:
            r = row["results"]
            mesh = f"{row['ndivs'][0]}×{row['ndivs'][1]}"
            lines.append(
                f"| {mesh} | {row['order']} | {row['k']} | "
                f"{r['diagonal.dense_1x']['compute_s']:.4f} | {r['diagonal.semisparse_1x']['compute_s']:.4f} | "
                f"{r['full.dense_kx1']['compute_s']:.4f} | {r['full.semisparse_kx1']['compute_s']:.4f} | "
                f"{r['full.dense_1x']['compute_s']:.4f} | {r['full.semisparse_1x']['compute_s']:.4f} | "
                f"{_fmt_ratio(r['full.semisparse_kx1']['compute_s'], r['diagonal.semisparse_1x']['compute_s'])} | "
                f"{_fmt_ratio(r['full.dense_kx1']['compute_s'], r['diagonal.dense_1x']['compute_s'])} |"
            )
        lines.append("")

    # 8. equiv_count
    if "equiv_count" in data["suites"]:
        ec = data["suites"]["equiv_count"]
        lines.append("## 8. Equivalent Mode 2: Matched Total Derivative Count (`D_diag ≈ D_full`)")
        lines.append("")
        for sec, title, unit_key, unit_lbl in (
            ("scalar", "Scalar", "ns_per_deriv", "ns/deriv"),
            ("soa", f"SoA (N={ec['N_soa']})", "ns_per_deriv", "ns/deriv"),
            ("linalg", "Linear Algebra", "us_per_deriv", "us/deriv"),
        ):
            lines.append(f"### 8.{ {'scalar':1,'soa':2,'linalg':3}[sec] } {title} (Normalized `{unit_lbl}`)")
            lines.append("")
            lines.append(f"| m | k_full (D) | k_diag (D) | op | fd ({unit_lbl}) | fss ({unit_lbl}) | dd ({unit_lbl}) | dss ({unit_lbl}) | fss / dss | fd / dd |")
            lines.append("|---:|---:|---:|:---|---:|---:|---:|---:|---:|---:|")
            for row in ec["cases"]:
                flbl = f"{row['k_full']} ({row['D_full']})"
                dlbl = f"{row['k_diag']} ({row['D_diag']})"
                for op, o in row[sec].items():
                    def cell(e):
                        if not e or "skipped" in e:
                            return "skip"
                        return f"{e[unit_key]:.2f}"
                    fd, fss, dd, dss = (o.get(a, {}) for a in ALGEBRAS)
                    lines.append(
                        f"| {row['m']} | {flbl} | {dlbl} | `{op}` | "
                        f"{cell(fd)} | {cell(fss)} | {cell(dd)} | {cell(dss)} | "
                        f"{_ratio_val(fss, dss, unit_key)} | {_ratio_val(fd, dd, unit_key)} |"
                    )
            lines.append("")

    # 9. mt
    if "mt" in data["suites"]:
        mt = data["suites"]["mt"]
        tlist = [str(t) for t in mt["threads"]]
        lines.append("## 9. Multi-Thread Scaling (`OPENBLAS_NUM_THREADS=1`)")
        lines.append("")
        hdr = "| algebra | workload | " + " | ".join(f"{t}T" for t in tlist) + f" | speedup ({tlist[-1]}T/1T) |"
        sep = "|:---|:---| " + " | ".join("---:" for _ in tlist) + " |---:|"
        lines.append(hdr)
        lines.append(sep)
        for alg in ALGEBRAS:
            wkeys = list(mt["data"][alg][tlist[0]].keys())
            for wk in wkeys:
                vals = [mt["data"][alg][t].get(wk, {}) for t in tlist]
                if "skipped" in vals[0]:
                    continue
                cells = [_fmt_us(v.get("median_us")) for v in vals]
                lines.append(f"| `{alg}` | `{wk}` | " + " | ".join(cells) + f" | {_ratio_val(vals[0], vals[-1])} |")
        lines.append("")

    return "\n".join(lines)


# ---------------------------------------------------------------------------
# CLI
# ---------------------------------------------------------------------------

def main(argv: list[str] | None = None) -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--suites", default="all", help=f"Comma-separated subset of: {','.join(ALL_SUITES)}")
    parser.add_argument("--quick", action="store_true", help="Run reduced quick smoke benchmark")
    parser.add_argument("--threads", type=int, default=1, help="OMP_NUM_THREADS for spawned suites")
    parser.add_argument("--json", type=Path, default=None, help="Output JSON path")
    parser.add_argument("--report", type=Path, default=None, help="Output Markdown report path")
    parser.add_argument("--worker", nargs="+", default=None, help=argparse.SUPPRESS)
    args = parser.parse_args(argv)

    if args.worker is not None:
        wtype = args.worker[0]
        if wtype == "fem":
            _, alg, nr, nt, order, pert, q = args.worker
            res = _worker_fem(alg, int(nr), int(nt), int(order), pert == "1", q == "1")
        elif wtype == "fem_equiv":
            _, alg, nr, nt, order, k, mode, q = args.worker
            res = _worker_fem_equiv(alg, int(nr), int(nt), int(order), int(k), mode, q == "1")
        elif wtype == "mt":
            _, alg, q = args.worker
            res = _worker_mt(alg, q == "1")
        else:
            raise ValueError(f"Unknown worker: {wtype}")
        print(json.dumps(res), flush=True)
        return

    os.environ["OMP_NUM_THREADS"] = str(args.threads)
    os.environ["OPENBLAS_NUM_THREADS"] = "1"
    os.environ["VECLIB_MAXIMUM_THREADS"] = "1"

    selected = list(ALL_SUITES) if args.suites == "all" else [s.strip() for s in args.suites.split(",") if s.strip()]
    for s in selected:
        if s not in ALL_SUITES:
            raise ValueError(f"Unknown suite {s!r}; expected subset of {ALL_SUITES}")

    t_start = time.perf_counter()
    data: dict[str, Any] = {
        "meta": _host_info(),
        "threads": args.threads,
        "quick": args.quick,
        "suites": {},
    }

    for s in selected:
        if s == "plain_scalar":
            data["suites"][s] = suite_plain_scalar(quick=args.quick)
        elif s == "plain_soa":
            data["suites"][s] = suite_plain_soa(quick=args.quick)
        elif s == "plain_linalg":
            data["suites"][s] = suite_plain_linalg(quick=args.quick)
        elif s == "plain_rom":
            data["suites"][s] = suite_plain_rom(quick=args.quick)
        elif s == "convert":
            data["suites"][s] = suite_convert(quick=args.quick)
        elif s == "fem":
            data["suites"][s] = suite_fem(quick=args.quick, threads=args.threads)
        elif s == "equiv_pure":
            data["suites"][s] = suite_equiv_pure(quick=args.quick, threads=args.threads)
        elif s == "equiv_count":
            data["suites"][s] = suite_equiv_count(quick=args.quick)
        elif s == "mt":
            data["suites"][s] = suite_mt(quick=args.quick)

    total_s = time.perf_counter() - t_start
    data["total_elapsed_s"] = total_s
    print(f"[done] total elapsed: {total_s:.2f} s", flush=True)

    if args.json is not None:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(data, indent=2) + "\n")
        print(f"[wrote] {args.json}", flush=True)

    md = build_markdown(data)
    if args.report is not None:
        args.report.parent.mkdir(parents=True, exist_ok=True)
        args.report.write_text(md + "\n")
        print(f"[wrote] {args.report}", flush=True)
    elif args.json is None:
        print("\n" + md)


if __name__ == "__main__":
    main()
