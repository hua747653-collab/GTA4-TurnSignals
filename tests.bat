@echo off
setlocal
set ROOT=%~dp0

rem Point MINGW_BIN at your MinGW-w64 i686 bin folder, or make sure g++ is on PATH.
set CXX=g++
set GCC=gcc
if defined MINGW_BIN (
  set CXX=%MINGW_BIN%\g++.exe
  set GCC=%MINGW_BIN%\gcc.exe
)

if defined MINGW_BIN if not exist "%CXX%" (
  echo error: "%CXX%" not found. Check MINGW_BIN.
  exit /b 1
)
if not defined MINGW_BIN (
  where g++ >nul 2>nul
  if errorlevel 1 (
    echo error: g++ not found. Set MINGW_BIN to your MinGW-w64 i686 bin folder, or add it to PATH.
    exit /b 1
  )
)

if not exist "%ROOT%build" mkdir "%ROOT%build"
if not exist "%ROOT%build\mh" mkdir "%ROOT%build\mh"

for %%f in (buffer.c hook.c trampoline.c) do (
  "%GCC%" -m32 -O2 -c "%ROOT%third_party\minhook\src\%%f" ^
    -I "%ROOT%third_party\minhook\include" -I "%ROOT%third_party\minhook\src" ^
    -o "%ROOT%build\mh\%%~nf.o"
  if errorlevel 1 exit /b 1
)
for %%f in (hde32.c hde64.c) do (
  "%GCC%" -m32 -O2 -c "%ROOT%third_party\minhook\src\hde\%%f" ^
    -I "%ROOT%third_party\minhook\include" -I "%ROOT%third_party\minhook\src" ^
    -o "%ROOT%build\mh\%%~nf.o"
  if errorlevel 1 exit /b 1
)

"%CXX%" -m32 -std=c++17 -O2 -Wall -Wextra ^
  -static -static-libgcc -static-libstdc++ ^
  -I "%ROOT%src" -I "%ROOT%tests" -I "%ROOT%third_party\minhook\include" ^
  "%ROOT%tests\test_main.cpp" ^
  "%ROOT%tests\test_memory.cpp" ^
  "%ROOT%tests\test_minhook.cpp" ^
  "%ROOT%tests\test_settings.cpp" ^
  "%ROOT%tests\test_tap.cpp" ^
  "%ROOT%tests\test_controller.cpp" ^
  "%ROOT%tests\test_native_resolve.cpp" ^
  "%ROOT%tests\test_log_stub.cpp" ^
  "%ROOT%src\memory.cpp" ^
  "%ROOT%src\settings.cpp" ^
  "%ROOT%src\tap_detector.cpp" ^
  "%ROOT%src\controller.cpp" ^
  "%ROOT%src\native_invoke.cpp" ^
  "%ROOT%build\mh\buffer.o" "%ROOT%build\mh\hook.o" "%ROOT%build\mh\trampoline.o" ^
  "%ROOT%build\mh\hde32.o" "%ROOT%build\mh\hde64.o" ^
  -o "%ROOT%build\tests.exe"
if errorlevel 1 exit /b 1

"%ROOT%build\tests.exe"
exit /b %errorlevel%
