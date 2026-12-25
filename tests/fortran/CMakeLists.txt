# Fortran Tests for OTIlib

include_directories(
    "${PROJECT_BINARY_DIR}/lib"
    "${PROJECT_SOURCE_DIR}/include/"
)

link_directories(
    "${PROJECT_BINARY_DIR}/lib"
)

add_executable(test_f_static_scalar test_static_scalar.f90)
target_link_libraries(test_f_static_scalar otistatic ${LINK_TARGET_OMP_Fortran})
add_test(NAME fortran_static_scalar_test COMMAND test_f_static_scalar)

add_executable(test_f_sparse_scalar test_sparse_scalar.f90)
target_link_libraries(test_f_sparse_scalar otifsparse ${LINK_TARGET_OMP_Fortran})
add_test(NAME fortran_sparse_scalar_test COMMAND test_f_sparse_scalar)

# oti_version is compiled into both Fortran families; link against the static one.
add_executable(test_f_version test_version.f90)
target_link_libraries(test_f_version otistatic ${LINK_TARGET_OMP_Fortran})
add_test(NAME fortran_version_test COMMAND test_f_version)

# Static Fortran cwrap wrappers on the fixed-(k, p) dense SoA descriptor (PLAN-ndarray.md Phase 10).
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/test_static_cwrap.f90")
    add_executable(test_f_static_cwrap test_static_cwrap.f90)
    target_link_libraries(test_f_static_cwrap oti oticwrap otistatic ${LINK_TARGET_OMP_Fortran})
    add_test(NAME fortran_static_cwrap_test COMMAND test_f_static_cwrap)
endif()
