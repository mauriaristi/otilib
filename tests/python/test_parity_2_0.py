"""
Cross-algebra parity suite for the 2.0.0 Python semantics (W5, written first).

One suite, parametrized over ``pyoti.dense``, ``pyoti.sparse``, ``pyoti.semisparse`` and ``pyoti.real``
(``dmat``). Every case is a function of a namespace ``ns``; it runs on each algebra and on NumPy (a shim
with the same names), and the outcomes are compared on the real part:

* result type class (an algebra array, an algebra scalar, or a NumPy array where the case says so),
  shape, ndim and values against NumPy;
* the exception type against NumPy, and the exception message **across the four algebras** (the
  message table of ``py``; the class and module names are normalized away);
* view-or-copy behaviour against the table of contracts 11.4, read-only exports (11.11), growth (11.6),
  reservations (11.7), ``out=`` (S1b), ``set`` (S1c), 0-D / 1-D / stacked linear algebra (11.3, 9.3).

Differences the specification allows are explicit ``xfail(strict=True)`` rows that name the phase that
removes them (the rank limit of 2 for ``sparse`` / ``real`` / ``semisparse``, advanced indexing outside
dense, copies in semi-sparse, the 7c batched / ``singular=`` features of dense). Differences it does not
allow are plain failing rows; each is listed with its owner in ``build-orch/w5-notes/oracle-py.md``.
The markers come off in the same edit as the milestone that lands the feature.
"""

import os
import random
import re
import subprocess
import sys
import types
import warnings

import numpy as np
import pytest

import pyoti.dense as dn
import pyoti.real as real
import pyoti.semisparse as ss
import pyoti.sparse as sp

ALGS = ("dense", "sparse", "semisparse", "real")
MODS = {"dense": dn, "sparse": sp, "semisparse": ss, "real": real}
OTI_ALGS = ("dense", "sparse", "semisparse")
LINALG_ERROR = np.linalg.LinAlgError


# ********************************************************************************************************
# Namespaces: one per algebra, one for NumPy
# ********************************************************************************************************


# ********************************************************************************************************
class _Ns:
    """
    Namespace of one algebra module.

    Unknown names are looked up in the module, so a function the module lacks raises
    ``AttributeError`` when the case calls it (a gap, not a skip).

    Parameters
    ----------
    name : str
        Algebra name, a key of ``MODS``.
    """

    is_np = False

    # ****************************************************************************************************
    def __init__(self, name):
        """
        Bind the namespace to a module.

        Parameters
        ----------
        name : str
            Algebra name, a key of ``MODS``.
        """

        self.name = name
        self.mod = MODS[name]

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def __getattr__(self, attr):
        """
        Forward an unknown name to the module.

        Parameters
        ----------
        attr : str
            Attribute name.

        Returns
        -------
        object
            The module attribute.
        """

        return getattr(self.mod, attr)

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    def e(self, k, order=1):
        """
        Return the k-th OTI direction (its real part is 0); ``pyoti.real`` has none, so its value is 0.

        Parameters
        ----------
        k : int
            Base label.
        order : int, optional
            Truncation order.

        Returns
        -------
        object
            The scalar.
        """

        if self.name == "real":

            return 0.0

        # end if

        return self.mod.e(k, order=order)

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
class _NpNs:
    """
    NumPy shim with the names of an algebra module (the reference of every case).
    """

    is_np = True
    name = "numpy"
    mod = np

    array = staticmethod(lambda x: np.array(x, dtype=float))
    zeros = staticmethod(lambda shape, **kw: np.zeros(shape))
    ones = staticmethod(lambda shape, **kw: np.ones(shape))
    eye = staticmethod(lambda n, **kw: np.eye(n))
    dot = staticmethod(np.dot)
    matmul = staticmethod(np.matmul)
    inv = staticmethod(np.linalg.inv)
    det = staticmethod(np.linalg.det)
    solve = staticmethod(np.linalg.solve)
    transpose = staticmethod(np.transpose)
    sum = staticmethod(np.add)
    sub = staticmethod(np.subtract)
    mul = staticmethod(np.multiply)
    div = staticmethod(np.divide)
    neg = staticmethod(np.negative)
    abs = staticmethod(np.abs)
    e = staticmethod(lambda k, order=1: 0.0)
    logb = staticmethod(lambda x, base: np.log(x) / np.log(base))

    # ****************************************************************************************************
    @staticmethod
    def norm(x, out=None):
        """
        Frobenius norm of an array.

        Parameters
        ----------
        x : numpy.ndarray
            Operand.
        out : numpy.ndarray, optional
            Reductions reject an ``out`` with extra axes.

        Returns
        -------
        numpy.float64
            The norm.
        """

        return np.sqrt(np.sum(np.asarray(x) ** 2, out=out))

    # end function
    # ----------------------------------------------------------------------------------------------------

    # ****************************************************************************************************
    @staticmethod
    def dot_product(a, b, out=None):
        """
        Sum of the entry-wise products paired in row-major order.

        Parameters
        ----------
        a : numpy.ndarray
            First operand.
        b : numpy.ndarray
            Second operand.
        out : numpy.ndarray, optional
            Reductions reject an ``out`` with extra axes.

        Returns
        -------
        numpy.float64
            The sum.
        """

        return np.sum(np.ravel(a) * np.ravel(b), out=out)

    # end function
    # ----------------------------------------------------------------------------------------------------

# end class
# --------------------------------------------------------------------------------------------------------


NP = _NpNs()
NSS = {name: _Ns(name) for name in ALGS}


# ********************************************************************************************************
# Data shared by the cases
# ********************************************************************************************************

M34 = np.arange(12.0).reshape(3, 4) + 1.0
M56 = np.arange(30.0).reshape(5, 6) + 1.0
SQ3 = np.array([[4.0, 1.0, 0.0], [1.0, 3.0, 1.0], [0.0, 1.0, 2.0]])
SING3 = np.array([[1.0, 2.0, 3.0], [2.0, 4.0, 6.0], [1.0, 0.0, 1.0]])
SING4 = np.array([[1.0, 2.0, 3.0, 4.0], [2.0, 4.0, 6.0, 8.0], [1.0, 0.0, 1.0, 0.0], [0.0, 1.0, 0.0, 1.0]])
HILB4 = np.array([[1.0 / (i + j + 1) for j in range(4)] for i in range(4)]) + np.eye(4)


# ********************************************************************************************************
def _a(ns, data):
    """
    Build an array of a namespace from real data (a NumPy copy for the NumPy namespace).

    Parameters
    ----------
    ns : object
        Namespace.
    data : array_like
        Real values.

    Returns
    -------
    object
        The array (0-D for 0-D data).
    """

    return ns.array(np.array(data, dtype=float))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _ramp(n):
    """
    Return the vector 1, 2, ..., n.

    Parameters
    ----------
    n : int
        Length.

    Returns
    -------
    numpy.ndarray
        The vector.
    """

    return np.arange(float(n)) + 1.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _shape_of(obj):
    """
    Return the shape of an array, an empty tuple for a scalar.

    Parameters
    ----------
    obj : object
        Array or scalar of any namespace.

    Returns
    -------
    tuple
        The shape.
    """

    return tuple(obj.shape) if hasattr(obj, "shape") else ()

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _real_of(obj):
    """
    Copy the real part of an array or scalar into a NumPy array.

    Parameters
    ----------
    obj : object
        Array or scalar of any namespace.

    Returns
    -------
    numpy.ndarray
        The real part.
    """

    return np.array(obj.real if hasattr(obj, "real") else obj, dtype=float, copy=True)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Outcomes
# ********************************************************************************************************


# ********************************************************************************************************
def _describe(obj):
    """
    Describe a result: kind, shape, values and whether it is a NumPy array.

    Parameters
    ----------
    obj : object
        The result of a case.

    Returns
    -------
    types.SimpleNamespace
        ``raised`` (None), ``kind`` (``'array'``, ``'scalar'``, ``'other'``), ``shape``, ``values``,
        ``nd`` (a NumPy array), ``cls`` (the class name, for messages only).
    """

    out = types.SimpleNamespace(raised=None, message="", kind="other", shape=(), values=repr(obj),
                                nd=False, cls=type(obj).__name__)

    if isinstance(obj, np.ndarray):

        out.kind, out.shape, out.nd = "array", obj.shape, True
        out.values = np.array(obj, dtype=float, copy=True)

    elif isinstance(obj, (bool, np.bool_)):

        pass

    elif isinstance(obj, (int, float, np.integer, np.floating)):

        out.kind, out.values = "scalar", float(obj)

    elif hasattr(obj, "shape"):

        out.kind, out.shape = "array", tuple(obj.shape)
        out.values = np.array(obj.real, dtype=float, copy=True)

    elif hasattr(obj, "real") and isinstance(obj.real, (int, float, np.floating)):

        out.kind, out.values = "scalar", float(obj.real)

    # end if

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _run(fn, ns):
    """
    Run a case on a namespace and describe what happened.

    Parameters
    ----------
    fn : callable
        The case, ``fn(ns)``.
    ns : object
        Namespace.

    Returns
    -------
    types.SimpleNamespace
        The outcome (see ``_describe``); ``raised`` is the exception type when the case raised.
    """

    with warnings.catch_warnings():

        warnings.simplefilter("ignore")

        try:

            res = fn(ns)

        except BaseException as ex:  # noqa: BLE001 - every exception is an outcome

            return types.SimpleNamespace(raised=type(ex), message=str(ex), kind="raised", shape=(),
                                         values=None, nd=False, cls="")

        # end try

    # end with

    return _describe(res)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _norm_msg(message, strict=False):
    """
    Normalize an exception message so that algebra, class and module names do not matter.

    Parameters
    ----------
    message : str
        The message.
    strict : bool, optional
        Also drop every space (to compare with NumPy's ``(4,1)`` against ``(4, 1)``).

    Returns
    -------
    str
        The normalized message.
    """

    text = re.sub(r"pyoti\.(dense|sparse|semisparse|real)(\.\w+)?", "MOD", message)
    text = re.sub(r"\b(omat|matso|oarrss|dmat|arro|arrss|ndarray|array)\b", "ARR", text)
    text = re.sub(r"\b(an|a) ARR\b", "ARR", text)
    text = re.sub(r"\s+", "" if strict else " ", text).strip()

    return text

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# The catalogue of cases
# ********************************************************************************************************

CASES = {}

_RANK = {
    "sparse": "rank limit 2: matso is a 2-D C struct until Phase 9",
    "semisparse": "rank limit 2: oarrss is a 2-D C struct until Phase U / 8",
    "real": "rank limit 2: dmat keeps its darr_t window until Phase 9",
}
_ADV = {
    "sparse": "advanced indexing is dense-only in 2.0.0; matso follows when Phase 9 gives it the n-D key",
    "semisparse": "advanced indexing is dense-only before Phase U / 8 (the 2-D key parser rejects it)",
    "real": "advanced indexing is dense-only in 2.0.0; dmat follows with Phase 9",
}
_BCAST = {
    "sparse": "broadcasting is equal shapes / scalars only (11.2); full broadcasting follows Phase 9",
    "semisparse": "broadcasting is equal shapes / scalars only (11.2); full from Phase U / 8",
    "real": "broadcasting is equal shapes / scalars only (11.2); full broadcasting follows Phase 9",
}


# ********************************************************************************************************
def _case(cid, fn, xf=None, np_msg=False, want_exc=None, exc_ok=None, native=True, nocross=False):
    """
    Register a case.

    Parameters
    ----------
    cid : str
        Unique id.
    fn : callable
        ``fn(ns)`` returns the result, or raises.
    xf : dict, optional
        Algebra name to the reason the specification allows a difference (strict xfail).
    np_msg : bool, optional
        Compare the message of each algebra with NumPy's wording.
    want_exc : type, optional
        The NumPy namespace does not do what the specification asks; this exception type is expected.
    exc_ok : tuple of type, optional
        Exception types the specification accepts besides NumPy's.
    native : bool, optional
        Require an algebra result (not a NumPy array) when the result is an array.
    nocross : bool, optional
        The specification accepts several exception types and leaves the message free: do not compare
        the exceptions across the algebras.
    """

    assert cid not in CASES, cid
    CASES[cid] = types.SimpleNamespace(cid=cid, fn=fn, xf=xf or {}, np_msg=np_msg, want_exc=want_exc,
                                       exc_ok=exc_ok, native=native, nocross=nocross)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _reference(case):
    """
    Return the NumPy outcome of a case.

    Parameters
    ----------
    case : types.SimpleNamespace
        A registered case.

    Returns
    -------
    types.SimpleNamespace
        The outcome of the NumPy namespace (an expected exception when ``want_exc`` is set).
    """

    if case.want_exc is not None:

        return types.SimpleNamespace(raised=case.want_exc, message="", kind="raised", shape=(),
                                     values=None, nd=False, cls="")

    # end if

    return _run(case.fn, NP)

