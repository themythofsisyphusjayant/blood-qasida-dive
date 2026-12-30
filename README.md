# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)

A voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) and OpenAI Skydive / Muse, rebuilt natively in **[Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)**.

- **Total 3-binary native footprint:** **1.47 MB** (`dive_agent` **815 KB** + `dive_ui` **571 KB** Cairo/GTK3 Notch HUD + `qasida_core` **81 KB**)
- **Persistent worker IPC (`std.sys.spawn_io`):** **`36 µs/call`** (**`36.1×` faster** than spawn-per-call; `89 µs` warm route + `Untrusted<T>` endorsement inside `dive_agent repl`)
- **Static discipline:** zero external Blood dependencies, **`0 lint findings`** on `blood lint`, zero Python/Node runtime required to execute.

> **Docs:** [SETUP_GUIDE.md](SETUP_GUIDE.md) · [SECURITY_NOTE.md](SECURITY_NOTE.md) · [CONTRIBUTING.md](CONTRIBUTING.md)

---

## Live Dynamic Notch & Mascot Avatar (`dive_ui`)

Rendered purely in **native Blood `0.0.28` + Cairo/GTK3 FFI (`571 KB`)** with a **`cairo_region_t` rounded X11 shape mask** (crisp floating corners even on non-composited Openbox/Xfce!) — featuring the animated **blue cursor mascot avatar** (breathing float & blinking pill eyes), **13-bar live activity waveform**, **high-contrast white `Acting` pill with rotating 8-dot spinner**, **circular coral-red Stop button**, **bold centered live caption**, **OpenAI Skydive / Muse aurora spectrum ribbon**, **live provider selector (`mock`/`openai`/`opencode`/`claude`/`codex`)**, and **telemetry bar**:

<p align="center">
  <img src="docs/screenshots/notch-avatar-demo.gif" alt="Animated Dynamic Notch and blue cursor mascot avatar running live on Linux X11" width="580" />
</p>

<p align="center">
  <img src="docs/screenshots/notch-orb.png" alt="Mini Avatar Orb (--orb)" width="260" />
</p>

| Acting Island (`dive_ui --acting`) | Expanded Command Drawer (`dive_ui --expanded`) |
|---|---|
| ![Acting Dynamic Notch](docs/screenshots/notch-acting.png) | ![Expanded Dynamic Notch Drawer](docs/screenshots/notch-drawer-crop.png) |

---

## Why Hybrid Blood + Qasida vs Cloud-Only / Heavy Desktop Agents

| Dimension | `blood-qasida-dive` v0.4.0 (Measured) | Typical Cloud-Only / Heavy Agents |
|---|---|---|
| **Local binary footprint** | **1.47 MB** total (3 native binaries) | Tens of MB (e.g. Rust ~60 MB) or Electron/Python stacks |
| **Local intent routing + safety check** | **`36–89 µs`** warm IPC (**0 LLM tokens**) | Hundreds of ms to multiple seconds per cloud turn |
| **Visual change/settle check (96×54 Sobel)** | **`355–674 µs`** locally (**0 VLM tokens**) | Often sends repeated screenshots to cloud VLMs |
| **Taint / action safety model** | **Qasida `Untrusted<T>` + `endorse(...)`** + Blood **`ConsentPolicy`** (`--yes`) | Typically prompt-only or ad-hoc regex guards |
| **Window tiling & focus (`snap left`, `focus editor`)** | Instant local `wmctrl`/`xdotool` (0 LLM turns) | Multi-turn screenshot-and-click loops |
| **Open-ended visual reasoning** | Delegates to **BYOK / CLI** (`openai`, `opencode`, `claude`, `codex`) | Cloud frontier VLMs excel here out of the box |

*Honest note:* For open-ended reasoning over complex unseen UIs, cloud VLMs connected via `--provider` remain essential — `blood-qasida-dive` keeps the local reflex, vision-delta polling, safety gate, and HUD ultra-tiny and sub-millisecond so the LLM only handles what truly needs reasoning.

---

## Verified Benchmarks (Ubuntu 24.04 x86_64)

- **Native binary sizes:**
  - `build/dive_agent`: **815 KB**
  - `build/dive_ui`: **571 KB** (Cairo/GTK3 FFI Dynamic Notch + Avatar HUD + `--orb` mode)
  - `build/qasida_core`: **81 KB** (self-hosted Qasida `3.0.1`, `mode=safe`)
- **Static & test gates:**
  - Qasida `check --dump-capabilities --dump-effects`: ok · `SELFTEST OK checks=22`
  - Blood `check`: ok · `test`: **10/10 passed** · `lint`: **`0 lint findings`**
- **IPC benchmark (`dive_agent bench 40`):**
  - Spawn-per-call: `1,300 µs/call` (`52,037 µs` total)
  - Persistent `std.sys.spawn_io` worker (`qasida_core serve`): **`36 µs/call`** (`1,470 µs` total) — **`36.1×` faster**
- **Warm REPL (`dive_agent repl`):**
  - `snap left` → `[qasida-warm] window_op:snap_left` (**471 µs**)
  - `open downloads` → `[qasida-warm] open_path:~/Downloads` (**300 µs**)
  - `focus editor` → `[qasida-warm] window_op:focus:mousepad` (**89 µs**)
- **Qasida 96×54 CV diff & settle latency (`qasida_core`):**
  - Identical P5 PGM: **378 µs** · 24×18 rect delta: **411 µs** · Full-frame P6 PPM: **607 µs** · 4-frame `cv-settle`: **628 µs**

---

## Quickstart

```bash
# Build all 3 native binaries (qasida_core, dive_agent, dive_ui)
make all

# Verify everything (checks, tests, 0-warning lint, E2E suite, IPC benchmark)
make verify

# Persistent warm-worker REPL (36 us/call Qasida IPC + LIFO agenda)
./build/dive_agent repl
./build/dive_agent repl --live --yes

# Launch the floating Dynamic Notch & Avatar HUD
./build/dive_ui --orb         # tiny floating mini avatar pill
./build/dive_ui --notch       # compact floating island
./build/dive_ui --acting --goal "Draw a house with a red roof" --caption "Drawing the house"
./build/dive_ui --expanded    # full command drawer with provider selector & telemetry

# Package as Debian .deb
make deb
```

See [SETUP_GUIDE.md](SETUP_GUIDE.md) for full Linux Mint Xfce installation, BYOK/CLI provider setup, and troubleshooting.

## License

MIT — see [LICENSE](LICENSE).
