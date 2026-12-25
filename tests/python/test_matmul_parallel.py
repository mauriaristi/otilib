"""
Check that one 2-D ``matmul`` of ``pyoti.full.dense`` and ``pyoti.full.semisparse`` gives the result of the
serial path. Ranges of its result columns may run in parallel; a stack of one matrix always runs serially.
"""

import numpy as np
import pytest

import pyoti.full.dense as fd
import pyoti.full.semisparse as fs

from ._matmul_same import assert_matmul_same

MODULES = {"full.dense": fd, "full.semisparse": fs}


# ********************************************************************************************************
def _rand(mod, rng, shape, bases):
    """
    Build a random array whose derivatives up to order 2 are all nonzero.

    Parameters
    ----------
    mod : module
        Algebra module.
    rng : numpy.random.Generator
        Random numbers.
    shape : tuple of int
        Matrix shape.
    bases : iterable of int
        Bases of the array.

    Returns
    -------
    omat or oarrss
        The array.
    """

    a = mod.array(rng.standard_normal(shape))

    for u in bases:
        a = a + rng.standard_normal(shape) * mod.e(u, order=2)

    return a * a
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("name", list(MODULES))
@pytest.mark.parametrize("shape", [(16, 16, 16), (48, 48, 48), (100, 100, 100), (150, 150, 150), (40, 90, 120)])
def test_matmul_same_as_serial(name, shape):
    """
    Compare ``a @ b`` and ``matmul(a, b, out=...)`` with a stack of one matrix.

    Parameters
    ----------
    name : str
        Algebra under test.
    shape : tuple of int
        Rows, inner dimension and columns.
    """

    mod = MODULES[name]
    rng = np.random.default_rng(5)
    m, k, n = shape
    a, b = _rand(mod, rng, (m, k), range(1, 5)), _rand(mod, rng, (k, n), range(2, 5))
    ref = (a.reshape(1, m, k) @ b)[0]
    out = a @ b
    mod.matmul(a, b, out=out)

    for r in (a @ b, out):

        assert_matmul_same(r.real, ref.real, k)

        for i in range(1, 5):
            assert_matmul_same(r.get_im([i]).real, ref.get_im([i]).real, k)

            for j in range(i, 5):
                assert_matmul_same(r.get_im([i, j]).real, ref.get_im([i, j]).real, k)
# --------------------------------------------------------------------------------------------------------
