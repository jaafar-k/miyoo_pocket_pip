# Miyoo PocketPip

Native Miyoo Mini / Mini+ OnionOS personal terminal with Fallout Pip-Boy aesthetics.

Focus: speed, clear UX, and the Miyoo button scheme.

## Screenshots

![PocketPip demo](screenshots/demo.gif)

| TODAY (clock + Hijri) | Calendar (Gregorian) |
|:---:|:---:|
| ![TIME](screenshots/01_time.png) | ![CAL](screenshots/02_cal.png) |

| Journal (from CAL) | Notes |
|:---:|:---:|
| ![JOURNAL](screenshots/03_journal.png) | ![NOTE](screenshots/04_notes.png) |

| Calculator (under UTIL) | System |
|:---:|:---:|
| ![CALC](screenshots/05_calc.png) | ![SYS](screenshots/06_system.png) |

| Countdown | Calendar (Hijri) |
|:---:|:---:|
| ![COUNTDOWN](screenshots/07_countdown.png) | ![HIJRI CAL](screenshots/08_cal_hijri.png) |

Also: [Stopwatch](screenshots/09_stopwatch.png).

## Features

| Module | Capabilities |
|--------|----------------|
| **TODAY** | Clock with Gregorian + Hijri (EN/AR labels, Arabic-Indic digits), today's Islamic events under the panel, stopwatch with laps, countdown (10m/30m/1h presets, centered editor, 3× done beeps) |
| **CAL** | Gregorian or Hijri month grid (Y toggles), event dots, L2/R2 month nav, quick jump; A opens journal for the selected day |
| **Journal** | Opened from CAL (not a tab). Daily plain-text entries (EN/AR keyboard); SELECT browses non-empty days; B returns to calendar |
| **NOTE** | Plain-text notes with groups, pins, EN/AR keyboard, create/rename/delete/search |
| **QUEST** | Tasks with optional due dates; ACTIVE / COMPLETE tabs; A toggles done; edit / delete |
| **PLAY** | Mini-games: ROBCO lock, Snake, 2048 |
| **UTIL** | Prayers (Hijri on), Hadiths browse + imam filter, Calculator, Morse encode/decode |
| **SYS** | Themes (green/amber/blue), scanlines, vignette, font size, Hijri enable / language (EN\|AR) / AUTO\|MANUAL / offset, location + UTC offset, battery & storage, data backup |

## Controls

| Button | Action |
|--------|--------|
| L / R | Switch tabs |
| D-pad | Navigate / adjust |
| A | Confirm |
| B | Back |
| X | Context (lap / jump / rename / history) |
| Y | Mode / clear / new / today / G↔H calendar |
| Start | VKB OK / note filter |
| Select | Delete note/quest (confirm); VKB EN↔AR |
| L2 / R2 | Calendar month; Notes pin / assign group; Quest due date; countdown presets |
| Menu | Quit |

Desktop aliases: arrows, Z=A, X=B, A=Y, S=X, Q=L, W=R, C=Select, V=Start, Esc=Menu.

## Data

Stored next to the binary under `data/`:

- `settings.cfg` — theme, Hijri options, scanlines, vignette, font size, location, UTC offset
- `journal/YYYY-MM-DD.txt` — daily journal
- `notes/*.txt` — notes
- `notes_meta.cfg` — note pin + group metadata
- `quests.txt` — quests (`done|YYYY-MM-DD|title`, due optional)
- `calc_history.txt` — calculator history

SYS → BACKUP copies all of `data/` (including quests) to `backup/YYYYMMDD/` under the app folder.

Hijri uses the civil/tabular Islamic calendar with AUTO day offset (−3…+3) or a MANUAL anchored date. With **LANGUAGE=AR**, month names, events, and digits use Arabic (Adir).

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
