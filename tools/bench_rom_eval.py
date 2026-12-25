#!/usr/bin/env python3
"""Comprehensive benchmark for rom_eval* (baseline vs unified C-backed rom_eval).

Covers all 9 evaluation categories from PLAN-rom_eval-optim.md:
  1. Scalar F x 1 real point
  2. Scalar F x 1-D / 2-D / 3-D real point arrays
  3. Array F x 1 real point
  4. Array F x real point arrays (outer & elementwise)
  5. Scalar F x 1 OTI point (pure & mixed real+OTI)
  6. Scalar F x array of OTI points
  7. Array F x 1 OTI point
  8. Array F x array of OTI points (outer & elementwise)
  9. Pruned subset (k_F=10, p=4 evaluated on only 2 active bases)

Automatically detects whether the module exposes the legacy API (`rom_eval_array` /
`rom_eval_object`) or the unified `rom_eval(bases, deltas, mode=..., order=...)` API.
"""

from __future__ import annotations

import argparse
import importlib
import json
import math
import os
import statistics
import subprocess
import sys
import time
from pathlib import Path

import numpy as np


def _bench(fn, warmup: int = 3, repeats: int = 5) -> dict:
    for _ in range(warmup):
        fn()
    times = []
    for _ in range(repeats):
        t0 = time.perf_counter()
        fn()
        times.append((time.perf_counter() - t0) * 1000.0)
    return {
        "median_ms": statistics.median(times),
        "min_ms": min(times),
        "max_ms": max(times),
    }


def _make_array(mod, alg_name: str, shape: tuple, bases: list[int], order: int, rng, sparse_frac: float = 1.0):
    if alg_name == "sparse":
        ss = importlib.import_module("pyoti.semisparse")
        arr = _make_array(ss, "semisparse", shape, bases, order, rng, sparse_frac=sparse_frac)
        return arr.to_sparse()
    if alg_name == "semisparse":
        arr = mod.zeros(shape, bases=tuple(bases), order=order)
        k = len(bases)
    else:
        k = max(bases)
        arr = mod.zeros(shape, nbases=k, order=order)
    for p in range(order + 1):
        np_dirs = math.comb(k + p - 1, p) if p > 0 else 1
        blk = rng.normal(scale=0.5 / (1.0 + p), size=(np_dirs,) + shape)
        if sparse_frac < 1.0 and p > 0:
            mask = rng.random(size=blk.shape) < sparse_frac
            blk *= mask
        mod._set_order_blocks(arr, p, blk)
    return arr


def _make_scalar(mod, alg_name: str, bases: list[int], order: int, rng):
    arr = _make_array(mod, alg_name, (1,), bases, order, rng)
    return arr[0]


def _make_oti_deltas(mod, alg_name: str, nb: int, shape: tuple, d_bases: list[int], d_order: int, rng):
    if shape == ():
        return [_make_scalar(mod, alg_name, d_bases, d_order, rng) for _ in range(nb)]
    return [_make_array(mod, alg_name, shape, d_bases, d_order, rng) for _ in range(nb)]


