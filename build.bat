@echo off
rem Builds build\ww.exe with clang-cl and lld-link from the newest Visual Studio install, as every
rem build of ww is checked (Microsoft's own compiler, cl.exe, has not been since 2026-11-10, and no
rem longer builds it). What has to be installed: docs/building.html.
setlocal

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo Visual Studio 2022 or 2026 is required, with "Desktop development with C++" and "C++ Clang tools for Windows" ^(vswhere.exe not found^).
  exit /b 1
)

for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath`) do set "VSROOT=%%i"
if not defined VSROOT (
  echo No Visual Studio install has both "Desktop development with C++" and "C++ Clang tools for Windows": add them in the Visual Studio Installer.
  exit /b 1
)
set "LLVM=%VSROOT%\VC\Tools\Llvm\x64\bin"
if not exist "%LLVM%\clang-cl.exe" (
  echo clang-cl.exe is not in "%LLVM%": add "C++ Clang tools for Windows" in the Visual Studio Installer.
  exit /b 1
)

rem vcvars looks for vswhere on PATH. The newest MSVC toolset installed is named: vcvars
rem otherwise takes the one Visual Studio names as v143's default, which can be an older one
rem (14.38 here, beside 14.44, which alone has the ARM64 libraries).
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
for /f %%v in ('dir /b /ad /o-n "%VSROOT%\VC\Tools\MSVC"') do if not defined VCVER set "VCVER=%%v"
call "%VSROOT%\VC\Auxiliary\Build\vcvarsall.bat" x64 -vcvars_ver=%VCVER% >nul || exit /b 1

rem A build folder configured for another compiler (cl.exe, by this file before 2026-12-12) is
rem not changed over by CMake: it says so here, rather than failing further on.
set "B=%~dp0build"
if exist "%B%\CMakeCache.txt" (
  findstr /i /c:"clang-cl.exe" "%B%\CMakeCache.txt" >nul || (
    echo "%B%" was configured for another compiler: delete that folder and run build.bat again.
    exit /b 1
  )
)
if not exist "%B%\CMakeCache.txt" (
  cmake -S "%~dp0." -B "%B%" -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_CXX_COMPILER=%LLVM%\clang-cl.exe" "-DCMAKE_LINKER=%LLVM%\lld-link.exe" "-DCMAKE_AR=%LLVM%\llvm-lib.exe" "-DCMAKE_MT=%LLVM%\llvm-mt.exe" || exit /b 1
)
cmake --build "%B%" || exit /b 1
echo Built "%B%\ww.exe" and "%B%\ff.exe".
