#!/usr/bin/env python
"""
Write the version-1 file fixtures of ``'OTD'`` (dense), ``'OTS'`` (semi-sparse) and ``'OTI'`` (sparse)
and their JSON manifest.

Run it against a 1.x build (or any build whose writers are the 1.3.1 ones, e.g. the tree at commit
``c23ed94d``), never against a 2.0 build, whose writers write version 2::

    python tests/python/data/v1/make_fixtures.py [--out DIR]

The files are small (a few KB each). The expected values in ``manifest.json`` come from the formulas
``coefficient`` and ``real_part`` below, not from the library: they are exact binary fractions, so
the comparison in ``tests/python/test_files_v1.py`` is exact.

Manifest layout. ``{"files": [entry, ...]}``; an entry has ``file``, ``magic`` (``OTD``, ``OTS`` or
``OTI``), ``kind`` (``scalar``, ``soa`` or ``aos``; sparse files are ``soa``-like arrays and use
``array``), ``order``, and for scalars and arrays ``shape`` (``null`` for a scalar), ``bases`` (the
active bases, dense: 1..nact; absent for AoS and sparse), ``real`` and ``coeffs``. ``coeffs`` maps a
direction ``"b1,b2,..."`` (nondecreasing bases) to a number (scalar) or a nested list (array), over
every direction of orders 1..order of the bases. An AoS entry has ``elements`` (row-major), each one
``{"bases", "real", "coeffs"}`` of a scalar.
"""

import argparse
import itertools
import json
import os

import numpy as np

import pyoti.dense as dn
import pyoti.semisparse as semi
import pyoti.sparse as sparse


