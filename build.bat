@echo off
REM Build and Run TraySym

where gcc windres >nul 2>&1
if %errorlevel% neq 0 (
    echo Error: Build tools not found!
    echo Please install MinGW-w64 with GCC and windres.
    pause
    exit /b 1
)

taskkill /f /im traysym.exe >nul 2>&1

echo Embedding icon and YAML resources...
windres traysym.rc -o traysym_res.o
if %errorlevel% neq 0 (
    echo Resource embedding failed!
    pause
    exit /b 1
)

echo Building TraySym...
gcc -Wall -O2 -s -DUNICODE -D_UNICODE -municode -mwindows -o traysym.exe traysym.c traysym_res.o -lgdi32 -luser32 -lshell32 -ldwmapi -ladvapi32
if %errorlevel% equ 0 (
    echo TraySym is ready!
    start traysym.exe
) else (
    echo Build failed!
    pause
)
