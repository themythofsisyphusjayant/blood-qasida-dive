# Setup Guide (Linux Mint 22 Xfce / Ubuntu 24.04 X11)

## Option 1 — Install Prebuilt `.deb` (Recommended)

Download `blood-qasida-dive_0.9.1_amd64.deb` and `SHA256SUMS.txt` from [GitHub Releases](https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/latest), then:

```bash
sha256sum -c --ignore-missing SHA256SUMS.txt
sudo apt install ./blood-qasida-dive_0.9.1_amd64.deb
sudo apt install -y wmctrl scrot xfce4-terminal mousepad pulseaudio-utils playerctl
dive_agent doctor
dive_agent providers
dive-hotkey &
```

As of **v0.9.1**, `dive_agent` automatically resolves `qasida_core`, `dive_grab`, and `dive_a11y` from `$DIVE_QASIDA_BIN`, `./build/`, `/usr/local/bin/`, or `$PATH` — zero environment variables required after `.deb` installation.

## Option 2 — Build From Source

```bash
# 1. System dependencies
sudo apt update
sudo apt install -y git clang gcc pkg-config dpkg-dev curl python3 python3-venv \
    libgtk-3-dev libx11-dev libxext-dev libatspi2.0-dev \
    xdotool wmctrl xdg-utils scrot

# 2. Blood 0.0.28
curl -fsSL https://blood-lang.org/install.sh | sh
export PATH="$HOME/.blood/bin:$PATH"

# 3. Qasida 3.0.1
python3 -m venv "$HOME/.venv/qasida"
"$HOME/.venv/qasida/bin/pip" install --upgrade pip qasida==3.0.1
export PATH="$HOME/.venv/qasida/bin:$PATH"

# 4. Build, verify & install
git clone https://github.com/themythofsisyphusjayant/blood-qasida-dive.git
cd blood-qasida-dive
make all
make verify
make deb
sudo apt install ./dist/blood-qasida-dive_0.9.1_amd64.deb
```

## Running the Native Dynamic Notch HUD (`dive_ui`)

```bash
dive-hotkey           # toggle running notch via SIGUSR1, or launch expanded drawer
dive_ui --orb         # tiny floating mini avatar pill
dive_ui --notch       # compact top-center pill
dive_ui --acting --goal "Draw a house" --caption "Drawing roof"
dive_ui --expanded    # full 840px drawer (Verify toggle, 8 chips, 20 providers)
pkill -USR1 -x dive_ui
```

Bind `/usr/local/bin/dive-hotkey` to `Super+Space` in **Xfce Settings → Keyboard → Application Shortcuts** (works seamlessly alongside `mint-blood-suite`).

## Connecting an AI Provider (20 Presets)

By default `dive_agent` uses the offline `mock` planner so every command works with zero keys. Export either `DIVE_API_KEY` or the provider's native env var (e.g. `GEMINI_API_KEY`, `OPENROUTER_API_KEY`, `NVIDIA_API_KEY`, `FIREWORKS_API_KEY`, `PERPLEXITY_API_KEY`, `GROQ_API_KEY`, `CEREBRAS_API_KEY`, `DEEPSEEK_API_KEY`, `MISTRAL_API_KEY`, `XAI_API_KEY`, `OPENAI_API_KEY`):

```bash
export GEMINI_API_KEY="your-key"
dive_agent run --provider gemini "open downloads"

export OPENROUTER_API_KEY="your-key"
dive_agent loop --max 4 --provider openrouter "open youtube"

export NVIDIA_API_KEY="your-key"
dive_agent run --provider nvidia "open github"

# Local offline (no key needed)
dive_agent repl --live --yes --verify --provider ollama
dive_agent repl --live --yes --verify --provider lmstudio

# Local CLI agents
export DIVE_PROVIDER=opencode   # or: claude | codex
```

Run `dive_agent providers` to view all 20 endpoints, default models, timeout guards, and key detection status.

## Voice (mic → whisper.cpp, local)

```bash
dive-voice --setup           # one-time: build whisper.cpp + tiny.en model
dive-voice --doctor          # verify mic recorder + whisper + model
dive-voice --stream --live   # or tap mic in the notch / alt+shift+space
```

Wake word **"Hey Dive"** is off by default: the mic is fully off until
you tap mic, press the hotkey, or start `--stream`. Opt in with
`dive-voice --wake --stream --live` (or `DIVE_WAKE=1`): transcripts are
ignored until the phrase, a bare "Hey Dive" arms one command, and
stop/hold/quiet always barge in. Point at a control and ask
`dive_agent pointer-ask "what does this mean"` (or say it in voice):
the element label reaches the planner only after Qasida redaction.

Warm provider sessions: with `--provider claude|codex|opencode` the
repl/loop captures the CLI session id on the first planner turn and
resumes that same session on later turns instead of cold-starting.
Context is pre-compacted at turn 7 of 10 by `qasida_core compact`
(bounded, redacted summary; early facts kept) and swapped in at
rollover. Type `session` in the repl to inspect keeper state, or run
`dive_agent warm-bench` for the 11-turn recall/latency acceptance.
`DIVE_PROVIDER_BIN` overrides the CLI binary path if needed.

Timeline export turns the run log (`~/.cache/blood-qasida-dive/trace.jsonl`,
override with `DIVE_TRACE_PATH`) into a shareable record:
`dive_agent export --md --out run-timeline.md` or `--json`, optionally
`--limit N` for the last N steps. `dive_agent export --step 3 --copy`
puts one step on the clipboard (xclip/xsel/wl-copy; the copy text is
printed either way). `dive_agent replay run-timeline.md` re-reads an
exported file and compares it against the run log step-for-step.
Exports are faithful by default, so treat them as private; add
`--redact` before sharing to run summaries through the Qasida
redaction gate (emails/tokens/OTPs out), and pass the same
`--limit`/`--redact` flags to `replay` when comparing a redacted or
limited export.

Bind `dive-hotkey --voice` to `Alt+Shift+Space` in Xfce Keyboard settings
for global voice steering (`Alt+Space` = toggle notch). If doctor says no
recorder: `sudo apt install -y pipewire-bin pulseaudio-utils alsa-utils`,
and check the default mic in Sound settings / `pactl get-default-source`.

## Troubleshooting

- **`BLOCKED (high)`**: Expected under `--live` for `type`, `click`, `alt+F4`, `ctrl+w`. Pass `--yes` only after verifying the target window.
- **`POINTER unavailable`**: Ensure `DISPLAY` is set (X11 session) and `xdotool` is installed.
- **`A11Y_UNAVAILABLE`**: Normal on minimal X11/headless sessions without `at-spi2-core` running; `dive_agent` falls back cleanly to `wmctrl` window trees.
- **`stall_guard: <provider> timed out`**: Provider exceeded its fast timeout guard (6–15s); switch to `cerebras`/`groq`/`ollama` or check network/API key.
- **Uninstall:** `sudo apt remove blood-qasida-dive`
