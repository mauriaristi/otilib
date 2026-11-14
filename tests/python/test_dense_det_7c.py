"""
Phase 7c oracles for pyoti.dense: determinants against sympy, batched linear algebra, Gauss n >= 4.

Written from the specification (PLAN-ndarray.md "det semantics", "Gauss types", Phase 7 7c;
PLAN-ndarray-contracts.md 9.3 / 9.4), not from the implementation. Rows whose feature has not landed
carry ``xfail(strict=True)``: the marker is removed in the same edit as the implementation's milestone
(a strict XPASS fails the run and says so).

* ``det`` against sympy: the exact Taylor coefficients of the symbolic determinant (a
  ``DomainMatrix`` over ZZ[x1..xk], truncated at the order) for n = 1..5, orders 1-3, 2-3 bases, regular
  and exactly singular real parts, both ``singular=`` modes.
* Batched ``matmul`` / ``solve`` / ``inv`` / ``det`` over leading axes against a per-matrix loop (bit for
  bit) and against NumPy on the real part, with empty, broadcast, strided and reversed batches, both
  layouts, and bit-identical results at 1, 2 and N threads (child processes).
* Gauss arrays with n >= 4: ``inv`` / ``det`` / ``solve`` per point against the plain matrix path.
"""

import itertools
import os
import subprocess
import sys

import numpy as np
import pytest

import pyoti.dense as dn

sympy = pytest.importorskip("sympy")
from sympy.polys.matrices import DomainMatrix  # noqa: E402

# ********************************************************************************************************
# Marker of the rows that depend on the open n <= 3 default-mode det question (lead.md).
# --------------------------------------------------------------------------------------------------------

_N3_DECISION = pytest.mark.xfail(strict=False, reason="maintainer decision: det n <= 3 default mode")

_SIZES = (1, 2, 3, 4, 5)
_ORDERS = (1, 2, 3)
_NBASES = (2, 3)