# end function
# --------------------------------------------------------------------------------------------------------


# ---- creators (11.2) -----------------------------------------------------------------------------------
_case("create/zeros-int", lambda ns: ns.zeros(4))
_case("create/zeros-tuple1", lambda ns: ns.zeros((4,)))
_case("create/zeros-0d", lambda ns: ns.zeros(()))
_case("create/zeros-2d", lambda ns: ns.zeros((2, 3)))
_case("create/zeros-empty-1d", lambda ns: ns.zeros((0,)))
_case("create/zeros-empty-2d", lambda ns: ns.zeros((0, 2)))
_case("create/zeros-3d", lambda ns: ns.zeros((2, 3, 4)), xf={k: _RANK[k] for k in _RANK})
_case("create/ones-int", lambda ns: ns.ones(4))
_case("create/eye", lambda ns: ns.eye(3))
_case("create/array-scalar", lambda ns: ns.array(2.5))
_case("create/array-int-list", lambda ns: ns.array([1, 2, 3]))
_case("create/array-nested-column", lambda ns: ns.array([[1], [2]]))
_case("create/array-nested-matrix", lambda ns: ns.array([[1, 2, 3], [4, 5, 6]]))
_case("create/array-numpy-1d", lambda ns: _a(ns, _ramp(4)))
_case("create/array-numpy-2d", lambda ns: _a(ns, M34))
_case("create/array-numpy-column", lambda ns: _a(ns, M34[:, :1]))
_case("create/array-empty", lambda ns: ns.array([]))
_case("create/array-oti-list", lambda ns: ns.array([ns.e(1), ns.e(2)]))
_case("create/array-oti-column", lambda ns: ns.array([[ns.e(1)], [ns.e(2)]]))
_case("create/array-numpy-3d", lambda ns: _a(ns, np.ones((2, 2, 2))),
      xf={k: "array of a 3-D input builds a Gauss type until the rank limit goes (Phase 9 / U)"
          for k in _RANK})
_case("create/zeros-negative", lambda ns: ns.zeros((-1,)))
_case("create/zeros-float-shape", lambda ns: ns.zeros((2.5,)))

# ---- indexing reads (11.3) on a (3, 4) array -----------------------------------------------------------
_KEYS_2D = [
    ("int", 1), ("row-slice", (1, slice(None))), ("col", (slice(None), 2)),
    ("slice-slice", (slice(1, 2), slice(None))), ("negs", (-1, -1)), ("ellipsis-0", (Ellipsis, 0)),
    ("float", 1.0), ("str", "a"), ("too-many", (0, 0, 0)), ("oob-row", (3, 0)), ("oob-neg", (-4, 0)),
    ("empty-tuple", ()), ("reverse", slice(None, None, -1)), ("empty-slice", slice(1, 1)),
    ("neg-stop-step", slice(None, -6, 2)), ("past-end", slice(5, None)),
    ("two-ellipsis", (Ellipsis, Ellipsis)), ("np-ints", (np.int64(1), np.int64(2))),
    ("np-int32", np.int32(2)), ("step-zero", slice(None, None, 0)), ("ellipsis", Ellipsis),
    ("row-ellipsis", (1, Ellipsis)), ("strided", (slice(None, None, 2), slice(1, None, 2))),
    ("col-stride", (slice(None), slice(None, None, 2))), ("huge-bounds", slice(-10 ** 30, 10 ** 30)),
    ("huge-step", slice(None, None, 10 ** 30)), ("neg-huge-step", slice(None, None, -10 ** 30)),
    ("int-and-slice-neg", (-1, slice(None, None, -1))),
]
for _label, _key in _KEYS_2D:
    _case("index/2d-" + _label, lambda ns, k=_key: _a(ns, M34)[k], np_msg=_label in (
        "too-many", "oob-row", "oob-neg", "step-zero"))
# end for

_KEYS_ADV = [
    ("none", None), ("list", [0, 1]), ("np-array", np.array([0, 2])), ("true", True),
    ("np-2d-index", np.array([[0, 1], [1, 2]])), ("int-list", (0, [1, 2])),
    ("mask", (slice(None), np.array([True, False, True, False]))),
]
for _label, _key in _KEYS_ADV:
    _xf = _ADV if _label != "none" else {k: "A[None] raises the rank-limit ValueError: " + _RANK[k]
                                            for k in _RANK}
    _case("index/2d-" + _label, lambda ns, k=_key: _a(ns, M34)[k], xf=_xf)
# end for

_case("index/chained-read", lambda ns: _a(ns, M34)[0:2][0])
_case("index/1d-int", lambda ns: _a(ns, _ramp(4))[1])
_case("index/1d-neg", lambda ns: _a(ns, _ramp(4))[-1])
_case("index/1d-two-indices", lambda ns: _a(ns, _ramp(4))[1, 0], np_msg=True)
_case("index/1d-oob", lambda ns: _a(ns, _ramp(4))[4], np_msg=True)
_case("index/1d-neg-oob", lambda ns: _a(ns, _ramp(4))[-5], np_msg=True)
_case("index/1d-slice", lambda ns: _a(ns, _ramp(4))[:])
_case("index/1d-stride", lambda ns: _a(ns, _ramp(5))[::2])
_case("index/1d-ellipsis", lambda ns: _a(ns, _ramp(4))[...])
_case("index/1d-empty-tuple", lambda ns: _a(ns, _ramp(4))[()])
_case("index/1d-none", lambda ns: _a(ns, _ramp(4))[None],
      xf={k: "x[None] raises the rank-limit ValueError: " + _RANK[k] for k in _RANK})
_case("index/0d-empty-tuple", lambda ns: _a(ns, 2.5)[()])
_case("index/0d-ellipsis", lambda ns: _a(ns, 2.5)[...])
_case("index/0d-int", lambda ns: _a(ns, 2.5)[0], np_msg=True)
_case("index/0d-len", lambda ns: len(_a(ns, 2.5)))
_case("index/0d-iter", lambda ns: iter(_a(ns, 2.5)))
_case("index/len", lambda ns: len(_a(ns, M34)))
_case("index/iter-shapes", lambda ns: [_shape_of(r) for r in _a(ns, M34)])
_case("index/iter-1d-shapes", lambda ns: [_shape_of(r) for r in _a(ns, _ramp(3))])
_case("index/object-array-shape", lambda ns: np.array(_a(ns, M34), dtype=object).shape)
_case("index/ndim-size", lambda ns: (_a(ns, M34).ndim, _a(ns, M34).size, _a(ns, M34).shape))

# ---- shape methods: .T, transpose, reshape, copy, abs (11.4) -------------------------------------------
_case("shape/T-2d", lambda ns: _a(ns, M34).T)
_case("shape/T-1d", lambda ns: _a(ns, _ramp(4)).T)
_case("shape/T-0d", lambda ns: _a(ns, 2.5).T)
_case("shape/transpose-2d", lambda ns: ns.transpose(_a(ns, M34)))
_case("shape/transpose-1d", lambda ns: ns.transpose(_a(ns, _ramp(4))))
_case("shape/reshape-tuple", lambda ns: _a(ns, _ramp(4)).reshape((2, 2)))
_case("shape/reshape-args", lambda ns: _a(ns, _ramp(4)).reshape(2, 2))
_case("shape/reshape-column", lambda ns: _a(ns, _ramp(4)).reshape((4, 1)))
_case("shape/reshape-flat", lambda ns: _a(ns, M34).reshape(12))
_case("shape/reshape-infer", lambda ns: _a(ns, M34).reshape((2, -1)))
_case("shape/reshape-bad", lambda ns: _a(ns, _ramp(4)).reshape((3, 2)))
_case("shape/copy", lambda ns: _a(ns, M34).copy())
_case("shape/neg", lambda ns: -_a(ns, _ramp(4)))
_case("shape/abs-method", lambda ns: abs(_a(ns, -_ramp(4))))
_case("shape/abs-function", lambda ns: ns.abs(_a(ns, -_ramp(4))))
_case("shape/real-export", lambda ns: np.asarray(_a(ns, M34).real), native=False)

# ---- assignment and broadcasting (11.5: S1, S1b, S1c, S2) ----------------------------------------------


# ********************************************************************************************************
def _assign(ns, key, value, data=M34):
    """
    Build an array, assign ``target[key] = value`` and return the target.

    Parameters
    ----------
    ns : object
        Namespace.
    key : object
        Index key.
    value : callable or object
        Value, or ``value(ns)`` for a callable.
    data : array_like, optional
        Initial real values.

    Returns
    -------
    object
        The mutated array.
    """

    target = _a(ns, data)
    target[key] = value(ns) if callable(value) else value

    return target

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _assign_elem(ns, key, value):
    """
    Assign a single-element array into one element (NumPy refuses an ndim > 0 value there).

    Parameters
    ----------
    ns : object
        Namespace.
    key : object
        Index key of one element.
    value : callable
        ``value(ns)``, an array with one element.

    Returns
    -------
    object
        The mutated array.
    """

    target = _a(ns, M34)
    got = value(ns)
    target[key] = float(np.ravel(_real_of(got))[0]) if ns.is_np else got

    return target

# end function
# --------------------------------------------------------------------------------------------------------


_COL3 = lambda ns: _a(ns, _ramp(3).reshape(3, 1))  # noqa: E731
_ROW4 = lambda ns: _a(ns, _ramp(4).reshape(1, 4))  # noqa: E731

_case("assign/col-into-1d-target", lambda ns: _assign(ns, (slice(None), 3), _COL3), np_msg=True)
_case("assign/col-into-column-slice", lambda ns: _assign(ns, (slice(None), slice(3, 4)), _COL3))
_case("assign/col-flattened", lambda ns: _assign(ns, (slice(None), 3), lambda n: _COL3(n)[:, 0]))
_case("assign/row-into-row", lambda ns: _assign(ns, (0, slice(None)), _ROW4))
_case("assign/vector-into-row", lambda ns: _assign(ns, 0, lambda n: _a(n, _ramp(4))))
_case("assign/vector-wrong-length", lambda ns: _assign(ns, 0, lambda n: _a(n, _ramp(3))), np_msg=True)
_case("assign/block", lambda ns: _assign(ns, (slice(0, 2), slice(0, 2)),
                                         lambda n: _a(n, np.ones((2, 2)))))
_case("assign/col-into-rows", lambda ns: _assign(ns, slice(0, 2), lambda n: _a(n, np.ones((2, 1)))))
_case("assign/vector-into-row-slice", lambda ns: _assign(ns, (slice(0, 1), slice(None)),
                                                          lambda n: _a(n, _ramp(4))))
_case("assign/row-into-column-target", lambda ns: _assign(ns, (slice(None), 0),
                                                           lambda n: _a(n, np.ones((1, 3)))))
_case("assign/one-by-one-into-element", lambda ns: _assign_elem(ns, (0, 0), lambda n: _a(n, [[2.0]])))
_case("assign/one-into-element", lambda ns: _assign_elem(ns, (0, 0), lambda n: _a(n, [2.0])))
_case("assign/zero-d-into-element", lambda ns: _assign(ns, (0, 0), lambda n: _a(n, 2.5)))
_case("assign/vector-into-element", lambda ns: _assign(ns, (0, 0), lambda n: _a(n, _ramp(4))))
_case("assign/list-into-row", lambda ns: _assign(ns, 0, [1, 2, 3, 4]))
_case("assign/numpy-into-row", lambda ns: _assign(ns, 0, np.arange(4.0)))
_case("assign/numpy-row-into-row", lambda ns: _assign(ns, 0, np.ones((1, 4))))
_case("assign/numpy-col-into-row", lambda ns: _assign(ns, 0, np.ones((4, 1))), np_msg=True)
_case("assign/int-into-element", lambda ns: _assign(ns, (0, 0), 1))
_case("assign/float-into-all", lambda ns: _assign(ns, Ellipsis, 5.0))
_case("assign/float-into-empty-tuple", lambda ns: _assign(ns, (), 5.0))
_case("assign/oti-into-element", lambda ns: _assign(ns, (0, 0), lambda n: n.e(1)))
_case("assign/oti-list-into-row", lambda ns: _assign(ns, 0, lambda n: [n.e(k) for k in (1, 2, 3, 4)]))
_case("assign/negative-element", lambda ns: _assign(ns, (-1, -1), 9.0))
_case("assign/negative-row", lambda ns: _assign(ns, -1, 9.0))
_case("assign/snapshot-shift", lambda ns: _snapshot(ns, slice(1, None), slice(None, -1)))
_case("assign/snapshot-reverse", lambda ns: _snapshot(ns, slice(None, None, -1), slice(None)))
_case("assign/empty-slice", lambda ns: _assign(ns, slice(1, 1), 7.0, data=_ramp(4)))
_case("assign/1d-column-value", lambda ns: _assign(ns, slice(None), lambda n: _a(n, np.ones((4, 1))),
                                                   data=_ramp(4)), np_msg=True)
