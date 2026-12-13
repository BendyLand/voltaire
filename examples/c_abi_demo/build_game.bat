@echo off
setlocal EnableExtensions EnableDelayedExpansion
if "%~1"=="--editor-bg" (
    set "VOLTAIRE_BIN=%~2"
    call "%~f0" > "%~3" 2>&1
    > "%~4" echo !ERRORLEVEL!
    exit /b !ERRORLEVEL!
)
set "SCRIPT_DIR=%~dp0"
if "%SCRIPT_DIR:~-1%"=="\" set "SCRIPT_DIR=%SCRIPT_DIR:~0,-1%"
set "DEFAULT_VOLTAIRE_ROOT=\home\blandlogic\code\voltaire"
if defined VOLTAIRE_ROOT (set "ROOT_DIR=%VOLTAIRE_ROOT%") else (set "ROOT_DIR=%DEFAULT_VOLTAIRE_ROOT%")
if not exist "%ROOT_DIR%\core\voltaire_c.h" for %%I in ("%SCRIPT_DIR%\..\..") do set "ROOT_DIR=%%~fI"
if defined VOLTAIRE_BIN if exist "%VOLTAIRE_BIN%" (
    "%VOLTAIRE_BIN%" --build-game "%SCRIPT_DIR%"
    exit /b !ERRORLEVEL!
)
for %%A in (x86_64 arm64 x86_32 arm32) do for %%C in (editor debug template_debug) do for %%E in (voltaire.console.exe voltaire.exe) do (
    if exist "%ROOT_DIR%\bin\%%A\%%C\%%E" (
        "%ROOT_DIR%\bin\%%A\%%C\%%E" --build-game "%SCRIPT_DIR%"
        exit /b !ERRORLEVEL!
    )
)
if not exist "%SCRIPT_DIR%\bin" mkdir "%SCRIPT_DIR%\bin"
set "SRCS="
for %%F in ("%SCRIPT_DIR%\*.cc" "%SCRIPT_DIR%\*.cpp") do set "SRCS=!SRCS! "%%~fF""
if exist "%SCRIPT_DIR%\src" for /r "%SCRIPT_DIR%\src" %%F in (*.cc *.cpp) do set "SRCS=!SRCS! "%%~fF""
if "!SRCS!"=="" (echo No C++ sources found in %SCRIPT_DIR%. & exit /b 0)
where g++ >nul 2>&1 && (g++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I"%ROOT_DIR%" -I"%ROOT_DIR%\platform\windows" -I"%SCRIPT_DIR%" -shared !SRCS! -o "%SCRIPT_DIR%\bin\game.dll" & exit /b !ERRORLEVEL!)
where clang++ >nul 2>&1 && (clang++ -std=gnu++17 -O2 -g0 -w -fno-exceptions -DNDEBUG -DTOOLS_ENABLED -DDEBUG_ENABLED -DVOLTAIRE_BUILD -DVOLTAIRE_GAME_MODULE -DWINDOWS_ENABLED -I"%ROOT_DIR%" -I"%ROOT_DIR%\platform\windows" -I"%SCRIPT_DIR%" -shared !SRCS! -o "%SCRIPT_DIR%\bin\game.dll" & exit /b !ERRORLEVEL!)
where cl >nul 2>&1 && (cl /nologo /std:c++17 /O2 /w /EHsc- /GR /MD /DNDEBUG /DTOOLS_ENABLED /DDEBUG_ENABLED /DVOLTAIRE_BUILD /DVOLTAIRE_GAME_MODULE /DWINDOWS_ENABLED /I"%ROOT_DIR%" /I"%ROOT_DIR%\platform\windows" /I"%SCRIPT_DIR%" /LD !SRCS! /Fe:"%SCRIPT_DIR%\bin\game.dll" & exit /b !ERRORLEVEL!)
echo Error: Could not find voltaire.exe or a C++ compiler (g++, clang++, or cl.exe).
exit /b 1
