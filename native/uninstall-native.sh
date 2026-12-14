#!/usr/bin/env bash
set -euo pipefail
dest="${XDG_DATA_HOME:-$HOME/.local/share}/fsv-ng-native"
bin="$HOME/.local/bin/fsv-ng"
if [[ -L "$bin" && "$(readlink "$bin")" == "$dest/fsv-ng" ]]; then
  rm -- "$bin"
  rm -f -- "${XDG_DATA_HOME:-$HOME/.local/share}/applications/fsv-ng.desktop" "${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/apps/fsv-ng.svg"
fi
rm -f -- "$dest/fsv-ng" "$dest/LICENSE" "$dest/README.md" "$dest/NATIVE-THIRD-PARTY.md"
rm -rf -- "$dest/licenses"
rmdir "$dest" 2>/dev/null || true
