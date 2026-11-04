#!/usr/bin/env python3
"""Capture a short PocketPip walkthrough GIF from the running window."""
from __future__ import annotations

import ctypes
import sys
import time
from ctypes import wintypes
from pathlib import Path

from PIL import Image, ImageGrab

user32 = ctypes.windll.user32
kernel32 = ctypes.windll.kernel32

WM_NULL = 0
SW_RESTORE = 9
KEYEVENTF_KEYUP = 0x0002

VK = {
    "Q": 0x51,  # L tab
    "W": 0x57,  # R tab
    "A": 0x41,  # Y mode
    "X": 0x58,  # B back
    "LALT": 0xA4,  # Y mode
}


class RECT(ctypes.Structure):
    _fields_ = [("left", wintypes.LONG), ("top", wintypes.LONG),
                ("right", wintypes.LONG), ("bottom", wintypes.LONG)]


class POINT(ctypes.Structure):
    _fields_ = [("x", wintypes.LONG), ("y", wintypes.LONG)]


def find_hwnd() -> int:
    found = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def enum_proc(hwnd, _lp):
        if not user32.IsWindowVisible(hwnd):
            return True
        length = user32.GetWindowTextLengthW(hwnd)
        if length <= 0:
            return True
        buf = ctypes.create_unicode_buffer(length + 1)
        user32.GetWindowTextW(hwnd, buf, length + 1)
        if "PocketPip" in buf.value:
            found.append(hwnd)
        return True

    user32.EnumWindows(enum_proc, 0)
    if not found:
        raise SystemExit("Miyoo PocketPip window not found — start the app first.")
    return found[0]


def focus(hwnd: int) -> None:
    user32.ShowWindow(hwnd, SW_RESTORE)
    user32.SetForegroundWindow(hwnd)
    time.sleep(0.25)


def tap(vk: int, hold_ms: int = 50) -> None:
    user32.keybd_event(vk, 0, 0, 0)
    time.sleep(hold_ms / 1000)
    user32.keybd_event(vk, 0, KEYEVENTF_KEYUP, 0)


def client_bbox(hwnd: int) -> tuple[int, int, int, int]:
    rc = RECT()
    user32.GetClientRect(hwnd, ctypes.byref(rc))
    pt = POINT(0, 0)
    user32.ClientToScreen(hwnd, ctypes.byref(pt))
    return pt.x, pt.y, pt.x + (rc.right - rc.left), pt.y + (rc.bottom - rc.top)


def grab(hwnd: int) -> Image.Image:
    focus(hwnd)
    time.sleep(0.08)
    x1, y1, x2, y2 = client_bbox(hwnd)
    # ImageGrab uses virtual-screen coords (supports negative secondary-monitor X)
    img = ImageGrab.grab(bbox=(x1, y1, x2, y2), all_screens=True)
    return img.convert("RGB")


def main() -> None:
    out = Path(__file__).resolve().parents[1] / "screenshots" / "demo.gif"
    hwnd = find_hwnd()
    frames: list[Image.Image] = []
    durations: list[int] = []

    def shot(hold_ms: int = 700) -> None:
        frames.append(grab(hwnd))
        durations.append(hold_ms)

    def key(name: str, pause: float = 0.35) -> None:
        focus(hwnd)
        tap(VK[name])
        time.sleep(pause)

    print("Capturing…", flush=True)
    focus(hwnd)
    # Dismiss any modal / VKB
    for _ in range(4):
        key("X", 0.15)
    # Walk left to settle near TIME
    for _ in range(8):
        key("Q", 0.12)
    time.sleep(0.3)

    # TIME clock
    shot(900)
    # stopwatch
    key("LALT", 0.4)
    shot(700)
    # countdown
    key("LALT", 0.4)
    shot(900)
    # back to clock
    key("LALT", 0.35)

    # CAL greg
    key("W", 0.45)
    shot(800)
    # CAL hijri
    key("LALT", 0.4)
    shot(900)
    key("LALT", 0.3)  # back if toggled

    # JRNL
    key("W", 0.45)
    shot(800)
    # NOTE
    key("W", 0.45)
    shot(700)
    # CALC
    key("W", 0.45)
    shot(700)
    # SYS
    key("W", 0.45)
    shot(1000)
    # back toward TIME for a neat loop end
    key("W", 0.4)
    shot(600)

    if len(frames) < 4:
        raise SystemExit("Too few frames captured")

    # Shrink a bit for README weight while keeping readability
    w, h = frames[0].size
    scale = 480 / h if h > 480 else 1.0
    if scale != 1.0:
        nw, nh = int(w * scale), int(h * scale)
        frames = [f.resize((nw, nh), Image.Resampling.NEAREST) for f in frames]

    # Quantize for compact GIF
    q = [f.convert("P", palette=Image.Palette.ADAPTIVE, colors=64) for f in frames]
    q[0].save(
        out,
        save_all=True,
        append_images=q[1:],
        duration=durations,
        loop=0,
        optimize=True,
        disposal=2,
    )
    kb = out.stat().st_size / 1024
    print(f"Wrote {out} ({len(q)} frames, {kb:.0f} KiB)", flush=True)


if __name__ == "__main__":
    main()
