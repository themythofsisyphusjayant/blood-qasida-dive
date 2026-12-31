#!/usr/bin/env bash
set -euo pipefail

VERSION="${1:-0.9.1}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
DIST="$ROOT/dist"
PKG_NAME="blood-qasida-dive_${VERSION}_amd64"
STAGE="$DIST/$PKG_NAME"

rm -rf "$STAGE"
mkdir -p "$STAGE/DEBIAN" "$STAGE/usr/local/bin" "$STAGE/usr/share/applications" "$STAGE/usr/local/share/blood-qasida-dive/scripts" "$STAGE/usr/share/doc/blood-qasida-dive"

install -m 0755 "$ROOT/build/qasida_core" "$STAGE/usr/local/bin/qasida_core"
install -m 0755 "$ROOT/build/dive_agent" "$STAGE/usr/local/bin/dive_agent"
if [ -x "$ROOT/build/dive_ui" ]; then
    install -m 0755 "$ROOT/build/dive_ui" "$STAGE/usr/local/bin/dive_ui"
fi
if [ -x "$ROOT/build/dive_grab" ]; then
    install -m 0755 "$ROOT/build/dive_grab" "$STAGE/usr/local/bin/dive_grab"
fi
if [ -x "$ROOT/build/dive_a11y" ]; then
    install -m 0755 "$ROOT/build/dive_a11y" "$STAGE/usr/local/bin/dive_a11y"
fi
install -m 0755 "$ROOT/packaging/dive-hotkey.sh" "$STAGE/usr/local/bin/dive-hotkey"
install -m 0755 "$ROOT/scripts/voice_stream.sh" "$STAGE/usr/local/bin/dive-voice"
install -m 0644 "$ROOT/packaging/dive-notch.desktop" "$STAGE/usr/share/applications/blood-qasida-dive-notch.desktop"
install -m 0755 "$ROOT/scripts/voice_stream.sh" "$STAGE/usr/local/share/blood-qasida-dive/scripts/voice_stream.sh"
install -m 0644 "$ROOT/README.md" "$ROOT/SETUP_GUIDE.md" "$ROOT/SECURITY_NOTE.md" "$ROOT/LICENSE" "$STAGE/usr/share/doc/blood-qasida-dive/"

cat > "$STAGE/DEBIAN/control" <<EOF
Package: blood-qasida-dive
Version: ${VERSION}
Section: utils
Priority: optional
Architecture: amd64
Maintainer: Jayant Dubey <https://github.com/themythofsisyphusjayant>
Depends: libc6, libgtk-3-0, libx11-6, libxext6, libatspi2.0-0, xdotool, xdg-utils, curl
Recommends: wmctrl, scrot, xfce4-terminal, mousepad, pulseaudio-utils, pipewire-bin, alsa-utils, playerctl, speech-dispatcher
Description: Voice-steerable Linux X11/Xfce computer-use agent (Blood + Qasida)
 Hybrid native Blood 0.0.28 + Qasida 3.0.1 desktop agent inspired by BUA Dive,
 featuring MIT-SHM 2ms X11 capture, 96x54 Sobel CV change/settle detection,
 AT-SPI2 semantic element grounding, Untrusted<T> endorsement gating,
 Risk-tier ConsentPolicy, LIFO task agenda, and GTK3 Dynamic Notch HUD.
EOF

mkdir -p "$DIST"
dpkg-deb --build --root-owner-group "$STAGE" "$DIST/${PKG_NAME}.deb"
rm -rf "$STAGE"
ls -lh "$DIST/${PKG_NAME}.deb"
