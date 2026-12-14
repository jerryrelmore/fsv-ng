#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$(readlink -f -- "$0")")"
if [[ $EUID -eq 0 ]]; then echo 'Run as your desktop user, not with sudo.' >&2; exit 1; fi
if pgrep -u "$(id -u)" -x fsv-ng >/dev/null; then
    echo 'Close FSV-NG before uninstalling.' >&2; exit 1
fi
base="${XDG_DATA_HOME:-$HOME/.local/share}"
bin="$HOME/.local/bin/fsv-ng"
if [[ -L "$bin" && "$(readlink "$bin")" == "$base/fsv-ng/run.sh" ]]; then
    bash ./uninstall-python.sh
else
    bash ./native/uninstall-native.sh
fi
