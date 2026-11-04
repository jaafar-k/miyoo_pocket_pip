# Miyoo PocketPip

Native Miyoo Mini / Mini+ OnionOS personal terminal with Fallout Pip-Boy aesthetics.

Focus: speed, clear UX, and the Miyoo button scheme.

## Features

| Module | Capabilities |
|--------|----------------|
| **TIME** | Clock with Gregorian + Hijri dates, stopwatch with laps, countdown timer |
| **CAL** | Gregorian/Hijri month grid, L2/R2 month nav, quick jump, open journal for day |
| **JRNL** | Daily plain-text entries, browse days, search history |
| **NOTE** | Plain-text notes with create/rename/delete/search |
| **CALC** | Arithmetic, percent, persistent history |
| **SYS** | Themes (green/amber/blue), scanlines, brightness, Hijri offset, battery & storage |

## Controls

| Button | Action |
|--------|--------|
| L / R | Switch tabs |
| D-pad | Navigate / adjust |
| A | Confirm |
| B | Back |
| X | Context (lap / jump / rename / history) |
| Y | Mode / clear / new / today |
| Start | VKB OK / note filter |
| Select | Delete note (confirm) |
| L2 / R2 | Calendar previous/next month |
| Menu | Quit |

Desktop aliases: arrows, Z=A, X=B, A=Y, S=X, Q=L, W=R, C=Select, V=Start, Esc=Menu.

## Data

Stored next to the binary under `data/`:

- `settings.cfg` — theme, Hijri offset, scanlines, brightness
- `journal/YYYY-MM-DD.txt` — daily journal
- `notes/*.txt` — notes
- `calc_history.txt` — calculator history

Hijri uses the civil/tabular Islamic calendar plus a configurable day offset (−3…+3).

## Build (desktop)

Requires SDL 1.2 development libraries (vendored under `third_party/SDL-1.2.15` for Windows).

```bash
# Linux
sudo apt install libsdl1.2-dev
make desktop

# Windows — needs i686 MinGW in PATH (LLVM-MinGW includes it)
build.bat
```

Binary lands in `build/PocketPip.exe` (with `SDL.dll`) and is copied to `dist/PocketPip/`.

## Build (Miyoo device)

Uses the [union-miyoomini-toolchain](https://github.com/shauninman/union-miyoomini-toolchain) Docker image:

```bash
make device
```

## Install on OnionOS

1. Build device binary (`make device`) or copy a prebuilt `PocketPip` ARM binary into `dist/PocketPip/`.
2. Copy the whole `dist/PocketPip` folder to `/mnt/SDCARD/App/PocketPip`.
3. Refresh the Apps list (Search / X in Apps).
4. Launch **PocketPip**.

## Resolution

UI is authored for **640×480** (universal Onion App mode).
