# Changelog

All notable changes to OTIlib are documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and this project
adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

The version is held in the root `VERSION` file, which is the single source of truth for the C
header, the Fortran module, the Python package and the conda recipe. Use
`python tools/bump_version.py <major|minor|patch|X.Y.Z>` to bump it.

## [Unreleased]

### Added

- **Diagonal OTI algebras (`pyoti.diagonal.semisparse`, `pyoti.diagonal.dense`):**
  - Truncated-interaction OTI algebras ($e_i e_j = 0$ for $i \neq j$) with strictly linear
    $1 + k \cdot m$ storage, order-major layout, zero precomputed multiplication tables, and zero
    `dhelpl_t` dependency in arithmetic, elementary functions, linear algebra, and `rom_eval`.
  - Metadata kinds `OTI_META_DIAG_DENSE = 2` and `OTI_META_DIAG_BASES = 3` (reserving
    `OTI_META_DIAG_SPARSE = 4` for future per-basis orders) with family checks in `oti_meta_fits()`.
  - Diagonal semi-sparse (`dssotinum`, `oarrdss`, `arrdss`, `dssotife`, `oarrdssfe`,
    `csr_matrix`/`lil_matrix`, `elm_help`) and diagonal dense (`dotinum` without `p_bases`, `domat`
    reusing the shared `oarrdss_*` SoA engine, `arrdo`, `dotife`, `domatfe`, `csr_matrix`/
    `lil_matrix`, `elm_help`) with full v2.0.0 parity: n-D `ndarr_t` indexing/views/broadcasting,
    read-only `.real` / `get_block`, PEP 3118 & DLPack exports, Tier-1 batched `dgetrs` and Tier-2
    residual-lifting linear algebra, unified `rom_eval`, and `residual.py` integration.
  - Closed-form hockey-stick conversions (`rank(u,...,u) = C(u+p, p) - 1`) between diagonal and
    `full.{dense,semisparse,sparse}` (lossless embedding diagonal -> full; pure-direction
    projection full -> diagonal).
  - `'OTG'` v1 binary save/read format (`DGIO_SUB_BASES = 1`, `DGIO_SUB_DENSE = 2`, UTF-8 paths,
    pre-allocation bounds validation).
  - `examples/python/fem_twc.py` support for `--algebra diagonal-semisparse` (alias `diagonal`) and
    `--algebra diagonal-dense`, plus `tools/bench_diagonal.py` covering plain `(k, m)` sweeps,
    equivalent pure-derivative runs, matched total-derivative-count comparisons, conversions,
    `fem_twc.py`, and multi-thread scaling.

### Changed

- **Package & source-tree layout:** Organized algebras under `full/{dense,semisparse,sparse}` and
  `diagonal/{dense,semisparse}` across `include/oti/`, `src/c/`, `include/pyoti/`, and
  `src/python/pyoti/`. `pyoti/__init__.py` registers `sys.modules` compatibility aliases for
  `pyoti.{dense,semisparse,sparse}` pointing to `pyoti.full.*` (zero duplicate `.so`s), and
  1-line forwarding headers remain at `include/oti/{dense,semisparse,sparse,diagonal}.h`.
  `pyoti.diagonal` exposes submodules only (`dense`, `semisparse`).

- **Faster, quieter builds:** the conda recipe and the Fortran compiler matrix use Ninja, Cython modules
  no longer wait for the Fortran libraries (CMake 3.27+), and `otim3n4.f90` compiles with `-O2` plus the
  vectorizer and `-O3`'s inlining limits (about half the compile time, no slower at run time). Removed
  about 240 C warnings (unused variables, formats, missing prototypes) from the sources and the static
  code generator, and the macOS `compact unwind` linker warnings of gfortran objects.

### Fixed

- **Parallel build race:** `real_utils`, `master_parameters`, `otistatic` and `otiarrinter` compiled the
  same Fortran modules into one directory, so `make -j` failed at random (`Cannot rename module file`,
  `Error copying Fortran module`). Only `otistatic` compiles them now; `libreal_utils.a` and
  `libmaster_parameters.a` are no longer built.
- **`pyoti.sparse.abs()` of a real array** raised `AttributeError`.
- **Truncated `matso` files:** reading a file shorter than its header states stops with an error instead
  of using uninitialized data.
- **Static `*_get_order_address()` / `*_get_ndir_order()`** return `NULL` / 0 for an order the type does
  not hold, instead of an uninitialized value.
- **Semi-sparse arrays silently lost coefficients with large base labels:** `array(z)`, `array([z])`
  and `A[i] = z` in `pyoti.semisparse` (`oarrss_from_ssoti_to()`, `oarrss_set_item()`,
  `oarrss_index_set_o()`) dropped every direction whose global index does not fit in 64 bits (e.g.
  labels 999 and 1000 at order 8) without an error. `oarrss_put_elem()` now maps directions between
  the two local layouts and never forms a global index.
- **Diagonal C element writes lost data silently:** `oarrdss_set_item()` and `oarrd_set_item()` dropped
  the orders above the array's truncation order; they now grow the array, as `oarrdss_index_set_o()`
  does. A write that would have to grow the array through a view returns `OTI_ERR_BUSY`, a base missing
  from the layout returns `OTI_ERR_ARGUMENT`, and `(i, j)` writes to an array of rank above 2 return
  `OTI_ERR_INDEX`. Python results are unchanged.
- **Diagonal scalars over a real number:** `x / val` in `pyoti.diagonal.{semisparse,dense}` divides every
  coefficient instead of multiplying by `1 / val`, so scalars and AoS arrays give the same digits as SoA arrays.
- **Wrong diagonal `det` outside the range of double:** 3x3 determinants and `singular='exact'` returned a
  finite wrong value instead of `inf` or 0 when the determinant overflowed or underflowed.

### Performance

- **Semi-sparse element assignment:** the same change removes a search per factor of every direction.
  Writing a scalar with 5 bases at order 16 (20,349 coefficients) into an element with the same bases
  took about `70 ms` and now takes `0.005 ms`; into 6 bases with a gap it takes `0.18 ms`.
  `tools/bench_semisparse.py` has new `assign` cases for the `semisparse_soa` backend.
- **Diagonal element assignment:** `A[i] = z` in `pyoti.diagonal.{semisparse,dense}` writes the element
  in place instead of through a temporary array: `30 us` to about `0.5 us` with 100 bases at order 8,
  `2.5 us` to `0.1 us` with 10 bases at order 6 (`tools/bench_diagonal.py`, element assignment table).
- **Diagonal elementwise operations:** array `mul`, `div`, `exp`, `log` (also `log10`, `logb`), `sqrt`,
  `sin`, `cos`, `sinh` and `cosh` compute all orders of a basis in one pass over the elements when the
  truncation order is 2 to 6 (2 to 5 for the paired sine and cosine) and the operands are active up to
  it. Results are bit-identical. For 1,000 to 20,000 elements on an Apple M4 Pro with 1 thread they are
  1.4 to 2 times as fast on average. The kernels (`soa/kernels_onepass.c`) are generated by
  `tools/gen_diagonal_kernels.py`; the thread planner uses measured costs for them.
- **Diagonal `det`:** in `pyoti.diagonal.{semisparse,dense}`, `det(A)` of 2x2 and 3x3 matrices uses direct
  formulas (about 4 and 15 times as fast on average). From 4x4 on, only the traces of the matrix products
  are computed, and the real inverse is formed once when the matrix is well conditioned (about 2.6 times
  as fast on average for 4 to 16 bases with OpenBLAS, 1.3 times when ill conditioned). Stacked `det` uses
  the same code. 2x2 results are bit-identical; others can differ in the last digits.
- **Diagonal `inv`:** `inv(A)` in `pyoti.diagonal.{semisparse,dense}`, single and stacked, multiplies by
  the real inverse it already has instead of solving with the LU factors at every order, and uses
  unrolled loops for small matrices. For well-conditioned matrices on an Apple M4 Pro with 1 thread it is
  on average 3 times as fast for 2x2 and 3x3 and 1.8 times for 4x4 to 32x32 with OpenBLAS (2.3 and 1.5
  times with Accelerate). Columns where the product would lose accuracy are still solved with the LU
  factors, so ill-conditioned matrices gain less, and some take longer than before: up to 12% with
  OpenBLAS and 30% with Accelerate. The real part is bit-identical; derivatives can differ in the last
  digits.
- **Diagonal arrays with real numbers:** `a * 2.0`, `a / 2.0`, `a + 2.0`, `a - 2.0`, `2.0 - a` and `-a` in
  `pyoti.diagonal.{semisparse,dense}` compute the result in one pass instead of copying the array first,
  and work in place without a temporary array when the output is the input (`mul(a, 2.0, out=a)`). Python
  floats and integers also skip a slow type check. With 4 bases at order 2 on an Apple M4 Pro,
  `a * 2.0` is about 2 times as fast for 1 to 256 elements and 2 to 3.5 times for 1,024 to 16,384.
  Results are bit-identical.
- **Arrays with Python floats and integers:** operations such as `a * 2.0` skip a slow type check in SoA and
  AoS arrays of `pyoti.full.{dense,semisparse}` and in AoS arrays of `pyoti.diagonal.{dense,semisparse}`. Each
  operation takes about 130 ns less with a float and 60 ns less with an integer, so `a * 2.0` on one element
  takes 0.13 us instead of 0.26 us (`pyoti.full.dense`, 4 bases at order 2, Apple M4 Pro). Results are
  bit-identical.
- **Division of full SoA arrays:** array, number or scalar divided by an array in
  `pyoti.full.{dense,semisparse}` solves `b * q = a` order by order instead of computing `1 / b` with the
  general function code and multiplying. For 256 to 20,000 elements at order 2 or higher, `a / b` is about 5
  times as fast on average and `1 / b` about 4 times (1.4 to 17 times depending on the bases and order, Apple
  M4 Pro, 1 thread); single elements gain 1.2 to 3 times. The last digits of quotients change; the real part
  now equals NumPy's. Elements where the divisor or the numerator is 0, infinite or NaN can hold `inf`, `nan`
  or 0 in other derivatives than before, and 0 / 0 gives `nan` also when the whole numerator is 0 (it gave 0).
- **Inverse of full SoA matrices:** `inv(A)` in `pyoti.full.{dense,semisparse}`, single and stacked, multiplies
  by the real inverse it already has instead of solving with the LU factors at every order. For
  well-conditioned 8x8 to 32x32 matrices on an Apple M4 Pro with 1 thread it is on average 1.6 times as fast
  with OpenBLAS and 1.25 times with Accelerate; other sizes from 2x2 to 100x100 gain up to 1.8 times.
  Columns where the product would lose accuracy are still solved with the LU factors, so ill-conditioned
  matrices take about as long as before (up to 12% longer for some). The real part is bit-identical;
  derivatives can differ in the last digits.
- **Determinant of full SoA matrices:** `det(A)` in `pyoti.full.{dense,semisparse}`, single and stacked, for
  4x4 and larger multiplies by the real inverse when the real part is well conditioned, and computes only
  traces at the highest order. For well-conditioned 8x8 to 32x32 matrices with 4 or more bases on an Apple M4
  Pro with 1 thread it is on average 3.6 times as fast with OpenBLAS and 2.3 times with Accelerate; more bases
  and higher orders gain more. Ill-conditioned matrices use the LU factors as before, with the same or a
  shorter time in most cases (up to about 10% longer with few first-order derivatives and Accelerate). The
  real part is bit-identical; derivatives can differ in the last digits.
