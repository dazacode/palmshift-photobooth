@echo off
rem Builds the Palmshift Photo Booth with MSVC + the ScriptHook VI SDK (set SHVI_SDK to the unpacked shvi-sdk-0.4.0).
setlocal
if not defined SHVI_SDK (echo set SHVI_SDK to the unpacked shvi-sdk-0.4.0 & exit /b 2)
if defined VSCMD_VER goto build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
for /f "usebackq delims=" %%i in (`call "%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 3
:build
cmake -S "%~dp0." -B "%~dp0build" -G "NMake Makefiles" -DCMAKE_BUILD_TYPE=Release -DSHVI_SDK="%SHVI_SDK%" >nul || exit /b 3
cmake --build "%~dp0build" || exit /b 3
