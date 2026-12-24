"""Tests for pyoti.fem integration with pyoti.diagonal (elm_help + TWC model)."""

import importlib.util
from pathlib import Path

import numpy as np
import pytest

import pyoti.diagonal.semisparse as dg
import pyoti.fem as fem
import pyoti.full.semisparse as ss


def _load_fem_twc():
    script = Path(__file__).resolve().parents[2] / "examples" / "python" / "fem_twc.py"
    spec = importlib.util.spec_from_file_location("fem_twc", script)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def test_fem_set_global_algebra_and_elm_help():
    prev = fem.get_global_algebra()
    try:
        fem.set_global_algebra(dg)
        eh = dg.elm_help()
        assert eh is not None
        assert fem.get_global_algebra() is dg
    finally:
        fem.set_global_algebra(prev)


@pytest.mark.parametrize("perturb_geometry", [False, True])
def test_fem_twc_matches_semisparse_pure_directions(perturb_geometry):
    pytest.importorskip("gmsh")
    twc = _load_fem_twc()
    prev = fem.get_global_algebra()
    try:
        res_dg = twc.run(dg, (4, 4), 2, perturb_geometry=perturb_geometry)
        res_ss = twc.run(ss, (4, 4), 2, perturb_geometry=perturb_geometry)
    finally:
        fem.set_global_algebra(prev)

    ud = res_dg["u"]
    us = res_ss["u"]
    assert ud.shape == us.shape
    assert res_dg["bases"] == res_ss["bases"]

    # Compare real part and every pure direction (order 1..2) to < 1e-11 relative/abs.
    np.testing.assert_allclose(ud.real, us.real, rtol=1e-11, atol=1e-11)
    for b_idx in range(1, len(res_dg["bases"]) + 1):
        for p in (1, 2):
            bd = ud.get_block([[b_idx, p]])
            bs = us.get_block([[b_idx, p]])
            np.testing.assert_allclose(bd, bs, rtol=1e-11, atol=1e-11)
