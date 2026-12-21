"""
Tests for the shared ``liboti`` build and CMake Cython extension layout.

Verifies:
1. ``liboti.dylib`` (macOS) / ``liboti.so`` (Linux) lives inside the ``pyoti`` package.
2. All 24 Cython extensions share one in-process ``liboti`` image (shared globals such as
   ``is_python_error_def``, ``global_test``, and ``oti_version``).
3. ``pyoti.static`` is a proper package and all 17 static modules plus ``pyoti.experimental``
   import cleanly.
4. Dynamic linkage and RPATHs (``@loader_path`` / ``$ORIGIN``) are relocatable, and on macOS
   ``liboti.dylib`` does not link a second OpenMP runtime (``libgomp``).
5. Cross-module ndarray/buffer/export tracking works cleanly across ``real``, ``dense``,
   ``semisparse``, and ``sparse``.
"""

import ctypes
import glob
import importlib
import os
import subprocess
import sys

import numpy as np
import pytest

import pyoti
import pyoti.core as core
import pyoti.dense as dense
import pyoti.diagonal as diagonal
import pyoti.diagonal.dense as diagonal_dense
import pyoti.diagonal.semisparse as diagonal_ss
import pyoti.experimental as experimental
import pyoti.fem as fem
import pyoti.full.dense as full_dense
import pyoti.full.semisparse as full_semisparse
import pyoti.full.sparse as full_sparse
import pyoti.real as real
import pyoti.semisparse as semisparse
import pyoti.sparse as sparse


STATIC_MODULES = [
    "onumm1n1",
    "onumm1n2",
    "onumm1n3",
    "onumm1n4",
    "onumm1n10",
    "onumm1n20",
    "onumm1n30",
    "onumm2n1",
    "onumm2n2",
    "onumm2n3",
    "onumm2n4",
    "onumm3n1",
    "onumm3n2",
    "onumm3n3",
    "onumm3n4",
    "onumm10n1",
    "onumm10n2",
]


def _pyoti_dir():
    return os.path.dirname(os.path.realpath(pyoti.__file__))


def _liboti_name():
    if sys.platform == "darwin":
        return "liboti.dylib"
    if sys.platform == "win32":
        return "liboti.dll"
    return "liboti.so"


def _liboti_path():
    return os.path.join(_pyoti_dir(), _liboti_name())


def test_shared_liboti_present():
    path = _liboti_path()
    assert os.path.isfile(path), f"Expected shared library at {path}"


def test_shared_liboti_globals_are_single_instance():
    lib = ctypes.CDLL(_liboti_path())

    # pyoti.core calls set_python_error_function(&error_function) at import time, and creating
    # another dHelp() later must not clear that handler in the shared liboti image.
    is_py_err = ctypes.c_uint64.in_dll(lib, "is_python_error_def")
    assert is_py_err.value == 1
    _extra = core.dHelp()
    assert is_py_err.value == 1
    del _extra

    lib.oti_version.restype = ctypes.c_char_p
    assert lib.oti_version().decode("utf-8") == pyoti.__version__
    assert core.c_version() == pyoti.__version__

    # Mutating a C global through ctypes must be visible immediately in the same image.
    g_test = ctypes.c_int.in_dll(lib, "global_test")
    prev = g_test.value
    try:
        lib.set_global_test.argtypes = [ctypes.c_int]
        lib.set_global_test(123456)
        assert g_test.value == 123456
    finally:
        lib.set_global_test(prev)


def test_static_package_and_all_modules_import():
    static_pkg = importlib.import_module("pyoti.static")
    assert hasattr(static_pkg, "__file__") and static_pkg.__file__ is not None
    assert static_pkg.__file__.endswith(os.path.join("static", "__init__.py"))

    assert experimental is not None
    assert fem is not None

    for name in STATIC_MODULES:
        mod = importlib.import_module(f"pyoti.static.{name}")
        assert hasattr(mod, name), f"Missing class {name} in pyoti.static.{name}"


def _inspect_macho(path):
    libs = subprocess.check_output(["otool", "-L", path], text=True)
    load = subprocess.check_output(["otool", "-l", path], text=True)
    rpaths = []
    lines = load.splitlines()
    for i, line in enumerate(lines):
        if "cmd LC_RPATH" in line:
            for j in range(i + 1, min(i + 6, len(lines))):
                s = lines[j].strip()
                if s.startswith("path "):
                    rpaths.append(s[len("path "):].split(" (offset ", 1)[0])
                    break
    return libs, rpaths


def _inspect_elf(path):
    ldd_out = subprocess.check_output(["ldd", path], text=True)
    dyn = subprocess.check_output(["readelf", "-d", path], text=True)
    rpaths = []
    for line in dyn.splitlines():
        if "RPATH" in line or "RUNPATH" in line:
            if "[" in line and "]" in line:
                val = line.split("[", 1)[1].rsplit("]", 1)[0]
                rpaths.extend(val.split(":"))
    return ldd_out, rpaths


