# C Tests for OTIlib

include_directories(
    "${PROJECT_SOURCE_DIR}/include"
    "${OTI_GENERATED_INCLUDE_DIR}"
    "${PROJECT_SOURCE_DIR}/src/c"
)

link_directories(
    "${PROJECT_BINARY_DIR}/lib"
)

add_executable(test_c_scalar test_scalar.c)
target_link_libraries(test_c_scalar oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_scalar_test COMMAND test_c_scalar)

add_executable(test_c_array test_array.c)
target_link_libraries(test_c_array oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_array_test COMMAND test_c_array)

add_executable(test_c_version test_version.c)
target_link_libraries(test_c_version oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_version_test COMMAND test_c_version)

add_executable(test_c_lapack test_lapack.c)
target_link_libraries(test_c_lapack oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_lapack_test COMMAND test_c_lapack)

# Sparse OTI linear algebra (LU / solve).
add_executable(test_c_sparse_linalg test_sparse_linalg.c)
target_link_libraries(test_c_sparse_linalg oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_sparse_linalg_test COMMAND test_c_sparse_linalg)

# Lazy, in-memory direction-helper tables (nbasis schedule, lazy multtabl build, thread safety).
add_executable(test_c_dhelp test_dhelp.c)
target_link_libraries(test_c_dhelp oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_dhelp_test COMMAND test_c_dhelp)

# Semi-sparse OTI numbers (PLAN-semisparse.md):
#   core   index helpers (unions, local/global ranks, remaps, table sub-block vs rank);
#   scalar ssotinum_t against the sotinum_t oracle;
#   soa    oarrss_t (SoA arrays) against the arrso_t oracle;
#   aos    arrss_t (AoS arrays) against the arrso_t oracle.
# A test whose source is not written yet is skipped, so the tree always configures.
foreach(ss_test core scalar soa aos review utils io gauss csr)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_semisparse_${ss_test}.c")
        add_executable(test_c_semisparse_${ss_test} test_semisparse_${ss_test}.c)
        target_link_libraries(test_c_semisparse_${ss_test} oti oticwrap ${LINK_TARGET_OMP_C})
        add_test(NAME c_semisparse_${ss_test}_test COMMAND test_c_semisparse_${ss_test})
    endif()
endforeach()

# Tangent solves of the matrix inverse (oti/core/tangent.h) and the dense / semi-sparse inv built on them.
add_executable(test_c_inv_tangent test_inv_tangent.c)
target_link_libraries(test_c_inv_tangent oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_inv_tangent_test COMMAND test_c_inv_tangent)

# Result columns of one full matmul in parallel: same result as the serial path.
add_executable(test_c_matmul_parallel test_matmul_parallel.c)
target_link_libraries(test_c_matmul_parallel oti oticwrap Threads::Threads ${LINK_TARGET_OMP_C})
add_test(NAME c_matmul_parallel_test COMMAND test_c_matmul_parallel)

# Dense OTI numbers (PLAN-dense-update.md), each against the sotinum_t / arrso_t oracle and
# cross-checked with semi-sparse:
#   scalar otinum_t;   soa    oarr_t (SoA);        linalg LU, solve, inv, det;
#   aos    arro_t;     utils  order plumbing, truncated products, rom_eval;
#   io     save/read;  gauss  feoarr_t;            csr    lilo_t / csro_t;
#   review edge cases found in review.
# A test whose source is not written yet is skipped, so the tree always configures.
foreach(dn_test scalar soa linalg aos utils io gauss csr review 7c)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_dense_${dn_test}.c")
        add_executable(test_c_dense_${dn_test} test_dense_${dn_test}.c)
        target_link_libraries(test_c_dense_${dn_test} oti oticwrap ${LINK_TARGET_OMP_C})
        add_test(NAME c_dense_${dn_test}_test COMMAND test_c_dense_${dn_test})
    endif()
endforeach()

# Regression tests for the 2026-11-14 review (W5b), written by the oracle agent. Each case runs in a
# forked child; under a sanitizer build UBSan must stop at the first report.
add_executable(test_c_review_w5b test_review_w5b.c)
target_link_libraries(test_c_review_w5b oti oticwrap ${LINK_TARGET_OMP_C})
add_test(NAME c_review_w5b_test COMMAND test_c_review_w5b)
set_tests_properties(c_review_w5b_test PROPERTIES ENVIRONMENT "UBSAN_OPTIONS=halt_on_error=1")

