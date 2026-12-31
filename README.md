# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)

A voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) and OpenAI Skydive / Muse, rebuilt natively in **[Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)**.

- **Total 5-binary native footprint:** **1.6 MB** (`dive_agent` + `dive_ui` Cairo/GTK3 Notch HUD + `qasida_core` + `dive_grab` warm MIT-SHM `--serve` daemon + `dive_a11y` AT-SPI2 bridge)
- **Warm MIT-SHM frame capture (`GrabWorker`):** **`2.2 ms/frame`** (`3.8×` faster than spawn-per-frame `8.5 ms`; live `watch` **`2.06 ms`** grab + **`368–395 µs`** Sobel CV diff = **`~2.4 ms` total!**)
- **18 Built-in API & Local Providers:** `mock`, `ollama`, `lmstudio`, **`gemini`**, **`openrouter`**, **`nvidia`**, `groq`, `cerebras`, `sambanova`, `deepseek`, `together`, `mistral`, `xai`, `openai`, `custom`, plus local CLIs (`opencode`, `claude`, `codex`) — with automatic provider-specific env-key lookup and thinking-stall guards!
- **Streaming voice stdin + TTS `"quiet"`/`"shush"` barge-in:** `dive_agent steer-exec --stdin --tts` (`scripts/voice_stream.sh --stream`) handles `prepare`, 2-word fast emit, `quiet`/`shush` TTS silence, and instant `stop`/`hold` abort at **`176 µs`** Qasida latency!
- **Static discipline:** zero external Blood dependencies, **`0 lint findings`** on `blood lint`, **`14/14`** Blood tests, **`22/22`** Qasida selftest checks.

> **Docs:** [SETUP_GUIDE.md](SETUP_GUIDE.md) · [SECURITY_NOTE.md](SECURITY_NOTE.md) · [CONTRIBUTING.md](CONTRIBUTING.md)

---

## Live Dynamic Notch, Mascot Avatar & 18-Provider Selector (`dive_ui` v0.7.0)

Rendered purely in **native Blood `0.0.28` + Cairo/GTK3 FFI** with a **`cairo_region_t` rounded X11 shape mask** (crisp symmetric 840px floating corners even on non-composited Openbox/Xfce!) — featuring the animated **blue cursor mascot avatar** (breathing float & blinking pill eyes), **13-bar live activity waveform**, **high-contrast white status pill**, **circular coral-red Stop button**, **OpenAI Skydive / Muse aurora ribbon**, **OLED dark-themed 18-provider dropdown**, **persistent warm `dive_agent repl --framed` pipe**, **`Verify` closed-loop auto-settle toggle**, **8 quick chips**, and **live step timeline badges (`ROUTE › ENDORSE › EXEC › WATCH`)**:

<p align="center">
  <img src="docs/screenshots/notch-avatar-demo.gif" alt="Animated Dynamic Notch and blue cursor mascot avatar running live on Linux X11" width="580" />
</p>

| OLED Dark 18-Provider Dropdown (`v0.7.0`) | Streaming Voice Steerer (`Steer` → `166 µs` Qasida) |
|---|---|
| ![v0.7.0 18-Provider Dropdown](docs/screenshots/notch-v07-providers.png) | ![v0.6.0 Streaming Voice Steerer](docs/screenshots/notch-v06-steer.png) |

| Warm MIT-SHM Watch (`xshm-warm` → `2.06 ms` grab + `368 µs` CV) | Acting Island (`dive_ui --acting`) |
|---|---|
| ![v0.6.0 Warm MIT-SHM Watch](docs/screenshots/notch-v06-watch-warm.png) | ![Acting Dynamic Notch](docs/screenshots/notch-acting.png) |

---

## 18 Supported API & Local Providers (`dive_agent providers`)

Use universal `DIVE_API_KEY` **or** each provider's native env var (override endpoint/model anytime with `DIVE_API_BASE` / `DIVE_MODEL`):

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
| `deepseek` | `https://api.deepseek.com/v1` | `deepseek-chat` | `DEEPSEEK_API_KEY` | `15s` |
| `together` | `https://api.together.xyz/v1` | `meta-llama/Llama-3.3-70B-Instruct-Turbo` | `TOGETHER_API_KEY` | `12s` |
| `mistral` | `https://api.mistral.ai/v1` | `mistral-small-latest` | `MISTRAL_API_KEY` | `12s` |
| `xai` *(alias `grok`)* | `https://api.x.ai/v1` | `grok-3-mini` | `XAI_API_KEY` | `12s` |
| `openai` | `https://api.openai.com/v1` | `gpt-4o-mini` | `OPENAI_API_KEY` | `12s` |
| `custom` *(alias `byok`)* | `$DIVE_API_BASE` | `$DIVE_MODEL` | `DIVE_API_KEY` | `15s` |
| `opencode` / `claude` / `codex` | local CLI adapters | CLI default | CLI login | CLI default |

---

## Why Hybrid Blood + Qasida vs Cloud-Only / Heavy Desktop Agents

