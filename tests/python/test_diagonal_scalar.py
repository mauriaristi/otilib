"""Tests for pyoti.diagonal scalar type (dssotinum)."""

import math
import numpy as np
import pytest

import pyoti.diagonal as dg_pkg
import pyoti.diagonal.semisparse as dg
import pyoti.full.semisparse as ss


def test_diagonal_reexports_semisparse():
    assert dg_pkg.semisparse is dg
    assert hasattr(dg_pkg, "dense")
    assert not hasattr(dg_pkg, "dssotinum")


def test_e_pure_and_mixed_rejected():
    e1 = dg.e(1, order=3)
    assert e1.order == 3
    assert e1.active_bases == (1,)
    assert e1.get_im(1) == 1.0
    assert e1.get_deriv(1) == 1.0

    e22 = dg.e([[2, 2]], order=3)
    assert e22.order == 3
    assert e22.active_bases == (2,)
    assert e22.get_im([[2, 2]]) == 1.0
    assert e22.get_deriv([[2, 2]]) == pytest.approx(2.0)

    e0 = dg.e([], order=2)
    assert e0.real == 1.0
    assert e0.order == 2

    with pytest.raises(ValueError, match="mixed"):
        dg.e([1, 2], order=2)


def test_arithmetic_and_diagonal_truncation():
    e1 = dg.e(1, order=3)
    e2 = dg.e(2, order=3)

    # Cross product is identically zero.
    prod = e1 * e2
    assert prod.real == 0.0
    assert prod.get_im([1, 2]) == 0.0
    assert prod.nnz == 1

    # Pure powers survive up to truncation order.
    x = 2.0 + 3.0 * e1 + 4.0 * e2
    y = -1.5 + 0.5 * e1 - 2.0 * e2
    sx = 2.0 + 3.0 * ss.e(1, order=3) + 4.0 * ss.e(2, order=3)
    sy = -1.5 + 0.5 * ss.e(1, order=3) - 2.0 * ss.e(2, order=3)

    for res_dg, res_ss in [
        (x + y, sx + sy),
        (x - y, sx - sy),
        (x * y, sx * sy),
        (x / y, sx / sy),
        (-x, -sx),
        (abs(-x), abs(-sx)),
        (x + 2.5, sx + 2.5),
        (2.5 - x, 2.5 - sx),
        (3.0 * x, 3.0 * sx),
        (x / 4.0, sx / 4.0),
        (5.0 / x, 5.0 / sx),
        (x ** 2.5, sx ** 2.5),
        (x ** (1.5 + 0.25 * e1), sx ** (1.5 + 0.25 * ss.e(1, order=3))),
    ]:
        assert res_dg.real == pytest.approx(res_ss.real, rel=1e-12, abs=1e-12)
        for b in (1, 2):
            for p in range(1, 4):
                assert res_dg.get_im([[b, p]]) == pytest.approx(
                    res_ss.get_im([[b, p]]), rel=1e-12, abs=1e-12
                )


