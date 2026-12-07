@echo off
setlocal
pushd "%~dp0" || exit /b 1
where cl.exe >nul 2>nul || goto :needtools
where rc.exe >nul 2>nul || goto :needtools
if not exist "bin" mkdir "bin" || goto :failure
rc /nologo /fo "bin\layoutfix.res" layoutfix.rc || goto :failure
cl /nologo /std:c11 /utf-8 /O2 /MT /W4 /D_WIN32_WINNT=0x0A00 /Fobin\ /Fe"bin\LayoutFix.exe" window.c observer.c conversion.c startup.c ui.c bin\layoutfix.res /link /SUBSYSTEM:WINDOWS /MACHINE:X64 /MANIFEST:NO user32.lib gdi32.lib shell32.lib ole32.lib oleaut32.lib oleacc.lib comctl32.lib advapi32.lib || goto :failure
echo Built bin\LayoutFix.exe
popd
exit /b 0
:needtools
echo Open the x64 Native Tools Command Prompt for Visual Studio with the C++ desktop tools and Windows SDK installed.
:failure
popd
exit /b 1
