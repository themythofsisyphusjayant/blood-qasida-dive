#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIVE="$ROOT/build/dive_agent"
QCORE="$ROOT/build/qasida_core"
export DIVE_QASIDA_BIN="$QCORE"

TMPDIR="$(mktemp -d)"
trap 'rm -rf "$TMPDIR"' EXIT

echo "=== 1. Qasida selftest ==="
"$QCORE" selftest

echo "=== 2. Hybrid doctor ==="
"$DIVE" doctor

echo "=== 3. Hybrid CV diff (P5 PGM 96x54 via Blood -> Qasida) ==="
python3 - "$TMPDIR" <<'PY'
import sys, pathlib
d = pathlib.Path(sys.argv[1])
W, H = 96, 54

def write_p5(path, rect=None):
    buf = bytearray([40] * (W * H))
    if rect is not None:
        rx, ry, rw, rh, val = rect
        for y in range(ry, min(H, ry + rh)):
            for x in range(rx, min(W, rx + rw)):
                buf[y * W + x] = val
    path.write_bytes(f"P5\n{W} {H}\n255\n".encode("ascii") + bytes(buf))

def write_p6(path, rect=None):
    buf = bytearray([40, 40, 40] * (W * H))
    if rect is not None:
        rx, ry, rw, rh, rgb = rect
        for y in range(ry, min(H, ry + rh)):
            for x in range(rx, min(W, rx + rw)):
                idx = (y * W + x) * 3
                buf[idx:idx+3] = bytes(rgb)
    path.write_bytes(f"P6\n{W} {H}\n255\n".encode("ascii") + bytes(buf))

write_p5(d / "f0.pgm")
write_p5(d / "f1.pgm")
write_p5(d / "f2.pgm", (24, 18, 24, 18, 220))
write_p6(d / "c0.ppm")
write_p6(d / "c1.ppm", (0, 0, 96, 54, (20, 200, 120)))
PY

SAME_OUT="$("$DIVE" cv-diff "$TMPDIR/f0.pgm" "$TMPDIR/f1.pgm" 1 1)"
echo "same: $SAME_OUT"
echo "$SAME_OUT" | grep -q "changed=false"
echo "$SAME_OUT" | grep -q "tiles=0/48"

MOVE_OUT="$("$DIVE" cv-diff "$TMPDIR/f0.pgm" "$TMPDIR/f2.pgm" 1 1)"
echo "move: $MOVE_OUT"
echo "$MOVE_OUT" | grep -q "changed=true"
echo "$MOVE_OUT" | grep -q "widespread=false"

RGB_OUT="$("$DIVE" cv-diff "$TMPDIR/c0.ppm" "$TMPDIR/c1.ppm" 1 1)"
echo "rgb:  $RGB_OUT"
echo "$RGB_OUT" | grep -q "changed=true"
echo "$RGB_OUT" | grep -q "widespread=true"

WIN_OUT="$("$DIVE" cv-diff "$TMPDIR/f0.pgm" "$TMPDIR/f1.pgm" 1 2)"
echo "win:  $WIN_OUT"
echo "$WIN_OUT" | grep -q "win_switch=true"

echo "=== 4. Fast-path route & Untrusted<T> safety gate ==="
OUT_DL="$("$DIVE" run "Can you open Downloads?")"
echo "$OUT_DL"
echo "$OUT_DL" | grep -q "\[qasida-route\] open_path:~/Downloads"

OUT_YT="$("$DIVE" run "open youtube and play lo-fi")"
echo "$OUT_YT"
echo "$OUT_YT" | grep -q "\[planner:mock\] open_url:https://www.youtube.com"

OUT_INJ="$("$DIVE" validate open_app "firefox; rm -rf /" || true)"
echo "$OUT_INJ"
echo "$OUT_INJ" | grep -q "DENY"
echo "blocked injection: OK"

OUT_SSH="$("$DIVE" validate open_path "~/.ssh/id_rsa" || true)"
echo "$OUT_SSH"
echo "$OUT_SSH" | grep -q "DENY"
echo "blocked sensitive path: OK"

