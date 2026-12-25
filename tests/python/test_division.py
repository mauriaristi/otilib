"""
Check division of the SoA arrays of ``pyoti.full.dense`` and ``pyoti.full.semisparse``, which solve
``b q = a`` order by order, and division of the ``pyoti.diagonal`` scalars by a real number.

The reference is the product, ``q * b == a``, and the scalar division of each element.
"""

import operator
import os
import subprocess
import sys
from itertools import combinations_with_replacement

import numpy as np
import pytest

import pyoti.diagonal.dense as dd
import pyoti.diagonal.semisparse as dg
import pyoti.full.dense as fd
import pyoti.full.semisparse as fs

FULL = {"full.dense": fd, "full.semisparse": fs}
DIAGONAL = {"diagonal.dense": dd, "diagonal.semisparse": dg}
SIZES = [(1, 1), (1, 8), (2, 6), (3, 4), (4, 2), (5, 3), (12, 2)]
PAIRS = {
    "same": ((1, 2, 3), (1, 2, 3)),
    "divisor_subset": ((1, 2, 3), (2,)),
    "numerator_subset": ((3,), (1, 2, 3)),
    "disjoint": ((1, 4), (2, 6)),
    "interleaved": ((1, 3, 5), (2, 3, 6)),
}

THREADS = """
import hashlib, sys
import numpy as np
import pyoti.full.dense as fd, pyoti.full.semisparse as fs
rng = np.random.default_rng(5)
for mod in (fd, fs):
    x = [mod.array(rng.random(30001) + 1.0) for _ in range(2)]
    for i in range(2):
        for b in (1, 2, 4):
            x[i] = x[i] + rng.random(30001) * mod.e(b, order=3)
        x[i] = x[i] * x[i]
    real = mod.array(rng.random(30001) + 1.0)
    for q in (x[0] / x[1], 1.0 / x[1], (mod.e(4, order=3) + 2.0) / x[1], x[0] / real):
        h = hashlib.sha256(np.array(q.real).tobytes())
        for d in ([1], [4], [1, 2], [2, 4, 4], [4, 4, 4]):
            h.update(np.array(q.get_im(d).real).tobytes())
        print(h.hexdigest())
"""


# ********************************************************************************************************
def _make(mod, bases, order, shape, seed, real=0.0):
    """
    Build an array with random coefficients in every direction of the given bases.

    Parameters
    ----------
    mod : module
        Algebra module.
    bases : sequence of int
        Active bases.
    order : int
        Truncation order.
    shape : tuple of int
        Element shape.
    seed : int
        Seed of the random numbers.
    real : float
        Added to the real part, which lies in [-0.5, 0.5] before.

    Returns
    -------
    object
        SoA array.
    """

    rng = np.random.default_rng(seed)
    x = mod.array(rng.random(shape) + 1.0)
    for b in bases:
        x = x + (rng.random(shape) - 0.5) * mod.e(b, order=order)
    y = x
    for _ in range(order - 1):
        y = y * x
    return y - np.array(y.real) + (rng.random(shape) - 0.5 + real)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _directions(bases, order):
    """
    List every direction of the given bases, the real one included.

    Parameters
    ----------
    bases : iterable of int
        Active bases.
    order : int
        Highest order.

    Returns
    -------
    list of list of int
        Directions as lists of bases.
    """

    bases = sorted(bases)
    return [list(d) for p in range(order + 1) for d in combinations_with_replacement(bases, p)]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _values(x, dirs):
    """
    Return the coefficients of an array or scalar along the given directions.

    Parameters
    ----------
    x : object
        SoA array or scalar.
    dirs : list of list of int
        Directions.

    Returns
    -------
    numpy.ndarray
        One entry of the shape of ``x`` per direction.
    """

    parts = [x.get_im(d) if d else x for d in dirs]
    return np.array([np.array(p.real if hasattr(p, "real") else p) for p in parts])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _check(q, a, b, bases, order, tol=1e-11):
    """
    Check that ``q * b`` gives ``a`` in every direction, relative to the largest quotient.

    Parameters
    ----------
    q, a, b : object
        Quotient, numerator and divisor (arrays, scalars or numbers).
    bases : iterable of int
        Active bases to check.
    order : int
        Highest order to check.
    tol : float
        Tolerance.
    """

    dirs = _directions(bases, order)
    vq = _values(q, dirs)
    back = _values(q * b, dirs)
    ref = _values(a, dirs)
    ref = ref.reshape(ref.shape + (1,) * (back.ndim - ref.ndim))
    assert np.max(np.abs(back - ref)) <= tol * max(1.0, np.max(np.abs(vq)))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(FULL))
