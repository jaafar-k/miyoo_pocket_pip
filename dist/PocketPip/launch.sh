#!/bin/sh
# Miyoo PocketPip launcher for OnionOS
progdir="$(dirname "$0")"
cd "$progdir" || exit 1

# Pause MainUI if present (stock/Onion pattern)
if pidof MainUI >/dev/null 2>&1; then
  kill -STOP "$(pidof MainUI)" 2>/dev/null
fi

# Prefer Onion's patched SDL (handles panel quirks) over anything in progdir
export LD_LIBRARY_PATH="/mnt/SDCARD/miyoo/lib:/customer/lib:$progdir:$LD_LIBRARY_PATH"
./PocketPip

if pidof MainUI >/dev/null 2>&1; then
  kill -CONT "$(pidof MainUI)" 2>/dev/null
fi