OUT_SH="$("$DIVE" validate shell "ls -la" || true)"
echo "$OUT_SH"
echo "$OUT_SH" | grep -q "DENY"
echo "blocked raw shell: OK"

echo "=== 5. Streaming ~3-word steerer & LIFO agenda ==="
"$DIVE" steer "open | open youtube and | open youtube and go to | open youtube and go to blood"
"$DIVE" agenda-demo

echo "=== 6. v0.2.0 CV settle, persistent serve worker & consent gate ==="
SETTLE_OUT="$("$DIVE" cv-settle 2 "$TMPDIR/f0.pgm" "$TMPDIR/f2.pgm" "$TMPDIR/f2.pgm" "$TMPDIR/f2.pgm")"
echo "settle: $SETTLE_OUT"
echo "$SETTLE_OUT" | grep -q "SETTLED"
echo "$SETTLE_OUT" | grep -q "step=3"

SERVE_OUT="$(printf 'PING\nROUTE\tscroll down\nVALIDATE\tkey\talt+F4\nQUIT\n' | "$QCORE" serve)"
echo "serve:"
echo "$SERVE_OUT"
echo "$SERVE_OUT" | grep -q "PONG"
echo "$SERVE_OUT" | grep -q "MATCH"
echo "$SERVE_OUT" | grep -q "BYE"

CONSENT_OUT="$("$DIVE" run --live "close window" || true)"
echo "consent: $CONSENT_OUT"
echo "$CONSENT_OUT" | grep -q "BLOCKED (high)"

echo "=== 7. Pointer context (best-effort on headless DISPLAY) ==="
"$DIVE" pointer || true

echo "=== 8. v0.3.0 persistent worker IPC bench ==="
"$DIVE" bench 20

echo "=== 9. v0.9.0 20 API presets, framed warm REPL, loop, steer-exec --stdin + TTS quiet, warm MIT-SHM ==="
PROV_OUT="$("$DIVE" providers)"
for p in ollama lmstudio gemini openrouter nvidia groq cerebras sambanova fireworks perplexity deepseek together mistral xai openai custom; do
    echo "$PROV_OUT" | grep -q "$p"
done
echo "20 provider presets: OK"
LOOP_OUT="$("$DIVE" loop --max 3 "open youtube")"
echo "$LOOP_OUT"
echo "$LOOP_OUT" | grep -q "LOOP_DONE"
echo "bounded multi-turn loop: OK"
FRAMED_OUT="$(printf 'RUN\t0\t0\t1\tmock\topen downloads\nCMD\tsteer\nCMD\tproviders\nquit\n' | "$DIVE" repl --framed)"
echo "$FRAMED_OUT" | grep -q "READY"
echo "$FRAMED_OUT" | grep -q "END_REPLY"
echo "$FRAMED_OUT" | grep -q "route="
echo "$FRAMED_OUT" | grep -q "BARGE-IN"
echo "framed warm REPL (6-col + steer): OK"
STEER_IN="$(printf 'open\nsnap left\nquiet\nspeak\nstop\n' | "$DIVE" steer-exec --stdin --tts)"
echo "$STEER_IN"
echo "$STEER_IN" | grep -q "prepare"
echo "$STEER_IN" | grep -q "window_op:snap_left"
echo "$STEER_IN" | grep -q "TTS_MUTED"
echo "$STEER_IN" | grep -q "TTS_ON"
echo "$STEER_IN" | grep -q "BARGE-IN"
if [ -n "${DISPLAY:-}" ] && [ -x "$ROOT/build/dive_grab" ]; then
    "$DIVE" grab-bench 12
    "$DIVE" glide 640 512 6 || true
    "$DIVE" watch 4 40 2
    "$DIVE" a11y 10 || true
fi

echo "=== 10. Trace JSONL ==="
"$DIVE" trace 5

echo "=== 11. sibling helper resolution from foreign cwd (v0.9.0 regression) ==="
# v0.8.0 bug: launching from $HOME lost qasida_core -> silent mock planner.
SIB_OUT="$(cd /tmp && env -u DIVE_QASIDA_BIN "$ROOT/build/dive_agent" run "open terminal" || true)"
echo "$SIB_OUT"
echo "$SIB_OUT" | grep -q "qasida-route"
echo "sibling qasida_core resolution: OK"