# ********************************************************************************************************
def _monomials(nbases, order):
    """
    List the monomials (sorted tuples of base labels, 1-based) of total degree 1..order.

    Parameters
    ----------
    nbases : int
        Number of bases.
    order : int
        Highest degree.

    Returns
    -------
    list of tuple
        Monomials in increasing degree.
    """

    mons = []

    for degree in range(1, order + 1):

        mons.extend(itertools.combinations_with_replacement(range(1, nbases + 1), degree))

    # end for

    return mons

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _random_entry_terms(rng, nbases, order, nterms):
    """
    Draw a few random imaginary terms of a polynomial entry.

    Parameters
    ----------
    rng : numpy.random.Generator
        Random source.
    nbases : int
        Number of bases.
    order : int
        Highest degree.
    nterms : int
        Number of terms.

    Returns
    -------
    dict
        ``{monomial: integer coefficient}``.
    """

    mons = _monomials(nbases, order)
    terms = {}

    for _ in range(nterms):

        mon = mons[int(rng.integers(len(mons)))]
        terms[mon] = int(rng.integers(-3, 4))

    # end for

    return terms

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _real_part(rng, n, kind):
    """
    Build an integer real part of the requested kind.

    Parameters
    ----------
    rng : numpy.random.Generator
        Random source.
    n : int
        Matrix size.
    kind : str
        ``'regular'``, ``'rank'`` (integer rank n - 1: singular, but LU may leave a rounding pivot),
        ``'zerorow'`` (a zero row: LU meets an exactly zero pivot) or ``'zero'``.

    Returns
    -------
    numpy.ndarray
        Integer ``(n, n)`` matrix.
    """

    if kind == "zero":

        return np.zeros((n, n), dtype=np.int64)

    # end if

    if kind == "zerorow":

        real = rng.integers(-3, 4, size=(n, n))
        real[int(rng.integers(n))] = 0
        return real

    # end if

    if kind == "rank":

        if n == 1:

            return np.zeros((1, 1), dtype=np.int64)

        # end if

        left = rng.integers(-3, 4, size=(n, n - 1))
        right = rng.integers(-3, 4, size=(n - 1, n))
        return left @ right

    # end if

    while True:

        real = rng.integers(-3, 4, size=(n, n)) + 4 * np.eye(n, dtype=np.int64)

        if abs(np.linalg.det(real.astype(float))) > 0.5:

            return real

        # end if

    # end while

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _problem(n, order, nbases, kind, seed):
    """
    Build a random polynomial matrix as sympy data and as a pyoti.dense array.

    Parameters
    ----------
    n : int
        Matrix size.
    order : int
        Truncation order.
    nbases : int
        Number of bases.
    kind : str
        Real part kind (see ``_real_part``).
    seed : int
        Random seed.

    Returns
    -------
    tuple
        ``(omat, expected)`` where ``expected`` maps each monomial (and ``()`` for the real part) to
        the exact coefficient of the truncated symbolic determinant.
    """

    rng = np.random.default_rng(seed)
    real = _real_part(rng, n, kind)
    syms = sympy.symbols("x1:{}".format(nbases + 1))
    fill = {(): real.astype(float)}
    data = []

    for i in range(n):

        row = []

        for j in range(n):

            terms = _random_entry_terms(rng, nbases, order, 2 if n >= 4 else 3)
            expr = sympy.Integer(int(real[i, j]))

            for mon, coef in terms.items():

                expr += coef * sympy.Mul(*[syms[b - 1] for b in mon])
                fill.setdefault(mon, np.zeros((n, n)))[i, j] += coef

            # end for

            row.append(expr)

        # end for

        data.append(row)

    # end for

    matrix = DomainMatrix.from_Matrix(sympy.Matrix(data))
    det_expr = matrix.domain.to_sympy(matrix.det())
    poly = sympy.Poly(det_expr, *syms) if det_expr.free_symbols else None
    expected = {(): float(det_expr.subs({s: 0 for s in syms}))}

    if poly is not None:

        for powers, coef in poly.terms():

            degree = sum(powers)

            if 1 <= degree <= order:

                mon = tuple(b + 1 for b, power in enumerate(powers) for _ in range(power))
                expected[mon] = float(coef)

            # end if

        # end for

    # end if

    arr = _from_coeffs((n, n), nbases, order, fill)
    return arr, expected

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _from_coeffs(shape, nbases, order, coeffs, layout="F"):
    """
    Build a dense array from ``{monomial: ndarray}`` coefficients (``()`` is the real part).

    Parameters
    ----------
    shape : tuple of int
        Array shape.
    nbases : int
        Bases reserved.
    order : int
        Truncation order.
    coeffs : dict
        Coefficient arrays of shape ``shape``.
    layout : str
        ``'F'`` or ``'C'``.

    Returns
    -------
    omat
        The array.
    """

    arr = dn.zeros(shape, nbases=nbases, order=order, layout=layout)

    for mon, values in coeffs.items():

        block = arr.get_block(list(mon) if mon else 0, writeable=True)
        block[...] = values
        del block

    # end for

    return arr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _coeff(value, mon):
    """
    Read one coefficient (a float for a scalar, an array for an array); zero when absent.

    Parameters
    ----------
    value : otinum or omat
        Dense value.
    mon : tuple
        Monomial, ``()`` for the real part.

    Returns
    -------
    float or numpy.ndarray
        The coefficient.
    """

    if isinstance(value, dn.otinum):

        return float(value.real) if not mon else float(value.get_im(list(mon)))

    # end if

    try:

        return np.array(value.get_block(list(mon) if mon else 0))

    except KeyError:

        return np.zeros(value.shape)

    # end try

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_det(result, expected, nbases, order):
    """
    Compare every coefficient of a determinant with the sympy expansion.

    Parameters
    ----------
    result : otinum
        Computed determinant.
    expected : dict
        Exact coefficients (missing monomials are zero).
    nbases : int
        Number of bases.
    order : int
        Truncation order.
    """

    scale = max(1.0, max(abs(v) for v in expected.values()))

    for mon in [()] + _monomials(nbases, order):

        got = _coeff(result, mon)
        want = expected.get(mon, 0.0)
        assert abs(got - want) <= 1e-9 * scale, (mon, got, want)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("nbases", _NBASES)
