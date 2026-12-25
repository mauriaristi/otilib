"""
Independent Python oracle tests for Phase U ``out=`` semantics (dense and semi-sparse).

Written from ``PLAN-ndarray.md`` ("Phase U"), ``PLAN-ndarray-contracts.md`` (sections 3.3, 3.4,
11.5 S1b, 11.6 G1-G4), and ``build-orch/briefs/U-oracle-py.md``:

* For every public function taking ``out=``, ``out`` is the same Python object and keeps the same
  native buffer pointer after the call (written in place by the C ``_to`` function, no
  allocate-then-swap).
* A reservation made on ``out`` at creation (``nbases=`` / ``order=`` in dense; ``bases=`` /
  ``order=`` in semi-sparse) is kept after writing a smaller-layout result.
* A read-only ``out`` raises and leaves the underlying memory unchanged; a failing call leaves
  ``out`` unchanged (values, order, active bases, and buffer pointer).
* An ``out`` overlapping an operand (the same object, a view, a reversed view, or a transposed
  view) produces the same values as the call without ``out=``.
"""

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.semisparse as ss

MODS = {"dense": dn, "semisparse": ss}
ALGS = ("dense", "semisparse")

_UNARY_OPS = (
    "neg",
    "abs",
    "sin",
    "cos",
    "tan",
    "asin",
    "acos",
    "atan",
    "sinh",
    "cosh",
    "tanh",
    "asinh",
    "acosh",
    "atanh",
    "exp",
    "log",
    "log10",
    "sqrt",
    "cbrt",
    "erf",
)

_BINARY_OPS = ("sum", "sub", "mul", "div", "pow", "logb")


# ********************************************************************************************************
# Helpers
# ********************************************************************************************************