@pytest.mark.parametrize("k,order", SIZES)
@pytest.mark.parametrize("shape", [(1,), (3, 4), (300,)])
def test_quotient_solves_the_product(name, k, order, shape):
    """
    Check array / array, number / array and scalar / array for many layouts, with one and several tiles.

    Parameters
    ----------
    name : str
        Module name.
    k, order : int
        Number of bases and truncation order.
    shape : tuple of int
        Element shape.
    """

    mod, bases = FULL[name], range(1, k + 1)
    a, b = _make(mod, bases, order, shape, 1), _make(mod, bases, order, shape, 2, 2.0)
    z = 1.5 + mod.e(k, order=order)
    _check(a / b, a, b, bases, order)
    _check(z / b, z, b, bases, order)
    _check(-3.0 / b, mod.array(np.full(shape, -3.0)), b, bases, order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(FULL))
@pytest.mark.parametrize("pair", list(PAIRS))
@pytest.mark.parametrize("kind", ["compact", "strided"])
def test_quotient_with_different_bases(name, pair, kind):
    """
    Check operands whose bases differ, against the scalar division of each element.

    Parameters
    ----------
    name : str
        Module name.
    pair : str
        Key of ``PAIRS``.
    kind : str
        "compact" arrays, or "strided" views of every other element.
    """

    mod, (ba, bb) = FULL[name], PAIRS[pair]
    a, b = _make(mod, ba, 3, (8,), 3), _make(mod, bb, 3, (8,), 4, 2.0)
    if kind == "strided":
        a, b = a[::2], b[::-2]
    q, union = a / b, sorted(set(ba) | set(bb))
    _check(q, a, b, union, 3)
    dirs = _directions(union, 3)
    ref = np.array([_values(a[i] / b[i], dirs) for i in range(a.shape[0])]).T
    np.testing.assert_allclose(_values(q, dirs), ref, rtol=0, atol=1e-13 * np.max(np.abs(ref)))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(FULL))
@pytest.mark.parametrize("oa,ob", [(4, 2), (2, 4)])
def test_operands_of_different_order(name, oa, ob):
    """
    Check that ``1 / b`` is truncated at the order of ``b``, as in the scalar division.

    Parameters
    ----------
    name : str
        Module name.
    oa, ob : int
        Truncation orders of the numerator and the divisor.
    """

    mod, dirs = FULL[name], _directions((1, 2, 3), 4)
    a, b = _make(mod, (1, 2), oa, (3,), 5), _make(mod, (2, 3), ob, (3,), 6, 2.0)
    for x, y in ((a, b), (a[::2], b[::2])):
        q = x / y
        assert q.order == 4
        ref = np.array([_values(x[i] / y[i], dirs) for i in range(x.shape[0])]).T
        np.testing.assert_allclose(_values(q, dirs), ref, rtol=0, atol=1e-12)
    z = 1.0 + mod.e(1, order=oa)
    ref = np.array([_values(z / b[i], dirs) for i in range(3)]).T
    np.testing.assert_allclose(_values(z / b, dirs), ref, rtol=0, atol=1e-12)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(FULL))
