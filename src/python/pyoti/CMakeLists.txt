# OTI numbers in C -> CMakeLists.txt file
#
# Created by:
# Mauricio Aristizabal Cano
# Date: June 14 2018
#


# -------------------------------------------------------------------
# --------------------- BUILD OTILIB - PYTHON -----------------------
# -------------------------------------------------------------------

# 1. Copy python files to the lib directory.
# Change to generate the proper file in compile time.

FILE(MAKE_DIRECTORY ${PROJECT_BINARY_DIR}/tmp_src)

# Copy the pure python files of the library to the library folder.
FILE(COPY  python/whereotilib.py  python/auxFunctions.py
	DESTINATION "${PROJECT_BINARY_DIR}/pyoti/" )

FILE(COPY  python/__init__.py
	DESTINATION "${PROJECT_BINARY_DIR}/pyoti" )


SET(CYTHON_BUILD_DIR     "${PROJECT_BINARY_DIR}/pyoti"                   )
SET(CYTHON_SOUCE_DIR     "${PROJECT_SOURCE_DIR}/src/python/pyoti/cython" )
SET(CYTHON_INCLUDE_DIR   "${PROJECT_SOURCE_DIR}/include"                 )

# Where CMake generated "oti/version.h" lives; the extensions include it through c_otilib.pxd.
SET(CYTHON_GENERATED_INCLUDE_DIR "${OTI_GENERATED_INCLUDE_DIR}"          )
SET(CYTHON_SETUP_DIR     "${PROJECT_BINARY_DIR}/tmp_src"                 )
SET(CYTHON_LINK_DIR      "${PROJECT_BINARY_DIR}/lib"                     )


SET(CYTHON_COMPILE_INTEL_FLAG "False")
SET(CYTHON_COMPILE_GNU_FLAG "False")

# Use the default compiler as the precall for the cython command line (passed through
# "cmake -E env", which works with every generator and shell).
SET(CYTHON_CMD_CALL_PREC "CC=${CMAKE_C_COMPILER}")
SET(CYTHON_SETUP_COMPILER_ARG "")

if (MINGW)
  # setuptools uses MSVC on Windows unless told otherwise; its mingw32 compiler reads CC.
  SET(CYTHON_SETUP_COMPILER_ARG "--compiler=mingw32")
endif()

# Compiler dependent flags:
if (CMAKE_C_COMPILER_ID STREQUAL "Intel")
  # using Intel icc.
  SET(CYTHON_COMPILE_INTEL_FLAG  "True") 	
endif()

if (CMAKE_C_COMPILER_ID STREQUAL "IntelLLVM")
  # using Intel icx.
	SET(CYTHON_COMPILE_INTEL_FLAG  "True") 	
endif()

if (CMAKE_C_COMPILER_ID STREQUAL "AppleClang")
  
  # Avoidin using Clang (compilation issues)
  SET(CYTHON_COMPILE_GNU_FLAG  "False")

  # Reset the cython pre-compilation flag
  # to use "gcc wrapper".
  set(CYTHON_CMD_CALL_PREC "DISTUTILS_DEBUG=1")

endif()

# if (CMAKE_C_COMPILER_ID STREQUAL "MSVC")
#   # using Visual Studio C++
# endif()

if (CMAKE_C_COMPILER_ID STREQUAL "GNU")
  # using GCC
  SET(CYTHON_COMPILE_GNU_FLAG  "True") 	
endif()



# TODO: Add option to selectively compile static libraries.
SET(CYTHON_COMPILE_STATIC_FLAG "True")



SET(CYTHON_SOURCES_NAMES dense.pyx core.pyx)

SET(CYTHONIZE_BUILD_DIR   "${PROJECT_BINARY_DIR}/tmp_src"                )
SET(CYTHONIZE_INCLUDE_DIR "${PROJECT_SOURCE_DIR}/include"                )

if(APPLE)
	# Apple requires the arquitecture to be defined.
	# SET(DUTILS_ECARG1 "-arch i386"  )
	# SET(DUTILS_ECARG2 "-arch x86_64")

	SET(DUTILS_ECARG1 "-I.")
	SET(DUTILS_ECARG2 "-I.")

else()
	# these are dummy arguments for distutils, because linux does
	# not require setting this
	SET(DUTILS_ECARG1 "-I.")
	SET(DUTILS_ECARG2 "-I.")

endif()

configure_file (
  "${PROJECT_SOURCE_DIR}/src/python/pyoti/cython/setup.py.in"
  "${PROJECT_BINARY_DIR}/tmp_src/setup.py"
  )


# message( STATUS "Using the f")

message(STATUS ">>> CYTHON_CMD_CALL_PREC: ${CYTHON_CMD_CALL_PREC}")



# CMAKE
ADD_CUSTOM_TARGET(oticython ALL
	DEPENDS oti otiarrinter otilapack)

# # 2. Execute Cython setup call 
ADD_CUSTOM_COMMAND (
	TARGET  oticython
	POST_BUILD
	# COMMAND python3 ${CYTHON_SETUP_DIR}/setup.py build_ext -b${PROJECT_BINARY_DIR} 
	# COMMAND CC=icc python3 ${CYTHON_SETUP_DIR}/setup.py build_ext -b${PROJECT_BINARY_DIR} 
	COMMAND ${CMAKE_COMMAND} -E env ${CYTHON_CMD_CALL_PREC}
	        ${Python_EXECUTABLE} ${CYTHON_SETUP_DIR}/setup.py -q build_ext
	        ${CYTHON_SETUP_COMPILER_ARG} -b${PROJECT_BINARY_DIR} -j 8 -v
)
# Copy the pure Python files with CMake's portable copy commands.
SET(PYOTI_PY_SRC_DIR "${PROJECT_SOURCE_DIR}/src/python/pyoti/python")

ADD_CUSTOM_COMMAND (
	TARGET  oticython
	POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E copy ${PYOTI_PY_SRC_DIR}/__init__.py            ${CYTHON_BUILD_DIR}/
	COMMAND ${CMAKE_COMMAND} -E copy ${PYOTI_PY_SRC_DIR}/whereotilib.py         ${CYTHON_BUILD_DIR}/
	COMMAND ${CMAKE_COMMAND} -E copy ${PYOTI_PY_SRC_DIR}/auxFunctions.py        ${CYTHON_BUILD_DIR}/
	COMMAND ${CMAKE_COMMAND} -E copy ${PYOTI_PY_SRC_DIR}/fmod_writer.py         ${CYTHON_BUILD_DIR}/
	COMMAND ${CMAKE_COMMAND} -E copy ${PYOTI_PY_SRC_DIR}/cmod_writer.py         ${CYTHON_BUILD_DIR}/
	COMMAND ${CMAKE_COMMAND} -E copy ${PYOTI_PY_SRC_DIR}/base_derivs_fortran.f90 ${CYTHON_BUILD_DIR}/
	COMMAND ${CMAKE_COMMAND} -E copy ${PYOTI_PY_SRC_DIR}/core_functions.f90     ${CYTHON_BUILD_DIR}/
	# copy_directory copies the contents, so the destination names source_conv itself.
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${PYOTI_PY_SRC_DIR}/source_conv
	        ${CYTHON_BUILD_DIR}/source_conv
)

# -------------------------------------------------------------------
# --------------------- BUILD OTILIB - PYTHON -----------------------
# -------------------------------------------------------------------