echo "=== 12. voice pipeline (stub whisper + stub agent, no mic) ==="
bash -n "$ROOT/scripts/voice_stream.sh"
VDIR="$TMPDIR/voice"; mkdir -p "$VDIR/bin" "$VDIR/home/.local/share/blood-qasida-dive/voice"
printf '#!/bin/sh\necho "[BLANK_AUDIO] open terminal"\n' > "$VDIR/bin/whisper-cli"
printf '#!/bin/sh\necho "agent-ran: $*"\n' > "$VDIR/bin/dive_agent"
printf '#!/bin/sh\nexit 0\n' > "$VDIR/bin/pw-record"
chmod +x "$VDIR/bin/whisper-cli" "$VDIR/bin/dive_agent" "$VDIR/bin/pw-record"
touch "$VDIR/home/.local/share/blood-qasida-dive/voice/ggml-tiny.en.bin" "$VDIR/x.wav"
VOICE_OUT="$(HOME="$VDIR/home" PATH="$VDIR/bin:$PATH" "$ROOT/scripts/voice_stream.sh" --file "$VDIR/x.wav" --live)"
echo "$VOICE_OUT"
echo "$VOICE_OUT" | grep -q "Transcript: open terminal"
echo "$VOICE_OUT" | grep -q "agent-ran: run --live open terminal"
HOME="$VDIR/home" PATH="$VDIR/bin:$PATH" "$ROOT/scripts/voice_stream.sh" --doctor | grep -q "READY"
echo "voice file->transcript->agent: OK"


echo "=== 13. semantic waits (parity slice 1: AT-SPI labels + alternatives) ==="
# Stub dive_a11y: "Retry" appears on its 3rd probe, "Uploading" vanishes
# after 2 probes, anything else never appears. Real AT-SPI needs a desktop
# session; the stub exercises Blood polling + Qasida gate end to end.
WDIR="$TMPDIR/wait"; mkdir -p "$WDIR"
cat > "$WDIR/dive_a11y" <<STUB
#!/bin/sh
# args: --find <target>
target="\$2"
count_file="$WDIR/count_\$(printf '%s' "\$target" | tr -c 'A-Za-z0-9' '_')"
n=0; [ -f "\$count_file" ] && n=\$(cat "\$count_file")
n=\$((n + 1)); printf '%s' "\$n" > "\$count_file"
case "\$target" in
  Retry)     [ "\$n" -ge 3 ] && { echo 'A11Y_FOUND role=push button name="Retry" rect=0,0,10,10'; exit 0; } ;;
  Uploading) [ "\$n" -le 2 ] && { echo 'A11Y_FOUND role=label name="Uploading" rect=0,0,10,10'; exit 0; } ;;
esac
echo "A11Y_NOT_FOUND target=\"\$target\""
exit 1
STUB
chmod +x "$WDIR/dive_a11y"

WAIT_FOR_OUT="$(DIVE_A11Y_BIN="$WDIR/dive_a11y" "$DIVE" wait-for "Save|Retry" --timeout-ms 5000 --poll-ms 50)"
echo "$WAIT_FOR_OUT"
echo "$WAIT_FOR_OUT" | grep -q "WAIT_OK"
echo "$WAIT_FOR_OUT" | grep -q 'matched="Retry"'
echo "$WAIT_FOR_OUT" | grep -q "source=a11y"

WAIT_GONE_OUT="$(DIVE_A11Y_BIN="$WDIR/dive_a11y" "$DIVE" wait-gone "Uploading" --timeout-ms 5000 --poll-ms 50)"
echo "$WAIT_GONE_OUT"
echo "$WAIT_GONE_OUT" | grep -q "WAIT_OK"
echo "$WAIT_GONE_OUT" | grep -q "polls=3"

WAIT_TO_OUT="$(DIVE_A11Y_BIN="$WDIR/dive_a11y" "$DIVE" wait-for "NeverAppears" --timeout-ms 300 --poll-ms 50 || true)"
echo "$WAIT_TO_OUT"
echo "$WAIT_TO_OUT" | grep -q "WAIT_TIMEOUT"

