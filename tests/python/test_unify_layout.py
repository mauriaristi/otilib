"""
Independent Python oracle tests for Phase U layout, view, and broadcast parity.

Written from ``PLAN-ndarray.md`` ("Phase U"), ``PLAN-ndarray-contracts.md`` (sections 3, 11.2-11.5),
and ``build-orch/briefs/U-oracle-py.md``:

* C-order, F-order, and mixed-layout operands give the same real and imaginary values as compact
  F-order copies, for dense and semi-sparse.
* Strided, reversed, transposed, and higher-rank views match compact F-order copies.
* Broadcasting (scalar, row/col, rank extension, multi-axis) with C, F, and mixed layouts matches
  compact F-order copies.
* Cross-algebra parity rows reuse the namespace and outcome helpers of
  ``tests/python/test_parity_2_0.py``.

Semi-sparse ``layout=`` and non-trivial broadcasting are marked ``xfail(strict=True)`` on the
current ``99fa4f76`` tree where those features have not landed yet.
"""

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.semisparse as ss
import tests.python.test_parity_2_0 as p2

_XFAIL_SS_LAYOUT = pytest.mark.xfail(
    strict=True,
    reason="Phase U: semi-sparse creators do not accept layout= yet",
)

_XFAIL_SS_BCAST = pytest.mark.xfail(
    strict=True,
    reason="Phase U/8: semi-sparse broadcasting beyond equal shapes and scalars",
)

_LAYOUTS = ("F", "C")
_LAYOUT_PAIRS = (("F", "F"), ("F", "C"), ("C", "F"), ("C", "C"))
_BINARY_OPS = ("sum", "sub", "mul", "div")
_SCALAR_ARG_OPS = (("pow", 2.3), ("logb", 2.0))
_UNARY_OPS = ("neg", "abs", "sin", "cos", "exp", "log", "sqrt", "tanh", "cbrt", "erf")


# ********************************************************************************************************
# Helpers
# ********************************************************************************************************


# ********************************************************************************************************
def _build(mod, data, bases=(1, 2), order=2, layout="F"):
    """
    Build an SoA array with a requested layout, active basis set, and truncation order.

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    data : array_like
        Real entries.
    bases : tuple of int, optional
        Basis labels to populate with nonzero coefficients.
    order : int, optional
        Truncation order.
    layout : str, optional
        ``'F'`` or ``'C'``.

    Returns
    -------
    omat or oarrss
        The constructed array.
    """

    arr = np.array(data, dtype=float)
    kwargs = {"order": order}

    if mod is dn:

        kwargs["layout"] = layout
        res = mod.array(arr, **kwargs)

        for idx, b in enumerate(bases):

            res = res + (0.04 * (idx + 1)) * mod.e(b, order=order)

        # end for

        return res

    # end if

    if layout != "F":

        res = mod.array(arr, order=order, layout=layout)

    else:

        res = mod.array(arr, order=order)

    # end if

    for idx, b in enumerate(bases):

        res = res + (0.04 * (idx + 1)) * mod.e(b, order=order)

    # end for

    return res

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _compact_f(mod, arr):
    """
    Materialize a compact F-order copy of an array (preserving all OTI coefficients).

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    arr : omat or oarrss
        Source array or view.

    Returns
    -------
    omat or oarrss
        Compact F-order copy.
    """

    if mod is dn:

        return mod.array(arr, order=arr.order, layout="F")

    # end if

    return arr.copy()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_all_coeffs_close(got, ref, rtol=1e-12, atol=1e-12):
    """
    Assert matching shape, real part, order-1 blocks, and an order-2 diagonal block.

    Parameters
    ----------
    got : omat or oarrss or otinum or ssotinum
        Computed result.
    ref : omat or oarrss or otinum or ssotinum
        Reference result from compact F-order inputs.
    rtol : float, optional
        Relative tolerance.
    atol : float, optional
        Absolute tolerance.
    """

    assert p2._shape_of(got) == p2._shape_of(ref)
    np.testing.assert_allclose(p2._real_of(got), p2._real_of(ref), rtol=rtol, atol=atol)

    bases = tuple(sorted(set(getattr(got, "active_bases", ())) | set(getattr(ref, "active_bases", ()))))

    for b in bases:

        np.testing.assert_allclose(np.asarray(got.get_im(b), dtype=float),
                                   np.asarray(ref.get_im(b), dtype=float), rtol=rtol, atol=atol)

    # end for

    order = min(getattr(got, "order", 0), getattr(ref, "order", 0))

    if order >= 2 and bases:

        b0 = bases[0]
        np.testing.assert_allclose(np.asarray(got.get_im([b0, b0]), dtype=float),
                                   np.asarray(ref.get_im([b0, b0]), dtype=float), rtol=rtol, atol=atol)

    # end if

    if order >= 2 and len(bases) >= 2:

        b0, b1 = bases[0], bases[1]
        np.testing.assert_allclose(np.asarray(got.get_im([b0, b1]), dtype=float),
                                   np.asarray(ref.get_im([b0, b1]), dtype=float), rtol=rtol, atol=atol)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Dense: C-order, F-order, and mixed layouts
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("la,lb", _LAYOUT_PAIRS)
@pytest.mark.parametrize("op", _BINARY_OPS)
def test_dense_binary_layouts_match_compact_f(la, lb, op):
    """
    Binary elementwise operations with any combination of C and F layouts match compact F-order
    copies on real and imaginary parts.

    Parameters
    ----------
    la : str
        Layout of left operand.
    lb : str
        Layout of right operand.
    op : str
        Function name.
    """

    a = _build(dn, [[2.5, 3.0, 3.5], [4.0, 4.5, 5.0]], bases=(1, 2), order=2, layout=la)
    b = _build(dn, [[1.5, 2.0, 2.5], [3.0, 1.8, 2.2]], bases=(1, 2), order=2, layout=lb)
    af = _compact_f(dn, a)
    bf = _compact_f(dn, b)
    fn = getattr(dn, op)

    _assert_all_coeffs_close(fn(a, b), fn(af, bf))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize("op", _UNARY_OPS)
