#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$(readlink -f -- "$0")")"
if [[ $EUID -eq 0 ]]; then echo 'Run as your desktop user, not with sudo.' >&2; exit 1; fi
if [[ $# -gt 1 || ( $# -eq 1 && ${1:-} != --deps ) ]]; then
    echo 'Usage: ./install.sh [--deps]' >&2; exit 1
fi
if [[ ${1:-} == --deps ]]; then
    sudo apt update
    sudo apt install -y build-essential cmake git pkg-config libssh2-1-dev libgl1-mesa-dev libasound2-dev libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev fonts-dejavu-core
fi
for cmd in cmake ctest git cc pkg-config; do
    command -v "$cmd" >/dev/null || { echo "Missing $cmd; run ./install.sh --deps." >&2; exit 1; }
done
if pgrep -u "$(id -u)" -x fsv-ng >/dev/null; then
    echo 'Close FSV-NG before installing an update.' >&2; exit 1
fi
jobs="${FSV_BUILD_JOBS:-4}"
cmake -S native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel "$jobs"
ctest --test-dir build --output-on-failure
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
cmake --install build --prefix "$stage"
install -m 755 native/install-native.sh native/uninstall-native.sh "$stage/"
if pgrep -u "$(id -u)" -x fsv-ng >/dev/null; then
    echo 'Close FSV-NG before installing an update.' >&2; exit 1
fi
# Install only after a successful build and test; retain the stable desktop identity.
bash "$stage/install-native.sh"
"$HOME/.local/bin/fsv-ng" --version
