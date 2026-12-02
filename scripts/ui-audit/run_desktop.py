#!/usr/bin/env python3
"""Linux/X11 backend for the PS4flix UI audit harness.

`ctl.py` drives the app on macOS with osascript + screencapture. This is the same
harness (same scenario file format, same key names) for a headless Linux session:
xdotool for keyboard input and ImageMagick for the frame, which works under Xvfb
with Mesa's llvmpipe software renderer.

Why a sibling instead of a flag in ctl.py: the macOS path depends on Quartz and
System Events, and rewriting it to branch on platform would risk the harness that
already works. Both read the same scenarios and write the same SHOTS_DIR layout.

Hard-won details (each one cost a CI run):
  * There is no window manager under Xvfb, so `xdotool windowactivate --sync`
    never returns: it waits for a WM reply that will never come. Every external
    call therefore runs with a timeout, and focus uses plain `windowfocus`.
  * A GLX window's pixels live in the screen framebuffer, so the root window is
    the reliable capture target. `import -window <id>` on a client window can
    come back empty; we try root first and verify the file has real content.
  * The app's stdout is a pipe when redirected, so borealis logs are block
    buffered and vanish if the process is killed. Launch through stdbuf.

Usage:
  run_desktop.py run scenarios/ps4flix-desktop.txt
  run_desktop.py launch | key down right a | click 350 850 | shot home | bt | sleep 2 | quit

Environment: APP_BINARY (default build_desktop/GMCACinema), DISPLAY, SHOTS_DIR,
KEY_DELAY, WINDOW_NAME.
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
CMD_TIMEOUT = float(os.environ.get("CMD_TIMEOUT", "20"))
_proc = None
_wid = None

KEYS = {
    "up": "Up", "down": "Down", "left": "Left", "right": "Right",
    "a": "Return", "b": "Escape", "x": "x", "y": "y",
    "f4": "F4", "f5": "F5", "start": "Escape",
}


def log(msg):
    print(f"[harness] {msg}", flush=True)


def _run(args, timeout=None):
    """Never let one X call take the whole job down."""
    try:
        return subprocess.run(args, capture_output=True, text=True,
                              timeout=timeout or CMD_TIMEOUT)
    except subprocess.TimeoutExpired:
        log(f"timeout after {timeout or CMD_TIMEOUT}s: {' '.join(args)}")
        return subprocess.CompletedProcess(args, returncode=124, stdout="", stderr="timeout")
    except FileNotFoundError as ex:
        log(f"missing tool: {ex}")
        return subprocess.CompletedProcess(args, returncode=127, stdout="", stderr=str(ex))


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
    out = open("/tmp/app-stdout.log", "w")
    err = open("/tmp/app-stderr.log", "w")
    if os.environ.get("GDB_APP") == "1":
        # The app died between creating its window and its first frame with no
        # log line; gdb turns that into a stack instead of another guess. Its
        # output lands in the same log the job already uploads.
        cmd = ["gdb", "-batch", "-ex", "set pagination off", "-ex", "run",
               "-ex", "echo \\n=== backtrace ===\\n", "-ex", "bt",
               "-ex", "info threads", "-ex", "thread apply all bt",
               "--args", BINARY, "-o", "/tmp/app-log.txt"]
    else:
        # -oL: line buffered, so a killed process still leaves its log behind.
        cmd = ["stdbuf", "-oL", "-eL", BINARY, "-o", "/tmp/app-log.txt"]
    _proc = subprocess.Popen(cmd, cwd=os.getcwd(), stdout=out, stderr=err)
    # CI attaches gdb to this pid when a frame comes back unusable
    with open("/tmp/app.pid", "w") as f:
        f.write(str(_proc.pid))
    for i in range(60):  # window + first network load
        if _find_window():
            log(f"window {_wid} after {i}s")
            break
        if _proc.poll() is not None:
            log(f"app exited with {_proc.returncode}; log follows")
            print(_tail("/tmp/app-stdout.log", 200), flush=True)
            sys.exit(f"launch: app exited with {_proc.returncode} (see /tmp/app-stderr.log)")
        time.sleep(1)
    else:
        dump()
        sys.exit("launch: no X window after 60 s (see /tmp/app-stderr.log)")
    time.sleep(2)
    focus()


def focus():
    global _wid
    wid = _wid or _find_window()
    if not wid:
        return
    # No WM: XSetInputFocus is all that is needed, and --sync would hang.
    if _run(["xdotool", "windowfocus", wid]).returncode != 0:
        log(f"windowfocus {wid} failed")
    time.sleep(0.2)


def click(args):
    """Tap a screen coordinate (root-window pixels). The sidebar's footer gear
    is a tap target the D-pad route reaches only after every middle tab, so a
    scenario that wants Settings can go straight to it."""
    focus()
    if len(args) != 2:
        sys.exit("click needs x y")
    x, y = args
    r = _run(["xdotool", "mousemove", x, y, "click", "1"])
    if r.returncode != 0:
        log(f"click {x},{y} rc={r.returncode} {r.stderr.strip()}")
    time.sleep(KEY_DELAY * 1.5)


def key(names):
    focus()
    for name in names:
        sym = KEYS.get(name.lower())
        if not sym:
            sys.exit(f"unknown key: {name}")
        wid = _wid or _find_window()
        if wid:
            r = _run(["xdotool", "key", "--window", wid, "--clearmodifiers", sym])
        else:
            r = _run(["xdotool", "key", "--clearmodifiers", sym])
        if r.returncode != 0:
            log(f"key {name} ({sym}) rc={r.returncode} {r.stderr.strip()}")
        time.sleep(KEY_DELAY)


def _frame_ok(path):
    r = _run(["identify", "-format", "%w %h %[fx:standard_deviation]", path])
    if r.returncode != 0:
        return False
    parts = r.stdout.split()
    if len(parts) < 3:
        return False
    try:
        return int(parts[0]) > 0 and int(parts[1]) > 0 and float(parts[2]) > 0.02
    except ValueError:
        return False


def shot(name, required=True):
    """required=False (scenario `shot?`) logs the miss and carries on, so one
    run still walks the whole route when the first frames are not drawing yet.
    The workflow's verification step is what fails the job on blank frames."""
    os.makedirs(SHOTS_DIR, exist_ok=True)
    path = os.path.join(SHOTS_DIR, f"{name}.png")
    if os.path.exists(path):
        os.remove(path)
    wid = _wid or _find_window()
    if _proc is not None and _proc.poll() is not None:
        # A dead app cannot draw; do not spend 30 s per attempt to prove it.
        log(f"app is gone (exit {_proc.returncode}) before shot {name}")
        dump()
        if required:
            sys.exit(f"shot: app exited before {name}")
        return
    attempts = [["import", "-window", "root", path]]
    if wid:
        attempts.append(["import", "-window", wid, path])
    attempts.append(["bash", "-c", f"xwd -root -silent | convert xwd:- {path}"])
    # X11 grab straight off the screen, in case the window path is the problem
    attempts.append(["bash", "-c",
                     f"ffmpeg -loglevel error -y -f x11grab -video_size 1920x1080 "
                     f"-i $DISPLAY -frames:v 1 {path}"])
    for args in attempts:
        r = _run(args, timeout=12)
        if r.returncode == 0 and os.path.exists(path) and _frame_ok(path):
            log(f"shot {name} via {' '.join(args[:3])}")
            print(path, flush=True)
            return
        log(f"shot {name} attempt failed rc={r.returncode}: {' '.join(args[:3])}")
    log(f"shot {name} produced no usable frame")
    if os.path.exists(path):
        os.remove(path)  # never leave a blank file for the verifier to count
    if not required:
        return
    dump()  # leave the app alive so CI can take a backtrace of it
    sys.exit(f"shot: could not capture {name}")


