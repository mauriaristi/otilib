"""
Comparison of a ``matmul`` computed in parallel with the same ``matmul`` on the serial path.

Both paths add the same products in the same order, but the last digits belong to the ``dgemm`` of the BLAS.
On Apple silicon it rounds an entry alike however the product is split, so the results must have the same
bits there. On x86 it does not (OpenBLAS and MKL), and the results must agree to a few units of rounding.
``tests/c/test_matmul_same.h`` does the same for the C tests.
"""

import platform
import sys

import numpy as np

SAME_BITS = sys.platform == "darwin" and platform.machine() == "arm64"


# ********************************************************************************************************
def assert_matmul_same(actual, ref, ninner):
    """
    Assert that two results of one matrix product are the same, up to the rounding of the BLAS.

    Parameters
    ----------
    actual : array_like
        One block of the result under test.
    ref : array_like
        The same block from the serial path.
    ninner : int
        Inner dimension of the product.
    """

    if SAME_BITS:
        np.testing.assert_array_equal(actual, ref)
        return

    ref = np.asarray(ref)
    atol = 4.0 * np.finfo(float).eps * ninner * np.abs(ref).max(initial=0.0)
    assert np.isfinite(ref).all()
    np.testing.assert_allclose(actual, ref, rtol=0.0, atol=atol)
# --------------------------------------------------------------------------------------------------------