- **`matmul` of full SoA arrays:** one `A @ B` of 2-D arrays in `pyoti.full.{dense,semisparse}` computes ranges
  of result columns in parallel on the OpenMP threads when that is faster than the threads of BLAS. With 8
  threads on an Apple M4 Pro and 4 or 10 bases at order 2 it is 2.4 to 3.0 times as fast for 48x48 to
  100x100 and 1.3 to 2.2 times for 128x128 to 200x200 with OpenBLAS, and 1.2 to 1.9 times for 100x100 to
  200x200 with Accelerate. Small and very large matrices, and products with a real or nearly real left
  operand, mostly run as before. Results are bit-identical to the serial path. `OMP_NUM_THREADS=1` turns it off;
  use it when the program calls `matmul` from several threads or processes of its own.
- **Diagonal `matmul`:** one `A @ B` of 2-D arrays in `pyoti.diagonal.{semisparse,dense}` runs its bases in
  parallel on the OpenMP threads when that is faster than the threads of BLAS. With 8
  threads and 16 bases on an Apple M4 Pro it is 1.9 to 4.9 times as fast for 32x32 to 128x128 and 1.2 times
  for 256x256 with OpenBLAS, and 1.5 to 2.4 times for 100x100 to 256x256 with Accelerate.
  Small, thin and very large matrices, and products with few bases, run as before. Results are
  bit-identical to the serial path on the M4 Pro; with OpenBLAS on x86 (not tested) the last digits could
  differ for inner dimensions of 257 to 512. `OMP_NUM_THREADS=1` turns it off; use it when the program calls
  `matmul` from several threads or processes of its own.
- **Compact local table dispatch in `sshelp_get_pair()` (`src/c/core/semisparse_helper.c`):**
  Stopped eagerly triggering `dhelp_get_multtabl()` for small `k` at order `>= 4`; `sshelp_get_pair()`
  now reuses a global `dhelp` table only when it is already materialized and its stride is within
  `4 * N_q(k)`, otherwise building a compact `(k, min(p,q), max(p,q))` table in `sshelp_cache`
  (with explicit `uint64_t` overflow guards in `sshelp_cache_build()`). On cold `fem_twc.py`
  (`8×8`, `order=4`, `k=6`, 1 thread): `full.semisparse` cold wall dropped `0.318 s -> 0.094 s`
  (**3.4×** faster) and peak RSS dropped `496 MiB -> 169 MiB` (**2.9×** lower); `full.dense`
  cold wall dropped `0.320 s -> 0.099 s` (**3.2×** faster) and peak RSS dropped
  `501 MiB -> 207 MiB` (**2.4×** lower).
- **Diagonal SoA vectorization & 2-D parallelism (`src/c/diagonal/semisparse/soa/`):** Tiled
  element-innermost (`DGOK_TILE_ELEMS = 128`) SIMD loops with once-per-element real/Taylor1D
  precomputation (Method B for all `act == 1` inputs) and a deterministic 2-D `(basis, elem_chunk)`
  task grid (`oti_exec_plan` + `oti_parallel_for`). On `N=1024`, 1 thread, `exp` improved
  **3.9×–16.3×** and `sin` improved **2.9×–17.6×** over the initial diagonal implementation;
  on `N=4096, k=64, m=6`, 8-thread scaling rose from `0.82×–0.99×` to **5.98×–6.21×**
  (`46.6×–55.7×` combined 8T gain on `soa_exp`).
- **Headline diagonal vs full speedups (`tools/bench_diagonal.py`, warm medians, macOS arm64, 1 thread):**
  - Plain SoA `N=1024, (16, 4)` vs `full.semisparse`: `mul` **310×**, `div` **1,019×**,
    `exp` **994×**, `sin` **505×**; scalar `(16, 4)`: **112×–325×**.
  - Disjoint high-label bases (`[1..8]` vs `[51..58]`, `m=4`): `diagonal.semisparse` beats
    `full.semisparse` by **262×–381×** and `diagonal.dense` by **7.7×–13.8×**.
  - `fem_twc.py` (`8×8`, `order=4`, `k=6`, warm median of 5 runs after 1 cold warmup):
    - `diagonal.semisparse` vs `full.semisparse`: warm wall `0.0202 s -> 0.0092 s` (**2.2×**),
      `K_asm` `0.0087 s -> 0.0046 s` (**1.9×**), peak RSS `169 MiB -> 162 MiB`.
    - `diagonal.dense` vs `full.dense`: warm wall `0.0302 s -> 0.0123 s` (**2.5×**),
      `K_asm` `0.0215 s -> 0.0077 s` (**2.8×**), peak RSS `207 MiB -> 162 MiB`.
  - Equivalent `k×` 1-parameter `full(1, m)` runs (`1× diag(k, m)` vs `k× full(1, m)`):
    **4.1×–8.5×** faster on SoA `exp`, **1.04×–4.8×** faster on linear algebra (`solve`, `eigh`,
    `inv`, `qr`, `det`), and **3.3×–4.6×** (`fss`) / **2.8×–3.9×** (`fd`) faster on warm
    `fem_twc.py` compute time across orders 2–4.
  - Matched total derivative count (`k_d * m ≈ C(k_f + m, m) - 1`): `diagonal` is **1.31×–6.85×**
    faster per derivative on SoA `exp` (`fss / dss`) and **5.1×–7.0×** faster per derivative on
    scalar `(m=4, D≈496)`.

## [2.0.0] - 2026-12-20

OTIlib 2.0.0 breaks the Python API: see Breaking, and
[Migrating to OTIlib 2.0](doc/source/migrating_to_2_0.rst).

### Breaking

Details, before/after recipes and a checklist: [Migrating to OTIlib 2.0](doc/source/migrating_to_2_0.rst).

1. **NumPy indexing** in `pyoti.dense`, `pyoti.semisparse`, `pyoti.sparse` and `pyoti.real.dmat`:
   an integer index drops its axis (`A[i]` is 1-D, `A[:, j]` is 1-D), negative indices work
   everywhere, `None` / `...` are supported, and `len()` / iteration run over the first axis. All
   integers give an OTI scalar. The Gauss types keep the matrix indexing rule.
2. **Creators return NumPy shapes**: `zeros(n)` and `array(1-D)` give `(n,)`, and `array(scalar)`
   gives a 0-D array. Write `zeros((n, 1))` for a column.
3. **Assignment broadcasts as NumPy does**: an `(n, 1)` column no longer fits an `(n,)` target.
4. **Views**: in `pyoti.dense` (`omat`) and `pyoti.semisparse` (`oarrss`) basic slices, `.T` and
   `reshape` are views and writes reach the parent. Whether a slice result shares memory is
   algebra-dependent; do not rely on either.
5. **Read-only exports**: `.real` (all algebras), `get_block` and `csr_matrix.real` (all three
   algebras) are read-only. Use `.copy()`, `get_block(d, writeable=True)` or
   `csr_matrix.get_real(writeable=True)`. Unchanged: sparse Gauss `.real` (a `dmatfe` object) and
   `dmat.to_numpy()`.
6. **Growth with live views or exports raises `BufferError`** (dense, and now semi-sparse). Size
   arrays up front with `reserve`, `nbases=` / `bases=` / `order=`.
7. **`nbases=` reserves the layout** of dense arrays (`active_bases` reports `1..nbases`; `nbases=0`,
   the default, reserves nothing; a hint too large for the memory budget raises `MemoryError`) and of
   `elm_help` helper fields. Scalar creators are unchanged.
8. **1-D products follow NumPy**: `dot(x, y)` of 1-D arrays is a scalar, and `A @ x` is 1-D.
9. **Saved files are version 2**: 1.x cannot read them; 2.0 reads 1.x files.
10. **`nrows` / `ncols` are deprecated**; use `shape`.
11. **Static array classes follow `pyoti.dense`** (Phase 10): all 17 `omatmXnY` classes now
    subclass `pyoti.dense.omat` and share its NumPy indexing, n-D shapes, views, read-only exports,
    broadcasting, linear algebra, and `'OTD'` v2 `save`/`read`. Static scalars are unchanged.
12. **Unified `rom_eval`** (`pyoti.semisparse`, `pyoti.dense`, `pyoti.static`, `pyoti.sparse`):
    `rom_eval_array` and `rom_eval_object` are removed and replaced by a single
    `rom_eval(bases, deltas, mode='outer', order=None)` on both scalars and arrays. All-real deltas
    return a Python `float` (0-D) or real `float64` `numpy.ndarray` (`ndim >= 1`) instead of a real
    OTI object. Any native OTI delta (including mixed real + OTI) returns an OTI scalar or SoA
    array; foreign Python objects (e.g., SymPy symbols, cross-algebra OTI values) use a pruned
    Python-object fallback. `mode='outer'` (default) yields batch-first `S_pts + S_F`;
    `mode='elementwise'` yields `broadcast(S_F, S_pts)`. Duplicate or zero base labels raise
    `ValueError`.

New, not breaking: `layout=` (`'C'` / `'F'`; default `'F'` for SoA arrays) in the creators, and
`reserve()`.

### Added

- n-dimensional double arrays in the real module, C only so far (`include/oti/real/ndarray.h`,
  `src/c/real_ndarray.c`, `src/c/real/ndarray/`):
  - `ndarr_t` descriptors (rank 0 to 32, strides in elements, possibly negative or zero) over a
    reference-counted `nd_buffer_t` with an atomic state word, exports and a layout lock for growth;
  - a descriptor validator, checked size arithmetic, the PEP 3118 / DLPack format table, `nd_import`
    (zero-copy or converting), overlap queries and the `oti_view` mapping;
  - creators (`empty`, `empty_like`, `zeros`, `ones`, `full`, `eye`, `arange`, `linspace`), strided
    allocation (`nd_alloc_strided`, e.g. the dense SoA block layout), a checked relayout after growth
    (`nd_set_layout`), `copy`, `reshape`, `ascontiguous`, `asfortran`, and basic views (integer,
    slice, newaxis, ellipsis, transpose, swapaxes, squeeze, expand_dims, read-only broadcast_to and
    diagonal);
  - a multi-operand strided iterator; elementwise `+ - * /`, `pow`, `maximum`, `minimum` with
    broadcasting, scalar operands and `out=` (NumPy aliasing semantics), results in the memory
    layout of the inputs; 30 unary math functions; `assign` and `fill`;
  - every buffer the library allocates can grow while it is not shared.
- Execution layer (`include/oti/core/exec.h`, `src/c/core/exec.c`): `oti_ctx` contexts with byte
  budgets and per-thread / per-context last errors, `oti_status_string`, and `oti_serial_for` /
  `oti_parallel_for` with fixed chunking and the lowest-failing-chunk error rule (serial and
  OpenMP backends).
- Library-wide status codes, `include/oti/core/status.h`.
- Reductions (`sum`, `prod`, `min`, `max`, `argmin`, `argmax`, `mean`, `var`, `std`, `any`, `all`)
  with `axis` / `keepdims` / `out=`, bit-identical at every thread count; comparisons into `uint8`
  masks and mask operators; parallel elementwise and reduction kernels chosen by a cost model
  (`oti_exec_plan`), and a fast path for operands of one layout.
- BLAS / LAPACK through C wrappers (`include/oti/core/lapack.h`, `src/c/core/lapack.c`) with a
  provider table and a run-time probe (Accelerate `$NEWLAPACK`, OpenBLAS, MKL, BLIS): `matmul`,
  `dot`, `gemm`, `gemv`, `ger`, level 1; LU (also on stacks), `solve` / `lu_solve` / `cho_solve` /
  `solve_triangular` with in-place `_to` forms, `inv`, `det` (from `slogdet`), `slogdet`,
  Cholesky.
- `darr_t` adapters (`include/oti/real/ndarray/compat_darr.h`).
- Python: the private `pyoti.real._ndtest` handle and the `cdef` API `nd_from_object` /
  `nd_to_numpy` (buffer protocol and DLPack in, NumPy views out); no public class yet.
