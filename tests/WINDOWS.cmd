@echo off
setlocal
pushd "%~dp0.." || exit /b 1
if not exist "src\bin\LayoutFix.exe" exit /b 2
cl /nologo /std:c11 /utf-8 /W4 /MT /Fe"src\bin\windows_smoke.exe" /Fo"src\bin\windows_smoke.obj" tests\windows_smoke.c user32.lib || exit /b 1
src\bin\windows_smoke.exe "%CD%\src\bin\LayoutFix.exe"
set "RESULT=%errorlevel%"
popd
exit /b %RESULT%
