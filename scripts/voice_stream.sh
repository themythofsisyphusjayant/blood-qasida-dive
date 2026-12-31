#!/usr/bin/env bash
# dive-voice — real microphone -> whisper.cpp -> dive_agent steer-exec.
# Installed as /usr/local/bin/dive-voice by the .deb (also runnable from
# the repo as scripts/voice_stream.sh).
#
#   dive-voice --doctor          check mic recorder + whisper + model + agent
#   dive-voice --setup           one-time: build whisper.cpp + tiny.en model
#   dive-voice --stream --live   continuous voice steering (Ctrl-C / say stop)
#   dive-voice --wake --stream --live
#                                opt-in "Hey Dive" wake phrase: transcripts
#                                ignored until the phrase. OFF by default:
#                                no recorder runs until mic/hotkey/--stream.
#   dive-voice --live            single 5s command
#   dive-voice --file x.wav      transcribe a wav (testing, no mic needed)
set -uo pipefail

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
VOICE_HOME="${DIVE_VOICE_HOME:-$HOME/.local/share/blood-qasida-dive/voice}"
STREAM=0; DOCTOR=0; SETUP=0; FILE=""; SECS="${DIVE_VOICE_SECS:-5}"
WAKE=0; [ "${DIVE_WAKE:-0}" = "1" ] && WAKE=1
EXTRA_FLAGS=()
while [ $# -gt 0 ]; do
    case "$1" in
        --stream) STREAM=1 ;;
        --doctor) DOCTOR=1 ;;
        --setup) SETUP=1 ;;
        --file) FILE="${2:-}"; shift ;;
        --secs) SECS="${2:-5}"; shift ;;
        --wake) WAKE=1 ;;
        --no-wake) WAKE=0 ;;
        --live|--yes|--verify|--tts) EXTRA_FLAGS+=("$1") ;;
        -h|--help)
            echo "Usage: dive-voice [--doctor|--setup|--stream|--file WAV] [--secs N] [--live] [--yes] [--verify] [--tts] [--wake]"
            echo "First time:  dive-voice --setup && dive-voice --doctor"
            echo "Then:        dive-voice --stream --live   (or tap mic in the notch)"
            exit 0 ;;
        *) echo "dive-voice: unknown option $1 (try --help)" >&2; exit 2 ;;
    esac
    shift
done

find_bin() { # name... -> first executable found
    local n
    for n in "$@"; do
        case "$n" in *_BIN)
            if [ -n "${!n:-}" ] && [ -x "${!n}" ]; then echo "${!n}"; return 0; fi ;;
        esac
    done
    for n in "$@"; do
        case "$n" in *_BIN|WHISPER_MODEL) continue;; esac
        if command -v "$n" >/dev/null 2>&1; then command -v "$n"; return 0; fi
        for d in "$SCRIPT_DIR" "$SCRIPT_DIR/../build" "$HOME/.local/bin" "$VOICE_HOME/bin" /usr/local/bin; do
            if [ -x "$d/$n" ]; then echo "$d/$n"; return 0; fi
        done
    done
    return 1
}

DIVE="$(find_bin DIVE_BIN dive_agent || true)"
WHISPER="$(find_bin WHISPER_BIN whisper-cli whisper-cpp || true)"
MODEL=""
for m in "${WHISPER_MODEL:-}" \
         "$VOICE_HOME/ggml-tiny.en.bin" "$VOICE_HOME/ggml-base.en.bin" \
         "$HOME/.local/share/whisper/ggml-base.en.bin" \
         "$HOME/.local/share/whisper/ggml-tiny.en.bin" \
         "$HOME/.cache/whisper/ggml-base.en.bin"; do
    if [ -n "$m" ] && [ -f "$m" ]; then MODEL="$m"; break; fi
done
RECORDER=""
for r in pw-record parecord arecord ffmpeg; do
    if command -v "$r" >/dev/null 2>&1; then RECORDER="$r"; break; fi
done