@pytest.mark.parametrize("order", _ORDERS)
@pytest.mark.parametrize("n", _SIZES)
def test_det_regular_vs_sympy(n, order, nbases):
    """
    The default ``det`` of a regular real part equals the exact symbolic determinant.
    """

    arr, expected = _problem(n, order, nbases, "regular", 1000 * n + 10 * order + nbases)
    _assert_det(dn.det(arr), expected, nbases, order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("nbases", _NBASES)
@pytest.mark.parametrize("order", _ORDERS)
@pytest.mark.parametrize("n", _SIZES)
def test_det_exact_on_regular_matches_lu(n, order, nbases):
    """
    ``singular='exact'`` on a regular matrix equals the LU result (and sympy) to rounding.
    """

    arr, expected = _problem(n, order, nbases, "regular", 2000 * n + 10 * order + nbases)
    lu = dn.det(arr)
    exact = dn.det(arr, singular="exact")
    _assert_det(exact, expected, nbases, order)

    scale = max(1.0, max(abs(v) for v in expected.values()))

    for mon in [()] + _monomials(nbases, order):

        assert abs(_coeff(exact, mon) - _coeff(lu, mon)) <= 1e-9 * scale, mon

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("kind", ("rank", "zerorow", "zero"))
@pytest.mark.parametrize("nbases", _NBASES)
@pytest.mark.parametrize("order", _ORDERS)
@pytest.mark.parametrize("n", _SIZES)
def test_det_exact_singular_vs_sympy(n, order, nbases, kind):
    """
    ``singular='exact'`` returns the polynomial value of an exactly singular real part.
    """

    arr, expected = _problem(n, order, nbases, kind, 3000 * n + 100 * order + 10 * nbases + len(kind))
    result = dn.det(arr, singular="exact")
    assert abs(_coeff(result, ())) <= 1e-9 * max(1.0, max(abs(v) for v in expected.values()))
    _assert_det(result, expected, nbases, order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", [pytest.param(k, marks=_N3_DECISION) if k <= 3 else k for k in _SIZES])
def test_det_singular_default_raises(n):
    """
    The default mode raises LinAlgError on an exactly singular real part, at every size.
    """

    arr, _ = _problem(n, 2, 2, "zerorow", 4000 + n)

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        dn.det(arr)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", [pytest.param(k, marks=_N3_DECISION) if k <= 3 else k for k in _SIZES])
def test_det_singular_error_mode_raises(n):
    """
    ``singular='error'`` is the default behaviour spelled out.
    """

    arr, _ = _problem(n, 2, 2, "zerorow", 4100 + n)

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        dn.det(arr, singular="error")

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_det_diag_e1_one_is_e1():
    """
    ``det(diag(e1, 1)) = e1``: the determinant of a singular real part is a polynomial.
    """

    e1 = dn.e(1, order=2)
    arr = dn.array([[e1, 0.0], [0.0, 1.0]])
    result = dn.det(arr, singular="exact")
    assert _coeff(result, ()) == 0.0
    assert _coeff(result, (1,)) == pytest.approx(1.0, abs=1e-14)
    assert _coeff(result, (1, 1)) == 0.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@_N3_DECISION
def test_det_diag_e1_default_mode_raises():
    """
    The default mode reports the singular real part of ``diag(e1, 1)`` (n = 2: the open n <= 3 question).
    """

    arr = dn.array([[dn.e(1, order=2), 0.0], [0.0, 1.0]])

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        dn.det(arr)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("singular", (None, "error", "exact"))
def test_det_empty_is_one(singular):
    """
    The determinant of a 0 x 0 matrix is 1 in every mode.
    """

    arr = dn.zeros((0, 0), nbases=2, order=2)

    if singular is None:

        result = dn.det(arr)

    else:

        result = dn.det(arr, singular=singular)

    # end if

    assert _coeff(result, ()) == 1.0

    for mon in _monomials(2, 2):

        assert _coeff(result, mon) == 0.0

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", (3, 4))
def test_det_rounding_singular_no_status(n):
    """
    A real part singular only up to rounding gives a tiny pivot, not ``info > 0``: no exception.

    Documented (PLAN-ndarray.md, det semantics): the LU result inherits the conditioning with no status.
    """

    real = (0.1 * np.arange(1, n * n + 1, dtype=float)).reshape(n, n)

    if np.linalg.det(real) == 0.0:

        pytest.skip("this LAPACK factors the matrix to an exactly zero pivot")

    # end if

    coeffs = {(): real, (1,): np.eye(n), (1, 1): np.ones((n, n))}
    arr = _from_coeffs((n, n), 2, 2, coeffs)
    result = dn.det(arr)
    assert abs(_coeff(result, ())) < 1e-9

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _rand_coeffs(rng, shape, nbases, order, regular=False):
    """
    Random coefficients of an array of matrices (a diagonal shift keeps the real parts regular).

    Parameters
    ----------
    rng : numpy.random.Generator
        Random source.
    shape : tuple of int
        Array shape ``(..., n, n)`` or ``(..., n, m)``.
    nbases : int
        Number of bases.
    order : int
        Truncation order.
    regular : bool
        Add ``n I`` to the real part (square shapes only).

    Returns
    -------
    dict
        ``{monomial: ndarray}``.
    """

    coeffs = {(): rng.uniform(-1.0, 1.0, size=shape)}

    if regular:

        coeffs[()] = coeffs[()] + shape[-1] * np.eye(shape[-1])

    # end if

    for mon in _monomials(nbases, order):

        coeffs[mon] = rng.uniform(-1.0, 1.0, size=shape) * 0.5

    # end for

    return coeffs

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _all_coeffs(value):
    """
    Collect every block of an array (or scalar) as ``{monomial: ndarray}``.

    Parameters
    ----------
    value : omat or otinum
        Dense value.

    Returns
    -------
    dict
        Coefficients over the monomials up to the value's order and active bases.
    """

    nact = value.nact if hasattr(value, "nact") else len(value.active_bases)
    return {mon: np.asarray(_coeff(value, mon)) for mon in [()] + _monomials(nact, value.order)}

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _loop_reference(op, a, b, lead_a, lead_b):
    """
    Apply a 2-D operation matrix by matrix over broadcast leading axes.

    Parameters
    ----------
    op : callable
        Two-operand (or one-operand when ``b`` is None) function on 2-D matrices.
    a : omat
        Left operand ``(*lead_a, n, k)``.
    b : omat or None
        Right operand ``(*lead_b, k, m)``.
    lead_a : tuple of int
        Leading shape of ``a``.
    lead_b : tuple of int
        Leading shape of ``b`` (ignored when ``b`` is None).

    Returns
    -------
    dict
        ``{index in the broadcast leading shape: result}``.
    """

    lead = np.broadcast_shapes(lead_a, lead_b) if b is not None else lead_a
    results = {}

    for idx in np.ndindex(*lead):

        ia = tuple(0 if s == 1 else i for i, s in zip(idx[len(idx) - len(lead_a):], lead_a))

        if b is None:

            results[idx] = op(a[ia])

        else:

            ib = tuple(0 if s == 1 else i for i, s in zip(idx[len(idx) - len(lead_b):], lead_b))
            results[idx] = op(a[ia], b[ib])

        # end if

    # end for

    return results

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_bitwise(batched, reference, lead):
    """
    Assert that a batched result equals the per-matrix results bit for bit, coefficient by coefficient.

    Parameters
    ----------
    batched : omat
        Batched result, leading shape ``lead``.
    reference : dict
        Per-matrix results.
    lead : tuple of int
        Leading shape.
    """

    assert tuple(batched.shape[:len(lead)]) == tuple(lead)
    got = _all_coeffs(batched)

    for idx, ref in reference.items():

        want = _all_coeffs(ref)

        for mon in got:

            assert np.array_equal(got[mon][idx], want.get(mon, np.zeros_like(got[mon][idx]))), (idx, mon)

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


_LAYOUTS = ("F", "C")
_BATCH_SHAPES = [(3,), (2, 3), (1, 4), (0,), (2, 0)]


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize("lead", _BATCH_SHAPES)
def test_batched_matmul_vs_loop_and_numpy(lead, layout):
    """
    Batched matmul equals the per-matrix loop bit for bit and NumPy on the real part.
    """

    rng = np.random.default_rng(11)
    n, k, m = 3, 4, 2
    a = _from_coeffs(lead + (n, k), 2, 2, _rand_coeffs(rng, lead + (n, k), 2, 2), layout)
    b = _from_coeffs(lead + (k, m), 2, 2, _rand_coeffs(rng, lead + (k, m), 2, 2), layout)
    res = dn.matmul(a, b)
    assert tuple(res.shape) == lead + (n, m)
    np.testing.assert_allclose(res.real, np.matmul(a.real, b.real), rtol=1e-12, atol=1e-12)
    _assert_bitwise(res, _loop_reference(dn.matmul, a, b, lead, lead), lead)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_batched_matmul_broadcast_leading_axes():
    """
    Leading axes broadcast as NumPy's: ``(m, 1, n, k) @ (p, k, q)`` gives ``(m, p, n, q)``.
    """

    rng = np.random.default_rng(12)
    a = _from_coeffs((2, 1, 3, 4), 2, 2, _rand_coeffs(rng, (2, 1, 3, 4), 2, 2))
    b = _from_coeffs((3, 4, 2), 2, 2, _rand_coeffs(rng, (3, 4, 2), 2, 2))
    res = dn.matmul(a, b)
    assert tuple(res.shape) == (2, 3, 3, 2)
    np.testing.assert_allclose(res.real, np.matmul(a.real, b.real), rtol=1e-12, atol=1e-12)
    _assert_bitwise(res, _loop_reference(dn.matmul, a, b, (2, 1), (3,)), (2, 3))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize("view", ("stride2", "reversed"))
def test_batched_matmul_strided_and_reversed_batches(view, layout):
    """
    A strided or reversed batch axis (a view of a larger array) gives the same results as its copy.
    """

    rng = np.random.default_rng(13)
    big = _from_coeffs((6, 3, 3), 2, 2, _rand_coeffs(rng, (6, 3, 3), 2, 2), layout)
    other = _from_coeffs((3, 3, 3), 2, 2, _rand_coeffs(rng, (3, 3, 3), 2, 2), layout)
    sliced = big[::2] if view == "stride2" else big[:3][::-1]
    res = dn.matmul(sliced, other)
    np.testing.assert_allclose(res.real, np.matmul(sliced.real, other.real), rtol=1e-12, atol=1e-12)
    _assert_bitwise(res, _loop_reference(dn.matmul, sliced, other, (3,), (3,)), (3,))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize("lead", _BATCH_SHAPES)
def test_batched_solve_vs_loop_and_numpy(lead, layout):
    """
    Batched solve equals the per-matrix loop bit for bit and NumPy on the real part.
    """

    rng = np.random.default_rng(21)
    n, m = 4, 2
    k = _from_coeffs(lead + (n, n), 2, 2, _rand_coeffs(rng, lead + (n, n), 2, 2, True), layout)
    b = _from_coeffs(lead + (n, m), 2, 2, _rand_coeffs(rng, lead + (n, m), 2, 2), layout)
    res = dn.solve(k, b)
    assert tuple(res.shape) == lead + (n, m)

    if np.prod(lead) > 0:

        np.testing.assert_allclose(res.real, np.linalg.solve(k.real, b.real), rtol=1e-10, atol=1e-12)

    # end if

    _assert_bitwise(res, _loop_reference(dn.solve, k, b, lead, lead), lead)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize("lead", _BATCH_SHAPES)
def test_batched_inv_vs_loop_and_numpy(lead, layout):
    """
    Batched inv equals the per-matrix loop bit for bit and NumPy on the real part.
    """

    rng = np.random.default_rng(22)
    n = 4
    a = _from_coeffs(lead + (n, n), 2, 2, _rand_coeffs(rng, lead + (n, n), 2, 2, True), layout)
    res = dn.inv(a)
    assert tuple(res.shape) == lead + (n, n)

    if np.prod(lead) > 0:

        np.testing.assert_allclose(res.real, np.linalg.inv(a.real), rtol=1e-10, atol=1e-12)

    # end if

    _assert_bitwise(res, _loop_reference(dn.inv, a, None, lead, lead), lead)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize("lead", _BATCH_SHAPES)
@pytest.mark.parametrize("n", (2, 4))
def test_batched_det_vs_loop_and_numpy(n, lead, layout):
    """
    Batched det equals the per-matrix loop bit for bit and NumPy on the real part.
    """

    rng = np.random.default_rng(31)
    a = _from_coeffs(lead + (n, n), 2, 2, _rand_coeffs(rng, lead + (n, n), 2, 2, True), layout)
    res = dn.det(a)
    assert tuple(res.shape) == lead

    if np.prod(lead) > 0:

        np.testing.assert_allclose(res.real, np.linalg.det(a.real), rtol=1e-10, atol=1e-12)

    # end if

    _assert_bitwise(res, _loop_reference(dn.det, a, None, lead, lead), lead)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_batched_det_strided_reversed_and_broadcast_shapes():
    """
    ``(m, 1, n, n)`` stacks, a reversed batch axis and strided batches agree with the per-matrix loop.
    """

    rng = np.random.default_rng(32)
    big = _from_coeffs((6, 1, 3, 3), 2, 2, _rand_coeffs(rng, (6, 1, 3, 3), 2, 2, True))
    view = big[::-2]
    res = dn.det(view)
    assert tuple(res.shape) == (3, 1)
    _assert_bitwise(res, _loop_reference(dn.det, view, None, (3, 1), (3, 1)), (3, 1))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@_N3_DECISION
def test_batched_singular_member_decides_status():
    """
    The first singular matrix (in C order) of a batch raises under the default mode.
    """

    rng = np.random.default_rng(33)
    coeffs = _rand_coeffs(rng, (3, 3, 3), 2, 2, True)
    coeffs[()][1] = np.ones((3, 3))
    a = _from_coeffs((3, 3, 3), 2, 2, coeffs)

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        dn.det(a)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


_THREAD_CHILD = r"""
import hashlib, sys
import numpy as np
import pyoti.dense as dn

rng = np.random.default_rng(5)
lead, n, nb, order = (257,), 4, 2, 2
shape = lead + (n, n)
mons = [()]
for p in range(1, order + 1):
    import itertools
    mons += list(itertools.combinations_with_replacement(range(1, nb + 1), p))

def make(shape, shift):
    arr = dn.zeros(shape, nbases=nb, order=order)
    for mon in mons:
        vals = rng.uniform(-1, 1, size=shape)
        if not mon and shift:
            vals = vals + n * np.eye(n)
        blk = arr.get_block(list(mon) if mon else 0, writeable=True)
        blk[...] = vals
        del blk
    return arr

def digest(x, h):
    nact = x.nact
    for p in range(0, x.order + 1):
        import itertools as it
        for mon in ([()] if p == 0 else it.combinations_with_replacement(range(1, nact + 1), p)):
            h.update(np.ascontiguousarray(x.get_block(list(mon) if mon else 0)).tobytes())

a, b, c = make(shape, True), make(shape, False), make(lead + (n, 2), False)
h = hashlib.sha256()
if sys.argv[1] == "mat":
    digest(dn.matmul(a, b), h)
    digest(dn.solve(a, c), h)
else:
    digest(dn.inv(a), h)
    digest(dn.det(a), h)
print(h.hexdigest())
"""


# ********************************************************************************************************
def _thread_digests(mode):
    """
    Run the thread child at 1, 2 and N threads and return the set of digests.

    Parameters
    ----------
    mode : str
        ``'mat'`` (matmul, solve) or ``'lu'`` (inv, det).

    Returns
    -------
    set of str
        One element when the results are bit-identical.
    """

    many = max(3, min(8, os.cpu_count() or 3))
    digests = set()

    for threads in (1, 2, many):

        env = dict(os.environ, OMP_NUM_THREADS=str(threads), OPENBLAS_NUM_THREADS=str(threads),
                   VECLIB_MAXIMUM_THREADS=str(threads))
        out = subprocess.run([sys.executable, "-c", _THREAD_CHILD, mode], env=env, capture_output=True,
                             text=True, check=True)
        digests.add(out.stdout.strip())

    # end for

    return digests

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_batched_matmul_solve_identical_at_1_2_and_n_threads():
    """
    Batched matmul and solve give bit-identical results at 1, 2 and N threads (child processes).
    """

    assert len(_thread_digests("mat")) == 1

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_batched_inv_det_identical_at_1_2_and_n_threads():
    """
    Batched inv and det give bit-identical results at 1, 2 and N threads (child processes).
    """

    assert len(_thread_digests("lu")) == 1

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _gauss_points(n, nip, nbases=2, order=2, seed=41):
    """
    Build per-point matrix coefficients of a Gauss array and the plain matrix of each point.

    Parameters
    ----------
    n : int
        Matrix size.
    nip : int
        Number of points.
    nbases : int
        Number of bases.
    order : int
        Truncation order.
    seed : int
        Random seed.

    Returns
    -------
    tuple
        ``(coeffs, points)``: coefficients of shape ``(nip, n, n)`` and the list of ``nip`` plain
        ``(n, n)`` arrays.
    """

    rng = np.random.default_rng(seed)
    coeffs = _rand_coeffs(rng, (nip, n, n), nbases, order, True)
    points = [_from_coeffs((n, n), nbases, order, {mon: val[ip] for mon, val in coeffs.items()})
              for ip in range(nip)]
    return coeffs, points

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _gauss_from(coeffs, n, nip, nbases=2, order=2):
    """
    Build a Gauss matrix (``omatfe``) point by point from the per-point coefficients.

    Parameters
    ----------
    coeffs : dict
        Coefficients of shape ``(nip, n, m)``.
    n : int
        Rows.
    nip : int
        Number of points.
    nbases : int
        Number of bases.
    order : int
        Truncation order.

    Returns
    -------
    omatfe
        The Gauss array.
    """

    m = next(iter(coeffs.values())).shape[2]
    gauss = dn.zeros((n, m), nbases=nbases, order=order, nip=nip)

    for ip in range(nip):

        point = {mon: val[ip] for mon, val in coeffs.items()}
        gauss.set_ip(ip, _from_coeffs((n, m), nbases, order, point))

    # end for

    return gauss

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_point(got, want):
    """
    Compare a Gauss point result with the plain path to rounding.

    Parameters
    ----------
    got : omat or otinum
        Gauss point value.
    want : omat or otinum
        Plain-path value.
    """

    cg = _all_coeffs(got)
    cw = _all_coeffs(want)
    scale = max(1.0, max(float(np.max(np.abs(v))) for v in cw.values()))

    for mon in cw:

        np.testing.assert_allclose(cg.get(mon, 0.0), cw[mon], rtol=1e-9, atol=1e-9 * scale)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", (4, 5, 6))
def test_gauss_inv_det_per_point_vs_plain(n):
    """
    Gauss ``inv`` and ``det`` for n >= 4 equal the plain matrix path point by point.
    """

    nip = 4
    coeffs, points = _gauss_points(n, nip)
    gauss = _gauss_from(coeffs, n, nip)
    inv_g = dn.inv(gauss)
    det_g = dn.det(gauss)

    for ip in range(nip):

        _assert_point(inv_g.get_ip(ip), dn.inv(points[ip]))
        _assert_point(det_g.get_ip(ip), dn.det(points[ip]))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("m", (1, 3))
def test_gauss_solve_per_point_vs_plain(m):
    """
    Gauss ``solve`` for n = 4 with non-square right-hand sides equals the plain path per point.
    """

    n, nip = 4, 3
    coeffs, points = _gauss_points(n, nip, seed=42)
    rng = np.random.default_rng(43)
    rhs = _rand_coeffs(rng, (nip, n, m), 2, 2)
    gauss_k = _gauss_from(coeffs, n, nip)
    gauss_b = _gauss_from(rhs, n, nip)
    res = dn.solve(gauss_k, gauss_b)

    for ip in range(nip):

        plain_b = _from_coeffs((n, m), 2, 2, {mon: val[ip] for mon, val in rhs.items()})
        _assert_point(res.get_ip(ip), dn.solve(points[ip], plain_b))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_gauss_non_square_product_then_inv():
    """
    A Gauss non-square product followed by ``inv`` of the square Gram matrix matches the plain path.
    """

    nip, n, m = 3, 5, 4
    rng = np.random.default_rng(44)
    left = _rand_coeffs(rng, (nip, n, m), 2, 2)
    gl = _gauss_from(left, n, nip)
    gram = dn.matmul(gl, dn.transpose(gl))
    shifted = gram + dn.eye(n, nbases=2, order=2, nip=nip) * float(n)
    res = dn.inv(shifted)

    for ip in range(nip):

        pl = _from_coeffs((n, m), 2, 2, {mon: val[ip] for mon, val in left.items()})
        plain = dn.matmul(pl, dn.transpose(pl)) + dn.eye(n, nbases=2, order=2) * float(n)
        _assert_point(res.get_ip(ip), dn.inv(plain))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_gauss_singular_point_raises_for_n4():
    """
    A singular real part at one point of an n = 4 Gauss array raises LinAlgError.
    """

    nip, n = 3, 4
    coeffs, _ = _gauss_points(n, nip, seed=45)
    coeffs[()][1] = np.ones((n, n))
    gauss = _gauss_from(coeffs, n, nip)

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        dn.det(gauss)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------
