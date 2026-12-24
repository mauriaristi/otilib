#!/usr/bin/env bash
# Abort the build on the first failing command, so that a failed compilation or a failed test
# never produces a package.
set -ex

# `source: path: ..` copies the whole working tree, including any build/ directory the developer
# already has. Its CMakeCache.txt holds absolute paths from the original location, so configuring
# on top of it fails; start from a clean directory instead.
rm -rf build
mkdir build
cd build

# ${CMAKE_ARGS} (unquoted, word-split on purpose) carries conda-build's toolchain settings:
# sysroot, find-root path, deployment target and cross-compilation flags.
# Generic + $PREFIX: link conda-forge's libblas / liblapack stubs (switchable after install).
# Without the prefix path, macOS finds the SDK's libblas.tbd (Accelerate) first.
# Python3_EXECUTABLE / Python_EXECUTABLE: use the host Python for Cython builds.
# Ninja: compiles the Cython modules while the Fortran libraries they link are still building; the
# Makefile generator waits for each linked target first.
cmake -G Ninja ${CMAKE_ARGS} -DOTI_BLA_VENDOR=Generic -DCMAKE_PREFIX_PATH="$PREFIX" \
      -DPython3_EXECUTABLE="$PYTHON" -DPython_EXECUTABLE="$PYTHON" ..
cmake --build . -j "${CPU_COUNT:-2}"

# Native (C / Fortran / C++) test suite. This runs in the build environment, where the compilers
# and the freshly built binaries are available, so a package is only produced if the compiled
# library actually works on this platform.
ctest --output-on-failure --timeout 300 -j"${CPU_COUNT:-2}"

cp -r pyoti "$SP_DIR/pyoti"
