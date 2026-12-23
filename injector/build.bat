@echo off
setlocal

set "ROOT=%~dp0"
set "ROOT=%ROOT:~0,-1%"
set "BUILD_DIR=%ROOT%\build"
set "CMAKE_EXE="

for /f "delims=" %%I in ('where cmake 2^>nul') do if not defined CMAKE_EXE set "CMAKE_EXE=%%I"
if not defined CMAKE_EXE if exist "C:\All\Apps\cmake-4.5.0-rc2-windows-x86_64\bin\cmake.exe" set "CMAKE_EXE=C:\All\Apps\cmake-4.5.0-rc2-windows-x86_64\bin\cmake.exe"
if not defined CMAKE_EXE (
    echo [sinewave] cmake.exe not found in PATH or the known location.
    exit /b 1
)

if "%GENERATOR%"=="" set "GENERATOR=Visual Studio 18 2026"

"%CMAKE_EXE%" -S "%ROOT%" -B "%BUILD_DIR%" -G "%GENERATOR%" -A x64
if errorlevel 1 exit /b 1

"%CMAKE_EXE%" --build "%BUILD_DIR%" --config Release --parallel
if errorlevel 1 exit /b 1

echo [sinewave] built: %BUILD_DIR%\bin\sinewave_injector.exe