_case("assign/1d-row-value", lambda ns: _assign(ns, slice(None), _ROW4, data=_ramp(4)))
_case("assign/zero-d-target", lambda ns: _assign(ns, (), 3.0, data=2.5))
_case("assign/zero-d-ellipsis", lambda ns: _assign(ns, Ellipsis, 3.0, data=2.5))
_case("assign/step-zero", lambda ns: _assign(ns, slice(None, None, 0), 1.0), np_msg=True)
_case("assign/too-many", lambda ns: _assign(ns, (0, 0, 0), 1.0), np_msg=True)
_case("assign/oob", lambda ns: _assign(ns, (3, 0), 1.0), np_msg=True)
_case("assign/strided-block", lambda ns: _assign(ns, (slice(None, None, 2), slice(1, None, 2)),
                                                 lambda n: _a(n, np.ones((2, 2)))))
_case("assign/set-block", lambda ns: _set(ns, lambda n: _a(n, np.ones((2, 2)))), np_msg=False)
_case("assign/set-one-by-one", lambda ns: _set(ns, lambda n: _a(n, [[2.0]])))
_case("assign/set-vector-row", lambda ns: _set(ns, lambda n: _a(n, _ramp(4))))
_case("assign/set-scalar", lambda ns: _set(ns, 6.0))
_case("assign/set-scalar-1d", lambda ns: _set(ns, 6.0, data=_ramp(4)))
_case("assign/set-scalar-1d-length-one", lambda ns: _set(ns, 6.0, data=_ramp(1)))
_case("assign/set-vector-1d", lambda ns: _set(ns, lambda n: _a(n, _ramp(4) * 2.0), data=_ramp(4)))
_case("assign/set-scalar-0d", lambda ns: _set(ns, 6.0, data=2.5))
_case("assign/set-same-shape", lambda ns: _set(ns, lambda n: _a(n, M34 * 2.0)))
_case("assign/adv-list", lambda ns: _assign(ns, [0, 2], 1.0), xf=_ADV)
_MASK4 = np.array([True, False, True, False])
_case("assign/adv-mask-column", lambda ns: _assign(ns, (slice(None), _MASK4), 0.0), xf=_ADV)


# ********************************************************************************************************
def _snapshot(ns, left, right):
    """
    Assign a view of an array to another view of the same array (rule S2, the snapshot).

    Parameters
    ----------
    ns : object
        Namespace.
    left : slice
        Target key.
    right : slice
        Source key.

    Returns
    -------
    object
        The mutated array.
    """

    target = _a(ns, M34)
    target[left] = target[right]

    return target

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _set(ns, value, data=M34):
    """
    Call ``A.set(value)`` (S1c: it is ``A[...] = value``) and return the array.

    Parameters
    ----------
    ns : object
        Namespace.
    value : callable or object
        Value, or ``value(ns)`` for a callable.
    data : array_like, optional
        Real values of the target (default the (3, 4) matrix).

    Returns
    -------
    object
        The mutated array.
    """

    target = _a(ns, data)
    val = value(ns) if callable(value) else value

    if ns.is_np:

        target[...] = val

    else:

        target.set(val)

    # end if

    return target

# end function
# --------------------------------------------------------------------------------------------------------


# ---- elementwise (broadcasting, 11.2) ------------------------------------------------------------------
_OPS = {"add": lambda a, b: a + b, "sub": lambda a, b: a - b, "mul": lambda a, b: a * b,
        "div": lambda a, b: a / b}
_SHAPE_PAIRS = [
    ((4,), (4,)), ((3, 4), (3, 4)), ((4,), ()), ((), (3, 4)), ((3, 4), ()), ((4,), (1,)), ((4,), (1, 1)),
    ((1, 1), (4,)), ((1, 1), (1,)), ((1,), ()), ((3, 4), (1, 1)), ((1, 1), (3, 4)), ((1, 4), (1, 1)),
    ((3,), (3, 1)), ((3, 4), (4,)), ((3, 4), (3, 1)), ((3, 4), (1, 4)), ((4,), (1, 4)), ((3, 1), (1, 4)),
    ((3,), (4,)), ((3, 4), (4, 3)), ((0,), (0,)), ((0, 4), (4,)),
]


# ********************************************************************************************************
def _shaped(ns, shape, shift):
    """
    Build an array of a shape with distinct non-zero real values.

    Parameters
    ----------
    ns : object
        Namespace.
    shape : tuple
        Shape.
    shift : float
        Offset of the values (keeps divisors away from zero).

    Returns
    -------
    object
        The array.
    """

    size = int(np.prod(shape)) if shape else 1

    return _a(ns, (np.arange(size, dtype=float) + shift).reshape(shape))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _bcast_xf(left, right):
    """
    Return the algebras allowed to differ for a pair of operand shapes.

    The 2-D types broadcast equal shapes, scalars and single-element arrays only (11.2).

    Parameters
    ----------
    left : tuple
        Shape of the left operand.
    right : tuple
        Shape of the right operand.

    Returns
    -------
    dict
        Algebra to reason; empty when every algebra must agree with NumPy (also when NumPy raises).
    """

    single = int(np.prod(left)) == 1 or int(np.prod(right)) == 1

    try:

        np.broadcast_shapes(left, right)

    except ValueError:

        return {}

    # end try

    return {} if left == right or single else dict(_BCAST)

# end function
# --------------------------------------------------------------------------------------------------------



# ********************************************************************************************************
def _tag(shape):
    """
    Name a shape in a case id.

    Parameters
    ----------
    shape : tuple
        Shape.

    Returns
    -------
    str
        ``'3x4'``, or ``'0d'`` for ``()``.
    """

    return "x".join(map(str, shape)) or "0d"

# end function
# --------------------------------------------------------------------------------------------------------


for _name, _op in _OPS.items():
    for _left, _right in _SHAPE_PAIRS:
        _case("elem/%s-%s-%s" % (_name, _tag(_left), _tag(_right)),
              lambda ns, op=_op, l=_left, r=_right: op(_shaped(ns, l, 1.0), _shaped(ns, r, 2.0)),
              xf=_bcast_xf(_left, _right))
    # end for
# end for

_case("elem/add-float", lambda ns: _a(ns, _ramp(4)) + 1.0)
_case("elem/radd-float", lambda ns: 1.0 + _a(ns, _ramp(4)))
_case("elem/rsub-float", lambda ns: 1.0 - _a(ns, _ramp(4)))
_case("elem/rdiv-float", lambda ns: 2.0 / _a(ns, _ramp(4)))
_case("elem/mul-int", lambda ns: _a(ns, _ramp(4)) * 2)
_case("elem/np-float64-times-array", lambda ns: np.float64(2) * _a(ns, _ramp(4)))
_case("elem/mul-oti-scalar", lambda ns: _a(ns, _ramp(4)) * ns.e(1))
_case("elem/pow-2", lambda ns: _a(ns, _ramp(4)) ** 2)
_case("elem/ndarray-times-array", lambda ns: np.array([2.0]) * _a(ns, _ramp(4)), want_exc=TypeError)
_case("elem/array-times-ndarray", lambda ns: _a(ns, _ramp(4)) * np.array([2.0]), want_exc=TypeError)
_case("elem/array-times-ndarray-full", lambda ns: _a(ns, _ramp(4)) * np.arange(4.0), want_exc=TypeError)
_case("elem/sum-function", lambda ns: ns.sum(_a(ns, _ramp(4)), _a(ns, _ramp(4))))
_case("elem/sub-function", lambda ns: ns.sub(_a(ns, _ramp(4)), _a(ns, _ramp(4) * 2)))
_case("elem/mul-function", lambda ns: ns.mul(_a(ns, _ramp(4)), _a(ns, _ramp(4))))
_case("elem/div-function", lambda ns: ns.div(_a(ns, _ramp(4)), _a(ns, _ramp(4) * 2)))
_case("elem/neg-function", lambda ns: ns.neg(_a(ns, M34)))
_case("elem/sum-two-numbers", lambda ns: ns.sum(3.0, 4.0))
_case("elem/sub-two-numbers", lambda ns: ns.sub(3.0, 4.0))
_case("elem/mul-two-numbers", lambda ns: ns.mul(3.0, 4.0))
_case("elem/div-two-numbers", lambda ns: ns.div(6.0, 2.0))
_case("elem/mul-two-ints", lambda ns: ns.mul(7, 2))
_case("elem/logb-two-numbers", lambda ns: ns.logb(8.0, 2.0))
_case("elem/logb-array", lambda ns: ns.logb(_a(ns, _ramp(4) + 1.0), 3.0))
_case("elem/sum-single-element", lambda ns: ns.sum(_a(ns, _ramp(4)), _a(ns, [[2.0]])))
_case("elem/norm", lambda ns: ns.norm(_a(ns, _ramp(4))))
_case("elem/dot-product", lambda ns: ns.dot_product(_a(ns, _ramp(4)), _a(ns, _ramp(4))))
_case("elem/dot-product-row-major", lambda ns: ns.dot_product(
    _a(ns, np.arange(6.0).reshape(2, 3)), _a(ns, np.arange(6.0).reshape(3, 2))))
_case("elem/compare-equal", lambda ns: bool(np.all(_real_of(_a(ns, M34)) == M34)))

# ---- out= (S1b, C4) ------------------------------------------------------------------------------------


# ********************************************************************************************************
def _with_out(ns, func, shape, out_shape):
    """
    Run ``func(a, b, out=holder)`` and return the holder after checking the call returned it.

    Parameters
    ----------
    ns : object
        Namespace.
    func : str
        Name of an elementwise function (``sum``, ``sub``, ``mul``, ``div``).
    shape : tuple
        Operand shape.
    out_shape : tuple
        Holder shape.

    Returns
    -------
    object
        The holder, after the call.
    """

    left = _shaped(ns, shape, 1.0)
    right = _shaped(ns, shape, 3.0)
    holder = _a(ns, np.zeros(out_shape))
    res = getattr(ns, func)(left, right, out=holder)

    assert res is holder, "the call must return the object passed as out"

    return holder

# end function
# --------------------------------------------------------------------------------------------------------


for _func in ("sum", "sub", "mul", "div"):
    _case("out/%s-same-shape" % _func, lambda ns, f=_func: _with_out(ns, f, (4,), (4,)))
    _case("out/%s-leading-unit-axis" % _func, lambda ns, f=_func: _with_out(ns, f, (4,), (1, 4)))
    _case("out/%s-wrong-shape" % _func, lambda ns, f=_func: _with_out(ns, f, (4,), (3,)))
    _case("out/%s-2d" % _func, lambda ns, f=_func: _with_out(ns, f, (3, 4), (3, 4)))
# end for

_case("out/neg-same-shape", lambda ns: _unary_out(ns, "neg", (4,), (4,)))
_case("out/neg-leading-unit-axis", lambda ns: _unary_out(ns, "neg", (4,), (1, 4)))
_case("out/matmul-vector", lambda ns: _matmul_out(ns, (3,)))
_case("out/matmul-vector-unit-axis", lambda ns: _matmul_out(ns, (1, 3)))
_case("out/dot-vector", lambda ns: _matmul_out(ns, (3,), "dot"))
_case("out/transpose-wrong-shape-1d", lambda ns: ns.transpose(
    _a(ns, _ramp(3)), out=_a(ns, np.zeros((2, 3)))), want_exc=ValueError)