- Fortran: the `oti_real_ndarray` module and its C descriptor shim (`src/fortran/ndarray/`,
  generated by `tools/gen_fortran_ndarray.py`), tested on gfortran 16.2 and flang 23.1.
- A batched BLAS benchmark, `tools/bench/bench_blas_batch.c`, built only with `-DOTI_BUILD_BENCH=ON`.
- Advanced indexing of ndarrays: `nd_index_get` (gather into a new C-contiguous array) and
  `nd_index_set` (scatter; last write wins for duplicate indices, overlapping values are copied
  first), with NumPy's rules for integer arrays, boolean masks and the axis placement of mixed
  indices.
- `pyoti.real.dmat` supports the buffer protocol and DLPack (`np.asarray(D)`, `memoryview(D)`,
  `np.from_dlpack(D)`), through generic producers in `real/ndarray/base.pxi`.
- `oti_meta_t` (`include/oti/core/meta.h`, `src/c/core/meta.c`): reference-counted layout metadata
  shared by an OTI array and its views.
- Static modules: compile-time layout checks of `onummXnY_t` and the Gauss value types for all 17
  combinations; a generator of fixed-order block kernels
  (`src/python/pyoti/python/block_kernel_writer.py`) with an opt-in harness
  (`-DOTI_BUILD_STATIC_BLOCK=ON`).
- C tests: `test_real_ndarray_{core,views,iter,ufunc,reduce,blas,linalg,index}`, `test_exec`,
  `test_oti_meta`, `test_dense_7b_ready`; Python tests for `dmat`, advanced indexing, and the 2.0.0
  compatibility suite (`test_compat_2_0_*`, expected failures until Phase 7b).
- Per-call dense benchmarks `tools/bench/bench_7a.c` (with `-DOTI_BUILD_BENCH=ON`) and
  `tools/bench/bench_7a_py.py`.
- `nd_alloc_extra` (caller storage in the control block, living as long as the buffer),
  `ND_ALLOC_SCRATCH` (call-local arrays from a per-thread arena, never exported), `nd_buffer_extra`,
  `nd_buffer_extra_bytes`, `nd_scratch_release`.
- n-D dense arrays (up to 31 element dimensions), `layout=`, `reserve()` in `pyoti.dense` and
  `pyoti.semisparse` (`reserve(bases=, order=)`), `elm_help.allocate(..., bases=)` for semi-sparse.
- `reshape` for `matso` and `dmat` (within two dimensions), `dmat.T`, `pyoti.sparse.matmul`, `abs()` of
  `matso` and `dmat`.
- C tests `test_dense_7b`, `test_real_ndarray_alloc`, `test_core_slice`, `test_real_darr_abs`; Python
  tests for version-1 and version-2 files (`tests/python/data/v1/` fixtures written by the 1.x writers)
  and `test_compat_2_0_fix2.py`.

- `pyoti.dense.det(..., singular='error' | 'exact')`: `'exact'` runs Bird's division-free algorithm, so a
  matrix with a singular real part has a determinant.
- `det`, `inv`, `solve` and `matmul` of stacked dense arrays `(..., n, n)` are computed in C, in parallel
  over whole matrices, with the same values at any thread count; Gauss-point `solve`; NumPy broadcasting
  between AoS (`arro`) operands.
- C API: `oarr_det_ex_to`, `oarr_det_nd_to`, `OARR_DET_ERROR` / `OARR_DET_EXACT`, `fearr_det_ex_to`,
  `fearr_solve_to`, `oarr_init_empty`, `fearr_init_empty`, `fearr_move`; `oarr_matmul_OO_to`,
  `oarr_solve_to` and `oarr_inv_to` accept stacks, `oarr_solve_to` / `oarr_lu_solve` a 1-D `b`.
- `pyoti.real.matmul`, `pyoti.real.abs`.
- Tests: `test_parity_2_0.py` (the four array modules against NumPy and each other),
  `test_dense_det_7c.py` and `test_dense_7c.c` (sympy and batched oracles).
- `oarr_empty_to()` (`include/oti/dense/soa/base.h`, `src/c/dense/soa/base.c`): uninitialized dense
  SoA allocation for callers that overwrite every element of every block.
- **Native Windows (`win-64`) 2.0.0 runtime & test portability:** Win32 LAPACK provider lookup
  (`GetModuleHandleExA`/`GetProcAddress`), `_aligned_malloc`/`ndb_aligned_free` aligned buffer paths,
  `QueryPerformanceCounter`/`GetSystemInfo` and `pthread_atfork` guards in `exec.c`,
  `os.add_dll_directory` in `pyoti/__init__.py`, `oarrss_det_lu` trace-dot port, and Windows-safe
  C/Python tests.
- **Linux & macOS Fortran compiler matrix CI (`.github/workflows/fortran_matrix.yaml`):** tests Linux
  `gfortran 12–15` (`pthreads` + `gfortran 14` `openmp`), Linux Intel oneAPI `ifx`, and macOS
  `gfortran`/`flang` with `-DOTI_FORTRAN_CFI_REQUIRED=ON`; improved `ISO_Fortran_binding.h` discovery
  for Intel `ifx` (`opt/compiler/include`, `linux/compiler/include`, `CMPLR_ROOT`) and `nvfortran`
  in `src/fortran/ndarray/CMakeLists.txt`.
- **Real `ndarr_t` tensor contractions & Tier-2 linear algebra (`src/c/real/ndarray/{tensor,linalg_tier2}.c`):**
  `nd_tensordot(_to)`, N-D `nd_dot(_to)`, `nd_kron(_to)`, 1-/2-operand `nd_einsum(_to)`, `nd_qr`,
  `nd_lstsq`, `nd_eigh`, `nd_geigh`, `nd_svd`, `nd_eig`; exposed via `pyoti.real._ndtest` and public
  `pyoti.real.{eigh,geigh,qr,lstsq,svd,tensordot,kron}` wrappers
  (`tests/c/test_real_ndarray_{tensor,linalg_tier2}.c`, `tests/python/test_tier2_real.py`).
- **Residual-based OTI Tier-2 linear algebra & tensor contractions (`src/c/dense/soa/linalg_tier2.c`,
  `src/c/semisparse/soa/linalg_tier2.c`):** shared raw-block SoA engines (`oti_soa_*_core`) and
  public C/Python APIs `eigh`, `geigh` (full + `subset_by_index`/`modes` bordered tangent), `qr`,
  `lstsq`, `svd`, `tensordot`, `kron` across `pyoti.dense` (and inherited `pyoti.static` `omatmXnY`
  subclasses) and `pyoti.semisparse` (`oarrss`/`arrss`, disjoint high bases); order-by-order HYPAD
  lifting with `LinAlgError` on repeated eigenvalues / rank deficiency
  (`tests/c/test_{dense,semisparse}_tier2.c`, `tests/python/test_tier2_oti.py`).
- **Generic residual solver & sparse CSR `eigsh` (`src/python/pyoti/python/residual.py`):**
  `residual_solve(residual_fn, u0, tangent, ...)` for arbitrary nonlinear/implicit OTI problems and
  sparse CSR bordered-tangent `eigsh(K, M, k=...)` for `pyoti.dense.csr_matrix` and
  `pyoti.semisparse.csr_matrix`, verified with SymPy order-4 oracles and the 50-element 3-D
  cantilever beam free-vibration benchmark up to order 10 (`tests/python/test_residual_and_eigsh.py`).
- **Unified, C-first Taylor-series evaluation engine (`rom_eval`):**
  shared raw-block C engine (`src/c/dense/soa/rom_eval.c`, declared in
  `include/oti/dense/soa/kernels.h`) implementing active-variable pruning, zero-indirect colex
  recurrence, L1-tiled point batches (`B_P = 64`), BLAS3 `dgemm` outer sweeps, factored OTI
  monomial contraction, and deterministic `oti_parallel_for` / `oti_parallel_for_blas` scaling
  across `semisparse` (`ssoti_rom_eval_*`, `oarrss_rom_eval_*`), `dense` / inherited `static`
  (`oti_rom_eval_*`, `oarr_rom_eval_*`), and `sparse` (`soti_rom_eval_bases`,
  `arrso_rom_eval_real_1pt_to`, `ssoti_from_soti_pruned`, `oarrss_from_arrso_pruned`,
  `oarrss_to_arrso_to`); tests in `tests/python/test_rom_eval.py` and benchmark script in
  `tools/bench_rom_eval.py`. Headline speedups vs legacy `rom_eval*` (macOS arm64, AppleClang,
  OpenBLAS, OpenMP):
  - Scalar 1-pt (`k2..8, p2..6`): 1.00–1.25x (`sparse`), 3.36–11.62x (`semisparse`), 2.43–3.67x
    (`dense`).
  - Bulk real scalar sweep (`100k` points, `k3p4`): 3.35–4.04x 1T across all three algebras, plus
    2.89–3.04x multi-threaded scaling at 4T.
  - Bulk real array sweeps: outer (`200` × `1000` points) 37.8x (`sparse`), 12.5x (`semisparse`),
    5.3x (`dense`); elementwise (`200` elements) 102x (`semisparse`), 32.6x (`dense`).
  - Bulk OTI sweeps: `50` × `50` outer 95x (`sparse`), 1095x (`semisparse`), 1475x (`dense`);
    `200` × 1 pt 58x (`sparse`), 304x (`semisparse`), 484x (`dense`); `500`-pt scalar sweep 78x
    (`sparse`), 90x (`semisparse`), 136x (`dense`).
  - Active-variable pruning (`k10 -> 2`, `p4`, `10k` points): 232–267x across all three algebras.

### Changed

- The build defines `OTI_PARALLEL_OPENMP` or `OTI_PARALLEL_SERIAL`, and refuses fast-math or
  vector-math-library compiler flags (results must not change between builds).
