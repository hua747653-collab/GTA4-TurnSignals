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

"%MINGW%\g++.exe" -m32 -std=c++20 -O2 -Wall -Wextra -shared ^
  -static -static-libgcc -static-libstdc++ ^
  -I "%ROOT%src" -I "%ROOT%third_party\minhook\include" ^
  -o "%ROOT%build\GTA4.TurnSignals.asi" ^
  "%ROOT%src\dllmain.cpp" "%ROOT%src\log.cpp" "%ROOT%src\memory.cpp" ^
  "%ROOT%src\settings.cpp" "%ROOT%src\tap_detector.cpp" "%ROOT%src\controller.cpp" ^
  "%ROOT%src\native_invoke.cpp" "%ROOT%src\input.cpp" "%ROOT%src\game.cpp" ^
  "%ROOT%build\mh\buffer.o" "%ROOT%build\mh\hook.o" "%ROOT%build\mh\trampoline.o" ^
  "%ROOT%build\mh\hde32.o" "%ROOT%build\mh\hde64.o"
if errorlevel 1 exit /b 1

echo Built %ROOT%build\GTA4.TurnSignals.asi
exit /b 0
