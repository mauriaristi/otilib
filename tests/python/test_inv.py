"""
Check ``inv`` of ``pyoti.full.dense`` and ``pyoti.full.semisparse``: strided, stacked and in-place
inputs, and the accuracy for ill-conditioned matrices.

The oracle is the product ``A @ inv(A)``, written out order by order with NumPy. The derivatives include
``A0`` with scaled columns, where a plain product with the inverse of ``A0`` loses all its digits.
"""

import numpy as np
import pytest

import pyoti.full.dense as fd
import pyoti.full.semisparse as fs

MODULES = {"full.dense": fd, "full.semisparse": fs}
BASES = (1, 3)
KINDS = ("random", "columns", "mixed")


# ********************************************************************************************************
def _coeffs(n, cond, kind, seed):
    """
    Return the coefficients of an order-2 matrix over ``BASES``.

    Parameters
    ----------
    n : int
        Matrix size.
    cond : float
        Condition number of the real part.
    kind : str
        ``"random"`` derivatives, ``"columns"`` (the real part with scaled columns) or ``"mixed"``.
    seed : int
        Random seed.

    Returns
    -------
    dict
        Direction tuple to ``(n, n)`` array.
    """

    rng = np.random.default_rng(seed)
    u = np.linalg.qr(rng.standard_normal((n, n)))[0]
    v = np.linalg.qr(rng.standard_normal((n, n)))[0]
    out = {(): (u * np.geomspace(1.0, 1.0 / cond, n)) @ v}

    for i, d in enumerate([(1,), (3,), (1, 1), (1, 3), (3, 3)]):

        if kind == "random" or (kind == "mixed" and i % 2 == 0):
            out[d] = rng.standard_normal((n, n))
        else:
            out[d] = out[()] * rng.standard_normal(n)
        # end if

    # end for

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _build(mod, coeffs):
    """
    Build an array from its coefficients.

    Parameters
    ----------
    mod : module
        Algebra module.
    coeffs : dict
        Direction tuple to real array.

    Returns
    -------
    array
        SoA array of order 2.
    """

    a = mod.array(coeffs[()])

    for d, c in coeffs.items():

        if d:
            a = a + c * mod.e(list(d), order=2)
        # end if

    # end for

    return a

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _read(x, dirs):
    """
    Read coefficients.

    Parameters
    ----------
    x : array
        SoA array.
    dirs : iterable of tuple
        Directions.

    Returns
    -------
    dict
        Direction tuple to real array.
    """

    return {d: np.array(x.get_im(list(d)).real if d else x.real) for d in dirs}

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _residual(a, x):
    """
    Largest entry of ``a x - I`` relative to ``|a| |x|``, over all directions.

    Parameters
    ----------
    a, x : dict
        Coefficients of ``_coeffs`` or ``_read``.

    Returns
    -------
    float
        The relative residual.
    """

    worst = 0.0

    for d in a:

        r = -np.eye(a[()].shape[-1]) if d == () else np.zeros_like(a[()])
        s = np.zeros_like(a[()])

        for p in a:

            for q in a:

                if tuple(sorted(p + q)) == d:
                    r = r + a[p] @ x[q]
                    s = s + np.abs(a[p]) @ np.abs(x[q])
                # end if

            # end for

        # end for

        worst = max(worst, np.max(np.abs(r) / s))

    # end for

    return worst

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _same(x, y, dirs):
    """
    Tell whether two arrays have the same bits.

    Parameters
    ----------
    x, y : array
        SoA arrays.
    dirs : iterable of tuple
        Directions.

    Returns
    -------
    bool
        True if every coefficient is equal.
    """

    p, q = _read(x, dirs), _read(y, dirs)

    return all(np.array_equal(p[d], q[d]) for d in dirs)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod", MODULES.values(), ids=MODULES.keys())
@pytest.mark.parametrize("kind", KINDS)
@pytest.mark.parametrize("cond", [2.0, 1e3, 1e6, 1e10])
@pytest.mark.parametrize("n", [1, 2, 3, 5, 9, 16, 40])
def test_inv_residual(mod, kind, cond, n):
    """
    The residual stays at rounding level at every condition number, and the real part is solve's.
    """

    c = _coeffs(n, cond, kind, n)
    a = _build(mod, c)
    x = mod.inv(a)

    assert _residual(c, _read(x, c)) < 1e-14
    assert np.array_equal(x.real, mod.solve(a, mod.array(np.eye(n))).real)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod", MODULES.values(), ids=MODULES.keys())
@pytest.mark.parametrize("n", [2, 7, 18])
def test_inv_layouts(mod, n):
    """
    Strided and transposed views, ``out=`` and the input itself as output give the same bits.
    """

    c = _coeffs(n, 1e3, "mixed", 4)
    a = _build(mod, c)
    x = mod.inv(a)

    wide = {d: np.zeros((2 * n, 3 * n)) for d in c}

    for d in c:
        wide[d][::2, ::-3] = c[d]
    # end for

    assert _same(mod.inv(_build(mod, wide)[::2, ::-3]), x, c)
    assert _same(mod.inv(_build(mod, {d: v.T for d, v in c.items()}).T), x, c)

    out = mod.zeros((n, n), nbases=3, order=2) if mod is fd else mod.zeros((n, n), bases=[1, 3], order=2)
    mod.inv(a, out=out)
    assert _same(out, x, c)

    mod.inv(a, out=a)
    assert _same(a, x, c)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod", MODULES.values(), ids=MODULES.keys())
@pytest.mark.parametrize("n", [1, 3, 4, 12, 17])
def test_inv_stacked(mod, n):
    """
    A stack that mixes well- and ill-conditioned matrices equals the inverse of each matrix.
    """

    cs = [_coeffs(n, cond, KINDS[i % 3], i) for i, cond in enumerate([2.0, 1e7, 50.0, 1e4, 3.0, 1e10])]
    x = mod.inv(_build(mod, {d: np.stack([c[d] for c in cs]) for d in cs[0]}))

    for i, c in enumerate(cs):
        assert _same(x[i], mod.inv(_build(mod, c)), c)
    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod", MODULES.values(), ids=MODULES.keys())
def test_inv_singular(mod):
    """
    A singular real part raises and leaves ``out`` unchanged.
    """

    c = _coeffs(5, 10.0, "random", 1)
    out = _build(mod, c)
    c[()][:, 2] = 0.0

    with pytest.raises(np.linalg.LinAlgError):
        mod.inv(_build(mod, c), out=out)
    # end with

    assert _same(out, _build(mod, _coeffs(5, 10.0, "random", 1)), c)

# end function
# --------------------------------------------------------------------------------------------------------
