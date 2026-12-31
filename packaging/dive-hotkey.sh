#!/usr/bin/env bash
# Toggle the running blood-qasida-dive Dynamic Notch HUD via SIGUSR1,
# or launch it cleanly if not yet running. Bind to Super+Space in Xfce/mint-blood-suite.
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

if pgrep -x dive_ui >/dev/null 2>&1; then
    pkill -USR1 -x dive_ui
    exit 0
fi

exec "$UI_BIN" --expanded --goal "Ask Dive or steer mid-task" --caption "Ready"