def _worker_run(alg_name: str, bulk_only: bool) -> dict:
    mod = importlib.import_module(f"pyoti.{alg_name}")
    rng = np.random.default_rng(20261220)
    results: dict[str, dict] = {}

    # Detect legacy vs unified API via scalar class.
    probe_s = _make_scalar(mod, alg_name, [1], 1, rng)
    is_legacy = hasattr(probe_s, "rom_eval_array")

    def run_case(key: str, fn, warmup: int = 3, repeats: int = 5):
        t = _bench(fn, warmup=warmup, repeats=repeats)
        t["mode"] = "legacy" if is_legacy else "unified"
        results[key] = t
        print(f"  [{alg_name:10s}] {key:46s}: {t['median_ms']:9.4f} ms", flush=True)

    # ---- Bulk cases (also used for multi-thread sweep) ----
    bases3 = [1, 2, 3]
    s_34 = _make_scalar(mod, alg_name, bases3, 4, rng)
    d_100k = [rng.uniform(-0.2, 0.2, size=(100_000,)) for _ in bases3]
    if is_legacy:
        run_case("cat2_scalar_real_1d_100k (k3p4)", lambda: s_34.rom_eval_array(bases3, d_100k))
    else:
        run_case("cat2_scalar_real_1d_100k (k3p4)", lambda: s_34.rom_eval(bases3, d_100k))

    a_200 = _make_array(mod, alg_name, (200,), bases3, 4, rng)
    d_1000 = [rng.uniform(-0.2, 0.2, size=(1000,)) for _ in bases3]
    if is_legacy:
        run_case(
            "cat4_arr200_real_1000_outer (k3p4)",
            lambda: [a_200.rom_eval(bases3, [float(d[t]) for d in d_1000]) for t in range(1000)],
            warmup=1,
            repeats=3,
        )
    else:
        run_case("cat4_arr200_real_1000_outer (k3p4)", lambda: a_200.rom_eval(bases3, d_1000, mode="outer"))

    d_bases = [1, 2]
    d_oti_500 = _make_oti_deltas(mod, alg_name, 3, (500,), d_bases, 2, rng)
    if is_legacy:
        run_case(
            "cat6_scalar_oti_500 (k3p4, kd2md2)",
            lambda: [s_34.rom_eval_object(bases3, [d[t] for d in d_oti_500]) for t in range(500)],
            warmup=1,
            repeats=3,
        )
    else:
        run_case("cat6_scalar_oti_500 (k3p4, kd2md2)", lambda: s_34.rom_eval(bases3, d_oti_500))

    bases10 = list(range(1, 11))
    s_104 = _make_scalar(mod, alg_name, bases10, 4, rng)
    sub_b = [2, 7]
    d_sub_10k = [rng.uniform(-0.2, 0.2, size=(10_000,)) for _ in sub_b]
    if is_legacy:
        run_case("cat9_pruned_scalar_real_10k (k10->2, p4)", lambda: s_104.rom_eval_array(sub_b, d_sub_10k))
    else:
        run_case("cat9_pruned_scalar_real_10k (k10->2, p4)", lambda: s_104.rom_eval(sub_b, d_sub_10k))

    if bulk_only:
        return results

    # ---- Category 1: Scalar F x 1 real point ----
    for k, p in [(2, 2), (2, 4), (5, 4), (8, 4), (2, 6)]:
        b = list(range(1, k + 1))
        s = _make_scalar(mod, alg_name, b, p, rng)
        pt = [float(x) for x in rng.uniform(-0.2, 0.2, size=k)]
        run_case(f"cat1_scalar_real_1pt (k{k}p{p})", lambda s=s, b=b, pt=pt: s.rom_eval(b, pt))

    # ---- Category 2: Scalar F x 1-D / 2-D / 3-D real point arrays ----
    for label, shp in [("1d_100", (100,)), ("1d_10k", (10_000,)), ("2d_100x100", (100, 100)), ("3d_20x25x20", (20, 25, 20))]:
        ds = [rng.uniform(-0.2, 0.2, size=shp) for _ in bases3]
        if is_legacy:
            run_case(f"cat2_scalar_real_{label} (k3p4)", lambda ds=ds: s_34.rom_eval_array(bases3, ds))
        else:
            run_case(f"cat2_scalar_real_{label} (k3p4)", lambda ds=ds: s_34.rom_eval(bases3, ds))

    # ---- Category 3: Array F x 1 real point ----
    pt3 = [float(x) for x in rng.uniform(-0.2, 0.2, size=3)]
    for label, shp in [("20", (20,)), ("200", (200,)), ("16x16", (16, 16))]:
        arr = _make_array(mod, alg_name, shp, bases3, 4, rng)
        run_case(f"cat3_arr{label}_real_1pt (k3p4)", lambda arr=arr: arr.rom_eval(bases3, pt3))

    # ---- Category 4: Array F x real point arrays (outer & elementwise) ----
    a_16x16 = _make_array(mod, alg_name, (16, 16), bases3, 4, rng)
    d_100 = [rng.uniform(-0.2, 0.2, size=(100,)) for _ in bases3]
    d_200 = [rng.uniform(-0.2, 0.2, size=(200,)) for _ in bases3]
    if is_legacy:
        run_case(
            "cat4_arr200_real_100_outer (k3p4)",
            lambda: [a_200.rom_eval(bases3, [float(d[t]) for d in d_100]) for t in range(100)],
            warmup=1,
            repeats=3,
        )
        run_case(
            "cat4_arr16x16_real_100_outer (k3p4)",
            lambda: [a_16x16.rom_eval(bases3, [float(d[t]) for d in d_100]) for t in range(100)],
            warmup=1,
            repeats=3,
        )
        run_case(
            "cat4_arr200_real_200_elem (k3p4)",
            lambda: [a_200[i].rom_eval(bases3, [float(d[i]) for d in d_200]) for i in range(200)],
            warmup=1,
            repeats=3,
        )
    else:
        run_case("cat4_arr200_real_100_outer (k3p4)", lambda: a_200.rom_eval(bases3, d_100, mode="outer"))
        run_case("cat4_arr16x16_real_100_outer (k3p4)", lambda: a_16x16.rom_eval(bases3, d_100, mode="outer"))
        run_case("cat4_arr200_real_200_elem (k3p4)", lambda: a_200.rom_eval(bases3, d_200, mode="elementwise"))

    # ---- Category 5: Scalar F x 1 OTI point ----
    o_pt_22 = _make_oti_deltas(mod, alg_name, 3, (), d_bases, 2, rng)
    o_pt_24 = _make_oti_deltas(mod, alg_name, 3, (), d_bases, 4, rng)
    o_pt_mix = [o_pt_22[0], 0.15, o_pt_22[2]]
    for label, pts in [("kd2md2", o_pt_22), ("kd2md4", o_pt_24), ("mixed_real_oti", o_pt_mix)]:
        if is_legacy:
            run_case(f"cat5_scalar_oti_1pt ({label})", lambda pts=pts: s_34.rom_eval_object(bases3, pts))
        else:
            run_case(f"cat5_scalar_oti_1pt ({label})", lambda pts=pts: s_34.rom_eval(bases3, pts))

    # ---- Category 6: Scalar F x array of OTI points ----
    d_oti_100 = _make_oti_deltas(mod, alg_name, 3, (100,), d_bases, 2, rng)
    if is_legacy:
        run_case(
            "cat6_scalar_oti_100 (k3p4, kd2md2)",
            lambda: [s_34.rom_eval_object(bases3, [d[t] for d in d_oti_100]) for t in range(100)],
            warmup=1,
            repeats=3,
        )
    else:
        run_case("cat6_scalar_oti_100 (k3p4, kd2md2)", lambda: s_34.rom_eval(bases3, d_oti_100))

    # ---- Category 7: Array F x 1 OTI point ----
    a_50 = _make_array(mod, alg_name, (50,), bases3, 4, rng)
    if is_legacy:
        run_case(
            "cat7_arr50_oti_1pt (k3p4, kd2md2)",
            lambda: [a_50[i].rom_eval_object(bases3, o_pt_22) for i in range(50)],
            warmup=1,
            repeats=3,
        )
        run_case(
            "cat7_arr200_oti_1pt (k3p4, kd2md2)",
            lambda: [a_200[i].rom_eval_object(bases3, o_pt_22) for i in range(200)],
            warmup=1,
            repeats=3,
        )
    else:
        run_case("cat7_arr50_oti_1pt (k3p4, kd2md2)", lambda: a_50.rom_eval(bases3, o_pt_22))
        run_case("cat7_arr200_oti_1pt (k3p4, kd2md2)", lambda: a_200.rom_eval(bases3, o_pt_22))

    # ---- Category 8: Array F x array of OTI points ----
    a_50_p3 = _make_array(mod, alg_name, (50,), bases3, 3, rng)
    d_oti_50 = _make_oti_deltas(mod, alg_name, 3, (50,), d_bases, 2, rng)
    if is_legacy:
        run_case(
            "cat8_arr50_oti_50_outer (k3p3, kd2md2)",
            lambda: [
                [a_50_p3[i].rom_eval_object(bases3, [d[t] for d in d_oti_50]) for i in range(50)]
                for t in range(50)
            ],
            warmup=1,
            repeats=2,
        )
        run_case(
            "cat8_arr50_oti_50_elem (k3p3, kd2md2)",
            lambda: [a_50_p3[i].rom_eval_object(bases3, [d[i] for d in d_oti_50]) for i in range(50)],
            warmup=1,
            repeats=3,
        )
    else:
        run_case("cat8_arr50_oti_50_outer (k3p3, kd2md2)", lambda: a_50_p3.rom_eval(bases3, d_oti_50, mode="outer"))
        run_case("cat8_arr50_oti_50_elem (k3p3, kd2md2)", lambda: a_50_p3.rom_eval(bases3, d_oti_50, mode="elementwise"))

    # ---- Category 9: Pruned subset (k_F=10, p=4, 1001 blocks -> 2 active bases) ----
    a_104_200 = _make_array(mod, alg_name, (200,), bases10, 4, rng)
    pt2 = [0.11, -0.07]
    o_pt_sub = _make_oti_deltas(mod, alg_name, 2, (), d_bases, 2, rng)
    run_case("cat9_pruned_arr200_real_1pt (k10->2, p4)", lambda: a_104_200.rom_eval(sub_b, pt2), warmup=1, repeats=3)
    if is_legacy:
        run_case("cat9_pruned_scalar_oti_1pt (k10->2, p4)", lambda: s_104.rom_eval_object(sub_b, o_pt_sub), warmup=1, repeats=3)
    else:
        run_case("cat9_pruned_scalar_oti_1pt (k10->2, p4)", lambda: s_104.rom_eval(sub_b, o_pt_sub), warmup=1, repeats=3)

    return results


