"""
Phase 8 oracle tests for semi-sparse Phase 7c linear algebra: ``det(singular=)``, batched stacks,
and Gauss-point ``solve`` / ``det``.

Written from PLAN-ndarray.md ("det semantics", Phase 7c, Phase 8) and PLAN-ndarray-contracts.md
(sections 9.3, 9.4). Exercises expected ``p8-py`` Part 2 behaviour on ``pyoti.semisparse``:

* ``det(A, singular='error'|'exact')`` on ``oarrss``, ``arrss`` and ``oarrssfe`` for ``n = 1..5``
  (singular real part raises in ``'error'``, exact polynomial in ``'exact'``, invalid mode raises
  ``ValueError``, near-singular conditioning matches ``pyoti.dense.det``);
* stacked ``matmul``, ``solve`` (including 1-D ``b``), ``inv`` and ``det`` on ``oarrss`` and
  ``arrss`` against ``pyoti.dense`` and a per-matrix loop;
* semi-sparse Gauss ``solve`` and ``det(singular=)`` with a late singular point leaving ``out``
  unchanged.
"""

import itertools

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.semisparse as ss


_SIZES = (1, 2, 3, 4, 5)
_BASES = (1, 3)


# ********************************************************************************************************
def _monomials(bases, order):
    """
    List monomials (sorted tuples of labels from ``bases``) of degree 1..order.

    Parameters
    ----------
    bases : tuple of int
        Active base labels.
    order : int
        Highest degree.

    Returns
    -------
    list of tuple
        Monomial tuples.
    """

    mons = []

    for deg in range(1, order + 1):

        mons.extend(itertools.combinations_with_replacement(bases, deg))

    # end for

    return mons

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _build_pair(coeffs, bases=_BASES, order=2):
    """
    Build matching semi-sparse ``oarrss`` and dense ``omat`` arrays from a coefficient dictionary.

    Parameters
    ----------
    coeffs : dict
        Mapping ``monomial_tuple -> ndarray`` (``()`` for the real part).
    bases : tuple of int
        Active semi-sparse base labels.
    order : int
        Truncation order.

    Returns
    -------
    tuple
        ``(semi_soa, dense_soa)``.
    """

    shape = coeffs[()].shape
    semi = ss.zeros(shape, bases=bases, order=order)
    dense = dn.zeros(shape, nbases=max(bases) if bases else 0, order=order)
    semi.get_block(0, writeable=True)[...] = coeffs[()]
    dense.get_block(0, writeable=True)[...] = coeffs[()]

    for mon, values in coeffs.items():

        if not mon:

            continue

        # end if

        direction = list(mon)
        semi.get_block(direction, writeable=True)[...] = values
        dense.get_block(direction, writeable=True)[...] = values

    # end for

    return semi, dense

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_scalar_matches(actual, expected, bases=_BASES, order=2, rtol=1e-10, atol=1e-11):
    """
    Compare a semi-sparse scalar against a dense scalar on real and imaginary coefficients.

    Parameters
    ----------
    actual : ssotinum
        Semi-sparse scalar.
    expected : otinum
        Dense reference scalar.
    bases : tuple of int
        Active base labels.
    order : int
        Highest degree checked.
    rtol, atol : float
        Tolerances.
    """

    assert actual.real == pytest.approx(expected.real, rel=rtol, abs=atol)

    for mon in _monomials(bases, order):

        direction = list(mon)
        assert actual.get_im(direction) == pytest.approx(
            expected.get_im(direction), rel=rtol, abs=atol
        )

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_array_matches(actual, expected, bases=_BASES, order=2, rtol=1e-10, atol=1e-11):
    """
    Compare a semi-sparse array against a dense array on shape, real part and imaginary directions.

    Parameters
    ----------
    actual : oarrss or arrss
        Semi-sparse array.
    expected : omat
        Dense reference array.
    bases : tuple of int
        Active base labels.
    order : int
        Highest degree checked.
    rtol, atol : float
        Tolerances.
    """

    assert actual.shape == expected.shape
    np.testing.assert_allclose(np.asarray(actual.real), np.asarray(expected.real), rtol=rtol, atol=atol)

    for mon in _monomials(bases, order):

        direction = list(mon)
        np.testing.assert_allclose(
            np.asarray(actual.get_im(direction)),
            np.asarray(expected.get_im(direction)),
            rtol=rtol,
            atol=atol,
        )

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _rand_square_coeffs(rng, shape, bases=_BASES, order=2, singular_real=False):
    """
    Generate random square matrix (or stack) coefficients.

    Parameters
    ----------
    rng : numpy.random.Generator
        Random generator.
    shape : tuple of int
        Shape ending in ``(n, n)``.
    bases : tuple of int
        Active base labels.
    order : int
        Truncation order.
    singular_real : bool
        If True, zero out row 0 of every matrix in the real part so LU hits an exact zero pivot.

    Returns
    -------
    dict
        ``{monomial: ndarray}``.
    """

    n = shape[-1]
    real = rng.uniform(-1.0, 1.0, size=shape)

    if singular_real:

        real[..., 0, :] = 0.0

    else:

        real = real + (n + 1.5) * np.eye(n)

    # end if

    coeffs = {(): real}

    for mon in _monomials(bases, order):

        coeffs[mon] = rng.uniform(-0.5, 0.5, size=shape)

    # end for

    return coeffs

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _make_fe_from_coeffs(coeffs, bases=_BASES, order=2):
    """
    Build a semi-sparse Gauss array ``oarrssfe`` from a ``(nip, n, m)`` coefficient dict.

    Parameters
    ----------
    coeffs : dict
        ``{monomial: ndarray}`` with shape ``(nip, n, m)``.
    bases : tuple of int
        Active base labels.
    order : int
        Truncation order.

    Returns
    -------
    oarrssfe
        Gauss array.
    """

    nip, nrows, ncols = coeffs[()].shape
    fe = ss.zeros((nrows, ncols), nip=nip, bases=bases, order=order)

    for ip in range(nip):

        pt = ss.zeros((nrows, ncols), bases=bases, order=order)
        pt.get_block(0, writeable=True)[...] = coeffs[()][ip]

        for mon, vals in coeffs.items():

            if mon:

                pt.get_block(list(mon), writeable=True)[...] = vals[ip]

            # end if

        # end for

        fe.set_ip(ip, pt)

    # end for

    return fe

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 1. det(A, singular='error'|'exact') on oarrss, arrss, oarrssfe for n = 1..5
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("n", _SIZES)
@pytest.mark.parametrize("layout", ("soa", "aos"))
def test_det_regular_matches_dense_both_modes(n, layout):
    """
    On regular matrices (n = 1..5), ``det`` matches ``dense.det`` in both ``'error'`` and
    ``'exact'`` modes for ``oarrss`` and ``arrss``.
    """

    rng = np.random.default_rng(100 + n)
    coeffs = _rand_square_coeffs(rng, (n, n), singular_real=False)
    semi, dense = _build_pair(coeffs)
    arr = semi if layout == "soa" else semi.to_aos()

    got_err = ss.det(arr, singular="error")
    got_def = ss.det(arr)
    got_ex = ss.det(arr, singular="exact")
    ref_err = dn.det(dense, singular="error")
    ref_ex = dn.det(dense, singular="exact")

    _assert_scalar_matches(got_err, ref_err)
    _assert_scalar_matches(got_def, ref_err)
    _assert_scalar_matches(got_ex, ref_ex)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", _SIZES)
