# Setup Guide (Linux Mint Xfce / Ubuntu X11)

## Option 1 — Install Prebuilt `.deb`

Download `blood-qasida-dive_0.3.0_amd64.deb` from GitHub Actions artifacts (or build it via `./packaging/build-deb.sh 0.3.0`), then:

```bash
sudo apt install ./blood-qasida-dive_0.3.0_amd64.deb
dive_agent doctor
dive_ui --notch &
```

## Option 2 — Build From Source

```bash
# 1. System dependencies
sudo apt update
sudo apt install -y clang gcc pkg-config libgtk-3-dev curl python3 python3-venv \
    xdotool wmctrl xdg-open scrot curl

# 2. Blood 0.0.28
curl -fsSL https://blood-lang.org/install.sh | sh
export PATH="$HOME/.blood/bin:$PATH"

# 3. Qasida 3.0.1
python3 -m venv "$HOME/.venv/qasida"
"$HOME/.venv/qasida/bin/pip" install --upgrade pip qasida==3.0.1
export PATH="$HOME/.venv/qasida/bin:$PATH"

# 4. Build & verify
git clone https://github.com/themythofsisyphusjayant/blood-qasida-dive.git
cd blood-qasida-dive
make all
make verify
```

## Running the Native Dynamic Notch HUD (`dive_ui`)

```bash
# Starts floating top-center GTK3 Notch (collapsed pill by default)
./build/dive_ui --notch

# Toggle expanded/collapsed programmatically
pkill -USR1 -x dive_ui

# Quit
# Press Escape while focused, or click the × button
```

## Connecting an AI Provider (Optional)

By default `dive_agent` uses the offline `mock` planner so every command works with zero keys. To use a live model:

```bash
# BYOK OpenAI-compatible API
export DIVE_PROVIDER=openai
export DIVE_API_KEY="your-key"
export DIVE_MODEL="gpt-4o-mini"

# Or reuse an existing local CLI subscription
export DIVE_PROVIDER=opencode   # or: claude | codex
```

## Optional Offline Voice Input

Install `whisper.cpp` (`whisper-cli`) and a GGML model at `~/.local/share/whisper/ggml-base.en.bin`, then bind an Xfce global shortcut (e.g. `Super+Shift+D`) to:

```bash
/path/to/blood-qasida-dive/scripts/voice_stream.sh
```

## Troubleshooting

- **`qasida_bin: unavailable`**: Run from the repo root, or set `export DIVE_QASIDA_BIN=/usr/local/bin/qasida_core`.
- **`BLOCKED (high)`**: Expected under `--live` for `type`, `click`, `alt+F4`, `ctrl+w`. Pass `--yes` only after verifying the target window.
- **`POINTER unavailable`**: Ensure `DISPLAY` is set and `xdotool` is installed.