def test_dense_unary_layouts_match_compact_f(layout, op):
    """
    Unary elementwise operations on C-order and F-order arrays match compact F-order copies.

    Parameters
    ----------
    layout : str
        Operand layout.
    op : str
        Function name.
    """

    a = _build(dn, [[0.3, 0.5, 0.7], [0.9, 1.1, 1.3]], bases=(1, 2), order=2, layout=layout)
    af = _compact_f(dn, a)
    fn = getattr(dn, op)

    _assert_all_coeffs_close(fn(a), fn(af))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize("op,arg", _SCALAR_ARG_OPS)
def test_dense_scalar_arg_math_layouts_match_compact_f(layout, op, arg):
    """
    ``pow`` and ``logb`` (scalar exponent/base) on C-order and F-order arrays match compact
    F-order copies on real and imaginary parts.

    Parameters
    ----------
    layout : str
        Operand layout.
    op : str
        Function name.
    arg : float
        Scalar exponent or logarithm base.
    """

    a = _build(dn, [[2.5, 3.0, 3.5], [4.0, 4.5, 5.0]], bases=(1, 2), order=2, layout=layout)
    af = _compact_f(dn, a)
    fn = getattr(dn, op)

    _assert_all_coeffs_close(fn(a, arg), fn(af, arg))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("la,lb", _LAYOUT_PAIRS)
@pytest.mark.parametrize("op", ("matmul", "dot", "dot_product", "trunc_dot", "trunc_sub"))
def test_dense_matrix_ops_mixed_layouts_match_compact_f(la, lb, op):
    """
    Matrix and order-utility binary operations on C, F, and mixed operands match compact F-order
    copies.

    Parameters
    ----------
    la : str
        Layout of left operand.
    lb : str
        Layout of right operand.
    op : str
        Operation name.
    """

    a = _build(dn, p2.SQ3, bases=(1, 2), order=2, layout=la)
    b = _build(dn, p2.SQ3 + np.eye(3) * 0.5, bases=(1, 2), order=2, layout=lb)
    af = _compact_f(dn, a)
    bf = _compact_f(dn, b)

    if op == "trunc_dot":

        got = dn.trunc_dot(1, a, 1, b)
        ref = dn.trunc_dot(1, af, 1, bf)

    elif op == "trunc_sub":

        got = dn.trunc_sub(1, a, b)
        ref = dn.trunc_sub(1, af, bf)

    else:

        fn = getattr(dn, op)
        got = fn(a, b)
        ref = fn(af, bf)

    # end if

    _assert_all_coeffs_close(got, ref)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