@pytest.mark.parametrize("layout", ("soa", "aos"))
def test_det_singular_error_raises_and_exact_matches_dense(n, layout):
    """
    With an exactly singular real part (n = 1..5), ``singular='error'`` raises ``LinAlgError``
    while ``singular='exact'`` computes the exact polynomial matching ``dense.det``.
    """

    rng = np.random.default_rng(200 + n)
    coeffs = _rand_square_coeffs(rng, (n, n), singular_real=True)
    semi, dense = _build_pair(coeffs)
    arr = semi if layout == "soa" else semi.to_aos()

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        ss.det(arr)

    # end with

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        ss.det(arr, singular="error")

    # end with

    got_ex = ss.det(arr, singular="exact")
    ref_ex = dn.det(dense, singular="exact")
    _assert_scalar_matches(got_ex, ref_ex)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_det_diag_e1_semantics():
    """
    Check ``det(diag(e1, 1))`` raises in default mode and yields ``e1`` in ``'exact'`` mode.
    """

    arr = ss.array([[ss.e(1, order=2), 0.0], [0.0, 1.0]])

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        ss.det(arr)

    # end with

    res = ss.det(arr, singular="exact")
    assert res.real == 0.0
    assert res.get_im(1) == pytest.approx(1.0, abs=1e-14)
    assert res.get_im([1, 1]) == 0.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", _SIZES)
