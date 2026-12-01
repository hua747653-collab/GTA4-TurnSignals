@echo off
setlocal
set ROOT=%~dp0
set MINGW=E:\Tools\mingw32\bin

if not exist "%ROOT%build" mkdir "%ROOT%build"
if not exist "%ROOT%build\mh" mkdir "%ROOT%build\mh"

for %%f in (buffer.c hook.c trampoline.c) do (
  "%MINGW%\gcc.exe" -m32 -O2 -c "%ROOT%third_party\minhook\src\%%f" ^
    -I "%ROOT%third_party\minhook\include" -I "%ROOT%third_party\minhook\src" ^
    -o "%ROOT%build\mh\%%~nf.o"
  if errorlevel 1 exit /b 1
)
for %%f in (hde32.c hde64.c) do (
  "%MINGW%\gcc.exe" -m32 -O2 -c "%ROOT%third_party\minhook\src\hde\%%f" ^
    -I "%ROOT%third_party\minhook\include" -I "%ROOT%third_party\minhook\src" ^
    -o "%ROOT%build\mh\%%~nf.o"
  if errorlevel 1 exit /b 1
)

"%MINGW%\g++.exe" -m32 -std=c++20 -O2 -Wall -Wextra ^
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
  "%ROOT%src\controller.cpp" ^
  "%ROOT%src\native_invoke.cpp" ^
  "%ROOT%src\memory.cpp" ^
  "%ROOT%src\settings.cpp" ^
  "%ROOT%src\tap_detector.cpp" ^
  "%ROOT%build\mh\buffer.o" "%ROOT%build\mh\hook.o" "%ROOT%build\mh\trampoline.o" ^
  "%ROOT%build\mh\hde32.o" "%ROOT%build\mh\hde64.o" ^
  -o "%ROOT%build\tests.exe"
if errorlevel 1 exit /b 1

"%ROOT%build\tests.exe"
exit /b %errorlevel%
