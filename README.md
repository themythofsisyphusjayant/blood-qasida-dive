# blood-qasida-dive

[![CI](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml/badge.svg)](https://github.com/themythofsisyphusjayant/blood-qasida-dive/actions/workflows/ci.yml)

A lightweight, voice-steerable **Linux X11/Xfce computer-use agent** inspired by [BUA Dive](https://github.com/AliSharjeell/BUADive) (open-source OpenAI Skydive alternative), rebuilt as a **hybrid native [Blood 0.0.28](https://github.com/anomalyco/blood) + [Qasida 3.0.1](https://github.com/themythofsisyphusjayant/RED-MOON-)** application.

Total compiled native footprint: **804 KB** (`dive_agent` **735 KB** + `qasida_core` **69 KB**) — zero external Blood dependencies, **0 lint findings**, **zero Python/Node runtime required** to execute.

---

## Architecture

```mermaid
flowchart LR
    Voice["Voice / Text Input<br/>(whisper-cli or CLI)"] --> Steer["Blood: WordSteerer<br/>~3-word stride + prepare/hold/stop"]
    Steer --> Route["Qasida: intent_router.fg<br/>fast-path local routing"]
    Route -- "MATCH (0 LLM turns)" --> Gate["Qasida: safety_gate.fg<br/>Untrusted&lt;T&gt; + endorse(...)"]
    Route -- "LLM" --> Agenda["Blood: TaskAgenda (LIFO)<br/>+ pre-compaction (turn 7/10)"]
    Agenda --> Plan["Blood: provider.blood<br/>mock or BYOK OpenAI-compat"]
    Plan --> Gate
    Gate -- "ALLOW" --> X11["Blood: desktop_x11.blood<br/>safe argv (xdotool, xdg-open, wpctl, wmctrl)"]
    Gate -- "DENY" --> Trace["Blood: trace.jsonl<br/>qasida_us / tool_us / model_us"]
    X11 --> CV["Qasida: cv_watch.fg<br/>96x54 luma + Sobel + 48-tile mask"]
    CV --> Trace
```

### Split of Responsibilities

| Layer | Language | Files | Role |
|---|---|---|---|
| **CV Change Detector** | **Qasida 3.0.1** | `qasida_core/cv_watch.fg` | 96×54 luma + 3×3 Sobel edges, 8×6 (48-tile) dirty mask, dirty bounding box, P2/P5/P6 PNM loader, window-switch detection |
| **Fast-Path Intent Router** | **Qasida 3.0.1** | `qasida_core/intent_router.fg` | Zero-model-turn routing for folders, apps, URLs, volume, media, scrolling, workspaces, and control signals (`stop`, `hold`, `resume`, `scratch that`, `don't do the previous task`) |
| **Taint & Endorsement Gate** | **Qasida 3.0.1** | `qasida_core/safety_gate.fg` | Wraps every external/model value in `Untrusted<str>` and requires explicit `endorse(...)` validation (allowlisted apps/keys/URLs, blocks `; \| & $(`, path traversal `..`, `~/.ssh`, raw `shell`) |
| **Shared Types & Qasida Bridge** | **Blood 0.0.28** | `apps/dive_core/src/` | Config, `CvFramePair`, protocol parsers, safe-argv subprocess bridge (never `sh -c`) |
| **Streaming Steerer** | **Blood 0.0.28** | `apps/dive_agent/src/steerer.blood` | Incremental ~3-word partial transcript emitter with monotonic revisions, incomplete lead-in holdback, fast 2-word commands, and instant `stop`/`hold` |
| **Interruptible Task Agenda** | **Blood 0.0.28** | `apps/dive_agent/src/agenda.blood` | LIFO stack supporting nested interrupts, `"don't do the previous task"`, and `"scratch that"` resume |
| **Harness & Pre-Compaction** | **Blood 0.0.28** | `apps/dive_agent/src/harness.blood` | Ties together routing, `Untrusted<T>` endorsement, planner fallback, turn 7/10 pre-compaction rollover, and monotonic `std.sys.Clock` latency tracing |
| **Linux X11/Xfce Backend** | **Blood 0.0.28** | `apps/dive_agent/src/desktop_x11.blood` | Safe-argv dispatch to `xdg-open`, `setsid`, `xdotool`, `wpctl`/`pactl`, `playerctl`, `wmctrl`, `scrot`, plus deterministic `--dry-run` default |
| **Planner Adapter** | **Blood 0.0.28** | `apps/dive_agent/src/provider.blood` | Offline `mock` planner + BYOK OpenAI-compatible `/chat/completions` via `curl` + `$DIVE_API_KEY` |

---

## Verified Results (Ubuntu 24.04 x86_64)

Measured on this build (`./scripts/verify.sh`):

- **Binaries:** `build/dive_agent` **735 KB** (Blood 0.0.28) + `build/qasida_core` **69 KB** (Qasida 3.0.1, `mode=safe`)
- **Static checks:** `blood check` ok, `blood lint` **0 lint findings**, `qasida check --dump-capabilities --dump-effects` ok
- **Tests:** Qasida `SELFTEST OK checks=15`, Blood `9/9 passed` (`0 failed`, `0 refused`)
- **CV diff latency (`qasida_core`, 96×54 P5/P6):**
  - Identical P5 PGM frames: `changed=false`, `tiles=0/48`, **434 µs**
  - Local 24×18 rect delta (P5 PGM): `changed=true`, `widespread=false`, `tiles=12/48`, `bbox=12,9,48,36`, `mask=0x000c1e1e0c00`, **443 µs**
  - Full-frame RGB change (P6 PPM): `changed=true`, `widespread=true`, `tiles=48/48`, `mask=0xffffffffffff`, **737 µs**
  - Window switch: `changed=true`, `widespread=true`, `win_switch=true`, **425 µs**
- **End-to-end Blood → Qasida round-trip (`trace.jsonl`):** ~**2.4–2.8 ms** (includes subprocess spawn + intent route + `Untrusted<T>` endorsement)
- **Safety gate:** denied `firefox; rm -rf /`, `~/.ssh/id_rsa`, and raw `shell` actions

---

## Honest Scope & Limits vs BUA Dive

- **Linux X11/Xfce target** (pairs naturally with [`mint-blood-suite`](https://github.com/themythofsisyphusjayant/mint-blood-suite)), not Windows UI Automation.
- **AT-SPI accessibility tree walking**, **floating GTK3 notch overlay**, **wake-word**, and **Piper TTS** are not yet wired into this v0.1.0 repo; voice input uses the optional `scripts/voice_stream.sh` (`whisper-cli` + PipeWire/ALSA).
- **Pre-alpha toolchains:** Blood `0.0.28` and Qasida `3.0.1` are actively evolving; keep API keys in env vars only (`DIVE_API_KEY`) and default to dry-run until you confirm actions with `--live`.
- **Subprocess IPC:** Blood currently spawns `qasida_core` per command (~2.5 ms total). A persistent stdio worker loop or `--shared` C FFI link can eliminate spawn overhead if needed for 30 Hz CV polling.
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
# Check environment & Qasida core health
./build/dive_agent doctor

# Dry-run fast-path command (routed & endorsed by Qasida, 0 LLM turns)
./build/dive_agent run "Can you open Downloads?"

# Live X11 execution
./build/dive_agent run --live "open terminal"

# BYOK OpenAI-compatible planning (optional)
export DIVE_PROVIDER=openai
export DIVE_API_KEY=sk-...
export DIVE_MODEL=gpt-4o-mini
./build/dive_agent run "open youtube and play lo-fi"

# Test Untrusted<T> safety gate directly
./build/dive_agent validate open_app "firefox; rm -rf /"
./build/dive_agent validate open_path "~/.ssh/id_rsa"
./build/dive_agent validate open_app "firefox"

# Compare two 96x54 PNM frames (P2/P5/P6)
./build/dive_agent cv-diff prev.pgm curr.pgm 1 1

# Demo ~3-word streaming steerer & interruptible LIFO agenda
./build/dive_agent steer "open | open youtube and | open youtube and go to | open youtube and go to blood"
./build/dive_agent agenda-demo

# Inspect recent JSONL latency trace
./build/dive_agent trace 10
```

## License

MIT — see [LICENSE](LICENSE).
