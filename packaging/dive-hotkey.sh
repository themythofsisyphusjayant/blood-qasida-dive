#!/usr/bin/env bash
# Toggle the running blood-qasida-dive Dynamic Notch HUD via SIGUSR1,
# or launch it cleanly if not yet running. Bind to Alt+Space in Xfce/mint-blood-suite
# (inside the notch: alt+space expand/collapse, enter send, esc stop, ctrl+q quit).
set -euo pipefail

UI_BIN="${DIVE_UI_BIN:-dive_ui}"
if ! command -v "$UI_BIN" >/dev/null 2>&1; then
    SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
    if [ -x "$SCRIPT_DIR/../build/dive_ui" ]; then
        UI_BIN="$SCRIPT_DIR/../build/dive_ui"
    elif [ -x "/usr/local/bin/dive_ui" ]; then
        UI_BIN="/usr/local/bin/dive_ui"
    fi
fi

if [ "${1:-}" = "--voice" ]; then
    # Alt+Shift+Space: toggle voice in running notch, else run headless.
    if pgrep -x dive_ui >/dev/null 2>&1; then
        pkill -USR2 -x dive_ui
        exit 0
    fi
    exec dive-voice --stream --live
fi

if pgrep -x dive_ui >/dev/null 2>&1; then
    pkill -USR1 -x dive_ui
    exit 0
fi

exec "$UI_BIN" --expanded --goal "ask dive, or steer mid-task." --caption "ready."
