# OTIlib Test Suite CMake Configuration

enable_testing()

# C tests
add_subdirectory(c)

# Fortran tests
if(CMAKE_Fortran_COMPILER)
    add_subdirectory(fortran)
endif()

# C++ tests (only when a C++ compiler is available)
include(CheckLanguage)
check_language(CXX)

if(CMAKE_CXX_COMPILER)
    add_subdirectory(cpp)
endif()