def test_extension_linkage_and_rpaths():
    pkg_dir = _pyoti_dir()
    ext = "*.pyd" if sys.platform == "win32" else "*.so"
    lib_real = os.path.realpath(_liboti_path())
    top_sos = sorted(
        p for p in glob.glob(os.path.join(pkg_dir, ext))
        if os.path.realpath(p) != lib_real
    )
    full_sos = sorted(glob.glob(os.path.join(pkg_dir, "full", ext)))
    diagonal_sos = sorted(glob.glob(os.path.join(pkg_dir, "diagonal", ext)))
    static_sos = sorted(glob.glob(os.path.join(pkg_dir, "static", ext)))

    # No duplicate algebra extensions at the package root.
    top_names = [os.path.basename(p).split(".", 1)[0] for p in top_sos]
    for moved in ("dense", "semisparse", "sparse", "diagonal"):
        assert moved not in top_names, f"Stale root extension for {moved}: {top_sos}"

    assert len(top_sos) == 4, f"Unexpected top-level extensions: {top_sos}"
    assert len(full_sos) == 3, f"Unexpected full extensions: {full_sos}"
    assert len(diagonal_sos) == 2, f"Unexpected diagonal extensions: {diagonal_sos}"
    assert len(static_sos) == len(STATIC_MODULES), f"Unexpected static extensions: {static_sos}"

    sub_sos = full_sos + diagonal_sos + static_sos
    lib_name = _liboti_name()
    if sys.platform == "darwin":
        expected_top = "@loader_path"
        expected_sub = "@loader_path/.."

        lib_deps, _ = _inspect_macho(_liboti_path())
        assert "libgomp" not in lib_deps, (
            f"liboti.dylib must not link libgomp alongside libomp:\n{lib_deps}"
        )

        for so in top_sos:
            deps, rpaths = _inspect_macho(so)
            assert lib_name in deps, f"{so} does not link {lib_name}:\n{deps}"
            assert expected_top in rpaths, f"{so} missing {expected_top} in rpaths {rpaths}"

        for so in sub_sos:
            deps, rpaths = _inspect_macho(so)
            assert lib_name in deps, f"{so} does not link {lib_name}:\n{deps}"
            assert expected_sub in rpaths, f"{so} missing {expected_sub} in rpaths {rpaths}"
    elif sys.platform.startswith("linux"):
        expected_top = "$ORIGIN"
        expected_sub = "$ORIGIN/.."

        for so in top_sos:
            deps, rpaths = _inspect_elf(so)
            assert lib_name in deps, f"{so} does not link {lib_name}:\n{deps}"
            assert expected_top in rpaths, f"{so} missing {expected_top} in rpaths {rpaths}"

        for so in sub_sos:
            deps, rpaths = _inspect_elf(so)
            assert lib_name in deps, f"{so} does not link {lib_name}:\n{deps}"
            assert expected_sub in rpaths, f"{so} missing {expected_sub} in rpaths {rpaths}"
    else:
        pytest.skip(f"Linkage inspection not implemented for {sys.platform}")


def test_full_and_diagonal_module_aliases():
    assert dense is full_dense
    assert semisparse is full_semisparse
    assert sparse is full_sparse
    assert sys.modules["pyoti.dense"] is full_dense
    assert sys.modules["pyoti.semisparse"] is full_semisparse
    assert sys.modules["pyoti.sparse"] is full_sparse
    assert diagonal.dense is diagonal_dense
    assert diagonal.semisparse is diagonal_ss
    assert not hasattr(diagonal, "dssotinum")


def test_cross_module_exports_and_context():
    # Live read-only .real exports must block growth consistently across dense & semisparse.
    d = dense.array([[1.0, 2.0], [3.0, 4.0]])
    d_real = d.real
    assert not d_real.flags.writeable
    with pytest.raises(BufferError):
        d.set(d + dense.e(1, order=2))
    del d_real

    s = semisparse.array([[1.0, 2.0], [3.0, 4.0]])
    s_real = s.real
    assert not s_real.flags.writeable
    with pytest.raises(BufferError):
        s.set(s + semisparse.e(1, order=2))
    del s_real

    dg = diagonal_ss.array([[1.0, 2.0], [3.0, 4.0]])
    dg_real = dg.real
    assert not dg_real.flags.writeable
    with pytest.raises(BufferError):
        dg.set(dg + diagonal_ss.e(1, order=2))
    del dg_real

    dd = diagonal_dense.array([[1.0, 2.0], [3.0, 4.0]])
    dd_real = dd.real
    assert not dd_real.flags.writeable
    with pytest.raises(BufferError):
        dd.set(dd + diagonal_dense.e(1, order=2))
    del dd_real

    sp = sparse.array([[1.0, 2.0], [3.0, 4.0]])
    sp_real = sp.real
    assert not sp_real.flags.writeable
    np.testing.assert_array_equal(sp_real, [[1.0, 2.0], [3.0, 4.0]])

    rm = real.array([[1.0, 2.0], [3.0, 4.0]])
    np.testing.assert_array_equal(np.asarray(rm), [[1.0, 2.0], [3.0, 4.0]])