def test_det_oarrssfe_both_modes(n):
    """
    Gauss-point ``oarrssfe`` ``det`` matches per-point ``dense.det`` for n = 1..5 in both modes.
    """

    rng = np.random.default_rng(300 + n)
    coeffs = _rand_square_coeffs(rng, (3, n, n), singular_real=True)
    fe = _make_fe_from_coeffs(coeffs)

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        ss.det(fe, singular="error")

    # end with

    got = ss.det(fe, singular="exact")
    assert got.nip == 3

    for ip in range(3):

        pt_coeffs = {m: v[ip] for m, v in coeffs.items()}
        _, pt_dense = _build_pair(pt_coeffs)
        ref = dn.det(pt_dense, singular="exact")
        _assert_scalar_matches(got[ip], ref)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("bad_mode", ("invalid", "bird", "", None, 0))
def test_det_invalid_singular_mode_raises_value_error(bad_mode):
    """
    An invalid ``singular=`` mode raises ``ValueError`` on ``oarrss``, ``arrss`` and ``oarrssfe``.
    """

    soa = ss.eye(2, bases=(1,), order=1)
    aos = soa.to_aos()
    fe = ss.zeros((2, 2), nip=2, bases=(1,), order=1)

    for obj in (soa, aos, fe):

        with pytest.raises(ValueError):

            ss.det(obj, singular=bad_mode)

        # end with

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", (3, 4))
def test_det_near_singular_conditioning_matches_dense(n):
    """
    A real part singular only up to rounding matches ``dense.det`` in both ``'error'`` (LU
    conditioning, no exception if pivot is nonzero) and ``'exact'`` modes.
    """

    real = (0.1 * np.arange(1, n * n + 1, dtype=float)).reshape(n, n)
    coeffs = {(): real, (1,): np.eye(n), (1, 1): np.ones((n, n))}
    semi, dense = _build_pair(coeffs, bases=(1,), order=2)

    if np.linalg.det(real) != 0.0:

        _assert_scalar_matches(
            ss.det(semi, singular="error"),
            dn.det(dense, singular="error"),
            bases=(1,),
            rtol=1e-6,
            atol=1e-9,
        )

    # end if

    _assert_scalar_matches(
        ss.det(semi, singular="exact"),
        dn.det(dense, singular="exact"),
        bases=(1,),
        rtol=1e-10,
        atol=1e-12,
    )

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mode", ("error", "exact"))
def test_det_empty_is_one(mode):
    """
    The determinant of a 0 x 0 semi-sparse matrix is 1 in both modes.
    """

    arr = ss.zeros((0, 0), bases=_BASES, order=2)
    res = ss.det(arr, singular=mode)
    assert res.real == 1.0

    for mon in _monomials(_BASES, 2):

        assert res.get_im(list(mon)) == 0.0

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 2. Stacked matmul, solve (incl. 1-D b), inv, det on oarrss and arrss
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("layout", ("soa", "aos"))
@pytest.mark.parametrize(
    "lshape,rshape",
    (
        ((3, 2, 4), (3, 4, 2)),
        ((2, 1, 3, 2), (1, 4, 2, 3)),
        ((3, 2, 2), (2,)),
        ((2,), (3, 2, 4)),
    ),
)
def test_stacked_matmul_matches_dense_and_loop(layout, lshape, rshape):
    """
    Stacked ``matmul`` on ``oarrss`` and ``arrss`` matches ``dense`` and a per-matrix loop.
    """

    rng = np.random.default_rng(401)
    l_coeffs = {(): rng.uniform(-1.0, 1.0, size=lshape), (1,): rng.uniform(-0.5, 0.5, size=lshape)}
    r_coeffs = {(): rng.uniform(-1.0, 1.0, size=rshape), (3,): rng.uniform(-0.5, 0.5, size=rshape)}
    l_s, l_d = _build_pair(l_coeffs, bases=(1,), order=2)
    r_s, r_d = _build_pair(r_coeffs, bases=(3,), order=2)

    lhs = l_s if layout == "soa" else l_s.to_aos()
    rhs = r_s if layout == "soa" else r_s.to_aos()

    got = ss.matmul(lhs, rhs)
    ref = dn.matmul(l_d, r_d)
    _assert_array_matches(got, ref)
    _assert_array_matches(lhs @ rhs, ref)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", ("soa", "aos"))
