@echo off
setlocal EnableExtensions
set ROOT=%~dp0
set SDL_DIR=%ROOT%third_party\SDL-1.2.15
if not exist "%SDL_DIR%\include\SDL\SDL.h" (
  echo SDL 1.2 not found at %SDL_DIR%
  exit /b 1
)

REM SDL 1.2 official MinGW package is 32-bit — need i686 toolchain
set CC=
where i686-w64-mingw32-gcc >nul 2>&1
if not errorlevel 1 set CC=i686-w64-mingw32-gcc

REM Auto-detect WinGet LLVM-MinGW if not on PATH
if not defined CC (
  for /d %%D in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW.*") do (
    for /d %%B in ("%%D\llvm-mingw-*") do (
      if exist "%%B\bin\i686-w64-mingw32-gcc.exe" (
        set "PATH=%%B\bin;%PATH%"
        set CC=i686-w64-mingw32-gcc
        goto :have_cc
      )
    )
  )
)

:have_cc
if not defined CC (
  echo i686-w64-mingw32-gcc not found.
  echo Install LLVM-MinGW ^(UCRT^), e.g.:
  echo   winget install MartinStorsjo.LLVM-MinGW.UCRT
  echo Then re-open this terminal, or ensure its bin\ is on PATH.
  exit /b 1
)

if not exist build mkdir build
if not exist dist\PocketPip\data\journal mkdir dist\PocketPip\data\journal
if not exist dist\PocketPip\data\notes mkdir dist\PocketPip\data\notes

set SRC=src\main.c src\core\input.c src\core\theme.c src\core\gfx.c src\core\date_hijri.c src\core\hijri_events.c src\core\hadith_quotes.c src\core\pray_times.c src\core\storage.c src\core\ui.c src\core\utf8.c src\core\arabic.c src\core\audio.c src\core\vkb.c src\core\timekeep.c src\core\app.c src\screens\screen_time.c src\screens\screen_cal.c src\screens\screen_journal.c src\screens\screen_notes.c src\screens\screen_quests.c src\screens\screen_calc.c src\screens\screen_system.c src\screens\screen_play.c src\screens\screen_util.c

%CC% -std=c99 -Wall -O2 -Isrc -I"%SDL_DIR%\include" -I"%SDL_DIR%\include\SDL" %SRC% -o build\PocketPip.exe -L"%SDL_DIR%\lib" -mconsole -lSDL -lm -lwinmm -limm32 -lole32 -loleaut32 -lversion -lsetupapi -luser32 -lgdi32
if errorlevel 1 exit /b 1

copy /Y build\PocketPip.exe dist\PocketPip\PocketPip.exe >nul
copy /Y "%SDL_DIR%\bin\SDL.dll" dist\PocketPip\SDL.dll >nul
copy /Y "%SDL_DIR%\bin\SDL.dll" build\SDL.dll >nul
echo Built build\PocketPip.exe
endlocal
