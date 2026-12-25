"""
Phase 8 oracle tests for minimal NumPy protocol support across ``dense``, ``semisparse`` and ``sparse``.

Written from PLAN-ndarray.md (Phase 8: "NumPy protocol, minimal for 2.0.0") and
PLAN-ndarray-contracts.md (section 11). Verifies:

* ``__array_ufunc__ is None`` on every OTI class across all three modules;
* ``ndarray (op) OTI`` and ``OTI (op) ndarray`` for ``+``, ``-``, ``*``, ``/``, ``@`` with
  ``float64``, ``float32``, ``int64`` and ``bool_`` ndarrays, verifying non-commutative order for
  ``-``, ``/`` and ``@``;
* complex, object and string ndarrays do NOT silently coerce (raise ``TypeError``);
* ``sparse.matso`` with a 3-D ``ndarray`` raises ``ValueError`` (rank limit 2), while ``dense`` and
  ``semisparse`` broadcast 3-D ``ndarray`` cleanly.
"""

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.semisparse as ss
import pyoti.sparse as sp


_MODS = {
    "dense": dn,
    "semisparse": ss,
    "sparse": sp,
}

_ALL_CLASSES = (
    dn.omat,
    dn.arro,
    dn.otinum,
    dn.omatfe,
    dn.otife,
    ss.oarrss,
    ss.arrss,
    ss.ssotinum,
    ss.oarrssfe,
    ss.ssotife,
    sp.matso,
    sp.sotinum,
    sp.matsofe,
    sp.sotife,
)

_COERCIBLE_DTYPES = (np.float64, np.float32, np.int64, np.bool_)
_BAD_DTYPES = (
    ("complex128", np.array([[1.0 + 2.0j, 2.0], [3.0, 4.0 - 1.0j]], dtype=np.complex128)),
    ("complex64", np.array([[1.0 + 1.0j, 2.0], [3.0, 4.0]], dtype=np.complex64)),
    ("object", np.array([[object(), object()], [object(), object()]], dtype=object)),
    ("str", np.array([["a", "b"], ["c", "d"]], dtype=str)),
    ("bytes", np.array([[b"a", b"b"], [b"c", b"d"]], dtype=bytes)),
)


