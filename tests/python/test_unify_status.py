"""
Independent Python oracle tests for Phase U semi-sparse status/exception conversion.

Written from ``PLAN-ndarray.md`` ("Phase U: The semi-sparse exit() paths become statuses here"),
``PLAN-ndarray-contracts.md`` (section 4), and ``build-orch/briefs/U-oracle-py.md``:

* Every semi-sparse input that could hit a C ``exit()`` path in ``src/c/semisparse/`` raises a
  Python exception instead of terminating the interpreter.
* Every case runs in a fresh child process with a strict 15-second timeout; a child that hangs is
  explicitly killed and reported as a failure so pytest never hangs or terminates early.
"""

import os
import subprocess
import sys
import textwrap

import pytest

_TIMEOUT_S = 15


# ********************************************************************************************************
# Subprocess harness
# ********************************************************************************************************


# ********************************************************************************************************
def _run_in_subprocess(body, timeout_s=_TIMEOUT_S):
    """
    Execute ``body`` inside a fresh Python interpreter wrapped in ``try / except Exception``.

    A remaining C ``exit()`` leaves the child with a non-zero exit code and no ``RAISED`` verdict;
    a hang is killed on timeout and reported with exit code ``-999``.

    Parameters
    ----------
    body : str
        Python source snippet (``np``, ``ss``, and ``sp`` are pre-imported).
    timeout_s : int, optional
        Hard timeout in seconds before killing the child process.

    Returns
    -------
    subprocess.CompletedProcess
        Completed (or killed) process descriptor.
    """

    head = (
        "import numpy as np\n"
        "import pyoti.semisparse as ss\n"
        "import pyoti.sparse as sp\n"
        "try:\n"
    )
    tail = (
        "    print('RETURNED', flush=True)\n"
        "except Exception as ex:\n"
        "    print('RAISED', type(ex).__name__, str(ex).replace(chr(10), ' '), flush=True)\n"
    )
    code = head + textwrap.indent(textwrap.dedent(body), "    ") + "\n" + tail
    env = dict(os.environ, PYTHONPATH=os.pathsep.join(p for p in sys.path if p))

    proc = subprocess.Popen(
        [sys.executable, "-c", code],
        stdout=subprocess.PIPE,
        stderr=subprocess.PIPE,
        text=True,
        env=env,
    )

    try:

        stdout, stderr = proc.communicate(timeout=timeout_s)
        return subprocess.CompletedProcess(proc.args, proc.returncode, stdout, stderr)

    except subprocess.TimeoutExpired:

        proc.kill()
        stdout, stderr = proc.communicate()
        return subprocess.CompletedProcess(proc.args, -999, stdout or "",
                                           f"timeout after {timeout_s}s\n{stderr or ''}")

    # end try

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_raised(done, expected=None):
    """
    Assert that the subprocess exited cleanly with code 0 and printed a ``RAISED`` verdict.

    Parameters
    ----------
    done : subprocess.CompletedProcess
        Result of ``_run_in_subprocess``.
    expected : tuple of str, optional
        Allowed exception class names.
    """

    assert done.returncode == 0, (
        f"child terminated abnormally (code={done.returncode}, likely C exit() or hang); "
        f"stdout={done.stdout[-300:]!r}, stderr={done.stderr[-300:]!r}"
    )
    lines = [line for line in done.stdout.splitlines() if line.startswith(("RETURNED", "RAISED"))]
    assert lines, f"child printed no verdict: {done.stdout[-300:]!r}"
    parts = lines[-1].split(None, 2)
    what = parts[0]
    exc_name = parts[1] if len(parts) > 1 else ""

    assert what == "RAISED", f"expected an exception, got {lines[-1]!r}"

    if expected is not None:

        assert exc_name in expected, f"expected one of {expected}, got {exc_name} ({lines[-1]!r})"

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Shape mismatch paths (src/c/semisparse/soa/algebra.c and array/array.c)
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize(
    "expr",
    (
        "ss.sum(ss.zeros((2, 3)), ss.zeros((3, 2)))",
        "ss.sub(ss.zeros((2, 3)), ss.zeros((2, 4)))",
        "ss.mul(ss.zeros((2, 3)), ss.zeros((4, 3)))",
        "ss.div(ss.zeros((2, 3)), ss.ones((3, 2)))",
        "ss.matmul(ss.zeros((2, 3)), ss.zeros((4, 2)))",
        "ss.dot(ss.zeros((2, 3)), ss.zeros((4, 2)))",
    ),
)
def test_soa_shape_mismatch_raises(expr):
    """
    SoA semi-sparse shape mismatches raise a Python exception instead of calling ``exit()``.

    Parameters
    ----------
    expr : str
        Python expression to evaluate in a subprocess.
    """

    done = _run_in_subprocess(expr)
    _assert_raised(done, ("ValueError",))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize(
    "op",
    ("sum", "sub", "mul", "div", "matmul"),
)
def test_aos_shape_mismatch_raises(op):
    """
    AoS (``arrss``) semi-sparse shape mismatches raise a Python exception instead of calling
    ``exit()`` in ``array.c``.

    Parameters
    ----------
    op : str
        Operation name.
    """

    if op == "matmul":

        body = """
        a = ss.arrss.zeros((2, 3), order=1)
        b = ss.arrss.zeros((4, 2), order=1)
        ss.matmul(a, b)
        """

    else:

        body = f"""
        a = ss.arrss.zeros((2, 3), order=1)
        b = ss.arrss.zeros((3, 2), order=1)
        ss.{op}(a, b)
        """

    # end if

    done = _run_in_subprocess(body)
    _assert_raised(done, ("ValueError",))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Order / basis / direction overflows (scalar/memory.c and scalar/base.c)
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize(
    "body",
    (
        "ss.zeros((2, 2), bases=list(range(1, 5000)), order=10)",
        "ss.zeros(1, bases=list(range(1, 200)), order=20)",
        "ss.zeros((2, 2), bases=list(range(1, 200)), order=150)",
        "ss.e(1, order=151)",
        "ss.e(1, order=-1)",
        "ss.zeros((2, 2), order=151)",
    ),
)
def test_overflow_and_bad_order_raise(body):
    """
    Combinatorial ``ndir_t`` overflows, huge basis/order requests, and out-of-range orders raise a
    Python exception instead of calling ``exit()`` in ``ssoti_nimag_checked`` or
    ``ssoti_out_of_memory``.

    Parameters
    ----------
    body : str
        Python snippet to evaluate in a subprocess.
    """

    done = _run_in_subprocess(body)
    _assert_raised(done, ("MemoryError", "ValueError", "OverflowError", "IndexError"))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize(
    "body",
    (
        "ss.rawdir(10**18, 2)",
        "ss.e(ss.rawdir(10**18, 2))",
        "ss.e(65536, order=1)",
        "ss.e([1, 65536], order=1)",
    ),
)
def test_direction_label_overflow_raises(body):
    """
    Direction indices or base labels exceeding the 16-bit label limit raise a Python exception
    instead of calling ``exit()`` in ``ssoti_e``.

    Parameters
    ----------
    body : str
        Python snippet to evaluate in a subprocess.
    """

    done = _run_in_subprocess(body)
    _assert_raised(done, ("ValueError", "OverflowError", "IndexError"))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_to_sparse_high_label_overflow_raises():
    """
    Converting a high-label semi-sparse number whose global index overflows ``sotinum_t`` raises a
    Python exception instead of calling ``exit()`` in ``ssoti_to_soti``.
    """

    body = """
    x = ss.e([65530, 65531, 65532, 65533, 65534, 65535])
    x.to_sparse()
    """
    done = _run_in_subprocess(body)
    _assert_raised(done, ("OverflowError", "MemoryError", "ValueError", "IndexError"))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Gauss-point error paths (src/c/semisparse/gauss/gauss.c: fe_fail)
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize(
    "body",
    (
        "ss.zeros((2, 2), nip=2) + ss.zeros((2, 2), nip=3)",
        "ss.zeros((2, 2), nip=2) @ ss.zeros((3, 2), nip=2)",
        "ss.zeros((2, 2), nip=2) + ss.zeros((3, 3), nip=2)",
        "ss.zeros((2, 2), nip=3).get_ip(3)",
        "ss.zeros((2, 2), nip=3).get_ip(10)",
        "ss.zeros((2, 2), nip=3).set_ip(3, ss.zeros((2, 2)))",
        "ss.zeros((2, 2), nip=3).set_ip(0, ss.zeros((3, 3)))",
        "ss.zeros((2, 2), nip=3)[5, 0]",
        "ss.zeros((2, 2), nip=3)[0, 5]",
        "ss.zeros((2, 2), nip=3)[0, 0, 0]",
        "ss.zero(nip=2)[2]",
        "ss.zero(nip=2)[10]",
    ),
)
def test_gauss_invalid_operations_raise(body):
    """
    Invalid semi-sparse Gauss-point operations (mismatched ``nip``, mismatched shapes, out-of-range
    points or indices) raise a Python exception instead of calling ``fe_fail`` / ``exit()``.

    Parameters
    ----------
    body : str
        Python snippet to evaluate in a subprocess.
    """

    done = _run_in_subprocess(body)
    _assert_raised(done, ("ValueError", "IndexError"))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Invalid reserve and I/O paths
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize(
    "body",
    (
        "a = ss.zeros((2, 2)); a.reserve(order=151)",
        "a = ss.zeros((2, 2)); a.reserve(order=-1)",
        "a = ss.zeros((2, 2)); a.reserve(bases=[65536])",
        "a = ss.zeros((2, 2)); v = a.get_block(0); a.reserve(bases=[1, 2], order=2)",
        "a = ss.zeros((2, 2)); v = a.real; a.reserve(bases=[1, 2], order=2)",
    ),
)
def test_reserve_invalid_or_pinned_raises(body):
    """
    Invalid ``reserve()`` arguments and layout growth while exports live raise a Python exception
    instead of terminating the process.

    Parameters
    ----------
    body : str
        Python snippet to evaluate in a subprocess.
    """

    done = _run_in_subprocess(body)
    _assert_raised(done, ("ValueError", "BufferError", "IndexError", "MemoryError"))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_read_missing_file_raises():
    """
    Reading a missing path raises a Python exception instead of exiting.
    """

    done = _run_in_subprocess("ss.read('/nonexistent_otilib_phase_u_missing.ots')")
    _assert_raised(done, ("FileNotFoundError", "OSError", "ValueError"))

# end function
# --------------------------------------------------------------------------------------------------------