def test_dense_linalg_layouts_match_compact_f(layout):
    """
    ``inv``, ``det``, ``transpose``, ``norm``, ``inv_block``, and ``solve`` on C-order and F-order
    matrices match compact F-order copies.

    Parameters
    ----------
    layout : str
        Input layout.
    """

    a = _build(dn, p2.HILB4, bases=(1, 2), order=2, layout=layout)
    b = _build(dn, [[1.0, 0.5], [2.0, -1.0], [0.5, 1.5], [3.0, 0.2]],
               bases=(1, 2), order=2, layout=layout)
    af = _compact_f(dn, a)
    bf = _compact_f(dn, b)

    _assert_all_coeffs_close(dn.inv(a), dn.inv(af))
    _assert_all_coeffs_close(dn.inv_block(a), dn.inv_block(af))
    _assert_all_coeffs_close(dn.det(a), dn.det(af))
    _assert_all_coeffs_close(dn.transpose(a), dn.transpose(af))
    _assert_all_coeffs_close(dn.norm(a), dn.norm(af))
    _assert_all_coeffs_close(dn.solve(a, b), dn.solve(af, bf))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Dense: strided, reversed, transposed, and 3-D views
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("layout", _LAYOUTS)
@pytest.mark.parametrize(
    "view_name",
    ("strided", "rev_rows", "rev_cols", "rev_both", "transpose", "step_rev"),
)
def test_dense_views_match_compact_f(layout, view_name):
    """
    Elementwise and matrix operations on strided, reversed, and transposed views of C and F arrays
    match compact F-order copies of those views.

    Parameters
    ----------
    layout : str
        Base array layout.
    view_name : str
        View construction.
    """

    base = _build(dn, p2.M56[:4, :4] + 2.0, bases=(1, 2), order=2, layout=layout)
    other = _build(dn, p2.M56[:4, :4] + 5.0, bases=(1, 2), order=2, layout="F")

    if view_name == "strided":

        v = base[::2, ::2]
        w = other[::2, ::2]

    elif view_name == "rev_rows":

        v = base[::-1, :]
        w = other[::-1, :]

    elif view_name == "rev_cols":

        v = base[:, ::-1]
        w = other[:, ::-1]

    elif view_name == "rev_both":

        v = base[::-1, ::-1]
        w = other[::-1, ::-1]

    elif view_name == "transpose":

        v = base.T
        w = other.T

    else:

        v = base[::2, ::-2]
        w = other[::2, ::-2]

    # end if

    vc = _compact_f(dn, v)
    wc = _compact_f(dn, w)

    _assert_all_coeffs_close(dn.sum(v, w), dn.sum(vc, wc))
    _assert_all_coeffs_close(dn.mul(v, w), dn.mul(vc, wc))
    _assert_all_coeffs_close(dn.sin(v), dn.sin(vc))
    _assert_all_coeffs_close(dn.matmul(v, w.T), dn.matmul(vc, wc.T))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("la,lb", _LAYOUT_PAIRS)
