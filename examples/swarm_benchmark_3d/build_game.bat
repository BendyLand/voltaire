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
where gcc >nul 2>&1 && (gcc -std=gnu11 -O3 -g0 -DNDEBUG -DVOLTAIRE_GAME_MODULE -I"%ROOT_DIR%" -I"%SCRIPT_DIR%" -shared "%SCRIPT_DIR%\game.c" -o "%SCRIPT_DIR%\bin\game.dll" & exit /b !ERRORLEVEL!)
where clang >nul 2>&1 && (clang -std=gnu11 -O3 -g0 -DNDEBUG -DVOLTAIRE_GAME_MODULE -I"%ROOT_DIR%" -I"%SCRIPT_DIR%" -shared "%SCRIPT_DIR%\game.c" -o "%SCRIPT_DIR%\bin\game.dll" & exit /b !ERRORLEVEL!)
where cl >nul 2>&1 && (cl /nologo /TC /O2 /MD /DNDEBUG /DVOLTAIRE_GAME_MODULE /I"%ROOT_DIR%" /I"%SCRIPT_DIR%" /LD "%SCRIPT_DIR%\game.c" /Fe:"%SCRIPT_DIR%\bin\game.dll" & exit /b !ERRORLEVEL!)
echo Error: Could not find voltaire.exe or a C compiler (gcc, clang, or cl.exe).
exit /b 1
