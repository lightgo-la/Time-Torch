@echo off
rem Builds and runs the engine-independent logic tests with MSVC (no Unreal Engine needed).
setlocal
set "HERE=%~dp0"
set "OUT=%HERE%..\..\Intermediate\OfflineTests"
if not exist "%OUT%" mkdir "%OUT%"

where cl >nul 2>nul
if not errorlevel 1 goto build

rem "(x86)" contains a parenthesis, so keep it out of any ( ... ) block.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`call "%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto novs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
goto build

:novs
echo MSVC not found. Install Visual Studio Build Tools with the C++ workload.
exit /b 2

:build
cl /nologo /std:c++17 /utf-8 /EHsc /W4 /WX /O2 /Fe"%OUT%\logic_tests.exe" /Fo"%OUT%\\" "%HERE%logic_tests.cpp"
if errorlevel 1 exit /b 1
"%OUT%\logic_tests.exe" %*
exit /b %errorlevel%
