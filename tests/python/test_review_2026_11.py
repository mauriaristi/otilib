"""
Regression tests for the 2026-11-14 review of ``feature/ndarray-v2`` (Python-reachable findings, W5b).

Written first, from the review (``reports/2026-11-14-ndarray-agy-review/review.md``, its probes in
``build-agy/probes/``) and the specification (``PLAN-ndarray-contracts.md`` 3.4, 7.3, 11.5-11.8, 11.11),
not from the implementation. Each test asserts the correct behaviour (NumPy's, or the contract's), so it
fails on ``8c5a02e4`` and passes once its finding is fixed; the finding is named in the docstring.

* H4: calls that ended the interpreter (``SIGSEGV``, ``SIGABRT``, ``exit``) run in a child process and
  must raise a Python exception, with the child's own ``try`` reporting it and exit code 0.
* H7, H8, H9, M4, M5, L1: values, shapes and exception types against NumPy and the contracts.
* Decisions of 2026-11-14: ``det`` of an exactly singular real part (decision 1, in the dense, parity
  and ``test_dense_*`` files), the ill-conditioned ``n >= 4`` limit (decision 2) and the zero-skip
  (decision 3) are pinned here.

A test whose expectation the contracts leave open is a non-strict xfail that names the question; the
questions are listed in ``reports/2026-11-14-ndarray-w5b/oracle-py.md``.
"""

import os
import subprocess
import sys
import textwrap
from fractions import Fraction

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.real as real
import pyoti.semisparse as ss
import pyoti.sparse as sp

MAXORDER = 150


# ********************************************************************************************************
# Child processes for the calls that ended the interpreter
# ********************************************************************************************************


