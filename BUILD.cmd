@echo off
setlocal
where cl.exe >nul 2>nul
if not errorlevel 1 goto :build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto :missing
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "LAYOUTFIX_VS=%%i"
if not defined LAYOUTFIX_VS goto :missing
call "%LAYOUTFIX_VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
:build
call "%~dp0src\BUILD.cmd"
if errorlevel 1 exit /b 1
copy /y "%~dp0src\bin\LayoutFix.exe" "%~dp0LayoutFix.exe" >nul
if errorlevel 1 exit /b 1
if /I "%~1"=="test" call "%~dp0tests\WINDOWS.cmd"
exit /b %errorlevel%
:missing
echo Install Visual Studio Build Tools with Desktop development with C++ and Windows SDK.
exit /b 1
