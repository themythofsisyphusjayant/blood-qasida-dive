# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)

A voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) and OpenAI Skydive / Muse, rebuilt natively in **[Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)**.

- **Total 5-binary native footprint:** **1.56 MB** (`dive_agent` **867 KB** + `dive_ui` **579 KB** Cairo/GTK3 Notch HUD + `qasida_core` **81 KB** + `dive_grab` **21 KB** MIT-SHM X11 grabber + `dive_a11y` **17 KB** AT-SPI2 bridge)
- **Zero-disk live frame capture (`dive_grab`):** **`2.3 ms`** MIT-SHM `XShmGetImage` 1280×1024 → 96×54 P5 (**`7.7×` faster** than `XGetImage` `17.8 ms`), paired with **`350–509 µs`** Qasida Sobel CV diff (**`WATCH_SETTLED`** inside the HUD!)
- **Persistent warm IPC (`std.sys.spawn_io` + framed `dive_ui` pipe):** **`35 µs/call`** (**`35.1×` faster** than spawn-per-call); **`ROUTE 289 µs` › `ENDORSE 88 µs` › `EXEC 0 µs`** live in the HUD!
- **Static discipline:** zero external Blood dependencies, **`0 lint findings`** on `blood lint`, zero Python/Node runtime required to execute.

> **Docs:** [SETUP_GUIDE.md](SETUP_GUIDE.md) · [SECURITY_NOTE.md](SECURITY_NOTE.md) · [CONTRIBUTING.md](CONTRIBUTING.md)

---

## Live Dynamic Notch, Mascot Avatar & Pipeline Timeline (`dive_ui` v0.5.0)

Rendered purely in **native Blood `0.0.28` + Cairo/GTK3 FFI (`579 KB`)** with a **`cairo_region_t` rounded X11 shape mask** (crisp floating corners even on non-composited Openbox/Xfce!) — featuring the animated **blue cursor mascot avatar** (breathing float & blinking pill eyes), **13-bar live activity waveform**, **high-contrast white status pill**, **circular coral-red Stop button**, **OpenAI Skydive / Muse aurora ribbon**, **persistent warm `dive_agent repl --framed` pipe**, **live step timeline badges (`ROUTE › ENDORSE › EXEC › WATCH`)**, **9 providers (`mock`, `ollama`, `groq`, `cerebras`, `openrouter`, `openai`, `opencode`, `claude`, `codex`)**, and **live telemetry bar**:

<p align="center">
  <img src="docs/screenshots/notch-avatar-demo.gif" alt="Animated Dynamic Notch and blue cursor mascot avatar running live on Linux X11" width="580" />
</p>

| Live Step Timeline (`open downloads` → `377 µs` Qasida) | Live MIT-SHM + Sobel CV Watch (`WATCH_SETTLED step=2`) |
|---|---|
| ![v0.5.0 Live Pipeline Timeline](docs/screenshots/notch-v05-timeline-active.png) | ![v0.5.0 Live MIT-SHM Watch](docs/screenshots/notch-v05-watch-live.png) |

| Acting Island (`dive_ui --acting`) | Mini Avatar Orb (`dive_ui --orb`) |
|---|---|
| ![Acting Dynamic Notch](docs/screenshots/notch-acting.png) | ![Mini Avatar Orb](docs/screenshots/notch-orb.png) |

---

## Why Hybrid Blood + Qasida vs Cloud-Only / Heavy Desktop Agents

| Dimension | `blood-qasida-dive` v0.5.0 (Measured) | Typical Cloud-Only / Heavy Agents |
|---|---|---|
| **Local binary footprint** | **1.56 MB** total (5 native binaries) | Tens of MB (e.g. Rust ~60 MB) or Electron/Python stacks |
| **Live X11 capture (1280×1024 → 96×54)** | **`2.3 ms`** MIT-SHM `XShmGetImage` (0 disk PNG) | 100–300 ms PNG encode/decode loops |
| **Local intent routing + safety check** | **`35–377 µs`** warm IPC (**0 LLM tokens**) | Hundreds of ms to multiple seconds per cloud turn |
| **Visual change/settle check (96×54 Sobel)** | **`350–509 µs`** locally (**0 VLM tokens**) | Often sends repeated screenshots to cloud VLMs |
| **Semantic UI grounding** | **`wmctrl` windows + AT-SPI2 `dive_a11y` (`e1..eN`)** | Screenshot-only coordinate guessing on many tools |
| **Taint / action safety model** | **Qasida `Untrusted<T>` + `endorse(...)`** + Blood **`ConsentPolicy`** (`--yes`) | Typically prompt-only or ad-hoc regex guards |
| **Fast reasoning providers** | **Local `ollama` + `cerebras` (6s guard) + `groq` (8s) + `openrouter` + `openai` + CLIs** | Single vendor lock-in |

