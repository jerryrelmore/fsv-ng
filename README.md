# FSV-NG 0.8.5 — native preview

A GPL-3.0-only native 3D filesystem explorer for Linux and Windows, inspired by Daniel Richard G.'s original fsv. Built in C11 with raylib/OpenGL and libssh2. No Python runtime or virtual environment is required.

## Screenshots

Explore the same filesystem with four visualizations and four visual themes. These are actual FSV-NG screenshots captured in the Linux graphical test suite.

| MapV · Cyberpunk | TreeV · Classic |
| :---: | :---: |
| [![Cyberpunk MapV: size-scaled filesystem buildings](docs/screenshots/fsv-native-cyberpunk-mapv.png)](docs/screenshots/fsv-native-cyberpunk-mapv.png) | [![Classic TreeV: directory platforms](docs/screenshots/fsv-native-classic-treev.png)](docs/screenshots/fsv-native-classic-treev.png) |
| **Radial · Data City** | **Topology · Neon Grid** |
| [![Data City radial treemap](docs/screenshots/fsv-native-city-radial.png)](docs/screenshots/fsv-native-city-radial.png) | [![Neon Grid snowflake network topology](docs/screenshots/fsv-native-grid-topology.png)](docs/screenshots/fsv-native-grid-topology.png) |

[View the full screenshot gallery — all 16 layout/theme combinations and close-up examples](docs/screenshots.md).

## Downloads and installation