# n-dimensional real arrays (PLAN-ndarray.md, contracts section 10), written by the oracle agent:
#   core   descriptors, state word, ownership, validator, overlap, statuses;
#   views  basic indexing and view functions;     iter   the multi-operand iterator;
#   ufunc  elementwise arithmetic and functions;   reduce, blas, linalg, index in later phases.
# A test whose source is not written yet is skipped, so the tree always configures.
foreach(nd_test core views iter ufunc reduce blas linalg linalg_tier2 tensor index alloc)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_real_ndarray_${nd_test}.c")
        add_executable(test_c_real_ndarray_${nd_test} test_real_ndarray_${nd_test}.c)
        target_link_libraries(test_c_real_ndarray_${nd_test} oti oticwrap ${LINK_TARGET_OMP_C})
        add_test(NAME c_real_ndarray_${nd_test}_test COMMAND test_c_real_ndarray_${nd_test})
    endif()
endforeach()

# Wave 2 OTI residual-based Tier-2 solvers and contractions (dense + semi-sparse).
foreach(t2_test dense_tier2 semisparse_tier2)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_${t2_test}.c")
        add_executable(test_c_${t2_test} test_${t2_test}.c)
        target_link_libraries(test_c_${t2_test} oti oticwrap ${LINK_TARGET_OMP_C})
        add_test(NAME c_${t2_test}_test COMMAND test_c_${t2_test})
    endif()
endforeach()

# Execution layer: oti_ctx, oti_parallel_for, determinism (Phase X).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_exec.c")
    add_executable(test_c_exec test_exec.c)
    target_link_libraries(test_c_exec oti oticwrap Threads::Threads ${LINK_TARGET_OMP_C})
    add_test(NAME c_exec_test COMMAND test_c_exec)
endif()

# Pthreads backend and concurrency stress tests (Phase P).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_pthreads.c")
    add_executable(test_c_pthreads test_pthreads.c)
    target_link_libraries(test_c_pthreads oti oticwrap Threads::Threads ${LINK_TARGET_OMP_C})
    add_test(NAME c_pthreads_test COMMAND test_c_pthreads)
endif()

# OTI layout metadata oti_meta_t (Phase 7a, contracts section 7), written by the oracle agent.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_oti_meta.c")
    add_executable(test_c_oti_meta test_oti_meta.c)
    target_link_libraries(test_c_oti_meta oti oticwrap ${LINK_TARGET_OMP_C})
    add_test(NAME c_oti_meta_test COMMAND test_c_oti_meta)
endif()

# Phase 7b readiness and non-finite zero-skip checks of the dense 7a arrays, written by the oracle agent.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_dense_7b_ready.c")
    add_executable(test_c_dense_7b_ready test_dense_7b_ready.c)
    target_link_libraries(test_c_dense_7b_ready oti oticwrap ${LINK_TARGET_OMP_C})
    add_test(NAME c_dense_7b_ready_test COMMAND test_c_dense_7b_ready)
endif()

# Phase 7b dense SoA n-D C API (views, assignment rules, reservations, strided kernels), oracle agent.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_dense_7b.c")
    add_executable(test_c_dense_7b test_dense_7b.c)
    target_link_libraries(test_c_dense_7b oti oticwrap ${LINK_TARGET_OMP_C})
    add_test(NAME c_dense_7b_test COMMAND test_c_dense_7b)
endif()

# slice_size() of src/c/core/utils.c (empty, reversed and extreme-step ranges), nd-core agent.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_core_slice.c")
    add_executable(test_c_core_slice test_core_slice.c)
    target_link_libraries(test_c_core_slice oti oticwrap ${LINK_TARGET_OMP_C})
    add_test(NAME c_core_slice_test COMMAND test_c_core_slice)
endif()

# darr_abs / darr_abs_to / darr_self_abs on non-integer, signed-zero and non-finite values, nd-core agent.
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_real_darr_abs.c")
    add_executable(test_c_real_darr_abs test_real_darr_abs.c)
    target_link_libraries(test_c_real_darr_abs oti oticwrap ${LINK_TARGET_OMP_C})
    add_test(NAME c_real_darr_abs_test COMMAND test_c_real_darr_abs)
endif()

# Phase U independent C oracle tests (PLAN-ndarray.md "Phase U"; build-orch/briefs/U-oracle.md):
#   inplace  dense C/F/mixed layouts, strided views + guards, `_to` reuse and failure preservation;
#   bases    semi-sparse SoA basis unions (equal/disjoint/nested/interleaved), orders 1-4, zero-skip;
#   threads  semi-sparse OpenMP bit-identity at 1, 2 and N threads (below/above thresholds);
#   status   the 13 former exit() sites in src/c/semisparse/ (gated until M4, no fork()).
# A test whose source is not written yet is skipped, so the tree always configures.
foreach(u_test inplace bases threads status)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_unify_${u_test}.c")
        add_executable(test_c_unify_${u_test} test_unify_${u_test}.c)
        target_link_libraries(test_c_unify_${u_test} oti oticwrap ${LINK_TARGET_OMP_C})
        add_test(NAME c_unify_${u_test}_test COMMAND test_c_unify_${u_test})
    endif()
