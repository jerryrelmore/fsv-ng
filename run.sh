#!/usr/bin/env bash
set -euo pipefail
app_dir=$(dirname -- "$(readlink -f -- "$0")")
if [[ -z ${QT_QPA_PLATFORM:-} && -n ${DISPLAY:-} ]]; then
    export QT_QPA_PLATFORM=xcb
fi
export PYTHONPATH="$app_dir${PYTHONPATH:+:$PYTHONPATH}"
exec /usr/bin/python3 -m fsvng "$@"