- With Accelerate the minimum macOS deployment target is 13.3 (`$NEWLAPACK`).
- `fem` C code no longer uses the legacy `enum oti_errors`, `printf` or `exit()`.
- `pyoti.real.dmat` sits on `ndarr_t`: slices are views of the parent (writes go through in both
  directions; its indexing shapes become NumPy's, see Breaking); `to_numpy()` arrays keep the
  memory alive; a shape mismatch in `D[i:j, k:l] = E` raises `ValueError` instead of terminating the
  process; a strided view as `out=` raises `ValueError`; `numpy.ndarray op dmat` raises `TypeError`.
- Dense arrays (`oarr_t`, `feoarr_t`, `arro_t`) sit on `ndarr_t` and `oti_meta_t`, with no change in
  results, saved files or the Python API; their parallel loops run on `oti_parallel_for` with
  thresholds from the cost model, and results no longer depend on the thread count. `DN_ERR_*` are
  aliases of `OTI_ERR_*`.
- `src/c/real_ndarray.c` and `src/c/core/exec.c` are compiled with `-ffp-contract=off` and
  `-fno-wrapv`.
- ndarray arrays with at most 65536 data bytes (64 KiB, `NDB_INLINE_MAX`, raised from 4096 in
  Phase U) take one allocation (control block and 64-byte-aligned data); a dense or semi-sparse
  array's `oti_meta_t` lives in its buffer.
- **Phase U — dense / semi-sparse unification:**
  - `oarrss_t` is now `typedef oarr_t oarrss_t;` (and `oarrss_lu_t` is `typedef oarr_lu_t
    oarrss_lu_t;`), carrying `OTI_META_BASES` / `OTI_META_EMBEDDED` in the buffer's extra zone, with
    `oarrss_init_empty()` and 18 inline `oarrss_*` accessors. Real-only semi-sparse arrays
    (`cap_bases == 0`) skip label allocation in `oti_meta_init` / `oti_meta_create` /
    `oti_meta_relayout`.
  - Unified SoA block kernels (`include/oti/dense/soa/kernels.h`, `src/c/dense/soa/kernels.c`) run
    with a runtime active-set policy (`OTI_META_DENSE` vs. `OTI_META_BASES`) and local-to-union basis
    remap tables (`oti_basis_map_t`) in the workspace, so semi-sparse operations with disjoint or
    nested bases never expand operand coefficient buffers.
  - Shared compact C-order and F-order dense/semi-sparse operands run in place with zero packing
    (`dnob_compact_layout`, `B^T @ A^T` for `C @ C` matrix products); a single `nd_iter`-based
    strided SoA driver replaces `dnoa_axpby_views` and per-operation special cases.
  - C `_to` functions and Python `out=` paths in `pyoti.dense` and `pyoti.semisparse` write directly
    in place, preserving `out`'s buffer pointer, capacity, compact layout, and `(bases, order)`
    reservations; `oarrss_lu_solve` solves directly into non-aliased F-compact `x` using a stack
    union buffer, and `oarrss_inv_to` builds the identity in place without allocating `oarrss_eye`.
  - `pyoti.dense` and `pyoti.semisparse` release the GIL (`with nogil:`) around all non-O(1) C calls
    (`nogil` declared on all `dense*.pxi` and `semisparse*.pxi` `cdef extern` blocks).
  - `@cython.freelist(32)` added on `oarrss`, `arrss`, `_ssfe` (semi-sparse), and moved onto `_dnfe`
    (dense Gauss base class, eliminating the two Cython subclass freelist warnings).
  - All 42 `#pragma omp` directives in `src/c/semisparse/array/array.c` and the one in
    `src/c/semisparse/soa/algebra.c` moved to `oti_parallel_for` / `oti_serial_for` with fixed
    logical chunks (`0` `#pragma omp` remain under `src/c/semisparse/`).
  - All 15 `exit()` sites under `src/c/semisparse/` replaced with status returns (`0` `exit()` code
    matches and `0` `ssoti_out_of_memory` calls remain): 164 mutating/allocating `void` signatures
    now return `int` (`OTI_OK` or negative `OTI_ERR_*`), plus `ssoti_e_to` and `ssoti_to_soti_to`
    companions; value-returning creators keep their return types and return empty/`NaN` on failure.
  - Dense C NULL convention documented in `include/oti/dense/scalar/base.h`: pointer arguments must
    not be NULL unless explicitly documented as nullable; debug builds (`OTI_ND_DEBUG`) assert non-NULL
    at public entry points (`DN_ASSERT_NN`). `oarr_memory_size(NULL)` returns `0` and all six dense
    `*_free(NULL)` functions are safe no-ops.
  - `oarr_det_nd_to` is now atomic (leaves `res` untouched if any matrix in the stack is singular);
    `oarr_reshape_root` returns `OTI_ERR_BUSY` before `OTI_ERR_LAYOUT` when changing shape on a
    shared/exported root; `oarr_reserve` rejects shrinking `cap` on read-only roots with
    `OTI_ERR_READONLY`; `arrss_zeros`/`arrss_resize` and `ssoti_create_r` enforce `_MAXORDER_OTI`.
  - Settled contracts (2026-12-19, `PLAN-ndarray-contracts.md` 11.2 and 11.12): Rule C2 specifies
    never creating a Gauss array without explicit `nip=`, first-axis `(nip, nrows, ncols)` layout
    when `nip=` is given, and `ValueError` on mismatched `nip=` or 3-D input in 2-D-only modules;
    `'OTI'` v2 bytes `32–39` stay reserved-zero with strict rejection.
- **Phase 8 — semi-sparse n-D/views, unified `arrss_t`/`feoarrss_t`, 7c linalg, Rule C2, and NumPy protocol:**
  - `oarrss_t` / `pyoti.semisparse` moved to full n-D (`0 .. OTI_ND_MAXDIM - 1`) with tracked views
    (basic slices, `.T`, `reshape`), advanced indexing (integer arrays/lists, boolean masks, mixed
    keys), full NumPy broadcasting via `nd_iter`, `layout='F'|'C'` on creators, `bases=` on `eye`,
    native `nd_buffer_t` export tracking (retiring `_SS_EXPORTS` / `_SSExport` and the 2-D
    `_ndim`/`_lk` logical-shape shim), and `'OTS'` v2 n-D save/read (`ndim` at bytes 40–43,
    `SSIO_LAYOUT_F=1` / `SSIO_LAYOUT_C=2` at byte 44, uint64 extents at byte 64+).
  - Semi-sparse Phase 7c linear algebra: `oarrss_det_ex_to` / `det(..., singular='error'|'exact')`
    (closed forms `n <= 3`, LU `slogdet` `n >= 4`, Bird's division-free algorithm with exact
    `frexp`/`ldexp` row scaling for `'exact'`), atomic `oarrss_det_nd_to`, stacked `matmul`, `solve`
    (including 1-D `b`), `inv`, `det` via `oarrss_batch_run` + `oti_parallel_for_blas`, and Gauss
    `solve` (`feoarrss_solve_to`, `feoarrss_det_ex_to`).
  - `arrss_t` migrated onto `{ ndarr_t elems; }` with `ARRSS_W` static asserts, inline accessors,
    `arrss_{init_empty,zeros_to,zeros_nd_to,reshape}`, `arrss_set_item_r -> int`, n-D
    `arrss_to_oarrss`/`arrss_from_oarrss`/I/O, and `READONLY`/`BUSY` enforcement; fresh AoS `zeros`
    (`keep == 0`) in both `src/c/dense/aos/aos.c` and `src/c/semisparse/array/array.c` use `calloc`
    and initialize only `trc_order` (and `flag = 1` for `ssotinum_t`).
  - `feoarrss_t` unified onto `{ oarrss_t arr; }` with `(nblocks, nip, nrows, ncols)` F-order
    (`OARR_GAUSS`), `feoarrss_{nrows,ncols,nip,init_empty,move,zeros_to,det_ex_to,solve_to}`,
    `feoarrss_set_shape -> int`, and `READONLY`/`BUSY` rules.
  - `csrss_solve_rhs` enforces `CSRSS_ERR_SIZE` (`ndim != 2`), `OTI_ERR_READONLY`, and
    `OTI_ERR_LAYOUT`.
  - Rule C2 applied in `pyoti.dense` and `pyoti.semisparse` (`array(x)` alone never constructs a
    Gauss array; 3-D `array(x, nip=K)` takes integration points on axis 0 and raises `ValueError` on
    mismatch).
- **Phase 9 — sparse C interop and real Gauss migration onto `ndarr_t`:**
  - Sparse C real-array interop (`arrso_*_{RO,OR}`, `fearrso_*_{RF,FR}`, `fearrso_set_R`, and
    `dimCheck_*`) takes `const ndarr_t*` directly with arbitrary element strides (0/1/2-D,
    C/F/transposed/negative/zero strides) and removes `._sync()` copies from `dmat` operands;
    implemented `fearrso_set_R` with overlap snapshotting and `NULL`/shape guards.
  - Added C99-safe static asserts on `sotinum_t` (`sizeof(sotinum_t) % sizeof(coeff_t) == 0`,
    `offsetof(sotinum_t, re) == 0`), aliased `OTI_LINALG_ERR_*` onto `OTI_ERR_*`, and added
    `arrso_real_view(const arrso_t*, ndarr_t*)` (read-only temporary strided view).
  - `matso.real` is now a read-only zero-copy strided NumPy view over `sotinum_t.re`, pinned via
    `_MatsoExport` (`matso._real_exports` blocks `matso.__init__` re-initialization with
    `BufferError` while any `.real` view is live).
  - `matso.__init__`, `pyoti.sparse.array`, and `pyoti.real.array` accept PEP 3118 buffers and
    DLPack objects via `nd_from_object` (with DLPack `null_shape` and `null_data + byte_offset`
    guards), and enforce Rule C2 across `pyoti.real` and `pyoti.sparse` (3-D without `nip=` raises
    `ValueError`, 3-D with `nip=` uses axis 0 as integration points).
  - Migrated `fednum_t` (`(nip,)`) and `fedarr_t` (`(nip, nrows, ncols)` F-order, points fastest)
    onto `ndarr_t` with inline accessors, alias-safe and `ND_WRITEABLE`-checked `*_to` kernels,
    `int64_t` stride arithmetic, per-point `nd_det`/`nd_inv` (all `n >= 0`, incl. `n >= 4`),
    `elemd_allocate` re-allocation leak fix, and `dnumfe`/`dmatfe` `nd_move`/`nd_view_retain`
    ownership (`real_numpy` keeps shape `(nrows, ncols, nip)`).
  - Minimal 2.0.0 NumPy protocol extended to `pyoti.real.dmat` and `dmatfe` (`__array_ufunc__ =
    None`, `+ - * / @` with real numeric `np.ndarray`); `matsofe` re-enabled `dmat` binary ops on
    `ndarr_t`.
  - Minimal 2.0.0 NumPy protocol across `pyoti.dense`, `pyoti.semisparse`, and `pyoti.sparse`:
    `__array_ufunc__ = None` and binary `+ - * / @` between real numeric `np.ndarray`
    (`floating`, `integer`, `bool_`) and OTI scalars/arrays/Gauss/CSR objects (returning
    `NotImplemented` for complex/object/str/bytes/void).
  - Additional fixes: `oarrss_matmul_OO_to`, `oarrss_lu_factor`, `oarrss_lu_solve_impl`,
    `oarrss_det_ex_to`, and `feoarrss_from_oarrss_to` now F-pack C-order operands where required;
    `pyoti.semisparse.dot` rejects `ndim > 2` (contracts S15); `oarr_matmul_OO_to` handles
    `blocks.shape[0] <= 1` with non-default outer stride; `oarrss_lu_factor` frees workspace on
    `info < 0`; `feoarrss_det_ex_to` checks `OTI_ERR_READONLY` before singular `info > 0`;
    `ssio_header_read` checks `SSIO_TYPE_AOS` byte-size overflow and `arrss_resize_nd` checks
    negative extents and `uint64_t` overflow; `arrss_zeros_to` resets all elements on shape change.
- **Shared `liboti` and CMake Cython targets:**
  - `liboti` now builds as a single shared library (`OTI_SHARED_LIB=ON` by default) placed in
    `build/pyoti/` (`liboti.dylib` / `liboti.so`) with `@loader_path` / `$ORIGIN` rpaths, so all 24
    Cython extension modules share one copy of process globals (`__PY_ERROR_OTI_EXIT`,
    `ndb_tls_arena`, `sshelp`/`dhelp` caches, `oti_ctx`, LAPACK provider probe) instead of
    statically embedding `liboti.a`. On Linux ELF, `liboti.so` links with
    `-Wl,-Bsymbolic-functions` to avoid intra-library PLT indirection. On macOS, unused Fortran
    OpenMP links were removed from `otistatic`/`oticwrap`/`otiarrinter` so `liboti.dylib` loads
    only one OpenMP runtime (`libomp`).
  - Replaced `src/python/pyoti/cython/setup.py.in` and the vendored CMake modules
    (`FindCython.cmake`, `UseCython.cmake`, `copyfiles.cmake`, `ReplicatePythonSourceTree.cmake`)
    with `cmake/OTICython.cmake` (`Python3_add_library(... MODULE WITH_SOABI)`), moving generated
    Cython `.c` files into `build/pyoti_build/cython_gen/` and keeping `build/pyoti/` clean of
    CMake build metadata. Added `src/python/pyoti/python/static/__init__.py` and
    `tests/python/test_shared_liboti.py`.
  - Portability and option cleanups in root `CMakeLists.txt` and `src/CMakeLists.txt`: removed
    hardcoded `-arch arm64`, hardcoded `/opt/homebrew/opt/libomp` include/link flags, and the
    ineffective post-`project()` `CMAKE_OSX_DEPLOYMENT_TARGET 11.0`; added `OTI_BUILD_PYTHON`
    (with fallback to `GENERATE_CYTHON_OTI`), `OTI_SHARED_LIB`, and `OTI_BUILD_EXAMPLES`; fixed
    `ISOCBIND_Fortran_LFLAG` to check `CMAKE_Fortran_COMPILER_ID`; added standard `OpenMP`
    discovery before falling back to `brew --prefix libomp` on macOS.
  - Removed the now-unneeded `setuptools` host dependency from `conda/meta.yaml`.
  - Fixed `dhelp_load()` (`src/c/core/base.c`) to stop calling `start_python_error_function()`,
    which previously cleared `pyoti.core`'s registered Python error handler (`is_python_error_def`)
    whenever another `dHelp()` was instantiated in the shared `liboti` image.
- **Static library migrated to fixed-`(k, p)` dense SoA (Phase 10):**
  - Migrated `oarrmXnY_t` across all 17 static combinations onto `typedef oarr_t oarrmXnY_t;` with
    5 generated fixed-`(k, p)` block kernels (`block_kernel_writer.py`: `mul`, `trunc_mul`,
    `mul_acc`, `mul_o`, `mul_acc_o`), verified bit-identical to `oarr_kernel_mul_acc` across 150
    runs in `tools/static_block/test_static_block`.
  - Updated Fortran `cwrap` (`src/fortran/static/templates/cwrapmtemplate.f90`, 12 `cwrapm*.f90`) to
    mirror `ndarr_t`/`oarr_t` using C-probed `sizeof`/`offsetof` constants maintained by
    `tools/gen_cwrap_layout.py --check`.
  - Converted all 17 Python static array classes `omatmXnY` into thin subclasses of
    `pyoti.dense.omat` (NumPy indexing, n-D shapes, tracked views, `layout=`, read-only
    `.real`/`get_block`, `det(..., singular='error'|'exact')`, `inv`, `solve`, `lu_factor`/
    `lu_solve`, batched linalg, Rule C2, `'OTD'` v2 `save`/`read`, mixed `dmat`/real `np.ndarray`),
    with canonical 2-D fast-path products using the generated block kernels. Added
    `tests/c/test_static_array.c`, `tests/c/test_static_cwrap.c`,
    `tests/fortran/test_static_cwrap.f90`, and `tests/python/test_static_phase10.py`.
  - Removed obsolete `source_conv/baseline/array_{div_oo_to,functions_to}.c.in` and dead
    `algebra_utils/add_old.pxi` templates and generated copies; updated `tests/c/test_core_slice.c`
    to use `oarr_t` accessors.
- **Pthreads parallel backend and lock-free/mutex core caches (Phase P):**
  - Added `-DOTI_PARALLEL=openmp|pthreads|serial` in `CMakeLists.txt` and linked
    `Threads::Threads` into `oti` and execution tests (`pthreads` and `serial` builds never search
    or link `libomp`/`libgomp`). Removed dead `openmp`/`prange` imports and `omp_get_num_procs()`
    from `pyoti.experimental` so all Python modules build cleanly without OpenMP.
  - Replaced `#pragma omp critical` in `dhelp_get_multtabl()` (`include/oti/core/dhelp_inline.h`,
    `src/c/core/generation.c`) and `sshelp_cache_get_or_build()` (`src/c/core/semisparse_helper.c`)
    with `pthread_mutex_t` and strict acquire/release atomics; added a `pthread_key_t` destructor
    for `ssoti_ws` (`src/c/semisparse/scalar/memory.c`).
  - Implemented the pthreads worker pool in `src/c/core/exec.c` (lazy init, bounded 64-slot job
    queue, worker-0 participation, inline fallback on saturation/nesting/init-failure,
    `pthread_atfork` child re-creation, `oti_exec_shutdown()` + `atexit` drain/join, and
    `oti_exec_test_fail_pool_init()` test hook), plus region-cost probing on both OpenMP and
    pthreads backends.
  - Added `tests/c/test_pthreads.c` (`c_pthreads_test`) covering multi-host submission, queue
    saturation, nested workers, bit-identical determinism, concurrent cache init, CAS
    retain/release vs `nd_grow`, BLAS scopes, shutdown/re-init, init-failure fallback, and
    `pthread_atfork`; updated `tests/c/test_exec.c` and `tests/c/test_lapack.c` for pthreads and
    serial builds. Verified under OpenMP, pthreads (zero OpenMP linkage + Python), serial, TSan
    (0 data races), ASan+UBSan, and Accelerate.
- **Phase 10 follow-up optimizations & `dnol_det_lu` speedup:**
  - Static block kernels (`src/python/pyoti/python/block_kernel_writer.py`) fuse output blocks in
    balanced groups (up to `MAX_R_PER_LOOP = 15` blocks per loop, hoisting reused loads) inside
    `TILE_ELEMS = 128` tiles, with a per-block fallback for large power-of-2 strides (`n >= 512`,
    stride divisible by 512 doubles / 4 KiB). Verified bit-identical across 175 runs in
    `tools/static_block/test_static_block`.
  - Static C/Cython templates (`source_conv/`): replaced branched `affine_OO` with direct
    branch-free elementwise loops, dropped unconditional 560-byte `tmp = _init()` copies in
    `mul_OO_to`/`mul_oO_to`/`gem_OO_to`/`gem_oO_to`, and added direct C fast paths for
    `zeros`/`ones`/`eye`, canonical 2-D `mul`/`sum`/`sub` (with `oarr_empty_to`), `dot`/`matmul`
    (`oarr_matmul_OO_to`), and `det(..., singular='error')` (`oarr_det_to`).
  - Dense `dnol_det_lu` (`src/c/dense/soa/linalg.c`): scratch-arena working buffers, stack
    `t_stack` up to `DNOL_DET_STACK`, direct `trc == 1` evaluation without `oti_exp_to`, transposed
    `M1T` contiguous dot products for the final trace step, and symmetric `j >= i` accumulation
    for `trc == 2`.
- `A.set(rhs)` is `A[...] = rhs` in every algebra (NumPy broadcasting; sparse was strict).
- `out=` returns the `out` it was given (1.x returned `None`), also when `out` has extra leading axes
  of extent 1.
- `bool()` of an empty array is `False` (arrays have a length); `numpy.ndarray * matso` works for
  real numeric dtypes (`floating`, `integer`, `bool_`) and raises `TypeError` for others (was
  `ValueError`); `x[i].real` of a 1-D array is a float.
- Version-2 `'OTD'`, `'OTS'` and `'OTI'` files share one header rule (contracts 11.12). `'OTI'` files
  are read from Python by a validating Cython decoder (the C reader is no longer called): a corrupt
  file raises `ValueError` instead of terminating the process.
- `VERSION` is 2.0.0 on the development branch (the release is tagged after Phase 8).

- One error-message table for `pyoti.dense`, `sparse`, `semisparse` and `real`, with NumPy's texts where
  NumPy has one (`index N is out of bounds for axis A with size S`, `could not broadcast input array from
  shape .. into shape ..`, `operands could not be broadcast together with shapes .. ..`, `shapes .. and ..
  not aligned: ..`, the `LinAlgError` texts); the `nrows` / `ncols` `DeprecationWarning` has one wording.
- Dense `det` of n >= 4 computes its real part by NumPy's `slogdet` rule, so `det(A).real` equals
  `numpy.linalg.det(A.real)` (last-bit differences from 1.x).
- `dmat.T` is a view; `str` of a semi-sparse array begins with its class name (`oarrss<`, `arrss<`).
- Small contiguous arrays (at most 4 KiB of data, no context budgets) take a fast allocation path; dense
  results are laid out in one size and budget pass.
- `pyoti.dense.det` in the default mode (`singular='error'`) raises `LinAlgError` for an exactly
  singular real part at every size, n <= 3 included (Gauss values too, at the first such point), as 1.x;
  `singular='exact'` returns the value. In C, `oarr_det_ex_to`, `oarr_det_nd_to` and `fearr_det_ex_to`
  return `info > 0` from the n <= 3 closed forms. "Exactly singular" means an exactly zero pivot of the
  real part's LU, as at n >= 4: a nonsingular real part whose determinant underflows does not raise.
  At n <= 3 the pivot test runs only when the closed-form real determinant is exactly 0, so NaN or inf
  entries return a value there.
- Dense `out=`: an `omat` holder of a Gauss operation (`gauss_integrate`, `elm_help.get_local`) must
  have the result's shape (`ValueError`; 1.x reshaped it); a Gauss holder with a live `.real` or
  `get_block` is written in place.
- `get_all_ims` of a dense array of rank above 2 returns `(ndir, *shape)`; `get_order_im_array` and
  `set_order_im_from_array` refuse rank above 2 (`ValueError`).
- `pyoti.dense.solve` with `arro` operands raises `LinAlgError` for a matrix that is not 2-D and square
  and accepts stacks; `omat.reserve(nbases=K)` with K > 65535 raises `MemoryError`.
- Semi-sparse truncation orders and direction orders are limited to 150 in Python, the C limit
  (`ValueError`), as dense.
- `pyoti.sparse` `get_all_ims` / `get_all_derivs` skip directions beyond `nbasis`.
- `pyoti.sparse.det` in the default mode raises `LinAlgError` for an exactly singular real part at
  n <= 3 too (it returned the closed-form value); a failing `det(..., out=)` leaves `out` unchanged.
- `pyoti.sparse` truncation orders and direction orders are limited to 150 in Python, the C limit
  (`ValueError`); the `'OTS'` and `'OTI'` readers refuse files with a larger order.
- A failing Fortran ndarray call leaves a result that is also an operand as it was (any other result is
  deallocated, as before).
- `'OTI'` v2 files with a nonzero reserved byte at offsets 32-39 are rejected.
- ndarray elementwise `_to` functions reject a contiguous `out` larger than the inputs' broadcast shape
  (`(1,) + scalar` into `(5,)`) with `OTI_ERR_SHAPE`, as the strided path already did.
- Products of dense arrays skip a coefficient block of the left operand that is zero over a chunk of
  elements (up to 4096 at a time), as in 1.x: `0 * inf` and `0 * nan` in such a block give `0`, a
  product involving `inf` or `nan` can differ between `A * B` and `B * A`, and a neighbouring element
  of the same chunk can change which of the two a non-finite product gives. Results with finite values
  are not affected. This is now documented.

### Removed

- `src/c/real/array/blas_level1.c`, which nothing used.
- The Fortran LAPACK wrappers `src/fortran/core/oti_lapack.f90` and the `otilapack` library: the
  five wrappers (`oti_dgetrf`, `oti_dgetrs`, `oti_dtrsm`, `oti_dtrmm`, `oti_dgemm`) keep their names
  and signatures, now in C.
- The unused OpenMP helpers `setup_global_omp_dist` / `setup_omp_parallel_elementwise`: no library
  code changes the process-wide OpenMP thread count.
- Prebuilt Intel macOS (`osx-64`) conda packages from CI (`build_and_upload_conda.yaml`); building
  from source on Intel macOS remains supported.

### Fixed

- `pyoti.real.solve` returned the unsolved right-hand side for a dense `K` and more than one
  right-hand-side column.
- Empty extended slices (`A[:-6:2]` of a 5-row array) of the 2-D slicers returned one row
  (`slice_size()`, `get_slice_size()` of the real and complex arrays).
- A `pyoti.real.dmat` view that outlived its parent read freed memory.
- `pyoti.real.inv` / `det` / `solve` of a non-square `dmat` terminated the interpreter; they raise
  `LinAlgError`.
- `darr_abs` (`abs()` of real arrays in C) truncated to integers: `-1.5` became 1.
- `erf` of a `dmat` computed `cos`.
- `pyoti.real.det` returned a wrong value for n >= 4 and 0 for a 0 x 0 matrix; `pyoti.real.inv` and
  `solve` of a singular matrix returned NaNs (now `LinAlgError`); `pyoti.real.dot_product` of operands of
  different sizes ended the process (now `ValueError`).
- `zeros((-1,))` is a `ValueError` and `zeros((2.5,))` a `TypeError` in `pyoti.sparse` and `pyoti.real`;
  `csr @ numpy_array` (1-D) in `pyoti.sparse`; an empty sparse or semi-sparse array printed a `Column 0`
  header.
- Fixes from the independent review of 2026-11-14:
  - Fortran ndarray: a result argument that is also an operand (`call nd_neg(x, x)`) was freed before
    the kernel read it.
  - Crashes reachable from Python: `pyoti.real.abs(A, out=<not a dmat>)` (now `TypeError`); `.indptr`
    of an empty `csr_matrix` (now zeros); `get_ip(nip)` of a sparse Gauss array (now `IndexError`);
    semi-sparse orders above the C limit of 150 (now `ValueError`).
  - `pyoti.real.mul` / `div` of two numbers returned the sum / the difference; `pyoti.real.logb` and
    `pyoti.sparse.logb` of two numbers raised `AttributeError`.
  - `pyoti.real` `out=` that overlaps an operand (`sum`, `dot`, `transpose`) gave wrong values; it is
    staged through a temporary.
  - Dense C functions wrote into read-only arrays (`oarr_index_set_o`, `csro_solve_rhs`,
    `arro_set_item`); they return `OTI_ERR_READONLY` and change nothing. `arro_reshape` of a shared
    array is `OTI_ERR_BUSY`.
  - `dn.sin(G, out=G)` detached a live `G.real` view; `dmatfe[...] = A.T` read stale data.
  - `oarr_sum_OO_to` / `oarr_sub_OO_to` dereferenced a NULL operand (now `DN_ERR_ARGUMENT`); reshapes
    whose extents overflow `int64` aborted (now a status); `nd_internal_overlap` negated `INT64_MIN`.
  - `pyoti.sparse`: `trunc_sub` without `out` returned `None`; `get_deriv` of a `csr_matrix` failed;
    `transpose(out=)` ignored a wrong shape. `pyoti.real.solve` broadcast into a wrong-shape `out`.
    `set(scalar)` of a 1-D semi-sparse array raised `IndexError`.
  - Semi-sparse `'OTS'` files with a truncation order above 150 were read and then overflowed a stack
    buffer in the first function call; `pyoti.sparse` creators with an order above 150 ended the
    process.
  - `pyoti.sparse` `out=` that is an operand (`dot`, `transpose`, `sum`, `neg`, and
    `solve(K, b, out=b)` with a CSR `K`, which zeroed the derivatives of the solution) gave wrong
    values; it is staged through a temporary.
  - `real.array(dmatfe)` and `sparse.array(matsofe)` raised `IndexError`; `sparse.array(matso,
    order=P)` now applies `order=`.
  - C Gauss functions replaced a read-only or exported result (`fearr_det_to`, `fearr_matmul_FF_to`,
    `fearr_transpose_to`, `fearr_zeros_to` and the others): read-only is `OTI_ERR_READONLY`, a shared
    result is written in place or `OTI_ERR_BUSY`. `fearr_grow` / `oarr_grow_layout` grew a read-only
    array. Six more scalar-array functions (`oarr_sum_oO_to`, ...) dereferenced a NULL operand.
  - `oti_exec_plan` returned 0 workers when the estimated serial time overflowed; a negative rank
    passed the Fortran descriptor checks; `dmat.__dlpack__(copy=<not None/True/False>)` was accepted.

## [1.4.0] - 2026-12-09

### Added

- Native Windows build with conda-forge's MinGW-w64 GCC / gfortran (`environment-win.yml`, the
  "Native Windows" section of `AGENTS.md`). CMake makes MinGW import libraries for conda-forge's
  DLL-only `libblas` / `liblapack` (`cmake/MinGWImportLibs.cmake`, `cmake/mingw_implib.py`), the
  Cython build runs setuptools' `mingw32` compiler, and the C and Python test suites pass.