# ********************************************************************************************************
def _buf_ptr(arr):
    """
    Read the data pointer of block 0 without leaving a live export pinning the array.

    Parameters
    ----------
    arr : omat or oarrss
        SoA array.

    Returns
    -------
    int
        Address of block 0's first element.
    """

    view = arr.get_block(0)
    ptr = int(view.__array_interface__["data"][0])
    del view

    return ptr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _make_array(mod, data, bases=(1, 2), order=2):
    """
    Build an SoA array from real data with an active basis set and truncation order.

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    data : array_like
        Real entries.
    bases : tuple of int, optional
        Basis labels to activate.
    order : int, optional
        Truncation order.

    Returns
    -------
    omat or oarrss
        The constructed array, carrying a nonzero imaginary part in each requested basis.
    """

    arr = np.array(data, dtype=float)
    out = mod.zeros(arr.shape, order=order, bases=bases)
    out = out + mod.array(arr, order=order)

    for idx, b in enumerate(bases):

        out = out + (0.05 * (idx + 1)) * mod.e(b, order=order)

    # end for

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _make_reserved(mod, shape, bases=(1, 2, 3, 4), order=3):
    """
    Create a zero holder with a layout reservation for ``dense`` or ``semisparse``.

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    shape : tuple of int
        Array shape.
    bases : tuple of int, optional
        Reserved basis labels.
    order : int, optional
        Reserved truncation order.

    Returns
    -------
    omat or oarrss
        Reserved holder.
    """

    if mod is dn:

        return mod.zeros(shape, nbases=max(bases), order=order)

    # end if

    return mod.zeros(shape, bases=list(bases), order=order)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _snapshot_oti(arr):
    """
    Capture real values, active bases, truncation order, and all direction coefficients.

    Parameters
    ----------
    arr : omat or oarrss
        SoA array.

    Returns
    -------
    tuple
        ``(real_copy, active_bases, order, blocks_dict)``.
    """

    real_copy = np.array(arr.real, dtype=float, copy=True)
    active = tuple(arr.active_bases)
    order = int(arr.order)
    blocks = {}

    for b in active:

        blocks[b] = np.array(arr.get_im(b), dtype=float, copy=True)

    # end for

    if order >= 2 and active:

        b0 = active[0]
        blocks[(b0, b0)] = np.array(arr.get_im([b0, b0]), dtype=float, copy=True)

    # end if

    return real_copy, active, order, blocks

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_same_oti(got, ref, rtol=1e-12, atol=1e-12):
    """
    Assert that two OTI arrays or scalars agree on real and low-order imaginary parts.

    Parameters
    ----------
    got : object
        Array or scalar to check.
    ref : object
        Reference array or scalar.
    rtol : float, optional
        Relative tolerance.
    atol : float, optional
        Absolute tolerance.
    """

    np.testing.assert_allclose(np.asarray(got.real, dtype=float),
                               np.asarray(ref.real, dtype=float), rtol=rtol, atol=atol)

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

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _build_call(mod, name):
    """
    Build ``(call_fn, holder_factory, ref_fn)`` for a named module function taking ``out=``.

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    name : str
        Function name.

    Returns
    -------
    tuple
        ``(invoke_with_out, make_holder, invoke_no_out)``.
    """

    if name in _UNARY_OPS:

        base_val = 2.0 if name == "acosh" else 0.4
        x = _make_array(mod, [[base_val, base_val + 0.05], [base_val + 0.1, base_val + 0.15]],
                        bases=(1,), order=1)
        fn = getattr(mod, name)

        return (lambda out: fn(x, out=out)), (lambda: mod.zeros((2, 2), order=1, bases=(1,))), (
            lambda: fn(x)
        )

    # end if

    if name in ("pow", "logb"):

        a = _make_array(mod, [[2.5, 3.0], [3.5, 4.0]], bases=(1,), order=1)
        arg = 2.3 if name == "pow" else 2.0
        fn = getattr(mod, name)

        return (lambda out: fn(a, arg, out=out)), (lambda: mod.zeros((2, 2), order=1, bases=(1,))), (
            lambda: fn(a, arg)
        )

    # end if

    if name in _BINARY_OPS:

        a = _make_array(mod, [[2.5, 3.0], [3.5, 4.0]], bases=(1,), order=1)
        b = _make_array(mod, [[1.5, 2.0], [2.5, 3.0]], bases=(1,), order=1)
        fn = getattr(mod, name)

        return (lambda out: fn(a, b, out=out)), (lambda: mod.zeros((2, 2), order=1, bases=(1,))), (
            lambda: fn(a, b)
        )

    # end if

    if name in ("dot", "matmul"):

        a = _make_array(mod, [[2.0, 1.0], [0.5, 3.0]], bases=(1,), order=1)
        b = _make_array(mod, [[1.0, 2.0], [3.0, 1.0]], bases=(1,), order=1)
        fn = getattr(mod, name)

        return (lambda out: fn(a, b, out=out)), (lambda: mod.zeros((2, 2), order=1, bases=(1,))), (
            lambda: fn(a, b)
        )

    # end if

    if name == "transpose":

        a = _make_array(mod, [[1.0, 2.0, 3.0], [4.0, 5.0, 6.0]], bases=(1,), order=1)

        return (lambda out: mod.transpose(a, out=out)), (
            lambda: mod.zeros((3, 2), order=1, bases=(1,))
        ), (lambda: mod.transpose(a))

    # end if

    if name in ("inv", "inv_block"):

        a = _make_array(mod, [[4.0, 1.0], [1.0, 3.0]], bases=(1,), order=1)
        fn = getattr(mod, name)

        return (lambda out: fn(a, out=out)), (lambda: mod.zeros((2, 2), order=1, bases=(1,))), (
            lambda: fn(a)
        )

    # end if

    if name == "solve":

        a = _make_array(mod, [[4.0, 1.0], [1.0, 3.0]], bases=(1,), order=1)
        b = _make_array(mod, [[1.0], [2.0]], bases=(1,), order=1)

        return (lambda out: mod.solve(a, b, out=out)), (
            lambda: mod.zeros((2, 1), order=1, bases=(1,))
        ), (lambda: mod.solve(a, b))

    # end if

    if name == "lu_solve":

        a = _make_array(mod, [[4.0, 1.0], [1.0, 3.0]], bases=(1,), order=1)
        b = _make_array(mod, [[1.0], [2.0]], bases=(1,), order=1)
        lu = mod.lu_factor(a)

        return (lambda out: mod.lu_solve(lu, b, out=out)), (
            lambda: mod.zeros((2, 1), order=1, bases=(1,))
        ), (lambda: mod.lu_solve(lu, b))

    # end if

    if name == "truncate":

        a = _make_array(mod, [[1.0, 2.0], [3.0, 4.0]], bases=(1,), order=2)

        return (lambda out: mod.truncate(1, a, out=out)), (
            lambda: mod.zeros((2, 2), order=2, bases=(1,))
        ), (lambda: mod.truncate(1, a))

    # end if

    if name in ("get_im", "get_deriv", "extract_im", "extract_deriv"):

        a = _make_array(mod, [[1.0, 2.0], [3.0, 4.0]], bases=(1,), order=2)
        fn = getattr(mod, name)

        return (lambda out: fn(1, a, out=out)), (lambda: mod.zeros((2, 2), order=2, bases=(1,))), (
            lambda: fn(1, a)
        )

    # end if

    if name == "get_order_im":

        a = _make_array(mod, [[1.0, 2.0], [3.0, 4.0]], bases=(1,), order=2)

        return (lambda out: mod.get_order_im(1, a, out=out)), (
            lambda: mod.zeros((2, 2), order=2, bases=(1,))
        ), (lambda: mod.get_order_im(1, a))

    # end if

    if name == "trunc_dot":

        a = _make_array(mod, [[2.0, 1.0], [0.5, 3.0]], bases=(1,), order=2)
        b = _make_array(mod, [[1.0, 2.0], [3.0, 1.0]], bases=(1,), order=2)

        return (lambda out: mod.trunc_dot(1, a, 1, b, out=out)), (
            lambda: mod.zeros((2, 2), order=2, bases=(1,))
        ), (lambda: mod.trunc_dot(1, a, 1, b))

    # end if

    if name == "trunc_sub":

        a = _make_array(mod, [[2.0, 1.0], [0.5, 3.0]], bases=(1,), order=2)
        b = _make_array(mod, [[1.0, 2.0], [3.0, 1.0]], bases=(1,), order=2)

        return (lambda out: mod.trunc_sub(1, a, b, out=out)), (
            lambda: mod.zeros((2, 2), order=2, bases=(1,))
        ), (lambda: mod.trunc_sub(1, a, b))

    # end if

    if name == "interp1d":

        xv = mod.array([[0.0], [1.0], [2.0]], order=1)
        yv = _make_array(mod, [[0.0], [2.0], [5.0]], bases=(1,), order=1)
        x = _make_array(mod, [[0.5], [1.5]], bases=(1,), order=1)

        return (lambda out: mod.interp1d(x, xv, yv, out=out)), (
            lambda: mod.zeros((2, 1), order=1, bases=(1,))
        ), (lambda: mod.interp1d(x, xv, yv))

    # end if

    raise AssertionError(f"unhandled function {name}")