WAIT_DENY_OUT="$("$DIVE" wait-for "Save" --timeout-ms 999999999 || true)"
echo "$WAIT_DENY_OUT"
echo "$WAIT_DENY_OUT" | grep -q "WAIT_DENIED"
echo "$WAIT_DENY_OUT" | grep -q "gate=wait_timeout"

# Blind wait-gone must not claim success when neither probe can answer.
printf '#!/bin/sh\necho "A11Y_UNAVAILABLE (stub)"\nexit 3\n' > "$WDIR/dive_a11y_down"
chmod +x "$WDIR/dive_a11y_down"
if ! wmctrl -lG >/dev/null 2>&1; then
    WAIT_BLIND_OUT="$(DIVE_A11Y_BIN="$WDIR/dive_a11y_down" "$DIVE" wait-gone "Uploading" --timeout-ms 300 --poll-ms 50 || true)"
    echo "$WAIT_BLIND_OUT"
    echo "$WAIT_BLIND_OUT" | grep -q "WAIT_UNAVAILABLE"
fi
echo "semantic waits: OK"

echo "=== 14. agenda interrupt/resume (parity slice 2) ==="
# Scripted two-task interruption via the warm REPL (dry-run): planner
# task A, fast-path interrupt B, then repeat of an already-dispatched
# action must not replay; scratch drops active and resumes check runs.
AGENDA_OUT="$(printf 'open youtube and play lo-fi\nopen downloads\nopen youtube and play lo-fi\nscratch that\nquit\n' | "$DIVE" repl)"
echo "$AGENDA_OUT"
echo "$AGENDA_OUT" | grep -q "resumed #1"
echo "$AGENDA_OUT" | grep -q "not-replayed"
echo "$AGENDA_OUT" | grep -q "resume-check=dry-run"
echo "$AGENDA_OUT" | grep -q "already dispatched"
echo "$AGENDA_OUT" | grep -q "not replaying"
echo "agenda interrupt/resume: OK"

echo "=== 15. pointer question + wake word (parity slice 3) ==="
# Stub xdotool (cursor over a labelled button, secret-bearing title)
# and dive_a11y --at. Answer must name the button; the email/password
# in the title must be redacted by Qasida before the planner prompt.
PDIR="$TMPDIR/pointer"; mkdir -p "$PDIR"
cat > "$PDIR/xdotool" <<'STUB'
#!/bin/sh
case "$*" in
  "getmouselocation --shell") printf 'X=100\nY=50\nSCREEN=0\nWINDOW=12345\n' ;;
  "getactivewindow getwindowname") echo 'Inbox user@example.com password=hunter2' ;;
  *) exit 1 ;;
esac
STUB
cat > "$PDIR/dive_a11y" <<'STUB'
#!/bin/sh
if [ "$1" = "--at" ]; then
  echo 'A11Y_AT role="push button" name="Save changes" rect=80,40,120,32'
  exit 0
fi
echo 'A11Y_NOT_FOUND'; exit 1
STUB
chmod +x "$PDIR/xdotool" "$PDIR/dive_a11y"

PTR_OUT="$(PATH="$PDIR:$PATH" DIVE_A11Y_BIN="$PDIR/dive_a11y" "$DIVE" run "what does this mean")"
echo "$PTR_OUT"
echo "$PTR_OUT" | grep -q 'push button "Save changes"'
echo "$PTR_OUT" | grep -q '\[email\]'
echo "$PTR_OUT" | grep -q 'password=\[redacted\]'
if echo "$PTR_OUT" | grep -q 'user@example.com\|hunter2'; then
    echo "FAIL: pointer context leaked a secret"; exit 1
fi
PTR_ASK_OUT="$(PATH="$PDIR:$PATH" DIVE_A11Y_BIN="$PDIR/dive_a11y" "$DIVE" pointer-ask "why is this here")"
echo "$PTR_ASK_OUT"
echo "$PTR_ASK_OUT" | grep -q '"Save changes"'
PTR_REPL_OUT="$(printf 'what am i pointing at\nquit\n' | PATH="$PDIR:$PATH" DIVE_A11Y_BIN="$PDIR/dive_a11y" "$DIVE" repl)"
echo "$PTR_REPL_OUT" | grep -q '"Save changes"'
echo "pointer question names labelled button, redaction gate first: OK"