def backtrace():
    """Backtrace the LIVE app, mid-scenario.

    An end-of-run backtrace only shows where the app ended up; the interesting
    moment for a stalled loader is while it is still stalled. `bt` in a scenario
    attaches, dumps every thread, detaches (the app keeps running) and appends
    to /tmp/backtrace.txt, which the job uploads.

    Needs ptrace; CI sets kernel.yama.ptrace_scope=0 before driving the UI.
    """
    pid = None
    if _proc is not None and _proc.poll() is None:
        pid = _proc.pid
    if not pid:
        log("bt: no live app process")
        return
    r = _run(["gdb", "-p", str(pid), "-batch", "-ex", "set pagination off",
              "-ex", "thread apply all bt", "-ex", "detach"], timeout=120)
    header = f"\n===== backtrace at harness step, pid {pid}, rc {r.returncode} =====\n"
    with open("/tmp/backtrace.txt", "a") as f:
        f.write(header + r.stdout + r.stderr)
    log(f"bt: {len(r.stdout.splitlines())} lines -> /tmp/backtrace.txt")


def dump():
    """Window tree + current logs, so a failed run still explains itself."""
    os.makedirs(SHOTS_DIR, exist_ok=True)
    path = os.path.join(SHOTS_DIR, "diagnostics.txt")
    chunks = []
    chunks.append(_run(["xwininfo", "-root", "-tree"]).stdout)
    if _wid:
        chunks.append(_run(["xwininfo", "-id", _wid, "-all"]).stdout)
        chunks.append(_run(["xdotool", "getwindowgeometry", _wid]).stdout)
    if _proc is not None:
        chunks.append(f"--- app process: pid {_proc.pid} poll {_proc.poll()} ---\n")
    chunks.append("--- app stdout ---\n" + _tail("/tmp/app-stdout.log"))
    chunks.append("--- app stderr ---\n" + _tail("/tmp/app-stderr.log"))
    chunks.append("--- mock requests ---\n" + _tail("/tmp/mock-jellyfin.log"))
    with open(path, "w") as f:
        f.write("\n".join(chunks))
    log(f"diagnostics -> {path}")


def _tail(path, n=80):
    try:
        with open(path, errors="replace") as f:
            return "".join(f.readlines()[-n:])
    except OSError:
        return "(missing)\n"


def quit_app():
    global _proc
    dump()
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
            log(f"> {line}")
            if cmd == "launch":
                launch()
            elif cmd == "quit":
                quit_app()
            elif cmd == "key":
                key(args)
            elif cmd == "click":
                click(args)
            elif cmd == "shot":
                shot(args[0])
            elif cmd == "shot?":
                shot(args[0], required=False)
            elif cmd == "sleep":
                time.sleep(float(args[0]))
            elif cmd == "focus":
                focus()
            elif cmd == "dump":
                dump()
            elif cmd == "bt":
                backtrace()
            else:
                sys.exit(f"unknown command: {line}")
    # The route ends with the app still running, as every scenario's last comment
    # says: CI attaches gdb to the live process for a backtrace and then stops it,
    # which is the only way to catch a freeze in the act. The diagnostics are
    # dumped now, while the process is still there to describe itself.
    dump()
    if _proc is not None and _proc.poll() is not None:
        log(f"app exited by itself with code {_proc.returncode}")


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
    elif action == "click":
        click(sys.argv[2:])
    elif action == "shot":
        shot(sys.argv[2])
    elif action == "quit":
        quit_app()
    elif action == "focus":
        focus()
    elif action == "dump":
        dump()
    elif action == "bt":
        backtrace()
    elif action == "sleep":
        time.sleep(float(sys.argv[2]))
    else:
        sys.exit(f"unknown action: {action}")