- Windows (`win-64`) conda packaging and CI checks: split the recipe build script into
  `conda/build.sh` (Linux/macOS) and `conda/bld.bat` (Windows MinGW-w64), added `win-64` MinGW
  build/runtime dependencies and updated package metadata in `conda/meta.yaml`, added
  `windows-latest` to `.github/workflows/build_and_upload_conda.yaml`, and enabled dry-run CI
  builds on pull requests targeting `master` and `workflow_dispatch`.
- `oti_fopen`, `oti_remove` and `oti_rename` (`include/oti/core/utils.h`): file names are UTF-8 on
  every platform (on Windows they go through the `_w*` functions). All save / read functions use
  them, so names such as `café-π.bin` work on Windows.
- `CITATION.cff` (CFF 1.2.0) for software and thesis citation metadata on GitHub.

### Changed

- Reorganized and updated `README.md` with a quick-start example, key conventions, accurate
  implementation/layout parity, macOS/Windows build notes, test and tuning instructions, links to
  `examples/`, contributing guidelines, citation block, and license section.
- The direction-helper temporaries are allocated on first use instead of all at `dhelp_load`
  (`_NTMPS_PER_THREAD` slots per OpenMP thread for each of the 150 orders). Linux and macOS only
  backed the pages touched, but Windows commits every allocation: `import pyoti` committed ~2.5 GB
  per thread (~50 GB at 20 threads) and parallel `ctest` ran out of memory. It now commits ~0.4 GB.