@pytest.mark.parametrize(
    "sa,sb",
    (
        ((2, 3), ()),
        ((2, 3), (3,)),
        ((2, 3), (1, 3)),
        ((2, 1), (1, 3)),
        ((2, 1, 4), (1, 3, 4)),
        ((2, 1, 4), (3, 1)),
    ),
)
def test_dense_broadcast_layouts_match_compact_f(la, lb, sa, sb):
    """
    Broadcasting across C, F, and mixed layouts (0-D, 1-D, 2-D, and 3-D shapes) matches compact
    F-order copies.

    Parameters
    ----------
    la : str
        Layout of left operand.
    lb : str
        Layout of right operand.
    sa : tuple of int
        Left operand shape.
    sb : tuple of int
        Right operand shape.
    """

    na = int(np.prod(sa)) if sa else 1
    nb = int(np.prod(sb)) if sb else 1
    da = (p2._ramp(na).reshape(sa) * 0.25 + 1.0) if sa else 1.5
    db = (p2._ramp(nb).reshape(sb) * 0.2 + 0.8) if sb else 2.0
    a = _build(dn, da, bases=(1, 2), order=2, layout=la)
    b = _build(dn, db, bases=(1, 2), order=2, layout=lb)
    af = _compact_f(dn, a)
    bf = _compact_f(dn, b)

    _assert_all_coeffs_close(dn.sum(a, b), dn.sum(af, bf))
    _assert_all_coeffs_close(dn.mul(a, b), dn.mul(af, bf))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_dense_3d_permuted_views_match_compact_f():
    """
    Operations on transposed (``.T``) and sliced 3-D C-order and F-order arrays match compact
    F-order copies.
    """

    raw = (np.arange(24.0).reshape(2, 3, 4) + 1.0) * 0.1

    for layout in _LAYOUTS:

        a = _build(dn, raw, bases=(1, 2), order=2, layout=layout)
        ap = a.T
        af = _compact_f(dn, ap)
        _assert_all_coeffs_close(dn.exp(ap), dn.exp(af))
        rev = ap[:, ::-1, :]
        _assert_all_coeffs_close(dn.sum(ap, rev), dn.sum(af, _compact_f(dn, rev)))
        strided = a[::2, :, ::-1]
        _assert_all_coeffs_close(dn.sin(strided), dn.sin(_compact_f(dn, strided)))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Semi-sparse: views, layouts, and broadcasting
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize(
    "view_name",
    ("strided", "rev_rows", "rev_cols", "rev_both", "transpose", "step_rev"),
)
def test_semisparse_views_match_compact_f(view_name):
    """
    Elementwise and matrix operations on sliced, reversed, and transposed semi-sparse arrays match
    compact copies.

    Parameters
    ----------
    view_name : str
        Slice or transpose selector.
    """

    base = _build(ss, p2.M56[:4, :4] + 2.0, bases=(1, 3), order=2)
    other = _build(ss, p2.M56[:4, :4] + 5.0, bases=(1, 3), order=2)

    if view_name == "strided":

        v = base[::2, ::2]
        w = other[::2, ::2]

    elif view_name == "rev_rows":

        v = base[::-1, :]
        w = other[::-1, :]

    elif view_name == "rev_cols":

        v = base[:, ::-1]
        w = other[:, ::-1]

    elif view_name == "rev_both":

        v = base[::-1, ::-1]
        w = other[::-1, ::-1]

    elif view_name == "transpose":

        v = base.T
        w = other.T

    else:

        v = base[::2, ::-2]
        w = other[::2, ::-2]

    # end if

    vc = v.copy()
    wc = w.copy()

    _assert_all_coeffs_close(ss.sum(v, w), ss.sum(vc, wc))
    _assert_all_coeffs_close(ss.mul(v, w), ss.mul(vc, wc))
    _assert_all_coeffs_close(ss.sin(v), ss.sin(vc))
    _assert_all_coeffs_close(ss.matmul(v, w.T), ss.matmul(vc, wc.T))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@_XFAIL_SS_LAYOUT
@pytest.mark.parametrize("la,lb", (("F", "C"), ("C", "F"), ("C", "C")))
@pytest.mark.parametrize("op", ("sum", "mul", "matmul"))
def test_semisparse_c_and_mixed_layouts_match_compact_f(la, lb, op):
    """
    Semi-sparse binary and matrix operations on C-order and mixed C/F layouts match compact F-order
    copies.

    Parameters
    ----------
    la : str
        Layout of left operand.
    lb : str
        Layout of right operand.
    op : str
        Operation name.
    """

    a = _build(ss, p2.SQ3, bases=(1, 3), order=2, layout=la)
    b = _build(ss, p2.SQ3 + np.eye(3) * 0.5, bases=(1, 3), order=2, layout=lb)
    af = _compact_f(ss, a)
    bf = _compact_f(ss, b)
    fn = getattr(ss, op)

    _assert_all_coeffs_close(fn(a, b), fn(af, bf))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("sa,sb", (((2, 3), ()), ((), (2, 3)), ((2, 3), (2, 3))))
