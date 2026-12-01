#!/usr/bin/env python3
"""Linux/X11 backend for the PS4flix UI audit harness.

`ctl.py` drives the app on macOS with osascript + screencapture. This is the same
harness (same scenario file format, same key names) for a headless Linux session:
xdotool for keyboard input and ImageMagick's `import` for the frame, which works
under Xvfb with Mesa's llvmpipe software renderer.

Why a sibling instead of a flag in ctl.py: the macOS path depends on Quartz and
System Events, and rewriting it to branch on platform would risk the harness that
already works. Both read the same scenarios and write the same SHOTS_DIR layout.

Usage:
  run_desktop.py run scenarios/ps4flix-desktop.txt
  run_desktop.py launch | key down right a | shot home | sleep 2 | quit

Environment: APP_BINARY (default build_desktop/GMCACinema), DISPLAY, SHOTS_DIR.
"""

import os
import shutil
import subprocess
import sys
import time

BINARY = os.environ.get("APP_BINARY", "build_desktop/GMCACinema")
SHOTS_DIR = os.environ.get("SHOTS_DIR", "/tmp/ps4flix-shots")
KEY_DELAY = float(os.environ.get("KEY_DELAY", "0.45"))
WINDOW_NAME = os.environ.get("WINDOW_NAME", "PS4flix")
_proc = None
_wid = None

KEYS = {
    "up": "Up", "down": "Down", "left": "Left", "right": "Right",
    "a": "Return", "b": "Escape", "x": "x", "y": "y",
    "f4": "F4", "f5": "F5", "start": "Escape",
}


def _run(args, **kw):
    return subprocess.run(args, capture_output=True, text=True, **kw)


def _find_window():
    """The app's X window. Without a window manager there is no focus policy, so
    the id is resolved once and every key is sent to it explicitly."""
    global _wid
    for name in (WINDOW_NAME, "GMCACinema", "GMCA", "."):
        r = _run(["xdotool", "search", "--onlyvisible", "--name", name])
        ids = [line.strip() for line in r.stdout.splitlines() if line.strip()]
        if ids:
            _wid = ids[-1]
            return _wid
    return None


def launch():
    global _proc, _wid
    if _proc is not None:
        return
    _proc = subprocess.Popen([BINARY], cwd=os.getcwd(),
                             stdout=open("/tmp/app-stdout.log", "w"),
                             stderr=open("/tmp/app-stderr.log", "w"))
    for _ in range(60):  # window + first network load
        if _find_window():
            break
        time.sleep(1)
    else:
        sys.exit("launch: no X window after 60 s (see /tmp/app-stderr.log)")
    time.sleep(2)
    focus()


def focus():
    wid = _wid or _find_window()
    if not wid:
        return
    # windowactivate needs a WM; windowfocus is enough to receive key events.
    if _run(["xdotool", "windowactivate", "--sync", wid]).returncode != 0:
        _run(["xdotool", "windowfocus", "--sync", wid])
    time.sleep(0.2)


def key(names):
    focus()
    for name in names:
        sym = KEYS.get(name.lower())
        if not sym:
            sys.exit(f"unknown key: {name}")
        wid = _wid or _find_window()
        if wid:
            _run(["xdotool", "key", "--window", wid, "--clearmodifiers", sym])
        else:
            _run(["xdotool", "key", "--clearmodifiers", sym])
        time.sleep(KEY_DELAY)


def shot(name):
    os.makedirs(SHOTS_DIR, exist_ok=True)
    path = os.path.join(SHOTS_DIR, f"{name}.png")
    wid = _wid or _find_window()
    if wid and _run(["import", "-window", wid, path]).returncode == 0:
        print(path)
        return
    if _run(["import", "-window", "root", path]).returncode != 0:
        # xwd is in x11-apps and always present in the Xvfb image
        if _run(["bash", "-c", f"xwd -root -silent | convert xwd:- {path}"]).returncode != 0:
            sys.exit("shot: could not capture the frame")
    print(path)


def quit_app():
    global _proc
    if _proc is not None:
        _proc.terminate()
        try:
            _proc.wait(timeout=10)
        except subprocess.TimeoutExpired:
            _proc.kill()
        _proc = None


def run_scenario(path):
    with open(path) as f:
        for raw in f:
            line = raw.split("#", 1)[0].strip()
            if not line:
                continue
            cmd, *args = line.split()
            if cmd == "launch":
                launch()
            elif cmd == "quit":
                quit_app()
            elif cmd == "key":
                key(args)
            elif cmd == "shot":
                shot(args[0])
            elif cmd == "sleep":
                time.sleep(float(args[0]))
            elif cmd == "focus":
                focus()
            else:
                sys.exit(f"unknown command: {line}")


if __name__ == "__main__":
    if not shutil.which("xdotool"):
        sys.exit("xdotool missing")
    action = sys.argv[1] if len(sys.argv) > 1 else "run"
    if action == "run":
        run_scenario(sys.argv[2])
    elif action == "launch":
        launch()
    elif action == "key":
        key(sys.argv[2:])
    elif action == "shot":
        shot(sys.argv[2])
    elif action == "quit":
        quit_app()
    elif action == "focus":
        focus()
    elif action == "sleep":
        time.sleep(float(sys.argv[2]))
    else:
        sys.exit(f"unknown action: {action}")
