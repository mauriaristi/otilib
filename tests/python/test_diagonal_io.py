"""Tests for binary I/O (save/read) of pyoti.diagonal scalars and arrays."""

import numpy as np
import pytest

import pyoti.diagonal.semisparse as dg


def test_scalar_save_read_roundtrip(tmp_path):
    x = 3.25 - 1.5 * dg.e(2, order=3) + 4.0 * dg.e([[7, 2]], order=3) - 0.5 * dg.e([[2, 3]], order=3)
    path = tmp_path / "scalar_μ.dgoti"
    dg.save(x, str(path))
    y = dg.read(str(path))

    assert isinstance(y, dg.dssotinum)
    assert y.order == x.order
    assert y.active_bases == x.active_bases
    assert y.real == pytest.approx(x.real, rel=0, abs=0)
    for b in (2, 7):
        for p in (1, 2, 3):
            assert y.get_im([[b, p]]) == x.get_im([[b, p]])


@pytest.mark.parametrize("shape,layout", [
    ((), "F"),
    ((5,), "F"),
    ((3, 4), "F"),
    ((3, 4), "C"),
    ((2, 3, 2), "C"),
])
def test_soa_save_read_roundtrip(tmp_path, shape, layout):
    rng = np.random.default_rng(7 + len(shape))
    a = dg.zeros(shape, bases=(1, 4), order=2, layout=layout)
    a.set(
        rng.normal(size=shape)
        + rng.normal(size=shape) * dg.e(1, order=2)
        + rng.normal(size=shape) * dg.e([[4, 2]], order=2)
    )
    path = tmp_path / f"soa_{len(shape)}_{layout}.dgoti"
    dg.save(a, str(path))
    b = dg.read(str(path))

    assert isinstance(b, dg.oarrdss)
    assert b.shape == shape
    assert b.order == 2
    assert b.active_bases == (1, 4)
    np.testing.assert_array_equal(b.real, a.real)
    for base in (1, 4):
        for p in (1, 2):
            np.testing.assert_array_equal(b.get_block([[base, p]]), a.get_block([[base, p]]))


def test_soa_view_and_aos_roundtrip(tmp_path):
    a = dg.zeros((4, 4), bases=(2, 5), order=2)
    a.set(np.arange(16, dtype=float).reshape(4, 4) + dg.e(2, order=2) - 0.5 * dg.e([[5, 2]], order=2))
    v = a[::2, 1::2]
    pv = tmp_path / "view.dgoti"
    dg.save(v, str(pv))
    rv = dg.read(str(pv))
    assert rv.shape == v.shape
    np.testing.assert_array_equal(rv.real, v.real)
    np.testing.assert_array_equal(rv.get_block(2), v.get_block(2))
    np.testing.assert_array_equal(rv.get_block([[5, 2]]), v.get_block([[5, 2]]))

    aos = v.to_aos()
    pa = tmp_path / "aos.dgoti"
    dg.save(aos, str(pa))
    ra = dg.read(str(pa))
    assert isinstance(ra, dg.arrdss)
    assert ra.shape == aos.shape
    for i in range(2):
        for j in range(2):
            assert ra[i, j].real == aos[i, j].real
            assert ra[i, j].get_im([[5, 2]]) == aos[i, j].get_im([[5, 2]])


def test_corrupt_file_rejected(tmp_path):
    bad = tmp_path / "bad.dgoti"
    bad.write_bytes(b"NOT_A_VALID_OTG_FILE")
    with pytest.raises(Exception):
        dg.read(str(bad))

    with pytest.raises(Exception):
        dg.read(str(tmp_path / "does_not_exist.dgoti"))