- The Cython build command runs through `cmake -E env` and the Python found by
  `find_package(Python)` (`Python_EXECUTABLE`) instead of `CC=... python` from the shell, and the
  pure Python files are copied with `cmake -E copy` instead of `cp`. The conda recipe passes
  `-DPython_EXECUTABLE="$PYTHON"`.
- The C++ tests are built only when a C++ compiler is available.
- `pyoti.whereotilib.getpath()` no longer doubles backslashes on Windows.

### Fixed

- The dense byte budget (`OTI_DENSE_MAX_MB` default) now uses the physical memory on Windows
  instead of the 64 GiB fallback.

## [1.3.1] - 2026-11-02

Fixes the 1.3.0 conda deployment, which failed on every platform and published no package.

### Fixed

- Linux Release builds failed to compile `src/c/dense/io/io.c` and `src/c/semisparse/io/io.c`:
  under `-std=c99` glibc hides the POSIX `fseeko` / `ftello`, and GCC 14+ rejects the resulting
  implicit declarations (older GCC only warned, and then treated the `off_t` result of `ftello` as
  `int`, misreporting files over 2 GiB). `src/c/dense.c` and `src/c/semisparse.c` now define
  `_POSIX_C_SOURCE 200809L` before any system header (not on Apple).
- `soti_init()` left the real part of a `sotinum_t` uninitialized, so `soti_createEmpty()` returned
  a number with an indeterminate real coefficient. The sparse reference in the C `moving_average`
  tests (`c_dense_utils_test`, `c_semisparse_utils_test`) accumulated into such a number and failed
  at `-O3` on macOS. It is now initialized to `0.0`.
- The conda recipe's test phase could not import `examples.python.fem_twc`, used by
  `tests/python/test_fem_twc.py`: the example is now in `test.source_files`, and the test puts the
  repository root on `sys.path` itself instead of relying on `tests/python/run_tests.py`.

## [1.3.0] - 2026-11-02

### Added

- A semi-sparse OTI type (`PLAN-semisparse.md`), alongside the sparse types (`sotinum_t` /
  `arrso_t`), with conversions both ways: a dense representation over a sorted list of active
  bases, aimed at FEM/CFD-style workloads with a handful to ~100 parameters at moderate truncation
  order.
  - C: scalar `ssotinum_t`, structure-of-arrays `oarrss_t` and array-of-structures `arrss_t`
    (`ssoti_` / `oarrss_` / `arrss_` prefixes), in `src/c/semisparse/` and
    `include/oti/semisparse/`. Shared index helpers (`sshelp_*`: local/global direction numbering,
    unions, the table-vs-rank product index, per-thread workspaces) in
    `include/oti/core/semisparse.h` / `src/c/core/semisparse_helper.c`.
  - A lazily built, process-wide local product-table cache for `sshelp_get_pair()`, covering
    `(k, p, q)` combinations beyond the global multiplication table's reach (previously a per-call
    rank fallback on every multiplication): budgeted at 256 MiB by default
    (`SSHELP_CACHE_DEFAULT_MB`, overridable with `OTI_SS_TABLE_CACHE_MB`), thread-safe like
    `dhelp_get_multtabl()`. Measured about 18x faster at k=11, order 5 (1.3x -> 23x versus the
    sparse type; the global table already gave about 15x at k=10).
  - Python: `pyoti.semisparse` (scalar, AoS and SoA classes, conversions to/from `pyoti.sparse`,
    direction blocks of a SoA array as NumPy views). `pyoti.semisparse.e(hum_dir, nbases=0,
    order=0, nip=0)` creates the imaginary unit along a direction, like `pyoti.sparse.e` (C:
    `ssoti_e()`), and directions are parsed exactly as in `pyoti.sparse` (a tuple is a list of
    bases). `pyoti.semisparse.rawdir(index, order)` passes a raw global direction to any of them.
  - `tools/bench_semisparse.py`: scalar, AoS and SoA timings and memory against `pyoti.sparse` /
    `pyoti.dense`, across a `k`/order/fill/set-relation grid, each case in a fresh process
    (`--quick`, `--json`, `--compare`).
  - `tools/bench/`: C-level benchmarks of the semi-sparse types against `sotinum_t` / `arrso_t`,
    built with `-DOTI_BUILD_BENCH=ON`.
  - Tests: `tests/c/test_semisparse_{core,scalar,soa,aos,review}.c` (auto-registered by
    `tests/c/CMakeLists.txt`) and `tests/python/test_semisparse_{scalar,soa,aos}.py`.
- C interface to BLAS (`include/oti/core/lapack.h`, library `otilapack`): `oti_dgemm`, in the same
  style as the existing `oti_dgetrf` / `oti_dgetrs` / `oti_dtrsm` / `oti_dtrmm` wrappers, used by
  the semi-sparse SoA matrix product.