_case("out/transpose-wrong-shape-2d", lambda ns: ns.transpose(
    _a(ns, M34), out=_a(ns, np.zeros((3, 5)))), want_exc=ValueError)
_case("out/transpose-right-shape", lambda ns: (np.transpose(M34) if ns.is_np else ns.transpose(
    _a(ns, M34), out=_a(ns, np.zeros((4, 3))))), native=False)
_case("out/solve-wrong-shape-vector", lambda ns: ns.solve(
    _a(ns, SQ3), _a(ns, _ramp(3)), out=_a(ns, np.zeros((3, 3)))), want_exc=ValueError)
_case("out/solve-wrong-shape-column", lambda ns: ns.solve(
    _a(ns, SQ3), _a(ns, _ramp(3).reshape(3, 1)), out=_a(ns, np.zeros((4, 1)))), want_exc=ValueError)
_case("out/solve-wrong-length-vector", lambda ns: ns.solve(
    _a(ns, SQ3), _a(ns, _ramp(3)), out=_a(ns, np.zeros(4))), want_exc=ValueError)
_case("out/reduction-unit-axis-norm", lambda ns: ns.norm(_a(ns, M34), out=_a(ns, [0.0])),
      want_exc=TypeError, exc_ok=(TypeError, ValueError), nocross=True)
_case("out/reduction-unit-axis-dot-product", lambda ns: ns.dot_product(
    _a(ns, M34), _a(ns, M34), out=_a(ns, [0.0])), want_exc=TypeError, exc_ok=(TypeError, ValueError),
      nocross=True)


# ********************************************************************************************************
def _unary_out(ns, func, shape, out_shape):
    """
    Run a unary elementwise function with ``out=`` and return the holder.

    Parameters
    ----------
    ns : object
        Namespace.
    func : str
        Function name.
    shape : tuple
        Operand shape.
    out_shape : tuple
        Holder shape.

    Returns
    -------
    object
        The holder, after the call.
    """

    holder = _a(ns, np.zeros(out_shape))
    res = getattr(ns, func)(_shaped(ns, shape, 1.0), out=holder)

    assert res is holder, "the call must return the object passed as out"

    return holder

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _matmul_out(ns, out_shape, func="matmul"):
    """
    Run ``matmul`` / ``dot`` of a (3, 4) matrix and a vector with ``out=`` and return the holder.

    Parameters
    ----------
    ns : object
        Namespace.
    out_shape : tuple
        Holder shape.
    func : str, optional
        ``'matmul'`` or ``'dot'``.

    Returns
    -------
    object
        The holder, after the call.
    """

    holder = _a(ns, np.zeros(out_shape))
    res = getattr(ns, func)(_a(ns, M34), _a(ns, _ramp(4)), out=holder)

    assert res is holder, "the call must return the object passed as out"

    return holder

# end function
# --------------------------------------------------------------------------------------------------------


# ---- products and linear algebra (11.3 rule I3, 9.3, F5) -----------------------------------------------
_X4 = lambda ns: _a(ns, _ramp(4))  # noqa: E731
_X3 = lambda ns: _a(ns, _ramp(3))  # noqa: E731
_A34 = lambda ns: _a(ns, M34)  # noqa: E731
_A33 = lambda ns: _a(ns, SQ3)  # noqa: E731
_Z0 = lambda ns: _a(ns, 2.5)  # noqa: E731
_STACK = np.stack([SQ3, SQ3 + np.eye(3), SQ3 * 2.0 + np.diag([1.0, 2.0, 3.0])])
_STACK_B = np.arange(18.0).reshape(3, 3, 2) + 1.0
_STACK_XF = {k: _RANK[k] for k in _RANK}

_case("lin/dot-1d-1d", lambda ns: ns.dot(_X4(ns), _X4(ns)))
_case("lin/dot-matrix-vector", lambda ns: ns.dot(_A34(ns), _X4(ns)))
_case("lin/dot-vector-matrix", lambda ns: ns.dot(_X3(ns), _A34(ns)))
_case("lin/dot-matrix-matrix", lambda ns: ns.dot(_A34(ns), _a(ns, M34.T)))
_case("lin/dot-0d-vector", lambda ns: ns.dot(_Z0(ns), _X4(ns)))
_case("lin/dot-vector-0d", lambda ns: ns.dot(_X4(ns), _Z0(ns)))
_case("lin/dot-0d-0d", lambda ns: np.asarray(_real_of(ns.dot(_Z0(ns), _Z0(ns)))), native=False)
_case("lin/dot-transposed-vector", lambda ns: ns.dot(_X4(ns).T, _X4(ns)))
_case("lin/dot-column-row", lambda ns: ns.dot(_a(ns, _ramp(3).reshape(3, 1)),
                                              _a(ns, _ramp(3).reshape(1, 3))))
_case("lin/dot-row-column", lambda ns: ns.dot(_a(ns, _ramp(3).reshape(1, 3)),
                                              _a(ns, _ramp(3).reshape(3, 1))))
_case("lin/dot-mismatch", lambda ns: ns.dot(_A34(ns), _a(ns, _ramp(3).reshape(3, 1))), np_msg=False)
_case("lin/dot-single-element-mismatch", lambda ns: ns.dot(_A34(ns), _a(ns, [[1.0]])))
_case("lin/matmul-matrix-vector", lambda ns: ns.matmul(_A34(ns), _X4(ns)))
_case("lin/matmul-vector-matrix", lambda ns: ns.matmul(_X3(ns), _A34(ns)))
_case("lin/matmul-vector-vector", lambda ns: ns.matmul(_X4(ns), _X4(ns)))
_case("lin/matmul-matrix-matrix", lambda ns: ns.matmul(_A34(ns), _a(ns, M34.T)))
_case("lin/matmul-0d", lambda ns: ns.matmul(_Z0(ns), _X4(ns)), want_exc=ValueError)
_case("lin/matmul-mismatch", lambda ns: ns.matmul(_A34(ns), _X3(ns)))
_case("lin/operator-matmul-vector", lambda ns: _A34(ns) @ _X4(ns))
_case("lin/operator-matmul-vector-matrix", lambda ns: _X3(ns) @ _A34(ns))
_case("lin/operator-matmul-vector-vector", lambda ns: _X4(ns) @ _X4(ns))
_case("lin/matmul-stacked", lambda ns: ns.matmul(_a(ns, _STACK), _a(ns, _STACK)), xf=_STACK_XF)
_case("lin/matmul-stacked-vector", lambda ns: ns.matmul(_a(ns, _STACK), _X3(ns)), xf=_STACK_XF)
_case("lin/matmul-broadcast-stack", lambda ns: ns.matmul(_a(ns, _STACK), _A33(ns)), xf=_STACK_XF)
_case("lin/dot-stacked-rejects", lambda ns: ns.dot(_a(ns, _STACK), _A33(ns)), want_exc=ValueError,
      xf={k: "array of a 3-D input is a Gauss type here and dot multiplies per point; rank limit until "
             "Phase 9 / U" for k in _RANK})
_case("lin/solve-vector", lambda ns: ns.solve(_A33(ns), _X3(ns)))
_case("lin/solve-column", lambda ns: ns.solve(_A33(ns), _a(ns, _ramp(3).reshape(3, 1))))
_case("lin/solve-two-columns", lambda ns: ns.solve(_A33(ns), _a(ns, np.arange(6.0).reshape(3, 2))))
_case("lin/solve-strided-row", lambda ns: ns.solve(_A33(ns), _A33(ns)[0]))
_case("lin/solve-0d-rhs", lambda ns: ns.solve(_A33(ns), _Z0(ns)), exc_ok=(ValueError,))
_case("lin/solve-wrong-rows", lambda ns: ns.solve(_A33(ns), _a(ns, _ramp(4))))
_case("lin/solve-singular", lambda ns: ns.solve(_a(ns, np.ones((3, 3))), _X3(ns)))
_case("lin/solve-non-square", lambda ns: ns.solve(_A34(ns), _X3(ns)))
_case("lin/solve-non-square-column-rhs", lambda ns: ns.solve(_A34(ns), _a(ns, _ramp(3).reshape(3, 1))))
_case("lin/solve-wide-matrix", lambda ns: ns.solve(_a(ns, M34.T), _a(ns, _ramp(4).reshape(4, 1))))
_case("lin/solve-1d-matrix", lambda ns: ns.solve(_X3(ns), _X3(ns)))
_case("lin/solve-stacked-vector", lambda ns: ns.solve(_a(ns, _STACK), _X3(ns)), xf=_STACK_XF)
_case("lin/solve-stacked-matrices", lambda ns: ns.solve(_a(ns, _STACK), _a(ns, _STACK_B)), xf=_STACK_XF)
_case("lin/solve-stacked-broadcast-b", lambda ns: ns.solve(_a(ns, _STACK), _a(ns, _STACK_B[0])),
      xf=_STACK_XF)
_case("lin/inv-matrix", lambda ns: ns.inv(_A33(ns)))
_case("lin/inv-1x1", lambda ns: ns.inv(_a(ns, [[4.0]])))
_case("lin/inv-empty", lambda ns: ns.inv(_a(ns, np.zeros((0, 0)))))
_case("lin/inv-vector", lambda ns: ns.inv(_X4(ns)))
_case("lin/inv-0d", lambda ns: ns.inv(_Z0(ns)), want_exc=LINALG_ERROR)
_case("lin/inv-non-square", lambda ns: ns.inv(_A34(ns)))
_case("lin/inv-singular", lambda ns: ns.inv(_a(ns, np.ones((3, 3)))))
_case("lin/inv-stacked", lambda ns: ns.inv(_a(ns, _STACK)), xf=_STACK_XF)
_case("lin/det-matrix", lambda ns: ns.det(_A33(ns)))
_case("lin/det-1x1", lambda ns: ns.det(_a(ns, [[4.0]])))
_case("lin/det-2x2", lambda ns: ns.det(_a(ns, [[1.0, 2.0], [3.0, 4.0]])))
_case("lin/det-4x4", lambda ns: ns.det(_a(ns, HILB4)))
_case("lin/det-empty", lambda ns: ns.det(_a(ns, np.zeros((0, 0)))))
_case("lin/det-vector", lambda ns: ns.det(_X4(ns)))
_case("lin/det-0d", lambda ns: ns.det(_Z0(ns)), want_exc=LINALG_ERROR)
_case("lin/det-non-square", lambda ns: ns.det(_A34(ns)))
_case("lin/det-singular-n4-default-raises", lambda ns: ns.det(_a(ns, SING4)), want_exc=LINALG_ERROR,
      xf={"real": "real det is a plain real determinant: a singular matrix has det 0, no error (NumPy's "
                  "det); singular='error' is the OTI default (PLAN-ndarray.md, det semantics)"})
_DET_DEFAULT_XF = {
    "real": "real det is a plain real determinant: a singular matrix has det 0, no error (NumPy's det); "
            "singular='error' is the OTI default (PLAN-ndarray.md, det semantics)"}
_DET_EXACT_XF = {"sparse": "singular= is a dense 7c option (Phase 9 for sparse)",
                 "semisparse": "singular= arrives through Phase U",
                 "real": "singular= is an OTI option; real det has none"}
_SING1 = np.zeros((1, 1))
_SING2 = np.array([[1.0, 2.0], [2.0, 4.0]])
for _n, _mat in ((1, _SING1), (2, _SING2), (3, SING3)):
    _case("lin/det-singular-n%d-default-raises" % _n, lambda ns, m=_mat: ns.det(_a(ns, m)),
          want_exc=LINALG_ERROR, xf=_DET_DEFAULT_XF)
    _case("lin/det-singular-n%d-error-mode-raises" % _n, lambda ns, m=_mat: ns.det(
        _a(ns, m), singular="error"), want_exc=LINALG_ERROR, xf=_DET_EXACT_XF)
_case("lin/det-singular-exact-n1", lambda ns: ns.det(_a(ns, _SING1)) if ns.is_np else ns.det(
    _a(ns, _SING1), singular="exact"), xf=_DET_EXACT_XF)
_case("lin/det-singular-exact-n2", lambda ns: ns.det(_a(ns, _SING2)) if ns.is_np else ns.det(
    _a(ns, _SING2), singular="exact"), xf=_DET_EXACT_XF)
