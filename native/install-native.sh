#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "${BASH_SOURCE[0]}")"
[[ -x ./fsv-ng ]] || { echo "Run this from the extracted Linux binary release."; exit 1; }
if ldd ./fsv-ng | grep -q 'not found'; then
  echo "Missing system graphics/SSH libraries. On Ubuntu: sudo apt install libssh2-1t64 libgl1 libx11-6 libxrandr2 libxi6 libxcursor1 libxinerama1 libasound2t64"
  exit 1
fi
dest="${XDG_DATA_HOME:-$HOME/.local/share}/fsv-ng-native"
bin="$HOME/.local/bin/fsv-ng"
desktop="${XDG_DATA_HOME:-$HOME/.local/share}/applications/fsv-ng.desktop"
icon="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/apps/fsv-ng.svg"
mkdir -p "$dest" "$(dirname "$bin")" "$(dirname "$desktop")" "$(dirname "$icon")"
if [[ -e "$bin" && ! -L "$bin" ]]; then echo "Existing non-symlink at $bin; remove it manually."; exit 1; fi
if [[ -L "$bin" ]]; then
  old="$(readlink "$bin")"
  case "$old" in "$dest/fsv-ng"|"${XDG_DATA_HOME:-$HOME/.local/share}/fsv-ng/run.sh") ;; *) echo "Existing unrelated symlink at $bin"; exit 1;; esac
fi
install -m 755 fsv-ng "$dest/fsv-ng"
install -m 644 LICENSE README.md NATIVE-THIRD-PARTY.md "$dest/"
install -m 644 fsv-ng.svg "$icon"
[[ ! -d licenses ]] || cp -r licenses "$dest/"
ln -sfn "$dest/fsv-ng" "$bin"
cat > "$desktop" <<EOF
[Desktop Entry]
Type=Application
Name=FSV-NG
Comment=3D filesystem explorer
Icon=fsv-ng
StartupWMClass=fsv-ng
Exec="$dest/fsv-ng"
Terminal=false
Categories=System;FileManager;
EOF
command -v update-desktop-database >/dev/null && update-desktop-database "$(dirname "$desktop")" || true
command -v gtk-update-icon-cache >/dev/null && gtk-update-icon-cache -f -t "${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor" >/dev/null 2>&1 || true
echo "Installed $bin (native; no Python runtime)."