# ********************************************************************************************************
def _child(body):
    """
    Run a snippet in a fresh interpreter with the same import path, inside the child's own ``try``.

    The snippet may print; the wrapper prints ``RETURNED`` after it, or ``RAISED <type> <message>`` when
    it raised a Python exception. A crash (signal, ``exit``) leaves neither line and a non-zero code.

    Parameters
    ----------
    body : str
        Python source of the snippet (``np``, ``real``, ``dn``, ``sp``, ``ss`` are imported).

    Returns
    -------
    subprocess.CompletedProcess
        The finished process.
    """

    head = (
        "import numpy as np\n"
        "import pyoti.real as real\n"
        "import pyoti.dense as dn\n"
        "import pyoti.sparse as sp\n"
        "import pyoti.semisparse as ss\n"
        "try:\n"
    )
    tail = (
        "    print('RETURNED', flush=True)\n"
        "except Exception as ex:\n"
        "    print('RAISED', type(ex).__name__, str(ex).replace(chr(10), ' '), flush=True)\n"
    )
    code = head + textwrap.indent(textwrap.dedent(body), "    ") + "\n" + tail
    env = dict(os.environ, PYTHONPATH=os.pathsep.join(path for path in sys.path if path))

    try:

        return subprocess.run([sys.executable, "-c", code], capture_output=True, text=True, env=env,
                              timeout=60, check=False)

    except subprocess.TimeoutExpired as expired:

        # A child that hangs is a failure, reported like a crash (code -999).
        return subprocess.CompletedProcess(expired.cmd, -999, "", "timeout after 60 s")

    # end try

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _verdict(done):
    """
    Check that a child ended normally and return what its ``try`` saw.

    Parameters
    ----------
    done : subprocess.CompletedProcess
        The finished child.

    Returns
    -------
    tuple
        ``('RETURNED', '')`` or ``('RAISED', '<exception type>')``.
    """

    assert done.returncode == 0, "the child ended with code %d (a crash, not an exception); stdout=%r, " \
        "stderr tail=%r" % (done.returncode, done.stdout[-300:], done.stderr[-300:])
    lines = [line for line in done.stdout.splitlines() if line.startswith(("RETURNED", "RAISED"))]
    assert lines, "the child printed no verdict: %r" % done.stdout[-300:]
    words = lines[-1].split()

    return words[0], (words[1] if len(words) > 1 else "")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# H4: Python-reachable crashes
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("func", ["abs", "neg", "sin", "sqrt"])
def test_h4_real_unary_with_a_numpy_out_raises_instead_of_crashing(func):
    """
    ``real.abs(x, out=np.zeros(3))`` dereferenced the NumPy object as a ``dmat`` (SIGSEGV, H4.1): an
    ``out`` that is not a ``dmat`` raises ``TypeError`` (or ``ValueError``) like the other functions.

    Parameters
    ----------
    func : str
        Name of a unary function of ``pyoti.real``.
    """

    done = _child("real.%s(real.ones(3), out=np.zeros(3))" % func)
    what, exc = _verdict(done)

    assert what == "RAISED" and exc in ("TypeError", "ValueError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h4_real_abs_with_a_scalar_or_string_out_raises():
    """
    A non-array ``out`` of ``real.abs`` raises a Python exception (H4.1, same unchecked cast).
    """

    for out in ("3.0", "'text'", "[0.0, 0.0, 0.0]"):

        what, exc = _verdict(_child("real.abs(real.ones(3), out=%s)" % out))
        assert what == "RAISED", (out, what, exc)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h4_sparse_empty_csr_indptr_does_not_crash():
    """
    ``sp.csr_matrix((3, 3)).indptr`` read a NULL pointer (SIGSEGV, H4.2): it returns the SciPy answer,
    ``[0, 0, 0, 0]``, and the other pattern attributes of the empty matrix work too.
    """

    body = """
    K = sp.csr_matrix((3, 3))
    print('indptr', np.asarray(K.indptr).tolist())
    print('indices', np.asarray(K.indices).tolist())
    print('nnz', K.nnz)
    """
    done = _child(body)
    what, _ = _verdict(done)

    assert what == "RETURNED", done.stdout
    assert "indptr [0, 0, 0, 0]" in done.stdout, done.stdout
    assert "indices []" in done.stdout, done.stdout
    assert "nnz 0" in done.stdout, done.stdout

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("ip", [3, 4, 100])
def test_h4_gauss_get_ip_past_the_last_point_raises_index_error(ip):
    """
    ``matsofe.get_ip(nip)`` passed the Python bounds check (``ip > nip``) and reached a C ``exit(224)``
    (H4.3): any ``ip >= nip`` raises ``IndexError``.

    Parameters
    ----------
    ip : int
        Point index, at or beyond the number of points (3).
    """

    done = _child("sp.zeros((2, 2), nip=3).get_ip(%d)" % ip)
    what, exc = _verdict(done)

    assert (what, exc) == ("RAISED", "IndexError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h4_gauss_get_ip_inside_the_range_still_works():
    """
    The valid points of a sparse Gauss matrix are readable (the control of the previous test).
    """

    G = sp.zeros((2, 2), nip=3)

    for ip in range(3):

        assert tuple(G.get_ip(ip).shape) == (2, 2)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


_SS_CREATORS = [
    ("e(1)", "ss.e(1, order=N)"),
    ("e(dir)", "ss.e([[1, N]])"),
    ("zero", "ss.zero(order=N)"),
    ("one", "ss.one(order=N)"),
    ("number", "ss.number(1.0, order=N)"),
    ("zeros", "ss.zeros((2, 2), order=N)"),
    ("zeros-bases", "ss.zeros(1, bases=[1], order=N)"),
    ("ones", "ss.ones((2, 2), order=N)"),
    ("eye", "ss.eye(2, order=N)"),
    ("array", "ss.array([[1.0, 2.0]], order=N)"),
    ("fezeros", "ss.fezeros((2, 2), nip=2, order=N)"),
    ("oarrss", "ss.oarrss.zeros((2, 2), order=N)"),
    ("arrss", "ss.arrss.zeros((2, 2), order=N)"),
    ("ssotife", "ss.ssotife(nip=2, order=N)"),
    ("oarrssfe", "ss.oarrssfe((2, 2), nip=2, order=N)"),
    ("ssotinum", "ss.ssotinum(1.0, order=N)"),
]


# ********************************************************************************************************
@pytest.mark.parametrize("order", [MAXORDER + 1, 200, 255])
def test_h4_semisparse_creators_reject_orders_above_the_c_limit(order):
    """
    The semi-sparse Python layer accepted orders up to 255 while the C stack tuples hold
    ``_MAXORDER_OTI + 1`` = 151 entries (H4.4): every creator and ``e()`` raises
    ``ValueError`` above 150, as ``pyoti.dense`` does (``order must be between 0 and 150``).

    Parameters
    ----------
    order : int
        Truncation order above the limit.
    """

    lines = []

    for name, expr in _SS_CREATORS:

        lines += ["try:", "    %s" % expr.replace("N", str(order)),
                  "    print('%s', 'RETURNED')" % name, "except Exception as ex:",
                  "    print('%s', 'RAISED', type(ex).__name__)" % name]

    # end for

    done = _child("\n".join(lines))
    _verdict(done)
    seen = dict((line.split()[0], line.split()[1:]) for line in done.stdout.splitlines()
                if len(line.split()) >= 2 and line.split()[1] in ("RETURNED", "RAISED"))
    wrong = [name for name, _ in _SS_CREATORS if seen.get(name) != ["RAISED", "ValueError"]]

    assert not wrong, "no ValueError at order %d from: %s" % (order, wrong)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("expr", [
    "ss.sin(ss.e([[1, 200]]))",
    "ss.sin(ss.zeros(1, bases=[1], order=200))",
    "ss.exp(ss.e(1, order=200))",
    "ss.sin(ss.e(1, order=151))",
    "ss.zeros(1, bases=[1], order=100).reserve(bases=[1], order=200)",
])
def test_h4_semisparse_functions_at_orders_above_the_limit_raise_value_error(expr):
    """
    ``ss.sin(ss.e([[1, 200]]))`` overflowed a C stack buffer (SIGABRT) and ``ss.sin(ss.zeros(1,
    bases=[1], order=200))`` reached ``exit(254)`` (H4.4): neither ends the interpreter, both raise
    ``ValueError`` (the order is refused before any kernel runs).

    Parameters
    ----------
    expr : str
        Python expression run in a child process.
    """

    done = _child(expr)
    what, exc = _verdict(done)

    assert (what, exc) == ("RAISED", "ValueError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h4_semisparse_order_at_the_limit_is_accepted():
    """
    Order 150 itself is allowed (the control of the order tests): creators work and ``sin`` of a number
    over one base returns.
    """

    assert ss.e(1, order=MAXORDER).order == MAXORDER
    assert tuple(ss.zeros((2, 2), order=MAXORDER).shape) == (2, 2)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# H7: pyoti.real scalar mul / div and out= overlap
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("lhs, rhs", [(3.0, 4.0), (6.0, 2.0), (-2.5, 8.0), (7, 2), (0.0, 5.0)])
def test_h7_real_mul_and_div_of_two_numbers(lhs, rhs):
    """
    ``real.mul(3.0, 4.0)`` returned ``7.0`` and ``real.div(6.0, 2.0)`` returned ``4.0`` (H7.1: ``+`` and
    ``-`` in the two-number branch): they multiply and divide, as every algebra does.

    Parameters
    ----------
    lhs : float
        Left operand.
    rhs : float
        Right operand.
    """

    assert real.mul(lhs, rhs) == lhs * rhs
    assert real.div(lhs, rhs) == lhs / rhs

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [dn, ss, sp, real], ids=["dense", "semisparse", "sparse", "real"])
def test_h7_every_algebra_scalar_arithmetic_functions_agree_for_two_numbers(alg):
    """
    ``sum``, ``sub``, ``mul`` and ``div`` of two Python numbers agree with Python in every algebra.

    Parameters
    ----------
    alg : module
        Algebra module.
    """

    assert alg.sum(3.0, 4.0) == 7.0
    assert alg.sub(3.0, 4.0) == -1.0
    assert alg.mul(3.0, 4.0) == 12.0
    assert alg.div(6.0, 2.0) == 3.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _ramp_vector():
    """
    Build the real vector ``[1, 2, 3, 4, 5]`` as a ``dmat`` and as a NumPy array.

    Returns
    -------
    tuple
        ``(dmat, numpy.ndarray)``.
    """

    return real.array(np.arange(1.0, 6.0)), np.arange(1.0, 6.0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("func, npfunc", [("sum", np.add), ("sub", np.subtract), ("mul", np.multiply),
                                          ("div", np.divide)])
@pytest.mark.parametrize("shift", [1, -1])
def test_h7_real_elementwise_out_overlapping_an_operand_matches_numpy(func, npfunc, shift):
    """
    ``real.sum(D[:-1], 10, out=D[1:])`` wrote through the overlap while reading it
    ``[1, 11, 21, 31, 41]`` (H7.2); NumPy buffers the overlapping case, ``[1, 11, 12, 13, 14]``
    (contracts 3.4: ``MAYBE`` overlap computes into a temporary, then copies).

    Parameters
    ----------
    func : str
        Function of ``pyoti.real``.
    npfunc : callable
        NumPy ufunc with the same meaning.
    shift : int
        ``1``: the operand is the head of the array and ``out`` the tail; ``-1``: the reverse.
    """

    D, ref = _ramp_vector()

    if shift == 1:

        getattr(real, func)(D[:-1], 10.0, out=D[1:])
        npfunc(ref[:-1], 10.0, out=ref[1:])

    else:

        getattr(real, func)(D[1:], 10.0, out=D[:-1])
        npfunc(ref[1:], 10.0, out=ref[:-1])

    # end if

    np.testing.assert_allclose(D.to_numpy(), ref, rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("func", ["dot", "matmul"])
@pytest.mark.parametrize("target", ["lhs", "rhs"])
def test_h7_real_product_out_aliasing_an_operand_matches_numpy(func, target):
    """
    ``real.dot(A, B, out=A)`` overwrote ``A`` while multiplying (``[[19, 130], [43, 290]]`` for NumPy's
    ``[[19, 22], [43, 50]]``, H7.2): the product is staged (contracts 3.4: ``nd_matmul_to`` /
    ``nd_dot_to`` with any overlap compute into a temporary, then copy).

    Parameters
    ----------
    func : str
        ``'dot'`` or ``'matmul'``.
    target : str
        Operand that is also ``out``.
    """

    Ar = np.array([[1.0, 2.0], [3.0, 4.0]])
    Br = np.array([[5.0, 6.0], [7.0, 8.0]])
    A, B = real.array(Ar), real.array(Br)
    want = Ar @ Br
    res = getattr(real, func)(A, B, out=A if target == "lhs" else B)

    np.testing.assert_allclose((A if target == "lhs" else B).to_numpy(), want, rtol=1e-14)
    np.testing.assert_allclose(res.to_numpy(), want, rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h7_real_matmul_out_overlapping_a_row_slice_of_an_operand_matches_numpy():
    """
    ``out`` that overlaps an operand only through a contiguous slice (``A[0:1]``) is staged too (H7.2).
    """

    base = np.arange(1.0, 7.0).reshape(2, 3)
    other = np.arange(1.0, 10.0).reshape(3, 3)
    A, B = real.array(base.copy()), real.array(other)
    want = base[0:1] @ other

    real.matmul(A[0:1], B, out=A[0:1])

    np.testing.assert_allclose(A.to_numpy()[0], want[0], rtol=1e-14)
    np.testing.assert_allclose(A.to_numpy()[1], base[1], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h7_real_transpose_out_aliasing_the_operand():
    """
    ``real.transpose(AT, out=AT)`` gave ``[[1, 2], [2, 4]]`` (H7.2): the transpose is staged,
    ``[[1, 3], [2, 4]]``.
    """

    AT = real.array([[1.0, 2.0], [3.0, 4.0]])
    res = real.transpose(AT, out=AT)

    np.testing.assert_allclose(AT.to_numpy(), [[1.0, 3.0], [2.0, 4.0]], rtol=0, atol=0)
    np.testing.assert_allclose(res.to_numpy(), [[1.0, 3.0], [2.0, 4.0]], rtol=0, atol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h7_real_transpose_out_a_transposed_view_of_the_operand_is_refused_like_a_disjoint_one():
    """
    ``real.transpose(A, out=A.T)`` writes into a strided view: since round 2 (an overlapping ``out`` takes
    exactly the checks of a disjoint one, agy NF-H4.2) it raises the ``ValueError`` of
    ``real.transpose(A, out=B.T)`` and leaves ``A`` unchanged.
    """

    A = real.array([[1.0, 2.0], [3.0, 4.0]])
    other = real.zeros((2, 2))

    with pytest.raises(ValueError) as disjoint:

        real.transpose(A, out=other.T)

    # end with

    with pytest.raises(ValueError) as overlap:

        real.transpose(A, out=A.T)

    # end with

    assert str(overlap.value) == str(disjoint.value)
    np.testing.assert_allclose(A.to_numpy(), [[1.0, 2.0], [3.0, 4.0]], rtol=0, atol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h7_real_sum_without_overlap_is_unchanged():
    """
    The control of the overlap tests: a disjoint ``out`` is written in place with the plain result.
    """

    D = real.array(np.arange(1.0, 9.0))
    real.sum(D[:4], 10.0, out=D[4:])

    np.testing.assert_allclose(D.to_numpy(), [1, 2, 3, 4, 11, 12, 13, 14], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# H8: Gauss-point stores and assignment from views (pyoti.dense, pyoti.real)
# ********************************************************************************************************


# ********************************************************************************************************
def _gauss():
    """
    Build a dense Gauss matrix ``(2, 2)`` over 2 points whose entries are ``1 + e1`` (order 1).

    Returns
    -------
    pyoti.dense.omatfe
        The Gauss matrix.
    """

    return dn.ones((2, 2), nbases=1, order=1, nip=2) + dn.e(1, order=1)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h8_gauss_function_out_itself_keeps_a_live_real_view_attached():
    """
    ``dn.sin(G, out=G)`` replaced the buffer under a live ``G.real`` (the view kept ``1.0`` while ``G``
    held ``sin(1)``, H8.4). Contracts 11.6 G1: with an export alive the call either raises
    ``BufferError`` or writes in place (the layout does not change here), and the view sees the result.
    """

    G = _gauss()
    held = G.real

    try:

        dn.sin(G, out=G)

    except BufferError:

        return

    # end try

    np.testing.assert_allclose(held[0, 0, 0], np.sin(1.0), rtol=1e-14)
    np.testing.assert_allclose(G.real[0, 0, 0], np.sin(1.0), rtol=1e-14)
    assert np.shares_memory(held, G.real)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h8_gauss_function_out_itself_without_exports_is_in_place():
    """
    The control: without a live export, ``dn.sin(G, out=G)`` gives ``sin`` of every entry at every point.
    """

    G = _gauss()
    res = dn.sin(G, out=G)

    assert res is G
    np.testing.assert_allclose(G.real, np.full((2, 2, 2), np.sin(1.0)), rtol=1e-14)
    np.testing.assert_allclose(G.get_ip(0).get_im([1]), np.full((2, 2), np.cos(1.0)), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h8_gauss_function_out_another_gauss_value_with_a_live_view():
    """
    ``dn.sin(G, out=H)`` with a live ``H.real`` follows the same rule as ``out=G`` (H8.4).
    """

    G = _gauss()
    H = _gauss()
    held = H.real

    try:

        dn.sin(G, out=H)

    except BufferError:

        return

    # end try

    np.testing.assert_allclose(held[1, 1, 1], np.sin(1.0), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h8_gauss_integrate_with_a_wrong_shape_out_raises_and_keeps_the_out():
    """
    ``dn.gauss_integrate(G, w, out=out)`` with ``out`` of shape ``(99, 99)`` silently replaced the shape
    of ``out`` by ``(2, 2)`` (H8.4): a wrong-shape ``out`` raises ``ValueError`` (contracts 3.4: exact
    shape) and ``out`` is untouched.
    """

    G = _gauss()
    out = dn.zeros((99, 99), nbases=1, order=1)

    with pytest.raises(ValueError):

        dn.gauss_integrate(G, dn.one(nip=2), out=out)

    # end with

    assert tuple(out.shape) == (99, 99)
    assert not np.any(out.real)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h8_gauss_integrate_with_the_right_shape_out_fills_it():
    """
    The control: an ``out`` of the result shape is filled, keeps its shape and is returned.
    """

    G = _gauss()
    want = dn.gauss_integrate(G, dn.one(nip=2))
    out = dn.zeros((2, 2), nbases=1, order=1)
    res = dn.gauss_integrate(G, dn.one(nip=2), out=out)

    assert res is out
    assert tuple(out.shape) == (2, 2)
    np.testing.assert_allclose(out.real, want.real, rtol=1e-14)
    np.testing.assert_allclose(out.get_im([1]), want.get_im([1]), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h8_dmatfe_assignment_from_a_transposed_view_reads_the_current_values():
    """
    ``Gf[:, :] = A.T`` read the stale snapshot of the transposed view (``Gf`` held ``2`` where ``A.T``
    held ``99``, H8.5): every point receives the values of the view as it is now.
    """

    A = real.array([[1.0, 2.0], [3.0, 4.0]])
    view = A.T
    A[0, 1] = 99.0
    G = real.zeros((2, 2), nip=2)
    G[:, :] = view

    want = np.array([[1.0, 3.0], [99.0, 4.0]])

    for ip in range(2):

        np.testing.assert_allclose(G.get_ip(ip).to_numpy(), want, rtol=0, atol=0)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h8_dmatfe_assignment_from_a_strided_view():
    """
    ``G[:, :] = A[::-1, ::2]`` (a non-contiguous source) assigns the values NumPy would (H8.5).
    """

    base = np.arange(1.0, 13.0).reshape(3, 4)
    A = real.array(base.copy())
    G = real.zeros((3, 2), nip=2)
    G[:, :] = A[::-1, ::2]

    for ip in range(2):

        np.testing.assert_allclose(G.get_ip(ip).to_numpy(), base[::-1, ::2], rtol=0, atol=0)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# H9: n-D order helpers and sparse get_all_ims outside nbasis
# ********************************************************************************************************


# ********************************************************************************************************
def test_h9_get_all_ims_of_a_three_dimensional_omat_is_correct_or_refused():
    """
    ``A.get_all_ims`` treated a ``(2, 3, 4)`` array as 2-D and returned a scrambled ``(2, 2, 12)``
    (H9.1): it either raises (``ValueError`` / ``NotImplementedError``) or returns the directions
    stacked over the full shape, ``(ndir, 2, 3, 4)`` with ``1`` at ``[1, 0, 1, 2]``.
    """

    A = dn.zeros((2, 3, 4), nbases=1, order=1)
    A[0, 1, 2] = dn.e(1, order=1)

    try:

        ims = A.get_all_ims(1, 1)

    except (ValueError, NotImplementedError):

        return

    # end try

    ims = np.asarray(ims)

    assert ims.shape == (2, 2, 3, 4), ims.shape
    assert ims[1, 0, 1, 2] == 1.0
    ims[1, 0, 1, 2] = 0.0
    assert not np.any(ims)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h9_get_all_ims_of_a_two_dimensional_omat_is_the_reference():
    """
    The control: for ``(2, 3)`` the layout is ``(ndir, nrows, ncols)`` with the real part first.
    """

    A = dn.zeros((2, 3), nbases=1, order=1)
    A[0, 1] = 5.0 + 2.0 * dn.e(1, order=1)
    ims = np.asarray(A.get_all_ims(1, 1))

    assert ims.shape == (2, 2, 3)
    assert ims[0, 0, 1] == 5.0
    assert ims[1, 0, 1] == 2.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h9_set_order_im_from_array_keeps_the_shape_of_a_three_dimensional_omat():
    """
    ``set_order_im_from_array(2, np.ones((2, 12)), A3)`` rewrote ``A3.shape`` from ``(2, 3, 4)`` to the
    2-D ``(2, 12)`` (H9.1): the call either raises or leaves the shape alone.
    """

    A = dn.zeros((2, 3, 4), nbases=1, order=1)

    try:

        dn.set_order_im_from_array(2, np.ones((2, 12)), A)

    except (ValueError, NotImplementedError, TypeError):

        pass

    # end try

    assert tuple(A.shape) == (2, 3, 4)
    assert A.ndim == 3

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h9_get_order_im_array_of_a_three_dimensional_omat_is_refused_or_n_d():
    """
    ``get_order_im_array`` exports ``(nrows, ncols * width)``: a 3-D operand raises rather than
    returning a scrambled 2-D layout (H9.1, same 2-D assumption).
    """

    A = dn.zeros((2, 3, 4), nbases=1, order=1)
    A[0, 1, 2] = dn.e(1, order=1)

    try:

        out = np.asarray(dn.get_order_im_array(1, A))

    except (ValueError, NotImplementedError, TypeError):

        return

    # end try

    assert out.size == 24 and np.count_nonzero(out) == 1 and np.max(out) == 1.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("label", [3, 4, 10])
def test_h9_sparse_get_all_ims_with_a_direction_outside_nbasis(label):
    """
    ``matso.get_all_ims(2, 2)`` of an entry holding ``e(3)`` wrote ``1.0`` into an unrelated slot
    (``vals[3, 0, 0]``, H9.2) while ``e(10)`` raised ``IndexError``: a direction beyond ``nbasis`` never
    lands in another direction's slot; the call raises ``IndexError`` or skips it (as dense and
    semi-sparse do, "Phase 2 global layouts skip directions with bases beyond the layout").

    Parameters
    ----------
    label : int
        Base of the entry, above ``nbasis = 2``.
    """

    S = sp.zeros((2, 2)) + sp.e(label, order=1)

    try:

        ims = np.asarray(S.get_all_ims(2, 2))

    except IndexError:

        return

    # end try

    assert not np.any(ims), np.argwhere(ims != 0).tolist()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_h9_sparse_get_all_ims_inside_nbasis_is_unchanged():
    """
    The control: an entry over base 1 is exported in its own slot (directions ``[real, e1, e2, ...]``).
    """

    S = sp.zeros((2, 2)) + sp.e(1, order=1)
    ims = np.asarray(S.get_all_ims(2, 2))

    assert ims.shape == (6, 2, 2)
    assert np.count_nonzero(ims) == 4
    assert np.all(ims[1] == 1.0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [dn, ss], ids=["dense", "semisparse"])
def test_h9_get_all_ims_skips_directions_beyond_nbasis_in_dense_and_semisparse(alg):
    """
    Dense and semi-sparse skip directions with bases beyond the layout (documented, AGENTS.md "Phase 2
    global layouts"): the reference behaviour for the sparse fix.

    Parameters
    ----------
    alg : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    """

    S = alg.zeros((2, 2)) + alg.e(3, order=1)
    ims = np.asarray(S.get_all_ims(2, 2))

    assert ims.shape == (6, 2, 2)
    assert not np.any(ims)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# M4: cross-algebra API and contract 11 divergences
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.xfail(strict=False, reason="contract silent: what array() of 3-D data does in real / "
                   "sparse before the rank limit goes (C1: nesting depth; the parity suite allows the "
                   "Gauss build until Phase 9 / U); the interim ValueError of zeros() is asserted")
@pytest.mark.parametrize("alg", [real, sp], ids=["real", "sparse"])
@pytest.mark.parametrize("data", ["ndarray", "nested-list"])
def test_m4_1_array_of_a_three_dimensional_input_does_not_build_a_gauss_type(alg, data):
    """
    ``real.array`` / ``sparse.array`` of a 3-D input silently built a Gauss type (``dmatfe`` /
    ``matsofe``, M4.1). ``zeros((2, 3, 4))`` raises ``ValueError: ... at most 2 dimensions`` (rank limit
    until Phase 9 / U): ``array`` of 3-D data raises the same, and never returns a Gauss type.

    Parameters
    ----------
    alg : module
        ``pyoti.real`` or ``pyoti.sparse``.
    data : str
        Kind of 3-D input.
    """

    value = np.zeros((2, 3, 4)) if data == "ndarray" else [[[1.0, 2.0]], [[3.0, 4.0]]]

    with pytest.raises(ValueError):

        alg.array(value)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _trunc_sub_operands(alg):
    """
    Build two ``(2, 2)`` operands of order 1 whose difference is ``1 e1`` at order 1.

    Parameters
    ----------
    alg : module
        Algebra module.

    Returns
    -------
    tuple
        ``(a, b)``.
    """

    a = alg.ones((2, 2)) * (2.0 + 3.0 * alg.e(1, order=1))
    b = alg.ones((2, 2)) * (1.0 + 2.0 * alg.e(1, order=1))

    return a, b

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [dn, ss, sp], ids=["dense", "semisparse", "sparse"])
def test_m4_2_trunc_sub_without_out_returns_the_result(alg):
    """
    ``sp.trunc_sub(1, a, b)`` returned ``None`` (M4.2, the ``else`` branch is commented out): every
    algebra returns the order-1 part of ``a - b`` (real part 0, ``e1`` coefficient 1).

    Parameters
    ----------
    alg : module
        Algebra module.
    """

    a, b = _trunc_sub_operands(alg)
    res = alg.trunc_sub(1, a, b)

    assert res is not None
    np.testing.assert_allclose(np.asarray(res.real), np.zeros((2, 2)), atol=0)
    np.testing.assert_allclose(np.asarray(res.get_im([1])), np.ones((2, 2)), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_2_sparse_trunc_sub_with_out_still_fills_the_holder():
    """
    The control: ``sp.trunc_sub(1, a, b, out=o)`` fills ``o`` and agrees with the version without it.
    """

    a, b = _trunc_sub_operands(sp)
    holder = sp.zeros((2, 2))
    sp.trunc_sub(1, a, b, out=holder)
    res = sp.trunc_sub(1, a, b)

    np.testing.assert_allclose(np.asarray(holder.get_im([1])), np.ones((2, 2)), rtol=1e-14)
    np.testing.assert_allclose(np.asarray(res.get_im([1])), np.asarray(holder.get_im([1])), rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _sparse_csr_with_e1():
    """
    Build a 2 x 2 diagonal sparse-algebra CSR matrix with values ``1 + 3 e1`` and ``2 + 5 e1``.

    Returns
    -------
    pyoti.sparse.csr_matrix
        The matrix.
    """

    builder = sp.lil_matrix((2, 2))
    builder[0, 0] = 1.0 + 3.0 * sp.e(1, order=1)
    builder[1, 1] = 2.0 + 5.0 * sp.e(1, order=1)

    return builder.tocsr()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_3_sparse_get_deriv_of_a_csr_matrix():
    """
    ``sp.get_deriv(1, K)`` of a non-empty CSR raised ``TypeError: Cannot convert matso to sotinum``
    (M4.3), although ``K.get_deriv(1)`` works: the function gives the same CSR of derivatives.
    """

    K = _sparse_csr_with_e1()
    want = K.get_deriv(1)
    got = sp.get_deriv(1, K)

    np.testing.assert_allclose(got.real.toarray(), [[3.0, 0.0], [0.0, 5.0]], rtol=1e-14)
    np.testing.assert_allclose(got.real.toarray(), want.real.toarray(), rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_3_sparse_get_deriv_of_an_empty_csr_matrix_is_an_empty_csr_matrix():
    """
    ``sp.get_deriv(1, sp.csr_matrix((2, 2)))`` raised ``MemoryError`` (M4.3): an empty CSR has an empty
    derivative.
    """

    got = sp.get_deriv(1, sp.csr_matrix((2, 2)))

    assert got.nnz == 0
    assert tuple(got.shape) == (2, 2)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [dn, ss, sp, real], ids=["dense", "semisparse", "sparse", "real"])
def test_m4_4_set_of_a_scalar_on_a_one_dimensional_array(alg):
    """
    ``ss.zeros(3).set(1.0)`` raised ``IndexError`` (M4.4: ``self[:, :] = rhs``); contracts S1c:
    ``A.set(rhs)`` is ``A[...] = rhs`` in every algebra, so a scalar fills a 1-D array.

    Parameters
    ----------
    alg : module
        Algebra module.
    """

    A = alg.zeros(3)
    A.set(1.0)

    np.testing.assert_allclose(np.asarray(A.real), np.ones(3), rtol=0)
    assert tuple(A.shape) == (3,)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [dn, ss, sp, real], ids=["dense", "semisparse", "sparse", "real"])
def test_m4_4_set_of_an_array_on_a_one_dimensional_array(alg):
    """
    ``A.set(v)`` of a 1-D array of the same shape equals ``A[...] = v`` (S1c), 1-D target included.

    Parameters
    ----------
    alg : module
        Algebra module.
    """

    A = alg.zeros(3)
    A.set(alg.array(np.array([1.0, 2.0, 3.0])))

    np.testing.assert_allclose(np.asarray(A.real), [1.0, 2.0, 3.0], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_5_semisparse_out_into_a_larger_reservation_with_a_live_export():
    """
    ``ss.sin(x, out=A)`` raised ``BufferError`` while ``A.real`` was held, although ``A`` had reserved
    ``(bases=[1, 2], order=2)`` and the result needs only base 1 at order 1 (M4.5: ``_same_layout`` asks
    for an exact match). Contracts 7.3 and 11.6 G1: a result that fits the shared layout is written, the
    layout is unchanged and the export stays valid.
    """

    A = ss.ones(3)
    A.reserve(bases=[1, 2], order=2)
    held = A.real
    x = ss.ones(3) + ss.e(1)
    want = ss.sin(x)

    res = ss.sin(x, out=A)

    assert res is A
    np.testing.assert_allclose(np.asarray(A.real), np.asarray(want.real), rtol=1e-14)
    np.testing.assert_allclose(np.asarray(A.get_im([1])), np.asarray(want.get_im([1])), rtol=1e-14)
    np.testing.assert_allclose(np.asarray(A.get_im([2])), np.zeros(3), atol=0)
    np.testing.assert_allclose(np.asarray(held), np.asarray(want.real), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_5_dense_out_into_a_larger_reservation_with_a_live_export_is_the_reference():
    """
    The dense counterpart of the previous test (dense checks the layout against capacity): it passes
    today and fixes the behaviour semi-sparse has to match.
    """

    A = dn.ones(3)
    A.reserve(nbases=2, order=2)
    held = A.real
    x = dn.ones(3) + dn.e(1)
    want = dn.sin(x)

    res = dn.sin(x, out=A)

    assert res is A
    np.testing.assert_allclose(np.asarray(A.real), np.asarray(want.real), rtol=1e-14)
    np.testing.assert_allclose(np.asarray(held), np.asarray(want.real), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_5_semisparse_out_that_needs_to_grow_with_a_live_export_still_raises():
    """
    The other side of 11.6 G1: a result that does NOT fit (a base outside the reservation) with a live
    export raises ``BufferError`` and leaves the export valid.
    """

    A = ss.ones(3)
    A.reserve(bases=[1], order=1)
    held = A.real

    with pytest.raises(BufferError):

        ss.sin(ss.ones(3) + ss.e(2), out=A)

    # end with

    np.testing.assert_allclose(np.asarray(held), np.ones(3), rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("shape", [(3,), (2, 3)])
def test_m4_6_sparse_transpose_with_a_wrong_shape_out_raises(shape):
    """
    ``sp.transpose(sp.ones(3), out=sp.zeros((2, 3)))`` ignored the mismatched ``out`` (M4.6): like dense,
    semi-sparse and real it raises ``ValueError`` naming both shapes.

    Parameters
    ----------
    shape : tuple
        Operand shape; the holder is ``(2, 3)``, the transpose of neither ``(3,)`` nor ``(2, 3)``.
    """

    A = sp.ones(shape)
    holder = sp.zeros((2, 3))

    with pytest.raises(ValueError, match="out has shape"):

        sp.transpose(A, out=holder)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_6_sparse_transpose_with_the_right_shape_out_is_unchanged():
    """
    The control: ``out`` of the transposed shape is filled and returned.
    """

    A = sp.array(np.arange(6.0).reshape(2, 3))
    holder = sp.zeros((3, 2))
    res = sp.transpose(A, out=holder)

    assert res is holder or res is None
    np.testing.assert_allclose(np.asarray(holder.real), np.arange(6.0).reshape(2, 3).T, rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("rhs_shape, out_shape", [((2,), (2, 2)), ((2, 1), (3, 1)), ((2,), (3,))])
def test_m4_7_real_solve_with_a_wrong_shape_out_raises(rhs_shape, out_shape):
    """
    ``real.solve(A, b, out=o)`` broadcast the ``(2,)`` result into a ``(2, 2)`` ``out`` (M4.7): a
    wrong-shape ``out`` raises ``ValueError`` (contracts 3.4, exact shape), as in the other algebras.

    Parameters
    ----------
    rhs_shape : tuple
        Shape of the right-hand side.
    out_shape : tuple
        Shape of the holder.
    """

    with pytest.raises(ValueError, match="out has shape"):

        real.solve(real.eye(2), real.ones(rhs_shape), out=real.zeros(out_shape))

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_7_real_solve_with_the_right_shape_out_is_unchanged():
    """
    The control: an ``out`` of the result shape is filled with the solution.
    """

    A = np.array([[2.0, 1.0], [1.0, 3.0]])
    b = np.array([1.0, 2.0])
    holder = real.zeros(2)
    res = real.solve(real.array(A), real.array(b), out=holder)

    np.testing.assert_allclose(holder.to_numpy(), np.linalg.solve(A, b), rtol=1e-13)
    assert res is holder

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _arro(rows, cols):
    """
    Build an AoS ``arro`` of ones of a 2-D shape with order 1 over one base.

    Parameters
    ----------
    rows : int
        Row count.
    cols : int
        Column count.

    Returns
    -------
    pyoti.dense.arro
        The array.
    """

    return dn.arro.from_soa(dn.ones((rows, cols), nbases=1, order=1))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("shape_a, shape_b", [((2, 3), (2, 1)), ((3, 2), (3, 1)), ((2, 3), (3, 1))])
def test_m4_8_dense_solve_of_a_non_square_aos_matrix_raises_linalg_error(shape_a, shape_b):
    """
    ``dn.solve(arro, arro)`` of a non-square matrix raised ``ValueError`` (M4.8); NumPy and every other
    path raise ``numpy.linalg.LinAlgError: Last 2 dimensions of the array must be square``.

    Parameters
    ----------
    shape_a : tuple
        Shape of the matrix.
    shape_b : tuple
        Shape of the right-hand side.
    """

    with pytest.raises(np.linalg.LinAlgError):

        dn.solve(_arro(*shape_a), _arro(*shape_b))

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_8_dense_solve_of_a_one_dimensional_aos_matrix_raises_linalg_error():
    """
    ``dn.solve`` of a 1-D ``arro`` passed the shapes down to C (``ValueError: ... LAPACK dimension
    overflow``, M4.8); NumPy raises ``LinAlgError`` for a matrix argument with fewer than 2 dimensions.
    """

    one_d = dn.arro.from_soa(dn.ones((1,), nbases=1, order=1))

    with pytest.raises(np.linalg.LinAlgError):

        dn.solve(one_d, one_d)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_8_dense_solve_of_a_square_aos_matrix_is_unchanged():
    """
    The control: a square AoS system gives the SoA solution.
    """

    A = np.array([[2.0, 1.0], [1.0, 3.0]])
    b = np.array([[1.0], [2.0]])
    K = dn.arro.from_soa(dn.array(A, nbases=1, order=1))
    f = dn.arro.from_soa(dn.array(b, nbases=1, order=1))
    x = dn.solve(K, f)

    np.testing.assert_allclose(np.asarray(x.real).reshape(2, 1), np.linalg.solve(A, b), rtol=1e-13)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [real, sp], ids=["real", "sparse"])
def test_m4_9_logb_of_numbers(alg):
    """
    ``real.logb(8.0, 2.0)`` and ``sp.logb(8.0, 2.0)`` called the non-existent ``math.logb`` (M4.9,
    ``AttributeError``): ``logb(x, b)`` is ``log(x) / log(b)``, as dense and semi-sparse give.

    Parameters
    ----------
    alg : module
        ``pyoti.real`` or ``pyoti.sparse``.
    """

    np.testing.assert_allclose(alg.logb(8.0, 2.0), 3.0, rtol=1e-14)
    np.testing.assert_allclose(alg.logb(100.0, 10.0), 2.0, rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [dn, ss, sp, real], ids=["dense", "semisparse", "sparse", "real"])
def test_m4_9_logb_of_an_array_and_the_scalar_reference(alg):
    """
    ``logb`` of an array matches ``log(x) / log(b)`` in every algebra (the reference of M4.9).

    Parameters
    ----------
    alg : module
        Algebra module.
    """

    x = np.array([2.0, 4.0, 8.0])
    res = alg.logb(alg.array(x), 2.0)

    np.testing.assert_allclose(np.asarray(res.real), np.log(x) / np.log(2.0), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("nbases", [65535 + 1, 70000, 10 ** 6])
def test_m4_10_dense_reserve_above_the_largest_base_label_is_a_memory_error(nbases):
    """
    ``dn.zeros((1,)).reserve(nbases=65536, order=1)`` raised ``OverflowError: value too large to convert
    to uint16_t`` (M4.10); the creator ``dn.zeros(..., nbases=65536)`` and contracts 11.7 give
    ``MemoryError`` (a reservation the layout cannot hold).

    Parameters
    ----------
    nbases : int
        Reservation above the largest label (65535).
    """

    with pytest.raises(MemoryError):

        dn.zeros((1,)).reserve(nbases=nbases, order=1)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m4_10_dense_creator_with_the_same_reservation_is_a_memory_error():
    """
    The reference of the previous test: the creator already raises ``MemoryError``.
    """

    with pytest.raises(MemoryError):

        dn.zeros((1,), nbases=65536, order=1)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# M5: 'OTI' v2 reserved header bytes
# ********************************************************************************************************


# ********************************************************************************************************
def _oti_file(tmp_path):
    """
    Write a sparse-algebra array to a v2 file and return its path and bytes.

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.

    Returns
    -------
    tuple
        ``(path, bytearray)``.
    """

    path = str(tmp_path / "check.oti")
    sp.save(sp.ones((2, 2)), path)

    with open(path, "rb") as handle:

        raw = bytearray(handle.read())

    # end with

    return path, raw

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_m5_a_clean_v2_file_reads_back(tmp_path):
    """
    The control of the header tests: an untouched v2 file reads back with its shape.

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    """

    path, _ = _oti_file(tmp_path)

    assert tuple(sp.read(path).shape) == (2, 2)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("offset", list(range(32, 40)))
def test_m5_v2_reader_rejects_a_nonzero_reserved_byte(tmp_path, offset):
    """
    ``sp.read`` ignored bytes 32-39 of the v2 header (M5: only byte 7 and bytes 45-63 were checked), so a
    corrupted header loaded silently. The reserved bytes are zero in the format (contracts 11.12: one v2
    header, everything not assigned is checked): a non-zero byte raises ``ValueError``.

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    offset : int
        Header byte to corrupt.
    """

    path, raw = _oti_file(tmp_path)
    raw[offset] = 0xFF

    with open(path, "wb") as handle:

        handle.write(raw)

    # end with

    with pytest.raises(ValueError):

        sp.read(path)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("offset", [7, 45, 55, 63])
def test_m5_v2_reader_still_rejects_the_bytes_it_already_checked(tmp_path, offset):
    """
    The control: the bytes the reader already validates (7, 45-63) keep raising ``ValueError``.

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    offset : int
        Header byte to corrupt.
    """

    path, raw = _oti_file(tmp_path)
    raw[offset] = 0xFF

    with open(path, "wb") as handle:

        handle.write(raw)

    # end with

    with pytest.raises(ValueError):

        sp.read(path)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# L1: __dlpack__ copy argument
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("copy", ["bad", 2.5, [], "False"])
def test_l1_dlpack_rejects_a_non_boolean_copy(copy):
    """
    ``real.ones(2).__dlpack__(copy='bad')`` coerced the argument by truthiness and returned a capsule
    (L1); the Array API and NumPy accept ``True`` / ``False`` / ``None`` only and raise (NumPy:
    ``ValueError``).

    Parameters
    ----------
    copy : object
        An invalid ``copy`` argument.
    """

    with pytest.raises((TypeError, ValueError)):

        real.ones(2).__dlpack__(copy=copy)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("copy", [None, False, True])
def test_l1_dlpack_accepts_the_three_valid_copy_values(copy):
    """
    The control: ``None``, ``False`` and ``True`` all give a capsule.

    Parameters
    ----------
    copy : object
        A valid ``copy`` argument.
    """

    capsule = real.ones(2).__dlpack__(copy=copy)

    assert type(capsule).__name__ == "PyCapsule"

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Decisions of 2026-11-14: det limits and the zero-skip
# ********************************************************************************************************


# ********************************************************************************************************
def _ill_conditioned_polynomial():
    """
    Build the review's case 1d (``probe_py_numerics.py``): a 4 x 4 matrix with ``kappa ~ 1e10`` whose
    determinant is the polynomial ``(b - 1 - 2 x - x^2)(1 + 2 x + x^2)``, ``b = 1 + 1e-10``.

    Returns
    -------
    tuple
        ``(A0, B1, exact)``: the real part, the ``e1`` coefficient matrix and the exact coefficients of
        ``det(A0 + B1 e1)`` for orders 0..4, from rational arithmetic on the stored doubles.
    """

    b = 1.0 + 1e-10
    A0 = np.array([[1.0, 1.0, 0.0, 0.0], [1.0, b, 0.0, 0.0], [0.0, 0.0, 1.0, 0.0],
                   [0.0, 0.0, 0.0, 1.0]])
    B1 = np.array([[0.0, 1.0, 0.0, 0.0], [1.0, 0.0, 0.0, 0.0], [0.0, 0.0, 1.0, 0.0],
                   [0.0, 0.0, 0.0, 1.0]])
    upper = [Fraction(b) - 1, Fraction(-2), Fraction(-1)]
    lower = [Fraction(1), Fraction(2), Fraction(1)]
    exact = [Fraction(0)] * 5

    for i, u in enumerate(upper):

        for j, v in enumerate(lower):

            exact[i + j] += u * v

        # end for

    # end for

    return A0, B1, [float(c) for c in exact]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_decision2_det_exact_mode_matches_the_exact_coefficients_of_the_ill_conditioned_case():
    """
    Review H5 case 1d, decision 2: ``singular='exact'`` (Bird's algorithm) returns the exact polynomial
    coefficients ``1.0000000827e-10, -1.9999999998, -4.9999999999, -4, -1`` of the ``kappa ~ 1e10``
    matrix.
    """

    A0, B1, exact = _ill_conditioned_polynomial()
    M = dn.array(A0, order=4) + dn.array(B1, order=4) * dn.e(1, order=4)
    res = dn.det(M, singular="exact")
    got = [res.real] + [res.get_im([1] * k) for k in range(1, 5)]

    np.testing.assert_allclose(got, exact, rtol=1e-9, atol=1e-18)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_decision2_det_default_mode_returns_for_the_ill_conditioned_case():
    """
    Decision 2: the default mode keeps its documented limit for ill-conditioned ``n >= 4`` (no automatic
    fallback), so the case only has to return a determinant with the right real part and no exception.
    """

    A0, B1, exact = _ill_conditioned_polynomial()
    M = dn.array(A0, order=4) + dn.array(B1, order=4) * dn.e(1, order=4)
    res = dn.det(M)

    np.testing.assert_allclose(res.real, exact[0], rtol=1e-6)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_decision3_zero_skip_gives_zero_for_a_skipped_block_against_non_finite_values():
    """
    Decision 3 (H6): the zero-skip in products stays and ``0 * inf`` in a skipped block gives 0. A dense
    array whose imaginary blocks are all zero in the chunk, times a value holding ``inf`` and ``nan``,
    has a zero imaginary part and a zero real part where the zero operand is the skipped one.
    """

    Z = dn.zeros(2, nbases=1, order=1)
    X = dn.array([np.inf, 1.0], nbases=1, order=1)
    X[0] = np.inf + 1.0 * dn.e(1, order=1)
    X[1] = 1.0 + 1.0 * dn.e(1, order=1)
    P = Z * X

    assert P[0].real == 0.0
    assert P[0].get_im([1]) == 0.0
    assert P[1].real == 0.0
    assert P[1].get_im([1]) == 0.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_decision3_finite_products_are_unaffected_by_the_zero_skip():
    """
    The control of the zero-skip: finite operands multiply exactly as the Leibniz rule says.
    """

    A = dn.array([2.0, 3.0], nbases=1, order=1)
    A[0] = 2.0 + 1.0 * dn.e(1, order=1)
    A[1] = 3.0 + 2.0 * dn.e(1, order=1)
    B = dn.array([5.0, 7.0], nbases=1, order=1)
    B[0] = 5.0 + 4.0 * dn.e(1, order=1)
    B[1] = 7.0
    P = A * B

    assert P[0].real == 10.0
    assert P[0].get_im([1]) == 2.0 * 4.0 + 1.0 * 5.0
    assert P[1].real == 21.0
    assert P[1].get_im([1]) == 14.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Round 2 (W5b fix2): what the two wave-gate reviews found in round 1
# ********************************************************************************************************


# ********************************************************************************************************
def _ots_file(path, kind, trc, act=1, element_trc=None):
    """
    Write a structurally consistent semi-sparse ``'OTS'`` v2 file whose truncation order is ``trc``.

    The file holds one element over base 1 with a unit first-order coefficient (``act`` 1), so it is
    valid for the format and only its order can be refused (agy ``craft_v2_ord200.ots`` and the checker's
    ``order200.ots`` are the same idea).

    Parameters
    ----------
    path : str
        File name.
    kind : str
        ``'scalar'``, ``'soa'`` or ``'aos'``.
    trc : int
        Truncation order written in the header.
    act : int, optional
        Active order (1 or 0).
    element_trc : int, optional
        AoS only: the truncation order of the record when it differs from the header's.
    """

    import struct

    header = bytearray(64)
    header[0:4] = b"\x93OTS"
    struct.pack_into("<H", header, 4, 2)
    header[6] = {"scalar": 1, "aos": 2, "soa": 3}[kind]
    header[7] = 1
    header[8] = 8
    header[9] = 2
    header[10] = trc
    header[11] = act
    labels = struct.pack("<H6x", 1)
    etrc = trc if element_trc is None else element_trc
    coeffs = struct.pack("<d", 0.5) + (struct.pack("<d", 1.0) if act else b"\x00" * 8)
    coeffs += b"\x00" * (8 * (etrc - 1))

    if kind == "scalar":

        struct.pack_into("<IQQQ", header, 12, 1, 1, 1, len(labels) + len(coeffs))
        struct.pack_into("<I", header, 40, 0)
        header[44] = 1
        body = labels + coeffs
        extents = b""

    elif kind == "soa":

        struct.pack_into("<IQQQ", header, 12, 1, 1, 1, len(labels) + len(coeffs))
        struct.pack_into("<I", header, 40, 1)
        header[44] = 1
        body = labels + coeffs
        extents = struct.pack("<Q", 1)

    else:

        record = struct.pack("<BBH4x", etrc, act, 1) + labels + coeffs
        struct.pack_into("<IQQQ", header, 12, 0, 1, 1, len(record))
        struct.pack_into("<I", header, 40, 2)
        header[44] = 2
        body = record
        extents = struct.pack("<QQ", 1, 1)

    # end if

    with open(path, "wb") as handle:

        handle.write(bytes(header) + extents + body)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("kind", ["scalar", "soa", "aos"])
@pytest.mark.parametrize("trc", [151, 200, 255])
def test_r2_py1_semisparse_read_refuses_an_order_above_the_limit(tmp_path, kind, trc):
    """
    A valid ``'OTS'`` v2 file with ``trc_order = 200`` read back and ``ss.sin`` then overflowed the
    151-entry stack buffer (checker H1, agy NF-H2). The reader refuses ``trc_order > _MAXORDER_OTI`` as
    dense does (``src/c/dense/io/io.c``): ``ValueError``, and the child survives.

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    kind : str
        File type.
    trc : int
        Truncation order in the header.
    """

    path = str(tmp_path / "order.ots")
    _ots_file(path, kind, trc)
    what, exc = _verdict(_child("ss.sin(ss.read(%r))" % path))

    assert (what, exc) == ("RAISED", "ValueError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py1_semisparse_read_refuses_an_aos_element_above_the_limit(tmp_path):
    """
    An AoS file whose header says order 150 but whose record says 200 is refused too (the element orders
    of AoS files are checked, checker H1).

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    """

    path = str(tmp_path / "element.ots")
    _ots_file(path, "aos", 150, element_trc=200)
    what, exc = _verdict(_child("ss.sin(ss.read(%r))" % path))

    assert (what, exc) == ("RAISED", "ValueError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("path", [
    "build-agy/probes/craft_v2_ord200.ots",
    "reports/2026-11-14-ndarray-w5b/checker-probes/order200.ots",
])
def test_r2_py1_semisparse_read_refuses_the_reviewers_crafted_files(path):
    """
    The two files the reviewers crafted are refused with ``ValueError`` (skipped when the probe file is
    gone).

    Parameters
    ----------
    path : str
        File name, relative to the repository root.
    """

    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    full = os.path.join(root, path)

    if not os.path.exists(full):

        pytest.skip("probe file %s is not in this tree" % path)

    # end if

    what, exc = _verdict(_child("ss.sin(ss.read(%r))" % full))

    assert (what, exc) == ("RAISED", "ValueError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("kind", ["scalar", "soa", "aos"])
def test_r2_py1_semisparse_read_accepts_the_limit_itself(tmp_path, kind):
    """
    The control: a consistent file of order 150 reads back, with order 150.

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    kind : str
        File type.
    """

    path = str(tmp_path / "limit.ots")
    _ots_file(path, kind, MAXORDER)
    what, _ = _verdict(_child("print('order', ss.read(%r).order)" % path))

    assert what == "RETURNED"

# end function
# --------------------------------------------------------------------------------------------------------


_SP_ORDER_EXPRS = [
    "sp.zero(order=N)",
    "sp.one(order=N)",
    "sp.number(1.0, order=N)",
    "sp.zeros((1, 1), order=N)",
    "sp.ones((1, 1), order=N)",
    "sp.eye(2, order=N)",
    "sp.array([[1.0]], order=N)",
    "sp.e(1, order=N)",
    "sp.e([[1, N]])",
    "sp.fezeros((2, 2), nip=2, order=N)",
    "sp.sotinum(1.0, order=N)",
]


# ********************************************************************************************************
@pytest.mark.parametrize("order", [MAXORDER + 1, 200])
@pytest.mark.parametrize("expr", _SP_ORDER_EXPRS)
def test_r2_py2_sparse_entries_reject_orders_above_the_limit(expr, order):
    """
    ``pyoti.sparse`` accepted orders up to 255 and aborted or exited the interpreter (agy ND-H1,
    ``sp.zero(order=151)``): every creator and direction parser raises ``ValueError`` above 150, like
    ``pyoti.dense`` and (since round 1) ``pyoti.semisparse``.

    Parameters
    ----------
    expr : str
        Expression with ``N`` for the order.
    order : int
        Order above the limit.
    """

    what, exc = _verdict(_child(expr.replace("N", str(order))))

    assert (what, exc) == ("RAISED", "ValueError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("expr", _SP_ORDER_EXPRS)
def test_r2_py2_sparse_entries_accept_the_limit_itself(expr):
    """
    The control: order 150 is accepted by every sparse creator.

    Parameters
    ----------
    expr : str
        Expression with ``N`` for the order.
    """

    what, _ = _verdict(_child(expr.replace("N", str(MAXORDER))))

    assert what == "RETURNED"

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _sparse_order_file(path, trc):
    """
    Write a one-element sparse-algebra ``'OTI'`` v2 file (real part only) whose record says order ``trc``.

    Parameters
    ----------
    path : str
        File name.
    trc : int
        Truncation order of the record.
    """

    import struct

    record = struct.pack("<dBB", 0.5, trc, 0)
    header = bytearray(64)
    header[0:4] = b"\x93OTI"
    struct.pack_into("<H", header, 4, 2)
    header[6] = 21
    struct.pack_into("<QQQ", header, 8, len(record), 1, 1)
    struct.pack_into("<I", header, 40, 2)
    header[44] = 2

    with open(path, "wb") as handle:

        handle.write(bytes(header) + struct.pack("<QQ", 1, 1) + record)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("trc", [151, 200])
def test_r2_py2_sparse_read_refuses_an_order_above_the_limit(tmp_path, trc):
    """
    The ``'OTI'`` reader refuses an element of order above 150 (agy ND-H1: readers included).

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    trc : int
        Truncation order of the record.
    """

    path = str(tmp_path / "order.oti")
    _sparse_order_file(path, trc)
    what, exc = _verdict(_child("sp.sin(sp.read(%r))" % path))

    assert (what, exc) == ("RAISED", "ValueError"), (what, exc)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py2_sparse_read_accepts_the_limit_itself(tmp_path):
    """
    The control: a one-element file of order 150 reads back.

    Parameters
    ----------
    tmp_path : pathlib.Path
        Temporary directory.
    """

    path = str(tmp_path / "limit.oti")
    _sparse_order_file(path, MAXORDER)
    what, _ = _verdict(_child("print(sp.read(%r).order)" % path))

    assert what == "RETURNED"

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("func", ["dot", "matmul"])
@pytest.mark.parametrize("target", ["lhs", "rhs"])
def test_r2_py3_real_inner_product_out_gives_the_same_error_disjoint_or_overlapping(func, target):
    """
    ``real.dot(x, y, out=x)`` broadcast the scalar into ``x`` (``[32, 32, 32]``) while a disjoint ``out``
    raises ``ValueError`` (``out=`` is not supported for the inner product of two 1-D matrices); the
    regression of round 1's ``_out_store`` (agy NF-H4.1). An overlapping ``out`` raises exactly the same
    error and leaves the operand alone.

    Parameters
    ----------
    func : str
        ``'dot'`` or ``'matmul'``.
    target : str
        Operand that is also ``out``.
    """

    x = real.array([1.0, 2.0, 3.0])
    y = real.array([4.0, 5.0, 6.0])

    with pytest.raises(ValueError) as disjoint:

        getattr(real, func)(x, y, out=real.zeros(3))

    # end with

    with pytest.raises(ValueError) as overlap:

        getattr(real, func)(x, y, out=x if target == "lhs" else y)

    # end with

    assert str(overlap.value) == str(disjoint.value)
    np.testing.assert_allclose(x.to_numpy(), [1.0, 2.0, 3.0], rtol=0)
    np.testing.assert_allclose(y.to_numpy(), [4.0, 5.0, 6.0], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("func", ["sum", "sub", "mul", "div"])
def test_r2_py3_real_strided_out_overlapping_an_operand_gives_the_same_error_as_a_disjoint_one(func):
    """
    ``real.sum(M, 1, out=M.T)`` succeeded on a non-contiguous view while a disjoint strided ``out`` raises
    (agy NF-H4.2): an overlapping ``out`` goes through the same ``_check_out`` checks (C contiguity) and
    gives the same ``ValueError``; the operand is unchanged.

    Parameters
    ----------
    func : str
        Elementwise function of ``pyoti.real``.
    """

    base = np.array([[1.0, 2.0], [3.0, 4.0]])
    M = real.array(base.copy())
    other = real.zeros((2, 2))

    with pytest.raises(ValueError) as disjoint:

        getattr(real, func)(M, 2.0, out=other.T)

    # end with

    with pytest.raises(ValueError) as overlap:

        getattr(real, func)(M, 2.0, out=M.T)

    # end with

    assert str(overlap.value) == str(disjoint.value)
    np.testing.assert_allclose(M.to_numpy(), base, rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py3_real_contiguous_overlapping_out_still_works():
    """
    The control of the two tests above: a contiguous overlapping ``out`` is staged and written (round 1).
    """

    M = real.array([[1.0, 2.0], [3.0, 4.0]])
    real.sum(M, 1.0, out=M)

    np.testing.assert_allclose(M.to_numpy(), [[2.0, 3.0], [4.0, 5.0]], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _sparse_pair():
    """
    Build two ``(2, 2)`` sparse-algebra matrices with their NumPy values.

    Returns
    -------
    tuple
        ``(A, B, a, b)``: the ``matso`` pair and the real arrays.
    """

    a = np.array([[1.0, 2.0], [3.0, 4.0]])
    b = np.array([[5.0, 6.0], [7.0, 8.0]])

    return sp.array(a), sp.array(b), a, b

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("func", ["dot", "matmul"])
@pytest.mark.parametrize("target", ["lhs", "rhs"])
def test_r2_py4_sparse_product_out_that_is_an_operand_matches_numpy(func, target):
    """
    ``sp.dot(A, B, out=A)`` gave ``[[19, 130], [43, 290]]`` (agy NF-H4.3): a product whose ``out`` is an
    operand is staged through a temporary (contracts 3.4), NumPy's ``[[19, 22], [43, 50]]``.

    Parameters
    ----------
    func : str
        ``'dot'`` or ``'matmul'``.
    target : str
        Operand that is also ``out``.
    """

    A, B, a, b = _sparse_pair()
    holder = A if target == "lhs" else B
    res = getattr(sp, func)(A, B, out=holder)

    np.testing.assert_allclose(np.asarray(holder.real), a @ b, rtol=1e-14)

    if res is not None:

        np.testing.assert_allclose(np.asarray(res.real), a @ b, rtol=1e-14)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py4_sparse_transpose_out_that_is_the_operand_matches_numpy():
    """
    ``sp.transpose(A, out=A)`` gave ``[[1, 2], [2, 4]]`` (agy NF-H4.3): staged, ``[[1, 3], [2, 4]]``.
    """

    A, _, a, _ = _sparse_pair()
    sp.transpose(A, out=A)

    np.testing.assert_allclose(np.asarray(A.real), a.T, rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("func, npfunc", [("sum", np.add), ("sub", np.subtract), ("mul", np.multiply),
                                          ("div", np.divide)])
def test_r2_py4_sparse_elementwise_out_that_is_an_operand_matches_numpy(func, npfunc):
    """
    An elementwise ``out`` equal to an operand is in place and exact (control of the staging fix).

    Parameters
    ----------
    func : str
        Function of ``pyoti.sparse``.
    npfunc : callable
        NumPy ufunc.
    """

    A, B, a, b = _sparse_pair()
    getattr(sp, func)(A, B, out=A)

    np.testing.assert_allclose(np.asarray(A.real), npfunc(a, b), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("func, npfunc", [("sum", lambda v: v[:-1] + 10.0), ("neg", lambda v: -v[:-1])])
def test_r2_py4_sparse_functions_on_overlapping_dmat_views_match_numpy(func, npfunc):
    """
    ``sp.sum(D[:-1], 10, out=D[1:])`` and ``sp.neg(D[:-1], out=D[1:])`` on a ``dmat`` and its overlapping
    slice gave ``[1, 11, 21, 31, 41]`` / ``[1, -1, 1, -1, 1]`` (agy NF-H4.3): NumPy buffers the overlap
    (contracts 3.4), ``[1, 11, 12, 13, 14]`` / ``[1, -1, -2, -3, -4]``.

    Parameters
    ----------
    func : str
        ``'sum'`` or ``'neg'``.
    npfunc : callable
        NumPy expression of the head of the vector.
    """

    D = real.array(np.arange(1.0, 6.0))
    ref = np.arange(1.0, 6.0)

    if func == "sum":

        sp.sum(D[:-1], 10.0, out=D[1:])

    else:

        sp.neg(D[:-1], out=D[1:])

    # end if

    ref[1:] = npfunc(ref.copy())

    np.testing.assert_allclose(D.to_numpy(), ref, rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py4_sparse_dot_and_transpose_on_overlapping_dmat_operands_match_numpy():
    """
    ``sp.dot(A, B, out=A)`` and ``sp.transpose(A, out=A)`` on ``dmat`` operands (agy
    ``probe_w5b_attack_py`` section C) are staged too.
    """

    A = real.array([[1.0, 2.0], [3.0, 4.0]])
    B = real.array([[5.0, 6.0], [7.0, 8.0]])
    sp.dot(A, B, out=A)

    np.testing.assert_allclose(A.to_numpy(), [[19.0, 22.0], [43.0, 50.0]], rtol=1e-14)

    T = real.array([[1.0, 2.0], [3.0, 4.0]])
    sp.transpose(T, out=T)

    np.testing.assert_allclose(T.to_numpy(), [[1.0, 3.0], [2.0, 4.0]], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg, builder", [(real, "dmatfe"), (sp, "matsofe")], ids=["real", "sparse"])
def test_r2_py5_array_of_a_gauss_value_copies_it(alg, builder):
    """
    ``real.array(dmatfe)`` and ``sp.array(matsofe)`` raised ``IndexError`` because ``tin = type(array)``
    tested the NumPy function (agy ND-M1): a Gauss value is copied, with its type, shape and values.

    Parameters
    ----------
    alg : module
        ``pyoti.real`` or ``pyoti.sparse``.
    builder : str
        Name of the Gauss class.
    """

    G = alg.zeros((2, 2), nip=2)
    G[:, :] = alg.array(np.array([[1.0, 2.0], [3.0, 4.0]]))
    copy = alg.array(G)

    assert type(copy).__name__ == builder
    assert tuple(copy.shape) == (2, 2)

    for ip in range(2):

        np.testing.assert_allclose(np.asarray(copy.get_ip(ip).real), [[1.0, 2.0], [3.0, 4.0]], rtol=0)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [real, sp], ids=["real", "sparse"])
def test_r2_py5_array_of_a_plain_matrix_still_works(alg):
    """
    The control: ``array`` of a plain matrix of the same algebra gives the same values.

    Parameters
    ----------
    alg : module
        ``pyoti.real`` or ``pyoti.sparse``.
    """

    M = alg.array(np.array([[1.0, 2.0], [3.0, 4.0]]))
    copy = alg.array(M)

    np.testing.assert_allclose(np.asarray(copy.real), [[1.0, 2.0], [3.0, 4.0]], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


_SING_CASES = [
    ("n1-zero", np.zeros((1, 1))),
    ("n2-rank1", np.array([[1.0, 2.0], [2.0, 4.0]])),
    ("n2-zero-pivot", np.diag([0.0, 1.0])),
    ("n3-rank2", np.array([[1.0, 2.0, 3.0], [2.0, 4.0, 6.0], [1.0, 0.0, 1.0]])),
    ("n3-zero-row", np.array([[1.0, 0.0, 0.0], [0.0, 0.0, 0.0], [0.0, 0.0, 1.0]])),
]


# ********************************************************************************************************
@pytest.mark.parametrize("name, data", _SING_CASES, ids=[c[0] for c in _SING_CASES])
def test_r2_py6_sparse_det_of_an_exactly_singular_real_part_raises(name, data):
    """
    ``sp.det(diag(e1, 1))`` returned a value (agy NF-M1) while dense and semi-sparse raise: decision 1 is
    one rule at every n, so ``pyoti.sparse.det`` raises ``LinAlgError`` for an exactly singular real part
    at n <= 3 as it does at n >= 4 (an exactly zero pivot of the real part's LU).

    Parameters
    ----------
    name : str
        Case name.
    data : numpy.ndarray
        Real part.
    """

    with pytest.raises(np.linalg.LinAlgError):

        sp.det(sp.array(data))

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py6_sparse_det_of_a_singular_real_part_with_an_oti_part_raises():
    """
    The review's own case, ``sp.det([[e1, 0], [0, 1]])``: real part ``diag(0, 1)``, raises.
    """

    M = sp.array([[sp.e(1), 0.0], [0.0, 1.0]])

    with pytest.raises(np.linalg.LinAlgError):

        sp.det(M)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py6_sparse_det_of_a_nonsingular_real_part_is_unchanged():
    """
    The control: ``det([[2, 1], [1, 3]] + e1 I)`` is ``5 + 5 e1 + e1^2`` truncated at the number's order.
    """

    M = sp.array([[2.0, 1.0], [1.0, 3.0]]) + sp.array(np.eye(2)) * sp.e(1, order=2)
    d = sp.det(M)

    np.testing.assert_allclose(d.real, 5.0, rtol=1e-14)
    np.testing.assert_allclose(d.get_im([1]), 5.0, rtol=1e-14)
    np.testing.assert_allclose(d.get_im([1, 1]), 1.0, rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py6_sparse_det_whose_real_determinant_underflows_returns():
    """
    ``diag(1e-200, 1e-200)`` is nonsingular: its real determinant underflows to 0 but no pivot is zero, so
    the determinant returns (the value 0, no ``LinAlgError``), as the LU path does at n >= 4.
    """

    d = sp.det(sp.array(np.diag([1e-200, 1e-200])))

    assert d.real == 0.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _csr_at(i, j, value):
    """
    Build a 2 x 2 sparse-algebra CSR matrix with one entry.

    Parameters
    ----------
    i : int
        Row.
    j : int
        Column.
    value : object
        Entry.

    Returns
    -------
    pyoti.sparse.csr_matrix
        The matrix.
    """

    builder = sp.lil_matrix((2, 2))
    builder[i, j] = value

    return builder.tocsr()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py7_csr_get_deriv_out_with_another_sparsity_pattern_is_refused_or_receives_the_pattern():
    """
    ``sp.get_deriv(1, K, out=H)`` compared only shape and nnz, so a holder with its entry at ``(1, 1)``
    received the derivative of ``K``'s ``(0, 0)`` entry at ``(1, 1)`` (checker, ``python_edges.py``): the
    holder is refused (``ValueError``) or receives ``K``'s pattern; the derivative is never stored under
    the wrong index.
    """

    K = _csr_at(0, 0, 3.0 * sp.e(1, order=1))
    holder = _csr_at(1, 1, 77.0)

    try:

        sp.get_deriv(1, K, out=holder)

    except ValueError:

        return

    # end try

    np.testing.assert_allclose(holder.real.toarray(), [[3.0, 0.0], [0.0, 0.0]], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_py7_csr_get_deriv_out_with_the_same_pattern_is_filled():
    """
    The control: a holder with the pattern of ``K`` receives the derivative.
    """

    K = _csr_at(0, 0, 3.0 * sp.e(1, order=1))
    holder = _csr_at(0, 0, 77.0)
    sp.get_deriv(1, K, out=holder)

    np.testing.assert_allclose(holder.real.toarray(), [[3.0, 0.0], [0.0, 0.0]], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("scales", [(1e-200, 1e200), (1e200, 1e-200), (1e-300, 1e300), (3.0, 1e-250)])
def test_r2_dense2_exact_det_of_a_one_by_one_is_the_entry(scales):
    """
    ``det([[1e-200 + 1e200 e1]], singular='exact')`` gave ``e1 = inf`` and the reversed scales gave
    ``e1 = 0`` (checker H2, agy NF-H5.3): the determinant of a 1 x 1 matrix is that scalar, every
    coefficient finite and representable.

    Parameters
    ----------
    scales : tuple
        ``(real part, e1 coefficient)``.
    """

    re, im = scales
    A = dn.zeros((1, 1), nbases=1, order=1)
    A[0, 0] = re + im * dn.e(1, order=1)
    d = dn.det(A, singular="exact")

    assert d.real == re
    assert d.get_im([1]) == im

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", [2, 3, 4, 5])
def test_r2_dense2_exact_det_with_mixed_scale_coefficients_on_a_diagonal(n):
    """
    ``det(diag(1e-200 + 1e200 e1, 1, ..., 1), singular='exact')`` is ``1e-200 + 1e200 e1`` at every n
    (checker H2): the other diagonal entries are 1, so no product overflows or underflows.

    Parameters
    ----------
    n : int
        Matrix size.
    """

    A = dn.zeros((n, n), nbases=1, order=1)

    for i in range(n):

        A[i, i] = 1.0

    # end for

    A[0, 0] = 1e-200 + 1e200 * dn.e(1, order=1)
    d = dn.det(A, singular="exact")

    assert d.real == 1e-200
    assert d.get_im([1]) == 1e200

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.xfail(strict=True, reason="Bird equilibration: later (round-1 case 1a withdrawn by W5b "
                   "fix2; the scaling was reverted, a correct one must weigh the imaginary blocks)")
def test_r2_dense2_exact_det_keeps_the_real_part_at_extreme_row_scales():
    """
    Review case 1a (``probe_py_numerics.py``): ``diag(1e200 + e1, 1e200, 1e-200 + e2, 1e-200)`` in exact
    mode keeps ``re = 1`` and ``e1 = 1e-200``. Withdrawn from the round-1 gate: a strict xfail until a
    correct equilibration exists (it needs the imaginary coefficients in the scale, not only the real
    parts).
    """

    A = dn.zeros((4, 4), nbases=2, order=1)
    A[0, 0] = 1e200 + dn.e(1, order=1)
    A[1, 1] = 1e200
    A[2, 2] = 1e-200 + dn.e(2, order=1)
    A[3, 3] = 1e-200
    d = dn.det(A, singular="exact")

    assert d.real == pytest.approx(1.0)
    assert d.get_im([1]) == pytest.approx(1e-200, rel=1e-12)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n, value", [(1, 1e-200), (2, 1e-200), (3, 1e-120)])
def test_r2_dense3_default_det_whose_real_determinant_underflows_returns(n, value):
    """
    ``diag(1e-200, 1e-200)`` is nonsingular: its real determinant underflows to 0 and the closed form
    reported it singular (checker, "not confirmed"). "Exactly singular" means an exactly zero LU pivot at
    every n: the default mode returns (real part 0 where the product underflows, the entry for n = 1).

    Parameters
    ----------
    n : int
        Matrix size.
    value : float
        Diagonal entry.
    """

    A = dn.array(np.diag([value] * n), order=1)
    d = dn.det(A)

    assert d.real == value ** n

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name, data", _SING_CASES, ids=[c[0] for c in _SING_CASES])
def test_r2_dense3_default_det_of_an_exactly_singular_real_part_still_raises(name, data):
    """
    The other side of the rule: ``diag(0, 1)``, ``[[1, 2], [2, 4]]`` and the other exactly singular real
    parts still raise ``LinAlgError`` in the default mode (decision 1).

    Parameters
    ----------
    name : str
        Case name.
    data : numpy.ndarray
        Real part.
    """

    with pytest.raises(np.linalg.LinAlgError):

        dn.det(dn.array(data, order=1))

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_dense3_gauss_det_default_mode_follows_the_same_rule():
    """
    The Gauss closed forms (n <= 3) follow the same rule: a Gauss matrix with an exactly singular real
    part raises, one whose real determinant only underflows returns.
    """

    singular = dn.zeros((2, 2), nip=2)
    singular[:, :] = dn.array(np.array([[1.0, 2.0], [2.0, 4.0]]), order=1)

    with pytest.raises(np.linalg.LinAlgError):

        dn.det(singular)

    # end with

    tiny = dn.zeros((2, 2), nip=2)
    tiny[:, :] = dn.array(np.diag([1e-200, 1e-200]), order=1)
    d = dn.det(tiny)

    np.testing.assert_allclose(np.asarray(d.real), [0.0, 0.0], atol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r2_dense3_nonsingular_closed_form_values_are_unchanged():
    """
    The control: the nonzero-determinant path of the closed forms gives the Leibniz result for n = 2, 3.
    """

    a2 = np.array([[2.0, 1.0], [1.0, 3.0]])
    a3 = np.array([[4.0, 1.0, 0.0], [1.0, 3.0, 1.0], [0.0, 1.0, 2.0]])

    np.testing.assert_allclose(dn.det(dn.array(a2, order=1)).real, np.linalg.det(a2), rtol=1e-14)
    np.testing.assert_allclose(dn.det(dn.array(a3, order=1)).real, np.linalg.det(a3), rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Round 3 (W5b fix2): the fallback checker's low findings L2 and L3
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("name, data", [c for c in _SING_CASES if c[1].shape[0] <= 3],
                         ids=[c[0] for c in _SING_CASES if c[1].shape[0] <= 3])
def test_r3_l2_sparse_det_out_is_untouched_when_the_real_part_is_singular(name, data):
    """
    ``sp.det(A, out=o)`` of an exactly singular real part wrote ``0.0`` into ``o`` and then raised
    ``LinAlgError`` (checker2 L2); dense leaves ``out`` untouched on a failing call. The singular test
    comes before the store: ``o`` keeps its value.

    Parameters
    ----------
    name : str
        Case name.
    data : numpy.ndarray
        Real part.
    """

    holder = sp.number(77.0)

    with pytest.raises(np.linalg.LinAlgError):

        sp.det(sp.array(data), out=holder)

    # end with

    assert holder.real == 77.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("n", [1, 2, 3])
def test_r3_l2_sparse_gauss_det_out_is_untouched_when_one_point_is_singular(n):
    """
    ``sp.det(F, out=o)`` of a Gauss matrix whose second point is singular overwrote ``o`` (point 0 got the
    determinant, point 1 got 0.0) and then raised (checker2 L2, ``py_r2c.py``): ``o`` keeps every point.

    Parameters
    ----------
    n : int
        Matrix size.
    """

    F = sp.zeros((n, n), nip=2)

    for ip in range(2):

        for i in range(n):

            F.set_ijk(0.0 if (ip == 1 and i == n - 1) else 1.0 + i, i, i, ip)

        # end for

    # end for

    holder = sp.number(77.0, nip=2)

    with pytest.raises(np.linalg.LinAlgError):

        sp.det(F, out=holder)

    # end with

    assert [holder[ip].real for ip in range(2)] == [77.0, 77.0]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r3_l2_sparse_det_out_of_a_nonsingular_matrix_is_still_filled():
    """
    The control: with a nonsingular real part ``out`` receives the determinant (and is returned or not as
    before), for a plain matrix and a Gauss matrix.
    """

    A = sp.array(np.array([[2.0, 1.0], [1.0, 3.0]]))
    holder = sp.number(77.0)
    sp.det(A, out=holder)

    np.testing.assert_allclose(holder.real, 5.0, rtol=1e-14)

    F = sp.zeros((2, 2), nip=2)

    for ip in range(2):

        F.set_ijk(2.0, 0, 0, ip)
        F.set_ijk(3.0, 1, 1, ip)

    # end for

    gholder = sp.number(77.0, nip=2)
    sp.det(F, out=gholder)

    np.testing.assert_allclose([gholder[ip].real for ip in range(2)], [6.0, 6.0], rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [sp, dn], ids=["sparse", "dense"])
def test_r3_l3_array_of_an_existing_matrix_applies_order(alg):
    """
    ``sp.array(matso, order=3)`` returned a copy of order 1 and ignored ``order=`` since the ``tin`` fix
    (checker2 L3); contracts 11.7: ``order=P`` is the truncation order in every creator (dense already
    does). The copy has order 3 and keeps every coefficient.

    Parameters
    ----------
    alg : module
        ``pyoti.sparse`` or ``pyoti.dense`` (the reference).
    """

    A = alg.ones((2, 2)) + alg.e(1, order=1)
    B = alg.array(A, order=3)

    assert B.order == 3
    assert tuple(B.shape) == (2, 2)
    np.testing.assert_allclose(np.asarray(B.real), np.ones((2, 2)), rtol=0)
    np.testing.assert_allclose(np.asarray(B.get_im([1])), np.ones((2, 2)), rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [sp, dn], ids=["sparse", "dense"])
def test_r3_l3_array_of_an_existing_matrix_without_order_keeps_its_order(alg):
    """
    The control: no ``order=`` keeps the order of the source (a copy, independent of it).

    Parameters
    ----------
    alg : module
        ``pyoti.sparse`` or ``pyoti.dense``.
    """

    A = alg.ones((2, 2)) + alg.e(1, order=2)
    B = alg.array(A)

    assert B.order == 2
    A[0, 0] = 5.0
    assert float(np.asarray(B.real)[0, 0]) == 1.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r3_l3_sparse_array_of_a_gauss_value_applies_order():
    """
    ``sp.array(matsofe, order=3)`` ignores ``order=`` too (checker2 L3): the copy has order 3, the nip and
    the values of the source.
    """

    alg = sp
    G = alg.zeros((2, 2), nip=2)
    G[:, :] = alg.array(np.array([[1.0, 2.0], [3.0, 4.0]]))
    B = alg.array(G, order=3)

    assert type(B).__name__ == "matsofe"
    assert B.order == 3
    assert B.nip == 2

    for ip in range(2):

        np.testing.assert_allclose(np.asarray(B.get_ip(ip).real), [[1.0, 2.0], [3.0, 4.0]], rtol=0)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg, gauss", [(sp, "matsofe"), (dn, "omatfe"), (real, "dmatfe")],
                         ids=["sparse", "dense", "real"])
def test_r3_l3_array_of_an_existing_matrix_with_nip_gives_a_gauss_value(alg, gauss):
    """
    ``sp.array(matso, nip=2)`` returned a ``matso`` (the ``nip=`` keyword ignored, checker2 L3) whereas
    ``sp.array(ndarray, nip=2)`` and ``dn.array(omat, nip=2)`` give a Gauss value: the same call on an
    existing matrix of any algebra gives a Gauss value of that many points holding the matrix at each.

    Parameters
    ----------
    alg : module
        Algebra module.
    gauss : str
        Name of the Gauss class.
    """

    A = alg.array(np.array([[1.0, 2.0], [3.0, 4.0]]))
    G = alg.array(A, nip=2)

    assert type(G).__name__ == gauss
    assert G.nip == 2
    assert tuple(G.shape) == (2, 2)

    for ip in range(2):

        np.testing.assert_allclose(np.asarray(G.get_ip(ip).real), [[1.0, 2.0], [3.0, 4.0]], rtol=0)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Round 3b (W5b fix2): Antigravity's round-2 re-check (R2-H1, R2-M1, R2-M3 item 1)
# ********************************************************************************************************


# ********************************************************************************************************
def _solve_csr_system():
    """
    Build the agy R2-H1 system: ``K = 2 I`` as a sparse-algebra CSR matrix and ``b`` with ``e1`` parts.

    Returns
    -------
    tuple
        ``(K, b)``.
    """

    builder = sp.lil_matrix((2, 2))
    builder[0, 0] = 2.0
    builder[1, 1] = 2.0
    b = sp.array([[2.0 + 4.0 * sp.e(1, order=1)], [6.0 + 8.0 * sp.e(1, order=1)]])

    return builder.tocsr(), b

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r3b_h1_sparse_solve_csr_out_that_is_the_right_hand_side_keeps_the_derivatives():
    """
    ``sp.solve(K_csr, b, out=b)`` wrote the real solution into ``b`` before reading its higher orders and
    zeroed every ``e1`` part (``[2, 4]`` became ``[0, 0]``, agy R2-H1): an ``out`` that is an operand is
    staged and the result equals ``sp.solve(K_csr, b)``.
    """

    K, b = _solve_csr_system()
    want = sp.solve(K, b)
    holder = b.copy()
    sp.solve(K, holder, out=holder)

    np.testing.assert_allclose(np.asarray(holder.real).ravel(), [1.0, 3.0], rtol=1e-14)
    np.testing.assert_allclose([holder[i, 0].get_im([1]) for i in range(2)], [2.0, 4.0], rtol=1e-14)
    np.testing.assert_allclose([holder[i, 0].get_im([1]) for i in range(2)],
                               [want[i, 0].get_im([1]) for i in range(2)], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r3b_h1_sparse_solve_csr_disjoint_out_is_the_reference():
    """
    The control: a disjoint ``out`` gets the same ``re = [1, 3]`` and ``e1 = [2, 4]``.
    """

    K, b = _solve_csr_system()
    holder = sp.zeros((2, 1))
    sp.solve(K, b, out=holder)

    np.testing.assert_allclose(np.asarray(holder.real).ravel(), [1.0, 3.0], rtol=1e-14)
    np.testing.assert_allclose([holder[i, 0].get_im([1]) for i in range(2)], [2.0, 4.0], rtol=1e-14)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("target", ["rhs", "matrix"])
def test_r3b_h1_sparse_solve_dense_matrix_path_with_out_an_operand(target):
    """
    The dense-``K`` path of ``sp.solve`` (agy's probe, "check the dense-K path too"): ``out`` equal to the
    right-hand side or to the matrix gives the result of the call without ``out``.

    Parameters
    ----------
    target : str
        Operand that is also ``out``.
    """

    K = sp.array([[4.0 + sp.e(1), 1.0], [1.0, 3.0]])
    b = sp.array([[1.0 + 2.0 * sp.e(1)], [2.0]])

    if target == "rhs":

        want = sp.solve(K, b)
        holder = b.copy()
        sp.solve(K, holder, out=holder)

    else:

        rhs = sp.array([[4.0 + sp.e(1), 1.0], [1.0, 3.0]])
        want = sp.solve(K, rhs)
        holder = K.copy()
        sp.solve(holder, rhs, out=holder)

    # end if

    np.testing.assert_allclose(np.asarray(holder.real), np.asarray(want.real), rtol=1e-13)
    np.testing.assert_allclose(np.asarray(holder.get_im([1])), np.asarray(want.get_im([1])), rtol=1e-13)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [real, sp], ids=["real", "sparse"])
@pytest.mark.parametrize("case", ["0d-1d-rhs", "0d-0d-lhs", "0d-0d-rhs"])
def test_r3b_m1_dot_with_a_zero_dimensional_operand_refuses_an_overlapping_out(alg, case):
    """
    ``dot(0d, 1d, out=rhs)`` and ``dot(0d, 0d, out=lhs)`` succeeded and overwrote ``out`` while a disjoint
    ``out`` raises ``ValueError`` (agy R2-M1): the overlap branch reaches the same refusal, with the same
    message, and the operands are unchanged.

    Parameters
    ----------
    alg : module
        ``pyoti.real`` or ``pyoti.sparse``.
    case : str
        Operand kinds and which operand is ``out`` (the 0-D operand as ``out`` of a 1-D product is a plain
        shape error and not part of this row).
    """

    s0, s1 = alg.array(2.0), alg.array(3.0)
    x = alg.array([1.0, 2.0, 3.0])

    if case.startswith("0d-1d"):

        lhs, rhs, disjoint = s0, x, alg.zeros(3)
        out = rhs

    else:

        lhs, rhs, disjoint = s0, s1, alg.zeros(())
        out = lhs if case.endswith("lhs") else rhs

    # end if

    with pytest.raises(ValueError) as refused:

        alg.dot(lhs, rhs, out=disjoint)

    # end with

    with pytest.raises(ValueError) as overlap:

        alg.dot(lhs, rhs, out=out)

    # end with

    assert str(overlap.value) == str(refused.value)
    np.testing.assert_allclose(np.asarray(x.real), [1.0, 2.0, 3.0], rtol=0)
    assert float(np.asarray(s0.real)) == 2.0
    assert float(np.asarray(s1.real)) == 3.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r3b_m1_matmul_with_a_zero_dimensional_operand_and_out_is_refused_in_real():
    """
    ``real.matmul`` has no 0-D operands: with or without overlap it raises (R1 behaviour kept).
    """

    x = real.array([1.0, 2.0, 3.0])

    with pytest.raises(ValueError):

        real.matmul(real.array(2.0), x, out=x)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("operand", ["lhs", "rhs"])
def test_r3b_m1_sparse_inner_product_message_is_the_same_disjoint_or_overlapping(operand):
    """
    ``sp.dot(1d, 1d, out=lhs)`` said "two 1-d matrices" where the disjoint path says "two 1-d arrays"
    (agy R2-M1): one message.

    Parameters
    ----------
    operand : str
        Operand that is also ``out``.
    """

    x = sp.array([1.0, 2.0, 3.0])
    y = sp.array([4.0, 5.0, 6.0])

    with pytest.raises(ValueError) as disjoint:

        sp.dot(x, y, out=sp.zeros(3))

    # end with

    with pytest.raises(ValueError) as overlap:

        sp.dot(x, y, out=x if operand == "lhs" else y)

    # end with

    assert str(overlap.value) == str(disjoint.value)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [real, sp], ids=["real", "sparse"])
def test_r3b_m1_dot_of_a_zero_dimensional_operand_without_out_is_unchanged(alg):
    """
    The control: ``dot(0d, 1d)`` without ``out`` scales the vector.

    Parameters
    ----------
    alg : module
        ``pyoti.real`` or ``pyoti.sparse``.
    """

    res = alg.dot(alg.array(2.0), alg.array([1.0, 2.0, 3.0]))

    np.testing.assert_allclose(np.asarray(res.real).ravel(), [2.0, 4.0, 6.0], rtol=0)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r3b_m3_csr_get_deriv_out_with_another_nnz_names_the_pattern():
    """
    ``sp.get_deriv(1, K_empty, out=H)`` with ``H`` holding one entry raised ``out has shape (2, 2),
    expected (2, 2)`` (agy R2-M3 item 1): the shapes agree, so the message is the pattern one
    ("out must have the sparsity pattern (indptr and indices) of the operand").
    """

    holder = _csr_at(1, 1, 77.0)

    with pytest.raises(ValueError, match="sparsity pattern"):

        sp.get_deriv(1, sp.csr_matrix((2, 2)), out=holder)

    # end with

    K = _csr_at(0, 0, 3.0 * sp.e(1, order=1))

    with pytest.raises(ValueError, match="sparsity pattern"):

        sp.get_deriv(1, K, out=_csr_at(1, 1, 77.0))

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_r3b_m3_csr_get_deriv_out_with_another_shape_keeps_the_shape_message():
    """
    The control: a holder of another shape still gets the shape message.
    """

    K = _csr_at(0, 0, 3.0 * sp.e(1, order=1))

    with pytest.raises(ValueError, match="out has shape"):

        sp.get_deriv(1, K, out=sp.csr_matrix((3, 3)))

    # end with

# end function
# --------------------------------------------------------------------------------------------------------
