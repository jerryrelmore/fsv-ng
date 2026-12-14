#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$(readlink -f -- "$0")")"
if [[ $EUID -eq 0 ]]; then echo 'Run as your desktop user, not with sudo.' >&2; exit 1; fi
if [[ ${1:-} == --deps ]]; then
    sudo apt update
    sudo apt install -y python3 python3-numpy python3-pyqt6 python3-moderngl python3-paramiko python3-pyqt6.qtmultimedia libgl1 mesa-utils
elif [[ $# -ne 0 ]]; then echo 'Usage: ./install.sh [--deps]' >&2; exit 1; fi
/usr/bin/python3 -c 'import numpy, moderngl, paramiko; from PyQt6.QtOpenGLWidgets import QOpenGLWidget' || { echo 'Missing dependencies. Run ./install.sh --deps (Ubuntu Universe may need enabling).' >&2; exit 1; }
base="${XDG_DATA_HOME:-$HOME/.local/share}"
dest="$base/fsv-ng"; bin="$HOME/.local/bin"; applications="$base/applications"
mkdir -p "$dest" "$bin" "$applications" "$base/icons/hicolor/scalable/apps"
cp -r fsvng "$dest/"; install -m 755 run.sh "$dest/run.sh"; install -m 644 README.md "$dest/README.md"; install -m 644 LICENSE THIRD_PARTY.md "$dest/"
install -m 644 fsv-ng.svg "$base/icons/hicolor/scalable/apps/fsv-ng.svg"
# A symlink resolves to the installed application directory in run.sh.
if [[ -e "$bin/fsv-ng" && ! -L "$bin/fsv-ng" ]]; then echo "$bin/fsv-ng already exists; refusing to replace it." >&2; exit 1; fi
if [[ -L "$bin/fsv-ng" && $(readlink "$bin/fsv-ng") != "$dest/run.sh" ]]; then echo "$bin/fsv-ng points elsewhere; refusing to replace it." >&2; exit 1; fi
ln -sfn "$dest/run.sh" "$bin/fsv-ng"
/usr/bin/python3 - "$applications/fsv-ng.desktop" "$bin/fsv-ng" <<'PY'
import sys
from pathlib import Path
# Desktop Entry Exec quoting: percent field codes and reserved shell characters.
exe=sys.argv[2].replace('\\','\\\\').replace('"','\\"').replace('`','\\`').replace('$','\\$').replace('%','%%')
Path(sys.argv[1]).write_text(f'''[Desktop Entry]\nType=Application\nName=FSV-NG\nGenericName=3D File System Visualizer\nComment=Explore your files and directories in 3D\nExec="{exe}"\nIcon=fsv-ng\nTerminal=false\nCategories=Utility;FileTools;\nStartupNotify=true\n''')
PY
chmod 644 "$applications/fsv-ng.desktop"
if command -v update-desktop-database >/dev/null; then update-desktop-database "$applications" || true; fi
printf 'Installed FSV-NG. Launch from Applications or run:\n  %s\n' "$bin/fsv-ng"