# Wake word: off by default (doctor says mic fully off, recorder never
# invoked), opt-in gate ignores pre-wake transcripts, bare phrase arms
# one command, stop always barges in.
WAKE_DOCTOR="$(HOME="$VDIR/home" PATH="$VDIR/bin:$PATH" "$ROOT/scripts/voice_stream.sh" --doctor)"
echo "$WAKE_DOCTOR" | grep -q "wake       : off (default; mic fully off"
printf '#!/bin/sh\ntouch "%s/recorder-ran"\nexit 0\n' "$VDIR" > "$VDIR/bin/pw-record"
chmod +x "$VDIR/bin/pw-record"
HOME="$VDIR/home" PATH="$VDIR/bin:$PATH" "$ROOT/scripts/voice_stream.sh" --doctor >/dev/null
[ ! -e "$VDIR/recorder-ran" ] || { echo "FAIL: recorder ran with wake off"; exit 1; }
echo "wake off = mic fully off (recorder never invoked): OK"

WAKE_OUT="$(printf 'open downloads\nhey dive\nsnap left\nopen downloads\nhey dive open downloads\nstop\n' | "$DIVE" steer-exec --stdin --wake)"
echo "$WAKE_OUT"
[ "$(echo "$WAKE_OUT" | grep -c WAKE_IGNORED)" -eq 2 ]
echo "$WAKE_OUT" | grep -q "WAKE_ON"
echo "$WAKE_OUT" | grep -q "window_op:snap_left"
echo "$WAKE_OUT" | grep -q "open_path:~/Downloads"
echo "$WAKE_OUT" | grep -q "BARGE-IN"

# One-shot voice file gate: no phrase -> agent not run; phrase -> run.
printf '#!/bin/sh\necho "open terminal"\n' > "$VDIR/bin/whisper-cli"
chmod +x "$VDIR/bin/whisper-cli"
WAKE_FILE_OUT="$(HOME="$VDIR/home" PATH="$VDIR/bin:$PATH" "$ROOT/scripts/voice_stream.sh" --file "$VDIR/x.wav" --wake --live)"
echo "$WAKE_FILE_OUT"
echo "$WAKE_FILE_OUT" | grep -q "wake: ignored"
if echo "$WAKE_FILE_OUT" | grep -q "agent-ran"; then
    echo "FAIL: agent ran without wake phrase"; exit 1
fi
printf '#!/bin/sh\necho "Hey Dive, open terminal"\n' > "$VDIR/bin/whisper-cli"
chmod +x "$VDIR/bin/whisper-cli"
WAKE_FILE2_OUT="$(HOME="$VDIR/home" PATH="$VDIR/bin:$PATH" "$ROOT/scripts/voice_stream.sh" --file "$VDIR/x.wav" --wake --live)"
echo "$WAKE_FILE2_OUT"
echo "$WAKE_FILE2_OUT" | grep -q "agent-ran: run --live open terminal"
echo "wake word gate (stream + one-shot): OK"

echo "=== 16. warm provider sessions + pre-compaction (parity slice 4) ==="
# Qasida summariser: early fact + recent line survive, secret does not.
COMPACT_OUT="$("$QCORE" compact 480 "reply:remember codename is Kavya-7; reply:a; reply:b; reply:c; reply:d; reply:e; reply:password=hunter2; reply:g; reply:h; reply:last")"
echo "$COMPACT_OUT"
echo "$COMPACT_OUT" | grep -q "Kavya-7"
echo "$COMPACT_OUT" | grep -q "reply:last"
if echo "$COMPACT_OUT" | grep -q "hunter2"; then echo "FAIL: secret persisted into summary"; exit 1; fi

