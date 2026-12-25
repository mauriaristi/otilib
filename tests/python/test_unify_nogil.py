"""
Independent Python oracle tests for Phase U GIL release and thread safety (dense and semi-sparse).

Written from ``PLAN-ndarray.md`` ("Phase U", "Python interoperability"), ``PLAN-ndarray-contracts.md``
(sections 1.7, 5), and ``build-orch/briefs/U-oracle-py.md``:

* While one thread runs a long C call (large ``matmul``, ``inv``, or elementwise function on a
  large array), a second Python thread makes measurable progress (counter advances past a clear
  minimum).
* Results computed concurrently from several threads match the single-threaded results.
* Many threads repeatedly creating, operating on, and dropping small arrays do not crash (safe
  under ASan builds).

Every test is sized to finish well under 5 seconds.
"""

from concurrent.futures import ThreadPoolExecutor
import threading
import time

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.semisparse as ss

MODS = {"dense": dn, "semisparse": ss}
ALGS = ("dense", "semisparse")

_MIN_IN_WINDOW_SAMPLES = 5
_SAMPLE_STRIDE = 256


# ********************************************************************************************************
# Helpers
# ********************************************************************************************************


# ********************************************************************************************************
def _make_array(mod, data, bases=(1, 2, 3), order=2):
    """
    Build an SoA array populated across ``bases`` up to ``order``.

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    data : numpy.ndarray
        Real entries.
    bases : tuple of int, optional
        Basis labels to populate.
    order : int, optional
        Truncation order.

    Returns
    -------
    omat or oarrss
        Constructed array.
    """

    out = mod.array(data, order=order)

    for idx, b in enumerate(bases):

        out = out + (0.03 * (idx + 1)) * mod.e(b, order=order)

    # end for

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _measure_companion_progress(fn, timeout_s=4.5):
    """
    Run a single C call ``fn()`` in a worker thread while a companion thread samples progress.

    A barrier synchronizes both threads before the call, and the companion records
    ``time.perf_counter()`` every ``_SAMPLE_STRIDE`` loop iterations. Only samples falling strictly
    inside the 50%-90% window ``(t_start + 0.50 * elapsed, t_end - 0.10 * elapsed)`` count, so a
    single pre-call GIL switch (up to ``sys.getswitchinterval()`` = 5 ms) and any post-return
    switch before ``done.set()`` are both excluded.

    Parameters
    ----------
    fn : callable
        Zero-argument callable invoking one long C operation.
    timeout_s : float, optional
        Maximum seconds to wait for the worker thread.

    Returns
    -------
    tuple
        ``(in_window_samples, elapsed_s, result)``.
    """

    barrier = threading.Barrier(2)
    done = threading.Event()
    box = {"result": None, "error": None, "t_start": 0.0, "t_end": 0.0, "elapsed": 0.0}
    sample_times = []

    def _worker():
        """
        Execute ``fn()`` once after barrier synchronization.
        """

        barrier.wait()
        t0 = time.perf_counter()
        box["t_start"] = t0

        try:

            box["result"] = fn()

        except BaseException as ex:  # noqa: BLE001 - re-raised on main thread

            box["error"] = ex

        finally:

            t1 = time.perf_counter()
            box["t_end"] = t1
            box["elapsed"] = t1 - t0
            done.set()

        # end try

    # end function

    worker = threading.Thread(target=_worker, daemon=True)
    worker.start()

    ticks = 0
    barrier.wait()

    while not done.is_set():

        ticks += 1

        if (ticks & (_SAMPLE_STRIDE - 1)) == 0:

            sample_times.append(time.perf_counter())

        # end if

    # end while

    worker.join(timeout=timeout_s)
    assert not worker.is_alive(), f"worker thread did not finish within {timeout_s}s"

    if box["error"] is not None:

        raise box["error"]

    # end if

    assert box["elapsed"] >= 0.025, (
        f"call finished too quickly ({box['elapsed']:.4f}s) to distinguish GIL release"
    )

    elapsed = box["elapsed"]
    lo = box["t_start"] + 0.50 * elapsed
    hi = box["t_end"] - 0.10 * elapsed
    in_window = [t for t in sample_times if lo < t < hi]

    return len(in_window), elapsed, box["result"]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_same_real_and_first(got, ref, rtol=1e-11, atol=1e-11):
    """
    Check that two OTI results agree on real part and order-1 basis block.

    Parameters
    ----------
    got : object
        Computed result.
    ref : object
        Single-thread reference.
    rtol : float, optional
        Relative tolerance.
    atol : float, optional
        Absolute tolerance.
    """

    np.testing.assert_allclose(np.asarray(got.real, dtype=float),
                               np.asarray(ref.real, dtype=float), rtol=rtol, atol=atol)
    np.testing.assert_allclose(np.asarray(got.get_im(1), dtype=float),
                               np.asarray(ref.get_im(1), dtype=float), rtol=rtol, atol=atol)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# GIL release progress checks
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_gil_released_during_large_matmul(alg):
    """
    While one thread runs a large ``matmul``, a second Python thread records at least
    ``_MIN_IN_WINDOW_SAMPLES`` progress samples strictly inside the call window.

    Parameters
    ----------
    alg : str
        Algebra name (``dense`` or ``semisparse``).
    """

    mod = MODS[alg]
    rng = np.random.default_rng(101)
    n = 1200
    a = _make_array(mod, rng.standard_normal((n, n)), bases=(1, 2, 3), order=2)
    b = _make_array(mod, rng.standard_normal((n, n)), bases=(1, 2, 3), order=2)

    samples, elapsed, res = _measure_companion_progress(lambda: mod.matmul(a, b))

    assert res.shape == (n, n)
    assert elapsed < 4.5
    assert samples >= _MIN_IN_WINDOW_SAMPLES, (
        f"{alg}.matmul took {elapsed:.3f}s with only {samples} in-window companion samples"
    )

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_gil_released_during_large_inv(alg):
    """
    While one thread runs a large ``inv``, a second Python thread records at least
    ``_MIN_IN_WINDOW_SAMPLES`` progress samples strictly inside the call window.

    Parameters
    ----------
    alg : str
        Algebra name (``dense`` or ``semisparse``).
    """

    mod = MODS[alg]
    rng = np.random.default_rng(202)
    n = 1050
    raw = rng.standard_normal((n, n)) + n * np.eye(n)
    a = _make_array(mod, raw, bases=(1, 2, 3), order=2)

    samples, elapsed, res = _measure_companion_progress(lambda: mod.inv(a))

    assert res.shape == (n, n)
    assert elapsed < 4.5
    assert samples >= _MIN_IN_WINDOW_SAMPLES, (
        f"{alg}.inv took {elapsed:.3f}s with only {samples} in-window companion samples"
    )

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_gil_released_during_large_elementwise(alg):
    """
    While one thread evaluates an elementwise math function on a large array, a second Python
    thread records at least ``_MIN_IN_WINDOW_SAMPLES`` progress samples strictly inside the call
    window.

    Parameters
    ----------
    alg : str
        Algebra name (``dense`` or ``semisparse``).
    """

    mod = MODS[alg]
    rng = np.random.default_rng(303)
    raw = rng.uniform(0.1, 1.2, size=(1400, 1400))
    a = _make_array(mod, raw, bases=(1, 2, 3), order=2)

    samples, elapsed, res = _measure_companion_progress(lambda: mod.sin(a))

    assert res.shape == (1400, 1400)
    assert elapsed < 4.5
    assert samples >= _MIN_IN_WINDOW_SAMPLES, (
        f"{alg}.sin took {elapsed:.3f}s with only {samples} in-window companion samples"
    )

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Multi-threaded result equality
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_multithreaded_results_equal_single_thread(alg):
    """
    Concurrent calls across four threads (reading shared immutable inputs) produce results equal
    to the single-threaded baseline.

    Parameters
    ----------
    alg : str
        Algebra name (``dense`` or ``semisparse``).
    """

    mod = MODS[alg]
    rng = np.random.default_rng(404)
    a = _make_array(mod, rng.standard_normal((16, 16)) + 8.0 * np.eye(16), bases=(1, 2), order=2)
    b = _make_array(mod, rng.standard_normal((16, 16)) + 2.0, bases=(1, 2), order=2)
    c = _make_array(mod, rng.uniform(0.2, 1.2, size=(64, 64)), bases=(1, 2), order=2)

    ref_mm = mod.matmul(a, b)
    ref_inv = mod.inv(a)
    ref_det = mod.det(a)
    ref_sin = mod.sin(c)
    ref_solve = mod.solve(a, b)

    def _job(_idx):
        """
        Run a bundle of operations on the shared inputs.

        Parameters
        ----------
        _idx : int
            Worker index.

        Returns
        -------
        tuple
            Operation results.
        """

        return (
            mod.matmul(a, b),
            mod.inv(a),
            mod.det(a),
            mod.sin(c),
            mod.solve(a, b),
        )

    # end function

    with ThreadPoolExecutor(max_workers=4) as pool:

        outputs = list(pool.map(_job, range(8)))

    # end with

    for mm, inv_a, det_a, sin_c, sol in outputs:

        _assert_same_real_and_first(mm, ref_mm)
        _assert_same_real_and_first(inv_a, ref_inv)
        _assert_same_real_and_first(det_a, ref_det)
        np.testing.assert_array_equal(np.asarray(sin_c.real, dtype=float),
                                      np.asarray(ref_sin.real, dtype=float))
        np.testing.assert_array_equal(np.asarray(sin_c.get_im(1), dtype=float),
                                      np.asarray(ref_sin.get_im(1), dtype=float))
        _assert_same_real_and_first(sol, ref_solve)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Small-array stress across many threads (ASan safety)
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_many_threads_small_arrays_do_not_crash(alg):
    """
    Eight threads repeatedly allocating, combining, slicing, inverting, and releasing small arrays
    finish cleanly with the expected numerical results and no crash or data race.

    Parameters
    ----------
    alg : str
        Algebra name (``dense`` or ``semisparse``).
    """

    mod = MODS[alg]
    base_mat = np.array([[4.0, 1.0, 0.0], [1.0, 3.0, 1.0], [0.0, 1.0, 2.0]])
    ref = mod.inv(_make_array(mod, base_mat, bases=(1, 2), order=2))

    def _stress(tid):
        """
        Execute small-array churn on one thread.

        Parameters
        ----------
        tid : int
            Thread identifier.

        Returns
        -------
        object
            Final inverse result for sanity checking.
        """

        last = None

        for step in range(120):

            x = _make_array(mod, base_mat, bases=(1, 2), order=2)
            y = mod.sin(x * 0.1 + float((tid + step) % 5) * 0.01)
            z = mod.matmul(x, x)
            _ = y[0]
            _ = z.real
            last = mod.inv(x)

        # end for

        return last

    # end function

    with ThreadPoolExecutor(max_workers=8) as pool:

        results = list(pool.map(_stress, range(8)))

    # end with

    for res in results:

        _assert_same_real_and_first(res, ref)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------
