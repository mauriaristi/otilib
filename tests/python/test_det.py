"""
Check ``det`` of ``pyoti.full.dense`` and ``pyoti.full.semisparse`` for matrices of 4x4 and larger, where
it goes through the real LU factors.

The oracle is the exact determinant of integer matrices: small blocks by expansion over subsets of columns,
combined into larger matrices by integer row and column operations that keep the determinant.
"""

import itertools
import os
import subprocess
import sys

import numpy as np
import pytest

import pyoti.full.dense as fd
import pyoti.full.semisparse as fs

MODULES = {"full.dense": fd, "full.semisparse": fs}


# ********************************************************************************************************
def _mul(x, y, order):
    """
    Multiply two truncated polynomials.

    Parameters
    ----------
    x, y : dict
        Sorted direction tuple to coefficient.
    order : int
        Truncation order.

    Returns
    -------
    dict
        Product.
    """

    out = {}

    for (dx, cx), (dy, cy) in itertools.product(x.items(), y.items()):

        if len(dx) + len(dy) <= order:
            d = tuple(sorted(dx + dy))
            out[d] = out.get(d, 0) + cx * cy
        # end if

    # end for

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _exact_det(coeffs, order):
    """
    Exact determinant of a small integer matrix, expanded over subsets of columns.

    Parameters
    ----------
    coeffs : dict
        Direction tuple to ``(n, n)`` integer array.
    order : int
        Truncation order.

    Returns
    -------
    dict
        Direction tuple to integer.
    """

    n = coeffs[()].shape[0]
    minors = {(): {(): 1}}

    for i in range(n):

        new = {}

        for cols, minor in minors.items():

            for j in set(range(n)) - set(cols):

                sign = (-1) ** sum(c > j for c in cols)
                entry = {d: sign * int(c[i, j]) for d, c in coeffs.items() if c[i, j]}
                total = new.setdefault(tuple(sorted(cols + (j,))), {})

                for d, c in _mul(minor, entry, order).items():
                    total[d] = total.get(d, 0) + c
                # end for

            # end for

        # end for

        minors = new

    # end for

    return minors[tuple(range(n))]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _case(sizes, bases, order, act, ill, seed):
    """
    Build an integer matrix and its exact determinant.

    Parameters
    ----------
    sizes : tuple of int
        Sizes of the diagonal blocks.
    bases : tuple of int
        Bases.
    order : int
        Truncation order.
    act : int
        Highest order with nonzero coefficients.
    ill : bool
        Make the real part ill-conditioned (condition number above 1e4).
    seed : int
        Random seed.

    Returns
    -------
    tuple
        Coefficients (direction tuple to array) and determinant (direction tuple to integer).
    """

    rng = np.random.default_rng(seed)
    n = sum(sizes)
    dirs = [d for p in range(act + 1) for d in itertools.combinations_with_replacement(bases, p)]
    full = {d: np.zeros((n, n), dtype=np.int64) for d in dirs}
    det = {(): 1}
    at = 0

    for size in sizes:

        block = {d: rng.integers(-3, 4, (size, size)) for d in dirs}
        block[()] = block[()] + np.diag(rng.choice([-9, 9], size))

        if ill and at == 0:
            block[()][:, 0] = 1000 * block[()][:, 1]
            block[()][0, 0] += 1
        # end if

        det = _mul(det, _exact_det(block, order), order)

        for d in dirs:
            full[d][at:at + size, at:at + size] = block[d]
        # end for

        at += size

    # end for

    # Adding a row to the next, or a column to the previous one, keeps the determinant.
    for d in dirs:
        full[d][1::2] += full[d][0::2][:n // 2]
        full[d][:, 0::2][:, :n // 2] += full[d][:, 1::2]
    # end for

    return full, det

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _build(mod, coeffs, order):
    """
    Build an array from its coefficients.

    Parameters
    ----------
    mod : module
        Algebra module.
    coeffs : dict
        Direction tuple to real array.
    order : int
        Truncation order.

    Returns
    -------
    array
        SoA array.
    """

    a = mod.array(coeffs[()].astype(float))

    for d, c in coeffs.items():

        if d:
            a = a + c.astype(float) * mod.e(list(d), order=order)
        # end if

    # end for

    return a

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _check(x, coeffs, det, bases, order, tol):
    """
    Compare a determinant with the exact one, coefficient by coefficient.

    Parameters
    ----------
    x : number
        Computed determinant.
    coeffs : dict
        Coefficients of the matrix.
    det : dict
        Exact determinant.
    bases : tuple of int
        Bases.
    order : int
        Truncation order.
    tol : float
        Tolerance relative to the largest term of each order: a term of order p has the size of
        ``det(A0) r^p``, with ``r`` the size of ``A0^-1 A_d``, and the terms can cancel.

    Returns
    -------
    None
    """

    size = {d: np.linalg.norm(np.linalg.solve(coeffs[()], c), 1) for d, c in coeffs.items() if d}
    r = max(s ** (1.0 / len(d)) for d, s in size.items())

    for p in range(order + 1):

        dirs = list(itertools.combinations_with_replacement(bases, p))
        got = np.array([float(x.get_im(list(d))) if d else float(x.real) for d in dirs])
        want = np.array([float(det.get(d, 0)) for d in dirs])

        scale = max(np.abs(want).max(), abs(det[()]) * r ** p)

        assert np.abs(got - want).max() <= tol * scale, p

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod", MODULES.values(), ids=MODULES.keys())
@pytest.mark.parametrize("ill", [False, True], ids=["well", "ill"])
@pytest.mark.parametrize("bases, order, act", [((2,), 1, 1), ((2,), 2, 2), ((1,), 6, 1), ((3,), 5, 5),
                                               ((1, 3), 1, 1), ((1, 4), 2, 2), ((1, 2), 4, 2),
                                               ((1, 2, 5), 3, 3), ((1, 2, 5), 3, 1), ((2, 3, 4, 7), 2, 2),
                                               ((2, 3, 4, 7), 2, 1), ((1, 2, 3, 4, 5), 1, 1)])
@pytest.mark.parametrize("sizes", [(4,), (5,), (4, 4), (5, 4, 4, 4), (4,) * 8])
def test_det_exact_integers(mod, sizes, bases, order, act, ill):
    """
    The determinant matches the exact one for every order, set of bases and active order.
    """

    coeffs, det = _case(sizes, bases, order, act, ill, 17 * sum(sizes) + order)
    cond = np.linalg.cond(coeffs[()], 1)

    assert cond > 1e4 if ill else cond < 1e3

    _check(mod.det(_build(mod, coeffs, order)), coeffs, det, bases, order, 1e-10 if ill else 1e-13)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod", MODULES.values(), ids=MODULES.keys())
def test_det_layouts_and_stacks(mod):
    """
    Transposed, reversed and stacked matrices give the determinants of their contiguous copies.
    """

    bases, order = (1, 2, 5), 3
    cases = [_case((4, 4), bases, order, order, ill, s) for s, ill in enumerate((False, True, False))]
    mats = [_build(mod, c, order) for c, _ in cases]
    stack = mod.det(_build(mod, {d: np.stack([c[d] for c, _ in cases]) for d in cases[0][0]}, order))

    for i, (a, (c, det)) in enumerate(zip(mats, cases)):

        _check(mod.det(a.T), c, det, bases, order, 1e-10)
        _check(mod.det(a[::-1, ::-1]), c, det, bases, order, 1e-10)
        _check(stack[i], c, det, bases, order, 1e-10)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.skipif("OTI_SS_TABLE_CACHE_MB" in os.environ, reason="runs in the child process")
def test_det_without_product_tables():
    """
    The same results when the products of directions are ranked instead of looked up.
    """

    env = dict(os.environ, OTI_SS_TABLE_CACHE_MB="0")
    args = [sys.executable, "-m", "pytest", "-q", "-p", "no:cacheprovider", __file__, "-k", "exact or stacks"]
    out = subprocess.run(args, env=env, capture_output=True, text=True, timeout=300)

    assert out.returncode == 0, out.stdout[-2000:]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod", MODULES.values(), ids=MODULES.keys())
@pytest.mark.parametrize("n", [4, 9])
def test_det_nonfinite_and_singular(mod, n):
    """
    A NaN in one direction stays out of the others, and a singular real part raises.
    """

    rng = np.random.default_rng(n)
    a0 = rng.random((n, n)) + n * np.eye(n)
    im = {b: rng.random((n, n)) for b in (1, 2, 3, 4)}
    a = mod.array(a0) + sum(c * mod.e(b, order=2) for b, c in im.items())
    want = mod.det(a)
    im[2][0, 1] = np.nan
    got = mod.det(mod.array(a0) + sum(c * mod.e(b, order=2) for b, c in im.items()))

    assert got.real == want.real
    assert np.isnan(got.get_im([2])) and np.isnan(got.get_im([2, 3]))

    for d in ([1], [3], [4], [1, 1], [1, 3], [4, 4]):
        np.testing.assert_allclose(got.get_im(d), want.get_im(d), rtol=1e-10)
    # end for

    a0[1] = a0[0] = 0.0

    with pytest.raises(np.linalg.LinAlgError):
        mod.det(mod.array(a0) + im[1] * mod.e(1, order=2))
    # end with

# end function
# --------------------------------------------------------------------------------------------------------