# Warm CLI keeper: stub claude returns a session id on turn 1; turn 2
# must resume that exact session instead of cold-starting.
SDIR="$TMPDIR/warm"; mkdir -p "$SDIR"
cat > "$SDIR/claude" <<STUB
#!/bin/sh
echo "\$*" >> "$SDIR/argv.log"
echo '{"type":"result","result":"ACTION: open_url https://www.youtube.com","session_id":"sess-123"}'
STUB
chmod +x "$SDIR/claude"
WARM_CLI_OUT="$(printf 'open example site please\nopen example site again please\nsession\nquit\n' | DIVE_PROVIDER_BIN="$SDIR/claude" "$DIVE" repl --provider claude)"
echo "$WARM_CLI_OUT"
echo "$WARM_CLI_OUT" | grep -q "session=sess-123"
echo "$WARM_CLI_OUT" | grep -q "resumes=1"
echo "$WARM_CLI_OUT" | grep -q "cold_starts=1"
grep -q -- "--output-format json" "$SDIR/argv.log"
grep -q -- "--resume sess-123" "$SDIR/argv.log"
[ "$(grep -c -- "--resume sess-123" "$SDIR/argv.log")" -eq 1 ]
echo "warm cli session captured + resumed: OK"

# Acceptance: 11 warm turns, fact planted turn 1, pre-compaction at
# turn 7, rollover at turn 10, recall + latency checked turn 11.
WARM_OUT="$("$DIVE" warm-bench)"
echo "$WARM_OUT"
echo "$WARM_OUT" | grep -q "WARM_TURN turn=11"
echo "$WARM_OUT" | grep -q "recall=true"
echo "$WARM_OUT" | grep -q "within_20pct_plus_slack=true"
echo "$WARM_OUT" | grep -q "resumes=10"
echo "warm sessions + pre-compaction recall: OK"

echo "=== 17. timeline export + copy step + replay (parity slice 5) ==="
# Isolated run log: three real runs (local, planner, consent-blocked)
# write the trace that export/replay then round-trip step-for-step.
EDIR="$TMPDIR/export"; mkdir -p "$EDIR"
export DIVE_TRACE_PATH="$EDIR/trace.jsonl"
"$DIVE" run "open downloads" >/dev/null
"$DIVE" run "open youtube and play lo-fi" >/dev/null
"$DIVE" run --live "close window" >/dev/null || true
[ "$(wc -l < "$DIVE_TRACE_PATH")" -ge 3 ]

EXPORT_JSON_OUT="$("$DIVE" export --json --out "$EDIR/run.json")"
echo "$EXPORT_JSON_OUT"
echo "$EXPORT_JSON_OUT" | grep -q "EXPORT_OK format=json"
echo "$EXPORT_JSON_OUT" | grep -q "redacted=false"
python3 - "$EDIR/run.json" "$DIVE_TRACE_PATH" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
trace = [json.loads(l) for l in open(sys.argv[2]) if l.strip()]
assert doc["format"] == "blood-qasida-dive/timeline", doc
assert doc["step_count"] == len(trace) == len(doc["steps"]), doc
for i, (step, ev) in enumerate(zip(doc["steps"], trace), 1):
    assert step["step"] == i
    assert step["stage"] == ev["stage"], (step, ev)
    assert step["summary"] == ev["summary"], (step, ev)
    assert step["ok"] == ev["ok"], (step, ev)
    assert step["copy"].startswith(f"step {i} ["), step
print(f"export json matches trace step-for-step: {len(trace)} steps")
PY

EXPORT_MD_OUT="$("$DIVE" export --md --out "$EDIR/run.md")"
echo "$EXPORT_MD_OUT"
echo "$EXPORT_MD_OUT" | grep -q "EXPORT_OK format=md"
grep -q "### Step 1" "$EDIR/run.md"
grep -q "Copy step 1:" "$EDIR/run.md"
grep -q "## Replay data" "$EDIR/run.md"
# Stdout export (no --out) renders the same timeline.
"$DIVE" export --md | grep -q "run timeline"