def _run_child(alg_name: str, omp_threads: int, bulk_only: bool) -> dict:
    env = os.environ.copy()
    env["OMP_NUM_THREADS"] = str(omp_threads)
    env["OPENBLAS_NUM_THREADS"] = "1"
    env["VECLIB_MAXIMUM_THREADS"] = "1"
    cmd = ["caffeinate", "-i", sys.executable, __file__, "--worker", alg_name]
    if bulk_only:
        cmd.append("--bulk-only")
    proc = subprocess.run(cmd, env=env, capture_output=True, text=True, check=True)
    for line in proc.stdout.splitlines():
        if line.startswith("JSON_RESULT:"):
            return json.loads(line[len("JSON_RESULT:"):])
    raise RuntimeError(f"Missing JSON_RESULT from worker:\n{proc.stdout}\n{proc.stderr}")


def _render_md(data: dict, compare: dict | None = None) -> str:
    lines = ["# `rom_eval` Benchmark Report", ""]
    algs = list(data["single_thread"].keys())
    threads = data["threads"]

    if compare is None and len(algs) > 1:
        lines.append("## Single-Threaded Summary (`OMP_NUM_THREADS=1`, Median `ms`)")
        lines.append("")
        lines.append("| Case |" + "".join(f" `{alg}` (`ms`) |" for alg in algs))
        lines.append("|---|" + "".join("---:|" for _ in algs))
        seen_cases: list[str] = []
        for alg in algs:
            for k in data["single_thread"][alg]:
                if k not in seen_cases:
                    seen_cases.append(k)
        for k in seen_cases:
            row = f"| `{k}` |"
            for alg in algs:
                entry = data["single_thread"][alg].get(k)
                row += f" {entry['median_ms']:.4f} |" if entry is not None else " - |"
            lines.append(row)
        lines.append("")

    for alg in algs:
        lines.append(f"## Single-Threaded (`OMP_NUM_THREADS=1`) — `{alg}`")
        lines.append("")
        if compare and alg in compare.get("single_thread", {}):
            lines.append("| Case | Baseline (`ms`) | New (`ms`) | Speedup (`base/new`) |")
            lines.append("|---|---:|---:|---:|")
            base_rows = compare["single_thread"][alg]
            for k, v in data["single_thread"][alg].items():
                new_ms = v["median_ms"]
                base_ms = base_rows.get(k, {}).get("median_ms")
                if base_ms is not None and new_ms > 0:
                    lines.append(f"| `{k}` | {base_ms:.4f} | {new_ms:.4f} | **{base_ms / new_ms:.2f}x** |")
                else:
                    lines.append(f"| `{k}` | - | {new_ms:.4f} | - |")
        else:
            lines.append("| Case | Median (`ms`) | Min (`ms`) | Max (`ms`) | Mode |")
            lines.append("|---|---:|---:|---:|---|")
            for k, v in data["single_thread"][alg].items():
                lines.append(f"| `{k}` | {v['median_ms']:.4f} | {v['min_ms']:.4f} | {v['max_ms']:.4f} | `{v['mode']}` |")
        lines.append("")

    if len(threads) > 1:
        for alg in algs:
            lines.append(f"## Multi-Threaded Bulk Scaling — `{alg}`")
            lines.append("")
            hdr = "| Case | 1T (`ms`) |" + "".join(f" {t}T (`ms` / speedup) |" for t in threads if t > 1)
            sep = "|---|---:|" + "".join("---:|" for t in threads if t > 1)
            lines.append(hdr)
            lines.append(sep)
            mt = data["multithread"][alg]
            for k in mt[str(threads[0])]:
                t1 = mt["1"][k]["median_ms"]
                row = f"| `{k}` | {t1:.4f} |"
                for t in threads:
                    if t == 1:
                        continue
                    tt = mt[str(t)][k]["median_ms"]
                    sp = t1 / tt if tt > 0 else float("nan")
                    row += f" {tt:.4f} (**{sp:.2f}x**) |"
                lines.append(row)
            lines.append("")

    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description="Benchmark rom_eval* across algebras and thread counts.")
    parser.add_argument("--algebras", nargs="+", default=["sparse", "semisparse", "dense"], choices=["semisparse", "dense", "sparse"])
    parser.add_argument("--threads", nargs="+", type=int, default=[1])
    parser.add_argument("--json", type=Path, default=None)
    parser.add_argument("--md", type=Path, default=None)
    parser.add_argument("--compare", type=Path, default=None)
    parser.add_argument("--worker", type=str, default=None)
    parser.add_argument("--bulk-only", action="store_true")
    args = parser.parse_args()

    if args.worker is not None:
        res = _worker_run(args.worker, args.bulk_only)
        print("JSON_RESULT:" + json.dumps(res), flush=True)
        return

    threads = sorted(set(args.threads))
    if 1 not in threads:
        threads = [1] + threads

    out = {"threads": threads, "single_thread": {}, "multithread": {}}
    for alg in args.algebras:
        print(f"\n=== {alg} (1T full 9-category matrix) ===", flush=True)
        out["single_thread"][alg] = _run_child(alg, omp_threads=1, bulk_only=False)
        out["multithread"][alg] = {"1": {k: out["single_thread"][alg][k] for k in (
            "cat2_scalar_real_1d_100k (k3p4)",
            "cat4_arr200_real_1000_outer (k3p4)",
            "cat6_scalar_oti_500 (k3p4, kd2md2)",
            "cat9_pruned_scalar_real_10k (k10->2, p4)",
        )}}
        for t in threads:
            if t == 1:
                continue
            print(f"=== {alg} ({t}T bulk sweep) ===", flush=True)
            out["multithread"][alg][str(t)] = _run_child(alg, omp_threads=t, bulk_only=True)

    compare = json.loads(args.compare.read_text()) if args.compare else None
    md_text = _render_md(out, compare=compare)

    if args.json:
        args.json.parent.mkdir(parents=True, exist_ok=True)
        args.json.write_text(json.dumps(out, indent=2))
    if args.md:
        args.md.parent.mkdir(parents=True, exist_ok=True)
        args.md.write_text(md_text)

    print("\n" + md_text)


if __name__ == "__main__":
    main()
