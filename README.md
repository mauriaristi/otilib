# OTIlib

<p align="center">
An open-source library for Order Truncated Imaginary (OTI) Numbers.<br>
An algebra for efficient high-order differentiation with respect to multiple variables.
</p>

<p align="center">
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPLv3-blue.svg" alt="License: GPL v3"></a>
  <a href="https://anaconda.org/mauriaristi/pyoti"><img src="https://anaconda.org/mauriaristi/pyoti/badges/version.svg" alt="Conda Version"></a>
  <a href="https://mauriaristi.github.io/otilib/"><img src="https://img.shields.io/badge/docs-online-brightgreen.svg" alt="Documentation"></a>
  <a href="https://github.com/mauriaristi/otilib/actions/workflows/build_and_upload_conda.yaml"><img src="https://github.com/mauriaristi/otilib/actions/workflows/build_and_upload_conda.yaml/badge.svg" alt="Conda Build"></a>
</p>

Useful links:

* [Changelog](CHANGELOG.md)
* [Documentation](https://mauriaristi.github.io/otilib/) (work in progress)
* Additional theory, references, lecture notes, and publications on Hypercomplex-based Automatic Differentiation: [HYPAD](https://ceid.utsa.edu/HYPAD/)

---

## Overview

**OTIlib** implements Order Truncated Imaginary (OTI) numbers, a hypercomplex algebra that computes exact high-order derivatives with respect to many variables in a single evaluation. An OTI number stores a real value alongside imaginary coefficients carrying derivative information up to a chosen truncation order. Arithmetic and supported mathematical functions propagate these coefficients through your calculation.

You write your program once using OTI numbers in place of real numbers, and the library returns the function value together with coefficients that contain its first, higher-order, and mixed partial derivatives up to the chosen order.

OTI numbers generalize Dual numbers. A Dual number $a + b\epsilon$ with $\epsilon^2 = 0$ carries only a single first derivative with respect to one variable. An OTI number introduces one imaginary unit $\epsilon_1, \ldots, \epsilon_m$ per variable and truncates products only above a chosen order, so terms such as $\epsilon_1^5$ or $\epsilon_1^2 \epsilon_2$ survive and hold the corresponding high-order and mixed derivatives.

The project began in 2016, when OTI numbers were developed in the PhD thesis ["Order Truncated Imaginary Algebra for Computation of Multivariable High-Order Derivatives in Finite Element Analysis"](https://www.proquest.com/docview/2749270507/) at Universidad EAFIT, Medellín, Colombia.

### Quick Example

```python
import pyoti as oti  # default (pyoti.dense); swap with pyoti.semisparse or pyoti.sparse

x = 0.5 + oti.e(1, order=3)      # x = 0.5, perturbed along variable 1, up to order 3
y = 2.0 + oti.e(2, order=3)      # y = 2.0, perturbed along variable 2
f = oti.sin(x * y)

print(f"f(0.5, 2.0) : {f.real}")                 #  0.8414709848078965
print(f"d^2f/ dx dy : {f.get_deriv([1, 2])}")    # -0.30116867893975674
print(f"d^3f/ dx^3  : {f.get_deriv([1, 1, 1])}") # -4.322418446945118
```

Key conventions:

* **`get_im` vs. `get_deriv`**: imaginary coefficients store Taylor coefficients ($\frac{1}{k!}\frac{\partial^k f}{\partial x^k}$, read via `get_im`); `get_deriv` multiplies by the appropriate factorial factor to return the exact partial derivative.
* **1-based variable indexing**: `oti.e(1)` is the first variable; `[1, 2]` requests $\frac{\partial^2}{\partial x_1 \partial x_2}$, and `[1, 1, 1]` requests $\frac{\partial^3}{\partial x_1^3}$.
* **Order propagation**: binary operations take the maximum truncation order of their operands.

---

## Capabilities & Languages

OTIlib implements the OTI algebra in a **C core** and exposes it to **Python** via Cython as `pyoti` (with NumPy and SciPy integration). **Fortran** support provides generated fixed-size OTI types, a limited first-order sparse type, layout-mirrored static `cwrap` arrays, and the `oti_real_ndarray` module; it does not yet expose the full dynamic C API to Fortran applications. The C core calls BLAS/LAPACK directly through C wrappers (`src/c/core/lapack.c`, supporting OpenBLAS, Accelerate `$NEWLAPACK`, MKL, and BLIS).

Across the dynamic implementations (`full.{dense,semisparse,sparse}` and `diagonal.{dense,semisparse}`), `pyoti` provides:

* **Scalars**: arithmetic (`+`, `-`, `*`, `/`, powers) between OTI numbers and real numbers.
* **Elementary functions**: `sin`, `cos`, `tan`, `asin`, `acos`, `atan`, `sinh`, `cosh`, `tanh`, `asinh`, `acosh`, `atanh`, `exp`, `log`, `log10`, `logb`, `sqrt`, `cbrt`, `pow`, `erf`, `abs`.
* **Arrays and matrices**: n-D arrays (up to 31 element dimensions in `dense`, `semisparse`, `diagonal`, and `static`), NumPy indexing and broadcasting, elementwise operations and functions, matrix product, dot product, transpose, norm, and slicing.
* **Dense linear algebra**: Tier-1 (`solve`, `inv`, `det`, `lu_factor`, `lu_solve`), which factor the real part once with LAPACK and reuse that factorization for every derivative direction, plus Tier-2 residual-lifting decompositions (`eigh`, `geigh`, `qr`, `svd`, `lstsq`, `eigsh`) in the dynamic SoA algebras.
* **Derivative access**: read and write individual imaginary coefficients and derivatives (`get_im`, `get_deriv`, `set_im`, `extract_im`, `extract_deriv`, `get_all_derivs`, ...), and truncate or raise order.
* **Utilities**: unified Taylor series evaluation (`rom_eval` for scalars and arrays at real or OTI points), `interp1d`, `moving_average`, and truncated products/subtractions.
* **Binary I/O**: `save` and `read` for OTI arrays (and scalars in `dense`, `semisparse`, and `diagonal`). Version 2.0 writes v2 files for full types (still reading v1 files) and uses the `'OTG'` v1 format for diagonal types.
* **Finite elements**: Gauss-point OTI types, OTI sparse matrices (`lil_matrix`, `csr_matrix`) with a sparse linear solver (SciPy SuperLU by default; `spilu`, UMFPACK, and CHOLMOD optionally), and `pyoti.fem` (meshes via GMSH, 1D/2D/3D Lagrange elements, numerical integration, and assembly) for computing derivatives of FEM solutions with respect to material, load, or geometry parameters (see `examples/python/fem_twc.py --algebra diagonal-semisparse|diagonal-dense`).

The `static` array classes (`omatmXnY`) subclass `pyoti.dense.omat`, sharing its n-D shapes, NumPy indexing, views, read-only exports, broadcasting, linear algebra, and `'OTD'` v2 `save`/`read` over compile-time-known `(m, n)`.

Selected CPU operations support **OpenMP** (default) or a **pthreads** worker-pool backend (`-DOTI_PARALLEL=openmp|pthreads|serial`; `pthreads` and `serial` builds require no OpenMP runtime), while matrix multiplication and dense linear algebra use **BLAS/LAPACK** (whose threading depends on the linked library). Avoid assigning all CPU cores to both the parallel backend and BLAS at the same time (see [Configuration & Performance Tuning](#configuration--performance-tuning)).

The current release does not provide Julia, MATLAB, or Rust bindings, MPI execution, or CUDA, HIP, or Metal backends.

---

## Available Implementations

OTIlib organizes its implementations under `pyoti.full` (full hypercomplex algebras keeping all mixed partial derivatives) and `pyoti.diagonal` (truncated-interaction algebras enforcing $\epsilon_i \epsilon_j = 0$ for $i \neq j$, storing strictly $1 + k m$ coefficients in order-major layout with zero precomputed multiplication tables):

| Implementation | Python module | Storage | Best suited for |
|---|---|---|---|
| **Full Dense** (default) | `pyoti.full.dense` (aliases: `pyoti.dense`, `import pyoti`) | Stores every coefficient over bases $1 \ldots n$; each number carries its own truncation order (up to 150). | General use with a moderate number of consecutively labeled variables. |
| **Full Semi-sparse** | `pyoti.full.semisparse` (alias: `pyoti.semisparse`) | Dense only over the bases the number actually uses (base labels up to 65535). | Problems with a handful to ~100 parameters at moderate order (e.g., FEM and CFD models), or sparse/high base labels. |
| **Full Sparse** | `pyoti.full.sparse` (alias: `pyoti.sparse`) | Stores only nonzero imaginary directions. | Many variables where each result depends on only a few of them. |
| **Diagonal Dense** | `pyoti.diagonal.dense` | Pure powers over implicit bases $1 \ldots n$ (`1 + n * m` slots; no `p_bases` array). | High-order sensitivity sweeps without mixed partials over contiguous variables `1..n`. |
| **Diagonal Semi-sparse** | `pyoti.diagonal.semisparse` | Pure powers over active sorted bases (`1 + k * m` slots; labels up to 65535). | High-order sensitivities without mixed partials over sparse, disjoint, or high-label variables. |
| **Static** | `pyoti.static.onumm<M>n<N>` | Fixed number of bases `M` and fixed order `N`, generated at compile time. | Small, fixed problems where speed matters most. |

### Diagonal OTI Example

```python
import numpy as np
import pyoti.diagonal.semisparse as ds  # or pyoti.diagonal.dense

x = 0.5 + ds.e(1, order=4)
y = 2.0 + ds.e(2, order=4)
f = ds.sin(x * y)

print(f.get_deriv([1, 1, 1, 1]))  # 13.463535756926 (exact: 16 * sin(1.0))
print(f.get_deriv([1, 2]))        # 0.0 (cross-term e_1 * e_2 truncated to 0)

f_full = f.to_dense()             # lossless embedding into pyoti.full.dense
```

Notes on choosing and mixing implementations:

* **Shared Python API & aliases**: `pyoti.{dense,semisparse,sparse}` are backward-compatible aliases to `pyoti.full.{dense,semisparse,sparse}` (same compiled extension modules, no duplication). `pyoti.diagonal` exposes submodules only (`dense`, `semisparse`). Scripts written for one dynamic algebra generally run unchanged with the others.
* **Array memory layouts**: `full.dense` (`omat` / `arro`), `full.semisparse` (`oarrss` / `arrss`), `diagonal.dense` (`domat` / `arrdo`), and `diagonal.semisparse` (`oarrdss` / `arrdss`) provide both structure-of-arrays (SoA) and array-of-structures (AoS) matrices with closed-form conversions to and from `full.sparse` (`matso`); `sparse` provides AoS matrices (`matso`).
* **High base labels**: because dense modules cover `1..nact`, `full.dense.e(100, order=4)` allocates $\binom{104}{4} \approx 4.6\text{M}$ coefficients and `diagonal.dense.e(100, order=4)` allocates $401$, whereas `diagonal.semisparse.e(100, order=4)` stores only the single active basis `100` ($5$ coefficients).
* **Binary file formats**: `save`/`read` files are implementation-specific (`full.dense`, `full.semisparse`, `full.sparse`, and diagonal `'OTG'` v1 formats are not interchangeable; diagonal semi-sparse and diagonal dense share `'OTG'` v1 with distinct subtype bytes).

The **static** implementation ships with the following pre-generated `(m, n)` combinations:

* 1 basis: orders 1, 2, 3, 4, 10, 20, and 30 (`onumm1n1` ... `onumm1n30`).
* 2 bases: orders 1 to 4 (`onumm2n1` ... `onumm2n4`).
* 3 bases: orders 1 to 4 (`onumm3n1` ... `onumm3n4`).
* 10 bases: orders 1 and 2 (`onumm10n1`, `onumm10n2`).

Additional static combinations can be generated with the `pyoti.cmod_writer` (`pyoti.cmod_writer.writer(...)`) and `pyoti.fmod_writer` modules included in the library.

---

## Installation

### Quick Install (Conda)

Pre-built conda packages are published for **Linux (`linux-64`)**, **macOS Apple Silicon (`osx-arm64`)**, and **Windows (`win-64`)**.

Make sure Conda is installed (e.g., [Miniforge](https://github.com/conda-forge/miniforge) or [Anaconda](https://www.anaconda.com/download)), then create an environment:

```bash
conda create -n pyoti-env -c conda-forge mauriaristi::pyoti --solver rattler
conda activate pyoti-env
```

* Installs dependencies from `conda-forge` and `pyoti` from the `mauriaristi` channel.
* Uses the `rattler` solver because the default solver can hang during environment resolution. If `rattler` is not installed in your base conda environment yet, install it first with `conda install -n base -c conda-forge conda-rattler-solver`.

---

## Building from Source

OTIlib has been tested on:

* **Linux** (Ubuntu, CentOS, Rocky Linux)
* **macOS** (Apple Silicon and Intel; tested on macOS 26 Tahoe)
* **Windows** (Windows 11), natively with conda-forge's MinGW-w64 GCC/gfortran (see [Native Windows](#native-windows)) or under [WSL](https://learn.microsoft.com/en-us/windows/wsl/)

For additional details, see the [installation guide](https://mauriaristi.github.io/otilib/installation.html).

### Linux and macOS

1. Clone the repository and create the build environment from [environment.yml](environment.yml):

   ```bash
   git clone https://github.com/mauriaristi/otilib.git
   cd otilib
   conda env create -f environment.yml --solver rattler
   conda activate pyoti
   ```

   > **macOS notes:**
   > * OpenMP support expects Homebrew `libomp` (`/opt/homebrew/opt/libomp`) and `gfortran` (`brew install libomp gcc`).
   > * If Homebrew `flang` is also installed, CMake 4 may select `flang` over `gfortran` and fail Accelerate detection; pass `-DCMAKE_Fortran_COMPILER=gfortran` on a fresh configure.

2. Configure and build with CMake:

   ```bash
   cmake -S . -B build
   cmake --build build -j 8
   ```

3. Make the built `pyoti` package importable from your environment by adding a `.pth` file (works across all conda versions without needing `conda-build`):

   ```bash
   python -c "import os, pathlib, sysconfig; pathlib.Path(sysconfig.get_paths()['purelib'], 'pyoti-dev.pth').write_text(os.path.abspath('build'))"
   ```

   *(Alternatively, if `conda-build` is installed, you can run `cd build && conda develop .`.)*

### Native Windows

Use [environment-win.yml](environment-win.yml) (conda-forge only, so the MinGW-w64 UCRT toolchain matches Python's C runtime; MSVC is not supported). From an **Anaconda PowerShell Prompt** at the repository root:

```powershell
conda env create -f environment-win.yml
conda activate pyoti
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc `
  -DCMAKE_Fortran_COMPILER=x86_64-w64-mingw32-gfortran `
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ `
  -DCMAKE_PREFIX_PATH="$env:CONDA_PREFIX\Library"
cmake --build build -j 8
```

Register `build/` in the environment with a `.pth` file:

```powershell
python -c "import sysconfig, pathlib; pathlib.Path(sysconfig.get_paths()['purelib'], 'pyoti-dev.pth').write_text(r'$PWD\build')"
```

Use the prefixed compiler names, the `MinGW Makefiles` generator (not Ninja), and a short path to the repository (the MinGW linker cannot open paths over 260 characters).

### Verifying the Build (Running Tests)

From the repository root with the `pyoti` environment active:

```bash
# Native C, Fortran, and C++ tests
ctest --test-dir build --output-on-failure

# Python test suite
pytest tests/python -q
```

### Requirements

#### C and Fortran Core

* C99 compiler (`stdlib.h`, `math.h`) and Fortran compiler (`gfortran` for the Fortran modules `otistatic`, `otifsparse`, and `oti_real_ndarray`; C BLAS/LAPACK calls go through C wrappers directly)
* CMake >= 3.22
* LP64 (32-bit integer) BLAS / LAPACK library:
  * **Conda**: `libblas` and `liblapack` (included in `environment.yml` and `environment-win.yml`; on Windows, CMake generates MinGW import libraries automatically).
  * **Linux**: `liblapack-dev` or `libopenblas-dev` from the system package manager.
  * **macOS**: Apple Accelerate (`cmake -S . -B build -DOTI_BLA_VENDOR=Apple`).

#### Python (`pyoti`)

* Python 3.13
* `numpy >= 2.1, < 3`
* `scipy`
* `cython >= 3.0`, `cmake >= 3.22`, and BLAS/LAPACK (compilation only)

Optional packages for full Finite Element (`pyoti.fem`) and sparse-solver support:

* `pyvista` and `vtk < 9.4` (PyVista compatibility)
* `gmsh` and `python-gmsh`
* `scikit-umfpack` (optional accelerator for `solver='umfpack'`; requires a NumPy 2-compatible build)
* `scikit-sparse < 0.5` (optional accelerator for `solver='cholesky'`; requires a NumPy 2-compatible build)

---

## Configuration & Performance Tuning

### CMake Build Options

| Option | Default | Description |
|---|---|---|
| `-DOTI_BLA_VENDOR=<vendor>` | `""` (auto) | Passed to `FindLAPACK` as `BLA_VENDOR` (e.g., `Apple`, `OpenBLAS`, `Generic`, `Intel10_64lp`). |
| `-DOTI_PARALLEL=openmp\|pthreads\|serial` | `""` (auto from `USE_OPENMP`) | Parallel execution backend. `pthreads` and `serial` require no OpenMP runtime. |
| `-DUSE_OPENMP=ON\|OFF` | `ON` | Enable or disable OpenMP when `OTI_PARALLEL` is unset. |
| `-DOTI_SHARED_LIB=ON\|OFF` | `ON` | Build `liboti` as a shared library (required for shared Python extension state). |
| `-DOTI_BUILD_PYTHON=ON\|OFF` | `ON` | Build the `pyoti` Cython extensions (`GENERATE_CYTHON_OTI` still honored as a fallback default). |
| `-DOTI_BUILD_EXAMPLES=ON\|OFF` | `ON` | Build C and Fortran example binaries. |
| `-DBUILD_TESTING=ON\|OFF` | `ON` | Build the native C/Fortran/C++ test suite. |
| `-DOTI_BUILD_BENCH=ON\|OFF` | `OFF` | Build C benchmarks in `tools/bench`. |

### Runtime Environment Variables

| Variable | Description |
|---|---|
| `OMP_NUM_THREADS` | Number of OpenMP threads for elementwise array operations, stacked linear algebra, and a single large `matmul` (its bases in `diagonal`, its result columns in `full.{dense,semisparse}`). |
| `OPENBLAS_NUM_THREADS` / `MKL_NUM_THREADS` / `VECLIB_MAXIMUM_THREADS` | BLAS/LAPACK threads (depending on the linked vendor) for matrix products and linear algebra. Avoid setting both OpenMP and BLAS thread counts to all CPU cores at once. |
| `OTI_DENSE_MAX_MB` | Maximum single-buffer allocation (MiB) allowed by `dense` before raising `MemoryError` (default: system physical memory). |
| `OTI_SS_TABLE_CACHE_MB` | Process-wide memory budget (MiB) for the lazy local product-table cache shared by `semisparse` and `dense` (default: `256`; `0` forces rank fallback). |

---

## Examples & Tutorials

The repository includes runnable scripts and tutorials under [examples/](examples):

* **Python scripts** ([examples/python/](examples/python)): `quick_example.py`, `basic_scalar.py`, `basic_array.py`, `basic_diagonal.py`, `basic_highorder.py`, `basic_linalg.py`, and the thick-walled-cylinder FEM benchmark `fem_twc.py` (which runs identically across `dense`, `semisparse`, `sparse`, `diagonal-semisparse`, and `diagonal-dense`).
* **Jupyter notebooks** ([examples/notebooks/](examples/notebooks)): `core_tutorial_01.ipynb`, `semisparse_tutorial_01.ipynb`, `diagonal_tutorial_01.ipynb`, `sparse_tutorial_01.ipynb`–`03.ipynb`, and `static_tutorial_01.ipynb`–`02.ipynb`.
* **C examples** ([examples/c/](examples/c)): `basic_scalar.c`, `basic_array.c`, `basic_diagonal.c`.
* **Fortran examples** ([examples/fortran/](examples/fortran)): `basic_scalar.f90`, `ex1_oti_core.f90`, `ex2_sparse_n1.f90`, `ex3_static_m1n2.f90`.

---

## Versioning

OTIlib follows [Semantic Versioning](https://semver.org/spec/v2.0.0.html). The root [VERSION](VERSION) file is the single source of truth: CMake generates the C header, Fortran module, and Python version module from it at configure time, and the conda recipe reads it directly. Notable changes are recorded in [CHANGELOG.md](CHANGELOG.md).

Querying the version from each language:

```c
#include <oti/oti.h>

printf("%s\n", oti_version());        /* version of the linked library */
printf("%s\n", OTI_VERSION_STRING);   /* version of the headers compiled against */

#if OTI_VERSION_NUMBER >= OTI_VERSION_ENCODE(2, 0, 0)
    /* feature available since 2.0.0 */
#endif
```

```fortran
USE oti_version

WRITE(*,*) OTI_VERSION_STRING     ! "2.0.0"
WRITE(*,*) OTI_VERSION_NUMBER     ! 20000
```

```python
import pyoti

pyoti.__version__          # '2.0.0'
pyoti.__version_info__     # (2, 0, 0)
pyoti.core.c_version()     # version of the linked C library
```

For maintainers releasing a new version, update `VERSION` and `CHANGELOG.md` with:

```bash
python tools/bump_version.py minor    # or: major / patch / an explicit X.Y.Z
```

---

## Contributing & Issues

* **Bug reports & feature requests**: open an issue on [GitHub Issues](https://github.com/mauriaristi/otilib/issues) with a minimal reproduction or description of the desired capability.
* **Pull requests**: for larger changes, please open an issue first to discuss the design. Fork the repository, create a feature branch, add tests for new behavior, verify that both `ctest --test-dir build --output-on-failure` and `pytest tests/python -q` pass, and submit a pull request.

---

## Citing OTIlib

If you use OTIlib in academic or scientific work, please cite it using the [CITATION.cff](CITATION.cff) file (or GitHub's **"Cite this repository"** button), or with the BibTeX entry below:

```bibtex
@software{otilib,
  title   = {OTIlib: An Open-Source Library for Order Truncated Imaginary (OTI) Numbers},
  author  = {Aristizabal, Mauricio},
  url     = {https://github.com/mauriaristi/otilib},
  license = {GPL-3.0-or-later},
  keywords = {Order Truncated Imaginary, Hypercomplex Algebras, Automatic Differentiation, Finite Element Analysis}
}
```

---

## License

OTIlib is free software released under the **GNU General Public License v3.0 or later** (GPL-3.0-or-later). See [LICENSE](LICENSE) for full details.