- Semi-sparse / sparse feature leveling (`PLAN-semisparse-sparse-leveling.md`): `import
  pyoti.semisparse as oti` runs sparse scripts unchanged, including the FEM code.
  - API parity: the sparse creators (`e`, `zero`, `one`, `number`, `zeros`, `ones`, `eye`, `array`,
    all with `nip=`), scalar and array methods (`get_deriv`, `get_im`, `set_im`, `extract_*`,
    `copy`, `real`, `nrows`/`ncols`/`size`, `dot`, `inv`, `transpose`, ...), matso-style indexing and
    slice assignment, in-place operators, and `sum`/`sub`/`mul`/`div`/`neg`/`abs`/`norm`/
    `transpose`/`dot`/`inv`/`det` with `out=`; `set_printoptions`, `short_repr`, `long_repr`.
  - Order and derivative plumbing in C (`src/c/semisparse/{scalar,soa}/utils.c`): `get_order_im`,
    `get_order_im_array`, `set_order_im_from_array`, `get_all_ims`/`get_all_derivs`, `extract_im`/
    `extract_deriv`, `trunc_dot`, `trunc_sub`, `dot_product`, `rom_eval*`, `interp1d`,
    `moving_average`, `inv_block`.
  - `pyoti.semisparse.save` / `read`: a versioned, validated binary format for `ssotinum`, `arrss`
    and `oarrss` (C `ssoti_/arrss_/oarrss_save/read`, `ssio_peek`, `ssio_strerror`).
  - Gauss-point types `ssotife` (scalar) and `oarrssfe` (matrix) at `nip` integration points (C
    `feoarrss_t`), SoA batched over the points: arithmetic with broadcasting, elementary functions,
    per-point `dot`/`inv`/`det`/`transpose`, `set_ijk`, `get_ip`, `gauss_integrate`, conversions to
    and from `sotife`/`matsofe`.
  - A semi-sparse `elm_help`, so `pyoti.fem.set_global_algebra(pyoti.semisparse)` works; its
    Jacobian computation is batched over the integration points.
  - OTI sparse matrices `lil_matrix` / `csr_matrix` with the `pyoti.sparse` API (item get/set,
    `tocsr`, conversions to and from `pyoti.sparse` and SciPy, arithmetic, derivative extractors,
    `K @ x`), `real` exposed as a SciPy CSR matrix without a copy (C `lilss_*` / `csrss_*`), and
    `solve(K, b, solver='SuperLU' | 'spilu' | 'cholesky' | 'umfpack', solver_args={})`: the real
    part is factored once and each order's right-hand side is built in C; the dense `solve` takes the
    same `out`/`solver`/`solver_args` arguments.
  - `examples/python/fem_twc.py`: the thick-walled-cylinder model as `run(algebra, ndivs, order,
    perturb_geometry=False)`, the drop-in acceptance test; `tools/bench_fem_twc.py` benchmarks it
    for both algebras (stage timings, peak RSS and heap, correctness per case).
  - `examples/notebooks/semisparse_tutorial_01.ipynb`.
  - Tests: `tests/python/test_semisparse_{api,order,io,gauss,csr}.py`,
    `tests/python/test_sparse_{io,gauss,csr}.py` (sparse oracle checks), `tests/python/
    test_fem_{elements,twc}.py`, `tests/c/test_semisparse_{utils,io,gauss,csr}.c`.
