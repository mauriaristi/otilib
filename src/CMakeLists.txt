# OTI numbers in C and Fortran -> CMakeLists.txt file
#
# Created by:
# Mauricio Aristizabal Cano
# Date: June 12 2018

# C-only diagnostics: gfortran warns on every file if this reaches the Fortran compiler.
add_compile_options(
  $<$<COMPILE_LANGUAGE:C>:-Wall>
  $<$<COMPILE_LANGUAGE:C>:-Wstrict-prototypes>
)

include_directories(
  "${PROJECT_SOURCE_DIR}/include"
  "${OTI_GENERATED_INCLUDE_DIR}"
  "${PROJECT_SOURCE_DIR}/src/c"
)

link_directories("${PROJECT_BINARY_DIR}/lib")

# =========================================================================
#                Setup Fortran compilation
# =========================================================================

# Each Fortran module is compiled by exactly one target per module directory: two targets writing the
# same .mod file race in a parallel build. otistatic owns master_parameters and real_utils of the
# static family; the other static targets link otistatic to use them.
file(GLOB static_f90
  fortran/static/oti*.f90
  fortran/static/real_utils.f90
  fortran/static/master_parameters.f90
)

file(GLOB sparse_f
  fortran/sparse/soti_n1.f90
  fortran/core/oti_core.f90
  fortran/core/real_utils.f90
  fortran/core/master_parameters.f90
)

file(GLOB cwrap_f90
  fortran/static/cwrap*.f90
)

# The generated oti_version module is compiled into both Fortran families. It declares PARAMETERs
# only, so the duplication costs no symbols; each family emits its own .mod into its own module
# directory (see the module output note below).
set(OTI_Fortran_VERSION_SRC "${OTI_GENERATED_SOURCE_DIR}/oti_version.f90")

add_library(otistatic STATIC
  ${static_f90}
  ${OTI_Fortran_VERSION_SRC}
)

add_library(otifsparse STATIC
  ${sparse_f}
  ${OTI_Fortran_VERSION_SRC}
)

add_library(oticwrap STATIC
  ${cwrap_f90}
)

target_link_libraries(oticwrap otistatic)

file(GLOB array_interface_f90
  fortran/experimental/array_interface*.f90
)

add_library(otiarrinter STATIC
  ${array_interface_f90}
)

target_link_libraries(otiarrinter oticwrap otistatic)

# -------------------------------------------------------------------
# Fortran module output directories.
#
# fortran/static/ and fortran/core/ both declare MODULE master_parameters
# and MODULE real_utils with different interfaces (core's RPrint takes an
# extra `advance` argument, static's does not). Emitting them all into a
# single directory makes the targets clobber each other's .mod files, so
# whether the build succeeds depends on target ordering. Give each family
# its own directory and propagate it to consumers via PUBLIC includes.
# -------------------------------------------------------------------

set(OTI_Fortran_MODDIR_STATIC "${PROJECT_BINARY_DIR}/lib/mod_static")
set(OTI_Fortran_MODDIR_SPARSE "${PROJECT_BINARY_DIR}/lib/mod_sparse")

foreach(oti_f_target otistatic oticwrap otiarrinter)
  set_target_properties(${oti_f_target} PROPERTIES
    Fortran_MODULE_DIRECTORY "${OTI_Fortran_MODDIR_STATIC}")
  target_include_directories(${oti_f_target} PUBLIC
    "${OTI_Fortran_MODDIR_STATIC}")
endforeach()

set_target_properties(otifsparse PROPERTIES
  Fortran_MODULE_DIRECTORY "${OTI_Fortran_MODDIR_SPARSE}")
target_include_directories(otifsparse PUBLIC
  "${OTI_Fortran_MODDIR_SPARSE}")

set(ISOCBIND_Fortran_LFLAG "")
if(CMAKE_Fortran_COMPILER_ID STREQUAL "GNU")
  # Allow unrestricted line lengths when compiling generated Fortran with gfortran.
  target_compile_options(otistatic PRIVATE -ffree-line-length-0)
  target_compile_options(otiarrinter PRIVATE -ffree-line-length-0)

  # otim3n4.f90 alone takes minutes at -O3 on CI and most targets wait for it. In Release, build it
  # with -O2, the vectorizer and -O3's inlining limits (added after -O3, so -O2 wins): about half the
  # compile time, and equal or better run time on every operation measured. Only this file: some
  # operations of the smaller types (division, sin) get up to 1.5x slower with these flags.
  set_source_files_properties(fortran/static/otim3n4.f90 PROPERTIES COMPILE_OPTIONS
    "$<$<CONFIG:Release>:-O2;-ftree-vectorize;--param=max-inline-insns-auto=30;--param=early-inlining-insns=14;--param=inline-min-speedup=15>")
  set(ISOCBIND_Fortran_LFLAG gfortran)
