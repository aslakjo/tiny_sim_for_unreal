@echo off
setlocal enabledelayedexpansion

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..") do set "PROJECT_DIR=%%~fI"
set "UPROJECT_PATH=%PROJECT_DIR%\TinySimCesiumViewer.uproject"
set "TARGET=TinySimCesiumViewerEditor"
set "PLATFORM=Win64"
set "CONFIGURATION=Development"

set "CLEAN=0"
set "BUILD_BAT_PATH="

:parse_args
if "%~1"=="" goto end_parse_args
if /I "%~1"=="--clean" (
    set "CLEAN=1"
    shift
    goto parse_args
)
if /I "%~1"=="--engine" (
    if "%~2"=="" (
        echo Missing value for --engine
        exit /b 1
    )
    set "BUILD_BAT_PATH=%~2"
    shift
    shift
    goto parse_args
)
if /I "%~1"=="-h" goto show_help
if /I "%~1"=="--help" goto show_help

echo Unknown argument: %~1
echo Usage: tools\rebuild_windows.bat [--clean] [--engine "C:\Path\To\Build.bat"]
exit /b 1

:show_help
echo Usage: tools\rebuild_windows.bat [--clean] [--engine "C:\Path\To\Build.bat"]
exit /b 0

:end_parse_args
if not exist "%UPROJECT_PATH%" (
    echo Could not find project file: %UPROJECT_PATH%
    exit /b 1
)

if "%BUILD_BAT_PATH%"=="" (
    for %%V in (5.7 5.6 5.5 5.4 5.3 5.2 5.1 5.0) do (
        if exist "C:\Program Files\Epic Games\UE_%%V\Engine\Build\BatchFiles\Build.bat" (
            set "BUILD_BAT_PATH=C:\Program Files\Epic Games\UE_%%V\Engine\Build\BatchFiles\Build.bat"
            goto found_build_bat
        )
    )
)

:found_build_bat
if "%BUILD_BAT_PATH%"=="" (
    echo Could not auto-find Unreal Build.bat under C:\Program Files\Epic Games\UE_*\...
    echo Use --engine "C:\Path\To\Engine\Build\BatchFiles\Build.bat"
    exit /b 1
)

if not exist "%BUILD_BAT_PATH%" (
    echo Build script is missing: %BUILD_BAT_PATH%
    exit /b 1
)

if "%CLEAN%"=="1" (
    echo Cleaning Binaries and Intermediate...
    if exist "%PROJECT_DIR%\Binaries" rmdir /s /q "%PROJECT_DIR%\Binaries"
    if exist "%PROJECT_DIR%\Intermediate" rmdir /s /q "%PROJECT_DIR%\Intermediate"
)

echo Using Unreal build script: %BUILD_BAT_PATH%
call "%BUILD_BAT_PATH%" "%TARGET%" "%PLATFORM%" "%CONFIGURATION%" "%UPROJECT_PATH%" -WaitMutex -FromMsBuild
exit /b %errorlevel%
