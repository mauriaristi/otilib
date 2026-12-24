# OTI numbers in C -> CMakeLists.txt file
#
# Created by:
# Mauricio Aristizabal Cano
# Date created: June 12 2018
#
# This file sets up CMake to run the appropriate commands to
# compile the OTI number library project.

# 3.22: FindLAPACK honours BLA_SIZEOF_INTEGER (see the LAPACK section below).
cmake_minimum_required(VERSION 3.22)

# -------------------------------------------------------------------------------------------------
# Single source of truth for the library version.
#
# The root VERSION file is the ONLY place where the version number is written by hand. Every other
# artifact (C header, Fortran module, Python module, conda recipe) is generated from it or reads it,
# so a release bump is a one-line edit (see tools/bump_version.py).
# -------------------------------------------------------------------------------------------------
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" OTI_VERSION_RAW)
string(STRIP "${OTI_VERSION_RAW}" OTI_VERSION)

if(NOT OTI_VERSION MATCHES "^([0-9]+)\\.([0-9]+)\\.([0-9]+)$")
  message(FATAL_ERROR
    "The VERSION file must contain a MAJOR.MINOR.PATCH version; got '${OTI_VERSION}'.")
endif()

set(OTI_VERSION_MAJOR ${CMAKE_MATCH_1})
set(OTI_VERSION_MINOR ${CMAKE_MATCH_2})
set(OTI_VERSION_PATCH ${CMAKE_MATCH_3})

# Name of the global project.
project(oti
  VERSION ${OTI_VERSION}
  LANGUAGES Fortran C)

# Default to Release when the user has not selected a build type.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING
    "Build type (Release, Debug, RelWithDebInfo, MinSizeRel)" FORCE)
endif()

# Position-independent code, C99 standard, and relocatable RPATH defaults.
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_MACOSX_RPATH ON)
set(CMAKE_BUILD_RPATH_USE_ORIGIN ON)

# -std=c99 makes glibc hide every POSIX declaration (fseeko / ftello in the io modules, mkdtemp in
# the io tests, ...); GCC 14+ then rejects the implicit declarations as errors. _DEFAULT_SOURCE
# restores glibc's default POSIX 2008 + BSD/SVID set without changing the language standard. Not
# on Apple, whose libc already declares them and where feature-test macros restrict, not extend.
if(UNIX AND NOT APPLE)
  add_compile_definitions(_DEFAULT_SOURCE)
endif()

# macOS: no unwind tables in gfortran objects. ld64 cannot turn gfortran's DWARF unwind data into
# compact unwind and warns once per procedure (~39,000 lines per conda build). Fortran code raises no
# exceptions, so the tables are not needed.
if(APPLE AND CMAKE_Fortran_COMPILER_ID STREQUAL "GNU")
  add_compile_options(
    "$<$<COMPILE_LANGUAGE:Fortran>:-fno-asynchronous-unwind-tables;-fno-unwind-tables>")
endif()

# MinGW's off_t is 32-bit unless _FILE_OFFSET_BITS=64; the io modules seek past 2 GB.
if(MINGW)
  add_compile_definitions(_FILE_OFFSET_BITS=64)
endif()

# Bridge legacy -DPython_EXECUTABLE=... (e.g. from older scripts or conda recipes) to Python3.
if(DEFINED Python_EXECUTABLE AND NOT DEFINED Python3_EXECUTABLE)
  set(Python3_EXECUTABLE "${Python_EXECUTABLE}" CACHE FILEPATH "Path to the Python 3 interpreter")
endif()

message(STATUS "SETTING UP COMPILATION FOR OTIlib ${PROJECT_VERSION}")

message(STATUS "Compiler IDs")
message(STATUS "      C: ${CMAKE_C_COMPILER_ID}")
message(STATUS "    CXX: ${CMAKE_CXX_COMPILER_ID}")
message(STATUS "Fortran: ${CMAKE_Fortran_COMPILER_ID}")

# Make the scripts available in the 'cmake' directory.
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_LIST_DIR}/cmake")

# -------------------------------------------------------------------------------------------------
# Build options
# -------------------------------------------------------------------------------------------------
option(USE_OPENMP "Use OpenMP to enable <omp.h>" ON)
set(OTI_PARALLEL "" CACHE STRING
  "Parallel execution backend: openmp, pthreads, or serial (empty: auto from USE_OPENMP)")

