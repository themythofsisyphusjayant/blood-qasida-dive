# Contributing to blood-qasida-dive

Thanks for helping improve **blood-qasida-dive**!

## Development Loop

1. **Toolchains:**
   - Blood `0.0.28`: `curl -fsSL https://blood-lang.org/install.sh | sh`
   - Qasida `3.0.1`: `pip install qasida==3.0.1`
   - GTK3 headers (for `dive_ui`): `sudo apt-get install -y clang pkg-config libgtk-3-dev`
2. **Checks before opening a PR:**
   ```bash
   make check
   make test
   make lint
   make verify
   ```
3. **Code Standards:**
   - Keep `dive_core` and `dive_agent` **100% pure Blood `std`** with zero external Blood dependencies.
   - Maintain **`0 lint findings`** on `blood lint`.
   - Never invoke `sh -c` or concatenate untrusted text into shell commands — always pass argv arrays and route actions through Qasida's `Untrusted<T>` endorsement gate (`qasida_core/safety_gate.fg`).
   - High-risk live actions (`type`, `click`, `alt+F4`, `ctrl+w`) must stay gated behind `ConsentPolicy` (`--yes`).
   - Keep `qasida_core/` self-contained so the self-hosted `qasida-hosted` binary compiles without requiring a relative `./stdlib` symlink.