_case("lin/det-5x5", lambda ns: ns.det(_a(ns, np.arange(25.0).reshape(5, 5) ** 1.5 + 3.0 * np.eye(5))))
_case("lin/det-stacked", lambda ns: ns.det(_a(ns, _STACK)), xf=_STACK_XF)
_case("lin/det-singular-exact-n4", lambda ns: ns.det(_a(ns, SING4)) if ns.is_np else ns.det(
    _a(ns, SING4), singular="exact"), xf={"sparse": "singular= is a dense 7c option; sparse gains it in "
                                                    "Phase 9",
                                          "semisparse": "singular= arrives through Phase U (7c's Python "
                                                        "side is written once for dense and semi-sparse)",
                                          "real": "singular= is an OTI option; real det has no OTI part"})
_case("lin/det-singular-exact-n3", lambda ns: ns.det(_a(ns, SING3)) if ns.is_np else ns.det(
    _a(ns, SING3), singular="exact"), xf={"sparse": "singular= is a dense 7c option (Phase 9 for sparse)",
                                          "semisparse": "singular= arrives through Phase U",
                                          "real": "singular= is an OTI option; real det has none"})
_case("lin/det-singular-bad-mode", lambda ns: ns.det(_A33(ns), singular="nonsense"),
      want_exc=ValueError, xf={
          "sparse": "singular= is a dense 7c option (Phase U / 9 elsewhere)",
          "semisparse": "singular= arrives through Phase U", "real": "singular= is an OTI option"})
_case("lin/trunc-dot-1d-1d", lambda ns: np.dot(_ramp(4), _ramp(4)) if ns.is_np else
      ns.trunc_dot(0, _X4(ns), 0, _X4(ns)), xf={"real": "trunc_dot is an OTI contraction (11.3 k6)"})
_case("lin/trunc-dot-matrix-vector", lambda ns: np.dot(M34, _ramp(4)) if ns.is_np else
      ns.trunc_dot(0, _A34(ns), 0, _X4(ns)), xf={"real": "trunc_dot is an OTI contraction (11.3 k6)"})
_case("lin/norm-matrix", lambda ns: ns.norm(_A34(ns)))

# ---- csr (11.3, 11.11) ---------------------------------------------------------------------------------


# ********************************************************************************************************
def _csr(ns):
    """
    Build the 3 x 3 CSR matrix 2 I (+ e1 on the diagonal of the OTI algebras).

    Parameters
    ----------
    ns : object
        Namespace.

    Returns
    -------
    object
        The CSR matrix.
    """

    builder = ns.lil_matrix((3, 3))

    for i in range(3):

        builder[i, i] = 2.0

    # end for

    return builder.tocsr()

# end function
# --------------------------------------------------------------------------------------------------------


_CSR_REF = 2.0 * np.eye(3)
_CSR_NOREAL = {}


# ********************************************************************************************************
def _csr_case(ns, expr):
    """
    Evaluate a CSR expression, taking a NumPy dense matrix as the NumPy reference.

    Parameters
    ----------
    ns : object
        Namespace.
    expr : callable
        ``expr(ns, K)`` with ``K`` the CSR matrix (a NumPy ``2 I`` for the NumPy namespace).

    Returns
    -------
    object
        The result.
    """

    return expr(ns, _CSR_REF if ns.is_np else _csr(ns))

# end function
# --------------------------------------------------------------------------------------------------------


_CSR_SCIPY = {"real": "pyoti.real keeps its SciPy lil / csr matrices unchanged (11.9): a product with a "
                      "dmat is a NumPy array until Phase 9"}
_case("csr/matmul-vector", lambda ns: _csr_case(ns, lambda n, K: K @ _X3(n)), xf=_CSR_SCIPY)
_case("csr/matmul-column", lambda ns: _csr_case(ns, lambda n, K: K @ _a(n, _ramp(3).reshape(3, 1))),
      xf=_CSR_SCIPY)
_case("csr/matmul-numpy-vector", lambda ns: _csr_case(ns, lambda n, K: K @ np.ones(3)), xf=_CSR_NOREAL,
      native=False)
_case("csr/solve-vector", lambda ns: _csr_case(ns, lambda n, K: np.linalg.solve(K, _ramp(3)) if n.is_np
                                               else n.solve(K, _X3(n))), xf=_CSR_NOREAL)
_case("csr/solve-column", lambda ns: _csr_case(ns, lambda n, K: np.linalg.solve(
    K, _ramp(3).reshape(3, 1)) if n.is_np else n.solve(K, _a(n, _ramp(3).reshape(3, 1)))), xf=_CSR_NOREAL)
_case("csr/solve-two-columns", lambda ns: _csr_case(ns, lambda n, K: np.linalg.solve(
    K, np.arange(6.0).reshape(3, 2)) if n.is_np else n.solve(K, _a(n, np.arange(6.0).reshape(3, 2)))),
      xf=_CSR_NOREAL)
_case("csr/real-values", lambda ns: _csr_case(ns, lambda n, K: K if n.is_np else K.real.toarray()),
      xf=_CSR_NOREAL, native=False)

# ---- the registry as pytest parameters -----------------------------------------------------------------


# ********************************************************************************************************
def _params(cids=None, algs=ALGS):
    """
    Build the (case, algebra) parameters, with a strict xfail where the specification allows a gap.

    Parameters
    ----------
    cids : iterable of str, optional
        Case ids (default: every case).
    algs : iterable of str, optional
        Algebras.

    Returns
    -------
    list of _pytest.mark.structures.ParameterSet
        The parameters, ids ``<case>-<algebra>``.
    """

    out = []

    for cid in (cids if cids is not None else list(CASES)):

        for alg in algs:

            reason = CASES[cid].xf.get(alg)
            marks = [pytest.mark.xfail(strict=True, reason=reason)] if reason else []
            out.append(pytest.param(cid, alg, marks=marks, id="%s-%s" % (cid, alg)))

        # end for

    # end for

    return out

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _compare(case, alg, got, want):
    """
    Assert that an algebra outcome matches the NumPy one on kind, shape, ndim, values or exception type.

    Parameters
    ----------
    case : types.SimpleNamespace
        The registered case.
    alg : str
        Algebra name.
    got : types.SimpleNamespace
        Outcome of the algebra.
    want : types.SimpleNamespace
        Outcome of NumPy.
    """

    if want.raised is not None:

        accepted = (want.raised,) + tuple(case.exc_ok or ())
        assert got.raised is not None, (
            "%s: NumPy raises %s but %s returned a %s %s" % (
                case.cid, want.raised.__name__, alg, got.kind, got.shape))
        assert got.raised in accepted, "%s: %s raised %s (%s), expected %s" % (
            case.cid, alg, got.raised.__name__, got.message, [t.__name__ for t in accepted])

        return

    # end if

    assert got.raised is None, "%s: %s raised %s(%s) where NumPy returns %s%s" % (
        case.cid, alg, got.raised.__name__ if got.raised else "", got.message, want.kind, want.shape)
    assert got.kind == want.kind, "%s: result kind %s, NumPy %s" % (case.cid, got.kind, want.kind)

    if want.kind == "array" and case.native:

        assert not got.nd, "%s: %s returned a NumPy array, not an algebra array" % (case.cid, alg)

    # end if

    assert got.shape == want.shape, "%s: shape %s, NumPy %s" % (case.cid, got.shape, want.shape)
    assert len(got.shape) == len(want.shape)

    if want.kind in ("array", "scalar"):

        np.testing.assert_allclose(got.values, want.values, rtol=1e-12, atol=1e-12, equal_nan=True)

    else:

        assert got.values == want.values, "%s: %r != %r" % (case.cid, got.values, want.values)

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Parity with NumPy: type class, shape, ndim, values, exception type
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("cid, alg", _params())
def test_result_matches_numpy(cid, alg):
    """
    Each algebra gives NumPy's result class, shape, ndim and values (or NumPy's exception type).

    Parameters
    ----------
    cid : str
        Case id.
    alg : str
        Algebra name.
    """

    case = CASES[cid]

    _compare(case, alg, _run(case.fn, NSS[alg]), _reference(case))

# end function
# --------------------------------------------------------------------------------------------------------


_ERR_CASES = [cid for cid, case in CASES.items()
              if _reference(case).raised is not None and not case.nocross]


# ********************************************************************************************************
@pytest.mark.parametrize("cid", _ERR_CASES)
def test_error_messages_agree_across_algebras(cid):
    """
    The algebras that raise for a case raise the same message (class and module names normalized).

    Parameters
    ----------
    cid : str
        Case id; NumPy raises for it.
    """

    case = CASES[cid]
    messages = {}

    for alg in ALGS:

        if alg in case.xf:

            continue

        # end if

        out = _run(case.fn, NSS[alg])

        if out.raised is not None:

            messages[alg] = (out.raised.__name__, _norm_msg(out.message))

        # end if

    # end for

    assert len(set(messages.values())) <= 1, "%s: the algebras disagree:\n%s" % (
        cid, "\n".join("  %-10s %s: %s" % (alg, *msg) for alg, msg in messages.items()))

# end function
# --------------------------------------------------------------------------------------------------------


_NPMSG_CASES = [(cid, alg) for cid, case in CASES.items() if case.np_msg for alg in ALGS]


# ********************************************************************************************************
@pytest.mark.parametrize("cid, alg", [pytest.param(cid, alg, id="%s-%s" % (cid, alg))
                                      for cid, alg in _NPMSG_CASES])
def test_error_message_uses_numpy_wording(cid, alg):
    """
    Where NumPy has a wording for the error, every algebra uses it (the message table of ``py``).

    Parameters
    ----------
    cid : str
        Case id.
    alg : str
        Algebra name.
    """

    case = CASES[cid]
    want = _reference(case)
    got = _run(case.fn, NSS[alg])

    assert want.raised is not None and got.raised is not None, cid
    assert _norm_msg(got.message, strict=True) == _norm_msg(want.message, strict=True), (
        "%s: %s says %r, NumPy says %r" % (cid, alg, got.message, want.message))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Random basic keys (11.3), reads and writes, against NumPy on every algebra
# ********************************************************************************************************


# ********************************************************************************************************
def _random_item(rng, n):
    """
    Draw one index item for an axis of extent n: an integer (rarely out of range) or a slice.

    Parameters
    ----------
    rng : random.Random
        Source of randomness.
    n : int
        Axis extent.

    Returns
    -------
    object
        An int or a slice (never with step 0).
    """

    if rng.random() < 0.35:

        spill = 1 if rng.random() < 0.05 else 0

        return rng.randint(-n - spill, n - 1 + spill)

    # end if

    step = rng.choice([1, 1, 2, 3, -1, -2, None])
    low = rng.choice([None, rng.randint(-n - 2, n + 2)])
    high = rng.choice([None, rng.randint(-n - 2, n + 2)])

    return slice(low, high, step)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _random_key(rng, shape, allow_none=False):
    """
    Draw a random basic key for an array of a shape: integers, slices, one ``...``, optional ``None``.

    Parameters
    ----------
    rng : random.Random
        Source of randomness.
    shape : tuple
        Array shape.
    allow_none : bool, optional
        Also draw ``None`` items (dense only).

    Returns
    -------
    object
        A key (a tuple, a slice, an int or ``Ellipsis``).
    """

    ndim = len(shape)

    if rng.random() < 0.3:

        lead = rng.randint(0, ndim - 1)
        trail = rng.randint(0, ndim - 1 - lead)
        items = [_random_item(rng, shape[i]) for i in range(lead)] + [Ellipsis]
        items += [_random_item(rng, shape[ndim - trail + i]) for i in range(trail)]

    else:

        items = [_random_item(rng, n) for n in shape]
        items = items[:rng.randint(1, ndim)]

    # end if

    if allow_none and rng.random() < 0.5:

        items.insert(rng.randint(0, len(items)), None)

    # end if

    return items[0] if len(items) == 1 and rng.random() < 0.5 else tuple(items)

# end function
# --------------------------------------------------------------------------------------------------------


