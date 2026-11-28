@echo off
setlocal

set "CFG=release"
if /I "%1"=="debug" set "CFG=debug"

set "VSVARS="

if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
    for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find VC\Auxiliary\Build\vcvars64.bat') do (
        if not defined VSVARS set "VSVARS=%%i"
    )
)

if not defined VSVARS set "VSVARS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

if not defined VSVARS (
    echo [ERROR] Could not locate Visual Studio Build Tools vcvars64.bat.
    echo         Install the "Desktop development with C++" workload, or edit build.bat.
    exit /b 1
)

call "%VSVARS%" >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Failed to initialize MSVC environment.
    exit /b 1
)

pushd "%~dp0"
mkdir "bin" >nul 2>&1
mkdir "bin\obj" >nul 2>&1

if /I "%CFG%"=="debug" (
    set "COPTS=/std:c++20 /Zi /Od /Ob0 /Oi /RTC1 /EHsc /MTd /DUNICODE /D_UNICODE /DDEBUG /DNOMINMAX /W4 /permissive-"
    set "LINKOPTS=/DEBUG /OPT:REF /OPT:ICF"
) else (
    set "COPTS=/std:c++20 /O2 /Ob2 /Oi /Ot /EHsc /MT /DUNICODE /D_UNICODE /DNDEBUG /DNOMINMAX /W4 /permissive-"
    set "LINKOPTS=/OPT:REF /OPT:ICF"
)

echo [INFO] Using vcvars: %VSVARS%
echo [INFO] Configuration: %CFG%
echo [INFO] Compiling sources...
rc /nologo /fo "bin\obj\DonScope.res" "src\DonScope.rc"
if errorlevel 1 (
    echo [ERROR] Resource compilation failed.
    popd
    exit /b 1
)

cl /nologo /c %COPTS% /Fo"bin\obj\\" /Fd"bin\obj\vc.pdb" /I"src" ^
    "src\main.cpp" "src\app.cpp" "src\config.cpp" "src\json.cpp" ^
    "src\image.cpp" "src\raster.cpp" "src\overlay.cpp" "src\tray.cpp" ^
    "src\hotkeys.cpp" "src\widgets.cpp" "src\settings.cpp" "src\license.cpp"
if errorlevel 1 (
    echo [ERROR] Compilation failed.
    popd
    exit /b 1
)

echo [INFO] Linking DonScope.exe...
link /nologo /SUBSYSTEM:WINDOWS %LINKOPTS% /OUT:"bin\DonScope.exe" ^
    bin\obj\main.obj bin\obj\app.obj bin\obj\config.obj bin\obj\json.obj ^
    bin\obj\image.obj bin\obj\raster.obj bin\obj\overlay.obj bin\obj\tray.obj ^
    bin\obj\hotkeys.obj bin\obj\widgets.obj bin\obj\settings.obj bin\obj\license.obj ^
    bin\obj\DonScope.res ^
    user32.lib gdi32.lib msimg32.lib comctl32.lib ole32.lib oleaut32.lib ^
    advapi32.lib shell32.lib shlwapi.lib winmm.lib windowscodecs.lib comdlg32.lib dwmapi.lib bcrypt.lib
if errorlevel 1 (
    echo [ERROR] Linking failed.
    popd
    exit /b 1
)

echo.
echo [OK] Built "%CD%\bin\DonScope.exe" (%CFG%)
popd
endlocal