def test_partial_orders_and_real_operands(name):
    """
    Check divisors active only up to order 1, and operands without derivatives.

    Parameters
    ----------
    name : str
        Module name.
    """

    mod, bases = FULL[name], (1, 2, 3)
    a, full = _make(mod, bases, 4, (5,), 7), _make(mod, bases, 4, (5,), 8, 2.0)
    linear = mod.array(np.arange(5) + 1.0) + np.arange(5) * mod.e(2, order=4)
    real = mod.array(np.arange(5) + 3.0)
    _check(a / linear, a, linear, bases, 4)
    _check(linear / full, linear, full, bases, 4)
    _check(real / full, real, full, bases, 4)
    _check(real / linear, real, linear, bases, 4)
    dirs = _directions(bases, 4)
    np.testing.assert_array_equal(_values(a / real, dirs), _values(a, dirs) / np.array(real.real))
    np.testing.assert_array_equal(np.array((real / real).real), np.ones(5))
    np.testing.assert_array_equal(np.array((a / full).real), np.array(a.real) / np.array(full.real))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(FULL))
@pytest.mark.parametrize("size", [5, 300])
def test_real_divisor_clears_the_output(name, size):
    """
    Check that dividing by an array without derivatives writes the zero coefficients too, when the
    output held other values and when the divisor has inactive bases.

    Parameters
    ----------
    name : str
        Module name.
    size : int
        Number of elements, below and above the limit of short runs.
    """

    mod, dirs = FULL[name], _directions((1, 2, 3), 3)
    a = mod.array(np.arange(size) + 1.0) + np.arange(size) * mod.e(3, order=3)
    real = mod.array(np.arange(size) + 3.0)
    wide = real.copy()
    if name == "full.dense":
        wide.reserve(nbases=3, order=3)
    else:
        wide.add_bases([1, 2])
    for b in (real, wide):
        out = _make(mod, (1, 2, 3), 3, (size,), 13)
        mod.div(a, b, out=out)
        np.testing.assert_array_equal(_values(out, dirs), _values(a, dirs) / np.array(real.real))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(FULL))
