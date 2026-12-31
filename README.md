# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)
[![Release](https://img.shields.io/github/v/release/themythofsisyphusjayant/blood-qasida-dive)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/latest)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)

A voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) and OpenAI Skydive / Muse, rebuilt natively in **[Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)**.

- **Total 5-binary native footprint:** **~1.6 MB** (`dive_agent`, `dive_ui` Cairo/GTK3 Notch HUD, `qasida_core`, `dive_grab` warm MIT-SHM daemon, `dive_a11y` AT-SPI2 bridge)
- **Zero-config `.deb` install:** auto-discovers `qasida_core`, `dive_grab`, and `dive_a11y` from `$PATH` or `/usr/local/bin` from **any** directory
- **Warm MIT-SHM frame capture (`GrabWorker`):** **`2.2 ms/frame`** (`3.8×` faster than spawn-per-frame) + **`368–395 µs`** Qasida Sobel CV diff (**`~2.4 ms` total**)
- **20 Built-in API & Local Providers:** `mock`, `ollama`, `lmstudio`, **`gemini`**, **`openrouter`**, **`nvidia`**, **`fireworks`**, **`perplexity`**, `groq`, `cerebras`, `sambanova`, `deepseek`, `together`, `mistral`, `xai`, `openai`, `custom`, plus local CLIs (`opencode`, `claude`, `codex`)
- **Warm provider sessions + pre-compaction:** CLI providers (`claude`/`codex`/`opencode`) capture their session id on turn 1 and resume it after (`--resume` / `exec resume` / `--session`); at turn 7 of 10 the Qasida summariser pre-computes a bounded, redacted context summary that swaps in at rollover, so early facts survive at turn-1 prompt size
- **Bounded multi-turn loop & streaming voice:** `dive_agent loop` + `dive_agent steer-exec --stdin --tts` with instant `quiet`/`shush` TTS silence and `stop`/`hold` barge-in
- **Static discipline:** zero external Blood dependencies, **`0 lint findings`** on `blood lint`, **`21/21`** Blood tests, **`44/44`** Qasida selftest checks

> **Docs:** [SETUP_GUIDE.md](SETUP_GUIDE.md) · [SECURITY_NOTE.md](SECURITY_NOTE.md) · [CONTRIBUTING.md](CONTRIBUTING.md) · [Latest Release](https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/latest)

---

## live dynamic notch — glass design refresh

one hero surface. orb, waveform, status, one input, one mic.
everything else lives behind **⋯**.

the look borrows from [blood-lang.org](https://blood-lang.org):
obsidian `#09090a`, bone ink `#f4f1ee`, warm grey, hairline borders,
lowercase mono labels, and crimson `#dc1f3a` used rarely — stop,
errors, the caret. over that, macos glass: translucent frosted
surfaces, vibrancy ribbon, 24px radii, top-edge highlight, soft
shadow. true backdrop blur comes from your compositor (picom /
xfce compositor); without one, layered translucency still reads
as frosted glass.

- **states, one colour + one word each:** idle · listening (teal) ·
  thinking (violet, shimmer) · acting (blue) · done (green) ·
  blocked (amber) · error (crimson). never colour alone.
- **motion:** spring expand/collapse, reactive waveform,
  thinking shimmer. `DIVE_REDUCED_MOTION=1` (or gtk animations
  off) makes it still.
- **timeline as story cards:** route › endorse › exec › watch,
  with ✓ / ! / × glyphs and timings — not log text.
- **empty state:** three steps, one-tap `start offline · mock`,
  or `choose provider` (20 presets, behind ⋯ with live/--yes/
  verify and the quick tools).
- **keyboard first:** `alt+space` expand/collapse · `enter` send ·
  `esc` stop or collapse · `ctrl+q` quit. bind `dive-hotkey`
  to alt+space in your wm for the global toggle.
- **accessible:** named controls with tooltips, visible focus
  rings, 32–48px targets, high-contrast bone-on-obsidian text.
- rendered in **blood 0.0.28 + cairo/gtk3 ffi** (`dive_ui`),
  safety and routing in **qasida 3.0.1** — other languages only
  where the platform demands it (c gtk glue, shell packaging).

| hero surface | tools behind ⋯ |
|---|---|
| ![hero surface](docs/screenshots/notch-v09-expanded.png) | ![tools drawer](docs/screenshots/notch-v09-tools.png) |

| acting island | provider dropdown |
|---|---|
| ![acting island](docs/screenshots/notch-v09-acting.png) | ![provider dropdown](docs/screenshots/notch-v07-providers.png) |

---


> **Not working / mock planner answers everything?** You are on v0.8.0 or
> `qasida_core` is missing beside `dive_agent`. Upgrade to **v0.9.0+**
> (`.deb` below), keep all 5 binaries together, then run `dive_agent doctor`
> — `qasida_test` must say `SELFTEST OK`. For a live provider, `opencode`
> must be installed, signed in, and have quota (`opencode --version`);
> otherwise pick `gemini`/`openrouter`/etc. and export its API key.

## Full Setup & Installation (Ubuntu 24.04 / Linux Mint 22 Xfce)

### Option A — Install Prebuilt `.deb` (Recommended, 30 Seconds)

Download the latest `.deb` from [GitHub Releases](https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/latest) (verified by `SHA256SUMS.txt`):

```bash
# 1. Download & verify checksum
curl -LO https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/download/v0.9.1/blood-qasida-dive_0.9.1_amd64.deb
curl -LO https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/download/v0.9.1/SHA256SUMS.txt
sha256sum -c --ignore-missing SHA256SUMS.txt

# 2. Install system-wide (pulls runtime deps automatically)
sudo apt install ./blood-qasida-dive_0.9.1_amd64.deb

# 3. Optional recommended desktop tools
sudo apt install -y wmctrl scrot xfce4-terminal mousepad pulseaudio-utils playerctl

# 4. Verify from ANY directory (zero env vars required!)
dive_agent doctor
dive_agent providers
```

Installed files:
- `/usr/local/bin/dive_agent` — core agent CLI, REPL, loop, voice steerer, and benchmarks
- `/usr/local/bin/dive_ui` — floating Cairo/GTK3 Dynamic Notch & Avatar HUD
- `/usr/local/bin/qasida_core` — Qasida `3.0.1` Sobel CV, intent router & `Untrusted<T>` safety gate
- `/usr/local/bin/dive_grab` — persistent MIT-SHM X11 frame capture daemon (`--serve`)
- `/usr/local/bin/dive_a11y` — AT-SPI2 semantic accessibility tree & click helper
- `/usr/local/bin/dive-hotkey` — `SIGUSR1` toggle launcher for global shortcuts
- `/usr/share/applications/blood-qasida-dive-notch.desktop` — application menu launcher
- `/usr/local/share/blood-qasida-dive/scripts/voice_stream.sh` — PipeWire/ALSA + Whisper helper

### Option B — Install Portable `.tar.gz` (No `dpkg`)

```bash
curl -LO https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/download/v0.9.1/blood-qasida-dive-v0.9.1-linux-x86_64.tar.gz
tar -xzf blood-qasida-dive-v0.9.1-linux-x86_64.tar.gz
sudo install -m 0755 build/dive_agent build/dive_ui build/qasida_core build/dive_grab build/dive_a11y /usr/local/bin/
sudo install -m 0755 packaging/dive-hotkey.sh /usr/local/bin/dive-hotkey
sudo install -m 0644 packaging/dive-notch.desktop /usr/share/applications/blood-qasida-dive-notch.desktop
dive_agent doctor
```

### Option C — Build From Source

```bash
# 1. System packages & build headers (Ubuntu 24.04 / Linux Mint 22)
sudo apt update
sudo apt install -y git clang gcc pkg-config dpkg-dev curl python3 python3-venv \
  libgtk-3-dev libx11-dev libxext-dev libatspi2.0-dev \
  xdotool wmctrl xdg-utils scrot

# 2. Install Blood 0.0.28 toolchain
curl -fsSL https://blood-lang.org/install.sh | sh
export PATH="$HOME/.blood/bin:$PATH"

# 3. Install Qasida 3.0.1 toolchain
python3 -m venv "$HOME/.venv/qasida"
"$HOME/.venv/qasida/bin/pip" install --upgrade pip qasida==3.0.1
export PATH="$HOME/.venv/qasida/bin:$PATH"

# 4. Clone, build all 5 native binaries, verify, and package
git clone https://github.com/themythofsisyphusjayant/blood-qasida-dive.git
cd blood-qasida-dive
make all        # builds qasida_core, dive_agent, dive_ui, dive_grab, dive_a11y
make verify     # runs checks, 21/21 tests, 0-warning lint, E2E suite, IPC & MIT-SHM benches
make deb        # creates dist/blood-qasida-dive_0.9.1_amd64.deb

# 5. (Optional) Install locally system-wide
sudo apt install ./dist/blood-qasida-dive_0.9.1_amd64.deb
```

### Verify Your Installation

```bash
dive_agent doctor                        # checks Blood, Qasida, helpers, TTS, X11 tools & DISPLAY
dive_agent providers                     # lists all 20 presets & shows which API keys are set
dive_agent watch 4 50 2                  # tests live warm MIT-SHM + Sobel CV settle loop
dive_agent bench 20                      # benchmarks spawn vs persistent QasidaWorker IPC
dive_agent grab-bench 12                 # benchmarks spawn vs warm dive_grab --serve
dive-hotkey &                            # launches (or toggles via SIGUSR1) the Dynamic Notch HUD
```

---

## Configuring AI Providers (20 Built-in Presets)

By default `dive_agent` runs in **offline `mock` mode** (zero keys needed). For live reasoning, export **either** universal `DIVE_API_KEY` **or** the provider's own env var (add to `~/.bashrc` or `~/.profile` to persist). Override any endpoint or model anytime with `DIVE_API_BASE` and `DIVE_MODEL`.

| Provider (`--provider`) | Endpoint Base | Default Model | Env Var (or `DIVE_API_KEY`) | Timeout Guard |
|---|---|---|---|---|
| `mock` | offline deterministic | — | none | instant |
| `ollama` | `http://127.0.0.1:11434/v1` | `qwen2.5:7b` | none (local) | `15s` |
| `lmstudio` | `http://127.0.0.1:1234/v1` | `local-model` | none (local) | `15s` |
| `gemini` *(alias `google`)* | `generativelanguage.googleapis.com/v1beta/openai` | `gemini-2.5-flash` | `GEMINI_API_KEY` / `GOOGLE_API_KEY` | `12s` |
| `openrouter` | `https://openrouter.ai/api/v1` | `google/gemini-2.5-flash` | `OPENROUTER_API_KEY` | `12s` |
| `nvidia` *(alias `nim`)* | `https://integrate.api.nvidia.com/v1` | `meta/llama-3.3-70b-instruct` | `NVIDIA_API_KEY` / `NGC_API_KEY` | `12s` |
| `groq` | `https://api.groq.com/openai/v1` | `llama-3.3-70b-versatile` | `GROQ_API_KEY` | `8s` |
| `cerebras` | `https://api.cerebras.ai/v1` | `llama3.1-8b` | `CEREBRAS_API_KEY` | `6s` |
| `sambanova` | `https://api.sambanova.ai/v1` | `Meta-Llama-3.3-70B-Instruct` | `SAMBANOVA_API_KEY` | `8s` |
| `fireworks` | `https://api.fireworks.ai/inference/v1` | `llama-v3p3-70b-instruct` | `FIREWORKS_API_KEY` | `12s` |
| `perplexity` *(alias `pplx`)* | `https://api.perplexity.ai` | `sonar` | `PERPLEXITY_API_KEY` / `PPLX_API_KEY` | `12s` |
| `deepseek` | `https://api.deepseek.com/v1` | `deepseek-chat` | `DEEPSEEK_API_KEY` | `15s` |
| `together` | `https://api.together.xyz/v1` | `meta-llama/Llama-3.3-70B-Instruct-Turbo` | `TOGETHER_API_KEY` | `12s` |
| `mistral` | `https://api.mistral.ai/v1` | `mistral-small-latest` | `MISTRAL_API_KEY` | `12s` |
| `xai` *(alias `grok`)* | `https://api.x.ai/v1` | `grok-3-mini` | `XAI_API_KEY` | `12s` |
| `openai` | `https://api.openai.com/v1` | `gpt-4o-mini` | `OPENAI_API_KEY` | `12s` |
| `custom` *(alias `byok`)* | `$DIVE_API_BASE` | `$DIVE_MODEL` | `DIVE_API_KEY` | `15s` |
| `opencode` / `claude` / `codex` | local CLI adapters | CLI default | CLI login | CLI default |

Quick examples:

```bash
# Google Gemini
export GEMINI_API_KEY="your-key"
dive_agent run --provider gemini "open downloads"

# OpenRouter (access Claude, Gemini, Llama, Qwen, DeepSeek with one key)
export OPENROUTER_API_KEY="your-key"
DIVE_MODEL="google/gemini-2.5-flash" dive_agent loop --max 4 --provider openrouter "open youtube"

# NVIDIA NIM
export NVIDIA_API_KEY="your-key"
dive_agent run --provider nvidia "open github"

# Local offline Ollama (no API key, 100% private)
dive_agent repl --live --yes --verify --provider ollama
```

---

## Usage Cheat Sheet

```bash
# Safe dry-run vs live execution (--yes required for high-risk actions: type, click, alt+F4)
dive_agent run "open downloads"
dive_agent run --live "snap left"
dive_agent run --live --yes "close window"

# Bounded autonomous multi-turn loop (with optional MIT-SHM --verify settle after each step)
dive_agent loop --max 4 --provider mock "open youtube"
dive_agent loop --max 6 --live --yes --verify --provider gemini "find Blood lang on GitHub"

# Persistent warm-worker REPL (42 us/call Qasida IPC + LIFO agenda)
dive_agent repl --verify
dive_agent repl --live --yes --verify --provider openrouter

# Streaming voice-to-action + TTS "quiet"/"shush" barge-in
printf 'open\nsnap left\nquiet\nspeak\nstop\n' | dive_agent steer-exec --stdin --tts

# Live desktop inspection & pointer control
dive_agent windows                       # X11 window tree (w1, w2, ...)
dive_agent a11y 25                       # AT-SPI2 semantic UI elements (e1, e2, ...)
dive_agent wait-for "Save|Retry"         # semantic wait: element label or window title, 0 LLM turns
dive_agent wait-gone "Uploading" --timeout-ms 30000 --poll-ms 150
# Agenda interrupt/resume: fast-path command mid-task pauses it, runs,
# then resumes with frame+CV re-check; dispatched actions never replay.
# In repl/voice: "scratch that" drops active, "resume" re-checks screen.
dive_agent pointer                       # cursor (x, y) + active window title
# Pointer question: point at a control and ask (also in repl/voice:
# "what does this mean"). Cursor + AT-SPI element label go to the
# planner only after the Qasida redaction gate (emails/tokens/OTPs out).
dive_agent pointer-ask "what does this mean"
# Warm sessions: repl keeps the provider session warm across turns;
# "session" inside repl shows keeper state. warm-bench runs the
# 11-turn acceptance (fact turn 1, recall turn 11, latency check).
dive_agent warm-bench
dive_agent glide 640 512 8               # smooth ease-out cursor motion
dive_agent watch 6 50 2                  # warm MIT-SHM + Sobel CV settle loop
dive_agent trace 10                      # recent structured JSONL latency trace
# Timeline export: run log -> Markdown/JSON, copy one step, replay.
# Faithful by default (private, like the trace); --redact for sharing
# runs summaries through the Qasida redaction gate first.
dive_agent export --md --out run-timeline.md
dive_agent export --json --limit 50 --out run-timeline.json
dive_agent export --step 3 --copy        # one step to clipboard (xclip/xsel/wl-copy)
dive_agent replay run-timeline.md        # re-reads export, compares step-for-step

# Floating Dynamic Notch & Avatar HUD modes
dive_ui --orb                            # tiny floating mini avatar pill
dive_ui --notch                          # compact top-center pill
dive_ui --acting --goal "Draw a house" --caption "Drawing roof"
dive_ui --expanded                       # hero surface; ⋯ opens provider/toggles/tools (DIVE_UI_TOOLS=1 opens at launch)
pkill -USR1 -x dive_ui                   # toggle expanded/collapsed
```

---

## Xfce / `mint-blood-suite` Hotkey & Autostart Setup

1. **Global toggle hotkey (`Alt+Space`, or `Super+Space` if your wm reserves alt):**
   - Open **Settings → Keyboard → Application Shortcuts → Add**
   - Command: `/usr/local/bin/dive-hotkey`
   - Shortcut: `Alt+Space` (launches `dive_ui` if closed, or toggles via `SIGUSR1` if already running; inside the notch, alt+space expands/collapses, enter sends, esc stops)
2. **Optional autostart in mini orb mode:**
   ```bash
   mkdir -p ~/.config/autostart
   cat > ~/.config/autostart/dive-orb.desktop <<'EOF'
   [Desktop Entry]
   Type=Application
   Name=Dive Orb
   Exec=/usr/local/bin/dive_ui --orb
   OnlyShowIn=XFCE;
   StartupNotify=false
   EOF
   ```

## Voice (mic → whisper.cpp, local)

One-time setup (builds whisper.cpp + downloads tiny.en model ~75MB), then
tap **mic** in the notch, press `alt+shift+space`, or run it directly:

```bash
dive-voice --setup
dive-voice --doctor          # mic recorder + whisper + model + agent
dive-voice --stream --live   # continuous steering; say "stop" to abort
# Wake word is OFF by default (mic fully off until mic button / hotkey /
# --stream). Opt in per run or with DIVE_WAKE=1: transcripts are then
# ignored until "Hey Dive"; a bare phrase arms one command, and
# stop/hold/quiet always barge in.
dive-voice --wake --stream --live   # say "Hey Dive, open terminal"
# global voice hotkey: bind `dive-hotkey --voice` to Alt+Shift+Space in Xfce
```

Optional spoken feedback: `sudo apt install -y speech-dispatcher espeak-ng`
(say "quiet" / "shush" to silence).

---

## Uninstall / Delete the Already-Installed Copy and Reinstall Fresh

If an old version is already installed (or commands are behaving like an
old/mock build), remove it completely first, then reinstall fresh:

```bash
# --- 1. Stop anything still running ---
pkill -f dive_ui; pkill -f dive_agent; pkill -f dive-voice

# --- 2. Remove the already-installed copy completely ---
sudo apt remove --purge -y blood-qasida-dive || true
sudo rm -f /usr/local/bin/dive_agent /usr/local/bin/dive_ui \
  /usr/local/bin/qasida_core /usr/local/bin/dive_grab \
  /usr/local/bin/dive_a11y /usr/local/bin/dive-hotkey \
  /usr/local/bin/dive-voice \
  /usr/share/applications/blood-qasida-dive-notch.desktop
sudo rm -rf /usr/local/share/blood-qasida-dive
rm -f ~/.config/autostart/dive-orb.desktop
rm -rf ~/.cache/blood-qasida-dive
# Optional, only to redo voice setup from zero (deletes the local
# whisper.cpp build + speech model, so --setup will download again):
# rm -rf ~/.local/share/blood-qasida-dive

# --- 3. Reinstall fresh (v0.9.1) ---
curl -LO https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/download/v0.9.1/blood-qasida-dive_0.9.1_amd64.deb
curl -LO https://github.com/themythofsisyphusjayant/blood-qasida-dive/releases/download/v0.9.1/SHA256SUMS.txt
sha256sum -c --ignore-missing SHA256SUMS.txt
sudo apt install ./blood-qasida-dive_0.9.1_amd64.deb

# --- 4. Verify the fresh install ---
dive_agent doctor        # qasida_test must say SELFTEST OK
dive-voice --setup       # one-time voice setup (skip if already done)
dive-voice --doctor      # must say READY
dive_agent run --live "open terminal"
```

---

## Why Hybrid Blood + Qasida vs Cloud-Only / Heavy Desktop Agents

| Dimension | `blood-qasida-dive` v0.9.1 (Measured) | Typical Cloud-Only / Heavy Agents |
|---|---|---|
| **Local binary footprint** | **~1.6 MB** total (5 native binaries) | Tens of MB (e.g. Rust ~60 MB) or Electron/Python stacks |
| **Warm MIT-SHM X11 capture (1280×1024 → 96×54)** | **`2.2 ms/frame`** (`dive_grab --serve`, **3.8×** faster than spawn) | 100–300 ms PNG encode/decode loops |
| **Local intent routing + safety check** | **`42–176 µs`** warm IPC (**0 LLM tokens**) | Hundreds of ms to multiple seconds per cloud turn |
| **Visual change/settle check (96×54 Sobel)** | **`368–395 µs`** locally (**0 VLM tokens**) + `--verify` auto-settle | Often sends repeated screenshots to cloud VLMs |
| **Streaming voice stdin + TTS silence** | **`steer-exec --stdin --tts`** (`quiet`/`shush` + instant `stop`) | Wait-for-silence cloud transcription round-trips |
| **Semantic UI grounding** | **`wmctrl` windows + AT-SPI2 `dive_a11y` (`e1..eN`) + semantic `wait-for`/`wait-gone` (`Save|Retry`, Qasida-gated budget)** | Screenshot-only coordinate guessing on many tools |
| **Taint / action safety model** | **Qasida `Untrusted<T>` + `endorse(...)`** + Blood **`ConsentPolicy`** (`--yes`) | Typically prompt-only or ad-hoc regex guards |
| **API & local provider freedom** | **20 presets** (Gemini, OpenRouter, NVIDIA, Fireworks, Perplexity, DeepSeek, Groq, Cerebras, Ollama…) | Single vendor lock-in |

*Honest note:* For open-ended reasoning over complex unseen UIs, frontier VLMs connected via `--provider` remain essential — `blood-qasida-dive` keeps frame capture, vision-delta polling, streaming barge-in, routing, safety gating, and the Dynamic Notch HUD native and sub-few-millisecond so the LLM only handles what truly needs reasoning.

## License

MIT — see [LICENSE](LICENSE).