# ********************************************************************************************************
def _make_array(mod_name, kind, real_vals, nip=0):
    """
    Build an OTI test operand of the given module and class kind.

    Parameters
    ----------
    mod_name : str
        ``'dense'``, ``'semisparse'`` or ``'sparse'``.
    kind : str
        ``'soa'``, ``'aos'``, ``'scalar'`` or ``'fe'``.
    real_vals : np.ndarray
        Base real values.
    nip : int, optional
        Integration point count for Gauss arrays.

    Returns
    -------
    object
        Constructed OTI object carrying nonzero first-order ``e(1)`` derivative.
    """

    mod = _MODS[mod_name]
    e1 = mod.e(1, order=1)

    if kind == "scalar":

        return float(np.ravel(real_vals)[0]) + 0.5 * e1

    # end if

    if kind == "fe":

        fe = mod.zeros(real_vals.shape, nip=nip, order=1)

        if hasattr(fe, "set_ip"):

            for ip in range(nip):

                pt = mod.array(real_vals + ip) + 0.25 * e1
                fe.set_ip(ip, pt)

            # end for

        else:

            for ip in range(nip):

                for r in range(real_vals.shape[0]):

                    for c in range(real_vals.shape[1]):

                        fe.set_ijk(float(real_vals[r, c] + ip) + 0.25 * e1, r, c, ip)

                    # end for

                # end for

            # end for

        # end if

        return fe

    # end if

    arr = mod.array(real_vals, order=1) + 0.25 * e1

    if kind == "aos":

        return arr.to_aos()

    # end if

    return arr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _real_of(obj):
    """
    Extract the real part of an OTI object as a float64 NumPy array (or scalar array).

    Parameters
    ----------
    obj : object
        OTI array, scalar or Gauss array.

    Returns
    -------
    np.ndarray
        Float64 copy of the real part.
    """

    if isinstance(obj, sp.matsofe):

        return np.transpose(np.asarray(obj.real_numpy, dtype=np.float64), (2, 0, 1))

    # end if

    return np.asarray(obj.real, dtype=np.float64)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _operand_specs():
    """
    Return the ``(mod_name, kind)`` matrix requested across the three algebras.

    Returns
    -------
    list of tuple
        ``(mod_name, kind)`` pairs.
    """

    return [
        ("dense", "soa"),
        ("dense", "aos"),
        ("dense", "scalar"),
        ("dense", "fe"),
        ("semisparse", "soa"),
        ("semisparse", "aos"),
        ("semisparse", "scalar"),
        ("semisparse", "fe"),
        ("sparse", "soa"),
        ("sparse", "scalar"),
        ("sparse", "fe"),
    ]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _make_nd(dtype, base):
    """
    Cast a positive base matrix to ``dtype`` (keeping nonzero entries for division).

    Parameters
    ----------
    dtype : numpy dtype
        One of ``float64``, ``float32``, ``int64``, ``bool_``.
    base : np.ndarray
        Float64 source matrix.

    Returns
    -------
    np.ndarray
        Typed array.
    """

    if dtype is np.bool_:

        return np.array([[True, True], [True, True]], dtype=np.bool_)

    # end if

    return base.astype(dtype)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 1. __array_ufunc__ is None on every OTI class across all three modules
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("cls", _ALL_CLASSES, ids=lambda c: f"{c.__module__}.{c.__name__}")
def test_array_ufunc_is_none(cls):
    """
    Every OTI class sets ``__array_ufunc__ = None`` so NumPy defers to OTI reflected operators.
    """

    assert getattr(cls, "__array_ufunc__", "MISSING") is None

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 2. ndarray (op) OTI and OTI (op) ndarray with float64, float32, int64, bool_
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("mod_name,kind", _operand_specs())
@pytest.mark.parametrize("dtype", _COERCIBLE_DTYPES, ids=lambda d: d.__name__)
def test_ndarray_binary_ops_both_orders_and_noncommutativity(mod_name, kind, dtype):
    """
    Verify ``+``, ``-``, ``*``, ``/`` work in both operand orders with ``float64``, ``float32``,
    ``int64`` and ``bool_`` ndarrays, preserving non-commutative ``-`` and ``/`` order.
    """

    base_oti = np.array([[2.0, 5.0], [3.0, 4.0]], dtype=np.float64)
    base_nd = np.array([[7.0, 2.0], [11.0, 3.0]], dtype=np.float64)
    nd = _make_nd(dtype, base_nd)
    nd_f = nd.astype(np.float64)

    oti = _make_array(mod_name, kind, base_oti, nip=2 if kind == "fe" else 0)
    oti_r = _real_of(oti)

    if kind == "fe":

        # Broadcast 2-D ndarray across the integration points.
        nd_ref = nd_f[None, :, :]

    elif kind == "scalar":

        nd_ref = nd_f

    else:

        nd_ref = nd_f

    # end if

    for left_got, right_got, left_ref, right_ref in (
        (nd + oti, oti + nd, nd_ref + oti_r, oti_r + nd_ref),
        (nd - oti, oti - nd, nd_ref - oti_r, oti_r - nd_ref),
        (nd * oti, oti * nd, nd_ref * oti_r, oti_r * nd_ref),
        (nd / oti, oti / nd, nd_ref / oti_r, oti_r / nd_ref),
    ):

        assert not isinstance(left_got, np.ndarray)
        assert not isinstance(right_got, np.ndarray)
        np.testing.assert_allclose(_real_of(left_got), left_ref, rtol=1e-12, atol=1e-13)
        np.testing.assert_allclose(_real_of(right_got), right_ref, rtol=1e-12, atol=1e-13)

    # end for

    # Confirm non-commutativity explicitly for - and /.
    assert not np.allclose(_real_of(nd - oti), _real_of(oti - nd))
    assert not np.allclose(_real_of(nd / oti), _real_of(oti / nd))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize(
    "mod_name,kind",
    (
        ("dense", "soa"),
        ("dense", "aos"),
        ("dense", "fe"),
        ("semisparse", "soa"),
        ("semisparse", "aos"),
        ("semisparse", "fe"),
        ("sparse", "soa"),
        ("sparse", "fe"),
    ),
)
@pytest.mark.parametrize("dtype", _COERCIBLE_DTYPES, ids=lambda d: d.__name__)
def test_ndarray_matmul_both_orders_noncommutative(mod_name, kind, dtype):
    """
    Verify ``ndarray @ OTI`` and ``OTI @ ndarray`` preserve matrix multiplication order for all
    coercible dtypes.
    """

    base_oti = np.array([[1.0, 2.0], [3.0, 4.0]], dtype=np.float64)
    base_nd = np.array([[5.0, 1.0], [2.0, 3.0]], dtype=np.float64)
    nd = _make_nd(dtype, base_nd)
    nd_f = nd.astype(np.float64)

    oti = _make_array(mod_name, kind, base_oti, nip=2 if kind == "fe" else 0)
    oti_r = _real_of(oti)

    left_got = nd @ oti
    right_got = oti @ nd

    assert not isinstance(left_got, np.ndarray)
    assert not isinstance(right_got, np.ndarray)
    np.testing.assert_allclose(_real_of(left_got), nd_f @ oti_r, rtol=1e-12, atol=1e-13)
    np.testing.assert_allclose(_real_of(right_got), oti_r @ nd_f, rtol=1e-12, atol=1e-13)

    if dtype is not np.bool_:

        assert not np.allclose(_real_of(left_got), _real_of(right_got))

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 3. Complex / object / string ndarrays do NOT silently coerce
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("mod_name,kind", _operand_specs())
@pytest.mark.parametrize("dtype_name,bad_nd", _BAD_DTYPES, ids=[p[0] for p in _BAD_DTYPES])
def test_bad_ndarray_dtypes_raise_type_error(mod_name, kind, dtype_name, bad_nd):
    """
    Complex, object and string/bytes ndarrays must raise ``TypeError`` instead of coercing silently
    in ``+``, ``-``, ``*``, ``/`` and ``@``.
    """

    base_oti = np.array([[2.0, 3.0], [4.0, 5.0]], dtype=np.float64)
    oti = _make_array(mod_name, kind, base_oti, nip=2 if kind == "fe" else 0)

    ops = (
        lambda a, b: a + b,
        lambda a, b: a - b,
        lambda a, b: a * b,
        lambda a, b: a / b,
    )

    if kind != "scalar":

        ops = ops + (lambda a, b: a @ b,)

    # end if

    for op in ops:

        with pytest.raises(TypeError):

            op(bad_nd, oti)

        # end with

        with pytest.raises(TypeError):

            op(oti, bad_nd)

        # end with

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 4. Sparse 3-D ndarray raises ValueError (rank limit 2); dense & semisparse broadcast 3-D cleanly
# ********************************************************************************************************


