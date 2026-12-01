@echo off
rem Builds FunctionDesigner2 with the Visual Studio 2022 toolchain (MSVC + bundled CMake/Ninja),
rem then installs the VST3 into the system VST3 folder so DAWs (e.g. Ableton) pick it up.
rem
rem   build.bat                     Release build of tests, VST3 and Standalone, then install the VST3
rem   build.bat Debug               Debug build
rem   build.bat Release core        Only the core library and its tests (fast, nothing installed)
rem   build.bat Release all test    Build everything, run the core tests, install the VST3
rem   ... nocopy                    Add "nocopy" anywhere to skip installing the VST3
rem
rem Installing writes to C:\Program Files\Common Files\VST3, which needs administrator rights:
rem from a normal prompt Windows asks for permission (UAC); from an administrator prompt it just copies.
rem Close your DAW first, or Windows won't let the plugin file be replaced.
rem Set FD2_VST3_DIR to install somewhere else instead.

setlocal
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "SCOPE=%~2"
if "%SCOPE%"=="" set "SCOPE=all"

set "INSTALL=1"
for %%a in (%*) do if /i "%%~a"=="nocopy" set "INSTALL=0"

set "PLUGIN=ON"
set "BUILD_DIR=%~dp0build\%CONFIG%"
if /i "%SCOPE%"=="core" (
    set "PLUGIN=OFF"
    set "INSTALL=0"
    set "BUILD_DIR=%~dp0build\core-%CONFIG%"
)

rem A running Standalone app locks its .exe, which makes the build fail before the VST3 is installed.
if /i "%PLUGIN%"=="ON" (
    tasklist /FI "IMAGENAME eq FunctionDesigner2.exe" 2>nul | find /i "FunctionDesigner2.exe" >nul && (
        echo The FunctionDesigner2 Standalone app is open. Close it and run build.bat again.
        exit /b 1
    )
)

set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"
for /f "usebackq tokens=*" %%i in (`vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if "%VSPATH%"=="" (
    echo Visual Studio 2022 C++ build tools not found.
    exit /b 1
)

call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

cmake -S "%~dp0." -B "%BUILD_DIR%" -G Ninja -DCMAKE_BUILD_TYPE=%CONFIG% -DFD2_BUILD_PLUGIN=%PLUGIN% || exit /b 1
cmake --build "%BUILD_DIR%" --parallel || exit /b 1

if /i "%~3"=="test" (
    "%BUILD_DIR%\fd2_tests.exe" || exit /b 1
)
if /i "%SCOPE%"=="core" (
    "%BUILD_DIR%\fd2_tests.exe" || exit /b 1
)

if /i "%PLUGIN%"=="ON" (
    echo.
    echo VST3:       %BUILD_DIR%\FunctionDesigner2_artefacts\%CONFIG%\VST3\FunctionDesigner2.vst3
    echo Standalone: %BUILD_DIR%\FunctionDesigner2_artefacts\%CONFIG%\Standalone\FunctionDesigner2.exe
)

if "%INSTALL%"=="1" call :install_vst3
exit /b 0

rem ---------------------------------------------------------------------------
:install_vst3
set "VST3_SRC=%BUILD_DIR%\FunctionDesigner2_artefacts\%CONFIG%\VST3\FunctionDesigner2.vst3"
set "VST3_DIR=%CommonProgramW6432%\VST3"
if "%CommonProgramW6432%"=="" set "VST3_DIR=%CommonProgramFiles%\VST3"
if defined FD2_VST3_DIR set "VST3_DIR=%FD2_VST3_DIR%"
set "VST3_DEST=%VST3_DIR%\FunctionDesigner2.vst3"

echo.
echo Installing the VST3 to %VST3_DEST%

rem Can we write there ourselves (administrator prompt, or a custom FD2_VST3_DIR)?
set "WRITABLE=0"
if exist "%VST3_DIR%\" (
    (echo.> "%VST3_DIR%\fd2_write_test.tmp") 2>nul && set "WRITABLE=1"
    del "%VST3_DIR%\fd2_write_test.tmp" 2>nul
) else (
    mkdir "%VST3_DIR%" 2>nul && set "WRITABLE=1"
)

if "%WRITABLE%"=="1" goto :copy_direct

echo   That folder needs administrator rights, so Windows will ask for permission...
powershell -NoProfile -ExecutionPolicy Bypass -Command "try { $a = '\"' + $env:VST3_SRC + '\" \"' + $env:VST3_DEST + '\" /MIR /R:1 /W:1 /NJH /NJS /NFL /NDL /NP'; $p = Start-Process robocopy -ArgumentList $a -Verb RunAs -Wait -PassThru -WindowStyle Hidden; exit $p.ExitCode } catch { exit 99 }"
set "RC=%ERRORLEVEL%"
if "%RC%"=="99" (
    echo   Permission was refused, so the VST3 was not installed.
    goto :install_failed
)
goto :check_result

:copy_direct
robocopy "%VST3_SRC%" "%VST3_DEST%" /MIR /R:1 /W:1 /NJH /NJS /NFL /NDL /NP >nul 2>&1
set "RC=%ERRORLEVEL%"

:check_result
if %RC% LSS 8 (
    echo   Installed. In Ableton, rescan plug-ins the first time ^(Preferences ^> Plug-Ins ^> Rescan^).
    exit /b 0
)
echo   The copy failed. If your DAW is open with FunctionDesigner2 loaded, close it and run build.bat again.

:install_failed
echo   The built plugin is still at %VST3_SRC%
exit /b 0