# Backward-compatible replacement for GENERATE_CYTHON_OTI.
set(_oti_build_python_default ON)
if(DEFINED GENERATE_CYTHON_OTI AND NOT DEFINED OTI_BUILD_PYTHON)
  set(_oti_build_python_default "${GENERATE_CYTHON_OTI}")
endif()
option(OTI_BUILD_PYTHON
  "Build the Python/Cython pyoti extension modules" ${_oti_build_python_default})

option(OTI_SHARED_LIB
  "Build liboti as a shared library (required for shared Python state)" ON)
option(OTI_BUILD_EXAMPLES "Build C and Fortran examples" ON)
option(BUILD_TESTING "Build the test suite" ON)
option(OTI_BUILD_BENCH "Build the C semi-sparse benchmarks in tools/bench" OFF)
option(OTI_BUILD_STATIC_BLOCK "Build the static block-kernel harness in tools/static_block" OFF)
option(OTI_BUILD_FORTRAN_NDARRAY "Build the Fortran ndarray module and its tests" ON)
option(GENERATE_FORTRAN "Generate the Fortran library wrapper" OFF)

message(STATUS "USE_OPENMP: ${USE_OPENMP}")
message(STATUS "OTI_SHARED_LIB: ${OTI_SHARED_LIB}")
message(STATUS "OTI_BUILD_PYTHON: ${OTI_BUILD_PYTHON}")
message(STATUS "OTI_BUILD_EXAMPLES: ${OTI_BUILD_EXAMPLES}")

# -------------------------------------------------------------------------------------------------
# Parallel backend detection (PLAN-ndarray-contracts.md 5.6)
#
# -DOTI_PARALLEL=openmp|pthreads|serial (empty: auto from USE_OPENMP).
# When OTI_PARALLEL is pthreads or serial, OpenMP is never searched or linked.
# Try CMake's standard OpenMP search first so conda (llvm-openmp via CONDA_PREFIX/CMAKE_PREFIX_PATH),
# an explicit -DOpenMP_ROOT=..., or system OpenMP wins. Only fall back to Homebrew libomp on macOS
# when nothing else matched and OpenMP_ROOT was not explicitly set.
# -------------------------------------------------------------------------------------------------
find_package(Threads REQUIRED)

set(LINK_TARGET_OMP_C "")
set(LINK_TARGET_OMP_Fortran "")
string(TOLOWER "${OTI_PARALLEL}" _oti_parallel_req)

if(_oti_parallel_req STREQUAL "")
  if(USE_OPENMP)
    set(_oti_probe_omp ON)
    set(_oti_require_omp OFF)
  else()
    set(_oti_probe_omp OFF)
    set(_oti_require_omp OFF)
  endif()
elseif(_oti_parallel_req STREQUAL "openmp")
  set(_oti_probe_omp ON)
  set(_oti_require_omp ON)
elseif(_oti_parallel_req STREQUAL "pthreads" OR _oti_parallel_req STREQUAL "serial")
  set(_oti_probe_omp OFF)
  set(_oti_require_omp OFF)
else()
  message(FATAL_ERROR
    "Invalid OTI_PARALLEL='${OTI_PARALLEL}'. Expected openmp, pthreads, serial, or empty.")
endif()

if(_oti_probe_omp)
  message(STATUS "OPENMP compilation - Enabled. Checking for OpenMP.")
  find_package(OpenMP QUIET)

  if(NOT OpenMP_C_FOUND AND APPLE AND NOT DEFINED OpenMP_ROOT AND "$ENV{OpenMP_ROOT}" STREQUAL "")
    execute_process(
      COMMAND brew --prefix libomp
      OUTPUT_VARIABLE _oti_brew_libomp
      OUTPUT_STRIP_TRAILING_WHITESPACE
      RESULT_VARIABLE _oti_brew_rc
      ERROR_QUIET)
    if(_oti_brew_rc EQUAL 0 AND EXISTS "${_oti_brew_libomp}")
      set(OpenMP_ROOT "${_oti_brew_libomp}")
      find_package(OpenMP)
    endif()
  endif()

  if(OpenMP_C_FOUND)
    message(STATUS "OpenMP-C found (${OpenMP_C_VERSION}); enabling for C compilation.")
    set(LINK_TARGET_OMP_C OpenMP::OpenMP_C)
  elseif(_oti_require_omp)
    message(FATAL_ERROR "OTI_PARALLEL=openmp requested, but OpenMP-C was not found.")
  else()
    message(STATUS "OpenMP-C not found; C will compile without OpenMP.")
  endif()

  if(OpenMP_Fortran_FOUND)
    message(STATUS "OpenMP-Fortran found (${OpenMP_Fortran_VERSION}); enabling for Fortran compilation.")
    set(LINK_TARGET_OMP_Fortran OpenMP::OpenMP_Fortran)
  endif()