def test_semisparse_scalar_and_equal_broadcast(sa, sb):
    """
    Equal-shape and scalar/0-D semi-sparse operations match compact copies.

    Parameters
    ----------
    sa : tuple of int
        Left operand shape.
    sb : tuple of int
        Right operand shape.
    """

    da = (p2._ramp(int(np.prod(sa))).reshape(sa) + 1.0) if sa else 1.5
    db = (p2._ramp(int(np.prod(sb))).reshape(sb) + 0.5) if sb else 2.0
    a = _build(ss, da, bases=(1, 3), order=2)
    b = _build(ss, db, bases=(1, 3), order=2)
    af = a.copy()
    bf = b.copy()

    _assert_all_coeffs_close(ss.sum(a, b), ss.sum(af, bf))
    _assert_all_coeffs_close(ss.mul(a, b), ss.mul(af, bf))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@_XFAIL_SS_BCAST
@pytest.mark.parametrize("sa,sb", (((2, 3), (3,)), ((2, 3), (1, 3)), ((2, 1), (1, 3))))
def test_semisparse_general_broadcast_matches_dense(sa, sb):
    """
    General NumPy broadcasting in semi-sparse matches ``pyoti.dense`` on the same inputs.

    Parameters
    ----------
    sa : tuple of int
        Left operand shape.
    sb : tuple of int
        Right operand shape.
    """

    da = p2._ramp(int(np.prod(sa))).reshape(sa) + 1.0
    db = p2._ramp(int(np.prod(sb))).reshape(sb) + 0.5
    sa_arr = _build(ss, da, bases=(1, 2), order=2)
    sb_arr = _build(ss, db, bases=(1, 2), order=2)
    da_arr = _build(dn, da, bases=(1, 2), order=2)
    db_arr = _build(dn, db, bases=(1, 2), order=2)

    _assert_all_coeffs_close(ss.sum(sa_arr, sb_arr), dn.sum(da_arr, db_arr))
    _assert_all_coeffs_close(ss.mul(sa_arr, sb_arr), dn.mul(da_arr, db_arr))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Cross-algebra rows reusing test_parity_2_0 helpers
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("dense", "semisparse", "sparse"))
@pytest.mark.parametrize(
    "case_name,fn",
    (
        ("slice_sum", lambda ns: ns.sum(p2._a(ns, p2.M34)[::2, ::2], p2._a(ns, p2.M34)[::2, 1::2])),
        ("rev_mul", lambda ns: ns.mul(p2._a(ns, p2.M34)[::-1, ::-1], p2._a(ns, p2.M34)[:, ::-1])),
        ("trans_mm", lambda ns: ns.matmul(p2._a(ns, p2.M34).T, p2._a(ns, p2.M34))),
        ("solve_sq", lambda ns: ns.solve(p2._a(ns, p2.SQ3), p2._a(ns, [1.0, 2.0, 3.0]))),
        ("inv_hilb", lambda ns: ns.inv(p2._a(ns, p2.HILB4))),
    ),
)
def test_cross_algebra_view_and_layout_parity(alg, case_name, fn):
    """
    Cross-algebra parity for sliced, reversed, transposed, and linear-algebra calls using the
    helpers of ``tests/python/test_parity_2_0.py``.

    Parameters
    ----------
    alg : str
        Algebra name.
    case_name : str
        Case identifier.
    fn : callable
        Case taking a ``test_parity_2_0`` namespace.
    """

    want = p2._run(fn, p2.NP)
    got = p2._run(fn, p2.NSS[alg])

    assert got.raised is None, (case_name, alg, got.raised, got.message)
    assert got.kind == want.kind, (case_name, alg, got.kind, want.kind)
    assert got.shape == want.shape, (case_name, alg, got.shape, want.shape)
    np.testing.assert_allclose(got.values, want.values, rtol=1e-11, atol=1e-11)

# end function
# --------------------------------------------------------------------------------------------------------
