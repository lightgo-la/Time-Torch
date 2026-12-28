@echo off
rem Writes site\play\data.mjs, maps.mjs, Tests\Web\golden.json and city.json again after a change of the C++ rules.
rem run_dump.bat maps: only maps.mjs, which takes a moment.
setlocal
set "HERE=%~dp0"
set "OUT=%HERE%..\..\Intermediate\OfflineTests"
if not exist "%OUT%" mkdir "%OUT%"
where cl >nul 2>nul
if not errorlevel 1 goto build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`call "%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto novs
call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
goto build
:novs
echo MSVC not found. Install Visual Studio Build Tools with the C++ workload.
exit /b 2
:build
cl /nologo /std:c++17 /utf-8 /EHsc /W4 /WX /O2 /Fe"%OUT%\dump.exe" /Fo"%OUT%\\" "%HERE%dump.cpp"
if errorlevel 1 exit /b 1
if "%1"=="maps" ("%OUT%\dump.exe" maps "%HERE%..\..\site\play\maps.mjs" & exit /b)
"%OUT%\dump.exe" "%HERE%..\..\site\play\data.mjs" "%HERE%golden.json" "%HERE%city.json" "%HERE%royale.json" "%HERE%..\..\site\play\maps.mjs"
exit /b %errorlevel%