else()
  message(STATUS "OPENMP compilation - Disabled (OTI_PARALLEL=${OTI_PARALLEL})")
endif()

# Determinism (PLAN-ndarray-contracts.md 5.4): no fast-math and no vector math library, which would
# change results between builds.
foreach(_oti_v CMAKE_C_FLAGS CMAKE_C_FLAGS_RELEASE CMAKE_C_FLAGS_DEBUG CMAKE_C_FLAGS_RELWITHDEBINFO)
  if("${${_oti_v}}" MATCHES "-ffast-math|-Ofast|-fveclib|-mveclibabi")
    message(FATAL_ERROR "${_oti_v} must not contain fast-math or a vector math library (contracts 5.4)")
  endif()
endforeach()

# Execution-layer backend (PLAN-ndarray-contracts.md 5.6).
if(_oti_parallel_req STREQUAL "pthreads")
  set(_oti_parallel_resolved "pthreads")
  add_compile_definitions(OTI_PARALLEL_PTHREADS)
elseif(LINK_TARGET_OMP_C)
  set(_oti_parallel_resolved "openmp")
  add_compile_definitions(OTI_PARALLEL_OPENMP)
else()
  set(_oti_parallel_resolved "serial")
  add_compile_definitions(OTI_PARALLEL_SERIAL)
endif()
message(STATUS "OTI_PARALLEL: ${_oti_parallel_resolved}")

# -------------------------------------------------------------------------------------------------
# LAPACK / BLAS.
#
# Required by the dense linear algebra of the C core (LU factorization, solve, inverse, determinant)
# and the ndarray BLAS / LAPACK dispatch. The C code only calls the C wrappers of
# include/oti/core/lapack.h (src/c/core/lapack.c), which reach the routines through the provider
# table of src/c/core/lapack_provider.c; liboti links the target LAPACK::LAPACK found here.
#
# OTI_BLA_VENDOR selects the implementation (CMake's BLA_VENDOR values, e.g. Apple, OpenBLAS,
# Generic, Intel10_64lp). Empty means CMake's default search order. The conda recipe uses Generic
# so that conda-forge's switchable libblas / liblapack stubs are linked.
#
# BLA_SIZEOF_INTEGER = 4: the wrappers use 32-bit integers (LP64 LAPACK).
# -------------------------------------------------------------------------------------------------
set(OTI_BLA_VENDOR "" CACHE STRING "LAPACK vendor passed to FindLAPACK as BLA_VENDOR (empty: auto)")

if(OTI_BLA_VENDOR)
  set(BLA_VENDOR ${OTI_BLA_VENDOR})
endif()

set(BLA_SIZEOF_INTEGER 4)

# MinGW (Windows): import libraries for conda-forge's DLL-only libblas / liblapack.
if(MINGW)
  find_package(Python3 COMPONENTS Interpreter REQUIRED)
  if(NOT Python_EXECUTABLE)
    set(Python_EXECUTABLE "${Python3_EXECUTABLE}")
  endif()
  include(MinGWImportLibs)
endif()

find_package(LAPACK REQUIRED)

message(STATUS "LAPACK libraries: ${LAPACK_LIBRARIES}")

