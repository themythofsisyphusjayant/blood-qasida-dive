#!/usr/bin/env bash
# Offline voice-to-Dive pipe helper for Linux Mint Xfce.
# Supports single-shot mode (default) and continuous --stream mode piping
# incremental Whisper transcripts into `dive_agent steer-exec --stdin`.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIVE="${DIVE_BIN:-$ROOT/build/dive_agent}"
MODEL="${WHISPER_MODEL:-$HOME/.local/share/whisper/ggml-base.en.bin}"
STREAM=0
EXTRA_FLAGS=()

for arg in "$@"; do
    case "$arg" in
        --stream) STREAM=1 ;;
        --live|--yes|--verify|--tts) EXTRA_FLAGS+=("$arg") ;;
        -h|--help)
            echo "Usage: voice_stream.sh [--stream] [--live] [--yes] [--verify] [--tts]"
            exit 0
            ;;
    esac
done

if ! command -v whisper-cli >/dev/null 2>&1; then
    echo "whisper-cli not found; pipe text directly to: $DIVE steer-exec --stdin" >&2
    exit 1
fi
if [ ! -f "$MODEL" ]; then
    echo "whisper model missing at $MODEL (override via WHISPER_MODEL=...)" >&2
    exit 1
fi

record_chunk() {
    local wav="$1"
    local secs="$2"
    if command -v pw-record >/dev/null 2>&1; then
        timeout "$secs" pw-record --rate 16000 --channels 1 "$wav" >/dev/null 2>&1 || true
    elif command -v arecord >/dev/null 2>&1; then
        arecord -q -d "$secs" -f S16_LE -r 16000 -c 1 "$wav"
    else
        echo "Neither pw-record nor arecord found." >&2
        exit 1
    fi
}

if [ "$STREAM" -eq 1 ]; then
    echo "Streaming voice to dive_agent (Ctrl-C to stop; say 'stop' to abort, 'quiet' to mute TTS)..." >&2
    WAV="$(mktemp --suffix=.wav)"
    trap 'rm -f "$WAV"' EXIT
    {
        while true; do
            record_chunk "$WAV" 2
            TEXT="$(whisper-cli -m "$MODEL" -f "$WAV" --no-timestamps 2>/dev/null | tr '\n' ' ' | xargs || true)"
            if [ -n "$TEXT" ]; then
                printf '%s\n' "$TEXT"
            fi
        done
    } | "$DIVE" steer-exec --stdin "${EXTRA_FLAGS[@]}"
    exit 0
fi

WAV="$(mktemp --suffix=.wav)"
trap 'rm -f "$WAV"' EXIT
echo "Listening for 4 seconds..."
record_chunk "$WAV" 4
TEXT="$(whisper-cli -m "$MODEL" -f "$WAV" --no-timestamps 2>/dev/null | tr '\n' ' ' | xargs || true)"
if [ -z "$TEXT" ]; then
    echo "No speech detected."
    exit 0
fi
echo "Transcript: $TEXT"
exec "$DIVE" run "${EXTRA_FLAGS[@]}" "$TEXT"