*Honest note:* For open-ended reasoning over complex unseen UIs, frontier VLMs connected via `--provider` remain essential — `blood-qasida-dive` keeps frame capture, vision-delta polling, routing, safety gating, and the Dynamic Notch HUD native and sub-few-millisecond so the LLM only handles what truly needs reasoning.

---

## Verified Benchmarks (Ubuntu 24.04 x86_64)

- **Native binary sizes (`build/` — 1.56 MB total):**
  - `dive_agent`: **867 KB** (pure Blood `std`, 0 external Blood deps)
  - `dive_ui`: **579 KB** (Cairo/GTK3 FFI Dynamic Notch + warm framed REPL + live timeline)
  - `qasida_core`: **81 KB** (self-hosted Qasida `3.0.1`, `mode=safe`)
  - `dive_grab`: **21 KB** (MIT-SHM `XShmGetImage` → 96×54 P5, `XGetImage` fallback)
  - `dive_a11y`: **17 KB** (AT-SPI2 semantic element tree & action invoker)
- **Static & test gates:**
  - Qasida `check --dump-capabilities --dump-effects`: ok · `SELFTEST OK checks=22`
  - Blood `check`: ok · `test`: **11/11 passed** · `lint`: **`0 lint findings`**
- **IPC benchmark (`dive_agent bench 20`):**
  - Spawn-per-call: `1,229 µs/call` (`24,580 µs` total)
  - Persistent `std.sys.spawn_io` worker (`qasida_core serve`): **`35 µs/call`** (`706 µs` total) — **`35.1×` faster**
- **MIT-SHM capture benchmark (`dive_grab --bench 10` on 1280×1024):**
  - `XGetImage` fallback: `17,804 µs/frame` (17.8 ms)
  - **MIT-SHM `XShmGetImage`**: **`2,316 µs/frame` (2.3 ms)** — **`7.7×` faster**
- **Live watch-and-settle (`dive_agent watch 4 40 2`):**
  - `step=1`: `grab_us=4920`, `qasida_us=444`, `calm=1/2`
  - `step=2`: `grab_us=5035`, `qasida_us=350`, `calm=2/2` → **`WATCH_SETTLED step=2 calm=2/2`**
- **Warm framed HUD round-trip (`dive_ui` → `dive_agent repl --framed`):**
  - `open downloads`: **`ROUTE 289us` › `ENDORSE 88us` › `EXEC 0us`** (`377 µs` Qasida total)
  - `stop`: **`EXEC 124us`** end-to-end inside GTK3!

---

## Quickstart

```bash
# Build all 5 native binaries (qasida_core, dive_agent, dive_ui, dive_grab, dive_a11y)
make all

# Verify everything (checks, tests, 0-warning lint, E2E suite, IPC & MIT-SHM watch)
make verify

# Live MIT-SHM X11 watch-and-settle loop & AT-SPI2 UI grounding
./build/dive_agent watch 6 80 2
./build/dive_agent a11y 25
./build/dive_agent providers

# Persistent warm-worker REPL (35 us/call Qasida IPC + LIFO agenda)
./build/dive_agent repl
./build/dive_agent repl --live --yes --provider ollama

# Launch the floating Dynamic Notch & Avatar HUD (warm framed REPL + live timeline)
./build/dive_ui --orb         # tiny floating mini avatar pill
./build/dive_ui --notch       # compact floating island
./build/dive_ui --acting --goal "Draw a house with a red roof" --caption "Drawing the house"
./build/dive_ui --expanded    # full drawer with live timeline, Watch/A11y chips & 9 providers

# Package as Debian .deb (includes all 5 native binaries)
make deb
```

See [SETUP_GUIDE.md](SETUP_GUIDE.md) for full Linux Mint Xfce installation, BYOK/CLI provider setup, and troubleshooting.

## License

MIT — see [LICENSE](LICENSE).
