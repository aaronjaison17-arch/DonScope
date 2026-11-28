@echo off
setlocal enabledelayedexpansion

rem ==========================================================================
rem  DonScope packaging: builds a release, then produces
rem    dist\DonScope-<ver>-portable.zip   (portable, no install)
rem    dist\DonScope-<ver>-setup.exe      (installer, if Inno Setup is present)
rem  Optional code signing: set DON_SIGN_PFX (+ DON_SIGN_PASS, and optionally
rem  DON_SIGN_TIMESTAMP) before running to sign the exe and installer.
rem ==========================================================================

cd /d "%~dp0"

set "VER=1.0.0"
if not "%~1"=="" set "VER=%~1"

set "DIST=%CD%\dist"
set "STAGE=%DIST%\DonScope"

echo [INFO] Building release...
call "%~dp0build.bat"
if errorlevel 1 (
    echo [ERROR] Build failed.
    exit /b 1
)

echo [INFO] Staging "%STAGE%"...
if exist "%DIST%" rmdir /s /q "%DIST%"
mkdir "%STAGE%" >nul 2>&1

copy /y "bin\DonScope.exe"   "%STAGE%\" >nul
copy /y "src\settings_bg.png" "%STAGE%\" >nul
copy /y "LICENSE.txt"         "%STAGE%\" >nul
copy /y "README.md"           "%STAGE%\" >nul

echo [INFO] Creating portable ZIP...
powershell -NoProfile -ExecutionPolicy Bypass -Command ^
    "Compress-Archive -Path '%STAGE%\*' -DestinationPath '%DIST%\DonScope-%VER%-portable.zip' -Force"
if errorlevel 1 (
    echo [ERROR] ZIP creation failed.
    exit /b 1
)

echo [INFO] Building installer...
set "ISCC="
if exist "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe"
if not defined ISCC if exist "%ProgramFiles%\Inno Setup 6\ISCC.exe" set "ISCC=%ProgramFiles%\Inno Setup 6\ISCC.exe"
if defined ISCC (
    "%ISCC%" /DMyAppVer=%VER% /DStageDir="%STAGE%" "installer\DonScope.iss"
    if errorlevel 1 (
        echo [ERROR] Installer build failed.
        exit /b 1
    )
) else (
    echo [WARN] Inno Setup 6 not found. Skipping installer.
    echo        Install it ^(free^) from https://jrsoftware.org/isdl.php and re-run.
)

rem ---- Optional Authenticode signing -------------------------------------
if defined DON_SIGN_PFX (
    echo [INFO] Signing binaries...
    set "TS="
    if defined DON_SIGN_TIMESTAMP set "TS=/tr !DON_SIGN_TIMESTAMP! /td sha256"
    signtool sign /f "%DON_SIGN_PFX%" /p "%DON_SIGN_PASS%" /fd sha256 !TS! "%STAGE%\DonScope.exe"
    if errorlevel 1 ( echo [ERROR] signtool failed. & exit /b 1 )
    if exist "%DIST%\DonScope-%VER%-setup.exe" (
        signtool sign /f "%DON_SIGN_PFX%" /p "%DON_SIGN_PASS%" /fd sha256 !TS! "%DIST%\DonScope-%VER%-setup.exe"
        if errorlevel 1 ( echo [ERROR] signtool failed. & exit /b 1 )
    )
) else (
    echo [INFO] Not signed. Set DON_SIGN_PFX ^(and DON_SIGN_PASS^) to enable Authenticode signing.
)

echo.
echo [OK] Distribution ready in "%DIST%":
dir /b "%DIST%"
endlocal