_RNG = random.Random(20261110)
_RANDOM_KEYS_2D = [_random_key(_RNG, (5, 6)) for _ in range(120)]
_RANDOM_KEYS_3D = [_random_key(_RNG, (3, 4, 5), allow_none=True) for _ in range(60)]


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_random_basic_keys_read(alg):
    """
    120 random basic keys on a (5, 6) array: result class, shape, values and exception type equal NumPy's.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    ns = NSS[alg]
    case = types.SimpleNamespace(cid="random-read", exc_ok=None, native=True)
    bad = []

    for key in _RANDOM_KEYS_2D:

        want = _run(lambda n, k=key: _a(n, M56)[k], NP)
        got = _run(lambda n, k=key: _a(n, M56)[k], ns)

        try:

            _compare(case, alg, got, want)

        except AssertionError as ex:

            bad.append("%r: %s" % (key, str(ex).splitlines()[0]))

        # end try

    # end for

    assert not bad, "%d of %d keys differ from NumPy:\n%s" % (len(bad), len(_RANDOM_KEYS_2D),
                                                              "\n".join(bad[:8]))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_random_basic_keys_write(alg):
    """
    120 random basic keys on a (5, 6) array: ``A[key] = value`` with a scalar and with a broadcasting
    array leaves NumPy's array (or raises NumPy's exception type).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    ns = NSS[alg]
    case = types.SimpleNamespace(cid="random-write", exc_ok=None, native=True)
    bad = []

    for index, key in enumerate(_RANDOM_KEYS_2D):

        shape = M56[key].shape if _run(lambda n, k=key: M56[k], NP).raised is None else ()
        value = 7.5 if index % 2 == 0 or not shape else (np.arange(float(shape[-1])) + 1.0)

        def write(n, k=key, v=value):
            target = _a(n, M56)
            target[k] = _a(n, v) if isinstance(v, np.ndarray) else v
            return target
        # end function

        try:

            _compare(case, alg, _run(write, ns), _run(write, NP))

        except AssertionError as ex:

            bad.append("%r: %s" % (key, str(ex).splitlines()[0]))

        # end try

    # end for

    assert not bad, "%d of %d keys differ from NumPy:\n%s" % (len(bad), len(_RANDOM_KEYS_2D),
                                                              "\n".join(bad[:8]))

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [pytest.param(alg, marks=[] if alg == "dense" else [
    pytest.mark.xfail(strict=True, reason=_RANK[alg])]) for alg in ALGS])
def test_random_basic_keys_3d_with_none(alg):
    """
    60 random keys (integers, slices, ``...``, ``None``) on a (3, 4, 5) array equal NumPy's result.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    data = np.arange(60.0).reshape(3, 4, 5) + 1.0
    case = types.SimpleNamespace(cid="random-3d", exc_ok=None, native=True)

    for key in _RANDOM_KEYS_3D:

        _compare(case, alg, _run(lambda n, k=key: _a(n, data)[k], NSS[alg]),
                 _run(lambda n, k=key: _a(n, data)[k], NP))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# View or copy (contracts 11.4)
# ********************************************************************************************************

# What a write through the result does to the parent, by operation and algebra.
_VIEW_OPS = {
    "A[0]": lambda A: (A[0], lambda r: r.__setitem__(0, 42.0), lambda A: A[0, 0]),
    "A[0:2]": lambda A: (A[0:2], lambda r: r.__setitem__((0, 0), 42.0), lambda A: A[0, 0]),
    "A.T": lambda A: (A.T, lambda r: r.__setitem__((0, 1), 42.0), lambda A: A[1, 0]),
    "A[:, 1].reshape((3, 1))": lambda A: (A[:, 1].reshape((3, 1)), lambda r: r.__setitem__((0, 0), 42.0),
                                          lambda A: A[0, 1]),
    "A[:, 1]": lambda A: (A[:, 1], lambda r: r.__setitem__(0, 42.0), lambda A: A[0, 1]),
    "A[::-1]": lambda A: (A[::-1], lambda r: r.__setitem__((0, 0), 42.0), lambda A: A[2, 0]),
    "A.copy()": lambda A: (A.copy(), lambda r: r.__setitem__((0, 0), 42.0), lambda A: A[0, 0]),
}
_VIEW_EXPECT = {
    "dense": {"A[0]": "view", "A[0:2]": "view", "A.T": "view", "A[:, 1].reshape((3, 1))": "view",
              "A[:, 1]": "view", "A[::-1]": "view", "A.copy()": "copy"},
    "sparse": {op: "copy" for op in _VIEW_OPS},
    "semisparse": {op: "copy" for op in _VIEW_OPS},
    # dmat sits on ndarr_t since W3: basic keys and .T are views, reshape copies (11.4 table).
    "real": {"A[0]": "view", "A[0:2]": "view", "A.T": "view", "A[:, 1].reshape((3, 1))": "copy",
             "A[:, 1]": "view", "A[::-1]": "view", "A.copy()": "copy"},
}
_VIEW_PHASE8 = {op: "view" for op in _VIEW_OPS if op != "A.copy()"}


# ********************************************************************************************************
def _write_reaches_parent(alg, op):
    """
    Write 42 through the result of an operation and report whether the parent changed.

    Parameters
    ----------
    alg : str
        Algebra name.
    op : str
        Key of ``_VIEW_OPS``.

    Returns
    -------
    str
        ``'view'`` when the parent changed, ``'copy'`` otherwise.
    """

    A = _a(NSS[alg], M34)
    result, write, probe = _VIEW_OPS[op](A)

    write(result)
    changed = float(_real_of(probe(A))) == 42.0

    return "view" if changed else "copy"

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg, op", [(alg, op) for alg in ALGS for op in _VIEW_OPS])
def test_view_or_copy_matches_the_table(alg, op):
    """
    Writing through a slice, ``.T`` or ``reshape`` reaches the parent exactly where 11.4 says it does.

    Semi-sparse copies until Phase 8 (A2): its rows flip to views there, and the rows of
    ``test_semisparse_views_after_phase_8`` (strict xfail) say so.

    Parameters
    ----------
    alg : str
        Algebra name.
    op : str
        Operation key.
    """

    assert _write_reaches_parent(alg, op) == _VIEW_EXPECT[alg][op], "%s %s" % (alg, op)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("op", [pytest.param(op, marks=pytest.mark.xfail(
    strict=True, reason="semi-sparse slices, .T and reshape are views from Phase 8 (A2); copies in 7b"))
    for op in _VIEW_PHASE8])
def test_semisparse_views_after_phase_8(op):
    """
    From Phase 8, semi-sparse ``oarrss`` slices, ``.T`` and ``reshape`` are views as dense's are (A2).

    Parameters
    ----------
    op : str
        Operation key.
    """

    assert _write_reaches_parent("semisparse", op) == "view"

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_chained_assignment_rule_s3(alg):
    """
    ``A[1:3][0] = v`` reaches ``A`` exactly where the first subscript returns a view (S3).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    A = _a(NSS[alg], M34)
    A[0:2][0] = 42.0
    expect = _VIEW_EXPECT[alg]["A[0:2]"]

    assert (float(_real_of(A[0, 0])) == 42.0) == (expect == "view")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_view_of_view_and_scalar_copy(alg):
    """
    A scalar read is always a copy; a view of a view (dense, ``dmat``) still reaches the root.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    A = _a(NSS[alg], M34)
    scalar = A[0, 0]
    A[0, 0] = 5.0

    assert float(_real_of(scalar)) == 1.0
    assert float(_real_of(A[0, 0])) == 5.0

    view = A[0:2][1:]
    view[0, 1] = 77.0
    reached = float(_real_of(A[1, 1])) == 77.0

    assert reached == (_VIEW_EXPECT[alg]["A[0:2]"] == "view")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Read-only exports (11.11) and the writable path
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", OTI_ALGS)
def test_real_export_is_read_only(alg):
    """
    ``.real`` is read-only in every OTI algebra, for 0-D, 1-D and 2-D arrays (A4).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    for data in (M34, _ramp(4), np.array(2.5)):

        exported = _a(NSS[alg], data).real

        assert isinstance(exported, np.ndarray)
        assert not exported.flags.writeable, "%s .real of shape %s is writable" % (alg, exported.shape)

        with pytest.raises(ValueError, match="read-only"):

            exported[(0,) * exported.ndim] = 1.0

        # end with

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", OTI_ALGS)
def test_real_export_memory_sharing(alg):
    """
    ``.real`` shares memory with the array in dense and semi-sparse (views), not in sparse (a copy).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    A = _a(NSS[alg], M34)
    shares = bool(np.shares_memory(A.real, A.real))

    assert shares == (alg != "sparse")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_dmat_to_numpy_is_a_writable_view():
    """
    The exception of A4: ``dmat.to_numpy()`` is a writable view, and a write reaches the ``dmat``.
    """

    D = _a(NSS["real"], M34)
    view = D.to_numpy()

    assert view.flags.writeable and np.shares_memory(view, D.to_numpy())
    view[0, 0] = 42.0

    assert float(D[0, 0]) == 42.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("dense", "semisparse"))
def test_get_block_is_read_only_unless_asked(alg):
    """
    ``get_block(d)`` is a read-only view; ``get_block(d, writeable=True)`` a writable one that reaches
    the array.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    A = _a(NSS[alg], M34)
    block = A.get_block(0)

    assert not block.flags.writeable
    assert np.shares_memory(block, A.real)

    with pytest.raises(ValueError, match="read-only"):

        block[0, 0] = 1.0

    # end with

    del block
    writable = A.get_block(0, writeable=True)
    writable[0, 0] = 99.0

    assert float(_real_of(A[0, 0])) == 99.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("sparse", "real"))