- `lil_matrix.add_block(rows, cols, block)` in `pyoti.sparse` and `pyoti.semisparse`: adds a dense
  block in place, `K[rows[a], cols[b]] += block[a, b]`, the scatter of an element matrix in one
  call (C `lilss_add_block` for semi-sparse: new entries are written straight from the block and
  stored ones over the block's active set are updated in place).
- The dense OTI type rewritten (`PLAN-dense-update.md`): every number is dense over the global
  bases 1..nact and carries its own truncation order, with the semi-sparse order rules (result
  truncation order and nact are the operands' maxima; lower operands are zero-extended). It reaches
  the capabilities of `pyoti.semisparse`, and `pyoti.fem.set_global_algebra(pyoti.dense)` runs the
  FEM element tests and the TWC model.
  - C (`src/c/dense/`, `include/oti/dense/`): scalar `otinum_t` (`oti_*`), structure-of-arrays
    `oarr_t` (`oarr_*`, one buffer, column-major blocks), array-of-structures `arro_t` (`arro_*`),
    linear algebra (`oarr_lu_factor/lu_solve/solve_to/inv_to/det_to` through the `oti_d*` LAPACK
    wrappers, at every n), order plumbing and truncated products, save/read (magic
    `0x93 'O' 'T' 'D'`, `dnio_peek`), Gauss-point types `feoarr_t` / `feotinum_t` (`fearr_*`), and
    OTI sparse matrices `lilo_t` / `csro_t` with the block-solve right-hand sides. Operands with a
    smaller nact are read in place at their own offsets (the colex prefix property), so products
    of mixed-nact operands do no expansion. Every function that can allocate returns a status
    (`DN_OK` / `DN_ERR_*`, `CSRO_*`, `DNIO_*`); nothing calls `exit()`, and the global truncation
    order is never read.
  - Python: `pyoti.dense` mirrors the `pyoti.sparse` names and call signatures (`otinum`, `omat`,
    `arro`, `otife`, `omatfe`, `lil_matrix`, `csr_matrix`, the creators with `nip=`, module
    functions with `out=`, `solve` with the four sparse solvers, `save` / `read`, `elm_help`).
  - Tests: `tests/c/test_dense_{scalar,soa,linalg,aos,utils,io,gauss,csr}.c` against the
    `sotinum_t` / `arrso_t` oracle and semi-sparse, `tests/python/test_dense_*.py` against
    `pyoti.sparse`, the dense parameter of `tests/python/test_fem_elements.py`, and the dense twin in
    `tests/python/test_fem_twc.py`.
  - `examples/python/fem_twc.py --algebra dense`; `tools/bench_fem_twc.py` and
    `tools/bench_semisparse.py` cover the three algebras.
  - Performance (`reports/2026-09-30-dense-update/`): against sparse in its valid range, scalars
    about 5-6x faster, SoA arrays 12-100x, the TWC model 4.3-9.7x at 80x80; against semi-sparse a tie
    when operands share the labels 1..k, faster on products and sums over different label sets, and
    slower with more memory when values use only a few high labels.
  - Oversized requests fail with `MemoryError` / `DN_ERR_MEMORY` instead of an overcommitted
    allocation: a single coefficient buffer may not exceed `OTI_DENSE_MAX_MB` megabytes (default:
    the physical memory).

### Changed

- Semi-sparse SoA elementwise operations, functions, `matmul`, `transpose`, `add_bases` and
  `compact` no longer keep a result-sized buffer in the per-thread workspace after a call: they
  write into the destination directly (call-local scratch when it aliases an operand). After one
  `mul` of a 1000x1000 array (k = 5, order 3) the process held 439 MiB before and 11.5 MiB (the
  tables) after.
- Pinned `scikit-sparse<0.5`: 0.5 returns a tuple from `cholesky()`, which broke
  `solve(csr, b, solver='cholesky')`.
- `pyoti.fem`: mesh coordinates are built with the global algebra (`alg.array`) and
  `set_global_algebra` reports why an algebra fails its probe.
- `pyoti.semisparse.zeros` takes `nbases` as its second positional argument, as in `pyoti.sparse`
  (`bases=` stays as a keyword).
- `examples/python/fem_twc.py` allocates each element type once (it allocated for every element),
  builds the constitutive matrix once (it was built at every integration point) and scatters each
  element matrix with one `add_block` call (it made 64 Python get/add/set calls), for both
  algebras. The solution is bitwise unchanged.
- Semi-sparse kernels no longer compute a binomial coefficient per direction pair:
  `sshelp_comb()` uses 64-bit arithmetic for sets of at most 62 (it always went through a
  software 128-bit division), and the SoA elementwise, matrix, Gauss-point, CSR and truncated
  products and the element accessors (`oarrss_get_item_to`, `oarrss_set_item*`) compute each
  order's block offset once. On the TWC model (80 x 80 mesh, order 4, six bases) the element
  products take 0.56 s instead of 0.79 s, and with the example changes above the K assembly is
  11.0x faster than with `pyoti.sparse` (4.3x before).

- **Breaking:** the old `pyoti.dense` API is replaced by the rewrite above. Products no longer grow
  in order up to a global cap (`2 x 2 -> 4` before, now the operands' maximum), `det` / `inv` no
  longer need `set_trunc_order`, and `omat` follows the `matso` API. `import pyoti` still re-exports
  `pyoti.dense`, now with the new API; `pyoti.set_trunc_order` / `pyoti.get_trunc_order` are no
  longer available at the top level (they stay in `pyoti.core`). Earlier dense benchmark baselines
  are not comparable.

### Removed

- The old dense implementation: `src/c/dense/` and `include/oti/dense/` (replaced in place),
  `dhelp_dense_mult` (`include/oti/core/dense.h`, `src/c/core/dense_helper.c`), the old Cython
  `pyoti.dense` (`spr_omat`, `oti_n2m2`, `otibase`), the dormant FEM `feoarr_t` / `feotinum_t`
  sources (never compiled) with `fem/feoarr.pxi`, and `tests/python/test_dense.py`.
- The old, non-functional `src/c/semisparse/` (only `scalar/base.c` was compiled, and it referenced
  fields its own struct didn't have) and the matching `include/oti/semisparse/`,
  `include/pyoti/semisparse/`, replaced in place by the semi-sparse type above.

### Fixed

- `pyoti.sparse.read` wrote one byte past its filename buffer and misbehaved on an empty filename;
  `save`/`read` now accept non-ASCII and path-like names and raise Python exceptions for a missing
  or invalid file instead of exiting the interpreter.
- Quad9 elements: the centre shape function had a spurious factor of 0.5, so the shape functions
  summed to 0.5 at the centre.
- `oarrss_feval_to` divided by zero on an empty array with active bases.
- Dense (by the rewrite): `det` / `invert` segfaulted unless `set_trunc_order(arr.order)` was
  called first, `invert` returned zeros and `det` was wrong for n >= 4, `nbases > Nbasis(order)`
  called `exit()`, `otinum(3.0, 2, 0)` segfaulted, and the temporary pool was global and not
  thread-safe.

## [1.2.1] - 2026-09-27

### Added

- Lazy, in-memory direction-helper tables: `ndirs` and `fulldir` are built at `dhelp_load` (import
  time), and each order's `multtabl` is built the first time a multiplication needs it and cached
  for the rest of the process (an OpenMP critical section makes the first build thread-safe).
  `dhelp_default_nbasis(order)` encodes the per-order basis schedule, and the Cython layer exposes
  `dHelp.get_nbasis` / `dHelp.is_multtabl_loaded` for tests.
- `tools/bench_dhelp.py`: import time, RSS after import, and `mult_dir` / multiplication timings at
  several orders (`--json`).
- `tests/c/test_dhelp.c`: checks table values against `dhelp_precompute_multiply`, including an
  OpenMP parallel first touch.

### Changed

- Import time drops from about 1.3 s to about 0.16 s, and RSS after import from about 663 MiB to
  about 262 MiB (`tools/bench_dhelp.py`). The tables built at import are about 49 MB; most of the
  rest is the per-order temporaries of `dhelp_load_tmps`. The first multiplication at a given order
  now pays a one-time table build instead of that memory being paid at import for every order (for
  example, about 340 MB and about 0.14 s for order 4).

### Removed

- `make gendata` / the `otigen` CMake target, `src/datagen/`, and the ~857 MB of precomputed
  `build/data/*.npy` tables they generated.
- The `.npy` loaders in `src/c/core/load.c` and `pyoti`'s `precompute.py`.

## [1.2.0] - 2026-09-27

### Added

- `tests/python/test_sparse_scalar_functions.py`: checks every supported `pyoti.sparse` scalar
  function and operator (trigonometric, hyperbolic and their inverses, `exp`, `log`, `log10`,
  `logb`, `sqrt`, `cbrt`, `pow` with integer, real and OTI exponents, `erf`, `neg`, `abs`, and all
  real/OTI arithmetic operators) up to 6th order derivatives against exact `sympy` references, for
  both univariate derivatives and all mixed derivatives of f(x*y). Also covers the `out=` path of
  every function that accepts it, including clearing stale coefficients in the destination.
- `tests/python/test_sparse_scalar_utils.py`: unit tests for `sotinum.rom_eval` (Taylor polynomial
  and truncation error, polynomial exactness, bivariate case, basis order, omitted bases, array
  deltas, length mismatch), `truncate` (method and module function, with and without `out=`) and
  `truncate_order` (every cutoff from 0 to beyond the truncation order).
- `sympy` as a test-only dependency in `environment.yml` and the conda recipe's `test.requires`.
- `tests/python/test_sparse_array_ops.py`: checks the dense `matso` array operations of
  `pyoti.sparse` (elementwise arithmetic between arrays and reals, OTI scalars and real `dmat`
  arrays; powers; math functions; `dot`, `dot_product`, `transpose`, `det`, `norm`, `inv`,
  `inv_block`, `solve`; truncation and extraction utilities, `rom_eval`, `interp1d`,
  `moving_average`) up to 4th order derivatives in two bases against `sympy`, including the `out=`
  paths of these functions and the new shape validation. FE (`matsofe`) arrays are only covered by
  the shape/integration-point checks.
- `matso` supports the `@` operator (`__matmul__` / `__rmatmul__`, delegating to `dot`).
- `pyoti.sparse.lu_factor(A, out=None)` and `lu_solve((lu, piv), b, out=None)`: LU factorization
  with partial pivoting of a dense `matso`, `A = P L U`, with the same conventions as
  `scipy.linalg.lu_factor` / `lu_solve` (packed factors, 0-based `int32` pivots). Pivoting is
  decided by the real part (LAPACK `dgetrf`); every imaginary order of L and U follows by real
  triangular solves (HYPAD LU, Pan, Yu and Stewart 1997, Algorithm 3.1), so no OTI division is
  performed. `lu_solve` reuses the factors for any number of right-hand sides.
- C API (`include/oti/sparse/array/algebra_lu.h`): `arrso_solve[_to]` (block solver: one real
  factorization, every order by batched real solves), `arrso_lu_factor[_to]`,
  `arrso_lu_solve[_to]`, the packing helpers (`arrso_get_real_colmajor`,
  `arrso_get_order_colmajor`, `arrso_set_order_colmajor`, `arrso_permute_rows_to`,
  `arrso_tril_to` / `arrso_triu_to`, `arrso_set_nan`, `arrso_get_nbases`) and the status codes
  `OTI_LINALG_ERR_SIZE` / `_MEMORY` / `_PIVOT`. The `_to` variants accept an output that aliases an
  input.
- C interface to LAPACK (`include/oti/core/lapack.h`, library `otilapack`): Fortran `bind(C)`
  wrappers `oti_dgetrf`, `oti_dgetrs`, `oti_dtrsm`, `oti_dtrmm` and `oti_lapack_fits()`.
- Tests: `tests/c/test_lapack.c` (wrappers), `tests/c/test_sparse_linalg.c` (det / inv / solve /
  LU of OTI arrays up to n = 7, pivoting, aliasing, singular real part), and in
  `tests/python/test_sparse_array_ops.py` an OTI-valued 4x4 `det` against sympy (all derivatives up
  to 4th order, two bases), `K inv(K) = I` in every direction for n = 3..8, `lu_factor` /
  `lu_solve` against SciPy and `solve`, FE arrays, singular real parts and the error paths.
- `tools/bench_linalg.py`: timings and correctness checks of `det`, `inv`, `inv_block` and `solve`
  (`--json`).

### Changed

- Documented the `truncate_order` semantics: the real part is the term of order zero, so
  `truncate_order(0)` returns zero (with truncation order 0), and `truncate_order(k)` keeps orders
  `0 .. k-1`. Updated the Cython docstrings of `sotinum`, `matso`, `sotife` and `matsofe`, and added
  Doxygen blocks for `soti_`, `arrso_`, `fesoti_` and `fearrso_truncate_order[_to]` in
  `include/oti/sparse/`, including memory ownership and the reallocation requirements of the `_to`
  variants.
- Python tests brought in line with the `AGENTS.md` style rules: `test_sparse_scalar.py` rewritten
  (arithmetic split into OTI-OTI and real-OTI tests, incorrect comments corrected, `oti / real`
  case added; its function tests moved to the new 6th-order suite), C-style dividers removed from
  `test_version.py`, and minor docstring and formatting fixes in `test_imports.py` and
  `run_tests.py`.

- `pyoti.sparse` array operations validate their operands and raise `ValueError` for mismatched
  shapes, non-square arrays, wrongly shaped `out=` holders, slice assignments of the wrong shape and
  FE (`matsofe` / `sotife`) operands with different numbers of integration points, instead of
  reaching the C core's dimension checks, which print a message and terminate the interpreter with
  `exit()` (`sparse/array/checks.pxi`). Covered entry points: the `matso` and `matsofe` arithmetic
  operators, `matso` `**`, `set` and slice assignment, `sum` / `sub` / `mul` / `div` /
  `trunc_sub`, `dot` / `trunc_dot` / `dot_product`, `det`, `inv`, `inv_block`, `transpose`,
  `solve`, `interp1d`, `gauss_integrate`, and the `out=` paths of the math and truncation /
  extraction functions. The C API keeps its behaviour.
- Functions called with `out=` whose result is a float raise `TypeError` instead of silently
  ignoring `out`: `det` / `norm` of a real `dmat`, math and truncation functions of a real number
  and `sum` / `sub` / `mul` / `div` of two reals.
- **The build requires LAPACK / BLAS**, found by CMake's `find_package(LAPACK)` (32-bit integers,
  LP64). `OTI_BLA_VENDOR` (passed to `BLA_VENDOR`, e.g. `Apple`, `OpenBLAS`, `Generic`) selects the
  implementation; empty means CMake's default search order. `environment.yml` and the conda recipe
  add `libblas` / `liblapack`; the recipe builds with `-DOTI_BLA_VENDOR=Generic` so the package
  links conda-forge's switchable stubs.
- CMake >= 3.22 is required (`BLA_SIZEOF_INTEGER`).
- `solve` with a dense `matso` coefficient matrix runs in C (`arrso_solve_to`) instead of Python
  and SciPy; `solver` / `solver_args` only apply to a `csr_matrix`. `solve_dense` was removed.
- `inv` and `det` of arrays larger than 3x3 use the LU path; the closed forms remain for n <= 3
  (`_OTI_LINALG_CLOSED_FORM_MAX`).
- `arrso_invert_to`, `arrso_det_to`, `fearrso_invert_to` and `fearrso_det_to` return an `int`
  status instead of `void` (0 on success, > 0 singular real part, < 0 `OTI_LINALG_ERR_*`; the FE
  variants return the first nonzero status over the integration points). The allocating variants
  keep their signatures and fill the result with NaN on failure.
- `inv`, `solve`, `lu_factor` and `lu_solve` raise `numpy.linalg.LinAlgError` when the real part is
  singular, for every size (the closed forms now detect it too). `det` of a matrix larger than 3x3
  with a singular real part raises `LinAlgError` naming the limitation below.

### Fixed

- `soti_gem_ro_to` (and the semisparse `ssoti_gem_ro_to`) sized its temporary by the operand's
  actual order instead of its truncation order, so `soti_copy_to` terminated the process
  ("Cant change memory") whenever an operand's actual order was below its truncation order. This
  crashed `dot(dmat, matso)` and `dot_product` with a `dmat` operand for arrays of order >= 2.
- `dot(matso, dmat)` (and `dot(matsofe, dmat)`) raised `TypeError`: the dispatch tested the type
  of the left operand instead of the right one. Fixed in `pyoti.sparse`, in the static module
  template (`source_conv`, `source`) and in the 17 generated `onummXnY` modules.
- `solve` of a dense OTI system with a multi-column right-hand side returned the right-hand side's
  real part unchanged: the real solve discarded `scipy.linalg.lu_solve`'s result and relied on
  `overwrite_b`, which only works for Fortran-contiguous arrays.
- `pow(val, e, out=o)` with a `matso` exponent wrote `o` and then raised `UnboundLocalError`.
- `inv_block(arr, out=o)` left `o` with only the real part of the inverse, and
  `interp1d(x, xvals, yvals, out=o)` for a scalar `x` never wrote `o`: both rebound the local name
  that referenced `out`.
- The 4th derivative of `acosh` was wrong for every OTI type (sparse, dense and static):
  `der_r_acosh` in `src/c/real/function_derivatives.c` used `pow(x0, .2)` instead of
  `pow(x0, 2.)`. For example, at x = 1.7 it returned 0.0605 instead of -4.8245.
- Conda CI upload step failed with exit code 127 (`anaconda: command not found`): setup-miniconda
  activates a `test` environment rather than base, so the `anaconda` client installed into base was
  not on PATH. The workflow now calls it through `$(conda info --base)/bin/anaconda`.
- Conda CI build failed on every platform since the repository restructuring:
  - `src/c/fem/integration_points/real/base.c`: the prism integration-point block passed a
    `sotinum_t` where `fednum_get_item_k_to()` expects a `coeff_t*`. GCC 16 and clang 23 (the
    conda-forge compilers the recipe now uses) treat this as an error; the system compilers used by
    the previous recipe only warned.
  - `conda/meta.yaml`: `setuptools` added to the host requirements (conda-forge's Python 3.13 / pip
    no longer pull it in), and `{{ compiler('cxx') }}` added to the build requirements so the C++
    tests no longer fall back to the runner's system compiler. `environment.yml` gained
    `setuptools` to match. Both lines were later lost while editing the recipe's `about` section,
    which reintroduced `ModuleNotFoundError: No module named 'setuptools'` in the `oticython`
    step; they are restored, now with comments explaining why they are required.
  - Workflow: the Intel macOS job moved from the retired `macos-13` runner to `macos-15-intel`, and
    `setup-miniconda` no longer adds the `defaults` channel implicitly.
- `-Wstrict-prototypes` is now applied to C sources only instead of every Fortran file, and the
  `oticython` custom commands declare `POST_BUILD` explicitly (CMake policy CMP0175).
- `inv` of an n x n `matso` with n >= 4 returned zeros (`arrso_invert_to`).
- `det` of an n x n `matso` with n >= 4 used a generalized Sarrus rule and was wrong
  (`arrso_det_to`).

### Known issues

- `det` of an array larger than 3x3 whose real part is singular (e.g. `diag(e1, 1, 1, 1)`) raises
  `LinAlgError` instead of returning the determinant, whose derivatives can be nonzero
  (`bug-report.md`; strict xfail `test_det_singular_real_part_4x4`).

## [1.1.0] - 2026-09-07

### Added

- Unified versioning across all bindings, driven by the new root `VERSION` file:
  - **C**: generated `oti/version.h` with `OTI_VERSION_MAJOR/MINOR/PATCH`, `OTI_VERSION_STRING`,
    `OTI_VERSION_NUMBER` and `OTI_VERSION_ENCODE()`, plus the runtime accessors `oti_version()`,
    `oti_version_numbers()` and `oti_version_number()`.
  - **Fortran**: generated `oti_version` module exposing `OTI_VERSION_STRING`, `OTI_VERSION_MAJOR/MINOR/PATCH`
    and `OTI_VERSION_NUMBER`.
  - **Python**: `pyoti.__version__`, `pyoti.__version_info__` and `pyoti.version_number()`, plus
    `pyoti.core.c_version()`, `c_version_info()` and `c_version_number()` reporting the version of the
    linked C library so header/library mismatches are detectable at run time.
- `tools/bump_version.py` to bump the version and open a changelog section in one command.
- Version consistency tests for C (`test_c_version`), Fortran (`test_f_version`) and Python
  (`tests/python/test_version.py`), plus a `version-check` CI job and conda recipe test commands.
- The conda recipe now verifies the compilation it produces: the native suite runs via `ctest`
  during the build phase, and the full Python suite runs against the installed package during the
  test phase, so a broken build cannot produce an uploadable package.

### Changed

- The conda recipe reads its version from the root `VERSION` file instead of hardcoding it. This
  supersedes the previously hardcoded `1.0.0`, which had drifted from the CMake project version
  (`0.1`) and the `setup.py` version (`0.1`).
- `CMakeLists.txt` derives `project(oti VERSION ...)` from the `VERSION` file.

### Removed

- The unused `OTI_LIBRARY_VERSION_MAJOR` / `OTI_LIBRARY_VERSION_MINOR` CMake variables.

## [1.0.0]

Baseline release, as published to the `mauriaristi` Anaconda channel. Includes the modernization
work carried out before versioning was unified:

- Python 3.13+ support.
- NumPy 2.0+ support (`NPY_NO_DEPRECATED_API` enforced at build time).
- Cython 3 as the extension compiler.
