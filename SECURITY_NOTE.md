# Security Model & Threat Boundaries

`blood-qasida-dive` controls real desktop applications, mouse/keyboard input, and external LLM planners. Safety is enforced across three independent layers:

## 1. Qasida `Untrusted<T>` Endorsement Gate (`qasida_core/safety_gate.fg`)
- Every action originating from voice transcripts, CLI text, or LLM responses is wrapped in `Untrusted<str>`.
- Deterministic validators enforce strict allowlists for apps, keys, paths, URLs, coordinates, and control signals before calling `endorse(...)`.
- Shell metacharacters (`;`, `|`, `&`, `` ` ``, `$(`, `<`, `>`, newlines), path traversal (`..`), sensitive paths (`~/.ssh`, `~/.gnupg`, `~/.aws`, `/etc/shadow`, `/etc/passwd`, `id_rsa`), and raw `shell` commands are always denied.

## 2. Blood Safe-Argv Dispatch (`apps/dive_agent/src/desktop_x11.blood`)
- All external desktop invocations (`xdg-open`, `setsid`, `xdotool`, `wpctl`, `pactl`, `playerctl`, `wmctrl`, `scrot`) use explicit argv arrays via `std.sys.command(...)` — never `sh -c`.

## 3. Consent Policy (`apps/dive_agent/src/consent.blood`)
- Default execution mode is `--dry-run` (previews actions without mutating the desktop).
- Under `--live`, high-risk actions (`type`, `click`, `alt+F4`, `ctrl+w`) are blocked by `ConsentPolicy` unless explicitly approved with `--yes`.

## Honest Pre-Alpha Limits
- **Blood `0.0.28` and Qasida `3.0.1` are pre-alpha toolchains.** Do not run untrusted agent prompts against sensitive production systems or secrets.
- API keys are read strictly from the `DIVE_API_KEY` environment variable and are never written to `trace.jsonl` or disk.
- Prompt persuasion (social-engineering the LLM into picking an *allowlisted* action at the wrong moment) is not solved by allowlists — use `ConsentPolicy` and review `dive_agent trace` after live runs.
