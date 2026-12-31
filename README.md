# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)

A voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) and OpenAI Skydive / Muse, rebuilt natively in **[Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)**.

- **Total 5-binary native footprint:** **1.61 MB** (`dive_agent` **911 KB** + `dive_ui` **579 KB** Cairo/GTK3 Notch HUD + `qasida_core` **81 KB** + `dive_grab` **22 KB** warm MIT-SHM `--serve` daemon + `dive_a11y` **17 KB** AT-SPI2 bridge)
- **Warm MIT-SHM frame capture (`GrabWorker`):** **`2.7 ms/frame`** (`3.7×` faster than spawn-per-frame `10.2 ms`; live `watch` `grab_us` **`2.6–2.8 ms`**) paired with **`400–491 µs`** Qasida Sobel CV diff (**`mode=xshm-warm` → `WATCH_SETTLED step=2`**!)
- **Streaming voice-to-action + barge-in (`steer-exec`):** **`ROUTE 115 µs` › `ENDORSE 51 µs` › `EXEC 0 µs`** (**`166 µs`** total Qasida) with instant mid-sentence `stop` / `hold` barge-in and 2-word fast emit (`snap left`, `focus editor`, `open downloads`)
- **Static discipline:** zero external Blood dependencies, **`0 lint findings`** on `blood lint`, **`12/12`** Blood tests, **`22/22`** Qasida selftest checks, zero Python/Node runtime required.

> **Docs:** [SETUP_GUIDE.md](SETUP_GUIDE.md) · [SECURITY_NOTE.md](SECURITY_NOTE.md) · [CONTRIBUTING.md](CONTRIBUTING.md)

---

## Live Dynamic Notch, Mascot Avatar & Pipeline Timeline (`dive_ui` v0.6.0)

Rendered purely in **native Blood `0.0.28` + Cairo/GTK3 FFI (`579 KB`)** with a **`cairo_region_t` rounded X11 shape mask** (crisp symmetric 840px floating corners even on non-composited Openbox/Xfce!) — featuring the animated **blue cursor mascot avatar** (breathing float & blinking pill eyes), **13-bar live activity waveform**, **high-contrast white status pill**, **circular coral-red Stop button**, **OpenAI Skydive / Muse aurora ribbon**, **persistent warm `dive_agent repl --framed` pipe**, **`Verify` closed-loop auto-settle toggle**, **8 quick chips (`Watch`, `Steer`, `A11y`, `Windows`, `Pointer`, `Doctor`, `Bench`, `Trace`)**, **live step timeline badges (`ROUTE › ENDORSE › EXEC › WATCH`)**, and **9 provider presets**:

<p align="center">
  <img src="docs/screenshots/notch-avatar-demo.gif" alt="Animated Dynamic Notch and blue cursor mascot avatar running live on Linux X11" width="580" />
</p>

| Streaming Voice Steerer (`Steer` → `166 µs` Qasida) | Warm MIT-SHM Watch (`xshm-warm` → `2.8 ms` grab + `400 µs` CV) |
|---|---|
| ![v0.6.0 Streaming Voice Steerer](docs/screenshots/notch-v06-steer.png) | ![v0.6.0 Warm MIT-SHM Watch](docs/screenshots/notch-v06-watch-warm.png) |

| Acting Island (`dive_ui --acting`) | Mini Avatar Orb (`dive_ui --orb`) |
|---|---|
| ![Acting Dynamic Notch](docs/screenshots/notch-acting.png) | ![Mini Avatar Orb](docs/screenshots/notch-orb.png) |

---

## Why Hybrid Blood + Qasida vs Cloud-Only / Heavy Desktop Agents

| Dimension | `blood-qasida-dive` v0.6.0 (Measured) | Typical Cloud-Only / Heavy Agents |
|---|---|---|
| **Local binary footprint** | **1.61 MB** total (5 native binaries) | Tens of MB (e.g. Rust ~60 MB) or Electron/Python stacks |
| **Warm MIT-SHM X11 capture (1280×1024 → 96×54)** | **`2.7 ms/frame`** (`dive_grab --serve`, **3.7×** faster than spawn) | 100–300 ms PNG encode/decode loops |
| **Local intent routing + safety check** | **`55–166 µs`** warm IPC (**0 LLM tokens**) | Hundreds of ms to multiple seconds per cloud turn |
| **Visual change/settle check (96×54 Sobel)** | **`400–491 µs`** locally (**0 VLM tokens**) + `--verify` auto-settle | Often sends repeated screenshots to cloud VLMs |
| **Mid-flight streaming voice barge-in** | **`steer-exec`** (`prepare`, 2-word fast emit, instant `stop`) | Wait-for-silence cloud transcription round-trips |
| **Semantic UI grounding** | **`wmctrl` windows + AT-SPI2 `dive_a11y` (`e1..eN`)** | Screenshot-only coordinate guessing on many tools |
| **Taint / action safety model** | **Qasida `Untrusted<T>` + `endorse(...)`** + Blood **`ConsentPolicy`** (`--yes`) | Typically prompt-only or ad-hoc regex guards |
| **Fast reasoning providers** | **Local `ollama` + `cerebras` (6s guard) + `groq` (8s) + `openrouter` + `openai` + CLIs** | Single vendor lock-in |