Get the platform binary and SHA256SUMS from [GitHub Releases](https://github.com/jerryrelmore/fsv-ng/releases). This is a native prerelease, not a production-grade file manager.

**Ubuntu 26.04 x64:** extract the tarball into a new directory and run `./install-native.sh`. The original FSV SVG icon is installed under the XDG hicolor icon theme and the application menu entry references it. Upgrades replace the prior native application and launcher. Run `./uninstall-native.sh` to remove the user-level binary, desktop entry and icon. You may also run `./fsv-ng` without installation. OpenGL 3.3, X11/XWayland and libssh2 system libraries are required. If missing: `sudo apt install libssh2-1t64 libgl1 libx11-6 libxrandr2 libxi6 libxcursor1 libxinerama1 libasound2t64 fonts-dejavu-core`.

**Windows 10/11 x64:** extract the ZIP and double-click `fsv-ng.exe`. No Python, WSL or compiler is needed. Keep license notices beside it; the unsigned executable may be flagged by SmartScreen. To uninstall, close the app and delete its extracted folder.

**Optional video playback:** install VLC 3.x (on Ubuntu, `sudo apt install vlc`; on Windows, use 64-bit VLC 3.x in its standard Program Files location). FSV loads the installed libVLC 3 ABI at runtime; no VLC binaries are bundled. The rest of the application and native WAV/MP3/OGG/FLAC previews work without VLC. Video codecs are dependent on the installed VLC plugins.

## Visual themes

Click **Theme** in the top toolbar or press **T** (outside text fields) to cycle Classic, Neon Grid, Data City and Cyberpunk. The selected theme is saved in the user's home directory (`.fsv-ng-theme`). `--theme classic`, `--theme grid`, `--theme city`, or `--theme cyberpunk` temporarily overrides the saved choice.

Classic preserves the existing shaded look. Neon Grid uses emissive cyan/amber edges and luminous grid lines. Data City uses blue/white metadata panels, purple/blue circuit-like floor traces, and a viewport-only glow effect. Each rendered object's panel is generated from its real scanned name, type and logical size; directory panels show up to three largest immediate files or subdirectories by scanned logical size, with their sizes (partial totals are lower bounds), and file panels show their parent. Long names are shortened to fit; full names remain in the inspector. Data City now uses adaptive higher-resolution metadata panels (up to 256 × 128 pixels per tile), brighter white text, cyan secondary text, aspect-correct panels, fewer repeats and reduced bloom. Cyberpunk adds varied cyan, magenta, red, amber, green, blue and white lighting; stable path-derived building accents, uncluttered dark facades, real ranked filesystem signage and stylized wet-pavement light streaks (not geometric reflections). The themes do not read file contents or change layout, size scaling, selection, collision or file operations. The data atlas is generated locally and refreshed with the scan; no movie imagery or external textures are shipped. If atlas allocation fails, the city still renders without data panels. Neon themes replace conventional shadow lighting with emissive materials. View the effect close-up in Walk or Fly mode. All four themes use outward-facing UVs on the walls and camera-quadrant roof rotation, with no mirrored roof mapping. All four themes display metadata directly on walls and roofs; no floating directory or file labels are drawn. Classic uses matte inset plaques, Neon Grid uses cyan/amber electronic plaques, Data City retains repeated terminal panels, and Cyberpunk retains multicolored signage. Building typography uses the UI font in Classic, system bold monospace in Data City and Neon Grid, and bold italic in Cyberpunk, with installed-font fallbacks. The Signs toolbar button toggles surface signage in all four themes. Ranking uses only already scanned immediate children; no additional file reads.

## What's new

Version 0.6.1 added a blinking insertion caret to the focused location field. The caret reappears on editing and long paths retain their visible ending.

- Native local file notification through Linux inotify (up to 1,024 directory watches) and Windows subtree change notifications, with a 700 ms debounce and a 30-second polling fallback. Remote SFTP still polls. Snapshots are compared; additions/deletions are suppressed when the relevant scan is globally incomplete.
- Animated block creation, removal, movement and resizing over ~420 ms; walking updates immediately to keep collision geometry consistent. Shadows are temporarily disabled during a transition, then cached again. Animation can be disabled in File actions.
- GPU buffer reuse when vertex counts match and cached 3D rendering while the camera and scene are idle. UI remains responsive. This is not yet true per-file GPU instancing or dynamic LOD.
- Embedded local and remote PNG/JPEG/BMP, text, WAV/MP3/OGG/FLAC and optional VLC video previews (MP4/MKV/WebM/AVI/MOV/MPEG/M4A/AAC, codec dependent). Media is loaded in a worker into bounded memory, not automatically downloaded to disk. Explicit consent for remote audio/video. Both local and remote media are limited to 64 MiB, images to 16 MiB and 24 megapixels, text to 16 KiB. Video currently uses a fixed 960×540 RGBA texture; unusual source aspect ratios may be distorted.
- File actions for local and SFTP paths: new folder, empty file, rename/move within a filesystem or same SSH account, copy regular files between devices, and permanent deletion of a single regular file or empty directory. All writes require a confirmation; destination creation is exclusive. No recursive copy/delete, no overwrite, no cross-device move, no recycle bin. A failed copy may leave an incomplete destination; inspect and remove it manually. No timestamps or ACLs are preserved. Do not use the file manager in adversarially changing directories; paths are revalidated where possible but remote operations cannot eliminate all races.
- View A and B hold two locations in the current session; use File actions → Copy to clipboard, switch view or navigate, then Paste file to confirm a transfer. Views are switchable, not simultaneous. Save up to eight LAN locations via File actions → Save LAN location; reopen them with Saved locations. The plain-text file `~/.fsv-ng-locations` (Windows: under USERPROFILE) contains only addresses and paths, no passwords or keys. To remove a saved location, edit that file while FSV is closed.
- Original Linux application icon, desktop entry and icon cache update.

## Navigation

Enter a local path or `sftp://user@host[:port]/absolute/path` into the location bar. For SSH, verify the host fingerprint with the administrator using OpenSSH and establish key authentication first. FSV verifies the user's known_hosts, uses the SSH agent or standard private key locations, does not store passwords, and does not execute remote shell commands. The server account's permissions govern browsing and all writes. Keep SSH restricted to trusted networks. Remote paths are literal and not percent-decoded. Avoid large remote roots and special filesystems.

MapV / TreeV, size-dependent geometry, Orbit/Fly and Walk, shadows, size/type/age coloring, surface signage, minimap, activity and scan limits are retained. Double-click a directory or file to enter or preview it. V toggles Orbit/Fly and Walk, F fits, L toggles mouse-look, WASD moves, Space/Q raise or lower altitude in both modes, E targets an object, M toggles minimap, G toggles grid. Walking uses a smaller first-person scale (.72 eye height, .08 collision radius), automatically climbs steps up to .75 units, and slides along walls. MapV reserves wider alleys and directory platform borders where cell size permits. To walk on a high roof, fly above it and switch to Walk, or click its position on the minimap while walking; this lands on the highest surface at that position. Tall file towers remain solid, and very dense tiny treemap cells may still be too narrow to walk between. Orbit/Fly is a unified collision-free camera: left drag orbits, right drag or L turns the view in place, WASD translates, and the wheel pans and zooms to the cursor without changing the viewing angle. Shift+wheel zooms about the current viewport center without panning; Ctrl+wheel gives fine steps, including with Shift. Space/Q ascend/descend. In Walk mode Space raises the walker without a building-dependent ceiling; horizontal movement preserves that altitude until Q lowers the walker to a surface. The minimap can land the walker on a roof. The wheel still adjusts walking speed. The entry cap defaults to 50,000 and is configurable up to 250,000; displayed blocks are capped at 1,800. Totals are logical bytes and may be incomplete.

## Graphics performance

Use the Graphics toolbar button or P to choose Auto, High (100% scene resolution), Balanced (75% per axis), or Fast (50% per axis, no bloom). The desktop UI remains full resolution. Auto lowers resolution after sustained slow render frames and raises it after sustained fast frames. FPS and active scene resolution are shown in the viewport. Post-processing is cached, minimap geometry is cached, unchanged snapshots are discarded, and parent links and animation matching avoid quadratic searches. High preserves all theme materials; Fast intentionally trades scene sharpness and glow for responsiveness. Idle redraws are capped at 30 FPS; interactive redraws target 60 FPS. Walking collision tests use a swept-footprint broad phase and skip irrelevant geometry. Actual performance depends on GPU, driver and scene size.

## Install or update from a Git checkout (Ubuntu)

For an existing clone, close FSV-NG, then run:

```bash
git pull --ff-only
./install.sh
```

On the first native source installation, use `./install.sh --deps` to install Ubuntu build dependencies. The script builds the native C application incrementally, runs CTest, stages the package, and replaces the installed native binary using the existing desktop installer. No release download, Python runtime or manual uninstall is necessary. The previous installation is left in place if compilation or testing fails. `FSV_BUILD_JOBS` controls build parallelism (default 4). Run `./uninstall.sh` to remove the installed application. The former Python installer is retained as `install-python.sh` for historical reference only.

## Build

```bash
sudo apt install build-essential cmake git pkg-config libssh2-1-dev libgl1-mesa-dev libasound2-dev libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev
cmake -S native -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
ctest --test-dir build --output-on-failure
./build/fsv-ng
```

On Windows use MSVC, CMake and vcpkg with `libssh2[openssl]:x64-windows-static` and its CMake toolchain. CI builds both binaries, runs core and filesystem notification tests, exercises localhost SFTP on Linux, checks embedded VLC video decoding, the user-level installer/uninstaller and captures MapV/TreeV screenshots under Xvfb. CI does not certify actual hardware, codecs or every SSH server; test backups before enabling writes on important systems.

See [LICENSE](LICENSE), [NATIVE-THIRD-PARTY.md](NATIVE-THIRD-PARTY.md), [CONTRIBUTING.md](CONTRIBUTING.md), [SECURITY.md](SECURITY.md) and [CHANGELOG.md](CHANGELOG.md). The legacy Python source remains for reference only.

### Linux dock integration

The X11/XWayland window class and desktop launcher both use the stable identity `fsv-ng`. The title may include the version without changing this identity. Re-run the installer when upgrading from older releases. If GNOME still has an old launcher cached, close the application and unpin/re-pin FSV-NG from the Applications menu.

### Movement speed and legend

WASD and Space/Q default to twice the v0.6.8 keyboard speed in both Orbit/Fly and Walk. Use `[` and `]` or the minus/plus buttons beside Speed to select 0.5x, 1x, 1.5x, 2x, 3x, 4x or 8x. Clicking the speed value cycles the presets. Shift still triples the selected speed temporarily. In Walk mode the wheel changes speed; in Orbit/Fly the wheel pans and zooms to the cursor. The setting is shared between modes for the current session.

The Legend (K) button and K key toggle a compact color legend. It updates with Type, Size and Age coloring and identifies selection and snapshot-change colors. The legend describes the underlying list/minimap colors; neon shaders stylize them, and Cyberpunk's building accents are path-derived rather than type or size indicators. The Activity panel and legend share the right overlay region and replace one another.

### Additional visualizations and navigation (0.8.5)

Radial is a 3D sunburst treemap: the root is at the center, successive levels occupy concentric rings, and angular widths reflect observed cumulative logical sizes with a small minimum-share allowance. Topology is a radial network graph: the root sits at the center, directories and files occupy discrete nodes on successive depth rings, and straight links trace real parent-child relationships. Subtree angular intervals and adaptive ring spacing spread branches outward without fabricated connections. Fit opens a near-overhead snowflake view. It ignores the MapV/TreeV/Radial depth setting and displays up to the existing 1,800-node render cap; a large scan may therefore have omitted leaves. All four layouts support Classic, Neon Grid, Data City and Cyberpunk. Radial uses faceted sectors and collision-aware walking. Each annular rooftop has one planar metadata plaque, with the first character toward the outer rim and the last toward the center. The central disk uses a single fixed centered plaque; narrow sectors may require close-up zoom. The orientation does not follow the camera. Radial live changes update immediately rather than interpolating sector shapes.

In Orbit/Fly, point at a surface and scroll to smoothly pan and zoom toward or away from that point. The viewing direction stays fixed: the camera translates sideways/up/down and along its viewing axis, without automatically changing yaw or pitch. Rapid wheel ticks accumulate. Hold either Shift key while scrolling to use conventional centered zoom instead; unfinished cursor panning is canceled, and Ctrl can still be held for finer steps. Ctrl+wheel gives smaller steps; over empty space the ground or focal plane is used. Walk retains its wheel speed control. WASD remains unrestricted in Orbit/Fly.

Double-click a local directory or file in the scene or list to open that directory or the file's containing directory in the native OS file manager (xdg-open on Linux, ShellExecute on Windows). Single click selects; Enter directory / Preview file and E retain in-app behavior. Remote SFTP double-click uses the in-app browser or preview, since the OS may not have the same SFTP connection. Symbolic links and special files are not revealed automatically. The original default-app launch remains available in File actions → Open file externally. Topology displays its visible/scanned node count; use Enter directory to inspect omitted subtrees.

## Duplicate files and storage analysis (0.8.5)

Click **Duplicates** at the bottom of the viewport or press **F8**. Enter the current directory, the root of a mounted disk (for example `/data`), or non-overlapping locations separated by ` | `, then click Analyze. You may close the panel while the worker runs, or cancel it. Local scanning stays on the root filesystem on Linux; scan other mounted disks explicitly. The analysis has no 50,000/250,000 visualization-scan or 1,800-rendered-object limit; path/depth, permission, memory and filesystem limitations can still make a report partial. Symlinks and special files are not followed. The worker performs size grouping, first/last-block fingerprints, full-file fingerprints and exact byte comparison. Local identity, size and high-resolution modification/change times are checked against the scan and rechecked after comparison. Hashes are filters, never proof of equality.

Sort groups by redundant logical bytes, copy count or individual size. Switch between file and directory groups. Duplicate directory trees must have the same child names, structure and verified content classes; directories containing unsupported or incomplete entries are excluded. Directory results do not add to file savings. Hard-linked paths and repeated local file identities (for example bind-mounted aliases) are shown but never treated as removable independent copies. Reclaimable bytes are logical estimates assigned relative to a recommended local keeper, not physical allocation (sparse, reflinked, compressed, shared and hard-linked files can differ). Empty duplicates save zero bytes. Remote SFTP scans use the existing verified-key connection/authentication policy, read file contents over the network, and report matches without estimating remote savings or enabling remote cleanup. SFTP does not expose reliable hard-link identities and has limited timestamp precision; large scans may be slow. A persistent local metadata-keyed hash cache at `~/.fsv-ng-dupe-cache-v1` speeds repeat scans; turn Cache off for a full reread. Cache entries are hints, and every reported file match is still byte verified. Cache is not used for SFTP and is refreshed for the most recently finished, non-canceled scan, including verified entries from partial scans.

Use Reveal (or double-click a member) to open its directory in the file manager; Center focuses visible geometry or navigates to the containing directory; Copy path copies the full path. Group colors, Links, Isolate and Waste work with the existing layouts and themes. The isolated scene keeps visible duplicate objects and their visible ancestors; it does not bypass the scene cap. Connections only link visible members and do not imply extra filesystem relationships. Reports are snapshots: rescan after filesystem changes. CSV and JSON exports run in the background, use a user-selected new filename, and never overwrite an existing file. CSV repeats group savings per member (do not sum that column); timestamps are native filesystem timestamps (Windows FILETIME ticks for local files, Unix seconds elsewhere).

Cleanup is optional, single-file only and requires choosing a local keeper and a different single-link local duplicate, then an explicit confirmation. Remove permanently deletes the selected file, not the keeper, and is not a recycle-bin action. Both files are revalidated and compared again in a worker before removal. Windows deletes by verified handle; POSIX unlink has a residual pathname race, so do not use cleanup in concurrently modified or untrusted directories. No recursive deletion or automated cleanup. On Linux, Share extents asks the kernel for FIDEDUPERANGE on compatible same-filesystem files, preserving names and metadata, and reports the number of bytes the kernel shared. Unsupported filesystems or changed files are refused. Extent sharing can affect physical allocation and may update filesystem metadata; it does not replace a file with a hard link. Rescan after cleanup. Back up important files first.

Headless usage on Linux:

```bash
fsv-ng --duplicates /data
fsv-ng --duplicates '/data | /mnt/archive' --csv "$HOME/duplicate-report.csv"
fsv-ng --duplicates /data --no-cache --json "$HOME/duplicate-report.json"
```

Exit status 0 means a complete scan, 3 a partial scan and 2 an export/usage error. No external duplicate finder or new runtime dependency is needed.
