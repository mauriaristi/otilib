"""
Independent Python oracle tests for Phase U semi-sparse basis sets and zero-skip rules.

Written from ``PLAN-ndarray.md`` ("Phase U"), ``AGENTS.md`` ("Semi-sparse gotchas"), and
``build-orch/briefs/U-oracle-py.md``:

* Equal, disjoint, nested, and interleaved basis sets at orders 1, 2, 3, and 4 compared against
  ``pyoti.sparse`` (the frozen oracle).
* Result active bases are always the sorted union of the operands' active bases (including when
  coefficients cancel, and when input bases were provided unsorted).
* Zero-skip rule: a skipped all-zero coefficient block multiplied by ``inf`` yields ``0.0``, not
  ``NaN``, in both elementwise and matrix products.
"""

import numpy as np
import pytest

import pyoti.semisparse as ss
import pyoti.sparse as sp

_BASE_CASES = (
    ("equal", (2, 5), (2, 5)),
    ("disjoint", (1, 4), (2, 6)),
    ("nested_sup_sub", (1, 3, 5), (3,)),
    ("nested_sub_sup", (3,), (1, 3, 5)),
    ("interleaved", (1, 4, 7), (2, 4, 6)),
)

_ORDERS = (1, 2, 3, 4)


# ********************************************************************************************************
# Helpers
# ********************************************************************************************************


