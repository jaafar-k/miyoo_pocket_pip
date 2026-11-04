@echo off
setlocal
set ROOT=%~dp0
set SDL_DIR=%ROOT%third_party\SDL-1.2.15
if not exist "%SDL_DIR%\include\SDL\SDL.h" (
  echo SDL 1.2 not found at %SDL_DIR%
  exit /b 1
)

REM SDL 1.2 official MinGW package is 32-bit — use i686 toolchain
where i686-w64-mingw32-gcc >nul 2>&1
if errorlevel 1 (
  echo i686-w64-mingw32-gcc not in PATH
  exit /b 1
)
set CC=i686-w64-mingw32-gcc

if not exist build mkdir build
if not exist dist\PocketPip\data\journal mkdir dist\PocketPip\data\journal
if not exist dist\PocketPip\data\notes mkdir dist\PocketPip\data\notes

set SRC=src\main.c src\core\input.c src\core\theme.c src\core\gfx.c src\core\date_hijri.c src\core\storage.c src\core\ui.c src\core\vkb.c src\core\app.c src\screens\screen_time.c src\screens\screen_cal.c src\screens\screen_journal.c src\screens\screen_notes.c src\screens\screen_calc.c src\screens\screen_system.c

%CC% -std=c99 -Wall -O2 -Isrc -I"%SDL_DIR%\include" -I"%SDL_DIR%\include\SDL" %SRC% -o build\PocketPip.exe -L"%SDL_DIR%\lib" -mconsole -lSDL -lm -lwinmm -limm32 -lole32 -loleaut32 -lversion -lsetupapi -luser32 -lgdi32
if errorlevel 1 exit /b 1

copy /Y build\PocketPip.exe dist\PocketPip\PocketPip.exe >nul
copy /Y "%SDL_DIR%\bin\SDL.dll" dist\PocketPip\SDL.dll >nul
copy /Y "%SDL_DIR%\bin\SDL.dll" build\SDL.dll >nul
echo Built build\PocketPip.exe
endlocal