def test_elementary_functions_and_logb():
    e1 = dg.e(1, order=3)
    e3 = dg.e(3, order=3)
    s1 = ss.e(1, order=3)
    s3 = ss.e(3, order=3)

    # Interior point valid for all 18 elementary functions.
    xd = 1.2 + 0.3 * e1 - 0.2 * e3
    xs = 1.2 + 0.3 * s1 - 0.2 * s3

    # Domain-restricted functions use 0.5.
    yd = 0.5 + 0.1 * e1 + 0.05 * e3
    ys = 0.5 + 0.1 * s1 + 0.05 * s3

    for name in (
        "exp", "log", "log10", "sqrt", "cbrt",
        "sin", "cos", "tan", "sinh", "cosh", "tanh",
        "asinh", "acosh", "atan", "erf",
    ):
        rd = getattr(dg, name)(xd)
        rs = getattr(ss, name)(xs)
        assert rd.real == pytest.approx(rs.real, rel=1e-12, abs=1e-12), name
        for b in (1, 3):
            for p in range(1, 4):
                assert rd.get_im([[b, p]]) == pytest.approx(
                    rs.get_im([[b, p]]), rel=1e-11, abs=1e-11
                ), (name, b, p)

    for name in ("asin", "acos", "atanh"):
        rd = getattr(dg, name)(yd)
        rs = getattr(ss, name)(ys)
        assert rd.real == pytest.approx(rs.real, rel=1e-12, abs=1e-12), name
        for b in (1, 3):
            for p in range(1, 4):
                assert rd.get_im([[b, p]]) == pytest.approx(
                    rs.get_im([[b, p]]), rel=1e-11, abs=1e-11
                ), (name, b, p)

    assert dg.logb(xd, 2.0).real == pytest.approx(math.log(1.2) / math.log(2.0))
    for p in range(1, 4):
        assert dg.logb(xd, 2.0).get_im([[1, p]]) == pytest.approx(
            ss.logb(xs, 2.0).get_im([[1, p]]), rel=1e-11, abs=1e-11
        )


def test_order_ops_and_metadata():
    x = 2.0 + 3.0 * dg.e(1, order=3) + 5.0 * dg.e([[1, 2]], order=3) + 7.0 * dg.e([[1, 3]], order=3)
    x.set_im(11.0, 4)
    assert x.active_bases == (1, 4)
    assert x.get_im(4) == 11.0
    assert x.nnz == 5
    assert 0.0 < x.density < 1.0
    assert x.memory_bytes > 0

    tot_nnz, max_sz, nnz_ord, sz_ord = x.get_nnz_full()
    assert tot_nnz == 5
    assert max_sz == 1 + 2 * 3
    np.testing.assert_array_equal(sz_ord, [2, 2, 2])
    np.testing.assert_array_equal(nnz_ord, [2, 1, 1])

    o2 = x.get_order_im(2)
    assert o2.real == 0.0
    assert o2.get_im(1) == 0.0
    assert o2.get_im([[1, 2]]) == 5.0

    ex = dg.extract_im(1, x)
    assert ex.order == 2
    assert ex.real == 3.0
    assert ex.get_im(1) == 5.0
    assert ex.get_im([[1, 2]]) == 7.0

    exd = dg.extract_deriv(1, x)
    assert exd.real == pytest.approx(3.0)
    assert exd.get_im(1) == pytest.approx(10.0)
    assert exd.get_im([[1, 2]]) == pytest.approx(21.0)

    # Mixed extraction yields zero.
    ex_mix = dg.extract_im([1, 4], x)
    assert ex_mix.real == 0.0 and ex_mix.nnz == 1

    tr = x.truncate([[1, 2]])
    assert tr.get_im(1) == 3.0
    assert tr.get_im([[1, 2]]) == 0.0
    assert tr.get_im([[1, 3]]) == 0.0
    assert tr.get_im(4) == 11.0

    to = x.truncate_order(2)
    assert to.order == 3
    assert to.get_im(1) == 3.0
    assert to.get_im(4) == 11.0
    assert to.get_im([[1, 2]]) == 0.0
    assert to.get_im([[1, 3]]) == 0.0

    y = dg.zero(order=3)
    y.set_im(2.0, 1)
    y.set_im(3.0, 5)
    y.set_im(0.0, 5)
    assert y.active_bases == (1, 5)
    assert y.compact().active_bases == (1,)

    ts = dg.trunc_sub(2, x, 1.0 + dg.e(1, order=3) + 2.0 * dg.e([[1, 3]], order=3))
    assert ts.real == 1.0
    assert ts.get_im(1) == 2.0
    assert ts.get_im([[1, 2]]) == 5.0
    assert ts.get_im([[1, 3]]) == 0.0

    s = str(x)
    assert "e([1])" in s and "e([[1,2]])" in s
