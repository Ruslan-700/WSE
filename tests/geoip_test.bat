@echo off
setlocal
cd /d "%~dp0.."

where cl >nul 2>nul
if not errorlevel 1 goto have_cl

set "VSINSTALL="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
  for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSINSTALL=%%i"
)
if defined VSINSTALL goto init_vs

for %%p in (
  "%ProgramFiles%\Microsoft Visual Studio\2022\Community"
  "%ProgramFiles%\Microsoft Visual Studio\2022\Professional"
  "%ProgramFiles%\Microsoft Visual Studio\2022\Enterprise"
  "%ProgramFiles%\Microsoft Visual Studio\2022\BuildTools"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Community"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Professional"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\Enterprise"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2019\BuildTools"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2017\Community"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2017\Professional"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2017\Enterprise"
  "%ProgramFiles(x86)%\Microsoft Visual Studio\2017\BuildTools"
) do if not defined VSINSTALL if exist "%%~p\VC\Auxiliary\Build\vcvarsall.bat" set "VSINSTALL=%%~p"

if defined VSINSTALL goto init_vs
echo Could not find cl.exe or a Visual Studio installation with C++ build tools.
echo Install Visual Studio with the C++ build tools or run this from a developer prompt.
pause
exit /b 1

:init_vs
call "%VSINSTALL%\VC\Auxiliary\Build\vcvarsall.bat" x86 >nul
if errorlevel 1 (
  echo Failed to initialize the Visual Studio x86 build environment.
  pause
  exit /b 1
)

:have_cl
cl /nologo /EHsc /O2 /IWSELib /Fe:tests\geoip_test.exe tests\geoip_test.cpp WSELib\WSEGeoIP.cpp
if errorlevel 1 (
  echo Build failed.
  pause
  exit /b 1
)

tests\geoip_test.exe %*
set RESULT=%ERRORLEVEL%
del tests\geoip_test.exe geoip_test.obj WSEGeoIP.obj 2>nul
pause
exit /b %RESULT%