@echo on
setlocal enabledelayedexpansion

:: `source: path: ..` copies the whole working tree, including any build/ directory the developer
:: already has. Start from a clean directory instead.
if exist build cmake -E rm -rf build
if errorlevel 1 exit /b 1

:: Ensure both the host runtime DLLs (libblas/liblapack) and build MinGW runtime DLLs are on PATH
:: for ctest, and strip any directory containing sh.exe (e.g. Git Bash's usr\bin on GitHub Actions)
:: because CMake's "MinGW Makefiles" generator refuses to configure if sh.exe is on PATH.
set "PATH=%LIBRARY_BIN%;%BUILD_PREFIX%\Library\bin;%PATH%"
"%PYTHON%" -c "import os; print(os.pathsep.join(d for d in os.environ['PATH'].split(os.pathsep) if d and not os.path.isfile(os.path.join(d, 'sh.exe'))))" > _clean_path.txt
if errorlevel 1 exit /b 1
for /f "usebackq delims=" %%P in ("_clean_path.txt") do set "PATH=%%P"
del _clean_path.txt

:: Configure with conda-forge's MinGW-w64 GCC / gfortran (UCRT, matching conda's Python).
:: cmake/MinGWImportLibs.cmake creates import libraries from %LIBRARY_BIN%\lib{blas,lapack}.dll.
cmake -S . -B build -G "MinGW Makefiles" ^
  -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc ^
  -DCMAKE_Fortran_COMPILER=x86_64-w64-mingw32-gfortran ^
  -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++ ^
  -DOTI_BLA_VENDOR=Generic ^
  -DCMAKE_PREFIX_PATH="%LIBRARY_PREFIX%" ^
  -DPython3_EXECUTABLE="%PYTHON%" ^
  -DPython_EXECUTABLE="%PYTHON%"
if errorlevel 1 exit /b 1

cmake --build build -j %CPU_COUNT%
if errorlevel 1 exit /b 1

:: Native (C / Fortran / C++) test suite (prepend build\pyoti so tests find liboti.dll).
set "PATH=%CD%\build\pyoti;%PATH%"
ctest --test-dir build --output-on-failure --timeout 300 -j %CPU_COUNT%
if errorlevel 1 exit /b 1

:: Install the built Python package into the host site-packages directory.
cmake -E copy_directory build/pyoti "%SP_DIR%/pyoti"
if errorlevel 1 exit /b 1
