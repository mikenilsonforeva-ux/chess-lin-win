@echo off
REM ============================================================================
REM  build_windows.bat - build ChessQt on Windows 10 x64 (MSVC 2022 + Qt 6).
REM
REM  Requirements:
REM    * Visual Studio 2022 ("Desktop development with C++" workload)
REM    * CMake 3.21+ in PATH
REM    * Qt 6.4+ (msvc2019_64 / msvc2022_64) and the QT_ROOT variable, e.g.:
REM         set QT_ROOT=C:\Qt\6.7.2\msvc2019_64
REM
REM  Usage:  build\build_windows.bat [Release^|Debug] [deploy]
REM ============================================================================
setlocal EnableExtensions

set CONFIG=%~1
if "%CONFIG%"=="" set CONFIG=Release
set DEPLOY=%~2

if /I "%CONFIG%"=="Release" (
    set PRESET_SUFFIX=release
    set DEPLOY_FLAG=--release
) else if /I "%CONFIG%"=="Debug" (
    set PRESET_SUFFIX=debug
    set DEPLOY_FLAG=--debug
) else (
    echo [ERROR] Unknown configuration "%CONFIG%". Use Release or Debug.
    exit /b 2
)

if "%QT_ROOT%"=="" (
    echo [ERROR] QT_ROOT is not set. Example: set QT_ROOT=C:\Qt\6.7.2\msvc2019_64
    exit /b 1
)
if not exist "%QT_ROOT%\bin\qmake.exe" (
    echo [ERROR] Qt not found in "%QT_ROOT%\bin". Check QT_ROOT.
    exit /b 1
)

REM The script lives in <project>\build\ - go to the project root.
pushd "%~dp0.."

REM Qt DLLs must be reachable by the test executable run through CTest.
set PATH=%QT_ROOT%\bin;%PATH%
set OUT=build\windows-msvc\%CONFIG%

echo === Configure ===
cmake --preset windows-msvc || goto :fail

echo === Build (%CONFIG%) ===
cmake --build --preset windows-%PRESET_SUFFIX% || goto :fail

echo === Tests ===
ctest --test-dir build\windows-msvc -C %CONFIG% --output-on-failure || goto :fail

if /I "%DEPLOY%"=="deploy" (
    echo === windeployqt ===
    "%QT_ROOT%\bin\windeployqt.exe" %DEPLOY_FLAG% --no-translations "%OUT%\chess_app.exe" || goto :fail
    echo === Portable zip ===
    powershell -NoProfile -Command "Compress-Archive -Force -Path '%OUT%\*' -DestinationPath 'build\ChessQt-windows-x64.zip'" || goto :fail
    echo Done: %OUT%\chess_app.exe and build\ChessQt-windows-x64.zip
) else (
    echo Done: %OUT%\chess_app.exe  ^(run "build\build_windows.bat %CONFIG% deploy" to bundle Qt DLLs^)
)

popd
exit /b 0

:fail
echo [ERROR] Build failed with code %ERRORLEVEL%.
popd
exit /b 1