def test_layouts_broadcasting_and_out(name):
    """
    Check transposed and mixed layouts, broadcasting, ``out=``, in-place division and ``b / b``.

    Parameters
    ----------
    name : str
        Module name.
    """

    mod, bases = FULL[name], (1, 2)
    dirs = _directions(bases, 3)
    a, b = _make(mod, bases, 3, (3, 4), 9), _make(mod, bases, 3, (3, 4), 10, 2.0)
    ref = _values(a / b, dirs)
    scale = 1e-13 * np.max(np.abs(ref))

    def close(x, y):
        np.testing.assert_allclose(x, y, rtol=0, atol=scale)

    close(_values(a.T / b.T, dirs), ref.transpose(0, 2, 1))
    close(_values(a.T.copy() / b.T, dirs), ref.transpose(0, 2, 1))
    close(_values(a[:, ::-1] / b[:, ::-1], dirs), ref[:, :, ::-1])
    close(_values(a[:1] / b, dirs)[:, 0], ref[:, 0])
    close(_values(a / b[1:2], dirs)[:, 1], ref[:, 1])

    for target in ("new", "a", "b"):
        x, y = a.copy(), b.copy()
        out = {"new": mod.zeros((3, 4)), "a": x, "b": y}[target]
        mod.div(x, y, out=out)
        np.testing.assert_array_equal(_values(out, dirs), ref)
    for x, y, q in ((a, b, ref), (a[::-1], b[::-1], ref[:, ::-1])):
        out = _make(mod, (1, 2, 4), 5, (3, 4), 12)
        mod.div(x, y, out=out)
        full = _directions((1, 2, 4), 5)
        close(_values(out, dirs), q)
        assert all(np.all(v == 0.0) for d, v in zip(full, _values(out, full)) if d not in dirs)
    x = b.copy()
    mod.div(2.0, x, out=x)
    np.testing.assert_array_equal(_values(x, dirs), _values(2.0 / b, dirs))
    one = _values(b / b, dirs)
    one[0] -= 1.0
    assert np.max(np.abs(one)) < 1e-12

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(FULL))
def test_zeros_and_non_finite_values(name):
    """
    Check division by zero, infinity and NaN: the real part follows NumPy, only the elements concerned
    are affected, and zero derivatives have no minus sign.

    Parameters
    ----------
    name : str
        Module name.
    """

    mod, dirs = FULL[name], _directions((1, 2), 2)
    e1, e2 = mod.e(1, order=2), mod.e(2, order=2)
    va, vb = np.array([1.0, -2.0, 0.0, 3.0, 5.0]), np.array([0.0, np.inf, 0.0, np.nan, 2.0])
    a, b = mod.array(va) + e1 + e2 * e1, mod.array(vb) + 2.0 * e1 + e2

    with np.errstate(all="ignore"):
        real = va / vb
        q = _values(a / b, dirs)
        np.testing.assert_array_equal(q[0], real)
        np.testing.assert_array_equal(np.array((mod.zeros((5,)) / b).real), 0.0 / vb)

    assert not np.isfinite(q[:, 0]).any() and np.isnan(q[:, 3]).all()
    np.testing.assert_array_equal(q[1:, 1], 0.0)
    np.testing.assert_allclose(q[:, 4], _values(a[4] / b[4], dirs), rtol=1e-14)

    for sign in (1.0, -1.0):
        zero = _values(e1 / (mod.array(np.array([2.0 * sign])) + e1 + 0.0 * e2), dirs)
        assert (zero[1:] == 0.0).any() and not np.signbit(zero[1:][zero[1:] == 0.0]).any()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_threads_and_missing_tables_do_not_change_results():
    """
    Check that 1 and 8 threads, and a run without product tables, give the same bits for arrays of
    several chunks.
    """

    outputs = []
    for extra in ({"OMP_NUM_THREADS": "1"}, {"OMP_NUM_THREADS": "8"},
                  {"OMP_NUM_THREADS": "1", "OTI_SS_TABLE_CACHE_MB": "0"}):
        run = subprocess.run([sys.executable, "-c", THREADS], env=dict(os.environ, **extra),
                             capture_output=True, text=True)
        assert run.returncode == 0, run.stderr
        outputs.append(run.stdout)
    assert outputs[0].count("\n") == 8
    assert outputs[1:] == outputs[:1] * 2

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(DIAGONAL))
@pytest.mark.parametrize("make", [float, int, np.float64, np.int64])
def test_diagonal_scalar_over_real_matches_arrays(name, make):
    """
    Check that a diagonal scalar over a real number divides each coefficient, as the arrays do.

    Parameters
    ----------
    name : str
        Module name.
    make : type
        Type of the divisor.
    """

    mod, rng = DIAGONAL[name], np.random.default_rng(11)
    dirs = [[], [1], [3], [1, 1], [3, 3, 3]]
    x = rng.random(50) + mod.array(np.ones(50)) + rng.random(50) * mod.e(1, order=3)
    x = x * (x + rng.random(50) * mod.e(3, order=3))
    differs = False
    for v in (3, 7, 49, -10):
        soa = _values(x / make(v), dirs)
        aos = (x.to_aos() / make(v)).to_soa()
        coeffs = _values(x, dirs)
        np.testing.assert_array_equal(soa, coeffs / v)
        np.testing.assert_array_equal(_values(aos, dirs), soa)
        for i in range(50):
            y = x[i]
            np.testing.assert_array_equal(_values(y / make(v), dirs), soa[:, i])
            y = operator.itruediv(y, make(v))
            np.testing.assert_array_equal(_values(y, dirs), soa[:, i])
        differs = differs or (coeffs / v != coeffs * (1.0 / v)).any()
    assert differs

# end function
# --------------------------------------------------------------------------------------------------------