@pytest.mark.parametrize(
    "ashape,bshape",
    (
        ((3, 2, 2), (3, 2, 2)),
        ((3, 2, 2), (2,)),
        ((2, 3, 4, 4), (2, 3, 4, 2)),
        ((2, 1, 3, 3), (1, 2, 3, 1)),
    ),
)
def test_stacked_solve_matches_dense_and_loop(layout, ashape, bshape):
    """
    Stacked ``solve`` (including 1-D ``b``) on ``oarrss`` and ``arrss`` matches ``dense`` and a
    per-matrix loop over the batch axes.
    """

    rng = np.random.default_rng(501)
    a_coeffs = _rand_square_coeffs(rng, ashape, bases=(1, 3), order=2)
    b_coeffs = {
        (): rng.uniform(-1.0, 1.0, size=bshape),
        (1,): rng.uniform(-0.5, 0.5, size=bshape),
        (3,): rng.uniform(-0.5, 0.5, size=bshape),
    }
    a_s, a_d = _build_pair(a_coeffs)
    b_s, b_d = _build_pair(b_coeffs)
    lhs = a_s if layout == "soa" else a_s.to_aos()
    rhs = b_s if layout == "soa" else b_s.to_aos()

    got = ss.solve(lhs, rhs)
    ref = dn.solve(a_d, b_d)
    _assert_array_matches(got, ref)

    if len(bshape) == 1:

        for idx in np.ndindex(ashape[:-2]):

            _assert_array_matches(got[idx], ss.solve(a_s[idx], b_s))

        # end for

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", ("soa", "aos"))
@pytest.mark.parametrize("shape", ((3, 2, 2), (2, 2, 4, 4)))
def test_stacked_inv_and_det_match_dense_and_loop(layout, shape):
    """
    Stacked ``inv`` and ``det`` on ``oarrss`` and ``arrss`` match ``dense`` and per-matrix calls.
    """

    rng = np.random.default_rng(601)
    coeffs = _rand_square_coeffs(rng, shape, bases=(1, 3), order=2)
    semi, dense = _build_pair(coeffs)
    arr = semi if layout == "soa" else semi.to_aos()

    got_inv = ss.inv(arr)
    ref_inv = dn.inv(dense)
    _assert_array_matches(got_inv, ref_inv)

    got_det_e = ss.det(arr, singular="error")
    got_det_x = ss.det(arr, singular="exact")
    ref_det = dn.det(dense, singular="exact")
    _assert_array_matches(got_det_e, ref_det)
    _assert_array_matches(got_det_x, ref_det)

    for idx in np.ndindex(shape[:-2]):

        _assert_array_matches(got_inv[idx], ss.inv(semi[idx]))
        _assert_scalar_matches(got_det_e[idx], ss.det(semi[idx]))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 3. Semi-sparse Gauss solve and det(singular=) with late singular point leaving out unchanged
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("n", (2, 4, 5))
def test_fe_solve_late_singular_leaves_out_unchanged(n):
    """
    When the last integration point of an ``oarrssfe`` system is singular, ``solve(..., out=out)``
    raises ``LinAlgError`` and leaves ``out`` bit-for-bit unchanged.
    """

    rng = np.random.default_rng(700 + n)
    nip = 4
    k_coeffs = _rand_square_coeffs(rng, (nip, n, n), singular_real=False)
    # Make only the last point singular.
    k_coeffs[()][nip - 1, 0, :] = 0.0
    b_coeffs = {
        (): rng.uniform(-1.0, 1.0, size=(nip, n, 2)),
        (1,): rng.uniform(-0.5, 0.5, size=(nip, n, 2)),
    }
    fe_k = _make_fe_from_coeffs(k_coeffs)
    fe_b = _make_fe_from_coeffs(b_coeffs)

    sentinel = ss.zeros((n, 2), nip=nip, bases=_BASES, order=2)
    for ip in range(nip):

        pt = ss.zeros((n, 2), bases=_BASES, order=2)
        pt.get_block(0, writeable=True)[...] = 123.5 + ip
        pt.get_block(1, writeable=True)[...] = -45.25 - ip
        sentinel.set_ip(ip, pt)

    # end for

    before_real = np.array(sentinel.real, copy=True)
    before_e1 = np.array(sentinel.get_im(1), copy=True)

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        ss.solve(fe_k, fe_b, out=sentinel)

    # end with

    np.testing.assert_array_equal(np.asarray(sentinel.real), before_real)
    np.testing.assert_array_equal(np.asarray(sentinel.get_im(1)), before_e1)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", (2, 4))
