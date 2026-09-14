@echo off
rem ==========================================================================
rem  build.bat - compila o smtoase usando o compilador do Visual Studio (cl.exe)
rem
rem  Uso:  build.bat            (compila x64, release)
rem        build.bat x64        (compila x86/Win32)
rem        build.bat debug      (compila x64 com simbolos de debug)
rem ==========================================================================
setlocal

set ARCH=x86
set CFG=release
for %%A in (%*) do (
    if /I "%%A"=="x86"   set ARCH=x86
    if /I "%%A"=="win32" set ARCH=x86
    if /I "%%A"=="x64"   set ARCH=x64
    if /I "%%A"=="debug" set CFG=debug
)

rem --- localiza o Visual Studio via vswhere ---
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -property installationPath`) do set "VSPATH=%%i"
if "%VSPATH%"=="" (
    echo Nao encontrei o Visual Studio. Abra um "Developer Command Prompt" e rode cl manualmente.
    exit /b 1
)

call "%VSPATH%\VC\Auxiliary\Build\vcvarsall.bat" %ARCH% >nul
if errorlevel 1 (
    echo Falha ao configurar o ambiente do compilador.
    exit /b 1
)

set CLFLAGS=/nologo /EHsc /std:c++17 /W4 /Fe:smtoase.exe
if /I "%CFG%"=="debug" (
    set CLFLAGS=%CLFLAGS% /Zi /Od /MTd
) else (
    set CLFLAGS=%CLFLAGS% /O2 /MT
)

echo Compilando smtoase (%ARCH%, %CFG%)...
cl %CLFLAGS% smtoase.cpp
if errorlevel 1 (
    echo.
    echo *** ERRO na compilacao ***
    exit /b 1
)

del /q smtoase.obj 2>nul
echo.
echo OK -^> smtoase.exe
endlocal