*Honest note:* For open-ended reasoning over complex unseen UIs, frontier VLMs connected via `--provider` remain essential — `blood-qasida-dive` keeps frame capture, vision-delta polling, streaming barge-in, routing, safety gating, and the Dynamic Notch HUD native and sub-few-millisecond so the LLM only handles what truly needs reasoning.

---

## Verified Benchmarks (Ubuntu 24.04 x86_64)

- **Native binary sizes (`build/` — 1.61 MB total):**
  - `dive_agent`: **911 KB** (pure Blood `std`, 0 external Blood deps)
  - `dive_ui`: **579 KB** (Cairo/GTK3 FFI Dynamic Notch + warm framed REPL + `Verify` toggle + `Steer` chip)
  - `qasida_core`: **81 KB** (self-hosted Qasida `3.0.1`, `mode=safe`)
  - `dive_grab`: **22 KB** (persistent MIT-SHM `--serve` daemon → 96×54 P5, `XGetImage` fallback)
  - `dive_a11y`: **17 KB** (AT-SPI2 semantic element tree & action invoker)
- **Static & test gates:**
  - Qasida `check --dump-capabilities --dump-effects`: ok · `SELFTEST OK checks=22`
  - Blood `check`: ok · `test`: **12/12 passed** · `lint`: **`0 lint findings`**
- **Persistent `QasidaWorker` IPC (`dive_agent bench 20`):**
  - Spawn-per-call: `1,380 µs/call` (`27,600 µs` total)
  - Persistent `std.sys.spawn_io` worker (`qasida_core serve`): **`57 µs/call`** (`1,141 µs` total) — **`24.2×` faster** (best runs reach `35 µs/call`)
- **Persistent `GrabWorker` MIT-SHM IPC (`dive_agent grab-bench 12` on 1280×1024):**
  - Spawn-per-frame `dive_grab`: `10,183 µs/frame` (`122,205 µs` total)
  - **Persistent `dive_grab --serve`:** **`2,713 µs/frame`** (`32,557 µs` total) — **`3.7×` faster**
- **Live warm watch-and-settle (`mode=xshm-warm`):**
  - `step=1`: `grab_us=2828`, `qasida_us=491`, `calm=1/2`
  - `step=2`: `grab_us=2853`, `qasida_us=400`, `calm=2/2` → **`WATCH_SETTLED step=2 calm=2/2`**
- **Streaming voice `Steer` round-trip inside GTK3 (`dive_ui`):**
  - `open` → `prepare (0 LLM turns)` · `snap left` → **`ROUTE 115us` › `ENDORSE 51us` › `EXEC 0us`** (`166 µs` Qasida) · `stop` → instant `BARGE-IN`

---

## Quickstart

```bash
# Build all 5 native binaries (qasida_core, dive_agent, dive_ui, dive_grab, dive_a11y)
make all

# Verify everything (checks, 12/12 tests, 0-warning lint, E2E suite, IPC & warm MIT-SHM bench)
make verify

# Streaming voice-to-action + instant barge-in
./build/dive_agent steer-exec "open | snap left | open downloads | stop"

# Warm MIT-SHM watch-and-settle, capture benchmark, smooth cursor glide, AT-SPI2 tree
./build/dive_agent watch 4 50 2
./build/dive_agent grab-bench 12
./build/dive_agent glide 640 512 8
./build/dive_agent a11y 25
./build/dive_agent providers

# Persistent warm-worker REPL with optional closed-loop --verify auto-settle
./build/dive_agent repl --verify
./build/dive_agent repl --live --yes --verify --provider ollama

# Launch the floating Dynamic Notch & Avatar HUD
./build/dive_ui --orb         # tiny floating mini avatar pill
./build/dive_ui --notch       # compact floating island
./build/dive_ui --acting --goal "Draw a house with a red roof" --caption "Drawing the house"
./build/dive_ui --expanded    # 840px drawer with Verify toggle, Steer/Watch chips & 9 providers

# Package as Debian .deb (includes all 5 native binaries)
make deb
```

See [SETUP_GUIDE.md](SETUP_GUIDE.md) for full Linux Mint Xfce installation, BYOK/CLI provider setup, and troubleshooting.

## License

MIT — see [LICENSE](LICENSE).
