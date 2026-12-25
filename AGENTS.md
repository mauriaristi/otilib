# AGENTS.md

Guidance for AI agents working in this repository.

## Environment & Prerequisites

- **Conda Environment:** `pyoti` (`python=3.13`) defined in `environment.yml`.
- **Solver Gotcha:** Always use the `rattler` solver (`conda env create -f environment.yml --solver rattler` or `conda install --solver rattler`) on macOS arm64; the classic solver hangs/times out.
- **Key Dependency Pins:**
  - `numpy>=2.1,<3`: OTILib's own C-API usage is NumPy-2-compatible (enforced at build time via `NPY_NO_DEPRECATED_API` in `cmake/OTICython.cmake`). The lower bound is `2.1` rather than `2.0` because numpy 2.0.x publishes no Python 3.13 build at all. The optional `solver='umfpack'`/`solver='cholesky'` sparse-solver paths (`scikits.umfpack`, `sksparse`) depend on those upstream packages publishing NumPy-2-compatible builds; the default `solver='SuperLU'` path is unaffected either way.
  - `vtk<9.4`: `pyvista` compatibility (prevents `vtkCapsuleSource` import error with VTK 9.5+).
  - `cython>=3.0`: Cython 3.x is the standard compiler for building extension modules.
  - `scikit-sparse<0.5`: 0.5.0 returns a tuple from `cholesky(A)`, while `sparse/linalg.pxi` expects the
    callable `Factor` of 0.4.x, so `solve(csr, b, solver='cholesky')` fails with `TypeError: 'tuple'
    object is not callable` on 0.5. Supporting the 0.5 API is a later item.
- **OpenMP (macOS):** Requires Homebrew `libomp` at `/opt/homebrew/opt/libomp` and `gfortran` (Homebrew GCC).
- **LAPACK / BLAS (required):** The C core's dense linear algebra (`inv`, `det`, `solve`,
  `lu_factor`, `lu_solve`) links a LAPACK found by CMake's `find_package(LAPACK)` with 32-bit
  integers (LP64). Sources, by platform:
  - conda: `libblas`, `liblapack` (in `environment.yml`; conda-forge's stubs, switchable between
    OpenBLAS, MKL, Accelerate and netlib with `blas=*=<impl>`).
  - Linux system packages: `liblapack-dev` (or `libopenblas-dev`).
  - macOS: Accelerate, part of the OS (`-DOTI_BLA_VENDOR=Apple`).
- **CMake >= 3.22** (`BLA_SIZEOF_INTEGER`).
- **Platforms:** Linux, macOS, and native Windows with conda-forge's MinGW-w64 GCC / gfortran
  (`environment-win.yml`; see "Native Windows" below). MSVC is not supported: the C core uses GCC
  `__atomic` builtins, `unsigned __int128`, pthreads and `void*` arithmetic, and MSVC has no
  Fortran compiler. WSL works too.

### Dependency Availability Check

Before bumping the `python=` / `numpy=` pins, confirm conda-forge publishes builds for every dependency on each target platform. Repeat for `osx-arm64` and `linux-64` via `CONDA_SUBDIR`; when cross-solving `linux-64` from macOS, also set `CONDA_OVERRIDE_GLIBC` (otherwise the missing `__glibc` virtual package makes the solve fail spuriously):

```bash
CONDA_SUBDIR=linux-64 CONDA_OVERRIDE_GLIBC=2.28 \
conda create -n __pintest --solver rattler --dry-run -c conda-forge -c anaconda \
  "python=3.13.*" "numpy>=2.1,<3" scipy "cython>=3.0" pandas make cmake pip pytest ipykernel \
  "conda-forge::vtk<9.4" conda-forge::gmsh conda-forge::python-gmsh conda-forge::pyvista \
  "conda-forge::scikit-sparse<0.5" conda-forge::scikit-umfpack -y
```

## Versioning

The root `VERSION` file (`MAJOR.MINOR.PATCH`) is the **single source of truth** for every language
binding and for packaging. Never hardcode a version anywhere else.

CMake reads `VERSION` at configure time and generates, into the **build tree only**:

| Generated file | Template | Consumers |
|---|---|---|
| `build/include/oti/version.h` | `include/oti/version.h.in` | C, C++, Cython (`c_otilib/version.pxi`) |
| `build/generated/oti_version.f90` | `src/fortran/core/oti_version.f90.in` | Fortran (`USE oti_version`) |
| `build/pyoti/_version.py` | `src/python/pyoti/python/_version.py.in` | `pyoti.__version__` |

`conda/meta.yaml` reads `VERSION` directly through `load_file_regex`.

Rules:

- To bump: `python tools/bump_version.py <major|minor|patch|X.Y.Z>`, then re-run `cmake`. Add the
  changes under the changelog section the script opens.
- Never edit a generated file; edit its `.in` template.
- The generated Fortran `oti_version` module declares **PARAMETERs only**. It is compiled into both
  `otistatic` and `otifsparse` (each emits its own `.mod` into its own module directory); adding a
  procedure there would produce duplicate symbols when both libraries are linked into one binary.
- `oti_version()` (C) and `pyoti.core.c_version()` report the version the *library* was built with,
  while `OTI_VERSION_STRING` and `pyoti.__version__` report the version of the sources the caller
  compiled against. The consistency tests (`test_c_version`, `test_f_version`,
  `tests/python/test_version.py`) exist to catch drift between them.

## Build Workflow

Always activate the `pyoti` environment before running `cmake` or `make` so Python/Cython/NumPy headers are found:

```bash
conda activate pyoti
mkdir -p build && cd build
cmake ..
make
conda develop .
```

### Critical Steps & Gotchas
1. **Direction-helper tables are lazy, in-memory:** `ndirs` and `fulldir` are computed at
   `dhelp_load` (import time); each order's `multtabl` is built the first time a multiplication
   needs it and cached for the rest of the process. Both `dhelp_get_multtabl()` and
   `sshelp_get_pair()` are thread-safe across OpenMP, pthreads, and arbitrary host threads using
   lock-free acquire/release fast paths and `pthread_mutex_t` on cache misses (no
   `#pragma omp critical` remains in `src/c/`).
2. **`conda develop .` (from `build/`):** Links `build/pyoti` to the conda environment site-packages so `import pyoti` works repository-wide.
3. **Shared `liboti` and Cython targets (`cmake/OTICython.cmake`, `oticython`):** By default
   (`OTI_SHARED_LIB=ON`, `OTI_BUILD_PYTHON=ON`), CMake builds a single shared `liboti.{dylib,so}`
   into `build/pyoti/` with `@loader_path` / `$ORIGIN` rpaths so every extension module shares one
   copy of process globals (`__PY_ERROR_OTI_EXIT`, `ndb_tls_arena`, `sshelp`/`dhelp` caches,
   `oti_ctx`, LAPACK provider probe). The 26 Cython extensions (4 top-level `core`/`real`/`fem`/
   `experimental`, 3 `full/{dense,semisparse,sparse}`, 2 `diagonal/{semisparse,dense}`, and 17
   `static/*`) are first-class
   `Python3_add_library(... MODULE WITH_SOABI)` targets built into `build/pyoti/` (and
   `build/pyoti/static/`), with generated `.c` files kept under `build/pyoti_build/cython_gen/`
   (never in the source tree). Use `OTI_BUILD_EXAMPLES=OFF` to skip examples or
   `OTI_SHARED_LIB=OFF` for a static native-only `liboti.a`. Legacy `GENERATE_CYTHON_OTI` is still
   honored as a fallback default when `OTI_BUILD_PYTHON` is not set.
   With `-G Ninja` the Cython modules compile while the Fortran libraries are still building (their
   Cython step has explicit dependencies only, CMake 3.27+); the conda recipe and the Fortran CI
   matrix use it. The Makefile generator also works. Compile each Fortran module in one target per
   module directory: two targets writing the same `.mod` race under `-j`.
4. **Choosing the LAPACK:** `cmake -DOTI_BLA_VENDOR=<vendor> ..` passes `<vendor>` to FindLAPACK
   as `BLA_VENDOR` (`Apple`, `OpenBLAS`, `Generic`, `Intel10_64lp`, ...). Empty (the default)
   uses CMake's search order, which picks the conda OpenBLAS inside the `pyoti` env. The configure
   log prints `LAPACK libraries:` and `LAPACK vendor:`; check them after switching.
   - `Generic` on macOS finds the SDK's `libblas.tbd` (Accelerate) unless
     `-DCMAKE_PREFIX_PATH="$CONDA_PREFIX"` is also given; the conda recipe passes `$PREFIX`.
   - Check the linked library with `otool -L build/pyoti/liboti.dylib` (macOS) or
     `ldd build/pyoti/liboti.so` (Linux).
   - Changing the vendor in an existing `build/` needs a fresh configure (FindLAPACK caches its
     result).
5. **Fortran compiler on macOS:** a fresh configure with CMake 4 picks Homebrew `flang` over
   `gfortran` when both are installed, and FindBLAS's Accelerate check fails under `flang`. Pass
   the compiler explicitly on a new build directory:
   `cmake -DCMAKE_Fortran_COMPILER=gfortran ..`. An existing `build/` keeps the compiler in its
   cache.
6. **Parallel backend (`-DOTI_PARALLEL=openmp|pthreads|serial`, Phase P):** empty (default) follows
   `USE_OPENMP` (OpenMP when found, else serial). `pthreads` and `serial` never search or link
   OpenMP (`libomp`/`libgomp`). In `pthreads` builds, `src/c/core/exec.c` runs a lazily initialized
   bounded-queue worker pool (`OE_POOL_QUEUE_CAP = 64`, caller participates as worker 0, nested
   calls run inline, `pthread_atfork` re-creates the pool in forked children, `atexit` /
   `oti_exec_shutdown()` drains and joins workers cleanly, and init failure falls back to serial).
   `ssoti_ws` registers a `pthread_key_t` destructor matching `dnsm_ws_*`. C concurrency stress
   tests live in `tests/c/test_pthreads.c` (`c_pthreads_test`).
7. **Direction-helper temporaries are lazy too.** `dhelp_load_tmps` allocates only the pointer
   arrays (`_NTMPS_PER_THREAD` slots per OpenMP thread) and slots `0 .. _NUM_EAGER_TMPS-1`;
   `soti_get_rtmp` allocates any other slot on first use via `dhelp_tmp_ensure` (lock-free acquire
   fast path + `dhelp_ensure_tmp` under `pthread_mutex_t`, matching `dhelp_get_multtabl`; no
   `#pragma omp critical` remains in `include/oti/` or `src/c/`). Code that reads
   `dhl.p_dh[o].p_im[n]` / `p_idx[n]` / `p_nnz[n]` directly, without `soti_get_tmp` /
   `soti_get_rtmp`, may only use slots below `_NUM_EAGER_TMPS` (3); raise it if a new direct use
   needs more. Windows does not overcommit, so eager slots cost real memory there (the old eager
   scheme committed ~2.5 GB per thread).
8. **File names are UTF-8.** C code opens, removes and renames files only through `oti_fopen`,
   `oti_remove` and `oti_rename` (`include/oti/core/utils.h`), which use the `_w*` functions on
   Windows; plain `fopen` reads names in the ANSI code page there.

### Native Windows

