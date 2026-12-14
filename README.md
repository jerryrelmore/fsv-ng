# FSV-NG 0.5.1

A native, interactive 3D filesystem explorer for Ubuntu and Windows, inspired by Daniel Richard G.'s original fsv. Independent reimplementation, not an official upstream port; no original code or assets knowingly incorporated.

[![License: GPL v3](https://img.shields.io/badge/license-GPLv3-blue.svg)](LICENSE) [![Test and release](https://github.com/jerryrelmore/fsv-ng/actions/workflows/release.yml/badge.svg)](https://github.com/jerryrelmore/fsv-ng/actions/workflows/release.yml)

MapV and TreeV • size-based geometry • shadows • first-person walking and flying • live monitoring • file previews • SSH/SFTP LAN exploration.

## Download and install

Get the platform package from [GitHub Releases](https://github.com/jerryrelmore/fsv-ng/releases). OpenGL 3.3 or newer and a current GPU driver are required. Windows support is new; graphical and hardware compatibility are not yet established.

### Ubuntu 26.04 Desktop

```bash
sudo apt install git
git clone https://github.com/jerryrelmore/fsv-ng.git
cd fsv-ng
git checkout v0.5.1
./install.sh --deps
~/.local/bin/fsv-ng
```

Or extract the release tarball and run the installer. Check the SHA-256 checksum before extracting. Upgrade by checking out the next tag and rerunning the installer. To uninstall, run `./uninstall.sh` from the source directory; shared dependencies are retained. No Docker or root-level runtime is needed.

### Windows 10/11 x64 (initial support)

1. Install 64-bit Python 3.12 from https://www.python.org/downloads/windows/ with the Python Launcher (py.exe).
2. Download and extract `fsv-ng-0.5.1-windows-x64.zip` into a user-writable folder (e.g. Documents).
3. Double-click `install-windows.cmd` to install dependencies into a local virtual environment. Internet access is required for pip.
4. Double-click `run-windows.cmd` to start FSV-NG. Or run `run-windows.cmd C:\Users\Public` from Command Prompt.

This is a Windows-native source package, not a prebuilt standalone executable. Optionally run `build-windows.cmd` after installation to generate `dist\FSV-NG\FSV-NG.exe` locally; keep its accompanying files. The frozen build is experimental and not part of the published release. Uninstall by closing FSV-NG and deleting its extracted directory (provided you have not stored unrelated files there). No administrator rights are needed. To upgrade, extract the next release into a new folder.

To verify a download, run `Get-FileHash .\fsv-ng-0.5.1-windows-x64.zip -Algorithm SHA256` in PowerShell and compare with the adjacent checksum asset.

For LAN access on Windows, use the Windows OpenSSH client to connect once and verify the server fingerprint with the administrator. Set up key authentication using your existing key or a newly generated key; Paramiko uses default keys and supported agents, not arbitrary SSH configuration. Never overwrite existing keys. The location bar accepts `sftp://username@192.168.1.50/data`. NTFS junctions and reparse points are not recursively followed. Qt uses the native Windows watcher with periodic refresh fallback. Windows graphics depend on an OpenGL-capable driver; remote desktop and virtual machines may not supply OpenGL 3.3.

## License and contributions

GPL-3.0-only. See [LICENSE](LICENSE), [third-party dependencies](THIRD_PARTY.md), [contributing](CONTRIBUTING.md) and [security policy](SECURITY.md). No telemetry or remote shell execution is included; application scans and previews are read-only.

## What's new in 0.5.0 (includes 0.4.0)

### Live filesystem monitoring

Enabled by default (View → Live filesystem monitoring). On Linux, Qt's filesystem watcher uses inotify where available. Up to 1,024 directories and a combined 2,048 watched paths are registered; events trigger a debounced scan after 1.2 seconds. A 30-second polling fallback covers unwatched paths, dropped events and SFTP. All scans run on a worker thread; the current directory remains usable while scanning. Changes are detected by comparing size, type and modification time, not file contents. The activity dock shows detected creations, modifications and deletions, not every individual filesystem event. Incomplete branches suppress unconfirmed create/delete events. Remote errors preserve the previous snapshot when the connection fails. The activity dock retains 500 lines, with up to 200 changes displayed per refresh.

New blocks are green, modified blocks amber for eight seconds. Orbit/fly mode animates creation, removal and geometry changes over ~420 ms when smooth motion is enabled; walking mode updates immediately for consistent collision detection. Camera position and selection are retained where possible; walking may move vertically to a safe surface. Instance buffers and VAOs are reused when capacity permits, but each changed scene is laid out again and the instance data is uploaded as a batch (not a per-file delta). Shadows resume after the transition. The minimap and terrain reflect the final scene during animation. Disable live monitoring for very large or busy roots. Back navigation uses cached snapshots, then live monitoring refreshes them.

### Browse a Linux device over the LAN

FSV uses read-only SFTP over SSH; no FSV server or agent is needed. A Linux host must have an SSH server, accessible over the LAN. For an Ubuntu host, run there if SSH is not already enabled:

```bash
sudo apt install openssh-server
sudo systemctl enable --now ssh
```

On the Ubuntu desktop, first connect using OpenSSH, verify the server fingerprint with the host administrator, and establish key-based access (use your existing key or create one if needed):

```bash
ssh-keygen -t ed25519  # only if you need a new key; never overwrite an existing key
ssh-copy-id username@192.168.1.50
ssh username@192.168.1.50
```

Exit SSH. If using a passphrase-protected key, load it in your desktop SSH agent (`ssh-add ~/.ssh/id_ed25519`). FSV uses Paramiko's SSH agent and standard default key locations; it does not read all OpenSSH config directives or prompt for passwords/passphrases. It rejects unknown or changed host keys. Nonstandard ports must be supplied explicitly; use `ssh -p 2222 username@host` and `ssh-copy-id -p 2222 username@host` for setup. Keep SSH restricted to trusted networks; do not expose it to the Internet for this application.

In FSV choose **File → Connect to LAN device…**, enter `username@192.168.1.50`, then `/data`. Alternatively paste `sftp://username@192.168.1.50/data` into the location bar, or launch:

```bash
~/.local/bin/fsv-ng sftp://username@192.168.1.50/data
~/.local/bin/fsv-ng sftp://username@192.168.1.50:2222/home/username
~/.local/bin/fsv-ng sftp://username@192.168.1.50/ --limit 50000
```

Remote paths are absolute; percent-encode literal `#`, `?`, and `%` in location URLs (the dialog handles encoding). IPv6 addresses use brackets. Navigate remote directories with the same controls as local. Remote file activation opens its preview rather than executing or launching a remote application. Only files permitted by the SSH account are visible/readable; no sudo, remote shell commands or file writes. SFTP cannot report device IDs, so remote scans may traverse mounted filesystems; select a narrow root and a sensible entry limit. Do not scan `/proc`, `/sys`, or `/dev` unnecessarily. Remote polling scans the selected subtree every 30 seconds when idle; it is not remote inotify. Slow connections may delay cancellation until the current network operation times out. Only changes between snapshots can be observed.

### File previews

Select a file and click **Preview selected**. Local image thumbnails appear in the inspector automatically, with a single bounded background reader. Remote images are fetched only when explicitly previewed. Image previews are scaled to fit the window (16 MiB input limit, 40 megapixel limit); text and code are displayed as plain text (128 KiB); unsupported binary files show a message. Audio/video use Qt Multimedia, with play/pause and seeking, subject to installed codecs. Local media is played directly; remote media requires explicit download to a private temporary directory (64 MiB maximum), cleaned up when the preview closes. No HTML rendering, remote execution, editing or 3D texture thumbnails. Files that change during read may yield a partial preview.

New dependencies: `python3-paramiko` and `python3-pyqt6.qtmultimedia`. Upgrades from 0.3.x must run `./install.sh --deps`. For headless core regression tests: `python3 -m unittest discover -s tests -v`. For desktop graphics: `./run.sh --smoke-test tests`. The GUI smoke test does not verify SSH, live events or multimedia; use the steps above and create/modify/delete a test file in a watched folder to verify those features. Full Qt rendering and real SSH connection were not validated in the build environment.

## What's new in 0.3.1

MapV and TreeV now both use size-based vertical geometry by default. File height is `0.18 + 0.62 * log10(1 + logical bytes)` in scene units, independent of the current directory or zoom. Empty files remain visible. Directory platforms use scanned descendant totals on a separate, shallower bounded logarithmic curve (0.22 to 0.50 units) to preserve walkability and prevent tall nested platforms from hiding their contents. MapV still uses approximately byte-weighted footprints; block volume is not a linear measure of bytes. Partial directory totals are lower bounds. Use **View → Block height → Uniform** for equal-height blocks, or **Size-based (logarithmic)** to restore the default. Switching height modes rebuilds geometry, picking, shadows and terrain; it reframes orbit or respawns the first-person camera. No new dependencies.

## What's new in 0.3.0

Explore either MapV or TreeV at ground level or from the air. Use **Explore** in the toolbar, **View → Camera mode**, or Ctrl+1/2/3 to switch modes. V cycles the cameras while the viewport has focus. Orbit → Walk starts at the front of the root platform; Orbit → Fly starts from the orbital eye position. Fly → Walk relocates vertically to a safe surface. Returning to orbit restores the previous view (or frames the scene if the layout changed). These mode switches are immediate, not animated; orbit's existing easing still works.

| Exploration action | Input (viewport focused) |
|---|---|
| Walk / fly forward, left, back, right | W / A / S / D |
| Turn / look | Mouse drag; left/right arrows turn |
| Toggle continuous mouse-look | L (Windows or X11/XWayland) |
| Ascend / descend in flight | Space / Q |
| Temporary speed boost | Shift |
| Adjust movement speed | Wheel or +/- (0.125× to 16×; walk capped at 14 world units/s) |
| Select crosshair target | R |
| Enter targeted folder / open file | E (regular files still require confirmation) |
| Relocate | Click minimap (release mouse-look first) |
| Respawn at root | Home |
| Release mouse-look / return to orbit | Esc (twice if mouse-look is enabled) |
| Fit entire scene | F (returns to orbit) |

Continuous mouse-look recenters the pointer using Qt on Windows or X11/XWayland; native Wayland falls back to drag-to-look. Losing viewport focus stops movement and releases the pointer. Mouse-look is opt-in, not enabled automatically. Walking follows rendered cuboid tops and handles short steps and taller obstacles approximately; drops are immediate, not simulated gravity. Fly mode is intentionally collision-free and may pass through objects. Scene navigation and relayout respawn the explorer at the root. The minimap relocates to a safe surface (or above it in flight). TreeV connection lines are visual guides, not walkable elevated bridges; the ground is walkable. Movement is expressed in visualization units, not real-world meters. No filesystem writes are introduced.

## What's new in 0.2.0

- Smooth camera framing, reset, zoom and keyboard orbit, with eased motion and logarithmic zoom. Mouse drag remains direct and interrupts animations. The animation timer stops when idle.
- Interactive top-down overview: click or drag to pan, with selected-block outline and projected camera direction. It preserves aspect ratio even for very wide TreeV scenes.
- Directional shadow mapping, 3×3 percentage-closer filtering, hemispheric ambient lighting, specular highlights, atmospheric haze and a procedural ground grid. Shadow depth is regenerated only on scene/quality changes, not on camera movement.
- View menu: Minimap, Smooth camera motion, Ground grid, and shadow resolution Off/Low (1024)/High (2048, default)/Ultra (4096). A shadow allocation failure falls back to unshadowed rendering. Very wide TreeV scenes can have coarse shadows because the map covers the complete scene.
- Cached TreeV subtree widths and sorted child lists reduce repeated layout work. Existing scan and scene caps still apply.

Upgrade by closing FSV-NG and running `./install.sh` from this release. It replaces the installed application files in the existing user-level location and preserves your filesystem. No data migration or new dependencies are required.

## Features

- MapV: hierarchical squarified treemap of raised, size-dependent cuboids. Footprint corresponds approximately to logical bytes, with a small-file floor and margins to keep tiny files visible.
- TreeV: directory platforms connected to child platforms; files use the same logarithmic heights as MapV.
- OpenGL 3.3 instanced geometry, depth testing, shadow mapping, ground grid, lighting, labels, camera orbit/pan/zoom, CPU ray/box selection.
- Directory list with numeric size sort and case-insensitive name filter; inspector, file-type/size/age coloring, and folder navigation history.
- Background scanning, cancellation, rescan, configurable scan cap, permission-error reporting, no recursive symlink traversal, and default exclusion of other device filesystems.
- No write/delete/rename operations; opening regular files requires confirmation and delegates to the OS default application. All metadata stays local.

## Controls

| Action | Input |
|---|---|
| Orbit | Left drag / arrow keys (viewport focused) |
| Pan | Right or middle drag |
| Zoom | Wheel or +/- |
| Select | Single click on a block or sidebar row |
| Enter directory / open file | Double-click block or row |
| Frame whole scene | F or Fit |
| Reset camera | Home key (viewport focused) |
| Pan from overview | Click or drag inside minimap |
| Toggle minimap | M / View menu |
| Toggle ground grid | G / View menu |
| Navigate backward | Alt+Left |
| Parent folder | Alt+Up |
| Choose folder | Ctrl+O |
| Rescan | Ctrl+R |
| Quit | Ctrl+Q |

The sidebar shows direct children of the active directory. Click a nested 3D block to inspect it, double-click to make it the active directory. Use Depth to display 1–5 levels; the visual scene is capped at 5,000 blocks, 600 entries per directory and 100 child directory platforms per TreeV parent. The sidebar lists up to 10,000 matching direct entries; filter to find additional entries. Labels prioritize directories and the selected object; they are screen-space overlays and can appear over occluding geometry.

## Scanning and size semantics

Default root is your home directory; override with a positional path. Scans are breadth-first, include hidden files and use logical sizes (`st_size`), not disk allocation. Directory sizes sum descendant sizes (directory metadata bytes excluded); symlinks are counted by link size, not target; hard links are counted once per directory entry. This is not a disk usage accounting replacement for `du`. Permission errors, skipped mount devices and scan/depth caps produce partial totals, marked ≥. Same-device bind mounts may not be detected. `--cross-mounts` allows crossing device boundaries; scanning `/` with this option may visit special virtual/network filesystems and be slow. Avoid running as root. Cancellation is cooperative; an OS call blocked on an unavailable filesystem may delay it.

## Graphics and troubleshooting

OpenGL 3.3 or newer is required. The launcher defaults to Qt's xcb platform if DISPLAY is available, including XWayland in a GNOME Wayland session. This is a conservative compatibility decision for GL context detection. Native Wayland is experimental:

```bash
QT_QPA_PLATFORM=wayland ./run.sh ~
glxinfo -B
LIBGL_ALWAYS_SOFTWARE=1 ./run.sh ~
```

Software Mesa rendering is a diagnostic fallback, not recommended for large scenes. If your desktop is running a native Wayland session without XWayland, install/enable XWayland or try native Wayland (Qt Wayland plugin and compatible OpenGL context loader required). No frame-rate guarantee has been established.

## Tests

```bash
/usr/bin/python3 -m unittest discover -s tests -v
./run.sh --smoke-test tests
```

The smoke test creates the desktop window, scans a small folder, draws MapV and TreeV, switches through walking, flying and back to orbit, and checks OpenGL context, geometry, ground mesh and shadow framebuffer. It exits with status 0 on success or nonzero on error. The 31 core tests passed (including seven new height-scaling regression tests and nine exploration tests); Python syntax compilation and shell syntax checks passed. All four GLSL shader pairs were compiled and linked using a headless Mesa OpenGL 4.5 core context (`python tests/check_shaders.py`, requires Linux EGL/GL libraries). The development environment has no PyQt6 or ModernGL, so the full Qt smoke test and actual rendered appearance could not be verified. Ubuntu 26.04 target desktop/GPU performance is not measured.

## Upstream inspiration

Original fsv: https://github.com/mcuelenaere/fsv and https://sourceforge.net/projects/fsv/. This implementation is an independent reimplementation, not a full visual or feature parity port.
