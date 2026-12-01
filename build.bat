@echo off
setlocal
set ROOT=%~dp0
set MINGW=E:\Tools\mingw32\bin
set CXX=%MINGW%\g++.exe

if not exist "%ROOT%build" mkdir "%ROOT%build"

"%CXX%" -m32 -std=c++20 -O2 -Wall -Wextra -shared ^
  -static -static-libgcc -static-libstdc++ ^
  -I "%ROOT%src" ^
  -o "%ROOT%build\GTA4.TurnSignals.asi" ^
  "%ROOT%src\dllmain.cpp" "%ROOT%src\log.cpp"
if errorlevel 1 exit /b 1

echo Built %ROOT%build\GTA4.TurnSignals.asi
exit /b 0