# ********************************************************************************************************
def _make_pair(mod, data, bases, order):
    """
    Build matching semi-sparse (SoA) or sparse arrays carrying coefficients over ``bases``.

    Parameters
    ----------
    mod : module
        ``pyoti.semisparse`` or ``pyoti.sparse``.
    data : array_like
        Real entries.
    bases : tuple of int
        Basis labels to populate.
    order : int
        Truncation order.

    Returns
    -------
    oarrss or matso
        Populated array with real and order-1..``order`` nonzero terms over ``bases``.
    """

    arr = np.array(data, dtype=float)
    out = mod.array(arr, order=order)

    for idx, b in enumerate(bases):

        out = out + (0.07 * (idx + 1)) * mod.e(b, order=order)

    # end for

    if order >= 2:

        b0 = bases[0]
        out = out + 0.03 * mod.e([b0, b0], order=order)

    # end if

    if order >= 2 and len(bases) >= 2:

        out = out + 0.02 * mod.e([bases[0], bases[1]], order=order)

    # end if

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _multiset_dirs(bases, order):
    """
    Enumerate every non-empty basis multiset of degree 1..``order`` over ``bases``.

    Parameters
    ----------
    bases : tuple of int
        Sorted unique basis labels.
    order : int
        Maximum degree.

    Returns
    -------
    list of tuple
        Sorted basis-label tuples representing directions.
    """

    dirs = []

    def _rec(start, depth, cur):
        """
        Recursive generator for non-decreasing label tuples.

        Parameters
        ----------
        start : int
            First basis index allowed.
        depth : int
            Remaining length.
        cur : tuple of int
            Current prefix.
        """

        if depth == 0:

            dirs.append(cur)
            return

        # end if

        for idx in range(start, len(bases)):

            _rec(idx, depth - 1, cur + (bases[idx],))

        # end for

    # end function

    for deg in range(1, order + 1):

        _rec(0, deg, ())

    # end for

    return dirs

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_matches_sparse(got_ss, ref_sp, bases, order, rtol=1e-11, atol=1e-11):
    """
    Compare a semi-sparse array or scalar against its ``pyoti.sparse`` oracle across every
    direction over ``bases`` up to ``order``.

    Parameters
    ----------
    got_ss : oarrss or ssotinum
        Semi-sparse result.
    ref_sp : matso or sotinum
        Sparse oracle result.
    bases : tuple of int
        Sorted union of basis labels.
    order : int
        Truncation order.
    rtol : float, optional
        Relative tolerance.
    atol : float, optional
        Absolute tolerance.
    """

    np.testing.assert_allclose(np.asarray(got_ss.real, dtype=float),
                               np.asarray(ref_sp.real, dtype=float), rtol=rtol, atol=atol)

    for d in _multiset_dirs(bases, order):

        g = np.asarray(got_ss.get_im(list(d)), dtype=float)
        r = np.asarray(ref_sp.get_im(list(d)), dtype=float)
        np.testing.assert_allclose(g, r, rtol=rtol, atol=atol, err_msg=f"direction {d}")

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Equal, disjoint, nested, and interleaved bases against pyoti.sparse
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("kind,ba,bb", _BASE_CASES)
@pytest.mark.parametrize("order", _ORDERS)
@pytest.mark.parametrize("op", ("sum", "sub", "mul", "div", "matmul", "dot"))
def test_binary_and_matrix_ops_match_sparse(kind, ba, bb, order, op):
    """
    Binary elementwise and matrix operations for equal, disjoint, nested, and interleaved bases at
    orders 1-4 agree with ``pyoti.sparse`` and yield the sorted union of active bases.

    Parameters
    ----------
    kind : str
        Base-set relationship label.
    ba : tuple of int
        Left operand bases.
    bb : tuple of int
        Right operand bases.
    order : int
        Truncation order.
    op : str
        Operation name.
    """

    union = tuple(sorted(set(ba) | set(bb)))
    da = np.array([[2.5, 0.7], [0.4, 3.1]])
    db = np.array([[1.8, 0.3], [0.6, 2.4]])

    a_ss = _make_pair(ss, da, ba, order)
    b_ss = _make_pair(ss, db, bb, order)
    a_sp = _make_pair(sp, da, ba, order)
    b_sp = _make_pair(sp, db, bb, order)

    got = getattr(ss, op)(a_ss, b_ss)
    ref = getattr(sp, op)(a_sp, b_sp)

    assert tuple(got.active_bases) == union, kind
    _assert_matches_sparse(got, ref, union, order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("kind,ba,bb", _BASE_CASES)
@pytest.mark.parametrize("order", _ORDERS)
def test_solve_and_inv_and_det_match_sparse(kind, ba, bb, order):
    """
    ``solve``, ``inv``, and ``det`` on mixed-basis semi-sparse operands at orders 1-4 agree with
    ``pyoti.sparse`` and produce the sorted union of active bases.

    Parameters
    ----------
    kind : str
        Base-set relationship label.
    ba : tuple of int
        Matrix bases.
    bb : tuple of int
        Right-hand-side bases.
    order : int
        Truncation order.
    """

    union = tuple(sorted(set(ba) | set(bb)))
    da = np.array([[4.0, 1.0], [1.0, 3.0]])
    db = np.array([[1.5, 0.5], [2.0, -1.0]])

    a_ss = _make_pair(ss, da, ba, order)
    b_ss = _make_pair(ss, db, bb, order)
    a_sp = _make_pair(sp, da, ba, order)
    b_sp = _make_pair(sp, db, bb, order)

    sol_ss = ss.solve(a_ss, b_ss)
    sol_sp = sp.solve(a_sp, b_sp)
    assert tuple(sol_ss.active_bases) == union, kind
    _assert_matches_sparse(sol_ss, sol_sp, union, order)

    inv_ss = ss.inv(a_ss)
    inv_sp = sp.inv(a_sp)
    assert tuple(inv_ss.active_bases) == tuple(sorted(ba)), kind
    _assert_matches_sparse(inv_ss, inv_sp, tuple(sorted(ba)), order)

    det_ss = ss.det(a_ss)
    det_sp = sp.det(a_sp)
    assert tuple(det_ss.active_bases) == tuple(sorted(ba)), kind
    _assert_matches_sparse(det_ss, det_sp, tuple(sorted(ba)), order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("kind,ba,bb", _BASE_CASES)
def test_mixed_orders_match_sparse(kind, ba, bb):
    """
    Operands with different truncation orders and mixed basis sets expand to the max order and
    sorted union of bases, matching ``pyoti.sparse``.

    Parameters
    ----------
    kind : str
        Base-set relationship label.
    ba : tuple of int
        Left operand bases.
    bb : tuple of int
        Right operand bases.
    """

    union = tuple(sorted(set(ba) | set(bb)))
    da = np.array([[2.0, 0.5], [0.3, 1.9]])
    db = np.array([[1.4, 0.6], [0.2, 2.3]])

    a_ss = _make_pair(ss, da, ba, 1)
    b_ss = _make_pair(ss, db, bb, 3)
    a_sp = _make_pair(sp, da, ba, 1)
    b_sp = _make_pair(sp, db, bb, 3)

    for op in ("sum", "mul", "matmul"):

        got = getattr(ss, op)(a_ss, b_ss)
        ref = getattr(sp, op)(a_sp, b_sp)
        assert tuple(got.active_bases) == union, kind
        assert got.order == 3
        _assert_matches_sparse(got, ref, union, 3)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_high_label_interleaved_bases_match_sparse():
    """
    Interleaved high basis labels beyond typical small tables match ``pyoti.sparse`` and report
    their sorted union.
    """

    ba = (3, 19, 31)
    bb = (7, 19, 42)
    union = tuple(sorted(set(ba) | set(bb)))
    da = np.array([[2.2, 0.4], [0.5, 1.7]])
    db = np.array([[1.3, 0.6], [0.3, 2.6]])

    for order in (1, 2):

        a_ss = _make_pair(ss, da, ba, order)
        b_ss = _make_pair(ss, db, bb, order)
        a_sp = _make_pair(sp, da, ba, order)
        b_sp = _make_pair(sp, db, bb, order)

        got_sum = ss.sum(a_ss, b_ss)
        got_mul = ss.mul(a_ss, b_ss)
        assert tuple(got_sum.active_bases) == union
        assert tuple(got_mul.active_bases) == union
        _assert_matches_sparse(got_sum, sp.sum(a_sp, b_sp), union, order)
        _assert_matches_sparse(got_mul, sp.mul(a_sp, b_sp), union, order)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Sorted union and cancellation invariants
# ********************************************************************************************************


# ********************************************************************************************************
def test_unsorted_creation_bases_become_sorted_union():
    """
    Passing unsorted basis labels at creation raises ``ValueError`` (``bases`` must be strictly
    increasing and unique); merging distinct sorted sets produces the sorted union, and
    cancellation keeps active bases until ``compact()`` is called.
    """

    with pytest.raises(ValueError, match="strictly increasing"):

        ss.zeros((2, 2), bases=[9, 2, 5], order=2)

    # end with

    a = ss.zeros((2, 2), bases=[2, 5, 9], order=2)
    b = ss.zeros((2, 2), bases=[1, 5, 8], order=2)

    assert tuple(a.active_bases) == (2, 5, 9)
    assert tuple(b.active_bases) == (1, 5, 8)

    diff = (a + ss.e(9, order=2)) - (a + ss.e(9, order=2))
    assert tuple(diff.active_bases) == (2, 5, 9)

    merged = a + b
    assert tuple(merged.active_bases) == (1, 2, 5, 8, 9)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Zero-skip rule (0 * inf in a skipped block gives 0, not NaN)
# ********************************************************************************************************


# ********************************************************************************************************
def test_zero_skip_elementwise_product():
    """
    In elementwise multiplication, a zero coefficient block on the left multiplied by ``inf`` on
    the right yields ``0.0`` rather than ``NaN`` (documented 1.x / Phase U zero-skip rule).
    """

    a = ss.zeros((2, 2), bases=[1, 2], order=2) + 2.0
    b = ss.zeros((2, 2), bases=[1, 2], order=2) + 1.0
    b.set_im(np.full((2, 2), np.inf), 2)

    prod = ss.mul(a, b)
    # Block for e(2) on `a` is all zeros -> skipped; 0 * inf in `a.e(2) * b.re` and
    # `a.re` is 2.0 so e(2) carries 2.0 * inf = inf, while e(2)^2 skips `a.e(2) * b.e(2)` -> 0.0.
    e22 = np.asarray(prod.get_im([2, 2]), dtype=float)
    np.testing.assert_array_equal(e22, np.zeros((2, 2)))
    assert not np.isnan(e22).any()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_zero_skip_matrix_product():
    """
    In matrix multiplication, an all-zero coefficient block on the left skipped over ``inf`` on the
    right yields ``0.0`` rather than ``NaN`` in the product block.
    """

    a = ss.zeros((2, 2), bases=[1, 3], order=2) + ss.array(np.eye(2), order=2)
    b = ss.zeros((2, 2), bases=[1, 3], order=2) + ss.array(np.eye(2), order=2)
    b.set_im(np.full((2, 2), np.inf), 3)

    prod = ss.matmul(a, b)
    e33 = np.asarray(prod.get_im([3, 3]), dtype=float)
    np.testing.assert_array_equal(e33, np.zeros((2, 2)))
    assert not np.isnan(e33).any()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_zero_skip_mixed_bases():
    """
    When the left operand lacks a basis that carries ``inf`` on the right, the absent block is
    skipped and produces ``0.0`` rather than ``NaN`` at second order.
    """

    a = ss.zeros((2, 2), bases=[1], order=2) + 3.0
    b = ss.zeros((2, 2), bases=[4], order=2) + 1.0
    b.set_im(np.full((2, 2), np.inf), 4)

    prod = ss.mul(a, b)
    assert tuple(prod.active_bases) == (1, 4)
    e44 = np.asarray(prod.get_im([4, 4]), dtype=float)
    np.testing.assert_array_equal(e44, np.zeros((2, 2)))
    assert not np.isnan(e44).any()

# end function
# --------------------------------------------------------------------------------------------------------
