@echo off
setlocal

set "VSVARS="
if exist "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" (
    for /f "tokens=*" %%i in ('"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -find VC\Auxiliary\Build\vcvars64.bat') do (
        if not defined VSVARS set "VSVARS=%%i"
    )
)
if not defined VSVARS set "VSVARS=C:\Program Files (x86)\Microsoft Visual Studio\18\BuildTools\VC\Auxiliary\Build\vcvars64.bat"

if not defined VSVARS (
    echo [ERROR] Could not locate Visual Studio Build Tools vcvars64.bat.
    exit /b 1
)

call "%VSVARS%" >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Failed to initialize MSVC environment.
    exit /b 1
)

pushd "%~dp0"
if not exist "obj" mkdir "obj"

echo [INFO] Building keygen (seller tool)...
cl /nologo /std:c++20 /O2 /EHsc /MT /DUNICODE /D_UNICODE /W4 /permissive- ^
    /Fo"obj\\" /Fd"obj\\vc.pdb" ^
    "keygen.cpp" /Fe:"keygen.exe" ^
    /link bcrypt.lib
if errorlevel 1 (
    echo [ERROR] keygen build failed.
    popd
    exit /b 1
)

echo [OK] Built "%CD%\keygen.exe"
popd
endlocal