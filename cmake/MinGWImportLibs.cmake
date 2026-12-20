# -------------------------------------------------------------------------------------------------
# MinGW import libraries for conda-forge's libblas / liblapack.
#
# On Windows these ship as DLLs only (Library/bin/libblas.dll, Library/bin/liblapack.dll), with no
# import library. GNU ld can link a DLL directly, but the MKL variant of liblapack.dll only forwards
# its exports to mkl_rt, and a direct link to it crashes at load time ("32 bit pseudo relocation
# ... out of range"). So lib<name>.dll.a import libraries are made from the DLLs' export tables
# (cmake/mingw_implib.py) and handed to FindLAPACK. They only name libblas.dll / liblapack.dll, so
# conda's switchable BLAS (blas=*=mkl, blas=*=openblas, ...) keeps working.
#
# Skipped unless MINGW, and when the user already set BLAS_blas_LIBRARY or LAPACK_lapack_LIBRARY.
# Needs Python_EXECUTABLE (find_package(Python) before including this file).
# -------------------------------------------------------------------------------------------------
if (MINGW AND NOT BLAS_blas_LIBRARY AND NOT LAPACK_lapack_LIBRARY)

  find_file(OTI_BLAS_DLL   libblas.dll   PATH_SUFFIXES bin Library/bin)
  find_file(OTI_LAPACK_DLL liblapack.dll PATH_SUFFIXES bin Library/bin)

  if (OTI_BLAS_DLL AND OTI_LAPACK_DLL)

    # objdump / dlltool next to the compiler: the conda packages only put the prefixed names
    # (x86_64-w64-mingw32-objdump, ...) on PATH.
    get_filename_component(oti_mingw_bin "${CMAKE_C_COMPILER}" DIRECTORY)
    get_filename_component(oti_mingw_cc  "${CMAKE_C_COMPILER}" NAME_WE)
    string(REGEX REPLACE "gcc$" "" oti_mingw_prefix "${oti_mingw_cc}")

    if (NOT CMAKE_OBJDUMP)
      find_program(CMAKE_OBJDUMP NAMES ${oti_mingw_prefix}objdump objdump HINTS "${oti_mingw_bin}")
    endif ()

    if (NOT CMAKE_DLLTOOL)
      find_program(CMAKE_DLLTOOL NAMES ${oti_mingw_prefix}dlltool dlltool HINTS "${oti_mingw_bin}")
    endif ()

    if (NOT CMAKE_OBJDUMP OR NOT CMAKE_DLLTOOL)
      message(FATAL_ERROR "objdump / dlltool not found; they are needed to create the MinGW import "
                          "libraries for ${OTI_BLAS_DLL} and ${OTI_LAPACK_DLL}.")
    endif ()

    set(oti_implib_dir "${PROJECT_BINARY_DIR}/implibs")

    execute_process(
      COMMAND "${Python_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/cmake/mingw_implib.py"
              "${CMAKE_OBJDUMP}" "${CMAKE_DLLTOOL}" "${oti_implib_dir}"
              "${OTI_BLAS_DLL}" "${OTI_LAPACK_DLL}"
      RESULT_VARIABLE oti_implib_status)

    if (NOT oti_implib_status EQUAL 0)
      message(FATAL_ERROR "Could not create the MinGW import libraries for BLAS / LAPACK.")
    endif ()

    set(BLAS_blas_LIBRARY     "${oti_implib_dir}/libblas.dll.a"   CACHE FILEPATH "" FORCE)
    set(LAPACK_lapack_LIBRARY "${oti_implib_dir}/liblapack.dll.a" CACHE FILEPATH "" FORCE)

    # The import libraries are found under the Generic names (blas, lapack).
    if (NOT OTI_BLA_VENDOR)
      set(BLA_VENDOR Generic)
    endif ()

  else ()

    message(STATUS "MinGW: libblas.dll / liblapack.dll not found; using FindLAPACK's own search.")

  endif ()

endif ()
# -------------------------------------------------------------------------------------------------