# ********************************************************************************************************
def test_sparse_3d_ndarray_raises_value_error():
    """
    ``pyoti.sparse.matso`` keeps its rank limit of 2 and raises ``ValueError`` against a 3-D
    ``ndarray`` in both operand orders.
    """

    mat = sp.array([[1.0, 2.0], [3.0, 4.0]], order=1) + 0.5 * sp.e(1, order=1)
    nd3 = np.arange(8.0, dtype=np.float64).reshape(2, 2, 2) + 1.0

    for expr in (
        lambda: nd3 + mat,
        lambda: mat + nd3,
        lambda: nd3 - mat,
        lambda: mat - nd3,
        lambda: nd3 * mat,
        lambda: mat * nd3,
        lambda: nd3 / mat,
        lambda: mat / nd3,
        lambda: nd3 @ mat,
        lambda: mat @ nd3,
    ):

        with pytest.raises(ValueError, match="at most 2 dimensions"):

            expr()

        # end with

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("mod_name", ("dense", "semisparse"))
def test_dense_and_semisparse_broadcast_3d_ndarray(mod_name):
    """
    ``dense.omat`` and ``semisparse.oarrss`` broadcast cleanly with 3-D ``ndarray`` operands in
    both orders for arithmetic and batched matmul.
    """

    mod = _MODS[mod_name]
    base_oti = np.array([[1.0, 2.0], [3.0, 4.0]], dtype=np.float64)
    mat = mod.array(base_oti, order=1) + 0.5 * mod.e(1, order=1)
    nd3 = np.arange(12.0, dtype=np.float64).reshape(3, 2, 2) + 1.0

    for got, ref in (
        (nd3 + mat, nd3 + base_oti),
        (mat + nd3, base_oti + nd3),
        (nd3 - mat, nd3 - base_oti),
        (mat - nd3, base_oti - nd3),
        (nd3 * mat, nd3 * base_oti),
        (mat * nd3, base_oti * nd3),
        (nd3 / mat, nd3 / base_oti),
        (mat / nd3, base_oti / nd3),
        (nd3 @ mat, nd3 @ base_oti),
        (mat @ nd3, base_oti @ nd3),
    ):

        assert got.shape == (3, 2, 2)
        assert not isinstance(got, np.ndarray)
        np.testing.assert_allclose(_real_of(got), ref, rtol=1e-12, atol=1e-13)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------