| Dimension | `blood-qasida-dive` v0.7.0 (Measured) | Typical Cloud-Only / Heavy Agents |
|---|---|---|
| **Local binary footprint** | **~1.6 MB** total (5 native binaries) | Tens of MB (e.g. Rust ~60 MB) or Electron/Python stacks |
| **Warm MIT-SHM X11 capture (1280×1024 → 96×54)** | **`2.2 ms/frame`** (`dive_grab --serve`, **3.8×** faster than spawn) | 100–300 ms PNG encode/decode loops |
| **Local intent routing + safety check** | **`42–176 µs`** warm IPC (**0 LLM tokens**) | Hundreds of ms to multiple seconds per cloud turn |
| **Visual change/settle check (96×54 Sobel)** | **`368–395 µs`** locally (**0 VLM tokens**) + `--verify` auto-settle | Often sends repeated screenshots to cloud VLMs |
| **Streaming voice stdin + TTS silence** | **`steer-exec --stdin --tts`** (`quiet`/`shush` + instant `stop`) | Wait-for-silence cloud transcription round-trips |
| **Semantic UI grounding** | **`wmctrl` windows + AT-SPI2 `dive_a11y` (`e1..eN`)** | Screenshot-only coordinate guessing on many tools |
| **Taint / action safety model** | **Qasida `Untrusted<T>` + `endorse(...)`** + Blood **`ConsentPolicy`** (`--yes`) | Typically prompt-only or ad-hoc regex guards |
| **API & local provider freedom** | **18 presets** (Gemini, OpenRouter, NVIDIA, DeepSeek, Groq, Cerebras, Ollama, LM Studio, CLIs…) | Single vendor lock-in |

*Honest note:* For open-ended reasoning over complex unseen UIs, frontier VLMs connected via `--provider` remain essential — `blood-qasida-dive` keeps frame capture, vision-delta polling, streaming barge-in, routing, safety gating, and the Dynamic Notch HUD native and sub-few-millisecond so the LLM only handles what truly needs reasoning.

---

## Verified Benchmarks (Ubuntu 24.04 x86_64)

- **Static & test gates:**
  - Qasida `check --dump-capabilities --dump-effects`: ok · `SELFTEST OK checks=22`
  - Blood `check`: ok · `test`: **14/14 passed** · `lint`: **`0 lint findings`**
- **Persistent `QasidaWorker` IPC (`dive_agent bench 20`):**
  - Spawn-per-call: `1,176 µs/call` (`23,527 µs` total)
  - Persistent `std.sys.spawn_io` worker (`qasida_core serve`): **`42 µs/call`** (`858 µs` total) — **`28.0×` faster**
- **Persistent `GrabWorker` MIT-SHM IPC (`dive_agent grab-bench 12` on 1280×1024):**
  - Spawn-per-frame `dive_grab`: `8,479 µs/frame` (`101,748 µs` total)
  - **Persistent `dive_grab --serve`:** **`2,203 µs/frame`** (`26,446 µs` total) — **`3.8×` faster**
- **Live warm watch-and-settle (`mode=xshm-warm`):**
  - `step=1`: `grab_us=2059`, `qasida_us=395`, `calm=1/2`
  - `step=2`: `grab_us=2060`, `qasida_us=368`, `calm=2/2` → **`WATCH_SETTLED step=2 calm=2/2`**
- **Streaming stdin + TTS barge-in (`dive_agent steer-exec --stdin --tts`):**
  - `open` → `prepare` · `snap left` → **`176 µs` Qasida** · `quiet` → **`TTS_MUTED`** · `speak` → **`TTS_ON`** · `stop` → **`BARGE-IN`**

---

## Quickstart

```bash
# Build all 5 native binaries (qasida_core, dive_agent, dive_ui, dive_grab, dive_a11y)
make all

# Verify everything (checks, 14/14 tests, 0-warning lint, E2E suite, IPC & warm MIT-SHM bench)
make verify

# List all 18 provider presets & detected API keys
./build/dive_agent providers

# Streaming voice-to-action + TTS quiet/shush interrupt
printf 'open\nsnap left\nquiet\nspeak\nstop\n' | ./build/dive_agent steer-exec --stdin --tts
./scripts/voice_stream.sh --stream --live --tts   # live PipeWire/ALSA + whisper-cli

# Warm MIT-SHM watch-and-settle, capture benchmark, smooth cursor glide, AT-SPI2 tree
./build/dive_agent watch 4 50 2
./build/dive_agent grab-bench 12
./build/dive_agent glide 640 512 8
./build/dive_agent a11y 25

# Run with Gemini, OpenRouter, NVIDIA NIM, DeepSeek, or local Ollama
export GEMINI_API_KEY=...     && ./build/dive_agent run --provider gemini "summarize active window"
export OPENROUTER_API_KEY=... && ./build/dive_agent run --provider openrouter "open youtube"
export NVIDIA_API_KEY=...     && ./build/dive_agent run --provider nvidia "open github"
./build/dive_agent repl --live --yes --verify --provider ollama

# Launch / toggle Dynamic Notch HUD (bind packaging/dive-hotkey.sh to Super+Space in Xfce/mint-blood-suite)
./packaging/dive-hotkey.sh    # toggles via SIGUSR1 or launches expanded HUD
./build/dive_ui --orb         # tiny floating mini avatar pill
./build/dive_ui --acting --goal "Draw a house with a red roof" --caption "Drawing the house"

# Package as Debian .deb (includes all 5 binaries + dive-hotkey + XDG .desktop launcher)
make deb
```

See [SETUP_GUIDE.md](SETUP_GUIDE.md) for full Linux Mint Xfce installation, BYOK/CLI provider setup, and troubleshooting.

## License

MIT — see [LICENSE](LICENSE).
