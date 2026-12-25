# Helper to compile Cython extension modules as first-class CMake targets.
#
# Replaces the legacy setup.py.in and vendored FindCython.cmake / UseCython.cmake modules.
# Generated C files are written into the build tree (cython_gen/) so the source tree stays clean.

function(oti_add_cython_module target pyx_file module_name subdir)
  cmake_parse_arguments(_arg "" "" "EXTRA_LIBS" ${ARGN})

  get_filename_component(_out_name "${pyx_file}" NAME_WE)

  if("${subdir}" STREQUAL "")
    set(_gen_dir "${CMAKE_CURRENT_BINARY_DIR}/cython_gen")
    set(_mod_pxi_dir "${CMAKE_CURRENT_SOURCE_DIR}/cython/${_out_name}")
    set(_out_dir "${PROJECT_BINARY_DIR}/pyoti")
    set(_install_dir "pyoti")
    if(APPLE)
      set(_rpath "@loader_path")
    else()
      set(_rpath "$ORIGIN")
    endif()
  else()
    set(_gen_dir "${CMAKE_CURRENT_BINARY_DIR}/cython_gen/${subdir}")
    set(_mod_pxi_dir "${CMAKE_CURRENT_SOURCE_DIR}/cython/${subdir}/${_out_name}")
    set(_out_dir "${PROJECT_BINARY_DIR}/pyoti/${subdir}")
    set(_install_dir "pyoti/${subdir}")
    if(APPLE)
      set(_rpath "@loader_path/..")
    else()
      set(_rpath "$ORIGIN/..")
    endif()
  endif()

  file(MAKE_DIRECTORY "${_gen_dir}")
  set(_gen_c "${_gen_dir}/${_out_name}.c")

  set(_mod_pxi_deps "")
  if(IS_DIRECTORY "${_mod_pxi_dir}")
    file(GLOB_RECURSE _mod_pxi_deps CONFIGURE_DEPENDS "${_mod_pxi_dir}/*.pxi")
  endif()

  # CMake makes a custom command wait for every library its target links. Cython needs only the files in
  # DEPENDS, so with Ninja the modules can compile while the Fortran libraries are still building.
  set(_explicit_only "")
  if(CMAKE_VERSION VERSION_GREATER_EQUAL "3.27")
    set(_explicit_only DEPENDS_EXPLICIT_ONLY)
  endif()

  # -X c_api_binop_methods=True: Cython ignores # cython: directives inside included .pxi files
  # (common/directives.pxi), so pass the legacy default on the command line. Modules that opt out
  # (dense.pyx, semisparse.pyx) put `# cython: c_api_binop_methods=False` at the top of their
  # .pyx file, which overrides -X.
  add_custom_command(
    OUTPUT "${_gen_c}"
    COMMAND "${Python3_EXECUTABLE}" -m cython
      -3
      -X c_api_binop_methods=True
      --module-name "${module_name}"
      -I "${PROJECT_SOURCE_DIR}/include"
      -I "${CMAKE_CURRENT_SOURCE_DIR}/cython"
      -o "${_gen_c}"
      "${pyx_file}"
    DEPENDS "${pyx_file}" ${OTI_CYTHON_SHARED_DEPS} ${_mod_pxi_deps}
    COMMENT "Cythonizing ${module_name}"
    VERBATIM
    ${_explicit_only}
  )

  Python3_add_library(${target} MODULE WITH_SOABI "${_gen_c}")

  set_target_properties(${target} PROPERTIES
    OUTPUT_NAME "${_out_name}"
    LIBRARY_OUTPUT_DIRECTORY "${_out_dir}"
    RUNTIME_OUTPUT_DIRECTORY "${_out_dir}"
    BUILD_RPATH "${_rpath}"
    INSTALL_RPATH "${_rpath}"
  )

  target_include_directories(${target} PRIVATE
    "${Python3_NumPy_INCLUDE_DIRS}"
    "${PROJECT_SOURCE_DIR}/include"
    "${OTI_GENERATED_INCLUDE_DIR}"
  )

  target_compile_definitions(${target} PRIVATE
    CYTHON_TRACE_NOGIL=1
    NPY_NO_DEPRECATED_API=NPY_1_7_API_VERSION
  )

  target_link_libraries(${target} PRIVATE oti ${LINK_TARGET_OMP_C} ${_arg_EXTRA_LIBS})

  install(TARGETS ${target} LIBRARY DESTINATION "${_install_dir}")
endfunction()