# ********************************************************************************************************
def coefficient(tag, i, j, d):
    """
    Deterministic nonzero coefficient of direction ordinal ``d`` at element (i, j): an exact multiple
    of 1/8 (never zero, so that dense scalars keep every base active).

    Parameters
    ----------
    tag : int
        Fixture tag (decorrelates files).
    i, j : int
        Element indices.
    d : int
        Direction ordinal.

    Returns
    -------
    float
        Value in [-1.5, 1.5], nonzero.
    """

    return (((i * 7 + j * 3 + d * 5 + tag * 11) % 13 - 6) or 0.5) / 4.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def real_part(tag, i, j):
    """
    Deterministic real part at element (i, j): positive, an exact multiple of 1/4.

    Parameters
    ----------
    tag : int
        Fixture tag.
    i, j : int
        Element indices.

    Returns
    -------
    float
        Value in [1, 2.5].
    """

    return 1.0 + ((i * 5 + j * 2 + tag) % 7) / 4.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def combos(bases, order):
    """
    Directions of orders 1..order over a set of bases, as nondecreasing lists, by order then
    lexicographically.

    Parameters
    ----------
    bases : list of int
        Bases.
    order : int
        Highest order.

    Returns
    -------
    list of list of int
        The directions.
    """

    out = []
    for p in range(1, order + 1):
        out.extend(list(c) for c in itertools.combinations_with_replacement(bases, p))
    # end for
    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def key(combo):
    """
    Manifest key of a direction.

    Parameters
    ----------
    combo : list of int
        Direction.

    Returns
    -------
    str
        Comma-separated bases.
    """

    return ",".join(str(b) for b in combo)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def scalar_values(tag, bases, order):
    """
    Expected values of a scalar (element (0, 0)).

    Parameters
    ----------
    tag : int
        Fixture tag.
    bases : list of int
        Active bases.
    order : int
        Truncation order.

    Returns
    -------
    tuple
        Real part and a dict direction key -> coefficient.
    """

    cs = {key(c): coefficient(tag, 0, 0, d) for d, c in enumerate(combos(bases, order))}
    return real_part(tag, 0, 0), cs

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def array_values(tag, shape, bases, order, coef=coefficient):
    """
    Expected values of an array.

    Parameters
    ----------
    tag : int
        Fixture tag.
    shape : tuple of int
        Rows and columns.
    bases : list of int
        Active bases.
    order : int
        Truncation order.
    coef : callable
        Coefficient formula (default ``coefficient``).

    Returns
    -------
    tuple
        Real part (nested list) and a dict direction key -> nested list.
    """

    nr, nc = shape
    real = [[real_part(tag, i, j) for j in range(nc)] for i in range(nr)]
    cs = {key(c): [[coef(tag, i, j, d) for j in range(nc)] for i in range(nr)]
          for d, c in enumerate(combos(bases, order))}
    return real, cs

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def sparse_coefficient(tag, i, j, d):
    """
    Coefficient of a sparse fixture: ``coefficient`` with every third entry zero (not stored).

    Parameters
    ----------
    tag : int
        Fixture tag.
    i, j : int
        Element indices.
    d : int
        Direction ordinal.

    Returns
    -------
    float
        The coefficient, 0.0 when (i + j + d) % 3 == 0.
    """

    return 0.0 if (i + j + d) % 3 == 0 else coefficient(tag, i, j, d)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def make_scalar(mod, cls, tag, bases, order):
    """
    Build a scalar of module ``mod`` with the formula values.

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse`` (unused beyond the class).
    cls : type
        ``otinum`` or ``ssotinum``.
    tag : int
        Fixture tag.
    bases : list of int
        Active bases.
    order : int
        Truncation order.

    Returns
    -------
    object
        The scalar.
    """

    real, cs = scalar_values(tag, bases, order)
    num = cls(real, order=order)
    for c in combos(bases, order):
        num.set_im(cs[key(c)], c)
    # end for
    return num

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def make_array(mod, tag, shape, bases, order):
    """
    Build an SoA array of module ``mod`` with the formula values.

    Parameters
    ----------
    mod : module
        ``pyoti.dense`` or ``pyoti.semisparse``.
    tag : int
        Fixture tag.
    shape : tuple of int
        Rows and columns.
    bases : list of int
        Active bases.
    order : int
        Truncation order.

    Returns
    -------
    object
        The array.
    """

    arr = mod.zeros(shape, bases=bases, order=order)
    if shape[0] * shape[1] == 0:
        return arr
    # end if
    real, cs = array_values(tag, shape, bases, order)
    arr.set_im(np.array(real), 0)
    for c in combos(bases, order):
        arr.set_im(np.array(cs[key(c)]), c)
    # end for
    return arr

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def make_sparse(tag, shape, bases, order):
    """
    Build a ``pyoti.sparse`` matrix with the formula values (zero coefficients are not stored).

    Parameters
    ----------
    tag : int
        Fixture tag.
    shape : tuple of int
        Rows and columns.
    bases : list of int
        Active bases.
    order : int
        Truncation order.

    Returns
    -------
    matso
        The matrix.
    """

    dirs = combos(bases, order)
    units = [sparse.e(c, order=order) for c in dirs]
    rows = []
    for i in range(shape[0]):
        row = []
        for j in range(shape[1]):
            elem = real_part(tag, i, j) + 0.0 * sparse.e(bases[0], order=order)
            for d, u in enumerate(units):
                v = sparse_coefficient(tag, i, j, d)
                if v != 0.0:
                    elem = elem + v * u
                # end if
            # end for
            row.append(elem)
        # end for
        rows.append(row)
    # end for
    return sparse.array(rows)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def main():
    """
    Write every fixture and the manifest into the output directory.
    """

    parser = argparse.ArgumentParser(description=__doc__.split("\n")[1])
    parser.add_argument("--out", default=os.path.dirname(os.path.abspath(__file__)),
                        help="output directory (default: this script's directory)")
    args = parser.parse_args()
    out = args.out
    entries = []

    def add(name, magic, kind, obj, save, **fields):
        save(obj, os.path.join(out, name))
        entries.append(dict(file=name, magic=magic, kind=kind, **fields))
    # end def

    # ---- 'OTD': dense scalars
    for name, tag, nact, order in [("dense_scalar_k0_o1", 1, 0, 1), ("dense_scalar_k2_o2", 2, 2, 2),
                                   ("dense_scalar_k3_o3", 3, 3, 3)]:
        bases = list(range(1, nact + 1))
        real, cs = scalar_values(tag, bases, order)
        add(name + ".otd", "OTD", "scalar", make_scalar(dn, dn.otinum, tag, bases, order), dn.save,
            shape=None, order=order, bases=bases, real=real, coeffs=cs)
    # end for

    # ---- 'OTD': dense SoA arrays (square, n x 1, 1 x n, empty, 1 x 1 real-only, larger)
    soa = [("dense_soa_2x3_k2_o2", 4, (2, 3), 2, 2), ("dense_soa_3x1_k3_o2", 5, (3, 1), 3, 2),
           ("dense_soa_1x4_k2_o3", 6, (1, 4), 2, 3), ("dense_soa_0x0_k2_o1", 7, (0, 0), 2, 1),
           ("dense_soa_2x0_k1_o2", 8, (2, 0), 1, 2), ("dense_soa_1x1_k0_o2", 9, (1, 1), 0, 2),
           ("dense_soa_4x3_k4_o2", 10, (4, 3), 4, 2)]
    for name, tag, shape, nact, order in soa:
        bases = list(range(1, nact + 1))
        real, cs = array_values(tag, shape, bases, order)
        add(name + ".otd", "OTD", "soa", make_array(dn, tag, shape, bases, order), dn.save,
            shape=list(shape), order=order, bases=bases, real=real, coeffs=cs)
    # end for

    # ---- 'OTD': dense AoS arrays whose elements cycle through nact 0, 1, 3, 2
    aos = [("dense_aos_2x2_o2", 11, (2, 2), 2), ("dense_aos_1x3_o2", 12, (1, 3), 2),
           ("dense_aos_3x1_o1", 13, (3, 1), 1), ("dense_aos_0x0_o1", 14, (0, 0), 1)]
    for name, tag, shape, order in aos:
        arr = dn.arro.zeros(shape, order=order)
        elems = []
        count = 0
        for i in range(shape[0]):
            for j in range(shape[1]):
                nact = (0, 1, 3, 2)[count % 4]
                bases = list(range(1, nact + 1))
                arr[i, j] = make_scalar(dn, dn.otinum, tag + count, bases, order)
                real, cs = scalar_values(tag + count, bases, order)
                elems.append(dict(bases=bases, real=real, coeffs=cs))
                count += 1
            # end for
        # end for
        add(name + ".otd", "OTD", "aos", arr, dn.save, shape=list(shape), order=order, elements=elems)
    # end for

    # ---- 'OTS': semi-sparse scalars and SoA arrays over several bases sets
    for name, tag, bases, order in [("semi_scalar_135_o2", 20, [1, 3, 5], 2),
                                    ("semi_scalar_2_o3", 21, [2], 3), ("semi_scalar_empty_o1", 22, [], 1)]:
        real, cs = scalar_values(tag, bases, order)
        add(name + ".ots", "OTS", "scalar", make_scalar(semi, semi.ssotinum, tag, bases, order), semi.save,
            shape=None, order=order, bases=bases, real=real, coeffs=cs)
    # end for
    sss = [("semi_soa_2x3_135_o2", 23, (2, 3), [1, 3, 5], 2), ("semi_soa_3x1_24_o2", 24, (3, 1), [2, 4], 2),
           ("semi_soa_1x3_123_o1", 25, (1, 3), [1, 2, 3], 1),
           ("semi_soa_2x2_246_o2", 26, (2, 2), [2, 4, 6], 2), ("semi_soa_0x2_1_o1", 27, (0, 2), [1], 1),
           ("semi_soa_2x2_big_o2", 28, (2, 2), [7, 100, 1000], 2)]
    for name, tag, shape, bases, order in sss:
        real, cs = array_values(tag, shape, bases, order)
        add(name + ".ots", "OTS", "soa", make_array(semi, tag, shape, bases, order), semi.save,
            shape=list(shape), order=order, bases=bases, real=real, coeffs=cs)
    # end for

    # ---- 'OTS': semi-sparse AoS arrays whose elements cycle through different active sets
    sets = ([1, 3, 5], [], [2], [1, 2])
    for name, tag, shape, order in [("semi_aos_2x2_o2", 30, (2, 2), 2), ("semi_aos_1x3_o2", 31, (1, 3), 2)]:
        arr = semi.arrss.zeros(shape, order=order)
        elems = []
        count = 0
        for i in range(shape[0]):
            for j in range(shape[1]):
                bases = list(sets[count % 4])
                arr[i, j] = make_scalar(semi, semi.ssotinum, tag + count, bases, order)
                real, cs = scalar_values(tag + count, bases, order)
                elems.append(dict(bases=bases, real=real, coeffs=cs))
                count += 1
            # end for
        # end for
        add(name + ".ots", "OTS", "aos", arr, semi.save, shape=list(shape), order=order, elements=elems)
    # end for

    # ---- 'OTI': sparse arrays (the writer takes matso only)
    sp = [("sparse_2x2_12_o2", 40, (2, 2), [1, 2], 2), ("sparse_1x3_135_o2", 41, (1, 3), [1, 3, 5], 2),
          ("sparse_3x1_2_o3", 42, (3, 1), [2], 3), ("sparse_2x2_246_o1", 43, (2, 2), [2, 4, 6], 1)]
    for name, tag, shape, bases, order in sp:
        real, cs = array_values(tag, shape, bases, order, sparse_coefficient)
        add(name + ".oti", "OTI", "array", make_sparse(tag, shape, bases, order), sparse.save,
            shape=list(shape), order=order, real=real, coeffs=cs)
    # end for
    add("sparse_2x2_real_o2.oti", "OTI", "array", sparse.zeros((2, 2), order=2), sparse.save,
        shape=[2, 2], order=2, real=[[0.0, 0.0], [0.0, 0.0]], coeffs={})

    with open(os.path.join(out, "manifest.json"), "w") as handle:
        json.dump({"written_by": "make_fixtures.py", "files": entries}, handle, indent=1, sort_keys=True)
    # end with
    print("wrote %d fixtures to %s" % (len(entries), out))

# end function
# --------------------------------------------------------------------------------------------------------


if __name__ == "__main__":
    main()