def test_get_block_is_dense_and_semisparse_only(alg):
    """
    ``get_block`` exists for the SoA layouts only (the table of 11.4 marks the others n/a).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    assert not hasattr(_a(NSS[alg], M34), "get_block")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _csr_with_pattern(alg):
    """
    Build the 3 x 3 CSR matrix 2 I of an OTI algebra.

    Parameters
    ----------
    alg : str
        Algebra name.

    Returns
    -------
    object
        The CSR matrix.
    """

    return _csr(NSS[alg])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", OTI_ALGS)
def test_csr_real_is_read_only_with_truthful_flags(alg):
    """
    ``csr_matrix.real`` is a read-only SciPy matrix in every OTI algebra, with truthful canonical flags;
    in-place SciPy operations raise.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    K = _csr_with_pattern(alg)
    R = K.real

    assert not R.data.flags.writeable
    assert R.has_sorted_indices and R.has_canonical_format

    with pytest.raises(ValueError, match="read-only"):

        R.eliminate_zeros()

    # end with

    with pytest.raises(ValueError, match="read-only"):

        R.data[0] = 1.0

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", OTI_ALGS)
def test_csr_get_real_writeable_reaches_the_matrix_where_it_shares(alg):
    """
    ``get_real(writeable=True)`` is writable; its writes reach the OTI matrix in dense and semi-sparse
    and not in sparse (a writable copy, 11.4 / 11.11).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    K = _csr_with_pattern(alg)
    writable = K.get_real(writeable=True)

    assert writable.data.flags.writeable
    writable.data[0] = 42.0

    assert (float(K.real.data[0]) == 42.0) == (alg != "sparse")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Growth with live views and exports (11.6), reservations (11.7)
# ********************************************************************************************************

_GROWTH_PHRASE = "live block views"
# live holder -> algebras whose growth is refused (the others grow and keep working)
_GROWTH_REFUSED = {
    "A[0]": {"dense"},
    "A.T": {"dense"},
    "A.real": {"dense", "semisparse"},
    "get_block": {"dense", "semisparse"},
    "nothing": set(),
}


# ********************************************************************************************************
def _hold(A, holder):
    """
    Create the live view or export of a holder kind.

    Parameters
    ----------
    A : object
        The array.
    holder : str
        Key of ``_GROWTH_REFUSED``.

    Returns
    -------
    object
        The live object (or None).
    """

    if holder == "A[0]":

        return A[0]

    if holder == "A.T":

        return A.T

    if holder == "A.real":

        return A.real

    if holder == "get_block":

        return A.get_block(0)

    return None

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg, holder", [(alg, holder) for alg in OTI_ALGS for holder in _GROWTH_REFUSED
                                         if not (alg == "sparse" and holder == "get_block")])
def test_growth_with_live_views_follows_g1(alg, holder):
    """
    Raising the truncation order of a root raises ``BufferError`` while a view or export is alive, in the
    algebras whose views are tracked (dense, semi-sparse exports), and succeeds elsewhere (G1, G3).

    Parameters
    ----------
    alg : str
        Algebra name.
    holder : str
        Kind of live view or export.
    """

    ns = NSS[alg]
    A = _a(ns, M34)
    live = _hold(A, holder)  # noqa: F841 - alive on purpose

    if alg in _GROWTH_REFUSED[holder]:

        with pytest.raises(BufferError, match=_GROWTH_PHRASE):

            A[0, 0] = ns.e(5, order=2)

        # end with

    else:

        A[0, 0] = ns.e(5, order=2)

        assert float(_real_of(A[0, 0])) == 0.0

    # end if

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_growth_refusal_message_is_the_same_in_dense_and_semisparse():
    """
    Rule G2: dense and semi-sparse refuse growth with the same message, which names the remedy.
    """

    texts = []

    for alg in ("dense", "semisparse"):

        ns = NSS[alg]
        A = _a(ns, M34)
        live = A.real  # noqa: F841

        with pytest.raises(BufferError) as info:

            A[0, 0] = ns.e(5, order=2)

        # end with

        texts.append(str(info.value))

    # end for

    # the remedy names each algebra's own reserve() keyword (nbases= in dense, bases= in semi-sparse)
    stem = "cannot grow an array with live block views or exports; size it first with A.reserve("

    assert texts[0].startswith(stem) and texts[1].startswith(stem), texts
    assert texts[0].split("or create it with")[1] == texts[1].split("or create it with")[1]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("dense",))
def test_writing_through_a_view_never_grows(alg):
    """
    Rule G1.2: a value that does not fit the shared layout raises ``BufferError`` through a view; a
    value that fits reaches the root.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    ns = NSS[alg]
    A = ns.zeros((2, 3), nbases=2, order=1)
    row = A[0]
    row[0] = ns.e(1)

    assert float(_real_of(A[0, 0])) == 0.0

    with pytest.raises(BufferError, match=_GROWTH_PHRASE):

        row[1] = ns.e(5, order=2)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_semisparse_view_through_slice_grows_a_copy_until_phase_8():
    """
    Semi-sparse slices are copies in 7b: growing the root with a slice alive succeeds (the slice is not a
    tracked view).
    """

    ns = NSS["semisparse"]
    A = _a(ns, M34)
    row = A[0]
    A[1, 1] = ns.e(5, order=2)

    assert float(_real_of(row[0])) == 1.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_semisparse_views_refuse_growth_after_phase_8():
    """
    From Phase 8 a live semi-sparse slice blocks growth as dense's does (A2, G3).
    """

    pytest.xfail("semi-sparse slices become tracked views in Phase 8 (A2)")

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_reservations_follow_a1():
    """
    Decision A1: dense ``nbases=K`` reserves the layout; semi-sparse ``nbases=`` is a capacity hint and
    ``bases=`` reserves labels; ``bases=`` in dense sets ``nact = max(label)``; ``nbases=0`` reserves
    nothing; scalar creators ignore ``nbases=``.
    """

    assert dn.zeros((2, 3), nbases=4, order=2).active_bases == (1, 2, 3, 4)
    assert dn.zeros((2, 3), nbases=0, order=2).active_bases == ()
    assert dn.zeros((2, 2), bases=[1, 3]).active_bases == (1, 2, 3)
    assert ss.zeros((2, 3), nbases=4, order=2).active_bases == ()
    assert tuple(ss.zeros((2, 2), bases=[1, 3]).active_bases) == (1, 3)
    assert dn.e(1, nbases=5).get_active_bases() in ((1,), [1])

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_reserve_grows_immediately_in_dense_and_semisparse():
    """
    Rule G4: ``reserve`` grows the layout at once (dense ``nbases=``, semi-sparse ``bases=``) and makes
    later assignment fit even with a live view.
    """

    A = dn.zeros((2, 3))
    A.reserve(nbases=3, order=2)
    row = A[0]
    row[0] = dn.e(3, order=2)

    assert A.active_bases == (1, 2, 3)

    B = ss.zeros((2, 3))
    B.reserve(bases=[1, 2, 3], order=2)

    assert tuple(B.active_bases) == (1, 2, 3)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def test_reservation_over_the_budget_is_a_memory_error():
    """
    A hint too large for the byte budget raises ``MemoryError`` before allocating (A1).
    """

    with pytest.raises(MemoryError):

        dn.zeros((2, 2), nbases=1000, order=5)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Protocols: bool, nrows / ncols, str / repr
# ********************************************************************************************************


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_bool_of_an_array_is_its_length(alg):
    """
    ``bool(A)`` is ``len(A) > 0``: an empty array is false, a non-empty array true (11.3 rule I2).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    assert bool(NSS[alg].zeros((0,))) is False
    assert bool(_a(NSS[alg], M34)) is True

# end function
# --------------------------------------------------------------------------------------------------------


_WARNING_ARRAYS = {"vector": _ramp(4), "matrix": M34, "scalar": np.array(2.5)}


# ********************************************************************************************************
def _deprecation_text(alg, attr, data):
    """
    Return the category and message of the warning raised by reading ``nrows`` or ``ncols``.

    Parameters
    ----------
    alg : str
        Algebra name.
    attr : str
        ``'nrows'`` or ``'ncols'``.
    data : array_like
        Real values of the array.

    Returns
    -------
    tuple
        ``(value, category name, message)``; the category is None when nothing was warned.
    """

    A = _a(NSS[alg], data)

    with warnings.catch_warnings(record=True) as caught:

        warnings.simplefilter("always")
        value = getattr(A, attr)

    # end with

    if not caught:

        return value, None, ""

    # end if

    return value, caught[0].category.__name__, str(caught[0].message)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("attr", ("nrows", "ncols"))
@pytest.mark.parametrize("kind", tuple(_WARNING_ARRAYS))
def test_nrows_ncols_warn_with_a_deprecation_naming_shape(alg, attr, kind):
    """
    ``nrows`` / ``ncols`` keep their 1.x values and raise a ``DeprecationWarning`` that names ``shape``.

    Parameters
    ----------
    alg : str
        Algebra name.
    attr : str
        Attribute.
    kind : str
        Array kind key.
    """

    data = _WARNING_ARRAYS[kind]
    value, category, message = _deprecation_text(alg, attr, data)
    expected = {"vector": {"nrows": 4, "ncols": 1}, "matrix": {"nrows": 3, "ncols": 4},
                "scalar": {"nrows": 1, "ncols": 1}}[kind][attr]

    assert value == expected
    assert category == "DeprecationWarning"
    assert "shape" in message and attr in message

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("attr", ("nrows", "ncols"))
def test_nrows_ncols_warning_wording_is_one_text(attr):
    """
    One deprecation wording in every algebra (the message names the algebra-independent replacement).

    Parameters
    ----------
    attr : str
        Attribute.
    """

    texts = {alg: _deprecation_text(alg, attr, M34)[2] for alg in ALGS}

    assert len(set(texts.values())) == 1, "wordings differ: %r" % texts

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", [pytest.param(alg, marks=[] if alg == "dense" else [
    pytest.mark.xfail(strict=True, reason=_RANK[alg])]) for alg in ALGS])
def test_nrows_ncols_of_a_3d_array(alg):
    """
    ``nrows`` / ``ncols`` raise ``AttributeError`` for ndim > 2 (dense only; the rest cannot build one).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    with pytest.raises(AttributeError, match="shape"):

        with warnings.catch_warnings():

            warnings.simplefilter("ignore")
            NSS[alg].zeros((2, 3, 4)).nrows

        # end with

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("dense", "sparse", "semisparse"))
@pytest.mark.parametrize("shape", ((4,), (3, 4), ()), ids=("1d", "2d", "0d"))
def test_str_and_repr_start_with_the_class_name(alg, shape):
    """
    ``repr`` and ``str`` of a non-empty OTI array begin with the array's own class name (a ``matso<`` for
    an ``omat`` is a bug).

    Parameters
    ----------
    alg : str
        Algebra name.
    shape : tuple
        Array shape.
    """

    A = _shaped(NSS[alg], shape, 1.0)
    name = type(A).__name__

    assert repr(A).startswith(name), repr(A)[:40]
    assert str(A).startswith(name), str(A)[:40]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("dense", "sparse", "semisparse"))
def test_str_of_an_empty_array_has_no_phantom_column(alg):
    """
    ``str`` of an empty ``(0,)`` array lists no ``Column 0`` entry and uses the array's class name.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    A = NSS[alg].zeros((0,))

    assert str(A).startswith(type(A).__name__), str(A)[:40]
    assert "Column 0" not in str(A)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# The OTI parts agree across the OTI algebras (real, first-order and cross terms of two bases)
# ********************************************************************************************************

_RNG_OTI = np.random.default_rng(5)
_OTI_BASE = _RNG_OTI.standard_normal((3, 3)) + 4.0 * np.eye(3)
_OTI_P1 = _RNG_OTI.standard_normal((3, 3))
_OTI_P2 = _RNG_OTI.standard_normal((3, 3))


# ********************************************************************************************************
def _oti_matrix(alg):
    """
    Build the same order-2 OTI matrix (two bases) in an OTI algebra.

    Parameters
    ----------
    alg : str
        Algebra name.

    Returns
    -------
    object
        The matrix.
    """

    m = MODS[alg]

    return m.array(_OTI_BASE) + m.e(1, order=2) * m.array(_OTI_P1) + m.e(2, order=2) * m.array(_OTI_P2)

# end function
# --------------------------------------------------------------------------------------------------------


_OTI_OPS = {
    "inv": lambda m, A, x: m.inv(A),
    "det": lambda m, A, x: m.det(A),
    "matmul": lambda m, A, x: m.matmul(A, A),
    "dot-vector": lambda m, A, x: m.dot(A, x),
    "solve-vector": lambda m, A, x: m.solve(A, x),
    "transpose": lambda m, A, x: A.T,
    "mul-elementwise": lambda m, A, x: A * A,
    "div-elementwise": lambda m, A, x: A / (A + 10.0),
    "neg": lambda m, A, x: -A,
    "slice": lambda m, A, x: A[1:, ::2],
    "row": lambda m, A, x: A[1],
    "scalar-element": lambda m, A, x: A[-1, 0],
    "reshape": lambda m, A, x: A.reshape(9),
    "norm": lambda m, A, x: m.norm(A),
    "dot-product": lambda m, A, x: m.dot_product(A, A),
    "scalar-times-array": lambda m, A, x: A[0, 0] * A,
    "sqrt": lambda m, A, x: m.sqrt(A * A + 1.0),
}


# ********************************************************************************************************
def _oti_parts(res):
    """
    Return the real, first-order and cross-term parts of a result as NumPy arrays.

    Parameters
    ----------
    res : object
        OTI array or scalar of two bases.

    Returns
    -------
    list of numpy.ndarray
        Real part, ``get_im(1)``, ``get_im(2)`` and ``get_im([1, 2])``.
    """

    return [np.asarray(res.real, dtype=float), np.asarray(res.get_im(1), dtype=float),
            np.asarray(res.get_im(2), dtype=float), np.asarray(res.get_im([1, 2]), dtype=float)]

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("sparse", "semisparse"))
@pytest.mark.parametrize("op", tuple(_OTI_OPS))
def test_oti_parts_agree_with_dense(op, alg):
    """
    Real, first-order and cross terms of an operation on one order-2 matrix are the same in dense, sparse
    and semi-sparse (dense is the reference), with equal shapes.

    Parameters
    ----------
    op : str
        Key of ``_OTI_OPS``.
    alg : str
        Algebra under test.
    """

    x = np.arange(3.0) + 1.0
    want = _oti_parts(_OTI_OPS[op](dn, _oti_matrix("dense"), dn.array(x)))
    got = _oti_parts(_OTI_OPS[op](MODS[alg], _oti_matrix(alg), MODS[alg].array(x)))

    for index, (g, w) in enumerate(zip(got, want)):

        assert g.shape == w.shape, "%s part %d: shape %s, dense %s" % (op, index, g.shape, w.shape)
        np.testing.assert_allclose(g, w, rtol=1e-10, atol=1e-12)

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", OTI_ALGS)
def test_assignment_of_a_higher_order_value_grows_the_root(alg):
    """
    Assigning an order-2, two-base value into a plain zero array keeps every derivative of the value
    (11.6 rule G1.1) in every OTI algebra.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    m = MODS[alg]
    A = m.zeros((2, 2))
    A[0, 1] = m.e(1, order=2) * m.e(2, order=2) + 3.0
    parts = _oti_parts(A)

    assert float(parts[0][0, 1]) == 3.0
    assert float(parts[3][0, 1]) == 1.0
    assert A.order == 2

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("dense", "semisparse"))
def test_out_into_a_root_with_a_live_export_raises_buffer_error(alg):
    """
    Rule G1.3: ``out=`` that would raise the layout of a root with a live export raises
    ``BufferError``; without the export it grows the root.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    m = MODS[alg]
    left = m.zeros(3) + m.e(1, order=2)
    holder = m.zeros(3)
    exported = holder.real  # noqa: F841 - alive on purpose

    with pytest.raises(BufferError, match=_GROWTH_PHRASE):

        m.sum(left, left, out=holder)

    # end with

    del exported
    m.sum(left, left, out=holder)

    assert float(holder.get_im(1)[0]) == 2.0

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ("dense", "semisparse"))
def test_reserve_with_a_live_view_raises_buffer_error(alg):
    """
    Rule G4: ``reserve`` raises ``BufferError`` while an export is alive.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    A = _a(NSS[alg], M34)
    exported = A.real  # noqa: F841 - alive on purpose

    with pytest.raises(BufferError, match=_GROWTH_PHRASE):

        if alg == "dense":

            A.reserve(nbases=3, order=2)

        else:

            A.reserve(bases=[1, 2, 3], order=2)

        # end if

    # end with

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# 7c: batched linear algebra against NumPy and against a per-matrix loop (dense)
# ********************************************************************************************************

