"""Basic example of diagonal OTI numbers (pyoti.diagonal.semisparse and pyoti.diagonal.dense).

Diagonal OTI algebras enforce e_i * e_j = 0 for all i != j while keeping pure powers
e_i^p up to the truncation order m. Storage scales linearly as 1 + k * m rather than
combinatorially as C(k + m, m).
"""

from math import comb
import numpy as np
import pyoti.diagonal.semisparse as ds
import pyoti.diagonal.dense as dd
import pyoti.full.dense as fd


def main():
    # ------------------------------------------------------------------
    # 1. Diagonal semi-sparse scalars: sparse/high base labels, linear size
    # ------------------------------------------------------------------
    k, order = 20, 4
    n_diag = 1 + k * order
    n_full = comb(k + order, order)
    print(f"Storage for k={k}, order={order}: diagonal = {n_diag} vs full = {n_full} slots")

    x = 0.5 + ds.e(1, order=order)
    y = 2.0 + ds.e(2, order=order)
    f = ds.sin(x * y)

    print(f"f(0.5, 2.0)   = {f.real:.12f}")
    print(f"df/dx         = {f.get_deriv([1]):.12f}  (exact: {2.0 * np.cos(1.0):.12f})")
    print(f"d^4f/dx^4     = {f.get_deriv([1, 1, 1, 1]):.12f}  (exact: {16.0 * np.sin(1.0):.12f})")
    print(f"d^2f/(dx dy)  = {f.get_deriv([1, 2]):.1f}  (cross-term truncated to 0)")

    # High base labels do not allocate unused bases 1..99 in diagonal.semisparse
    z = 1.0 + ds.e(100, order=order)
    g = ds.exp(z)
    print(f"active bases of exp(1 + e_100): {list(g.get_active_bases())}, dg/dz_100 = {g.get_deriv([100]):.12f}")

    # ------------------------------------------------------------------
    # 2. Diagonal dense SoA arrays: arithmetic, elementary fns, linear solve
    # ------------------------------------------------------------------
    p = dd.array([
        [3.0 + dd.e(1, order=3), 1.0 + dd.e(2, order=3)],
        [1.0,                    4.0 + dd.e(3, order=3)],
    ])
    b = dd.array([1.0, 2.0 + dd.e(1, order=3)])
    A = dd.exp(0.1 * p)
    u = dd.solve(A, b)
    res = dd.matmul(A, u) - b
    print(f"solve residual max |Au - b| = {np.max(np.abs(res.real)):.2e}")
    print(f"du[0]/dx_1    = {u[0].get_deriv([1]):.12f}")
    print(f"d^3u[0]/dx_1^3 = {u[0].get_deriv([1, 1, 1]):.12f}")

    # ------------------------------------------------------------------
    # 3. Closed-form conversions between diagonal and full OTI types
    # ------------------------------------------------------------------
    # Lossless embedding: diagonal -> full (all cross-terms are zero)
    f_full = f.to_dense()
    print(f"roundtrip pure d^4f/dx^4 diff = {abs(f_full.get_deriv([1, 1, 1, 1]) - f.get_deriv([1, 1, 1, 1])):.2e}")

    # Projection: full -> diagonal (keeps pure terms, drops mixed cross-terms)
    xf = 0.5 + fd.e(1, order=order)
    yf = 2.0 + fd.e(2, order=order)
    f_mixed = fd.sin(xf * yf)
    f_proj_ds = ds.dssotinum.from_dense(f_mixed)
    print(
        f"full mixed d^2f/(dx dy) = {f_mixed.get_deriv([1, 2]):.6f}, "
        f"projected diag = {f_proj_ds.get_deriv([1, 2]):.1f}"
    )

    # Array conversions: full.dense omat -> diagonal.dense domat / diagonal.semisparse oarrdss
    A_full = dd.domat.to_dense(A)
    A_dd = dd.domat.from_dense(A_full)
    A_ds = ds.oarrdss.from_dense(A_full)
    print(
        f"array conversion real max diff: domat={np.max(np.abs(A_dd.real - A.real)):.2e}, "
        f"oarrdss={np.max(np.abs(A_ds.real - A.real)):.2e}"
    )


if __name__ == "__main__":
    main()