doctor() {
    local ok=0
    echo "dive-voice doctor"
    if [ -n "$DIVE" ]; then echo "  dive_agent : $DIVE"; else echo "  dive_agent : MISSING (install the .deb)"; ok=1; fi
    if [ -n "$RECORDER" ]; then echo "  recorder   : $RECORDER"; else echo "  recorder   : MISSING (sudo apt install pipewire-bin pulseaudio-utils alsa-utils)"; ok=1; fi
    if command -v pactl >/dev/null 2>&1; then
        echo "  mic source : $(pactl get-default-source 2>/dev/null || echo unknown)"
    elif command -v wpctl >/dev/null 2>&1; then
        echo "  mic source : $(wpctl inspect @DEFAULT_AUDIO_SOURCE@ 2>/dev/null | head -1 || echo unknown)"
    fi
    if [ -n "$WHISPER" ]; then echo "  whisper    : $WHISPER"; else echo "  whisper    : MISSING"; ok=1; fi
    if [ -n "$MODEL" ]; then echo "  model      : $MODEL"; else echo "  model      : MISSING"; ok=1; fi
    if [ "$WAKE" -eq 1 ]; then
        echo "  wake       : \"Hey Dive\" on (opt-in; mic runs only while voice is started)"
    else
        echo "  wake       : off (default; mic fully off until mic button / hotkey / --stream)"
    fi
    if [ "$ok" -ne 0 ]; then
        echo "  fix        : dive-voice --setup   (one-time, builds whisper.cpp + downloads tiny.en ~75MB)"
    else
        echo "  voice      : READY — dive-voice --stream --live, or tap mic in the notch"
    fi
    return "$ok"
}

setup() {
    mkdir -p "$VOICE_HOME/bin"
    if [ -z "$WHISPER" ]; then
        for t in git cmake g++ make; do
            command -v "$t" >/dev/null 2>&1 || { echo "dive-voice --setup needs $t:  sudo apt install -y git cmake g++ make" >&2; exit 1; }
        done
        echo "Building whisper.cpp (one-time, a few minutes)..."
        if [ ! -d "$VOICE_HOME/whisper.cpp/.git" ]; then
            git clone --depth 1 https://github.com/ggml-org/whisper.cpp "$VOICE_HOME/whisper.cpp" || exit 1
        fi
        cmake -S "$VOICE_HOME/whisper.cpp" -B "$VOICE_HOME/whisper.cpp/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=OFF -DGGML_BACKEND_DL=OFF -DGGML_CPU_ALL_VARIANTS=OFF >/dev/null || exit 1
        cmake --build "$VOICE_HOME/whisper.cpp/build" -j"$(nproc 2>/dev/null || echo 2)" --target whisper-cli || exit 1
        cp "$VOICE_HOME/whisper.cpp/build/bin/whisper-cli" "$VOICE_HOME/bin/whisper-cli"
        WHISPER="$VOICE_HOME/bin/whisper-cli"
    fi
    if [ -z "$MODEL" ]; then
        echo "Downloading ggml-tiny.en model (~75MB, one-time)..."
        curl -fL --progress-bar -o "$VOICE_HOME/ggml-tiny.en.bin.tmp" \
            https://huggingface.co/ggerganov/whisper.cpp/resolve/main/ggml-tiny.en.bin || exit 1
        mv "$VOICE_HOME/ggml-tiny.en.bin.tmp" "$VOICE_HOME/ggml-tiny.en.bin"
        MODEL="$VOICE_HOME/ggml-tiny.en.bin"
    fi
    if [ -z "$RECORDER" ]; then
        echo "No mic recorder found:  sudo apt install -y pipewire-bin pulseaudio-utils alsa-utils" >&2
    fi
    doctor
}

record_chunk() { # wav secs
    local wav="$1" secs="$2"
    case "$RECORDER" in
        pw-record) timeout "$secs" pw-record --rate 16000 --channels 1 "$wav" >/dev/null 2>&1 || true ;;
        parecord)  timeout "$secs" parecord --rate=16000 --channels=1 --format=s16le --file-format=wav "$wav" >/dev/null 2>&1 || true ;;
        arecord)   arecord -q -d "$secs" -f S16_LE -r 16000 -c 1 "$wav" 2>/dev/null || true ;;
        ffmpeg)    ffmpeg -v error -y -f pulse -i default -t "$secs" -ar 16000 -ac 1 "$wav" >/dev/null 2>&1 || true ;;
        *) echo "dive-voice: no recorder (pw-record/parecord/arecord/ffmpeg)" >&2; return 1 ;;
    esac
    [ -s "$wav" ]
}

transcribe() { # wav -> cleaned text on stdout
    "$WHISPER" -m "$MODEL" -f "$1" --no-timestamps -nt 2>/dev/null \
        | sed -E 's/\[[^]]*\]//g; s/\([^)]*\)//g' \
        | tr '\n' ' ' | sed -E 's/  +/ /g; s/^ //; s/ $//'
}