# end function
# --------------------------------------------------------------------------------------------------------


_ARRAY_OUT_OPS = (
    _UNARY_OPS
    + _BINARY_OPS
    + (
        "dot",
        "matmul",
        "transpose",
        "inv",
        "solve",
        "lu_solve",
        "truncate",
        "get_im",
        "get_deriv",
        "get_order_im",
        "extract_im",
        "extract_deriv",
        "trunc_dot",
        "trunc_sub",
        "interp1d",
        "inv_block",
    )
)

_SCALAR_OUT_OPS = ("det", "norm", "dot_product")


# ********************************************************************************************************
# Same Python object and buffer pointer
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("op", _ARRAY_OUT_OPS)
def test_out_returns_same_object_and_matches(alg, op):
    """
    Every array-returning function taking ``out=`` returns the exact ``out`` object with the values
    computed without ``out=``.

    Parameters
    ----------
    alg : str
        Algebra name (``dense`` or ``semisparse``).
    op : str
        Public function name.
    """

    mod = MODS[alg]
    invoke, make_holder, ref_fn = _build_call(mod, op)
    holder = make_holder()
    ret = invoke(holder)
    ref = ref_fn()

    assert ret is holder
    _assert_same_oti(ret, ref)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("op", _ARRAY_OUT_OPS)
