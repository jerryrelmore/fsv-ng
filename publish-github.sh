#!/usr/bin/env bash
set -euo pipefail
cd -- "$(dirname -- "$(readlink -f -- "$0")")"
repo=jerryrelmore/fsv-ng
visibility=--private
case "${1:-}" in '') ;; --public) visibility=--public ;; *) echo 'Usage: ./publish-github.sh [--public]' >&2; exit 2 ;; esac
for cmd in git gh; do command -v "$cmd" >/dev/null || { echo "Install $cmd first." >&2; exit 1; }; done
gh auth status --hostname github.com
[[ $(gh api user --jq .login) == jerryrelmore ]] || { echo 'Switch to the jerryrelmore GitHub account first.' >&2; exit 1; }
if [[ -e .git ]]; then echo 'This bootstrap is for a fresh extracted source directory; existing Git repository left untouched.' >&2; exit 1; fi
if gh repo view "$repo" --json nameWithOwner >/dev/null 2>&1; then echo "$repo already exists. Refusing to overwrite; clone it or review its contents first." >&2; exit 1; fi
# Check identity before creating any remote resources.
git var GIT_AUTHOR_IDENT >/dev/null
git var GIT_COMMITTER_IDENT >/dev/null
git init -b main
# Explicit allowlist: no SSH credentials, local configuration or scan data.
git add -- .gitignore .github README.md CHANGELOG.md fsv-ng.svg fsvng tests install.sh run.sh uninstall.sh publish-github.sh
# Preserve executable flags even when extracted from a non-POSIX filesystem.
git update-index --chmod=+x install.sh run.sh uninstall.sh publish-github.sh
git commit -m 'Initial FSV-NG v0.5.0 release'
git tag -a v0.5.0 -m 'FSV-NG v0.5.0'
gh repo create "$repo" "$visibility" --source=. --remote=origin --push --description '3D filesystem explorer for Ubuntu and SSH-enabled Linux devices'
git push origin refs/tags/v0.5.0
printf '\nRepository pushed: https://github.com/%s\nRelease workflow: https://github.com/%s/actions\n' "$repo" "$repo"