def test_fe_det_late_singular_leaves_out_unchanged(n):
    """
    When the last point of an ``oarrssfe`` matrix is singular, ``det(..., out=out,
    singular='error')`` raises ``LinAlgError`` and leaves ``out`` untouched; ``singular='exact'``
    succeeds and matches per-point exact determinants.
    """

    rng = np.random.default_rng(800 + n)
    nip = 3
    coeffs = _rand_square_coeffs(rng, (nip, n, n), singular_real=False)
    coeffs[()][nip - 1, -1, :] = 0.0
    fe = _make_fe_from_coeffs(coeffs)

    sentinel = ss.zero(nip=nip, order=2)
    sentinel_vals = np.array([77.0, 88.0, 99.0])
    for ip in range(nip):

        sentinel[ip] = sentinel_vals[ip] + 2.0 * ss.e(1, order=2)

    # end for

    before_real = np.array(sentinel.real, copy=True)
    before_e1 = np.array(sentinel.get_im(1), copy=True)

    with pytest.raises(np.linalg.LinAlgError, match="singular"):

        ss.det(fe, out=sentinel, singular="error")

    # end with

    np.testing.assert_array_equal(np.asarray(sentinel.real), before_real)
    np.testing.assert_array_equal(np.asarray(sentinel.get_im(1)), before_e1)

    got_ex = ss.det(fe, singular="exact")
    for ip in range(nip):

        _, pt_dense = _build_pair({m: v[ip] for m, v in coeffs.items()})
        _assert_scalar_matches(got_ex[ip], dn.det(pt_dense, singular="exact"))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------
