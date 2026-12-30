#!/usr/bin/env bash
# Optional offline voice-to-Dive pipe helper for Linux Mint Xfce.
# Uses PipeWire/ALSA + whisper-cli if installed, then dispatches to dive_agent.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIVE="${DIVE_BIN:-$ROOT/build/dive_agent}"
MODEL="${WHISPER_MODEL:-$HOME/.local/share/whisper/ggml-base.en.bin}"
WAV="$(mktemp --suffix=.wav)"
trap 'rm -f "$WAV"' EXIT

if ! command -v whisper-cli >/dev/null 2>&1; then
    echo "whisper-cli not found; install whisper.cpp or pass text directly to: $DIVE run \"...\"" >&2
    exit 1
fi
if [ ! -f "$MODEL" ]; then
    echo "whisper model missing at $MODEL (override via WHISPER_MODEL=...)" >&2
    exit 1
fi

echo "Listening for 4 seconds..."
if command -v pw-record >/dev/null 2>&1; then
    timeout 4 pw-record --rate 16000 --channels 1 "$WAV" || true
elif command -v arecord >/dev/null 2>&1; then
    arecord -q -d 4 -f S16_LE -r 16000 -c 1 "$WAV"
else
    echo "Neither pw-record nor arecord found." >&2
    exit 1
fi

TEXT="$(whisper-cli -m "$MODEL" -f "$WAV" --no-timestamps 2>/dev/null | tr '\n' ' ' | xargs || true)"
if [ -z "$TEXT" ]; then
    echo "No speech detected."
    exit 0
fi

echo "Transcript: $TEXT"
exec "$DIVE" run --live "$TEXT"