Toolchain, all from conda-forge (`environment-win.yml`, conda-forge only: the `anaconda` /
`defaults` channels mix C runtimes): MinGW-w64 `gcc`, `gfortran`, `gxx` (UCRT, the same C runtime
as conda's Python), `cmake`, `make`. No Visual Studio, MSYS2 or WSL. From an Anaconda PowerShell
Prompt, at the repository root:

```powershell
conda env create -f environment-win.yml
conda activate pyoti
cmake -S . -B build -G "MinGW Makefiles" `
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc `
  -DCMAKE_Fortran_COMPILER=x86_64-w64-mingw32-gfortran `
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ `
  -DCMAKE_PREFIX_PATH="$env:CONDA_PREFIX\Library"
cmake --build build -j 8
ctest --test-dir build --output-on-failure
python -c "import sysconfig, pathlib; pathlib.Path(sysconfig.get_paths()['purelib'], 'pyoti-dev.pth').write_text(r'$PWD\build')"
python -m pytest tests/python -q
```

Gotchas:

- **Prefixed compiler names** (`x86_64-w64-mingw32-gcc`, ...). With plain `gcc`, CMake reports
  `CMAKE_AR-NOTFOUND`: the unprefixed binutils are not on `PATH`. Naming them also keeps CMake from
  picking Visual Studio's `cl`.
- **`MinGW Makefiles`, not Ninja.** Four Fortran targets emit the same `master_parameters.mod`;
  Ninja refuses ("multiple rules generate ..."), Make tolerates it.
- **Short paths.** Keep the repository at a short path on Windows so MinGW `ld` and CMake object
  directories stay under the 260-character limit.
- **LAPACK import libraries.** conda-forge's `libblas` / `liblapack` ship as DLLs only, and linking
  `ld` straight to the (MKL-forwarding) `liblapack.dll` crashes at load time ("32 bit pseudo
  relocation ... out of range"). `cmake/MinGWImportLibs.cmake` runs `cmake/mingw_implib.py`
  (objdump export table -> `.def` -> `dlltool`) to make `build/implibs/lib{blas,lapack}.dll.a` and
  sets `BLA_VENDOR=Generic`. The switchable BLAS (`blas=*=mkl`, `blas=*=openblas`) keeps working.
  Passing `BLAS_blas_LIBRARY` / `LAPACK_lapack_LIBRARY` skips it.
- **Cython build.** `cmake/OTICython.cmake` builds all 26 extensions as first-class
  `Python3_add_library(... MODULE WITH_SOABI)` targets against shared `liboti` (with
  `WINDOWS_EXPORT_ALL_SYMBOLS` / `-Wl,--export-all-symbols` on Windows).
- **`conda develop` may crash** (`TypeError`) in some base conda installs; the `.pth` file above
  does the same.
- **Runtime DLLs** (`libgomp-1.dll`, `libgcc_s_seh-1.dll`, `libblas.dll`, `liblapack.dll`, MKL) are
  in `%CONDA_PREFIX%\Library\bin`; run with the environment activated.
- **Threads.** With the MKL variant of `liblapack`, BLAS threads are set with `MKL_NUM_THREADS`;
  MKL loads Intel OpenMP alongside `libgomp`, so the "don't nest them" rule matters here.
- **No `RLIMIT_FSIZE` / FIFOs / POSIX permissions** on Windows: the tests that need them skip
  themselves. The C tests that rerun themselves with an environment variable go through
  `tests/c/test_child.h` (`_spawnl` on Windows, `system()` elsewhere).
- MinGW's `off_t` is 32-bit, so the root `CMakeLists.txt` defines `_FILE_OFFSET_BITS=64` under
  `MINGW` (the io modules seek past 2 GiB).
- The first `import pyoti` after a build can take ~20 s (the new `.pyd` files are scanned, e.g. by
  Defender); later imports take well under a second.

## Plan Documents

Design and implementation plans are `PLAN-*.md` files. They are local working documents and are
**not part of the repository**: they are git-ignored or untracked, so a fresh clone does not have
them. References to a `PLAN-*.md` file in this file, in `CHANGELOG.md` or in code comments point to
these local documents and are for context only.

- Active and pending plans live at the repository root.
- When a plan is fully implemented (or superseded), move it to `plans/finished/`. The `plans/`
  folder is listed in `.gitignore`.
- Never commit a plan file, and do not make the build, tests or docs depend on one.

## Architecture & Layout

- `src/c/`: C core implementations (`core/`, `real/`, `full/{dense,semisparse,sparse}/`, `diagonal/{dense,semisparse}/`, `static/`, `fem/`).
- `src/fortran/`: Fortran implementations and wrappers (`core/`, `static/`, `sparse/`, `experimental/`).
- `src/python/pyoti/cython/`: Cython bindings (`core.pyx`, `real.pyx`, `fem.pyx`, `experimental.pyx`, `full/{dense,semisparse,sparse}.pyx`, `diagonal/{dense,semisparse}.pyx`, `static/*.pyx`).
- `src/python/pyoti/python/`: Pure Python modules and code generators (`__init__.py`, `full/`, `diagonal/`, `residual.py`, `whereotilib.py`, `fmod_writer.py`, `cmod_writer.py`). `pyoti/__init__.py` registers `sys.modules` compatibility aliases `pyoti.{dense,semisparse,sparse}` pointing at `pyoti.full.*` (single compiled `.so` per module, no duplicates); `pyoti.diagonal` exposes submodules only (`dense`, `semisparse`).
- `include/oti/`: C/C++ header files (`full/{dense,semisparse,sparse}/`, `diagonal/{dense,semisparse}/`, plus 1-line forwarding headers `include/oti/{dense,semisparse,sparse,diagonal}.h`).
- `build/pyoti/`: Compiled Python package containing `.so` extensions and copied `.py` files.
- **Diagonal (`PLAN-diagonal.md`, archived in `plans/finished/`)**: truncated-interaction OTI algebras
  ($e_i e_j = 0$ for $i \neq j$, pure powers up to truncation order `m`, strictly linear `1 + k * m`
  coefficient slots, zero precomputed multiplication tables, zero `dhelpl_t` except `to_sparse`).
  - `include/oti/core/meta.h` defines `OTI_META_DIAG_DENSE = 2` and `OTI_META_DIAG_BASES = 3`
    (reserving `OTI_META_DIAG_SPARSE = 4`), with `oti_meta_is_diagonal()` / `oti_meta_has_bases()`.
  - **Order-major layout** for both scalar and SoA (`idx(k, p, u) = 1 + (p - 1) * k + u`, `p >= 1`).
  - **Diagonal semi-sparse (`pyoti.diagonal.semisparse`)**: unity TU `src/c/diagonal/semisparse.c`
    (C99, `-ffp-contract=off;-fno-wrapv`; prefixes `dgsm_`, `dgsb_`, `dgsa_`, `dgsf_`, `dgsu_`,
    `dgsr_`, `dgob_`, `dgok_`, `dgoa_`, `dgol_`, `dgot_`, `dgou_`, `dgor_`, `dgaa_`, `dgis_`,
    `dggs_`, `dgcs_`) implementing `dssotinum_t`, `oarrdss_t` (`typedef oarr_t`), `arrdss_t`,
    `feoarrdss_t`, and `lildss_t`/`csrdss_t`.
  - **Diagonal dense (`pyoti.diagonal.dense`)**: unity TU `src/c/diagonal/dense.c` (C99,
    `-ffp-contract=off;-fno-wrapv`) with compact scalar `dotinum_t` (**no `p_bases` field**; implicit
    bases `1..nact`), `arrdo_t`, `feoarrd_t`, `lild_t`/`csrd_t`, and `oarrd_t` (`typedef oarrdss_t`)
    reusing 100% of the shared `oarrdss_*` SoA engine with `meta->kind == OTI_META_DIAG_DENSE`
    (`bases == NULL`).
  - **SIMD & 2-D parallelism**: SoA elementary functions (`src/c/diagonal/semisparse/soa/algebra.c`)
    use tiled element-innermost (`DGOK_TILE_ELEMS = 128`) unit-stride SIMD loops with real parts /
    1-D Taylor tables precomputed once per element (Method B for all `act == 1`, `erf`, explicit
    `feval_taylor`, and small 3-step ODEs; Method A direct ODEs otherwise). Elementwise `axpby`,
    `mul`, `div`, and elementary functions parallelize over a deterministic 2-D `(basis, elem_chunk)`
    grid (`dgoa_par_2d_*`, `OTI_EXEC_CHUNK_ELEMS = 4096`) via `oti_exec_plan` + `oti_parallel_for`,
    giving bit-identical results across thread counts.
  - **One-pass kernels**: `soa/kernels_onepass.c` (prefix `dgk1_`) computes all orders of one basis per
    element for `mul`, `div`, `exp`, `log*`, `sqrt`, `sin`, `cos`, `sinh`, `cosh` at truncation orders
    2..6 (paired sine/cosine 2..5) when the operands are active up to the truncation order; everything
    else uses the general tiled loops. Generated by `python tools/gen_diagonal_kernels.py` (`--check`
    compares; do not edit by hand). Both paths must round in the same order: `test_diagonal_soa.c`
    compares them bit by bit with scalar references.
  - **Array with a real number** (`dgoa_ro_begin` in `soa/algebra.c`): `sum_rO`, `sub_rO`, `mul_rO`, `div_Or`
    and `neg` write the result in one pass, in place when the result is the input and nothing else uses its
    buffer. Strided input is gathered first. `/` stays a division (not a product with `1/val`).
  - **Determinant** (`soa/linalg.c`, `singular='error'`): n = 2, 3 use closed forms on truncated
    polynomials; n >= 4 uses `det0 * exp(L)` with `L` from traces (`dgol_det_log_basis`). `M_q = A0^-1 A_q`
    comes from a product with `A0^-1` only when cond_1(A0) <= `OTI_TANGENT_DET_COND` (300, `oti_tangent_inverse()` in
    `src/c/core/tangent.c`), else from `dgetrs`: at higher condition numbers the product is measurably less accurate when `A_q` is `A0` with
    scaled columns. `singular='exact'` is Bird's algorithm for every n.
  - **Inverse** (`soa/linalg.c`, `dgol_inv_2d`): order by order from the residual `A X - I`. The tangent
    solve is the product `-X_0 r_p`, checked column by column: where `|X_0| |r_p| > DGOL_INV_GROWTH |X_p|`
    (30) the product has cancelled and `dgetrs` solves that column instead. Without the check the residual
    grows with cond(A0) when `A_q` is `A0` with scaled columns; test changes with that case, random `A_q`
    hides it. `solve` and `lu_solve` never form `A0^-1`. The solve, the check and the unrolled products
    for small n (`oti_tangent_mul`: up to 15 on arm64, 8 elsewhere) are in `src/c/core/tangent.c`, shared
    with `full.{dense,semisparse}`.
  - **Matrix product** (`soa/algebra.c`, `dgoa_matmul_2d`): a single 2-D `matmul` may run its bases in
    parallel through `oti_parallel_for_blas` (`dgoa_mmb_chunk`). `dgoa_mmb_plan` keeps the serial path, with
    BLAS's own threads, for small, thin (a dimension below 16) or very large matrices and for few bases;
    Accelerate has its own limits because cores share its matrix units. Both paths must add the products
    in the same order (the tests compare them, see "OpenMP and BLAS" below). Beyond an inner dimension of 512
    OpenBLAS itself rounds differently with 1 and with several threads (seen on arm64), so the inner dimension
    is limited to 512 there (256 in `full`). On x86 the last digits can differ at any size. `tensordot`, exact
    `det` and the matrices of a stack pass `par = 0`. This covers `matmul` only: threading `inv`, `det` or `solve` needs a decision.
  - **Conversions, I/O, FEM, and benchmarks**: closed-form hockey-stick conversions (`sshelp_comb`)
    to/from `full.{dense,semisparse,sparse}` (lossless diagonal -> full embedding; full -> diagonal
    projection); `'OTG'` v1 binary format (`DGIO_SUB_BASES = 1`, `DGIO_SUB_DENSE = 2`, reserved
    `3`); `src/python/pyoti/python/residual.py`; `examples/python/fem_twc.py --algebra
    diagonal-semisparse|diagonal-dense`; `tools/bench_diagonal.py`.
  - **Cython bindings**: `src/python/pyoti/cython/diagonal/{semisparse,dense}.pyx`
    (`# cython: c_api_binop_methods=False`); C declarations `include/pyoti/c_otilib/diagonal*.pxi`
    are generated by `python tools/gen_diagonal_pxi.py` (do not edit by hand).
- **Semi-sparse (`PLAN-semisparse.md`)**: a dense-over-active-bases type, alongside the sparse
  types (`sotinum_t` / `arrso_t`), with conversions both ways.
  - `src/c/semisparse/scalar/`, `src/c/semisparse/soa/`, `src/c/semisparse/array/`: scalar
    (`ssotinum_t`), structure-of-arrays (`oarrss_t`) and array-of-structures (`arrss_t`)
    implementations, unity-included from `src/c/semisparse.c`.
  - `include/oti/semisparse/{scalar,soa,array}/`: their public C headers, aggregated by
    `include/oti/semisparse.h`.
  - `include/oti/core/semisparse.h`: index helpers shared by all three (`sshelp_*`: local/global
    direction numbering, unions, the table-vs-rank product index, the local product-table cache,
    per-thread workspaces), implemented in `src/c/core/semisparse_helper.c`.
  - `src/python/pyoti/cython/semisparse.pyx`: the `pyoti.semisparse` module (scalar, AoS and SoA
    classes, conversions to/from `pyoti.sparse`, direction blocks as NumPy views). Like
    `sparse.pyx`, it is only headers and `include` lines; the code is in
    `src/python/pyoti/cython/semisparse/*.pxi` (`scalar/`, `soa/`, `aos/` hold the class bodies).
  - **Feature parity with `pyoti.sparse` (`PLAN-semisparse-sparse-leveling.md`)**, each area with
    its C source, header, Cython declarations (`include/pyoti/c_otilib/semisparse_<area>.pxi`) and
    module code:
    - order/derivative plumbing, `trunc_dot`/`trunc_sub`/`dot_product`, `rom_eval*`, `interp1d`,
      `moving_average`, `inv_block`: `src/c/semisparse/{scalar,soa}/utils.c`, `semisparse/order.pxi`;
    - save/read: `src/c/semisparse/io/`, `include/oti/semisparse/io/io.h` (the file format is
      documented there), `semisparse/io.pxi`;
    - Gauss-point types `ssotife`/`oarrssfe` (C `feoarrss_t`): `src/c/semisparse/gauss/`,
      `include/oti/semisparse/gauss/gauss.h`, `semisparse/gauss/base.pxi`;
    - FEM element helper `elm_help`: `semisparse/fem/base.pxi`;
    - OTI sparse matrices: `src/c/semisparse/csr/`, `include/oti/semisparse/csr/csr.h` (the
      `lilss_t` hash-table triplet builder behind `lil_matrix`, the `csrss_t` CSR view with values as
      one nnz x 1 `oarrss_t` and int64 `indices`/`indptr`, `csrss_matmul_to`, the block-solve
      right-hand sides `csrss_solve_init`/`csrss_solve_rhs`); Python `csr_matrix`, `lil_matrix` and
      `_csr_solve` in `semisparse/csr/base.pxi`.
  - `examples/python/fem_twc.py`: the thick-walled-cylinder FEM model, `run(algebra, ndivs, order,
    perturb_geometry=False)`; it never branches on the algebra and is the drop-in acceptance test
    of `pyoti.semisparse` against `pyoti.sparse`.
- **Dense (`PLAN-dense-update.md`)**: every number is dense over the global bases 1..nact and carries
  its own truncation order, with the semi-sparse order rules (it replaced the old dense module, which
  read the global truncation order). No bases list, no unions, no remaps.
  - `src/c/dense/`: `scalar/` (`otinum_t`: `memory.c`, `base.c`, `algebra.c`, `functions.c`,
    `utils.c`), `soa/` (`oarr_t`: `base.c`, `kernels.c`, `algebra.c`, `linalg.c`, `utils.c`), `aos/`
    (`arro_t`), `io/`, `gauss/` (`feoarr_t` / `feotinum_t`), `csr/` (`lilo_t` / `csro_t`). They are
    unity-included, in that order, from `src/c/dense.c` into one translation unit, so every static
    helper carries a per-file prefix (`dnsm_`, `dnsb_`, `dnsa_`, `dnsf_`, `dnsu_`, `dnob_`, `dnok_`,
    `dnoa_`, `dnol_`, `dnou_`, `dnaa_`, `dnis_`, `dngs_`, `dncs_`), and later files reuse earlier
    files' statics.
  - `include/oti/dense.h` aggregates `include/oti/dense/{scalar,soa,aos,io,gauss,csr}/*.h`. The
    conventions block at the top of `include/oti/dense/scalar/base.h` (order rules, act_order
    bounds, statuses, maximum order, aliasing, workspace, the exceptions to "never exit()") applies
    to the whole dense API. The old `include/oti/core/dense.h`, `src/c/core/dense_helper.c` and
    `dhelp_dense_mult` are gone.
  - Shared index helpers: the semi-sparse `sshelp_*` of `include/oti/core/semisparse.h` (order
    offsets, ranks, `sshelp_get_pair`, the local product-table cache), used as they are.
  - `src/python/pyoti/cython/dense.pyx`: the `pyoti.dense` module. As with `sparse.pyx` and
    `semisparse.pyx` it is only headers and `include` lines; the code is in
    `src/python/pyoti/cython/dense/*.pxi`:
    - `utils`, `binary`, `creators`, `algebra`, `math`, `linalg`, `order`, `io`;
    - `scalar/`, `soa/`, `aos/` class bodies: `otinum`, `omat`, `arro`;
    - `gauss/` (`otife`, `omatfe`), `csr/` (`csr_matrix`, `lil_matrix`, `_csr_solve`), `fem/`
      (`elm_help`).
    `include/pyoti/dense.pxd` declares the classes. The C declarations
    `include/pyoti/c_otilib/dense{,_utils,_io,_gauss,_csr}.pxi` are generated from the headers by
    `python tools/gen_dense_pxi.py include include/pyoti/c_otilib`; do not edit them by hand.
  - `pyoti.fem.set_global_algebra(pyoti.dense)` works (it probes `elm_help()`,
    `zeros((2, 2), nip=2)` and `zero(nip=2)`), and `examples/python/fem_twc.py --algebra dense` runs
    the TWC model.
- **ndarray kernels and Python producers (`PLAN-ndarray.md`).**
  - Per-array metadata goes in the control block's extra zone (`nd_alloc_extra`), never in a separate
    allocation. Arrays created and released inside one call use `ND_ALLOC_SCRATCH` and are released on
    the allocating thread before returning. They cannot be exported (`OTI_ERR_BUSY`).
  - 2-D C structs (`dmat`, `matso`) carry a logical shape `_lk` (0: 2-D, 1: 1-D stored
    n x 1, 2: 0-D stored 1 x 1). The key parser is `pyoti.real.key2d` (`real/ndarray/key2d.pxi`).
    `'OTI'` v2 lives in `sparse/array/io_v2.pxi`; the C `arrso_save` / `arrso_read` are frozen and
    unused from Python.
  - The messages of bad keys, shapes and operations of `pyoti.dense`, `sparse`, `semisparse` and `real`
    come from one table, `real/ndarray/messages.pxi` (`_ndmsg(key, *args)`, NumPy's wording, shapes
    printed as NumPy prints them), included by all four `.pyx`. Add a message there; never write a text
    inline in a `raise`. `dmat.T` is a view; `transpose(D)` is a copy.
  - The small-array fast path of `nd_alloc_extra` (`ndb_alloc_small` in `src/c/real/ndarray/buffer.c`)
    must give the same descriptor as the general path; `tests/c/test_real_ndarray_alloc.c` pins the two
    against each other. Heap control blocks keep their `malloc` shift in `ar_prev`: free them only with
    `ndb_heap_block_free()`.
  - New dense C code initializes arrays in place (`oarr_init_empty`, `fearr_init_empty`), never by
    assigning the 560-byte `oarr_init()` struct. In Cython, put `oarr_init_empty(&x)` directly after
    `cdef oarr_t x`, before any later `cdef` initializer. Stacked `matmul` / `solve` / `inv` / `det` go
    through one driver (`dnoa_batch_run`, `src/c/dense/soa/algebra.c`): matrix by matrix, in parallel
    over whole matrices, the first failing matrix in C order deciding the status.
  - Indexed (indirect) loops are three-operand `nd_iter` walks over the result shape with a
    precomputed int64 byte-offset operand (stride 0 on the non-indexed axes) and the base view
    (stride 0 on the indexed axes). Scatters run serially in C order unless the offsets are provably
    distinct.
  - `src/python/pyoti/cython/real/ndarray/base.pxi` also holds the generic producers (`nd_to_dlpack`,
    `nd_dlpack_call`, `nd_getbuffer`, `nd_releasebuffer`): a class that owns an `ndarr_t` becomes a
    buffer / DLPack exporter with two methods.
  - `real.dmat` (`real/array/base.pxi`) keeps a retained `nd` and a `darr_t` window `arr` for the C
    code that still takes a `darr_t` (live when contiguous, a snapshot refreshed by `_sync()`
    otherwise). Call `D._sync()` before reading `D.arr` of a possibly strided `dmat`, and
    `D._check_out()` before writing through it.
  - **Static library as fixed-`(k, p)` dense SoA (Phase 10):**
    - `oarrmXnY_t` is `typedef oarr_t oarrmXnY_t;` across all 17 static combinations; the C static
      array implementations pin `nact = k`, `trc_order = p`, and `act_order = p` over `oarr_t`.
    - `src/python/pyoti/python/block_kernel_writer.py` generates all 5 fixed-`(k, p)` block kernels
      (`mul`, `trunc_mul`, `mul_acc`, `mul_o`, `mul_acc_o`), fusing output blocks in balanced
      groups (up to `MAX_R_PER_LOOP = 15` blocks per loop, hoisting reused loads) inside
      `TILE_ELEMS = 128` tiles with a per-block fallback on large power-of-2 strides (`n >= 512`,
      stride multiple of 512 doubles / 4 KiB), both into the generated static C files and into the
      opt-in harness `tools/static_block/` (built only with `cmake -DOTI_BUILD_STATIC_BLOCK=ON ..`
      and `make test_static_block`, never by ctest). `./tools/static_block/test_static_block` checks
      all 175 runs (including the 512-element power-of-2 stride scenario) bit for bit against
      `oarr_kernel_mul_acc` (the same FMA contraction as `dense.c` is required).
    - All 17 Python static array classes `omatmXnY` subclass `pyoti.dense.omat` (inheriting n-D
      shapes, NumPy indexing, tracked views, read-only `.real` / `get_block`, `reserve`, and `'OTD'`
      v2 I/O), with direct C fast paths for `zeros`/`ones`/`eye`, canonical 2-D `mul`/`sum`/`sub`
      (using uninitialized `oarr_empty_to()`), `dot`/`matmul` (`oarr_matmul_OO_to`), and
      `det(..., singular='error')` (`oarr_det_to`), and base-class `omat.__*__` dunder delegation
      (never `_dense.sum/sub/mul/div/neg/abs/pow`, which would recurse through `omatmXnY`'s own
      operators).
    - The Fortran `cwrap` mirror (`src/fortran/static/templates/cwrapmtemplate.f90` and
      `tests/fortran/test_static_cwrap.f90`) matches `ndarr_t`/`oarr_t` via C-probed
      `sizeof`/`offsetof` constants generated and verified by
      `python tools/gen_cwrap_layout.py --build-dir <dir> --check` (never edit those blocks by hand).
    - The static `structures.h` headers carry generated layout asserts (`sizeof`, every `offsetof`;
      colex order). They come from `_layout_asserts` in `cmod_writer.py`, so change the struct emission
      and they fail at compile time; never edit them in the output.

## Semi-sparse gotchas
- **Order limit.** Truncation orders and direction orders are limited to `_MAXORDER_OTI` (150) in
  both Python (`ValueError: order must be between 0 and 150`) and C (`OTI_ERR_INDEX` / empty / `NaN`).
  All `exit()` paths and `#pragma omp` directives under `src/c/semisparse/` were removed in Phase U.
- **Unified with dense & Phase 8 n-D (`oarrss_t = oarr_t`, `arrss_t`, `feoarrss_t`).** `oarrss_t` is
  `typedef oarr_t oarrss_t;` and `oarrss_lu_t` is `typedef oarr_lu_t oarrss_lu_t;`, with
  `OTI_META_BASES` / `OTI_META_EMBEDDED` in the `nd_alloc_extra` zone (`NDB_INLINE_MAX` = 65536).
  `arrss_t` is `{ ndarr_t elems; }` (with `ARRSS_W` static asserts and `calloc` fast path for fresh
  `zeros`), and `feoarrss_t` is `{ oarrss_t arr; }` shaped `(nblocks, nip, nrows, ncols)` F-order
  (`OARR_GAUSS`). Use `oarrss_*` / `arrss_*` / `feoarrss_*` inline accessors and `*_init_empty()`
  (never 560-byte `oarrss_init()` copies). Mutating/allocating C functions return `int` (`OTI_OK` or
  negative `OTI_ERR_*`), and `ssoti_e_to` / `ssoti_to_soti_to` are the status-returning companions.
  `oarrss_mul_*`, `oarrss_matmul_OO_to`, and `oarrss_lu_solve` read operands in place through
  workspace basis remap tables (`oti_basis_map_t`) without expanding operands to the union layout.
  Real-only arrays (`cap_bases == 0`) skip label allocation in `meta.c`. Python `oarrss`, `arrss`,
  and `_ssfe` carry `@cython.freelist(32)`, release the GIL (`with nogil:`) around non-O(1) C calls,
  and write `out=` in place.
- **Full n-D, tracked views, and native exports (Phase 8).**
  - `oarrss` and `arrss` are n-D (`0 .. OTI_ND_MAXDIM - 1`); the 2-D `_ndim`/`_lk` shims and the
    Python `_SS_EXPORTS` / `_SSExport` registry are gone. `shape` and `ndim` read directly from C;
    deprecated `nrows` / `ncols` raise `AttributeError` above 2-D.
  - `.real`, `get_block`, and Gauss `.real` export via `nd_to_numpy` (tracked natively by
    `nd_buffer_t`); growth/relayout with live views or exports raises `BufferError` (`OTI_ERR_BUSY`).
  - `oarrss` basic slices, `.T`, and `reshape` are views (in `semisparse/ndarray.pxi`), with
    advanced indexing (int arrays/lists, bool masks, mixed keys), full NumPy broadcasting, and
    `layout='F'|'C'` on creators (`bases=` on `eye`). `arrss` slices are copies and support full
    NumPy broadcasting.
  - Library writers use `_block_writeable` (or `_soa_blocks` on fresh arrays), never the public
    `get_block`.
- **`'OTS'` v2** keeps the 64-byte header plus n-D extents: `ndim` (`0..31`) at bytes 40-43,
  layout flag (`SSIO_LAYOUT_F=1` / `SSIO_LAYOUT_C=2`) at byte 44, and uint64 extents at byte 64+.
  v1 files read back as 2-D F-order. Note that 0-D and 1-D compact arrays are both C- and
  F-contiguous, so they emit `SSIO_LAYOUT_F` (`1`).
- **Block offsets in kernels.** `oarrss_block_index(k, p, i)` and `sshelp_order_offset(k, p)` compute
  a binomial coefficient on every call. Compute the order's first block once per order and add the
  local index (`bp + i`), never call them per direction or per direction pair: per-pair calls were
  about 30% of the TWC element product before this was fixed.

- **Local vs. global direction numbering.** Scalar/array functions that take a direction (e.g.
  `ssoti_get_item`, `ssoti_truncate_im`) take it as a **global** `(idx, order)` pair, same numbering
  as `sotinum_t`. Internally, a number's own directions are numbered **locally** over its sorted
  active bases (`include/oti/core/semisparse.h`): local base `u` is global base `p_bases[u]`, and
  order-p directions using only local bases `0..k-1` are exactly local indices `0 .. N_p(k)-1` (the
  colex prefix property). Converting between the two goes through `sshelp_local_to_global` /
  `sshelp_global_to_local` / `sshelp_global_unrank`, never through `dhelp_get_imdir` (its tables
  don't cover the full label range semi-sparse allows, up to 65535).
- **Python directions parse like `pyoti.sparse`**: in `pyoti.semisparse` a list or tuple is always
  a list of bases (`(4, 2)` is `e([2, 4])`). A raw global `(index, order)` pair must be wrapped in
  `pyoti.semisparse.rawdir(index, order)`, which every direction argument accepts.
- **Result truncation order is the MAX of the operands'**, as `sotinum_t` does; an operand with a
  lower truncation order is expanded (zero-extended) to match before the kernel runs, rather than
  being used in place.
- **Bases are never dropped automatically.** Cancelling a coefficient (e.g. `x - x`) leaves its
  bases in the active set with zero coefficients; call `ssoti_compact` / `arrss_compact_to` (or the
  Python equivalent) to shrink the set and, for arrays, `arrss_to_oarrss` / `arrss_from_oarrss` when
  moving through the SoA layout, which always uses the union of the input sets.
- **Storage order differs between array layouts.** SoA (`oarrss_t`) blocks are column-major
  (`element (r, c)` at `r + c*nrows`), so a NumPy view of one is Fortran-ordered; AoS (`arrss_t`),
  like `arrso_t`, is row-major (`element (i, j)` at `p_data[j + i*ncols]`).
- **The local product-table cache** (`sshelp_get_pair`, `src/c/core/semisparse_helper.c`) lazily
  builds and caches, per process, a table for any `(k, p, q)` beyond the global multiplication
  table's reach (`k > Nbasis(p+q)`), instead of the plain per-call rank fallback. Budgeted at 256
  MiB total (`SSHELP_CACHE_DEFAULT_MB`), overridable with the `OTI_SS_TABLE_CACHE_MB` environment
  variable (MiB, read once, on the first table build); past the budget it silently keeps using the
  rank fallback (always correct, just slower). Freed by `dhelp_free()`.
- **Phase 7c linear algebra (`det(singular=)` and stacks)**: `oarrss_det_ex_to` supports
  `OARR_DET_ERROR` (closed forms `n <= 3`, LU `slogdet` `n >= 4`; singular real part fails) and
  `OARR_DET_EXACT` (Bird's division-free algorithm with exact `frexp`/`ldexp` row scaling).
  `oarrss_det_nd_to` is atomic, and stacked `matmul` / `solve` (incl. 1-D `b`) / `inv` / `det` run
  through `oarrss_batch_run` + `oti_parallel_for_blas` (mirroring dense 7c). `OARR_DET_*` enum
  constants are declared in `dense.pxi` only to avoid duplicate Cython enum names.
- **OpenMP vs. threaded BLAS: don't nest them.** Elementwise operations (scalar kernels run over
  array elements) parallelize with OpenMP; SoA `matmul` and `solve`/`inv`/`det` (one `dgemm` /
  `dgetrf` per order) rely on BLAS's own threading instead (exceptions: the bases of one diagonal
  `matmul` and the result columns of one full `matmul`, with BLAS kept serial inside the workers). Running both nested oversubscribes the
  machine. Set `OMP_NUM_THREADS` for the OpenMP side and `OPENBLAS_NUM_THREADS` /
  `VECLIB_MAXIMUM_THREADS` (OpenBLAS / Accelerate, matching the linked LAPACK vendor -- see
  "Choosing the LAPACK" above) for the BLAS side; don't set both to the machine's full core count
  at once.
- **No coefficient-sized buffer outlives a SoA call.** SoA elementwise operations, functions,
  `matmul`, `transpose`, `add_bases` and `compact` write straight into `res`; when `res` aliases an
  operand the result is built in a call-local buffer and copied. Only the small index buffers (union
  of bases, position maps) stay in the per-thread workspace, so after a call the process holds only
  the lazy tables. New SoA code should follow the same rule (`malloc`/`free` inside the call).
- **API parity with `pyoti.sparse`.** `pyoti.semisparse` mirrors the sparse names and call
  signatures (creators, `array`, `zeros(shape, nbases, order, nip, bases=)`, `sum`/`sub`/`mul`/
  `div`/`neg`/`abs`/`norm`/`transpose`/`dot`/`inv`/`det` with `out=`, the Phase 2 functions,
  `save`/`read`). `nbases=` is accepted everywhere and is a capacity hint only (as in sparse);
  `bases=` reserves labels. In-place operators rebind (`a += b` is `a = a + b`), as in sparse.
- **Assignment raises the truncation order.** `A[i, j] = x` and slice assignment on SoA/AoS arrays
  (and Gauss types) raise the array's truncation order to the value's, zero-extending the entries
  already there, and grow the active set; `f = zeros((n, 1)); f[i, 0] = f[i, 0] + x` keeps every
  derivative of `x`. Indexing is NumPy's from 2.0.0 (`oarrss` / `arrss` are n-D with tracked views
  on `oarrss` from Phase 8): `A[i]` drops axis 0, `A[i, j]` is an `ssotinum` copy, `f = zeros((n, 1));
  f[i, 0] = ...` keeps its column, and negative indices work in every algebra. `oarrss` basic slices,
  `.T`, and `reshape` are views; `arrss` slices are copies. Assignment broadcasts as NumPy does (a
  column does not fit a 1-D target). `dot` rejects `ndim > 2` (contracts S15).
- **Rule C2 and minimal NumPy protocol (Phases 8–9).** Across `pyoti.dense`, `pyoti.semisparse`,
  `pyoti.real`, and `pyoti.sparse`, `array(x)` never builds a Gauss array unless `nip=` is given
  explicitly; 3-D `array(x, nip=K)` takes integration points on axis 0 `(nip, nrows, ncols)` and
  raises `ValueError` on mismatch. `dense`, `semisparse`, `sparse`, and `real` (`dmat`, `dmatfe`)
  set `__array_ufunc__ = None` and support `+ - * / @` with real numeric `np.ndarray`
  (`floating`, `integer`, `bool_`), returning `NotImplemented` for complex/object/str/bytes/void.
- **Sparse C interop and real Gauss on `ndarr_t` (Phase 9).**
  - Sparse `arrso_*_{RO,OR}`, `fearrso_*_{RF,FR}`, `fearrso_set_R`, and `dimCheck_*` take
    `const ndarr_t*` (strided 0/1/2-D `OTI_F64`) with byte-span overlap snapshotting and `NULL`/
    negative-shape guards; `OTI_LINALG_ERR_*` alias `OTI_ERR_*`.
  - `sotinum_t` carries C99-safe layout asserts (`sizeof(sotinum_t) % sizeof(coeff_t) == 0`,
    `offsetof(sotinum_t, re) == 0`); `arrso_real_view` and `matso.real` expose read-only zero-copy
    strided views over `sotinum_t.re`, pinned by `_MatsoExport` (`matso.__init__` raises
    `BufferError` if `_real_exports > 0`).
  - `matso.__init__`, `sparse.array`, and `real.array` import PEP 3118 buffers and DLPack objects
    via `nd_from_object` (`include/pyoti/c_otilib.pxd` includes `real_ndarray.pxi` before
    `real_gauss.pxi` and `sparse.pxi`; `sparse.pyx` includes `real/ndarray/base.pxi`).
  - `fednum_t` (`(nip,)`) and `fedarr_t` (`(nip, nrows, ncols)` F-order, points fastest) wrap
    `ndarr_t` with inline accessors (`fednum_{nip,data,init_empty}`,
    `fedarr_{nip,nrows,ncols,size,data,init_empty}`), `int64_t` stride arithmetic, aliasing and
    `ND_WRITEABLE` checks, and per-point `nd_det`/`nd_inv` (`n >= 0`). `dmatfe.create` /
    `dnumfe.create` use `nd_move` (`FLAGS & 1`) or `nd_view_retain` (`FLAGS == 0`).
- **`sum`, `abs` and `pow` are module functions** of `pyoti.semisparse` and shadow the builtins inside
  every `.pxi` of `semisparse.pyx`; use `_builtins.sum` / `_builtins.abs` there (`import builtins as
  _builtins` is in `semisparse/utils.pxi`). Cython also rejects generator expressions other than
  inlined `all`/`any`/`sum` inside `cdef` functions; use list comprehensions.
- **Gauss-point layout.** A `feoarrss_t` (Python `ssotife` scalar, `oarrssfe` matrix) embeds one
  `oarrss_t` (`{ oarrss_t arr; }`) of shape `(nblocks, nip, nrows, ncols)` F-order (`OARR_GAUSS`),
  points fastest, one active set for all points (matching `feoarr_t`). Elementwise operations and
  functions are the SoA kernels on it; a Gauss x plain matrix product, `dot_product` with a plain
  array and `gauss_integrate` are single SoA matrix products on reinterpreted shapes. Gauss scalars
  broadcast over Gauss arrays point by point; plain OTI values are the same at every point. `.real`,
  `get_im`, `get_deriv` return NumPy of shape `(nip,)` / `(nip, nrows, ncols)` (sparse returns real
  Gauss types); from 2.0.0 `.real` is a read-only view. Gauss types keep the matrix indexing rule
  (`G[i]` is `(1, ncols)`, a copy); point access is `get_ip` / `set_ip`. Gauss `det` supports
  `singular='error'|'exact'` (`feoarrss_det_ex_to`, checking `OTI_ERR_READONLY` before singular
  `info > 0`), and Gauss `solve` (`feoarrss_solve_to`) solves per point.
- **`dot_product` pairs entries row-major**, as sparse does (the kernels pair column-major, which is
  the same for equal shapes and vectors; otherwise the transposes are paired).
- **FEM with semi-sparse.** `pyoti.fem.set_global_algebra(pyoti.semisparse)` builds mesh
  coordinates with `pyoti.semisparse.array` (SoA `(n, 1)` columns; fem accepts `(n,)` and `(n, 1)`) and
  elements hold a semi-sparse `elm_help`. `elbase.allocate` still evaluates shape functions with
  sparse numbers and fills the helper only through `set_ijk(real, 0, i, ip)`. `set_global_algebra`
  reports the underlying error when an algebra fails its probe.
- **Save/read formats differ.** `pyoti.semisparse.save`/`read` files start `93 'O' 'T' 'S'` (a
  versioned, validated format, host byte order; 2.0.0 writes version 2 with `ndim` / shape / layout
  flag and reads v1 and v2); `pyoti.sparse` files start `93 'O' 'T' 'I'`. The two
  are not interchangeable.
- **OTI sparse matrices.** `lil_matrix.tocsr()` empties the builder, as in `pyoti.sparse`
  (`preserve_in=True` keeps it). Setting an element overwrites it; accumulate with
  `K[i, j] = K[i, j] + v` or the faster `K.add(i, j, v)`, and scatter an element matrix with
  `K.add_block(rows, cols, Ke)` (both algebras; one call instead of 64 Python calls for a quad4).
  `csr_matrix.real` (2.0.0) is a read-only SciPy CSR matrix sharing memory with the OTI matrix's
  real part (`get_real(writeable=True)` returns one whose `data` writes reach the OTI matrix);
  `indices`/`indptr` are read-only int64 arrays shared by copies. `solve(csr, b, solver=...)`
  factors the real part once (SciPy SuperLU/spilu, scikit-sparse cholmod, scikit-umfpack) and solves
  all directions of one order as a single multi-column right-hand side built in C; the solution is
  dense over the union of K's and b's bases. `csr @ x` never expands or copies either operand
  (directions are remapped into the union's product tables).
- **Phase 2 global layouts** (`get_all_ims`, `get_order_im_array`) are indexed by global direction
  index and skip directions with bases beyond the layout instead of writing out of range.
  `soa/utils.c` and `gauss/gauss.c` rely on the unity-build order (they reuse `oarrss_pairsrc_*`
  and other statics of `soa/kernels.c` / `soa/base.c`).

## Dense gotchas
- **Layout and the prefix property.**
  - An `otinum_t` over k = nact bases stores orders 1..trc back to back in `p_im`; order p starts at
    `sshelp_order_offset(k, p) = C(k+p-1, p-1) - 1`.
  - By the colex prefix property the order-p directions over bases 1..k are exactly the global
    indices 0 .. N_p(k)-1. So the global direction (idx, p) is `p_im[offset + idx]` when
    `idx < N_p(k)` (`dnutil_dir_inside()`), and structurally zero otherwise: local and global
    numbering coincide.
  - A dense number over bases 1..k has the same coefficient buffer as a semi-sparse number over
    [1..k]; the tests use that for dense-vs-semi-sparse checks.
  - SoA `oarr_t`: one `ndarr_t blocks` of shape `(nblocks, nrows, ncols)` with strides
    `(nrows*ncols, 1, nrows)` (column-major blocks), `nblocks = 1 + sshelp_ndir_total(nact, trc)`.
    Block 0 is the real part; direction i of order p is block `1 + sshelp_order_offset(nact, p) + i`
    (`oarr_block_index`). An `oti_meta_t*` holds nact / trc / act and
    the capacity field `cap` (`oarr_capacity()`).
    Read the layout through `oarr_data / oarr_nrows / oarr_ncols / oarr_size / oarr_nact /
    oarr_trc_order / oarr_act_order` (`include/oti/dense/soa/structures.h`); never struct-copy an
    owning array (move it, or build a view with `oarr_view_matrix()`).
  - AoS `arro_t`: one OTI_F64 descriptor `elems` (nrows, ncols) over the `re` fields of row-major
    `otinum_t` elements (strides `(ncols * 3, 3)` reals; `offsetof(otinum_t, re) == 0` and
    `sizeof(otinum_t) % 8 == 0` are static asserts), over an `nd_wrap` buffer whose release callback
    frees the elements. Each element keeps its own nact and trc. Read it with `arro_data / arro_nrows
    / arro_ncols / arro_size`; never struct-copy an owning array.
- **Dense arrays are n-D.**
  - `oarr_t.blocks` is `(nblocks, *S)` with S of rank 0..31, and roots are F or C.
  - Public dense C functions accept views: non-canonical operands are packed at entry (`DNOB_IN*` in
    `soa/base.c`), and a view or shared root as `res` receives the result through `oarr_assign_to()`
    (fit or `OTI_ERR_BUSY`). New internal code reads only canonical arrays (`dnob_canon()`).
  - `oarr_t.flags` carries `OARR_GAUSS`, `OARR_VIEW` and `OARR_CANON` (a cache the library keeps: C
    code that edits `blocks` of a root by hand must clear it). Use `oarr_ndim()` / `oarr_shape()`,
    never `blocks.shape` by hand; Cython reaches the descriptor with `oarr_blocks()` / `arro_elems()`.
  - A root's `oti_meta_t` lives in its buffer's extra zone (`oti_meta_init`, `OTI_META_EMBEDDED`):
    release the meta before the buffer (`oarr_free` does). Call-local arrays that never leave a call
    use the scratch arena (`ND_ALLOC_SCRATCH`), released on the same thread before returning.
  - Python exports of dense memory go through `nd_to_numpy` (read-only by default) and pin the layout;
    the internal writable path is `_block_writeable` / `_soa_blocks` (library code only).
- **Order rules** (conventions block of `include/oti/dense/scalar/base.h`):
  - the result of two operands has trc = max and nact = max, the smaller operand being a
    zero-extended prefix;
  - `truncate_order` keeps trc; assignment into an array raises its trc and nact;
  - bases are never dropped automatically, and `compact` only trims trailing all-zero bases (a
    zero base below a used one stays).
- **act_order values are upper bounds.** A tighter exact value is allowed (for example `div` by a
  real denominator keeps the numerator's act). Too low a value silently drops coefficients, since the
  kernels skip orders above act:
  - sum / sub: max(act_a, act_b), a real operand counting as 0;
  - mul / matmul: min(act_a + act_b, trc);
  - gem: max(min(act_1 + act_2, max(trc_1, trc_2)), act_3). The product is truncated at the
    factors' order even when trc_3 is higher, whatever the aliasing;
  - functions, pow, solve / inv / det: trc (0 for a real result);
  - truncate_order(o): min(act, o - 1); extract_im(order): act - order; get_order_im(o): o or less.
- **`truncate_order(0)` keeps trc and nact.** It zeroes everything, the real part included, and
  sets act 0, whereas `pyoti.sparse` drops the order to 0. Scripts comparing `.order` with sparse see
  the difference.
- **Statuses, never `exit()`.**
  - Every dense function that can allocate returns `int`: `DN_OK` or a negative `DN_ERR_*`
    (`include/oti/dense/scalar/structures.h`). `DN_ERR_SIZE/MEMORY/PIVOT` equal
    `OTI_LINALG_ERR_*`, and linear algebra adds `info > 0` for a singular real part.
  - After a failure the result is valid (freeable) but unspecified. Allocating C variants return
    `oti_init()` with `re = NaN`.
  - `DN_ERR_*` are aliases of `OTI_ERR_*`. A dense layout change can return `OTI_ERR_BUSY`
    (BufferError) once views or exports retain the buffer (7b).
  - CSR functions return only `CSRO_*`, and save/read only `DNIO_*`; inner `DN_ERR_*` codes are
    mapped, since the families reuse -1 and -2.
  - `grep -n "exit(" src/c/dense` stays empty. The documented exceptions are all in shared code: the
    conversions to the sparse types (`oti_to_soti`, `oarr_to_arrso`, `arro_to_arrso`) and the shared
    product tables (`sshelp_get_pair`'s cache, the dhelp multiplication tables) exit on an
    allocation failure.
  - The Python layer maps statuses with `_status` (`dense/utils.pxi`): MemoryError, ValueError,
    IndexError, and `numpy.linalg.LinAlgError` for `info > 0`.
- **Maximum order `_MAXORDER_OTI` = 150.**
  - `ord_t` allows 255, but stack tuples are sized 150, so every creator, `reserve`, `e` and `_to`
    that would create or raise a trc above it returns `DN_ERR_INDEX`.
  - `oti_create_r` has no status and returns the NaN sentinel instead.
  - The functions reject a hand-built trc > 150 number with `DN_ERR_INDEX`, and `oti_to_soti` of
    one gives an empty number with re = NaN.
  - Python raises `ValueError: order must be between 0 and 150`.
- **Capacity rule** (`oti_reserve`, `oarr_reserve`; also every `_to` result).
  - The required layout is `(max(cap, nact), max(trc, current trc)[, size])`. The buffer is kept
    when that fits the current allocation; otherwise exactly that layout is allocated.
  - Afterwards `nbases = max(cap, nact)`, never the old nbases at a higher trc. A result that once
    held 200 bases at order 1 and is reused for 2 bases at order 4 must not allocate 560 MB.
  - An aliased SoA result is built in a call-local buffer that replaces res's buffer, so res's
    capacity becomes its new nact.
- **Mixed nact is read in place, never expanded.**
  - An operand over fewer bases is a prefix of the result layout: its blocks are read at its own
    offsets.
  - Product indices are global, so the pair source works for any operand pair inside it:
    `sshelp_get_pair(max(ka, kb), p, q)` in the scalar kernel (`dnsa_kernel_mul_mixed`), and the
    result's nact in the SoA / Gauss / CSR kernels (`dnok_pairsrc_*`).
  - `oti_kernel_mul_acc` / `oarr_kernel_mul_acc` keep a same-layout contract and are thin wrappers.
    In the rank fallback the kernels walk the direction tuples with `sshelp_next_dir`, including for
    skipped zero rows, so ranks stay aligned.
  - Mixed-nact scalar products are 1.3x to 3.8x faster than expand-then-multiply.
- **Per-thread workspace** (`oti_ws()`, `src/c/dense/scalar/memory.c`).
  - Scalar operations may keep up to 64 KiB of coefficient scratch there (`dnsm_scratch`: a held
    flag makes nested requests allocate their own buffer); SoA operations keep only index buffers
    there.
  - The workspace is heap-allocated per thread and freed by a `pthread_key_create` destructor when
    the thread exits. OpenMP pool threads are still alive at process exit, though, so a C test that
    ran dense scalar code in a parallel region ends it with
    `#pragma omp parallel { oti_ws_release(); }` (or calls `oti_ws_release()` in the loop body)
    before `leaks --atExit`. Otherwise every worker's scratch is reported.
- **OpenMP and BLAS.**
  - Dense loops run on the execution layer: SoA products and functions in fixed 4096-element chunks
    through `oti_parallel_for`, from 4096 elements when `oti_exec_plan` gives >= 2 workers (never
    inside an enclosing parallel region). Results are bit-identical for every thread count.
  - AoS loops run in chunks of 16 from 64 elements (matmul: chunks of 4 from 16 outputs). Sums,
    negation, scaling and transpose are serial.
  - `solve` / `inv` / `det` rely on BLAS/LAPACK threads; the semi-sparse "don't nest them" rule applies.
  - One 2-D `matmul`, dense and semi-sparse, may compute ranges of its result columns in parallel, with BLAS
    serial in the workers (`oti_soa_matmul_cols()` in `dense/soa/kernels.c`). `dnok_mmc_plan` keeps the serial
    path when BLAS's own threads do as well: small, thin or very large products, and a left operand with few
    nonzero blocks times many blocks. Its limits were fitted on an M4 Pro at 2 to 14 threads. Both paths must
    add the same products in the same order, and on Apple silicon give the same bytes: the column ranges
    depend on the size and the BLAS only, never on the thread count, with at least 8 columns (16 with Accelerate, which rounds narrower products differently). Beyond an inner
    dimension of 512 OpenBLAS itself rounds differently with 1 and with several threads, so the inner dimension
    is limited to 256 there. On x86 (OpenBLAS Haswell / Zen, MKL) the rounding of an entry depends on the
    columns next to it and on the number of BLAS threads at any size, so the bytes cannot be guaranteed: the
    tests compare with `tests/c/test_matmul_same.h` and `tests/python/_matmul_same.py` (bytes on Apple silicon,
    a few units of rounding elsewhere), never with a plain `memcmp`. The products inside `det`, Gauss
    arrays and stacks pass `par = 0`; threading anything else needs a decision.
- **AoS keeps per-element orders; SoA has one trc.** Converting an AoS array (or a sparse `arrso_t`)
  with mixed element truncation orders to SoA zero-extends every element to the largest trc. A
  product or linear algebra computed in SoA (`arro_solve_to` / `arro_inv_to` / `arro_det_to`, and the
  Python `trunc_dot` / `dot_product` of AoS operands, route through SoA) then keeps orders that the
  per-element AoS / sparse product truncates. For example `[e1 (trc 1), 1 (trc 3)] . [e1 (trc 1);
  1 (trc 3)]` gives no e1^2 per element but e1^2 = 1 via SoA. Oracle tests should build operands
  with a uniform trc, or compare after `truncate_order(min trc)`.
- **Linear algebra.**
  - SoA `solve` / `inv` go through the real LU at every n (no closed forms). They need a
    nonsingular real part (`info > 0`, LinAlgError), and they need no `set_trunc_order`: the old
    dense `det` / `invert` segfaulted without it and were wrong for n >= 4.
  - SoA `inv`, dense and semi-sparse, solves the orders above 0 with `oti_tangent_solve()`
    (`oti/core/tangent.h`): the product with `A0^-1`, and `dgetrs` for the columns that cancel. Its limit is
    `OTI_TANGENT_GROWTH` (15); the diagonal engine keeps 30. `solve` uses `dgetrs` throughout.
  - SoA `det` for n >= 4, dense and semi-sparse, is `det0 * exp(L)` with `L` from `oti_soa_logdet()`
    (`dense/soa/linalg.c`), as in the diagonal engine: `S_p = -M_p - sum M_s S_{p-s}`, then traces only at the
    highest order. `M_q = A0^-1 A_q` is a product when cond_1(A0) <= `OTI_TANGENT_DET_COND` (300), estimated
    before the inverse is formed, else `dgetrs`; also `dgetrs` for one or two derivative blocks.
  - `det` uses division-free closed forms for n <= 3 and the real LU above. In the default mode
    (`singular='error'`) an exactly singular real part is `info > 0` at every n: at n <= 3 a real
    determinant of exactly 0 is confirmed by a pivoting elimination, so an underflowing determinant
    of a nonsingular matrix does not raise. The confirmation runs only when the closed-form real
    determinant is exactly 0, so at n <= 3 a real part with NaN or inf entries, or one whose
    elimination meets a zero pivot only through rounding (`[[49, 1], [1, fl(1/49)]]`), returns a
    value where n >= 4 raises. With `singular='exact'` it is Bird's algorithm at every n
    (not equilibrated: entries near the ends of the double range can overflow or underflow).
    A real part that is singular only up to rounding is not detected: the LU result inherits its
    conditioning (documented limit; `singular='exact'` is exact there).
  - Gauss `det` follows the same rule (closed forms for n <= 3, `info = n` for the first exactly
    singular point in the default mode). The Gauss `inv` closed forms still give inf/nan with no
    status; above n = 3 it is an LU per point (`info > 0`). A 0 x 0 matrix has det 1.
  - Products skip a coefficient block of the left operand that is zero over a chunk of elements (up
    to 4096), so `0 * inf` gives 0 there, `A * B` can differ from `B * A` when a value is not finite,
    and a neighbour in the same chunk can change the result of a non-finite product. This is the 1.x
    rule and is documented, not a defect; non-finite inputs are outside the determinism rule.
  - `out=`: an `omat` holder must have the result's shape; a Gauss holder nobody shares takes any
    shape (1.x), one with live views or exports is written in place (`_fe_store` /
    `_soa_store_out`).
  - A read-only dense array (`ND_WRITEABLE` clear) is never written: every writer returns
    `OTI_ERR_READONLY` (`dnob_res_direct` sends a read-only `res` through `oarr_assign_to`).
  - **NULL convention (Phase U).** Pointer arguments in the dense C API must not be NULL unless the
    function's documentation explicitly states NULL is allowed; debug builds (`OTI_ND_DEBUG`) assert
    non-NULL at public entry points (`DN_ASSERT_NN`), while release builds do not check per function.
    All six dense `*_free(NULL)` functions are safe no-ops and `oarr_memory_size(NULL)` returns `0`.
  - **In-place layouts and `out=` (Phase U).** Shared compact C-order or F-order operands run in
    place without packing (`dnob_compact_layout`, `B^T @ A^T` for `C @ C` matrix products); a single
    `nd_iter`-based strided SoA driver handles views and broadcasting. C `_to` functions preserve
    `res`'s buffer pointer, capacity, compact layout, and `(nact, trc)` reservation; `oarr_det_nd_to`
    is atomic on failure; `oarr_reshape_root` returns `OTI_ERR_BUSY` before `OTI_ERR_LAYOUT` when
    changing shape on a shared/exported root. `pyoti.dense` releases the GIL (`with nogil:`) around
    non-O(1) C calls and keeps `@cython.freelist(32)` on `_dnfe` (shared by `otife` and `omatfe`).
- **Gauss-point types** (`otife` / `omatfe`, C `feoarr_t`).
  - Same layout as semi-sparse: one `oarr_t` whose blocks are `(nblocks, nip, nrows, ncols)` (read
    with `fearr_nrows / fearr_ncols / fearr_nip`), points fastest, one nact and one trc for all
    points. The `oarr_*` functions see it as `nip x (nrows*ncols)`.
  - Products on reinterpreted shapes pass `oarr_view_matrix()` views (temporary descriptor, borrowed
    meta). In Python, the Gauss layer's `omat` views have FLAGS bit 0 clear. Views are only ever
    inputs, never `res` / `out=` of a C `_to` call: the C structs have no ownership flag.
  - `nbases` means nact, and the active bases are `[1, ..., nact]`.
  - Assigning into a Gauss value (`set_ip`, `set_ijk`, `[i, j] =`, `[ip] =`, slices) grows the whole
    value's nact and trc, and writes zeros in the directions the value lacks.
- **Views and exports block growth (2.0.0, contracts 11.6).** Any view object of an `omat` (`A[i]`,
  `.T`, `reshape`) and any export (`.real`, `get_block`, `csr_matrix.real`) retains the buffer, so
  while one is alive the operations that would change the layout (growing nact or trc through
  assignment or `set_im` / `set_deriv`, `out=` into the array, `reserve`) raise
  `BufferError("cannot grow an array with live block views or exports; ...")` (`_check_growth` /
  `_check_no_block_views` in `dense/utils.pxi`). Writing into a root grows it when nothing is alive;
  writing through a view never changes the layout and raises when the value does not fit. Same-layout
  writes are allowed and reach the view. Semi-sparse has the same guard natively on `nd_buffer_t`
  (Phase 8 retired the Python `_SS_EXPORTS` registry).
- **Exports are read-only (2.0.0, contracts 11.11).** `.real`, `get_block(d)` and `csr_matrix.real`
  are read-only; write with `get_block(d, writeable=True)` or `K.get_real(writeable=True)`. Library
  code writes through the internal `_block_writeable(arr, d)` (Cython, never returned to users), not
  through the public `get_block`. Exceptions: sparse Gauss `.real` and
  `dmat.to_numpy()`.
- **OTI sparse matrices** (`src/c/dense/csr/csr.c`, `dense/csr/base.pxi`).
  - `lilo_t` entries keep their own nact and trc until `lilo_to_csr`, which lays them out over the
    largest ones and keeps every stored entry, explicit zeros included.
  - `lilo_add` / `lilo_add_block` update a stored entry in place (growing it when needed), with no
    per-entry temporaries. `lilo_add_block` reserves entry and hash capacity for the whole block
    first, so only a value allocation can fail midway.
  - A `lilo_get()` pointer is valid until the next insertion. `lilo_set` / `lilo_add` accept one (it
    is copied first).
  - `csro_matmul_to` and `csro_solve_init` refuse K's own value array as `x` / `u`
    (`CSRO_ERR_SIZE`).
  - Python, as in semi-sparse:
    - `tocsr()` empties the builder unless `preserve_in=True`;
    - `csr_matrix.real` (2.0.0) is a read-only SciPy CSR sharing the real block
      (`get_real(writeable=True)` for a writable one), and `indices` / `indptr` are read-only int64;
    - `solve(csr, b, solver=...)` factors the real part once (SuperLU, spilu, cholmod, umfpack) and
      solves all directions of one order as one multi-column right-hand side built in C;
    - `get_active_bases()` is `[1, ..., nact]`.
- **Save/read format.** `pyoti.dense.save` / `read` (C `oti_save` / `oarr_save` / `arro_save`,
  `dnio_peek`) write magic `0x93 'O' 'T' 'D'` with a 64-byte header and host byte order (format
  version 1; the layout is documented in `include/oti/dense/io/io.h`). 2.0.0 writes version 2 (adds
  `ndim`, `shape[ndim]` and a C/F layout flag, so 1-D and 0-D shapes round-trip) and reads both; 1.x
  cannot read v2 files, and a v1 file keeps the 2-D shape it stored.
  - The reader validates the whole header, including the payload size implied by the shape, against
    the file length before allocating.
  - Only `DNIO_*` statuses are returned.
  - Reading a sparse (`'OTI'`) or semi-sparse (`'OTS'`) file raises a ValueError that names the
    module to use.
- **Testing the rank fallback: `OTI_SS_TABLE_CACHE_MB=0`.** With it, every product beyond the global
  table (k > Nbasis(p+q)) takes the rank fallback instead of a cached local table.
  - `test_c_dense_scalar` and `test_c_dense_gauss` re-run their k = 11 section that way in a child
    process (`--fallback`); `test_c_dense_soa` and `test_c_dense_csr` do the same with
    `--rank-fallback`.
  - The "uses a cached local table" checks skip themselves when the variable is set.
- **`leaks --atExit` on unsigned binaries.** macOS prints "Process ... is not debuggable" and still
  counts leaks. An ad-hoc signature with the `com.apple.security.get-task-allow` entitlement
  (`codesign -s - --entitlements <plist> -f <binary>`) removes the warning.
- **Memory of high labels and the byte budget.** `e(k)` at order p is dense over 1..k, C(k+p, p)
  coefficients (for example `e(100, order=4)` holds about 4.6 M). No single coefficient buffer may exceed
  `OTI_DENSE_MAX_MB` megabytes (environment variable, read once per process; default the physical memory,
  or 64 GiB when it cannot be queried; this is the default context's `max_alloc_bytes`,
  `dn_max_bytes()`): a larger request fails with `DN_ERR_MEMORY` / MemoryError before
  allocating (`dnsm_budget` in `scalar/memory.c`), since on macOS an overcommitted `malloc` would
  otherwise be killed while it is zero-filled (e.g. `e(1000, order=4)`, about 313 GiB).
- **Python semantics** (`pyoti.dense` mirrors `pyoti.sparse`'s API, like semi-sparse; its indexing is
  NumPy's from 2.0.0).
  - Indexing, creators and assignment follow NumPy (contracts 11.2-11.5): an integer drops its axis
    (`A[i]` and `A[:, j]` are 1-D), `zeros(n)` and `array(1-D)` are `(n,)`, `array(2.5)` is 0-D,
    negative indices work, `None` / `...` are supported, and `len()` / iteration run over axis 0.
    All integers give an OTI scalar. `A[key] = v` broadcasts `v` as NumPy does, so an `(n, 1)`
    column does not fit an `(n,)` target. `nrows` / `ncols` are deprecated; use `shape`.
  - `omat` basic slices, `.T` and `reshape` are views of the root; `arro` slices are copies. Portable
    code (anything run under `set_global_algebra`) neither writes through a slice expecting the parent
    to change nor relies on independence.
  - `nbases=K`, `K > 0`, reserves the layout (`nact = K`, `active_bases == (1..K)`; `MemoryError`
    above the byte budget); `nbases=0` reserves nothing, and scalar creators ignore it.
    `zeros(..., bases=...)` still sets nact = max(label).
  - `active_bases` / `get_active_bases()` are `1..nact`.
  - Directions parse as in sparse (a tuple is a list of bases; raw pairs go through `rawdir`).
  - `rom_eval(bases, deltas, mode='outer', order=None)` is unified across `semisparse`, `dense`,
    `static` (inherited from `omat`), and `sparse` (removing `rom_eval_array`/`rom_eval_object`).
    All-real deltas return `float` or real `np.ndarray`; any native OTI delta (including mixed
    real + OTI) returns an OTI scalar or SoA array; foreign objects fall back to Python evaluation.
    Backed by the shared raw-block C engine in `src/c/dense/soa/rom_eval.c`.
  - In-place operators rebind. `sum`, `abs` and `pow` shadow the builtins inside the `.pxi` files
    (use `_builtins`).
  - Printing goes through the sparse text format; `pyoti.dense.set_printoptions` forwards to (and
    changes) the sparse setting.
  - `set_trunc_order` / `get_trunc_order` stay in `pyoti.core` only: `pyoti.dense` never reads the
    global order and does not re-export them. `import pyoti` still does `from pyoti.dense import *`,
    so `pyoti.set_trunc_order` no longer exists (breaking change).

## Verification & Testing

### 1. Verify Environment Installation
Verify that third-party dependencies are properly installed and compatible:

```bash
python -c "
import numpy, scipy, cython, pandas, pyvista, gmsh, vtk, pytest
print('Core environment verification passed!')
try:
    import scikits.umfpack, sksparse
    print('Optional umfpack/cholesky solver deps available.')
except ImportError as e:
    print('Optional umfpack/cholesky solver deps unavailable (', e, '); default solver=\'SuperLU\' is unaffected.')
"
```

Note: as of the Python 3.13 migration, `scikits.umfpack`/`sksparse` conda-forge builds were re-verified as available for `python=3.13` across linux-64, osx-64, and osx-arm64 (unlike the earlier NumPy 2.0/Python 3.9 migration, where the osx-arm64 build was initially missing). If this regresses in the future, re-run the "Dependency Availability Check" above before assuming the optional `solver='umfpack'`/`solver='cholesky'` paths are broken — the default `solver='SuperLU'` path never depends on these.

### 2. Verify PyOTI Package Installation & Test Suite
Run the Python test suite from the repository root to verify imports, the direction-helper tables, and mathematical derivative accuracy:

Reference derivatives in the scalar-function tests are computed with `sympy`, a test-only dependency
(listed in `environment.yml` and the conda recipe's `test.requires`).

```bash
# Run full Python test suite
pytest tests/python
# or via test runner:
python tests/run_tests.py

# Run specific verification tests
pytest tests/python/test_imports.py        # Installation, submodules & direction-helper tables
pytest tests/python/test_sparse_scalar.py  # Scalar creation & basic arithmetic
pytest tests/python/test_sparse_scalar_functions.py  # All scalar functions/operators, up to 6th order
pytest tests/python/test_sparse_scalar_utils.py      # rom_eval, truncate, truncate_order
pytest tests/python/test_rom_eval.py                 # unified rom_eval (semisparse, dense, static, sparse)
pytest tests/python/test_sparse_array.py   # Matrix/array operations & linalg
pytest tests/python/test_sparse_array_ops.py  # Dense matso ops & linalg vs sympy, up to 4th order
pytest tests/python/test_static.py         # Static dense modules (onummXnY)
pytest tests/python/test_static_phase10.py # Phase 10 static omatmXnY subclasses & linalg
pytest tests/python/test_shared_liboti.py  # Shared liboti single-image & rpath checks
pytest tests/python/test_semisparse_scalar.py  # pyoti.semisparse scalar vs the sparse oracle
pytest tests/python/test_semisparse_soa.py     # SoA arrays (oarrss) vs the sparse oracle
pytest tests/python/test_semisparse_aos.py     # AoS arrays (arrss) vs the sparse oracle
pytest tests/python/test_semisparse_api.py     # API parity (creators, methods, indexing, out=) vs sparse
pytest tests/python/test_semisparse_order.py   # get_order_im*, extract_*, trunc_dot/sub, dot_product,
                                               #   rom_eval*, interp1d, moving_average, inv_block
pytest tests/python/test_semisparse_io.py      # save/read round trips, sparse cross-check, bad files
pytest tests/python/test_semisparse_gauss.py   # Gauss-point types (ssotife, oarrssfe) vs sotife/matsofe
pytest tests/python/test_semisparse_csr.py     # lil/csr vs sparse, matmul, solve (all four solvers)
pytest tests/python/test_dense_scalar.py   # pyoti.dense scalar vs the sparse oracle
pytest tests/python/test_dense_math.py     # functions and algebra module functions, all value types
pytest tests/python/test_dense_soa.py      # SoA arrays (omat) vs the sparse oracle, block views
pytest tests/python/test_dense_aos.py      # AoS arrays (arro) vs the sparse matrix API
pytest tests/python/test_dense_api.py      # API parity with sparse (incl. parameter names), indexing
pytest tests/python/test_dense_order.py    # get_order_im*, extract_*, trunc_dot/sub, dot_product,
                                           #   rom_eval*, get_all_ims, interp1d, moving_average
pytest tests/python/test_dense_io.py       # save/read round trips, sparse cross-check, bad files
pytest tests/python/test_dense_gauss.py    # Gauss-point types (otife, omatfe) vs sotife/matsofe
pytest tests/python/test_dense_csr.py      # lil/csr vs sparse, matmul, solve (all four solvers)
pytest tests/python/test_sparse_io.py          # matso save/read, file names, bad files
pytest tests/python/test_sparse_gauss.py       # sparse Gauss types and elm_help (oracle checks)
pytest tests/python/test_sparse_csr.py         # sparse lil/csr and the four solvers (oracle checks)
pytest tests/python/test_fem_elements.py       # every pyoti.fem element, all three algebras
pytest tests/python/test_fem_twc.py            # TWC model: Lame check, refinement, semi and dense
                                               #   vs sparse
pytest tests/python/test_parity_2_0.py         # dense / sparse / semisparse / real against NumPy and
                                               #   each other: types, shapes, values, messages, views
pytest tests/python/test_dense_det_7c.py       # dense det (sympy), singular=, stacked linear algebra
pytest tests/python/test_review_2026_11.py     # the 2026-11 review's regression tests (crashers run
                                               #   in child processes)
```

- Tests that pin a 2.0.0 compatibility rule live in `tests/python/test_compat_2_0_*.py`; they carry no
  markers once the feature has landed. A new 2.0.0 rule gets a test there with
  `@pytest.mark.xfail(strict=True)` until its implementation lands, then the marker is removed in the
  same edit as the implementation's milestone.
- A difference between the array modules that the specification does not allow is a failing row of
  `tests/python/test_parity_2_0.py`; one it allows is a strict xfail there that names the phase removing
  it. Write the parity rows before the implementation.
- `tests/python/data/v1/` holds fixtures written by 1.x (`make_fixtures.py` regenerates them with a 1.x
  build only, never with a 2.0 build); `test_files_v1.py` must stay green.
- An export (`.real`, `get_block`, DLPack, buffer) retains the C buffer, not the Python object: tests
  must not assert that the owning Python object stays alive.

### 3. Verify Native Multi-Language Tests (CTest)
Run native multi-language tests (C, Fortran, C++) with CTest or individual binaries from `build/`:

```bash
cd build
# Run all native tests via CTest
ctest --output-on-failure

# Or run individual test executables:
./tests/c/test_c_scalar
./tests/c/test_c_array
./tests/c/test_c_lapack          # LAPACK wrappers
./tests/c/test_c_sparse_linalg   # det / inv / solve / LU of OTI arrays
./tests/c/test_c_dhelp           # direction-helper tables: lazy multtabl build vs dhelp_precompute_multiply
./tests/c/test_c_semisparse_core   # index helpers: union/positions, remap vs rank, local<->global
                                    #   round trips, table sub-block vs rank, the product-table cache
./tests/c/test_c_semisparse_scalar # ssotinum_t vs the sotinum_t oracle
./tests/c/test_c_semisparse_soa    # oarrss_t (SoA) vs the arrso_t oracle
./tests/c/test_c_semisparse_aos    # arrss_t (AoS) vs the arrso_t oracle
./tests/c/test_c_semisparse_review # edge cases found in review (e.g. 0x0 SoA matrices)
./tests/c/test_c_semisparse_utils  # Phase 2 kernels vs the sotinum_t/arrso_t oracle
./tests/c/test_c_semisparse_io     # save/read format
./tests/c/test_c_semisparse_gauss  # Gauss-point types (feoarrss_t) vs per-point oarrss_t / arrso_t
./tests/c/test_c_semisparse_csr    # triplet builder, CSR spmm and solve RHS vs dense SoA
./tests/c/test_c_dense_scalar      # otinum_t vs the sotinum_t oracle and semi-sparse (k=11 child)
./tests/c/test_c_dense_soa         # oarr_t (SoA) vs the arrso_t oracle and semi-sparse
./tests/c/test_c_dense_linalg      # LU / solve / inv / det of oarr_t
./tests/c/test_c_inv_tangent       # tangent solves of inv and inverse of det, dense and semi-sparse, at all condition numbers
./tests/c/test_c_matmul_parallel   # one full matmul with its columns in parallel: same result as serial
./tests/c/test_c_dense_aos         # arro_t (AoS) vs arrso_t / arrss_t, mixed element orders
./tests/c/test_c_dense_utils       # extract, trunc_sub/matmul, dot_product, rom_eval, global layouts,
                                   #   moving_average, interp1d
./tests/c/test_c_dense_io          # save/read: bit-exact round trips, bad files, write failures
./tests/c/test_c_dense_gauss       # Gauss-point types (feoarr_t) vs per-point oarr_t / semi-sparse
./tests/c/test_c_dense_csr         # triplet builder, CSR spmm and block-solve RHS vs dense SoA
./tests/c/test_c_pthreads          # pthreads worker pool, caches, CAS races, fork/shutdown
./tests/c/test_c_static_array      # Phase 10 fixed-(k, p) static oarr_t arrays & kernels
./tests/c/test_c_static_cwrap      # C side of Fortran cwrap layout mirror
./tests/fortran/test_f_static_cwrap # Fortran cwrap layout mirror conformance
./tests/fortran/test_f_static_scalar
./tests/fortran/test_f_sparse_scalar
./tests/cpp/test_cpp_vector
./tests/cpp/test_cpp_headers
```

`tests/c/CMakeLists.txt` registers `test_c_semisparse_<name>` / `c_semisparse_<name>_test`
automatically for every `tests/c/test_semisparse_<name>.c` that exists (a `foreach` over
`core scalar soa aos review utils io gauss csr`), and likewise `test_c_dense_<name>` /
`c_dense_<name>_test` for every `tests/c/test_dense_<name>.c` (a `foreach` over
`scalar soa linalg aos utils io gauss csr review`). Adding one of those files needs no
`CMakeLists.txt` edit; a new `<name>` needs one word added to the right list.

Benchmark the direction-helper tables (import time, RSS, `mult_dir`/multiplication timings at
several orders) with:

```bash
python tools/bench_dhelp.py
```

Benchmark the semi-sparse types (scalar, AoS and SoA arrays: elementwise ops, `matmul`,
`solve`/`inv`/`det`; k in `{2, 5, 10, 20, 50, 100}` x order in `{1, 2, 3, 4, 6, 8, 10}`) against the
`pyoti.sparse` baseline and the dense `pyoti.dense` SoA arrays, each case in its own fresh process,
with:

```bash
python tools/bench_semisparse.py --quick                                  # small validation grid
python tools/bench_semisparse.py --json build/bench_semisparse_baseline.json  # full grid, saved
python tools/bench_semisparse.py --quick --compare build/bench_semisparse_baseline.json  # speedup
```

The C-level benchmarks (`tools/bench/`, no Python overhead; identical inputs on both sides and a
result check per case) are built only on request, with `-DOTI_BUILD_BENCH=ON`:

```bash
cmake -DOTI_BUILD_BENCH=ON .. && make bench_semisparse_scalar bench_semisparse_arrays
./tools/bench/bench_semisparse_scalar [--quick] > scalar.csv   # ssotinum_t vs sotinum_t
./tools/bench/bench_semisparse_arrays [--quick] > arrays.csv   # arrss_t / oarrss_t vs arrso_t
```

### 4. Verify Native C & Fortran Examples
Run native example executables from the `build/` directory:

```bash
cd build
./examples/basic_scalar_c
./examples/basic_array_c
./examples/basic_scalar_f
./examples/ex1_oti_core
./examples/ex2_sparse_n1
./examples/ex3_static_m1n2
```

### 5. Verify Python Examples
Run example scripts from the repository root:

```bash
python examples/python/quick_example.py
python examples/python/basic_scalar.py
python examples/python/basic_array.py
python examples/python/basic_highorder.py
python examples/python/basic_linalg.py
```





### 6. Verify the Conda Package Build

The recipe verifies its own compilation, so a full package build is the closest local equivalent of
what CI does:

```bash
CONDA_SOLVER=libmamba conda build conda --override-channels -c conda-forge --output-folder dist
```

Use `--override-channels`: a `.condarc` that lists only the `defaults` channels (with the classic
solver) makes the plain `-c conda-forge` form fail with an opaque "Unsatisfiable dependencies for
platform ...: {'__unix', '__osx', ...}" message. CI is conda-forge only, so this mirrors it.
Prefer running from a clean export (`git archive HEAD | tar -x -C <dir>`) so a local `build/` tree
is not copied into the recipe's work directory.

- **Build phase** runs `ctest --output-on-failure` after `make`, covering the C, Fortran and
  C++ suites in the build environment. The script starts with `set -ex`, so any failure aborts the
  build instead of producing a package.
- **Test phase** runs `pytest tests/python -v` against the *installed* package, plus the version
  consistency checks. `tests/python` and `VERSION` reach that phase through the recipe's
  `source_files:`; the build tree no longer exists there.

## Generating the Documentation

Step-by-step instructions live in `doc/README.md`; this section adds the gotchas found in
practice that aren't spelled out there.

- **Folder layout:** `doc/Makefile` hardcodes `BUILDDIR = ../../otilib-gh-pages/` (relative to
  `doc/`), i.e. a sibling of this repo's own checkout, not a subfolder inside it. Before building,
  clone the `gh-pages` branch there:
  ```bash
  cd .. && git clone -b gh-pages https://github.com/mauriaristi/otilib otilib-gh-pages
  ```
- **Compiled library required first:** `doc/source/pyoti.rst` uses autodoc, which imports the
  real `pyoti` package. `build/` must already be compiled and linked (`conda develop .` from
  `build/`, see Build Workflow above) before running `make html`, or the module page fails to
  generate.
- **`pandoc` is not in `doc/requirements.txt`:** nbsphinx needs it too. A `pandoc` on `PATH`
  outside the `pyoti` env (e.g. in `base`) is not picked up by `conda run -n pyoti`; install it
  into the env explicitly:
  ```bash
  conda install -n pyoti -c conda-forge pandoc --solver rattler
  ```
- **Tutorial notebooks are not tracked under `doc/source/notebooks/`:** copy them in before
  building:
  ```bash
  cp examples/notebooks/*.ipynb doc/source/notebooks/
  ```
- **`doxygen` is not in `environment.yml` or `doc/requirements.txt`:** it's a system tool invoked
  as a subprocess by the `breathe`/`exhale` Sphinx extensions, not a Python package. Install it
  into the `pyoti` env explicitly:
  ```bash
  conda install -n pyoti -c conda-forge doxygen --solver rattler
  ```
- **C API pages are generated automatically during `make html`, not as a separate step:**
  `doc/source/Doxyfile` (`exhaleUseDoxyfile = True`) is invoked by Exhale directly from the Sphinx
  build; it walks `include/oti/` (excluding `include/oti/static/` — see the note in
  `doc/source/capi.rst`) and Breathe/Exhale turn the resulting Doxygen XML into a full page tree
  with zero hand-maintained per-file RST. Output lands in `doc/source/doxyoutput/` (raw Doxygen
  XML) and `doc/source/capi_generated/` (Exhale's generated RST), both gitignored and regenerated
  fresh on every build. Exhale does not purge `capi_generated/` before regenerating, so a renamed
  or removed header can leave a stale page behind; if the C API section looks out of date after
  such a change, `rm -rf doc/source/doxyoutput doc/source/capi_generated` before rebuilding.
- **Build:**
  ```bash
  cd doc && conda run -n pyoti make html
  ```
  Output lands in `../../otilib-gh-pages/html/` (the sibling clone), not a local `_build/`.
- **Publishing the built site (`doc/README.md` step 4):** move `html/*` into the
  `otilib-gh-pages` clone's root, replacing the old rendered pages, keeping only `.git`,
  `Makefile` and `README.md` from the previous state — then restore `.nojekyll` (an empty file
  GitHub Pages needs so `_static/`, `_sources/` and `_modules/` aren't swallowed by Jekyll; it
  does not survive a naive "keep only html/Makefile/README.md" cleanup because it lived at the
  clone's root, not inside `html/`):
  ```bash
  cd ../../otilib-gh-pages
  find . -maxdepth 1 ! -name . ! -name html ! -name Makefile ! -name README.md ! -name .git -exec rm -rf {} +
  cp -a html/. . && rm -rf html
  touch .nojekyll
  ```
  Do this as a single `cp -a` / `rm -rf`, not an incremental per-file `mv` loop: if any item at
  the destination already exists (e.g. a stale same-named directory left over from a previous
  build), `mv` silently fails on just that item and leaves old and new content mixed with no
  obvious error.
- Review the generated site locally (open `otilib-gh-pages/index.html` in a browser) before
  committing and pushing the `gh-pages` branch.






## Python and cython coding Standards & Style Guide

Whenever writing, generating, or modifying Python code, strictly adhere to the following formatting and 
documentation rules:

### 1. Indentation & Line Limits
- **Indentation:** Exactly 4 spaces per indentation level. Never use tabs.
- **Line Length:** Maximum 106 characters per line. Every line must strictly fit within 106 characters. If an expression, call, comment, or docstring exceeds 106 characters, split it cleanly across multiple lines.


### 2. Explicit Block Closing Comments
- Always include a newline before starting a major coding block (`for`, `while`, `if`, `try`, `with`), and a new line after the major block starts. 
- Close every major block (`def`, `class`, `for`, `while`, `if`, `try`, `with`) with an explicit comment matching the exact indentation level of the opening statement.
- The comment format is `# end <keyword>`:
  - Functions / Methods: `# end function`
  - Classes: `# end class`
  - Loops: `# end for`, `# end while`
  - Conditionals: `# end if`
  - Context & Exceptions: `# end with`, `# end try`
- Add a new line before and after the `# end <keyword>` comment.

### 3. Function/method/class implementation Delimiters

Every function, method or class implementation in a source file must be visually framed using single-line horizontal dividers starting at the declaration indentation level and ending **exactly at the 106 character marks**:

- **Top Divider (Opening):** Use an asterisk line preceded by `# ` (Fill with characters until you reach the 106 character mark).
  - The top divider must be placed in the line before the declaration except there is any decorator of a function.
- **Bottom Divider (Closing):** Use a hyphen line preceded by `# ` (Fill with characters until you reach the 106 character mark).
  - The bottom divider must be placed in the line after the `# end <keyword>` comment. Add a new line after this delimeter.


### 4. NumPy-Style Docstring Format
Every module, class, function, and method must include a NumPy-style docstring:
- **docstring structure:** Always format all docstrings (including single-line docstrings) with the opening and closing triple quotes on their own separate lines. Never place triple quotes on the same line as the docstring text.
- **One-line summary:** First line directly summarizes the action or behavior.
- **Extended summary (optional):** Additional context or formula details after a blank line.
- **Parameters section:** Header `Parameters` underlined with dashes (`----------`).
  - Format: `<param_name> : <type>` followed by indented explanation.
  - For class methods, **omit `self`** from the `Parameters` list.
- **Returns section:** Header `Returns` underlined with dashes (`-------`).
  - Format: `<return_type>` or `<name> : <type>` followed by description. Omit section if the function returns `None`.
- **Examples section:** Header `Examples` underlined with dashes (`--------`), containing doctests or usage code.




## Code Style & Architecture Guidelines for C/C++

This repository enforces a specific code organization, documentation, and formatting style. When generating, editing, or refactoring C or C++ code in this project, you must adhere strictly to the rules below.

### 1. Line Width & Formatting Boundary

- **Maximum Line Length:** Strictly **106 columns**.
- No line of code, comment, or divider may exceed 106 characters.
- Pointers adhere to C style with the asterisk bound to the identifier (`type *var` or `type* var` consistently matching the enclosing file).
- Constness must be explicitly specified for read-only pointer arguments (`const sotinum_t *num`).

### 2. Function/method/class Implementation Delimiters (`.c` / `.cpp`)

Every function, method or class implementation in a source file must be visually framed using single-line horizontal dividers of **exactly 106 characters**:

- **Top Divider (Opening):** Use an asterisk line preceded by `// ` (total length: 106 characters).
- **Bottom Divider (Closing):** Use a hyphen line preceded by `// ` (total length: 106 characters).
- Follow with **two blank lines** before the next function.

#### Reference Template:
```c
// ******************************************************************************************************
sotinum_t soti_sum_oo(const sotinum_t *num1, const sotinum_t *num2, dhelpl_t dhl) {
    sotinum_t res, tmp;

    tmp = soti_base_sum(num1, num2, dhl);
    res = soti_copy(&tmp, dhl);

    return res;
}
// ------------------------------------------------------------------------------------------------------
```
(Note: //  followed by 103 characters of * or - equals exactly 106 characters).

### 3. Header Documentation & Function Declarations (.h / .hpp)
All public functions must be documented in the header file using standard Doxygen syntax while respecting the project's visual divider conventions.

#### Rules for Headers:
 No Shared Doc Blocks: Never write a single Doxygen comment block intending to describe multiple subsequent function declarations. Each distinct function must have its own Doxygen block.

- **Variant Grouping:** For overloaded variants (e.g., OTI-OTI, Real-OTI, In-place _to variants), cluster them using Doxygen @name member groups (`/** @name ... @{ */ and /** @} */`).
- **Closing Divider:** Place a 106-character hyphen divider (`// -----`...) after a function or logical group of related declarations.
- **Parameter Directionality:** Every pointer parameter must explicitly state directionality: `@param[in]`, `@param[out]`, or `@param[in,out]`.
- **Memory Ownership Contracts:** If a function allocates memory on the heap (e.g., via copy, alloc, init), the `@return` tag must explicitly state allocation behavior and the corresponding deallocator function (e.g., `soti_free()`).

#### Reference Template:
```c
/**
 * @name Sparse OTI Addition Variants
 * Functions for summing OTI numbers with other OTI numbers or scalar real coefficients.
 * @{
 */

/**
 * @brief Adds two sparse OTI numbers (allocating variant).
 *
 * Computes the sum of @p num1 and @p num2. Allocates a new internal coefficient
 * buffer that must be released by the caller.
 *
 * @param[in] num1 Pointer to the first OTI operand. Must not be NULL.
 * @param[in] num2 Pointer to the second OTI operand. Must not be NULL.
 * @param[in] dhl  Direction helper list object defining dimensions and truncation.
 *
 * @return Newly allocated sotinum_t structure. Caller owns memory and must free
 *         via soti_free().
 *
 * @see soti_sum_oo_to() for the non-allocating variant.
 */
sotinum_t soti_sum_oo(const sotinum_t *num1, const sotinum_t *num2, dhelpl_t dhl);

/**
 * @brief Adds two sparse OTI numbers in-place into an existing destination buffer.
 *
 * Performs addition without heap allocations by writing directly into @p res.
 *
 * @param[in]  num1 Pointer to the first OTI operand.
 * @param[in]  num2 Pointer to the second OTI operand.
 * @param[out] res  Pre-allocated destination structure where result is stored.
 * @param[in]  dhl  Direction helper list object.
 *
 * @note @p res may safely alias @p num1 or @p num2.
 */
void soti_sum_oo_to(const sotinum_t *num1, const sotinum_t *num2, sotinum_t *res, dhelpl_t dhl);

/** @} */
// ------------------------------------------------------------------------------------------------------
```

### 4. Alignment & Columnar Formatting
Align arguments in multiline function declarations when defining groups of variant APIs to maintain clean visual scan paths.

Keep inline comments succinct and place them directly above the relevant operations or on the same line if within the 106-column budget.

### 5. Calling LAPACK / BLAS

- **Never call LAPACK or BLAS symbols (`dgetrf_`, `dgetrf$NEWLAPACK`, `cblas_*`, ...) from C
  directly**, and never include vendor headers (`<Accelerate/Accelerate.h>`, `lapacke.h`). Use the
  `oti_d*` wrappers declared in `include/oti/core/lapack.h`. They are C functions
  (`src/c/core/lapack.c`) that call the routine through the provider table and pass every CHARACTER
  argument's hidden length explicitly (R's `FCONE` pattern) when the provider needs it
  (`OTI_STRLEN_END_SIZE_T`; Accelerate's `$NEWLAPACK` interface takes none, `OTI_STRLEN_NONE`).
- A new routine means a slot in `oti_lapack_provider_t`, its symbol in
  `src/c/core/lapack_provider.c` (the `OLP_ROUTINES` list), a wrapper with both prototypes, its
  Doxygen block in `lapack.h`, and a case in `tests/c/test_lapack.c` on OpenBLAS and Accelerate
  (`-DOTI_BLA_VENDOR=Apple`), plus its flags in the fake-provider check of that test.
- The build-time vendor and convention are generated into `oti/core/lapack_config.h`; the probe
  (`oti_lapack_provider()`, once) confirms Accelerate through `dladdr` and reads the optional
  thread controls (`oti_blas_caps()`). Callers pass legal arguments only: reference XERBLA stops the
  process. Leading dimensions are `>= max(1, rows)` even for empty matrices, and empty problems
  never reach a wrapper; `-DOTI_LAPACK_DEBUG` asserts the preconditions in the wrappers.
- Size checks, three kinds:
  - Every value passed to a wrapper as an `int` (dimension, leading dimension, right-hand-side
    count such as `ncols * N_ord`) goes through `oti_lapack_fits()` before it is narrowed;
    signed values (ndarray strides as increments) through `oti_lapack_fits_i64()`, and the ndarray
    dispatchers also against `oti_lapack_int_limit()` (lowered in tests).
  - Workspace queries (`lwork = -1`) are converted with `oti_lapack_lwork()` (rejects NaN,
    negative, above `INT_MAX`).
  - Byte counts of work buffers are checked for `size_t` overflow before `malloc`
    (`lu_buffer_bytes()` in `src/c/sparse/array/algebra_lu.c`); `oti_lapack_fits()` does not
    cover them.
- Linear algebra functions return a status: `info > 0` from `dgetrf` (singular real part) or an
  `OTI_LINALG_ERR_*` code (< 0, `include/oti/sparse/array/algebra_lu.h`). The Python layer maps it
  to an exception (`_raise_linalg_status` in `sparse/linalg.pxi`); never `exit()` on it.

### 6. Performance & Link-Time Optimization (LTO) Awareness
- **Elemental Mathematical Kernels:** Small helper routines (degree checks, monomial table lookups, coefficient index calculations) that are called inside inner loops must be declared static inline in internal header files rather than being isolated as non-inline functions in separate compilation units.
- **Separation of Concerns:** Keep files modular and grouped by algebraic domain (e.g., static/dense vs. dynamic/sparse vs. basis indexing). Do not collapse entire modules into single monster files purely for inlining purposes; rely on CMake INTERPROCEDURAL_OPTIMIZATION (IPO/LTO) to inline across translation units.