# ********************************************************************************************************
def _oti_stack(n_batch, n, seed):
    """
    Build a stack of well-conditioned matrices with an OTI perturbation, and the same as a list.

    Parameters
    ----------
    n_batch : int
        Number of matrices.
    n : int
        Matrix size.
    seed : int
        Random seed.

    Returns
    -------
    tuple
        ``(stack, singles, numpy stack)``: the stacked ``omat``, the list of 2-D ``omat``, the real data.
    """

    rng = np.random.default_rng(seed)
    data = rng.standard_normal((n_batch, n, n)) + 4.0 * np.eye(n)
    pattern = rng.standard_normal((n_batch, n, n))
    stack = dn.array(data) + dn.e(1) * dn.array(pattern)
    singles = [dn.array(data[i]) + dn.e(1) * dn.array(pattern[i]) for i in range(n_batch)]

    return stack, singles, data

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
def _same_parts(got, want):
    """
    Assert two dense arrays have equal real and first-order parts.

    Parameters
    ----------
    got : object
        Array or scalar.
    want : object
        Array or scalar.
    """

    np.testing.assert_allclose(_real_of(got), _real_of(want), rtol=1e-12, atol=1e-12)
    np.testing.assert_allclose(np.asarray(got.get_im(1)), np.asarray(want.get_im(1)), rtol=1e-10,
                               atol=1e-12)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("function", ("matmul", "solve"))
@pytest.mark.parametrize("n_batch, n", [(3, 2), (4, 3), (2, 5)])
def test_batched_dense_equals_a_per_matrix_loop_and_numpy(function, n_batch, n):
    """
    ``matmul`` / ``solve`` of a stacked dense array equal the loop over its matrices (real and
    first-order parts) and NumPy on the real part (``inv`` / ``det`` are the next test).

    Parameters
    ----------
    function : str
        Linear algebra function.
    n_batch : int
        Number of matrices in the stack.
    n : int
        Matrix size.
    """

    stack, singles, data = _oti_stack(n_batch, n, 1000 * n + n_batch)
    rhs = np.arange(float(n_batch * n * 2)).reshape(n_batch, n, 2) + 1.0
    rhs_oti = dn.array(rhs)
    batched = {"matmul": lambda: dn.matmul(stack, stack), "solve": lambda: dn.solve(stack, rhs_oti)}
    single = {"matmul": lambda i: dn.matmul(singles[i], singles[i]),
              "solve": lambda i: dn.solve(singles[i], dn.array(rhs[i]))}
    got = batched[function]()
    loop = [single[function](i) for i in range(n_batch)]
    ref = {"matmul": np.matmul(data, data), "solve": np.linalg.solve(data, rhs)}[function]

    np.testing.assert_allclose(_real_of(got), ref, rtol=1e-10, atol=1e-10)

    for i in range(n_batch):

        _same_parts(got[i], loop[i])

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("function", ("inv", "det"))
@pytest.mark.parametrize("n_batch, n", [(3, 2), (4, 3), (2, 5)])
def test_batched_inv_det_equal_a_per_matrix_loop_and_numpy(function, n_batch, n):
    """
    Stacked ``inv`` / ``det`` of a dense array equal the per-matrix loop and NumPy (7c).

    Parameters
    ----------
    function : str
        ``'inv'`` or ``'det'``.
    n_batch : int
        Number of matrices in the stack.
    n : int
        Matrix size.
    """

    stack, singles, data = _oti_stack(n_batch, n, 1000 * n + n_batch)
    func = getattr(dn, function)
    ref = getattr(np.linalg, function)(data)
    got = func(stack)

    np.testing.assert_allclose(_real_of(got), ref, rtol=1e-10, atol=1e-10)

    for i in range(n_batch):

        _same_parts(got[i], func(singles[i]))

    # end for

# end function
# --------------------------------------------------------------------------------------------------------



# ********************************************************************************************************
def test_stacked_det_of_a_singular_member_reports_the_status():
    """
    ``det`` of a stack with one exactly singular member (n = 4) raises ``LinAlgError`` as the loop over
    the members would (7c).
    """

    regular = dn.det(dn.array(np.stack([HILB4, HILB4 * 2.0])))

    assert tuple(regular.shape) == (2,)
    stack = dn.array(np.stack([HILB4, SING4, HILB4 * 2.0]))

    with pytest.raises(LINALG_ERROR):

        dn.det(stack)

    # end with

# end function
# --------------------------------------------------------------------------------------------------------



# ********************************************************************************************************
def test_singular_exact_det_of_diag_e1_one_is_e1():
    """
    ``det(diag(e1, 1), singular='exact')`` is ``e1`` (a determinant is a polynomial in the entries; 7c).
    """

    A = dn.zeros((2, 2), nbases=1, order=1)
    A[0, 0] = dn.e(1)
    A[1, 1] = 1.0
    res = dn.det(A, singular="exact")

    assert float(res.real) == 0.0
    assert float(np.ravel(res.get_im(1))[0]) == 1.0

# end function
# --------------------------------------------------------------------------------------------------------



# ********************************************************************************************************
def test_singular_default_raises_linalg_error_for_n_ge_4():
    """
    The default ``singular='error'`` raises ``LinAlgError`` for an exactly singular real part at n >= 4,
    in every OTI algebra that implements ``det`` through LU (dense, semi-sparse and sparse).
    """

    for alg in OTI_ALGS:

        with pytest.raises(LINALG_ERROR):

            NSS[alg].det(_a(NSS[alg], SING4))

        # end with

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_dot_of_1d_operands_and_column_idiom(alg):
    """
    11.3 rule I3: ``dot`` of 1-D operands is a scalar; ``dot(x.T, y)`` on columns is ``(1, 1)``.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    ns = NSS[alg]
    x = _a(ns, _ramp(3))
    c = _a(ns, _ramp(3).reshape(3, 1))

    assert _shape_of(ns.dot(x, x)) == ()
    assert _shape_of(ns.dot(c.T, c)) == (1, 1)
    assert _shape_of(ns.dot(c, c.T)) == (3, 3)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_solve_shapes_follow_numpy_two(alg):
    """
    ``solve`` with a 1-D right-hand side gives a 1-D result and with a column a column (contracts 11.3).

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    ns = NSS[alg]

    assert _shape_of(ns.solve(_a(ns, SQ3), _a(ns, _ramp(3)))) == (3,)
    assert _shape_of(ns.solve(_a(ns, SQ3), _a(ns, _ramp(3).reshape(3, 1)))) == (3, 1)

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
def test_a_degenerate_linear_algebra_call_does_not_end_the_process(alg):
    """
    A non-square or 0-D ``inv`` / ``det`` raises in-process (it never ends the interpreter): this test
    surviving the calls is the assertion.

    Parameters
    ----------
    alg : str
        Algebra name.
    """

    ns = NSS[alg]

    for func in (ns.inv, ns.det):

        for data in (_ramp(4), M34, np.array(2.5)):

            with pytest.raises((ValueError, LINALG_ERROR)):

                func(_a(ns, data))

            # end with

        # end for

    # end for

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
# Calls that used to end the interpreter run in a child process
# ********************************************************************************************************


# ********************************************************************************************************
def _isolated(code):
    """
    Run a snippet in a fresh interpreter with the same import path.

    Parameters
    ----------
    code : str
        Python source; it prints its verdict.

    Returns
    -------
    subprocess.CompletedProcess
        The finished process.
    """

    env = dict(os.environ, PYTHONPATH=os.pathsep.join(path for path in sys.path if path))

    return subprocess.run([sys.executable, "-c", code], capture_output=True, text=True, env=env,
                          timeout=300, check=False)

# end function
# --------------------------------------------------------------------------------------------------------


_EXIT_SNIPPETS = {
    "dot_product-size-mismatch": "alg.dot_product(alg.array(np.arange(4.0)), alg.array(np.arange(3.0)))",
    "dot-mismatch": "alg.dot(alg.zeros((3, 4)), alg.zeros((3, 4)))",
    "solve-mismatch": "alg.solve(alg.eye(3), alg.zeros(4))",
    "inv-non-square": "alg.inv(alg.zeros((2, 3)))",
    "det-non-square": "alg.det(alg.zeros((2, 3)))",
    "inv-1d": "alg.inv(alg.zeros(4))",
    "det-1d": "alg.det(alg.zeros(4))",
    "matmul-mismatch": "alg.matmul(alg.zeros((3, 4)), alg.zeros(3))",
    "assign-wrong-shape": "alg.zeros((3, 4)).__setitem__(0, alg.zeros(3))",
    "elementwise-mismatch": "alg.zeros((3, 4)) + alg.zeros((4, 3))",
    "reshape-bad": "alg.zeros(4).reshape((3, 2))",
}
_EXIT_CACHE = {}


# ********************************************************************************************************
def _exit_results(alg):
    """
    Run every snippet of ``_EXIT_SNIPPETS`` for an algebra, in child processes, once.

    A snippet that ends the interpreter ends its child: it is recorded as ``'EXITED <status>'`` and the
    snippets after it run in a new child.

    Parameters
    ----------
    alg : str
        Algebra name.

    Returns
    -------
    dict
        Snippet name to ``'RAISED <type>'``, ``'RETURNED'`` or ``'EXITED <status>'``.
    """

    if alg in _EXIT_CACHE:

        return _EXIT_CACHE[alg]

    # end if

    verdict = {}
    pending = list(_EXIT_SNIPPETS)

    while pending:

        lines = ["import numpy as np, pyoti.%s as alg" % alg]

        for name in pending:

            lines += ["print('BEGIN %s', flush=True)" % name, "try:", "    %s" % _EXIT_SNIPPETS[name],
                      "    print('RETURNED', flush=True)", "except Exception as ex:",
                      "    print('RAISED', type(ex).__name__, flush=True)"]

        # end for

        done = _isolated("\n".join(lines))
        current = None

        for line in done.stdout.splitlines():

            if line.startswith("BEGIN "):

                current = line.split()[1]

            elif current is not None and (line.startswith("RAISED") or line == "RETURNED"):

                verdict[current] = line
                current = None

            # end if

        # end for

        if current is None:

            break

        # end if

        verdict[current] = "EXITED %d" % done.returncode
        pending = pending[pending.index(current) + 1:]

    # end while

    _EXIT_CACHE[alg] = verdict

    return verdict

# end function
# --------------------------------------------------------------------------------------------------------


# ********************************************************************************************************
@pytest.mark.parametrize("alg", ALGS)
@pytest.mark.parametrize("name", tuple(_EXIT_SNIPPETS))
def test_a_shape_error_raises_and_does_not_end_the_process(alg, name):
    """
    Calls with bad shapes raise a Python exception: they never print a message and end the interpreter
    (the C ``exit`` paths of the real and sparse libraries, Phase 9).

    Parameters
    ----------
    alg : str
        Algebra name.
    name : str
        Key of ``_EXIT_SNIPPETS``.
    """

    verdict = _exit_results(alg)[name]

    assert verdict.startswith("RAISED"), "%s %s: %s" % (alg, name, verdict)

# end function
# --------------------------------------------------------------------------------------------------------
