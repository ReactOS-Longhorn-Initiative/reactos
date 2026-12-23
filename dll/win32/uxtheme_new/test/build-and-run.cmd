@echo off
setlocal
rem Usage: build-and-run.cmd [build directory] [Aero or Horizon msstyles file]

set "SELFDIR=%~dp0"
set "SRCDIR=%SELFDIR%.."
set "BUILDDIR=%~f1"
if not defined BUILDDIR set "BUILDDIR=%SELFDIR%..\..\..\..\output-MinGW-i386"
set "DLL=%BUILDDIR%\dll\win32\uxtheme_new\uxtheme.dll"
set "STYLE=%~f2"
if not defined STYLE set "STYLE=%BUILDDIR%\media\themes\Aero\aero.msstyles"
if not exist "%DLL%" (
    echo Build uxtheme in "%BUILDDIR%" first.
    exit /b 1
)
if not exist "%STYLE%" (
    echo Supply the path to the test style as the second argument.
    exit /b 1
)

set "OUT=%BUILDDIR%\uxtheme-tests"
if not exist "%OUT%\obj" mkdir "%OUT%\obj" || exit /b 1
for %%F in ("%STYLE%") do set "THEMEDIR=%OUT%\themes\%%~nF"
if not exist "%THEMEDIR%" mkdir "%THEMEDIR%" || exit /b 1
for %%F in ("%STYLE%") do set "TESTSTYLE=%THEMEDIR%\%%~nxF"
if /i not "%STYLE%"=="%TESTSTYLE%" copy /y "%STYLE%" "%TESTSTYLE%" >nul || exit /b 1

for /f "tokens=2 delims==" %%C in ('findstr /b "CMAKE_CXX_COMPILER:FILEPATH=" "%BUILDDIR%\CMakeCache.txt"') do set "CXX=%%C"
for %%C in ("%CXX%") do if /i "%%~nxC"=="cl.exe" goto msvc
if not defined CXX set "CXX=g++"
set "FLAGS=-std=c++17 -static -municode -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x601 -DWINVER=0x601 -DSTRSAFE_NO_DEPRECATE"
"%CXX%" %FLAGS% -o "%OUT%\AnchorTest.exe" "%SELFDIR%AnchorTest.cpp" ^
    "%SRCDIR%\src\UxThemeP.cpp" "%SRCDIR%\src\model\ThemeFile.cpp" ^
    "%SRCDIR%\src\load\PeModule.cpp" "%SRCDIR%\src\load\Primitives.cpp" ^
    "%SRCDIR%\src\load\VSUnpack.cpp" "%SRCDIR%\src\load\ThemeLoader.cpp" ^
    -luser32 -lgdi32 || exit /b 1
for %%T in (AbiTest RenderTest) do (
    "%CXX%" %FLAGS% -o "%OUT%\%%T.exe" "%SELFDIR%%%T.cpp" -luser32 -lgdi32 || exit /b 1
)
goto run

:msvc
echo === building AnchorTest ===
cl /nologo /EHs-c- /GR- /W3 /D_CRT_SECURE_NO_WARNINGS /Zi ^
   /Fo"%OUT%\obj\\" /Fd"%OUT%\obj\anchor.pdb" /Fe"%OUT%\anchortest.exe" ^
   "%SELFDIR%AnchorTest.cpp" ^
   "%SRCDIR%\src\UxThemeP.cpp" "%SRCDIR%\src\model\ThemeFile.cpp" ^
   "%SRCDIR%\src\load\PeModule.cpp" "%SRCDIR%\src\load\Primitives.cpp" ^
   "%SRCDIR%\src\load\VSUnpack.cpp" "%SRCDIR%\src\load\ThemeLoader.cpp" ^
   /link user32.lib gdi32.lib kernel32.lib || exit /b 1

echo === building RenderTest ===
cl /nologo /EHsc /GR- /W3 /D_CRT_SECURE_NO_WARNINGS /Zi ^
   /Fo"%OUT%\obj\\" /Fd"%OUT%\obj\render.pdb" /Fe"%OUT%\rendertest.exe" ^
   "%SELFDIR%RenderTest.cpp" /link user32.lib gdi32.lib || exit /b 1

echo === building AbiTest ===
cl /nologo /EHs-c- /GR- /W3 /D_CRT_SECURE_NO_WARNINGS /Zi ^
   /Fo"%OUT%\obj\\" /Fd"%OUT%\obj\abi.pdb" /Fe"%OUT%\abitest.exe" ^
   "%SELFDIR%AbiTest.cpp" /link user32.lib || exit /b 1

:run
set "RC=0"
"%OUT%\AnchorTest.exe" "%TESTSTYLE%" "%BUILDDIR%" || set "RC=1"
"%OUT%\AbiTest.exe" "%DLL%" "%TESTSTYLE%" || set "RC=1"
"%OUT%\RenderTest.exe" "%DLL%" "%TESTSTYLE%" || set "RC=1"
exit /b %RC%
