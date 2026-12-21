# OTIlib Python package (pyoti) build using first-class CMake Cython targets.

find_package(Python3 3.11 REQUIRED COMPONENTS Interpreter Development.Module NumPy)

execute_process(
  COMMAND "${Python3_EXECUTABLE}" -c "import Cython; print(Cython.__version__)"
  OUTPUT_VARIABLE OTI_CYTHON_VERSION
  OUTPUT_STRIP_TRAILING_WHITESPACE
  RESULT_VARIABLE _oti_cython_rc
)
if(NOT _oti_cython_rc EQUAL 0)
  message(FATAL_ERROR "Cython >= 3.0 is required when OTI_BUILD_PYTHON=ON")
endif()
if(OTI_CYTHON_VERSION VERSION_LESS "3.0")
  message(FATAL_ERROR "Cython >= 3.0 is required; found ${OTI_CYTHON_VERSION}")
endif()
message(STATUS "Found Cython: ${OTI_CYTHON_VERSION} (${Python3_EXECUTABLE})")

include(OTICython)

# Shared .pxd/.pxi dependencies across all Cython extension modules.
file(GLOB_RECURSE _oti_pxd_deps CONFIGURE_DEPENDS
  "${PROJECT_SOURCE_DIR}/include/pyoti/*.pxd"
  "${PROJECT_SOURCE_DIR}/include/pyoti/*.pxi"
)
file(GLOB _oti_common_pxi CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/cython/common/*.pxi"
)
file(GLOB _oti_nd_pxi CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/cython/real/ndarray/*.pxi"
)
set(OTI_CYTHON_SHARED_DEPS ${_oti_pxd_deps} ${_oti_common_pxi} ${_oti_nd_pxi})

# Core and algebra extension modules.
set(_all_cython_targets "")
foreach(_mod core real fem)
  oti_add_cython_module(
    "pyoti_${_mod}"
    "${CMAKE_CURRENT_SOURCE_DIR}/cython/${_mod}.pyx"
    "pyoti.${_mod}"
    ""
  )
  list(APPEND _all_cython_targets "pyoti_${_mod}")
endforeach()

foreach(_mod dense sparse semisparse)
  oti_add_cython_module(
    "pyoti_full_${_mod}"
    "${CMAKE_CURRENT_SOURCE_DIR}/cython/full/${_mod}.pyx"
    "pyoti.full.${_mod}"
    "full"
  )
  list(APPEND _all_cython_targets "pyoti_full_${_mod}")
endforeach()

foreach(_mod semisparse dense)
  oti_add_cython_module(
    "pyoti_diagonal_${_mod}"
    "${CMAKE_CURRENT_SOURCE_DIR}/cython/diagonal/${_mod}.pyx"
    "pyoti.diagonal.${_mod}"
    "diagonal"
  )
  list(APPEND _all_cython_targets "pyoti_diagonal_${_mod}")
endforeach()

option(OTI_BUILD_STATIC_PYTHON "Build the 17 static pyoti.static.* and experimental modules" ON)
if(OTI_BUILD_STATIC_PYTHON)
  file(GLOB _static_pyx CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/cython/static/*.pyx"
  )
  foreach(_pyx ${_static_pyx})
    get_filename_component(_name "${_pyx}" NAME_WE)
    oti_add_cython_module(
      "pyoti_static_${_name}"
      "${_pyx}"
      "pyoti.static.${_name}"
      "static"
    )
    list(APPEND _all_cython_targets "pyoti_static_${_name}")
  endforeach()

  oti_add_cython_module(
    "pyoti_experimental"
    "${CMAKE_CURRENT_SOURCE_DIR}/cython/experimental.pyx"
    "pyoti.experimental"
    ""
    EXTRA_LIBS otiarrinter
  )
  list(APPEND _all_cython_targets "pyoti_experimental")
endif()

# Copy pure-Python sources and code-generation assets into build/pyoti/ and register install rules.
set(_pyoti_copy_files
  __init__.py
  whereotilib.py
  residual.py
  auxFunctions.py
  fmod_writer.py
  cmod_writer.py
  block_kernel_writer.py
  base_derivs_fortran.f90
  core_functions.f90
)
foreach(_f ${_pyoti_copy_files})
  configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/python/${_f}"
    "${PROJECT_BINARY_DIR}/pyoti/${_f}"
    COPYONLY
  )
  install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/python/${_f}" DESTINATION "pyoti")
endforeach()

configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/python/full/__init__.py"
  "${PROJECT_BINARY_DIR}/pyoti/full/__init__.py"
  COPYONLY
)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/python/full/__init__.py" DESTINATION "pyoti/full")

configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/python/diagonal/__init__.py"
  "${PROJECT_BINARY_DIR}/pyoti/diagonal/__init__.py"
  COPYONLY
)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/python/diagonal/__init__.py" DESTINATION "pyoti/diagonal")

configure_file(
  "${CMAKE_CURRENT_SOURCE_DIR}/python/static/__init__.py"
  "${PROJECT_BINARY_DIR}/pyoti/static/__init__.py"
  COPYONLY
)
install(FILES "${CMAKE_CURRENT_SOURCE_DIR}/python/static/__init__.py" DESTINATION "pyoti/static")

install(FILES "${PROJECT_BINARY_DIR}/pyoti/_version.py" DESTINATION "pyoti")

file(COPY "${CMAKE_CURRENT_SOURCE_DIR}/python/source_conv"
     DESTINATION "${PROJECT_BINARY_DIR}/pyoti")
install(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/python/source_conv" DESTINATION "pyoti")

# Convenience aggregate target matching the legacy build command (`make oticython`).
add_custom_target(oticython ALL DEPENDS ${_all_cython_targets})