def test_out_keeps_same_buffer_pointer(alg, op):
    """
    Every array-returning function taking ``out=`` writes in place into ``out``'s buffer without
    swapping or reallocating it.

    Parameters
    ----------
    alg : str
        Algebra name (``dense`` or ``semisparse``).
    op : str
        Public function name.
    """

    mod = MODS[alg]
    invoke, make_holder, ref_fn = _build_call(mod, op)
    holder = make_holder()
    ptr_before = _buf_ptr(holder)
    ret = invoke(holder)
    ptr_after = _buf_ptr(holder)

    assert ret is holder
    assert ptr_after == ptr_before
    _assert_same_oti(ret, ref_fn())

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("op", _SCALAR_OUT_OPS)
def test_scalar_out_returns_same_object_and_matches(alg, op):
    """
    Scalar-returning functions taking ``out=`` (``det``, ``norm``, ``dot_product``) return the exact
    scalar holder with the expected value.

    Parameters
    ----------
    alg : str
        Algebra name.
    op : str
        Function name.
    """

    mod = MODS[alg]
    a = _make_array(mod, [[4.0, 1.0], [1.0, 3.0]], bases=(1,), order=1)
    b = _make_array(mod, [[2.0, 0.5], [1.5, 2.5]], bases=(1,), order=1)
    holder = mod.zero(order=1)

    if op == "det":

        ret = mod.det(a, out=holder)
        ref = mod.det(a)

    elif op == "norm":

        ret = mod.norm(a, out=holder)
        ref = mod.norm(a)

    else:

        ret = mod.dot_product(a, b, out=holder)
        ref = mod.dot_product(a, b)

    # end if

    assert ret is holder
    _assert_same_oti(ret, ref)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_lu_factor_out_keeps_same_buffer_pointer(alg):
    """
    ``lu_factor(A, out=holder)`` writes LAPACK LU factors into ``holder`` in place without
    swapping its buffer.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    mod = MODS[alg]
    a = _make_array(mod, [[4.0, 1.0], [1.0, 3.0]], bases=(1,), order=1)
    rhs = _make_array(mod, [[1.0], [2.0]], bases=(1,), order=1)
    holder = mod.zeros((2, 2), order=1, bases=(1,))
    ptr_before = _buf_ptr(holder)
    lu = mod.lu_factor(a, out=holder)
    ptr_after = _buf_ptr(holder)

    assert lu is not None
    assert ptr_after == ptr_before
    np.testing.assert_allclose(np.asarray(holder.real, dtype=float),
                               np.array([[4.0, 1.0], [0.25, 2.75]]), rtol=1e-12, atol=1e-12)
    sol = mod.lu_solve(lu, rhs)
    _assert_same_oti(mod.matmul(a, sol), rhs)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Reservations kept across out= calls
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize(
    "op",
    ("sum", "sub", "mul", "div", "sin", "exp", "matmul", "dot", "inv", "solve",
     "transpose", "trunc_dot", "trunc_sub", "inv_block"),
)
def test_out_keeps_reservation(alg, op):
    """
    A reservation made on ``out`` at creation (larger basis set and higher truncation order) is
    preserved when an operation with smaller operands writes into ``out``.

    Parameters
    ----------
    alg : str
        Algebra name.
    op : str
        Function name.
    """

    mod = MODS[alg]
    invoke, _, ref_fn = _build_call(mod, op)
    shape = (3, 2) if op == "transpose" else ((2, 1) if op == "solve" else (2, 2))
    holder = _make_reserved(mod, shape, bases=(1, 2, 3, 4), order=3)
    ptr_before = _buf_ptr(holder)
    ret = invoke(holder)
    ptr_after = _buf_ptr(holder)

    assert ret is holder
    assert ptr_after == ptr_before
    assert tuple(holder.active_bases) == (1, 2, 3, 4)
    assert holder.order == 3
    _assert_same_oti(holder, ref_fn())

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Read-only out= and failing calls leave out unchanged
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("export_kind", ("real", "get_block", "numpy_ro"))
def test_readonly_out_raises_and_leaves_source_unchanged(alg, export_kind):
    """
    Passing a read-only export or read-only NumPy array as ``out=`` raises and leaves the underlying
    OTI array unchanged.

    Parameters
    ----------
    alg : str
        Algebra name.
    export_kind : str
        Source of the read-only ``out=`` object.
    """

    mod = MODS[alg]
    a = _make_array(mod, [[2.0, 3.0], [4.0, 5.0]], bases=(1,), order=1)
    b = _make_array(mod, [[1.0, 1.0], [1.0, 1.0]], bases=(1,), order=1)
    snap_r, snap_bases, snap_ord, snap_blocks = _snapshot_oti(a)

    if export_kind == "real":

        ro = a.real

    elif export_kind == "get_block":

        ro = a.get_block(0)

    else:

        ro = np.zeros((2, 2), dtype=float)
        ro.flags.writeable = False

    # end if

    with pytest.raises((TypeError, ValueError)):

        mod.sum(a, b, out=ro)

    # end with

    got_r, got_bases, got_ord, got_blocks = _snapshot_oti(a)
    np.testing.assert_array_equal(got_r, snap_r)
    assert got_bases == snap_bases
    assert got_ord == snap_ord
    np.testing.assert_array_equal(got_blocks[1], snap_blocks[1])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("failure", ("shape", "singular_inv", "singular_solve", "live_export_grow"))
def test_failing_call_leaves_out_unchanged(alg, failure):
    """
    When a call fails (bad shape, singular real part, or blocked layout growth), ``out`` keeps its
    previous values, active bases, truncation order, and buffer pointer.

    Parameters
    ----------
    alg : str
        Algebra name.
    failure : str
        Failure scenario.
    """

    mod = MODS[alg]
    holder = _make_array(mod, [[7.0, 8.0], [9.0, 10.0]], bases=(1,), order=1)
    snap_r, snap_bases, snap_ord, snap_blocks = _snapshot_oti(holder)
    ptr_before = _buf_ptr(holder)

    if failure == "shape":

        a = _make_array(mod, [[1.0, 2.0, 3.0]], bases=(1,), order=1)
        b = _make_array(mod, [[1.0, 2.0]], bases=(1,), order=1)

        with pytest.raises(ValueError):

            mod.sum(a, b, out=holder)

        # end with

    elif failure == "singular_inv":

        s = _make_array(mod, [[1.0, 2.0], [2.0, 4.0]], bases=(1,), order=1)

        with pytest.raises(np.linalg.LinAlgError):

            mod.inv(s, out=holder)

        # end with

    elif failure == "singular_solve":

        s = _make_array(mod, [[1.0, 2.0], [2.0, 4.0]], bases=(1,), order=1)
        rhs = _make_array(mod, [[1.0, 0.0], [0.0, 1.0]], bases=(1,), order=1)

        with pytest.raises(np.linalg.LinAlgError):

            mod.solve(s, rhs, out=holder)

        # end with

    else:

        pin = holder.real
        bigger = _make_array(mod, [[1.0, 2.0], [3.0, 4.0]], bases=(1, 2, 3), order=2)

        with pytest.raises(BufferError, match="live block views"):

            mod.sum(bigger, bigger, out=holder)

        # end with

        del pin

    # end if

    assert _buf_ptr(holder) == ptr_before
    got_r, got_bases, got_ord, got_blocks = _snapshot_oti(holder)
    np.testing.assert_array_equal(got_r, snap_r)
    assert got_bases == snap_bases
    assert got_ord == snap_ord
    np.testing.assert_array_equal(got_blocks[1], snap_blocks[1])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Overlapping out= (same object, views, reversed views)
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize(
    "op",
    ("sum", "sub", "mul", "div", "neg", "abs", "sin", "cos", "exp", "sqrt",
     "matmul", "dot", "transpose", "inv", "inv_block", "solve_rhs", "solve_lhs",
     "trunc_dot", "trunc_sub"),
)
def test_out_same_object_matches_no_out(alg, op):
    """
    When ``out`` is the exact same object as an input operand, the result matches the call without
    ``out=``.

    Parameters
    ----------
    alg : str
        Algebra name.
    op : str
        Operation name.
    """

    mod = MODS[alg]
    a = _make_array(mod, [[4.0, 1.0], [0.5, 3.0]], bases=(1, 2), order=2)
    b = _make_array(mod, [[1.5, 0.5], [2.0, 2.5]], bases=(1, 2), order=2)

    if op in ("sum", "sub", "mul", "div", "matmul", "dot"):

        fn = getattr(mod, op)
        ref = fn(a, b)
        ret = fn(a, b, out=a)
        assert ret is a
        _assert_same_oti(a, ref)

    elif op in ("neg", "abs", "sin", "cos", "exp", "sqrt", "transpose", "inv", "inv_block"):

        fn = getattr(mod, op)
        # Copy because dense.transpose(a) returns a view of a before fn(a, out=a) mutates a.
        ref = fn(a).copy()
        ret = fn(a, out=a)
        assert ret is a
        _assert_same_oti(a, ref)

    elif op == "solve_rhs":

        ref = mod.solve(a, b)
        ret = mod.solve(a, b, out=b)
        assert ret is b
        _assert_same_oti(b, ref)

    elif op == "solve_lhs":

        ref = mod.solve(a, b)
        ret = mod.solve(a, b, out=a)
        assert ret is a
        _assert_same_oti(a, ref)

    elif op == "trunc_dot":

        ref = mod.trunc_dot(1, a, 1, b)
        ret = mod.trunc_dot(1, a, 1, b, out=a)
        assert ret is a
        _assert_same_oti(a, ref)

    else:

        ref = mod.trunc_sub(1, a, b)
        ret = mod.trunc_sub(1, a, b, out=a)
        assert ret is a
        _assert_same_oti(a, ref)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("op", ("sum", "mul", "sin", "matmul", "inv", "transpose"))
def test_out_same_object_keeps_buffer_pointer(alg, op):
    """
    When ``out`` is the same object as an input operand, the buffer is reused in place (computed via
    scratch when needed, then copied back) rather than replaced.

    Parameters
    ----------
    alg : str
        Algebra name.
    op : str
        Operation name.
    """

    mod = MODS[alg]
    a = _make_array(mod, [[4.0, 1.0], [0.5, 3.0]], bases=(1,), order=1)
    b = _make_array(mod, [[1.5, 0.5], [2.0, 2.5]], bases=(1,), order=1)
    ptr_before = _buf_ptr(a)

    if op in ("sum", "mul", "matmul"):

        ref = getattr(mod, op)(a, b).copy()
        ret = getattr(mod, op)(a, b, out=a)

    else:

        # Copy because dense.transpose(a) returns a view of a before out=a mutates a.
        ref = getattr(mod, op)(a).copy()
        ret = getattr(mod, op)(a, out=a)

    # end if

    assert ret is a
    assert _buf_ptr(a) == ptr_before
    _assert_same_oti(a, ref)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("case", ("shifted", "reversed", "transpose_view", "matmul_rev"))
def test_dense_out_overlapping_view_matches_no_out(case):
    """
    Dense ``out=`` overlapping an operand through a view (shifted slice, reversed view, or
    transpose view) produces the values of the call without ``out=`` and writes into the root
    buffer in place.

    Parameters
    ----------
    case : str
        Overlap geometry.
    """

    if case == "shifted":

        a = _make_array(dn, [1.0, 2.0, 3.0, 4.0, 5.0], bases=(1,), order=1)
        ref = dn.sum(a[1:].copy(), a[:-1].copy())
        target = a[1:]
        ret = dn.sum(a[1:], a[:-1], out=target)
        assert ret is target
        _assert_same_oti(target, ref)

    elif case == "reversed":

        a = _make_array(dn, [1.0, 2.0, 3.0, 4.0, 5.0], bases=(1,), order=1)
        ref = dn.sub(a.copy(), a[::-1].copy())
        target = a[::-1]
        ret = dn.sub(a, a[::-1], out=target)
        assert ret is target
        _assert_same_oti(target, ref)

    elif case == "transpose_view":

        a = _make_array(dn, [[1.0, 2.0], [3.0, 4.0]], bases=(1,), order=1)
        ref = dn.matmul(a.copy(), a.T.copy())
        target = a.T
        ret = dn.matmul(a, a.T, out=target)
        assert ret is target
        _assert_same_oti(target, ref)

    else:

        a = _make_array(dn, [[2.0, 1.0], [0.5, 3.0]], bases=(1,), order=1)
        ref = dn.matmul(a[:, ::-1].copy(), a.copy())
        target = a[:, ::-1]
        ret = dn.matmul(a[:, ::-1], a, out=target)
        assert ret is target
        _assert_same_oti(target, ref)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_dense_out_overlapping_view_into_root_matches_no_out():
    """
    When ``out`` is the owning root and an operand is a reversed or transposed view of it, the call
    matches the non-aliased reference.
    """

    a = _make_array(dn, [[2.0, 1.0], [0.5, 3.0]], bases=(1, 2), order=2)
    ref_sum = dn.sum(a.copy(), a[::-1, ::-1].copy())
    ret_sum = dn.sum(a, a[::-1, ::-1], out=a)
    assert ret_sum is a
    _assert_same_oti(a, ref_sum)

    b = _make_array(dn, [[2.0, 1.0], [0.5, 3.0]], bases=(1, 2), order=2)
    ref_mm = dn.matmul(b.copy(), b.T.copy())
    ret_mm = dn.matmul(b, b.T, out=b)
    assert ret_mm is b
    _assert_same_oti(b, ref_mm)

    c = _make_array(dn, [[1.0, 2.0], [3.0, 4.0]], bases=(1, 2), order=2)
    ref_sub = dn.sub(c.copy(), c.T.copy())
    ret_sub = dn.sub(c, c.T, out=c)
    assert ret_sub is c
    _assert_same_oti(c, ref_sub)

# end function
# --------------------------------------------------------------------------------------------------------