# Vendor of the linked LAPACK (PLAN-ndarray-contracts.md 8.3), written to the generated header
# oti/core/lapack_config.h as OTI_LAPACK_VENDOR (OTI_LAPACK_VENDOR_* of lapack.h) and the build-time
# hidden string-length convention OTI_LAPACK_STRLEN (OTI_STRLEN_*). Accelerate when BLA_VENDOR is
# Apple or a library (or its real path) is Accelerate / vecLib / libBLAS / libLAPACK or the SDK's
# usr/lib/libblas.tbd / liblapack.tbd (which re-export Accelerate); else the real path names
# OpenBLAS, MKL or BLIS / libFLAME; else a generic Fortran-built LAPACK. Accelerate is used through
# its $NEWLAPACK symbols only (no hidden lengths); every other vendor through name_ with hidden
# lengths at the end. The run-time probe confirms the Accelerate case (tests/c/test_lapack.c).
set(OTI_LAPACK_VENDOR_NAME "GENERIC")

if("${BLA_VENDOR}" STREQUAL "Apple")
  set(OTI_LAPACK_VENDOR_NAME "ACCELERATE")
endif()

foreach(oti_lapack_item ${LAPACK_LIBRARIES})
  set(oti_lapack_real "${oti_lapack_item}")

  if(IS_ABSOLUTE "${oti_lapack_item}" AND EXISTS "${oti_lapack_item}")
    get_filename_component(oti_lapack_real "${oti_lapack_item}" REALPATH)
  endif()

  foreach(oti_lapack_path "${oti_lapack_item}" "${oti_lapack_real}")
    if(oti_lapack_path MATCHES "Accelerate\\.framework|vecLib|/libBLAS\\.|/libLAPACK\\."
        OR oti_lapack_path MATCHES "/usr/lib/lib(blas|lapack)\\.tbd$")
      set(OTI_LAPACK_VENDOR_NAME "ACCELERATE")
    endif()
  endforeach()

  if(NOT OTI_LAPACK_VENDOR_NAME STREQUAL "ACCELERATE")
    string(TOLOWER "${oti_lapack_real}" oti_lapack_lower)
    if(oti_lapack_lower MATCHES "openblas")
      set(OTI_LAPACK_VENDOR_NAME "OPENBLAS")
    elseif(oti_lapack_lower MATCHES "mkl")
      set(OTI_LAPACK_VENDOR_NAME "MKL")
    elseif(oti_lapack_lower MATCHES "blis|flame")
      set(OTI_LAPACK_VENDOR_NAME "BLIS")
    endif()
  endif()
endforeach()

set(OTI_LAPACK_STRLEN 1)

if(OTI_LAPACK_VENDOR_NAME STREQUAL "ACCELERATE")
  set(OTI_LAPACK_VENDOR_ID 3)
  set(OTI_LAPACK_STRLEN 0)
elseif(OTI_LAPACK_VENDOR_NAME STREQUAL "OPENBLAS")
  set(OTI_LAPACK_VENDOR_ID 2)
elseif(OTI_LAPACK_VENDOR_NAME STREQUAL "MKL")
  set(OTI_LAPACK_VENDOR_ID 4)
elseif(OTI_LAPACK_VENDOR_NAME STREQUAL "BLIS")
  set(OTI_LAPACK_VENDOR_ID 5)
else()
  set(OTI_LAPACK_VENDOR_ID 1)
endif()

message(STATUS "LAPACK vendor: ${OTI_LAPACK_VENDOR_NAME} (string-length convention ${OTI_LAPACK_STRLEN})")

# Accelerate's $NEWLAPACK interface needs macOS 13.3. The project default deployment target is raised
# to it; an explicitly cached lower value is an error.
if(APPLE AND OTI_LAPACK_VENDOR_NAME STREQUAL "ACCELERATE")
  if("${CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL ""
      OR CMAKE_OSX_DEPLOYMENT_TARGET VERSION_LESS "13.3")
    if(NOT "$CACHE{CMAKE_OSX_DEPLOYMENT_TARGET}" STREQUAL ""
        AND "$CACHE{CMAKE_OSX_DEPLOYMENT_TARGET}" VERSION_LESS "13.3")
      message(FATAL_ERROR "Accelerate ($NEWLAPACK) needs CMAKE_OSX_DEPLOYMENT_TARGET >= 13.3, "
                          "got $CACHE{CMAKE_OSX_DEPLOYMENT_TARGET}")
    endif()
    set(CMAKE_OSX_DEPLOYMENT_TARGET "13.3")
    message(STATUS "macOS deployment target raised to 13.3 for Accelerate ($NEWLAPACK)")
  endif()
endif()

