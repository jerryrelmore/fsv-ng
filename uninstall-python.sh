#!/usr/bin/env bash
set -euo pipefail
base="${XDG_DATA_HOME:-$HOME/.local/share}"; dest="$base/fsv-ng"; link="$HOME/.local/bin/fsv-ng"
if [[ -L "$link" && $(readlink "$link") == "$dest/run.sh" ]]; then rm -- "$link"; fi
rm -f -- "$base/applications/fsv-ng.desktop" "$base/icons/hicolor/scalable/apps/fsv-ng.svg"
# Only remove known installed application files; leave any unrelated files untouched.
rm -rf -- "$dest/fsvng"; rm -f -- "$dest/run.sh" "$dest/README.md" "$dest/LICENSE" "$dest/THIRD_PARTY.md"; rmdir -- "$dest" 2>/dev/null || true
printf 'FSV-NG removed. System dependencies were left installed.\n'
