"""
Check array operations with a real number on either side, for the SoA and AoS arrays of the dense and
semi-sparse modules of ``pyoti.full`` and ``pyoti.diagonal``.

Every real number type must give the bits of the same operation with a Python float: builtin types are
recognized first, the others through ``numbers.Real``. Other operand types must keep their own path.
"""

import operator
from fractions import Fraction

import numpy as np
import pytest

import pyoti.diagonal.dense as dd
import pyoti.diagonal.semisparse as dg
import pyoti.full.dense as fd
import pyoti.full.semisparse as fs


class MyFloat(float):
    """Subclass of a builtin real type."""


MODULES = {"full.dense": fd, "full.semisparse": fs, "diagonal.dense": dd, "diagonal.semisparse": dg}
MAKERS = [float, int, bool, MyFloat, np.float64, np.float32, np.int64, Fraction]
DIRECTIONS = [[1], [1, 1]]
REAL = np.array([[1.5, -2.0], [0.25, 4.0]])


# ********************************************************************************************************
def _array(mod, layout):
    """
    Build a 2x2 array of order 2 with known derivatives along the first base.

    Parameters
    ----------
    mod : module
        Algebra module.
    layout : str
        "soa" or "aos".

    Returns
    -------
    object
        Array ``x * x`` with ``x = REAL + 0.5 e1``.
    """

    x = mod.array(REAL) + 0.5 * mod.e(1, order=2)
    a = x * x
    return a if layout == "soa" else a.to_aos()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _parts(a):
    """
    Return the real part and the tested derivatives of an array as copies.

    Parameters
    ----------
    a : object
        SoA or AoS array.

    Returns
    -------
    list of numpy.ndarray
        Real part followed by one array per entry of ``DIRECTIONS``.
    """

    a = a.to_soa() if hasattr(a, "to_soa") else a
    return [np.array(a.real)] + [np.array(a.get_im(d).real) for d in DIRECTIONS]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assert_same_bits(a, b):
    """
    Assert that two arrays have the same type and bit-identical coefficients.

    Parameters
    ----------
    a, b : object
        Arrays to compare.
    """

    assert type(a) is type(b)

    for u, v in zip(_parts(a), _parts(b)):

        assert u.shape == v.shape and u.tobytes() == v.tobytes()

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", ["soa", "aos"])
@pytest.mark.parametrize("name", MODULES)
def test_float_values(name, layout):
    """
    Operations with a Python float give the expected real part and derivatives.
    """

    a = _array(MODULES[name], layout)
    re, d1, d2 = _parts(a)
    np.testing.assert_array_equal(re, REAL * REAL)
    np.testing.assert_array_equal(d1, REAL)
    np.testing.assert_array_equal(d2, 0.25)

    # result, real part, factor of the derivatives.
    cases = [(a + 3.0, re + 3.0, 1.0), (3.0 + a, re + 3.0, 1.0), (a - 3.0, re - 3.0, 1.0),
             (3.0 - a, 3.0 - re, -1.0), (a * 3.0, re * 3.0, 3.0), (3.0 * a, re * 3.0, 3.0),
             (a / 3.0, re / 3.0, 1.0 / 3.0)]

    for r, real, slope in cases:

        assert type(r) is type(a)
        got = _parts(r)
        np.testing.assert_allclose(got[0], real, rtol=1e-15)
        np.testing.assert_allclose(got[1], slope * d1, rtol=1e-15)
        np.testing.assert_allclose(got[2], slope * d2, rtol=1e-15)

    # end for

    # (3 / a) * a recovers 3 with zero derivatives.
    back = _parts((3.0 / a) * a)
    np.testing.assert_allclose(back[0], 3.0, rtol=1e-14)
    np.testing.assert_allclose(back[1], 0.0, atol=1e-12)
    np.testing.assert_allclose(back[2], 0.0, atol=1e-11)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("make", MAKERS, ids=lambda t: t.__module__ + "." + t.__name__)
@pytest.mark.parametrize("layout", ["soa", "aos"])
@pytest.mark.parametrize("name", MODULES)
def test_real_types_match_float(name, layout, make):
    """
    Every real number type gives the bits of the same operation with a Python float.
    """

    a = _array(MODULES[name], layout)
    val = make(3)

    for op in (operator.add, operator.sub, operator.mul, operator.truediv):

        _assert_same_bits(op(a, val), op(a, float(val)))
        _assert_same_bits(op(val, a), op(float(val), a))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("make", [float, int, Fraction], ids=lambda t: t.__name__)
@pytest.mark.parametrize("name", MODULES)
def test_out_and_in_place(name, make):
    """
    ``out=``, in place or not, gives the bits of the operator.
    """

    mod, val = MODULES[name], make(3)

    for fname, op in (("sum", operator.add), ("sub", operator.sub), ("mul", operator.mul),
                      ("div", operator.truediv)):

        a = _array(mod, "soa")
        ref, out = op(a, val), a.copy()
        getattr(mod, fname)(a, val, out=out)
        _assert_same_bits(out, ref)
        getattr(mod, fname)(a, val, out=a)
        _assert_same_bits(a, ref)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", ["soa", "aos"])
@pytest.mark.parametrize("name", MODULES)
def test_real_ndarray_operand(name, layout):
    """
    A real NumPy array is applied element by element, not as one number.
    """

    a = _array(MODULES[name], layout)
    w = np.array([[1.0, 2.0], [4.0, 0.5]])

    for got, part in zip(_parts(a * w), _parts(a)):

        np.testing.assert_array_equal(got, part * w)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("bad", ["2", None, 1.0 + 2.0j, [1]], ids=repr)
@pytest.mark.parametrize("layout", ["soa", "aos"])
@pytest.mark.parametrize("name", MODULES)
def test_rejected_types(name, layout, bad):
    """
    Operands that are not real numbers raise TypeError on both sides.
    """

    a = _array(MODULES[name], layout)

    with pytest.raises(TypeError):

        a * bad

    # end with

    with pytest.raises(TypeError):

        bad * a

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("layout", ["soa", "aos"])
@pytest.mark.parametrize("name", MODULES)
def test_integer_too_large(name, layout):
    """
    An integer beyond the range of a double raises OverflowError.
    """

    with pytest.raises(OverflowError):

        _array(MODULES[name], layout) * 10**400

    # end with

# end function
# --------------------------------------------------------------------------------------------------------
