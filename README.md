# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)

A lightweight, voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) (open-source OpenAI Skydive alternative), rebuilt as a **hybrid native [Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)** application.

Total compiled native footprint: **824 KB** (`dive_agent` **747 KB** + `qasida_core` **77 KB**) — zero external Blood dependencies, **0 lint findings**, **zero Python/Node runtime required** to execute.

---

## Architecture

```mermaid
flowchart LR
    Voice["Voice / Text Input<br/>(whisper-cli or CLI)"] --> Steer["Blood: WordSteerer<br/>~3-word stride + prepare/hold/stop"]
    Steer --> Route["Qasida: intent_router.fg<br/>fast-path local routing"]
    Route -- "MATCH (0 LLM turns)" --> Gate["Qasida: safety_gate.fg<br/>Untrusted&lt;T&gt; + endorse(...)"]
    Route -- "LLM" --> Agenda["Blood: TaskAgenda (LIFO)<br/>+ pre-compaction (turn 7/10)"]
    Agenda --> Plan["Blood: provider.blood<br/>mock, BYOK, opencode, claude, codex"]
    Plan --> Gate
    Gate -- "ALLOW" --> Consent["Blood: consent.blood<br/>low / high risk tier (--yes)"]
    Consent -- "APPROVED" --> X11["Blood: desktop_x11.blood<br/>safe argv + pointer context"]
    Gate -- "DENY" --> Trace["Blood: trace.jsonl<br/>qasida_us / tool_us / model_us"]
    Consent -- "BLOCKED" --> Trace
    X11 --> CV["Qasida: cv_watch.fg + serve<br/>96x54 luma + Sobel + settle"]
    CV --> Trace
```

### Split of Responsibilities

| Layer | Language | Files | Role |
|---|---|---|---|
| **CV Change & Settle Detector** | **Qasida 3.0.1** | `qasida_core/cv_watch.fg`, `main.fg` | 96×54 luma + 3×3 Sobel edges, 8×6 (48-tile) dirty mask, dirty bounding box, P2/P5/P6 PNM loader, window-switch detection, `cv-settle` consecutive-calm streak detector |
| **Persistent Worker (`serve`)** | **Qasida 3.0.1** | `qasida_core/main.fg` | Stdin/stdout tab-delimited worker (`PING`, `ROUTE`, `VALIDATE`, `CVDIFF`, `QUIT`) eliminating subprocess spawn overhead for ~30 Hz CV polling |
| **Fast-Path Intent Router** | **Qasida 3.0.1** | `qasida_core/intent_router.fg` | Zero-model-turn routing for folders, apps, URLs, volume, media, scrolling, workspaces, and control signals (`stop`, `hold`, `resume`, `scratch that`, `don't do the previous task`) |
| **Taint & Endorsement Gate** | **Qasida 3.0.1** | `qasida_core/safety_gate.fg` | Wraps every external/model value in `Untrusted<str>` and requires explicit `endorse(...)` validation (allowlisted apps/keys/URLs, blocks `; \| & $(`, path traversal `..`, `~/.ssh`, raw `shell`) |
| **Shared Types & Qasida Bridge** | **Blood 0.0.28** | `apps/dive_core/src/` | Config, `CvFramePair`, protocol parsers, safe-argv subprocess bridge (never `sh -c`), `qasida_cv_settle` |
| **Consent Gate** | **Blood 0.0.28** | `apps/dive_agent/src/consent.blood` | `ConsentPolicy` risk-tier gate blocking high-risk live actions (`type`, `click`, `alt+F4`, `ctrl+w`) unless `--yes` is passed |
| **Streaming Steerer** | **Blood 0.0.28** | `apps/dive_agent/src/steerer.blood` | Incremental ~3-word partial transcript emitter with monotonic revisions, incomplete lead-in holdback, fast 2-word commands, and instant `stop`/`hold` |
| **Interruptible Task Agenda** | **Blood 0.0.28** | `apps/dive_agent/src/agenda.blood` | LIFO stack supporting nested interrupts, `"don't do the previous task"`, and `"scratch that"` resume |
| **Harness & Pre-Compaction** | **Blood 0.0.28** | `apps/dive_agent/src/harness.blood` | Ties together routing, `Untrusted<T>` endorsement, `ConsentPolicy`, planner fallback, turn 7/10 pre-compaction rollover, and monotonic `std.sys.Clock` latency tracing |
| **Linux X11/Xfce Backend** | **Blood 0.0.28** | `apps/dive_agent/src/desktop_x11.blood` | Safe-argv dispatch (`xdg-open`, `setsid`, `xdotool`, `wpctl`/`pactl`, `playerctl`, `wmctrl`, `scrot`), pointer & active window context (`pointer`), plus deterministic dry-run default |
| **Planner Adapters** | **Blood 0.0.28** | `apps/dive_agent/src/provider.blood` | Offline `mock` planner, BYOK OpenAI-compatible HTTP (`curl` + `$DIVE_API_KEY`), and CLI adapters (`opencode`, `claude`, `codex`) |

---

## Verified Results (Ubuntu 24.04 x86_64)

Measured on v0.2.0 (`./scripts/verify.sh`):

