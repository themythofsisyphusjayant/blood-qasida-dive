# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)

A voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) and OpenAI Skydive / Muse, rebuilt natively in **[Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)**.

- **Total 3-binary native footprint:** **1.43 MB** (`dive_agent` **795 KB** + `dive_ui` **563 KB** Cairo/GTK3 Notch HUD + `qasida_core` **77 KB**)
- **Persistent worker IPC:** **40 µs/call** (`31.7×` faster than spawn-per-call via Blood's linear `std.sys.spawn_io` pipes!)
- **Static discipline:** zero external Blood dependencies, **`0 lint findings`** on `blood lint`, zero Python/Node runtime required to execute.

> **Docs:** [SETUP_GUIDE.md](SETUP_GUIDE.md) · [SECURITY_NOTE.md](SECURITY_NOTE.md) · [CONTRIBUTING.md](CONTRIBUTING.md)

---

## Live Dynamic Notch & Mascot Avatar (`dive_ui`)

Rendered purely in **native Blood `0.0.28` + Cairo/GTK3 FFI (`563 KB`)** — featuring the animated **blue cursor mascot avatar** (with breathing float & blinking pill eyes), **13-bar live activity waveform**, **high-contrast white `Acting` pill with rotating 8-dot spinner**, **circular coral-red Stop button**, **bold centered live caption**, and **OpenAI Skydive / Muse aurora spectrum ribbon**:

<p align="center">
  <img src="docs/screenshots/notch-avatar-demo.gif" alt="Animated Dynamic Notch and blue cursor mascot avatar running live on Linux X11" width="580" />
</p>

| Acting Island (`dive_ui --acting`) | Expanded Command Drawer (`dive_ui --expanded`) |
|---|---|
| ![Acting Dynamic Notch](docs/screenshots/notch-acting.png) | ![Expanded Dynamic Notch Drawer](docs/screenshots/notch-drawer-crop.png) |

---

## Architecture

```mermaid
flowchart LR
    UI["Blood + Cairo/GTK3: dive_ui<br/>Avatar, Waveform, Status Pill, Aurora"] --> Agent["Blood: dive_agent<br/>WordSteerer + TaskAgenda (LIFO)"]
    Voice["Voice / Text<br/>(whisper-cli or CLI)"] --> Agent
    Agent -- "std.sys.spawn_io<br/>40 us/call (31.7x faster)" --> QServe["Qasida: qasida_core serve<br/>intent_router.fg + safety_gate.fg + cv_watch.fg"]
    QServe -- "MATCH (0 LLM turns)" --> Gate["Untrusted&lt;T&gt; + endorse(...)"]
    QServe -- "LLM" --> Plan["provider.blood<br/>mock, BYOK, opencode, claude, codex"]
    Plan --> Gate
    Gate -- "ALLOW" --> Consent["Blood: consent.blood<br/>ConsentPolicy (low/high, --yes)"]
    Consent -- "APPROVED" --> X11["Blood: desktop_x11.blood + ui_tree.blood<br/>safe argv, pointer, wait-for/wait-gone"]
    Gate -- "DENY" --> Trace["trace.jsonl<br/>qasida_us / tool_us / model_us"]
    Consent -- "BLOCKED" --> Trace
    X11 --> QServe
```

### Split of Responsibilities

| Component | Language | Files | Role |
|---|---|---|---|
| **Dynamic Notch & Avatar HUD** | **Blood 0.0.28 + GTK3/Cairo** | `apps/dive_ui/` | Floating OLED `#050507` notch pill, animated blue cursor mascot avatar with blinking eyes, 13-bar waveform, rotating 8-dot white status pill, Skydive/Muse aurora ribbon, circular Stop button, `Live`/`--yes` toggles, `SIGUSR1` toggle, `Esc` quit |
| **CV Change & Settle Detector** | **Qasida 3.0.1** | `qasida_core/cv_watch.fg`, `main.fg` | 96×54 luma + 3×3 Sobel edges, 8×6 (48-tile) dirty mask, dirty bounding box, P2/P5/P6 PNM loader, window-switch detection, `cv-settle` streak check |
| **Persistent Worker (`serve`)** | **Qasida 3.0.1** | `qasida_core/main.fg` | Stdin/stdout tab-delimited worker (`PING`, `ROUTE`, `VALIDATE`, `CVDIFF`, `QUIT`) |
| **Fast-Path Intent Router** | **Qasida 3.0.1** | `qasida_core/intent_router.fg` | Zero-model-turn routing for folders, apps, URLs, volume, media, scrolling, workspaces, and control signals (`stop`, `hold`, `resume`, `scratch that`, `don't do the previous task`) |
| **Taint & Endorsement Gate** | **Qasida 3.0.1** | `qasida_core/safety_gate.fg` | Wraps every external/model value in `Untrusted<str>` and requires explicit `endorse(...)` validation (blocks `; \| & $(`, `..`, `~/.ssh`, raw `shell`) |
| **Linear Worker Client & Bridge** | **Blood 0.0.28** | `apps/dive_core/src/` | `QasidaWorker` (`linear struct` over `std.sys.spawn_io` + `stdbuf -oL`), `CvFramePair`, safe-argv subprocess bridge, `qasida_cv_settle` |
| **UI Tree & Semantic Waits** | **Blood 0.0.28** | `apps/dive_agent/src/ui_tree.blood` | `wmctrl -lG` compact `w1`, `w2` window snapshots + `wait-for` / `wait-gone` semantic polling |
| **Consent Gate** | **Blood 0.0.28** | `apps/dive_agent/src/consent.blood` | `ConsentPolicy` risk-tier gate blocking high-risk live actions (`type`, `click`, `alt+F4`, `ctrl+w`) unless `--yes` is passed |
| **Streaming Steerer & Agenda** | **Blood 0.0.28** | `steerer.blood`, `agenda.blood` | ~3-word partial transcript emitter + interruptible LIFO task stack (`scratch that`, `don't do the previous task`) |
| **Harness, Bench & X11 Backend** | **Blood 0.0.28** | `harness.blood`, `bench.blood`, `desktop_x11.blood` | Turn 7/10 pre-compaction rollover, monotonic `std.sys.Clock` tracing, `bench` IPC profiler, safe-argv X11 dispatch, live `pointer` context |
| **Planner Adapters** | **Blood 0.0.28** | `apps/dive_agent/src/provider.blood` | `mock`, BYOK OpenAI-compatible HTTP (`curl` + `$DIVE_API_KEY`), and CLI adapters (`opencode`, `claude`, `codex`) |

---

## Verified Benchmarks (Ubuntu 24.04 x86_64)

- **Native binary sizes:**
  - `build/dive_agent`: **795 KB**
  - `build/dive_ui`: **563 KB** (Cairo/GTK3 FFI Dynamic Notch + Avatar HUD)
  - `build/qasida_core`: **77 KB** (self-hosted Qasida `3.0.1`, `mode=safe`)
- **Static & test gates:**
  - Qasida `check --dump-capabilities --dump-effects`: ok · `SELFTEST OK checks=18`
  - Blood `check`: ok · `test`: **10/10 passed** · `lint`: **`0 lint findings`**
- **IPC benchmark (`dive_agent bench 50`):**
  - Spawn-per-call: `1271 µs/call` (`63,584 µs` total)
  - Persistent `std.sys.spawn_io` worker (`qasida_core serve`): **`40 µs/call`** (`2,038 µs` total) — **`31.7×` faster**
- **Qasida 96×54 CV diff & settle latency (`qasida_core`):**
  - Identical P5 PGM: **375 µs** · 24×18 rect delta: **355 µs** · Full-frame P6 PPM: **674 µs** · 4-frame `cv-settle`: **720 µs**
- **Real X11 desktop test (`DISPLAY=:99`):**
  - Launched real `mousepad`, blocked `firefox; rm -rf /` (`Untrusted<T>`), blocked live `close window` (`ConsentPolicy`), sent endorsed `alt+F4` with `--yes` (popped Mousepad's `Save Changes` dialog), captured `/tmp/dive_capture.png`, and ran real `433 µs` Sobel CV diff on the live X11 screenshots.

---

## Quickstart

```bash
# Build all 3 native binaries (qasida_core, dive_agent, dive_ui)
make all

# Verify everything (checks, tests, 0-warning lint, E2E suite, IPC benchmark)
make verify

# Launch the floating Dynamic Notch & Avatar HUD
./build/dive_ui --notch       # compact floating island
./build/dive_ui --acting --goal "Draw a house with a red roof" --caption "Drawing the house"
./build/dive_ui --expanded    # full command drawer with live output & quick chips

# Package as Debian .deb
make deb
```

See [SETUP_GUIDE.md](SETUP_GUIDE.md) for full Linux Mint Xfce installation, BYOK/CLI provider setup, and troubleshooting.

## License

MIT — see [LICENSE](LICENSE).