endforeach()
if(TARGET test_c_unify_status)
    target_compile_definitions(test_c_unify_status PRIVATE OTI_TEST_UNIFY_STATUS_ENABLED=1)
endif()

# Phase 8 independent C oracle tests (PLAN-ndarray.md "Phase 8"; build-orch/p8-notes/oracle-c.md):
#   soa_nd        n-D creators, views, BUSY/READONLY, advanced indexing, broadcasting, OTS v2, layouts;
#   linalg        det_ex (ERROR/EXACT + scaling), det_nd atomicity, stacked matmul/solve/inv + OMP;
#   aos_gauss_csr arrss_t on ndarr_t, unified feoarrss_t (nblocks, nip, nrows, ncols), csrss_solve_rhs.
# A test whose source is not written yet is skipped, so the tree always configures.
foreach(p8_test soa_nd linalg aos_gauss_csr)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_phase8_${p8_test}.c")
        add_executable(test_c_phase8_${p8_test} test_phase8_${p8_test}.c)
        target_link_libraries(test_c_phase8_${p8_test} oti oticwrap ${LINK_TARGET_OMP_C})
        add_test(NAME c_phase8_${p8_test}_test COMMAND test_c_phase8_${p8_test})
    endif()
endforeach()

# Phase 9 independent C oracle tests (PLAN-ndarray.md "Phase 9"; PLAN-ndarray-contracts.md 4.2, 11.8):
#   sparse_interop  sotinum_t/status invariants, arrso_*_RO/_OR & fearrso_*_RF/_FR on ndarr_t,
#                   arrso_real_view read-only strided view, get_im/get_deriv regression;
#   real_gauss      fednum_t / fedarr_t on ndarr_t (nip, nrows, ncols) F-order, full API, aliasing,
#                   ndarr_t operand layouts, elemd_t lifecycle.
# A test whose source is not written yet is skipped, so the tree always configures.
foreach(p9_test sparse_interop real_gauss)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_phase9_${p9_test}.c")
        add_executable(test_c_phase9_${p9_test} test_phase9_${p9_test}.c)
        target_link_libraries(test_c_phase9_${p9_test} oti oticwrap ${LINK_TARGET_OMP_C})
        add_test(NAME c_phase9_${p9_test}_test COMMAND test_c_phase9_${p9_test})
    endif()
endforeach()

# Static arrays as fixed-(k, p) dense SoA and Fortran cwrap wrappers (PLAN-ndarray.md Phase 10).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_static_array.c")
    add_executable(test_c_static_array test_static_array.c)
    target_link_libraries(test_c_static_array oti oticwrap ${LINK_TARGET_OMP_C})
    add_test(NAME c_static_array_test COMMAND test_c_static_array)
endif()

if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_static_cwrap.c")
    add_executable(test_c_static_cwrap test_static_cwrap.c)
    target_link_libraries(test_c_static_cwrap oti oticwrap ${LINK_TARGET_OMP_C})
    add_test(NAME c_static_cwrap_test COMMAND test_c_static_cwrap)
endif()

# Diagonal semi-sparse and dense scalar, metadata, SoA, AoS, I/O, Gauss, and CSR tests (PLAN-diagonal.md Phases 1-3, 5).
foreach(dg_test scalar soa linalg tier2 rom_eval convert pthreads aos io gauss csr dense)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_diagonal_${dg_test}.c")
        add_executable(test_c_diagonal_${dg_test} test_diagonal_${dg_test}.c)
        if(dg_test STREQUAL "pthreads")
            target_link_libraries(test_c_diagonal_${dg_test} oti oticwrap Threads::Threads ${LINK_TARGET_OMP_C})
        else()
            target_link_libraries(test_c_diagonal_${dg_test} oti oticwrap ${LINK_TARGET_OMP_C})
        endif()
        add_test(NAME c_diagonal_${dg_test}_test COMMAND test_c_diagonal_${dg_test})
    endif()
endforeach()

# Ensure native C test binaries locate shared liboti.dll on Windows when run via ctest.
if(WIN32 AND OTI_SHARED_LIB)
    get_directory_property(_oti_c_tests TESTS)
    if(_oti_c_tests)
        set_tests_properties(${_oti_c_tests} PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:oti>")
    endif()
endif()