- **Binaries:** `build/dive_agent` **747 KB** (Blood 0.0.28) + `build/qasida_core` **77 KB** (Qasida 3.0.1, `mode=safe`)
- **Static checks:** `blood check` ok, `blood lint` **0 lint findings**, `qasida check --dump-capabilities --dump-effects` ok
- **Tests:** Qasida `SELFTEST OK checks=18`, Blood `10/10 passed` (`0 failed`, `0 refused`)
- **CV diff & settle latency (`qasida_core`, 96×54 P5/P6):**
  - Identical P5 PGM frames: `changed=false`, `tiles=0/48`, **375 µs**
  - Local 24×18 rect delta (P5 PGM): `changed=true`, `widespread=false`, `tiles=12/48`, `bbox=12,9,48,36`, `mask=0x000c1e1e0c00`, **374 µs**
  - Full-frame RGB change (P6 PPM): `changed=true`, `widespread=true`, `tiles=48/48`, `mask=0xffffffffffff`, **646 µs**
  - Window switch: `changed=true`, `widespread=true`, `win_switch=true`, **368 µs**
  - 4-frame `cv-settle 2` sequence: `SETTLED step=3 calm=2 last_tiles=0`, **741 µs total**
- **Persistent worker (`qasida_core serve`):** verified `PING` → `PONG`, `ROUTE` → `MATCH`, `VALIDATE` → `ALLOW`, `QUIT` → `BYE`
- **Consent & safety gates:** Qasida denied `firefox; rm -rf /`, `~/.ssh/id_rsa`, and raw `shell`; Blood consent gate blocked live `close window` (`key:alt+F4`) without `--yes`
- **Pointer context (`dive_agent pointer`):** reads live X11 cursor & window ID via `xdotool` (e.g. `POINTER x=640 y=512 window=543`)
- **End-to-end Blood → Qasida round-trip (`trace.jsonl`):** ~**2.5–2.7 ms** (subprocess spawn + route + `Untrusted<T>` endorsement)

---

## Honest Scope & Limits vs BUA Dive

- **Linux X11/Xfce target** (pairs naturally with [`mint-blood-suite`](https://github.com/themythofsisyphusjayant/mint-blood-suite)), not Windows UI Automation.
- **AT-SPI accessibility tree walking**, **floating GTK3 notch overlay**, **wake-word**, and **Piper TTS** are not yet wired into this v0.2.0 repo; voice input uses the optional `scripts/voice_stream.sh` (`whisper-cli` + PipeWire/ALSA).
- **Pre-alpha toolchains:** Blood `0.0.28` and Qasida `3.0.1` are actively evolving; keep API keys in env vars only (`DIVE_API_KEY`) and default to dry-run until you confirm actions with `--live` (and `--yes` for high-risk actions).
- **Subprocess bridge:** `dive_core` currently spawns `qasida_core` per CLI call (~2.5 ms); `qasida_core serve` is ready for persistent stdio integration in v0.3.0.
- **In-repo `Untrusted<T>` copy:** `safety_gate.fg` defines the exact `Untrusted<T>`/`endorse` struct & helper from Qasida's `stdlib/untrusted.fg` verbatim so the self-hosted `qasida-hosted` binary builds standalone without requiring a relative `./stdlib` symlink.

---

## Quickstart

### Requirements

- **Blood `0.0.28`**: `curl -fsSL https://blood-lang.org/install.sh | sh`
- **Qasida `3.0.1`**: `pip install qasida==3.0.1` (Python 3 + `gcc`/`clang`)
- **Optional Linux desktop tools**: `xdotool`, `wmctrl`, `xdg-open`, `scrot`, `wpctl`/`pactl`, `playerctl`, `curl`, `whisper-cli`

### Build & Verify

```bash
make all
make check
make test
make lint
make verify
```

### Usage

```bash
# Check environment, pointer, & Qasida core health
./build/dive_agent doctor
./build/dive_agent pointer

# Dry-run fast-path command (routed & endorsed by Qasida, 0 LLM turns)
./build/dive_agent run "Can you open Downloads?"

# Live X11 execution (high-risk actions like closing windows require --yes)
./build/dive_agent run --live "open terminal"
./build/dive_agent run --live "close window"        # blocked by consent gate
./build/dive_agent run --live --yes "close window"  # explicitly approved

# Multi-provider planning: mock | openai | opencode | claude | codex
export DIVE_PROVIDER=openai
export DIVE_API_KEY=sk-...
export DIVE_MODEL=gpt-4o-mini
./build/dive_agent run "open youtube and play lo-fi"

# Test Untrusted<T> safety gate directly
./build/dive_agent validate open_app "firefox; rm -rf /"
./build/dive_agent validate open_path "~/.ssh/id_rsa"
./build/dive_agent validate open_app "firefox"

# Compare two 96x54 PNM frames (P2/P5/P6) or detect visual settle
./build/dive_agent cv-diff prev.pgm curr.pgm 1 1
./build/dive_agent cv-settle 2 f0.pgm f1.pgm f2.pgm f3.pgm

# Persistent Qasida stdio worker
printf 'PING\nROUTE\tscroll down\nVALIDATE\topen_app\tfirefox\nQUIT\n' | ./build/qasida_core serve

# Demo ~3-word streaming steerer & interruptible LIFO agenda
./build/dive_agent steer "open | open youtube and | open youtube and go to | open youtube and go to blood"
./build/dive_agent agenda-demo

# Inspect recent JSONL latency trace
./build/dive_agent trace 10
```

## License

MIT — see [LICENSE](LICENSE).