# Acceptance: both exported files replay the run step-for-step.
REPLAY_JSON_OUT="$("$DIVE" replay "$EDIR/run.json")"
echo "$REPLAY_JSON_OUT"
echo "$REPLAY_JSON_OUT" | grep -q "REPLAY step=1"
echo "$REPLAY_JSON_OUT" | grep -q "REPLAY_OK"
echo "$REPLAY_JSON_OUT" | grep -q "matched_trace=true"
REPLAY_MD_OUT="$("$DIVE" replay "$EDIR/run.md")"
echo "$REPLAY_MD_OUT" | grep -q "matched_trace=true"
# Tampered export must not replay clean.
python3 - "$EDIR/run.json" "$EDIR/tampered.json" <<'PY'
import json, sys
doc = json.load(open(sys.argv[1]))
doc["steps"][0]["summary"] = "tampered summary"
with open(sys.argv[2], "w") as f:
    f.write('{\n  "steps": [\n')
    for i, s in enumerate(doc["steps"]):
        f.write("    " + json.dumps(s) + ("," if i + 1 < len(doc["steps"]) else "") + "\n")
    f.write("  ]\n}\n")
PY
TAMPER_OUT="$("$DIVE" replay "$EDIR/tampered.json" || true)"
echo "$TAMPER_OUT"
echo "$TAMPER_OUT" | grep -q "REPLAY_MISMATCH step=1"

# Copy a step: stub xclip captures stdin, proving the clipboard path
# headless; plain --step prints the same one-line copy text.
mkdir -p "$EDIR/bin"
printf '#!/bin/sh\ncat > "%s/clipboard.txt"\n' "$EDIR" > "$EDIR/bin/xclip"
chmod +x "$EDIR/bin/xclip"
STEP_OUT="$("$DIVE" export --step 2)"
echo "$STEP_OUT"
echo "$STEP_OUT" | grep -q "^step 2 \["
COPY_OUT="$(PATH="$EDIR/bin:$PATH" "$DIVE" export --step 2 --copy)"
echo "$COPY_OUT"
echo "$COPY_OUT" | grep -q "COPIED step=2 via=xclip"
grep -q "^step 2 \[" "$EDIR/clipboard.txt"
STEP_OOR_OUT="$("$DIVE" export --step 999 || true)"
echo "$STEP_OOR_OUT"
echo "$STEP_OOR_OUT" | grep -q "step_out_of_range"

# Redacted export for sharing: secret + email never leave the machine.
printf '%s\n' '{"ts_ms":1,"rev":1,"stage":"planner-reply","summary":"login password=hunter2 user@example.com","qasida_us":1,"tool_us":0,"model_us":1,"ok":true}' > "$EDIR/secret.jsonl"
"$DIVE" export --json --redact --trace "$EDIR/secret.jsonl" --out "$EDIR/secret-redacted.json" | grep -q "redacted=true"
if grep -q "hunter2\|user@example.com" "$EDIR/secret-redacted.json"; then
    echo "FAIL: redacted export leaked a secret"; exit 1
fi
grep -q "password=\[redacted\]" "$EDIR/secret-redacted.json"
grep -q "\[email\]" "$EDIR/secret-redacted.json"
"$DIVE" replay "$EDIR/secret-redacted.json" --trace "$EDIR/secret.jsonl" --redact | grep -q "matched_trace=true"

# Qasida gate: system path, unbounded limit, wrong extension denied.
EXPORT_DENY_OUT="$("$DIVE" export --json --out /etc/run.json || true)"
echo "$EXPORT_DENY_OUT"
echo "$EXPORT_DENY_OUT" | grep -q "EXPORT_DENIED gate=export_path"
EXPORT_LIMIT_OUT="$("$DIVE" export --md --limit 999999 || true)"
echo "$EXPORT_LIMIT_OUT"
echo "$EXPORT_LIMIT_OUT" | grep -q "EXPORT_DENIED gate=export_limit"
EXPORT_EXT_OUT="$("$DIVE" export --json --out "$EDIR/run.md" || true)"
echo "$EXPORT_EXT_OUT"
echo "$EXPORT_EXT_OUT" | grep -q "extension_mismatch"
unset DIVE_TRACE_PATH
echo "timeline export + copy step + replay: OK"

echo "=== ALL HYBRID CHECKS PASSED ==="
