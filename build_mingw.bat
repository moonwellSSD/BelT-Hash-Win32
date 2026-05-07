@echo off
setlocal

set APP=WinBelTFree
set BUILD=build

if not exist %BUILD% mkdir %BUILD%

set CXX=g++
set RC=windres

set SRC=src\main.cpp src\app_window.cpp src\belt_hash.cpp src\file_utils.cpp
set RES=resources\resource.rc
set INC=-Isrc -Iresources

set FLAGS=-std=c++17 -O2 -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -mwindows -static -static-libgcc -static-libstdc++
set LIBS=-lcomctl32 -lcomdlg32 -lshell32 -lmsimg32 -lgdi32

echo [1/2] Compiling resources...
%RC% %INC% %RES% -O coff -o %BUILD%\resource.o
if errorlevel 1 goto fail

echo [2/2] Building executable...
%CXX% %FLAGS% %INC% %SRC% %BUILD%\resource.o -o %BUILD%\%APP%.exe %LIBS%
if errorlevel 1 goto fail

echo.
echo Build successful: %BUILD%\%APP%.exe
echo.
pause
exit /b 0

:fail
echo.
echo Build FAILED
echo.
pause
exit /b 1