file(CONFIGURE OUTPUT "${PROJECT_BINARY_DIR}/include/oti/core/lapack_config.h"
     CONTENT "#ifndef OTI_CORE_LAPACK_CONFIG_H
#define OTI_CORE_LAPACK_CONFIG_H
// Generated by CMake (root CMakeLists.txt, LAPACK section). Do not edit.
#define OTI_LAPACK_VENDOR ${OTI_LAPACK_VENDOR_ID} // ${OTI_LAPACK_VENDOR_NAME}
#define OTI_LAPACK_STRLEN ${OTI_LAPACK_STRLEN}
#endif
" @ONLY)

# Phase 3 provides oti_blas_caps() and the BLAS thread scopes: switch on the scoped parallel path of
# oti_parallel_for_blas() (src/c/core/exec.c, contracts 5.5).
add_compile_definitions(OTI_EXEC_BLAS_SCOPES)

# -------------------------------------------------------------------------------------------------
# Version artifacts generated from the root VERSION file.
#
# All of these are written into the build tree (never into the source tree) so that the repository
# never holds a second, stale copy of the version number:
#
#   ${PROJECT_BINARY_DIR}/include/oti/version.h     -> C / C++ / Cython
#   ${PROJECT_BINARY_DIR}/generated/oti_version.f90 -> Fortran
#   ${PROJECT_BINARY_DIR}/pyoti/_version.py         -> Python (pyoti.__version__)
# -------------------------------------------------------------------------------------------------
set(OTI_GENERATED_INCLUDE_DIR "${PROJECT_BINARY_DIR}/include")
set(OTI_GENERATED_SOURCE_DIR  "${PROJECT_BINARY_DIR}/generated")

file(MAKE_DIRECTORY "${OTI_GENERATED_INCLUDE_DIR}/oti")
file(MAKE_DIRECTORY "${OTI_GENERATED_SOURCE_DIR}")
file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/pyoti")

configure_file(
  "${PROJECT_SOURCE_DIR}/include/oti/version.h.in"
  "${OTI_GENERATED_INCLUDE_DIR}/oti/version.h"
  @ONLY)

configure_file(
  "${PROJECT_SOURCE_DIR}/src/fortran/core/oti_version.f90.in"
  "${OTI_GENERATED_SOURCE_DIR}/oti_version.f90"
  @ONLY)

configure_file(
  "${PROJECT_SOURCE_DIR}/src/python/pyoti/python/_version.py.in"
  "${PROJECT_BINARY_DIR}/pyoti/_version.py"
  @ONLY)

# The generated header must be visible everywhere "oti/version.h" is included.
include_directories("${OTI_GENERATED_INCLUDE_DIR}")

# -------------------------------------------------------------------------------------------------
# Subdirectories (liboti first so downstream targets can link against it directly).
# -------------------------------------------------------------------------------------------------
add_subdirectory(src "${PROJECT_BINARY_DIR}/lib")

if(BUILD_TESTING)
  enable_testing()
endif()

# Fortran ndarray module and CFI shim (PLAN-ndarray.md "Fortran interoperability", Phase F2).
if(OTI_BUILD_FORTRAN_NDARRAY AND EXISTS "${PROJECT_SOURCE_DIR}/src/fortran/ndarray/CMakeLists.txt")
  add_subdirectory(src/fortran/ndarray "${PROJECT_BINARY_DIR}/lib/fortran_ndarray")
endif()

# Python/Cython extension modules; CMake build metadata lives in pyoti_build/ so build/pyoti/ stays
# a clean importable package.
if(OTI_BUILD_PYTHON)
  add_subdirectory(src/python/pyoti "${PROJECT_BINARY_DIR}/pyoti_build")
endif()

if(BUILD_TESTING)
  add_subdirectory(tests "${PROJECT_BINARY_DIR}/tests")
endif()

# C benchmarks of the semi-sparse types (tools/bench), built only on request.
if(OTI_BUILD_BENCH)
  add_subdirectory(tools/bench "${PROJECT_BINARY_DIR}/tools/bench")
endif()

if(OTI_BUILD_STATIC_BLOCK)
  add_subdirectory(tools/static_block "${PROJECT_BINARY_DIR}/tools/static_block")
endif()

if(OTI_BUILD_EXAMPLES)
  add_subdirectory(examples "${PROJECT_BINARY_DIR}/examples")
endif()