elseif(CMAKE_Fortran_COMPILER_ID STREQUAL "Intel"
       OR CMAKE_Fortran_COMPILER_ID STREQUAL "IntelLLVM")
  set(ISOCBIND_Fortran_LFLAG ifcore)
endif()

# =========================================================================
#                Setup C library compilation
# =========================================================================

if(OTI_SHARED_LIB)
  set(_oti_lib_type SHARED)
else()
  set(_oti_lib_type STATIC)
endif()

add_library(oti ${_oti_lib_type}
  c/version.c
  c/core.c
  c/core/exec.c
  c/core/meta.c
  c/core/lapack.c
  c/core/lapack_provider.c
  c/core/tangent.c
  c/real_ndarray.c
  c/real.c
  c/full/dense.c
  c/full/sparse.c
  c/full/semisparse.c
  c/diagonal/semisparse.c
  c/diagonal/dense.c
  c/static.c
  c/fem.c
)

set_target_properties(oti PROPERTIES
  C_STANDARD 99
  C_STANDARD_REQUIRED ON
  C_EXTENSIONS OFF
)

# Legacy C translation units keep -fwrapv; the ndarray/exec/meta/lapack TUs below override it with
# -ffp-contract=off;-fno-wrapv so signed overflow remains visible to UBSan and rounding is fixed
# across platforms (PLAN-ndarray-contracts.md S12, 2.3, 8.3, 8.6).
target_compile_options(oti PRIVATE $<$<COMPILE_LANGUAGE:C>:-fwrapv>)
set_source_files_properties(
  c/real_ndarray.c
  c/core/exec.c
  c/core/meta.c
  c/core/lapack.c
  c/core/lapack_provider.c
  c/core/tangent.c
  c/diagonal/semisparse.c
  c/diagonal/dense.c
  PROPERTIES COMPILE_OPTIONS "-ffp-contract=off;-fno-wrapv"
)

target_include_directories(oti
  PUBLIC
    "${PROJECT_SOURCE_DIR}/include"
    "${OTI_GENERATED_INCLUDE_DIR}"
  PRIVATE
    "${PROJECT_SOURCE_DIR}/src/c"
)

if(OTI_SHARED_LIB)
  # One shared liboti holds process globals (__PY_ERROR_OTI_EXIT, ndb_tls_arena, sshelp/dhelp
  # caches, oti_ctx, LAPACK provider probe) for every Cython extension module.
  target_link_libraries(oti
    PUBLIC
      m ${CMAKE_DL_LIBS} Threads::Threads ${LINK_TARGET_OMP_C}
    PRIVATE
      oticwrap otistatic LAPACK::LAPACK ${ISOCBIND_Fortran_LFLAG}
  )

  # On Linux ELF, bind internal function calls within liboti.so directly instead of routing
  # cross-TU calls through the PLT (macOS Mach-O two-level namespace already does this).
  if(UNIX AND NOT APPLE)
    target_link_options(oti PRIVATE -Wl,-Bsymbolic-functions)
  endif()

  if(APPLE)
    set(_oti_rpath_origin "@loader_path")
  else()
    set(_oti_rpath_origin "$ORIGIN")
  endif()

  if(OTI_BUILD_PYTHON)
    set(_oti_out_dir "${PROJECT_BINARY_DIR}/pyoti")
    set(_oti_install_dir "pyoti")
  else()
    set(_oti_out_dir "${PROJECT_BINARY_DIR}/lib")
    set(_oti_install_dir "lib")
  endif()

  set_target_properties(oti PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY "${_oti_out_dir}"
    RUNTIME_OUTPUT_DIRECTORY "${_oti_out_dir}"
    BUILD_RPATH "${_oti_rpath_origin}"
    INSTALL_RPATH "${_oti_rpath_origin}"
  )

  if(WIN32)
    set_target_properties(oti PROPERTIES
      WINDOWS_EXPORT_ALL_SYMBOLS ON
      ARCHIVE_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/lib"
    )
    if(MINGW)
      target_link_options(oti PRIVATE -Wl,--export-all-symbols)
    endif()
    install(TARGETS oti
      RUNTIME DESTINATION "${_oti_install_dir}"
      LIBRARY DESTINATION "${_oti_install_dir}"
    )
  else()
    install(TARGETS oti LIBRARY DESTINATION "${_oti_install_dir}")
  endif()
else()
  target_link_libraries(oti PUBLIC
    m oticwrap otistatic LAPACK::LAPACK ${CMAKE_DL_LIBS} ${ISOCBIND_Fortran_LFLAG}
    Threads::Threads ${LINK_TARGET_OMP_C}
  )
endif()
