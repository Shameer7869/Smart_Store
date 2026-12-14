
@echo off
setlocal

REM ================================================
REM SmartStore - GCC Build System
REM ================================================

set "PATH=C:\msys64\ucrt64\bin;%PATH%"

echo.
echo ================================================
echo       Building SmartStore...
echo ================================================
echo.

REM Check GCC
where g++ >nul 2>&1
if errorlevel 1 (
    echo ERROR: GCC compiler not found.
    echo Check your MSYS2 UCRT64 installation.
    echo.
    pause
    exit /b 1
)

REM Remove previous executable to prevent stale builds
if exist SmartStore.exe del /q SmartStore.exe

REM Compile and link
g++ -std=c++17 -O2 -Wall -Wextra ^
    -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN ^
    main.cpp theme.cpp storage.cpp services.cpp ui.cpp ^
    -o SmartStore.exe ^
    -mwindows -municode ^
    -luser32 -lgdi32 -lcomctl32 -ldwmapi -luxtheme

if errorlevel 1 (
    echo.
    echo ================================================
    echo       BUILD FAILED
    echo ================================================
    echo.
    pause
    exit /b 1
)

REM Verify executable
if not exist SmartStore.exe (
    echo ERROR: Executable was not generated.
    pause
    exit /b 1
)

echo.
echo ================================================
echo       BUILD SUCCESSFUL
echo       SmartStore.exe generated.
echo ================================================
echo.

REM Clean intermediate object files if any
if exist *.o del /q *.o

REM Launch application
echo Starting SmartStore...
start "" "%~dp0SmartStore.exe"