require_ready() {
    if [ -z "$DIVE" ] || [ -z "$WHISPER" ] || [ -z "$MODEL" ] || { [ -z "$FILE" ] && [ -z "$RECORDER" ]; }; then
        doctor >&2
        echo "dive-voice: not ready. Run: dive-voice --setup" >&2
        exit 1
    fi
}

if [ "$SETUP" -eq 1 ]; then setup; exit $?; fi
if [ "$DOCTOR" -eq 1 ]; then doctor; exit $?; fi
require_ready

# Wake gate for one-shot/file transcripts (stream mode gates in
# dive_agent steer-exec --wake). Echoes the command after the phrase,
# or nothing when the phrase is absent.
wake_strip() {
    local lower
    lower="$(printf '%s' "$1" | tr '[:upper:]' '[:lower:]')"
    case "$lower" in
        "hey dive"|"ok dive"|"okay dive") printf '' ;;
        "hey dive "*|"hey dive,"*|"hey, dive "*)
            printf '%s' "$1" | sed -E 's/^[Hh]ey,? +[Dd]ive[ ,.!?]*//' ;;
        "ok dive "*|"ok dive,"*)
            printf '%s' "$1" | sed -E 's/^[Oo]k +[Dd]ive[ ,.!?]*//' ;;
        "okay dive "*|"okay dive,"*)
            printf '%s' "$1" | sed -E 's/^[Oo]kay +[Dd]ive[ ,.!?]*//' ;;
        *) printf '\x01' ;;
    esac
}

if [ -n "$FILE" ]; then
    TEXT="$(transcribe "$FILE")"
    echo "Transcript: $TEXT"
    [ -n "$TEXT" ] || exit 0
    if [ "$WAKE" -eq 1 ]; then
        CMD="$(wake_strip "$TEXT")"
        if [ "$CMD" = "$(printf '\x01')" ]; then
            echo "wake: ignored (say \"Hey Dive\" first)"
            exit 0
        fi
        [ -n "$CMD" ] || { echo "wake: \"Hey Dive\" heard, no command"; exit 0; }
        TEXT="$CMD"
    fi
    exec "$DIVE" run "${EXTRA_FLAGS[@]}" "$TEXT"
fi

WAV="$(mktemp --suffix=.wav)"
trap 'rm -f "$WAV"' EXIT INT TERM

if [ "$STREAM" -eq 1 ]; then
    if [ "$WAKE" -eq 1 ]; then
        echo "listening… say \"Hey Dive\" then a command (say 'stop' to abort, Ctrl-C to quit voice)" >&2
        EXTRA_FLAGS+=(--wake)
    else
        echo "listening… speak a command (say 'stop' to abort a task, Ctrl-C to quit voice)" >&2
    fi
    {
        last=""
        while true; do
            record_chunk "$WAV" 3 || break
            TEXT="$(transcribe "$WAV")"
            # whisper hallucinates on silence; drop empties + exact repeats
            case "$(echo "$TEXT" | tr '[:upper:]' '[:lower:]')" in
                ""|"."|"you"|"thank you."|"thanks for watching."|"[blank_audio]") continue ;;
            esac
            if [ "$TEXT" != "$last" ]; then
                echo "heard: $TEXT" >&2
                printf '%s\n' "$TEXT"
                last="$TEXT"
            fi
        done
    } | "$DIVE" steer-exec --stdin "${EXTRA_FLAGS[@]}"
    exit $?
fi

echo "listening ${SECS}s… speak now" >&2
record_chunk "$WAV" "$SECS" || { echo "dive-voice: recording failed — check mic (dive-voice --doctor)" >&2; exit 1; }
TEXT="$(transcribe "$WAV")"
echo "Transcript: $TEXT"
[ -n "$TEXT" ] || { echo "No speech detected."; exit 0; }
if [ "$WAKE" -eq 1 ]; then
    CMD="$(wake_strip "$TEXT")"
    if [ "$CMD" = "$(printf '\x01')" ]; then
        echo "wake: ignored (say \"Hey Dive\" first)"
        exit 0
    fi
    [ -n "$CMD" ] || { echo "wake: \"Hey Dive\" heard, no command"; exit 0; }
    TEXT="$CMD"
fi
exec "$DIVE" run "${EXTRA_FLAGS[@]}" "$TEXT"
